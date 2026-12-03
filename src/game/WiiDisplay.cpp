#include "WiiDisplay.h"
#include "fs/FSUtils.h"
#include "utils/logger.h"
#include <cinttypes>
#include <coreinit/dynload.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <malloc.h>
#include <map>
#include <nn/acp/title.h>
#include <sys/stat.h>

namespace {
    constexpr const char *SETTINGS_DIR = "fs:/vol/external01/wiiu/launchiine";
    constexpr const char *CHOICES_FILE = "fs:/vol/external01/wiiu/launchiine/wiidisplay.txt";
    constexpr uint32_t META_XML_BUFFER_SIZE = 0x4000;

    //! values of the compat library's screen type
    constexpr int32_t SCREEN_TV   = 1;
    constexpr int32_t SCREEN_DRC  = 2;
    constexpr int32_t SCREEN_BOTH = 3;

    //! nn_cmpt.rpl is loaded at runtime, so the build doesn't depend on the wut version
    struct Cmpt {
        int32_t (*setScreenType)(int32_t)     = nullptr;
        int32_t (*setDrcCtrlEnabled)(int32_t) = nullptr;
        int32_t (*checkScreenState)()         = nullptr;
    };

    bool loadCmpt(Cmpt &cmpt) {
        static OSDynLoad_Module module = nullptr;
        if (module == nullptr && OSDynLoad_Acquire("nn_cmpt.rpl", &module) != OS_DYNLOAD_OK) {
            DEBUG_FUNCTION_LINE("Failed to load nn_cmpt.rpl");
            module = nullptr;
            return false;
        }
        bool ok = OSDynLoad_FindExport(module, {} /* function export */, "CMPTAcctSetScreenType", (void **) &cmpt.setScreenType) == OS_DYNLOAD_OK &&
                  OSDynLoad_FindExport(module, {} /* function export */, "CMPTAcctSetDrcCtrlEnabled", (void **) &cmpt.setDrcCtrlEnabled) == OS_DYNLOAD_OK &&
                  OSDynLoad_FindExport(module, {} /* function export */, "CMPTCheckScreenState", (void **) &cmpt.checkScreenState) == OS_DYNLOAD_OK;
        if (!ok) {
            DEBUG_FUNCTION_LINE("nn_cmpt.rpl: missing exports");
        }
        return ok;
    }

    std::map<uint64_t, int32_t> loadChoices() {
        std::map<uint64_t, int32_t> choices;
        uint8_t *buffer = nullptr;
        uint32_t size   = 0;
        if (FSUtils::LoadFileToMem(CHOICES_FILE, &buffer, &size) <= 0 || buffer == nullptr) {
            return choices;
        }
        std::string text((const char *) buffer, size);
        free(buffer);
        size_t pos = 0;
        while (pos < text.size()) {
            size_t end = text.find('\n', pos);
            if (end == std::string::npos) {
                end = text.size();
            }
            std::string line = text.substr(pos, end - pos);
            pos              = end + 1;
            uint64_t titleId = 0;
            int32_t option   = 0;
            if (sscanf(line.c_str(), "%" SCNx64 "=%" SCNd32, &titleId, &option) == 2 && option >= 0 && option <= 3) {
                choices[titleId] = option;
            }
        }
        return choices;
    }
} // namespace

namespace WiiDisplay {
    bool isWiiTitle(uint64_t titleId, uint32_t appType, const char *titlePath) {
        constexpr uint32_t APP_TYPE_GAME_WII = 0x8000002E;
        if (appType == APP_TYPE_GAME_WII) {
            return true;
        }
        if (titlePath == nullptr || titlePath[0] == '\0') {
            return false;
        }
        //! diagnostics: which files of the title can be seen
        const char *files[] = {"/meta/meta.xml", "/code/app.xml", "/code/cos.xml", "/code/fw.img", "/code/htk.bin", "/content"};
        bool hasFw = false;
        for (auto *file : files) {
            std::string path = std::string("fs:") + titlePath + file;
            struct stat st {};
            int32_t result = stat(path.c_str(), &st);
            DEBUG_FUNCTION_LINE("%016" PRIX64 ": %s -> %d (size %d)", titleId, file, result, result == 0 ? (int) st.st_size : -1);
            if (result == 0 && strcmp(file, "/code/fw.img") == 0) {
                hasFw = true;
            }
        }
        //! the program the title starts (Wii VC: fw.img instead of an .rpx)
        bool argFw      = false;
        std::string cos = std::string("fs:") + titlePath + "/code/cos.xml";
        uint8_t *buffer = nullptr;
        uint32_t size   = 0;
        if (FSUtils::LoadFileToMem(cos.c_str(), &buffer, &size) > 0 && buffer != nullptr) {
            std::string text((const char *) buffer, size);
            free(buffer);
            size_t a = text.find("<argstr");
            if (a != std::string::npos) {
                size_t b = text.find('>', a);
                size_t c = text.find('<', b);
                if (b != std::string::npos && c != std::string::npos) {
                    std::string arg = text.substr(b + 1, c - b - 1);
                    DEBUG_FUNCTION_LINE("%016" PRIX64 ": cos.xml argstr \"%s\"", titleId, arg.c_str());
                    argFw = arg.find("fw.img") != std::string::npos;
                }
            }
        } else {
            DEBUG_FUNCTION_LINE("%016" PRIX64 ": cos.xml not readable", titleId);
        }
        return hasFw || argFw;
    }

