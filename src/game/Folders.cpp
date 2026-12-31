#include "Folders.h"
#include "fs/FSUtils.h"
#include "game/GameList.h"
#include "utils/logger.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <malloc.h>
#include <set>

namespace {
    constexpr const char *SETTINGS_DIR   = "fs:/vol/external01/wiiu/launchiine";
    constexpr const char *TAKEN_OUT_FILE = "fs:/vol/external01/wiiu/launchiine/outsideFolders.txt";
    bool sLoaded                         = false;
    std::set<uint64_t> sTakenOut;

    void loadTakenOut() {
        if (sLoaded) {
            return;
        }
        sLoaded         = true;
        uint8_t *buffer = nullptr;
        uint32_t size   = 0;
        if (FSUtils::LoadFileToMem(TAKEN_OUT_FILE, &buffer, &size) <= 0 || buffer == nullptr) {
            return;
        }
        std::string text((const char *) buffer, size);
        free(buffer);
        size_t start = 0;
        while (start < text.size()) {
            size_t end = text.find('\n', start);
            if (end == std::string::npos) {
                end = text.size();
            }
            uint64_t titleId = strtoull(text.substr(start, end - start).c_str(), nullptr, 16);
            if (titleId != 0) {
                sTakenOut.insert(titleId);
            }
            start = end + 1;
        }
        DEBUG_FUNCTION_LINE("%d titles are outside their folder", (int) sTakenOut.size());
    }

    void saveTakenOut() {
        std::string text;
        char line[20];
        for (auto titleId : sTakenOut) {
            snprintf(line, sizeof(line), "%016llX\n", (unsigned long long) titleId);
            text += line;
        }
        FSUtils::CreateSubfolder(SETTINGS_DIR);
        if (FSUtils::saveBufferToFile(TAKEN_OUT_FILE, (void *) text.data(), text.size()) != (int32_t) text.size()) {
            DEBUG_FUNCTION_LINE("Failed to save %s", TAKEN_OUT_FILE);
        }
    }
} // namespace

uint64_t Folders::naturalFolder(uint64_t titleId) {
    if (isFolder(titleId)) {
        return 0;
    }
    if (isSystemTitleId(titleId)) {
        return FOLDER_SYSTEM;
    }
    if (isHomebrewTitle(titleId)) {
        return FOLDER_HOMEBREW;
    }
    return 0;
}

uint64_t Folders::folderOf(uint64_t titleId) {
    uint64_t folder = naturalFolder(titleId);
    if (folder == 0 || isTakenOut(titleId)) {
        return 0;
    }
    return folder;
}

bool Folders::isTakenOut(uint64_t titleId) {
    loadTakenOut();
    return sTakenOut.count(titleId) != 0;
}

void Folders::setTakenOut(uint64_t titleId, bool takenOut) {
    loadTakenOut();
    if (takenOut) {
        sTakenOut.insert(titleId);
    } else {
        sTakenOut.erase(titleId);
    }
    saveTakenOut();
}

const char *Folders::folderName(uint64_t folder) {
    switch (folder) {
        case FOLDER_SYSTEM:
            return "System";
        case FOLDER_HOMEBREW:
            return "Homebrew";
        default:
            return "";
    }
}

std::vector<uint8_t> Folders::makeFolderIconTga(uint32_t rgb) {
    //! like the Wii U Menu: nine rounded squares in the folder's color on a pale floor
    constexpr int SIZE = 128;
    std::vector<uint8_t> tga(18 + SIZE * SIZE * 4, 0);
    tga[2]  = 2; // uncompressed true color
    tga[12] = SIZE;
    tga[14] = SIZE;
    tga[16] = 32;
    tga[17] = 0x28; // top left origin, 8 alpha bits

    const float r = (float) ((rgb >> 16) & 0xFF), g = (float) ((rgb >> 8) & 0xFF), b = (float) (rgb & 0xFF);

    //! distance outside a rounded rectangle (<= 0 inside), for smooth edges
    auto outside = [](float x, float y, float x0, float y0, float x1, float y1, float radius) {
        float cx = x < x0 + radius ? x0 + radius : (x > x1 - radius ? x1 - radius : x);
        float cy = y < y0 + radius ? y0 + radius : (y > y1 - radius ? y1 - radius : y);
        float dx = x - cx, dy = y - cy;
        return sqrtf(dx * dx + dy * dy) - radius;
    };

    constexpr float MARGIN = 6.0f, CELL = 36.0f, GAP = 5.0f, RADIUS = 7.0f;
    for (int y = 0; y < SIZE; y++) {
        for (int x = 0; x < SIZE; x++) {
            uint8_t *px = &tga[18 + (y * SIZE + x) * 4];
            float fx = x + 0.5f, fy = y + 0.5f;
            //! floor: the folder color, very pale
            float fr = 255.0f - (255.0f - r) * 0.30f, fg = 255.0f - (255.0f - g) * 0.30f, fb = 255.0f - (255.0f - b) * 0.30f;
            float cover = 0.0f, shade = 1.0f;
            for (int row = 0; row < 3; row++) {
                for (int col = 0; col < 3; col++) {
                    float x0 = MARGIN + col * (CELL + GAP), y0 = MARGIN + row * (CELL + GAP);
                    float d = outside(fx, fy, x0, y0, x0 + CELL, y0 + CELL, RADIUS);
                    float c = d <= -0.5f ? 1.0f : (d >= 0.5f ? 0.0f : 0.5f - d);
                    if (c > cover) {
                        cover = c;
                        //! lighter on the upper part, like the glossy squares of the menu
                        float t = (fy - y0) / CELL;
                        shade   = t < 0.45f ? 1.10f : 0.97f;
                    }
                }
            }
            float sr = std::min(255.0f, r * shade), sg = std::min(255.0f, g * shade), sb = std::min(255.0f, b * shade);
            px[0] = (uint8_t) (fb + (sb - fb) * cover);
            px[1] = (uint8_t) (fg + (sg - fg) * cover);
            px[2] = (uint8_t) (fr + (sr - fr) * cover);
            px[3] = 0xFF;
        }
    }
    return tga;
}
