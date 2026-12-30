#include "Accounts.h"
#include "common/Paths.h"
#include "fs/FSUtils.h"
#include "game/Lang.h"
#include "utils/TgaUtils.h"
#include "utils/logger.h"
#include <algorithm>
#include <cmath>
#include <coreinit/cache.h>
#include <coreinit/dynload.h>
#include <coreinit/time.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <gd.h>
#include <gui/GuiImageData.h>
#include <malloc.h>
#include <nn/act.h>
#include <sys/stat.h>
#include <sysapp/launch.h>

namespace {
    constexpr const char *SETTINGS_DIR = LAUNCHIINE_SETTINGS;
    constexpr const char *BOOT_FILE    = LAUNCHIINE_SETTINGS "/accountChosen.txt";
    constexpr uint8_t MAX_SLOTS        = 12;

    //! the system time at which the console was turned on, in OSTime ticks
    OSTime bootTime() {
        return OSGetTime() - OSGetSystemTime();
    }

    std::string utf16ToUtf8(const int16_t *str, size_t maxLen) {
        std::string out;
        for (size_t i = 0; i < maxLen && str[i] != 0; ++i) {
            uint32_t cp = (uint16_t) str[i];
            if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < maxLen) {
                uint32_t low = (uint16_t) str[i + 1];
                if (low >= 0xDC00 && low <= 0xDFFF) {
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                    ++i;
                }
            }
            if (cp < 0x80) {
                out += (char) cp;
            } else if (cp < 0x800) {
                out += (char) (0xC0 | (cp >> 6));
                out += (char) (0x80 | (cp & 0x3F));
            } else if (cp < 0x10000) {
                out += (char) (0xE0 | (cp >> 12));
                out += (char) (0x80 | ((cp >> 6) & 0x3F));
                out += (char) (0x80 | (cp & 0x3F));
            } else {
                out += (char) (0xF0 | (cp >> 18));
                out += (char) (0x80 | ((cp >> 12) & 0x3F));
                out += (char) (0x80 | ((cp >> 6) & 0x3F));
                out += (char) (0x80 | (cp & 0x3F));
            }
        }
        return out;
    }

    struct ActSession {
        ActSession() {
            nn::act::Initialize();
        }
        ~ActSession() {
            nn::act::Finalize();
        }
    };
} // namespace

std::vector<Accounts::Account> Accounts::list() {
    ActSession act;
    std::vector<Account> result;
    uint8_t defaultSlot = nn::act::GetDefaultAccount();

    //! GetMiiImageEx writes by DMA: 0x40 aligned buffer with a 0x40 multiple size
    constexpr uint32_t IMAGE_BUFFER_SIZE = 0x10040;
    auto *imageBuffer                    = (uint8_t *) memalign(0x40, IMAGE_BUFFER_SIZE);

    for (uint8_t slot = 1; slot <= MAX_SLOTS; slot++) {
        if (!nn::act::IsSlotOccupied(slot)) {
            continue;
        }
        Account account;
        account.slot      = slot;
        account.isDefault = slot == defaultSlot;
        account.isNetwork = nn::act::IsNetworkAccountEx(slot);
        if (account.isNetwork) {
            char accountId[nn::act::AccountIdSize + 1] = {};
            if (nn::act::GetAccountIdEx(accountId, slot).IsSuccess()) {
                account.accountId = accountId;
            }
        }

        int16_t name[nn::act::MiiNameSize + 1] = {};
        if (nn::act::GetMiiNameEx(name, slot).IsSuccess()) {
            account.name = utf16ToUtf8(name, nn::act::MiiNameSize);
        }
        if (account.name.empty()) {
            account.name = Lang::trf("User %s", std::to_string(slot));
        }

        if (imageBuffer) {
            //! the image is written by IOS behind the CPU cache: no dirty lines may be written
            //! back over it later and no stale lines may be read afterwards
            memset(imageBuffer, 0, IMAGE_BUFFER_SIZE);
            DCFlushRange(imageBuffer, IMAGE_BUFFER_SIZE);
            size_t imageSize = 0;
            auto res         = nn::act::GetMiiImageEx(&imageSize, imageBuffer, IMAGE_BUFFER_SIZE, 0, slot);
            DCInvalidateRange(imageBuffer, IMAGE_BUFFER_SIZE);
            if (res.IsSuccess() && imageSize > 0 && imageSize <= IMAGE_BUFFER_SIZE) {
                DEBUG_FUNCTION_LINE_VERBOSE("Slot %u: Mii TGA header %02X %02X %02X | %ux%u %u bpp, descriptor %02X", slot, imageBuffer[0], imageBuffer[1], imageBuffer[2],
                                            imageBuffer[12] | (imageBuffer[13] << 8), imageBuffer[14] | (imageBuffer[15] << 8), imageBuffer[16], imageBuffer[17]);
                if (!sanitizeTga(imageBuffer, imageSize, account.miiTga)) {
                    DEBUG_FUNCTION_LINE("Slot %u: Mii image is not a supported TGA (%u bytes)", slot, (uint32_t) imageSize);
                    account.miiTga.clear();
                }
            } else {
                DEBUG_FUNCTION_LINE("Slot %u: no Mii image (%08X)", slot, (unsigned) ((NNResult) res).value);
            }
        }

        DEBUG_FUNCTION_LINE("Account slot %u \"%s\"%s, Mii image %u bytes", slot, account.name.c_str(), account.isDefault ? " (default)" : "",
                            (uint32_t) account.miiTga.size());
        result.push_back(std::move(account));
    }
    free(imageBuffer);
    return result;
}

