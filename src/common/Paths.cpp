#include "Paths.h"
#include "fs/FSUtils.h"
#include "utils/logger.h"
#include <cstdio>
#include <string>
#include <sys/stat.h>

namespace {
    bool exists(const char *path) {
        struct stat st {};
        return stat(path, &st) == 0;
    }

    struct Move {
        const char *name; // file or folder in sd:/wiiu/launchiine/
        const char *dir;  // its new folder
    };

    const Move MOVES[] = {
            {"folders.txt", LAUNCHIINE_SETTINGS},
            {"outsideFolders.txt", LAUNCHIINE_SETTINGS},
            {"theme.txt", LAUNCHIINE_SETTINGS},
            {"screens.txt", LAUNCHIINE_SETTINGS},
            {"wiidisplay.txt", LAUNCHIINE_SETTINGS},
            {"lastTitle.txt", LAUNCHIINE_SETTINGS},
            {"accountChosen.txt", LAUNCHIINE_SETTINGS},
            {"names.txt", LAUNCHIINE_CACHE},
            {"icons.bin", LAUNCHIINE_CACHE},
            {"gamedb8.txt", LAUNCHIINE_CACHE},
            {"covers", LAUNCHIINE_CACHE},
            {"font.ttf", LAUNCHIINE_CUSTOM},
            {"font.otf", LAUNCHIINE_CUSTOM},
            {"font.ttc", LAUNCHIINE_CUSTOM},
            {"music.ogg", LAUNCHIINE_CUSTOM},
            {"music.mp3", LAUNCHIINE_CUSTOM},
            {"music.wav", LAUNCHIINE_CUSTOM},
            {"sounds", LAUNCHIINE_CUSTOM},
            {"wiiutdb.zip", LAUNCHIINE_CUSTOM},
    };
} // namespace

void Paths::migrate() {
    int32_t moved = 0;
    for (const Move &m : MOVES) {
        std::string from = std::string(LAUNCHIINE_DIR) + "/" + m.name;
        std::string to   = std::string(m.dir) + "/" + m.name;
        if (!exists(from.c_str()) || exists(to.c_str())) {
            continue;
        }
        FSUtils::CreateSubfolder(m.dir);
        if (rename(from.c_str(), to.c_str()) == 0) {
            moved++;
        } else {
            DEBUG_FUNCTION_LINE("Could not move %s to %s", from.c_str(), to.c_str());
        }
    }
    //! the update check was removed: its list is not needed any more
    ::remove(LAUNCHIINE_DIR "/updates.txt");
    ::remove(LAUNCHIINE_CACHE "/updates.txt");
    if (moved > 0) {
        DEBUG_FUNCTION_LINE("Moved %d files of an older version into settings/, cache/ and custom/", moved);
    }
}
