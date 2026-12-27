/**
 * launchiine helper
 *
 * launchiine opens the original Wii U Menu by renaming its own men.rpx for one start of the
 * menu (Aroma only replaces the menu while sd:/wiiu/environments/<env>/men.rpx exists).
 * It leaves sd:/wiiu/launchiine/restore-men.txt with two lines: the renamed file and the
 * original name. The original menu then stays until the console restarts: this plugin only
 * puts the file back at the first application start after a boot (plugins are loaded once
 * per boot). The menu of that boot has already been loaded from the NAND by then, so if it
 * is the Wii U Menu it is started once more, now as launchiine.
 * Nothing is done at any other application start (games, homebrew, RetroArch cores...).
 */
#include <cstdio>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <coreinit/title.h>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <sysapp/launch.h>
#include <thread>
#include <unistd.h>
#include <wups.h>

WUPS_PLUGIN_NAME("launchiine helper");
WUPS_PLUGIN_DESCRIPTION("Brings launchiine back after it opened the original Wii U Menu.");
WUPS_PLUGIN_VERSION("v1.1");
WUPS_PLUGIN_AUTHOR("vbarros22");
WUPS_PLUGIN_LICENSE("GPL");

WUPS_USE_WUT_DEVOPTAB();

namespace {
    constexpr const char *MARKER = "fs:/vol/external01/wiiu/launchiine/restore-men.txt";

    bool exists(const std::string &path) {
        struct stat st {};
        return stat(path.c_str(), &st) == 0;
    }

    std::string readLine(FILE *f) {
        char buffer[512] = {};
        if (fgets(buffer, sizeof(buffer), f) == nullptr) {
            return "";
        }
        std::string line(buffer);
        while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) {
            line.pop_back();
        }
        return line;
    }

    //! plugin data stays loaded from one application to the next, so this is only true once per boot
    bool sFirstStartAfterBoot = true;

    bool isWiiUMenu(uint64_t titleId) {
        return titleId == 0x0005001010040000ULL || // JPN
               titleId == 0x0005001010040100ULL || // USA
               titleId == 0x0005001010040200ULL;   // EUR
    }

    //! returns true if men.rpx was put back
    bool restoreLaunchiine() {
        FILE *f = fopen(MARKER, "r");
        if (f == nullptr) {
            return false; // nothing to do, the usual case
        }
        std::string renamed  = readLine(f);
        std::string original = readLine(f);
        fclose(f);

        //! only files of an Aroma environment, nothing else is ever renamed
        bool valid = renamed.rfind("fs:/vol/external01/wiiu/environments/", 0) == 0 &&
                     original.rfind("fs:/vol/external01/wiiu/environments/", 0) == 0;
        bool restored = false;
        if (valid && exists(renamed) && !exists(original)) {
            restored = rename(renamed.c_str(), original.c_str()) == 0;
        }
        remove(MARKER);
        return restored;
    }
} // namespace

ON_APPLICATION_START() {
    if (!sFirstStartAfterBoot) {
        return;
    }
    sFirstStartAfterBoot = false;

    if (restoreLaunchiine() && isWiiUMenu(OSGetTitleID())) {
        //! the original menu of this boot is already running: start the menu again (now
        //! launchiine) once it is up, like launchiine does itself when the theme changes
        std::thread([] {
            OSSleepTicks(OSMillisecondsToTicks(1500));
            SYSLaunchMenu();
        }).detach();
    }
}