uint8_t Accounts::currentSlot() {
    ActSession act;
    return nn::act::GetSlotNo();
}

uint8_t Accounts::defaultSlot() {
    ActSession act;
    return nn::act::GetDefaultAccount();
}

bool Accounts::shouldAskAtStart() {
    if (defaultSlot() != 0) {
        return false;
    }
    //! the menu restarts after every game; only ask once per boot
    uint8_t *buffer = nullptr;
    uint32_t size   = 0;
    if (FSUtils::LoadFileToMem(BOOT_FILE, &buffer, &size) > 0 && buffer) {
        std::string text((const char *) buffer, size);
        free(buffer);
        OSTime saved = (OSTime) strtoull(text.c_str(), nullptr, 16);
        OSTime diff  = saved > bootTime() ? saved - bootTime() : bootTime() - saved;
        if (diff < (OSTime) OSSecondsToTicks(5)) {
            return false;
        }
    }
    return true;
}

void Accounts::rememberChosenThisBoot() {
    char text[32];
    int len = snprintf(text, sizeof(text), "%016llX\n", (unsigned long long) bootTime());
    FSUtils::CreateSubfolder(SETTINGS_DIR);
    FSUtils::saveBufferToFile(BOOT_FILE, text, len);
}

bool Accounts::switchTo(uint8_t slot) {
    ActSession act;
    auto res = nn::act::LoadConsoleAccount(slot, 0, nullptr, false);
    DEBUG_FUNCTION_LINE("LoadConsoleAccount(%u): %s (%08X)", slot, res.IsSuccess() ? "ok" : "failed", (unsigned) ((NNResult) res).value);
    if (!res.IsSuccess()) {
        return false;
    }
    //! restart the menu so everything (save data, friends, ...) uses the new account
    SYSLaunchMenu();
    return true;
}

Accounts::Network Accounts::network() {
    static int32_t cached = -1;
    if (cached >= 0) {
        return (Network) cached;
    }
    Network result = Network::Nintendo;
    struct stat st {};
    if (stat("fs:/vol/external01/wiiu/environments/aroma/modules/Inkay-openpak.wms", &st) == 0) {
        result = Network::Other;
    } else {
        OSDynLoad_Module module = nullptr;
        if (OSDynLoad_Acquire("inkay", &module) == OS_DYNLOAD_OK) {
            int32_t (*getStatus)() = nullptr;
            int32_t status         = -1;
            if (OSDynLoad_FindExport(module, {} /* function export */, "Inkay_GetStatus", reinterpret_cast<void **>(&getStatus)) == OS_DYNLOAD_OK && getStatus != nullptr) {
                status = getStatus(); // 0 not ready, 1 Nintendo, 2 Pretendo
            }
            OSDynLoad_Release(module);
            DEBUG_FUNCTION_LINE("Inkay status %d", status);
            if (status == 2) {
                result = Network::Pretendo;
            }
        }
    }
    //! Inkay can still be getting ready right after the boot: only keep a definite answer
    if (result != Network::Nintendo) {
        cached = (int32_t) result;
    }
    return result;
}

