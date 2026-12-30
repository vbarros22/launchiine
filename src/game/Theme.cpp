#include "Theme.h"
#include "common/Paths.h"
#include "fs/FSUtils.h"
#include "resources/Resources.h"
#include "utils/logger.h"
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <map>

namespace {
    constexpr const char *SETTINGS_DIR = LAUNCHIINE_SETTINGS;
    constexpr const char *THEME_FILE   = LAUNCHIINE_SETTINGS "/theme.txt";

#define USER_THEME_DIR LAUNCHIINE_CUSTOM "/theme"

    bool dark = false;

    //! your own colors from custom/theme/colors.txt (dark_colors.txt for the dark theme)
    std::map<std::string, glm::vec4> userColors;

    glm::vec4 pick(const char *key, const glm::vec4 &light, const glm::vec4 &darkColor) {
        auto itr = userColors.find(key);
        if (itr != userColors.end()) {
            return itr->second;
        }
        return dark ? darkColor : light;
    }

    //! "name = #RRGGBB" or "#RRGGBBAA" per line ("none" for no color: the background bubbles
    //! disappear); "#" at the start of a line is a comment
    void loadColors(const char *path) {
        uint8_t *buffer = nullptr;
        uint32_t size   = 0;
        if (FSUtils::LoadFileToMem(path, &buffer, &size) < 0 || buffer == nullptr) {
            return;
        }
        std::string text((const char *) buffer, size);
        free(buffer);
        size_t pos = 0;
        while (pos < text.size()) {
            size_t end       = text.find('\n', pos);
            std::string line = text.substr(pos, end == std::string::npos ? std::string::npos : end - pos);
            pos              = end == std::string::npos ? text.size() : end + 1;
            std::string clean;
            for (char c : line) {
                if (c != ' ' && c != '\t' && c != '\r') {
                    clean += (char) tolower((unsigned char) c);
                }
            }
            size_t eq = clean.find('=');
            if (clean.empty() || clean[0] == '#' || eq == std::string::npos) {
                continue;
            }
            std::string key   = clean.substr(0, eq);
            std::string value = clean.substr(eq + 1);
            glm::vec4 color;
            if (value == "none") {
                color = glm::vec4(0.0f);
            } else {
                if (!value.empty() && value[0] == '#') {
                    value.erase(0, 1);
                }
                if ((value.size() != 6 && value.size() != 8) || value.find_first_not_of("0123456789abcdef") != std::string::npos) {
                    DEBUG_FUNCTION_LINE("Your theme: color \"%s\" not understood (use #RRGGBB)", line.c_str());
                    continue;
                }
                uint32_t v = (uint32_t) strtoul(value.c_str(), nullptr, 16);
                if (value.size() == 6) {
                    v = (v << 8) | 0xFF;
                }
                color = glm::vec4(((v >> 24) & 0xFF) / 255.0f, ((v >> 16) & 0xFF) / 255.0f, ((v >> 8) & 0xFF) / 255.0f, (v & 0xFF) / 255.0f);
            }
            userColors[key] = color;
        }
        DEBUG_FUNCTION_LINE("Your theme: colors from %s", path);
    }

    void pickRgba(const char *key, const uint8_t light[4], const uint8_t black[4], uint8_t rgba[4]) {
        auto itr = userColors.find(key);
        if (itr != userColors.end()) {
            for (int i = 0; i < 4; i++) {
                rgba[i] = (uint8_t) (itr->second[i] * 255.0f + 0.5f);
            }
            return;
        }
        memcpy(rgba, dark ? black : light, 4);
    }
} // namespace

void Theme::load() {
    uint8_t *buffer = nullptr;
    uint32_t size   = 0;
    dark            = false;
    if (FSUtils::LoadFileToMem(THEME_FILE, &buffer, &size) >= 0 && buffer != nullptr) {
        std::string value((const char *) buffer, size);
        free(buffer);
        dark = value.compare(0, 4, "dark") == 0;
    }
    DEBUG_FUNCTION_LINE("Theme: %s", dark ? "dark" : "light");

    //! your own theme: images and colors from custom/theme/, before any image is loaded
    Resources::LoadUserImages(USER_THEME_DIR);
    userColors.clear();
    loadColors(USER_THEME_DIR "/colors.txt");
    if (dark) {
        loadColors(USER_THEME_DIR "/dark_colors.txt");
    }
}

bool Theme::isDark() {
    return dark;
}

bool Theme::saveDark(bool value) {
    const char *text = value ? "dark\n" : "light\n";
    FSUtils::CreateSubfolder(SETTINGS_DIR);
    int32_t len = (int32_t) strlen(text);
    if (FSUtils::saveBufferToFile(THEME_FILE, (void *) text, len) != len) {
        return false;
    }
    return true;
}

std::string Theme::resourceName(const char *name) {
    if (dark && name != nullptr) {
        //! your own images first: your dark_<name>, else your <name> (one image for both
        //! themes), else the built-in dark_<name>
        std::string darkName = std::string("dark_") + name;
        if (Resources::HasUserFile(darkName.c_str())) {
            return darkName;
        }
        if (Resources::HasUserFile(name)) {
            return name;
        }
        if (Resources::HasFile(darkName.c_str())) {
            return darkName;
        }
    }
    return name != nullptr ? name : "";
}

glm::vec4 Theme::textStrong() {
    return pick("text-strong", glm::vec4(0.22f, 0.24f, 0.26f, 1.0f), glm::vec4(0.92f, 0.93f, 0.95f, 1.0f));
}

glm::vec4 Theme::text() {
    return pick("text", glm::vec4(0.25f, 0.27f, 0.29f, 1.0f), glm::vec4(0.84f, 0.86f, 0.88f, 1.0f));
}

glm::vec4 Theme::textMuted() {
    return pick("text-muted", glm::vec4(0.42f, 0.45f, 0.48f, 1.0f), glm::vec4(0.64f, 0.67f, 0.70f, 1.0f));
}

glm::vec4 Theme::textFaint() {
    return pick("text-faint", glm::vec4(0.5f, 0.53f, 0.56f, 1.0f), glm::vec4(0.52f, 0.55f, 0.58f, 1.0f));
}

glm::vec4 Theme::labelText() {
    return pick("folder-name", glm::vec4(0.12f, 0.14f, 0.16f, 1.0f), glm::vec4(0.12f, 0.14f, 0.16f, 1.0f));
}

glm::vec4 Theme::labelGlow() {
    return pick("folder-name-glow", glm::vec4(1.0f, 1.0f, 1.0f, 1.0f), glm::vec4(0.08f, 0.09f, 0.10f, 1.0f));
}

glm::vec4 Theme::particles() {
    return pick("bubbles", glm::vec4(0.66f, 0.75f, 0.82f, 1.0f), glm::vec4(0.26f, 0.31f, 0.37f, 1.0f));
}

void Theme::pickerBackground(uint8_t rgba[4]) {
    const uint8_t light[4] = {240, 243, 246, 250};
    const uint8_t black[4] = {22, 24, 27, 250};
    pickRgba("user-picker-background", light, black, rgba);
}

void Theme::pickerPlaceholder(uint8_t rgba[4]) {
    const uint8_t light[4] = {210, 216, 222, 255};
    const uint8_t black[4] = {58, 62, 68, 255};
    memcpy(rgba, dark ? black : light, 4);
}