    bool supportsGamePad(uint64_t titleId) {
        auto *meta = (ACPMetaXml *) memalign(0x40, META_XML_BUFFER_SIZE);
        if (!meta) {
            return false;
        }
        memset(meta, 0, META_XML_BUFFER_SIZE);
        bool result = false;
        if (ACPGetTitleMetaXml(titleId, meta) >= 0) {
            //! the field holds 0x00010001 for titles that use the GamePad
            result = (meta->drc_use & 0xFFFF) != 0;
            DEBUG_FUNCTION_LINE("%016" PRIX64 ": drc_use %08X", titleId, meta->drc_use);
        }
        free(meta);
        return result;
    }

    std::vector<Option> optionsFor(bool gamePadSupported) {
        if (gamePadSupported) {
            return {Option::GamePadAsController, Option::TvOnly, Option::TvAndGamePad, Option::GamePadOnly};
        }
        return {Option::TvOnly, Option::TvAndGamePad, Option::GamePadOnly};
    }

    std::string label(Option option) {
        switch (option) {
            case Option::GamePadAsController:
                return "Use the GamePad as a controller";
            case Option::TvOnly:
                return "TV only";
            case Option::TvAndGamePad:
                return "TV and GamePad screen";
            case Option::GamePadOnly:
                return "GamePad screen only";
        }
        return "";
    }

    bool apply(Option option) {
        Cmpt cmpt;
        if (!loadCmpt(cmpt)) {
            return false;
        }
        int32_t screen = SCREEN_BOTH;
        switch (option) {
            case Option::GamePadAsController:
                screen = SCREEN_BOTH;
                break;
            case Option::TvOnly:
                screen = SCREEN_TV;
                break;
            case Option::TvAndGamePad:
                screen = SCREEN_BOTH;
                break;
            case Option::GamePadOnly:
                screen = SCREEN_DRC;
                break;
        }
        int32_t drcResult    = cmpt.setDrcCtrlEnabled(option == Option::GamePadAsController ? 1 : 0);
        int32_t screenResult = cmpt.setScreenType(screen);
        //! no TV connected (or not usable): fall back to the GamePad screen like the Wii U Menu
        int32_t state = cmpt.checkScreenState();
        if (state < 0) {
            DEBUG_FUNCTION_LINE("Screen state %d, falling back to the GamePad screen", state);
            cmpt.setScreenType(SCREEN_DRC);
        }
        DEBUG_FUNCTION_LINE("Wii display option %d: screen %d (%d), GamePad controller (%d)", (int32_t) option, screen, screenResult, drcResult);
        return true;
    }

    bool lastChoice(uint64_t titleId, Option &out) {
        auto choices = loadChoices();
        auto it      = choices.find(titleId);
        if (it == choices.end()) {
            return false;
        }
        out = (Option) it->second;
        return true;
    }

    void saveChoice(uint64_t titleId, Option option) {
        auto choices     = loadChoices();
        choices[titleId] = (int32_t) option;
        std::string text;
        char line[48];
        for (auto &entry : choices) {
            snprintf(line, sizeof(line), "%016" PRIX64 "=%d\n", entry.first, (int) entry.second);
            text += line;
        }
        FSUtils::CreateSubfolder(SETTINGS_DIR);
        FSUtils::saveBufferToFile(CHOICES_FILE, (void *) text.data(), text.size());
    }
} // namespace WiiDisplay