const char *Accounts::networkIdLabel() {
    switch (network()) {
        case Network::Pretendo:
            return "Pretendo Network ID";
        case Network::Other:
            return "Online ID";
        default:
            return "Nintendo Network ID";
    }
}

GuiImageData *Accounts::customBadge() {
    static GuiImageData *badges[3] = {};
    static bool tried[3]           = {};
    auto index                     = (int32_t) network();
    if (tried[index]) {
        return badges[index];
    }
    tried[index]         = true;
    const char *names[3] = {"nintendo", "pretendo", "online"};
    std::string path;
    uint8_t *buffer = nullptr;
    uint32_t size   = 0;
    //! png or jpg; Windows hides known extensions, so "pretendo.png.png" is accepted too
    for (const char *ext : {".png", ".jpg", ".jpeg", ".png.png", ".jpg.png", ".png.jpg"}) {
        path = std::string(LAUNCHIINE_CUSTOM "/badges/") + names[index] + ext;
        if (FSUtils::LoadFileToMem(path.c_str(), &buffer, &size) > 0 && buffer != nullptr) {
            break;
        }
        buffer = nullptr;
    }
    if (buffer == nullptr) {
        DEBUG_FUNCTION_LINE("No badge picture %s/badges/%s.png, using the built-in badge", LAUNCHIINE_CUSTOM, names[index]);
        return nullptr;
    }
    //! rounded corners like the built-in badge: decode, fade the corners out (anti-aliased),
    //! hand it over as a png
    bool png       = size >= 4 && buffer[0] == 0x89 && buffer[1] == 'P';
    gdImagePtr src = png ? gdImageCreateFromPngPtr((int) size, buffer) : gdImageCreateFromJpegPtr((int) size, buffer);
    void *rounded  = nullptr;
    int roundedLen = 0;
    if (src != nullptr) {
        int w = gdImageSX(src), h = gdImageSY(src);
        gdImagePtr dst = gdImageCreateTrueColor(w, h);
        if (dst != nullptr) {
            gdImageAlphaBlending(dst, 0);
            gdImageSaveAlpha(dst, 1);
            float radius = std::min(w, h) * 0.22f;
            for (int y = 0; y < h; y++) {
                for (int x = 0; x < w; x++) {
                    int c       = gdImageGetTrueColorPixel(src, x, y);
                    int alpha   = gdTrueColorGetAlpha(c); // 0 opaque .. 127 transparent
                    float cover = 1.0f;
                    float cx    = x + 0.5f < radius ? radius : (x + 0.5f > w - radius ? w - radius : x + 0.5f);
                    float cy    = y + 0.5f < radius ? radius : (y + 0.5f > h - radius ? h - radius : y + 0.5f);
                    float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
                    if (dx != 0.0f || dy != 0.0f) {
                        float dist = std::sqrt(dx * dx + dy * dy);
                        cover      = std::max(0.0f, std::min(1.0f, radius - dist + 0.5f));
                    }
                    int opaque = (int) ((127 - alpha) * cover + 0.5f);
                    gdImageSetPixel(dst, x, y, gdTrueColorAlpha(gdTrueColorGetRed(c), gdTrueColorGetGreen(c), gdTrueColorGetBlue(c), 127 - opaque));
                }
            }
            rounded = gdImagePngPtr(dst, &roundedLen);
            gdImageDestroy(dst);
        }
        gdImageDestroy(src);
    }
    GuiImageData *data = rounded != nullptr ? new GuiImageData((const uint8_t *) rounded, roundedLen, GX2_TEX_CLAMP_MODE_CLAMP)
                                            : new GuiImageData(buffer, size, GX2_TEX_CLAMP_MODE_CLAMP);
    if (rounded != nullptr) {
        gdFree(rounded);
    }
    free(buffer);
    if (data->getTexture() == nullptr) {
        DEBUG_FUNCTION_LINE("Your badge %s could not be read", path.c_str());
        delete data;
        return nullptr;
    }
    DEBUG_FUNCTION_LINE("Your badge: %s (%dx%d)", path.c_str(), data->getWidth(), data->getHeight());
    badges[index] = data;
    return data;
}
