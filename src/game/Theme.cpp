#include "Theme.h"
#include "fs/FSUtils.h"
#include "resources/Resources.h"
#include "utils/logger.h"
#include <cstdlib>
#include <cstring>

namespace {
    constexpr const char *SETTINGS_DIR = "fs:/vol/external01/wiiu/launchiine";
    constexpr const char *THEME_FILE   = "fs:/vol/external01/wiiu/launchiine/theme.txt";

    bool dark = false;

    glm::vec4 pick(const glm::vec4 &light, const glm::vec4 &darkColor) {
        return dark ? darkColor : light;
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
        std::string darkName = std::string("dark_") + name;
        if (Resources::HasFile(darkName.c_str())) {
            return darkName;
        }
    }
    return name != nullptr ? name : "";
}

glm::vec4 Theme::textStrong() {
    return pick(glm::vec4(0.22f, 0.24f, 0.26f, 1.0f), glm::vec4(0.92f, 0.93f, 0.95f, 1.0f));
}

glm::vec4 Theme::text() {
    return pick(glm::vec4(0.25f, 0.27f, 0.29f, 1.0f), glm::vec4(0.84f, 0.86f, 0.88f, 1.0f));
}

glm::vec4 Theme::textMuted() {
    return pick(glm::vec4(0.42f, 0.45f, 0.48f, 1.0f), glm::vec4(0.64f, 0.67f, 0.70f, 1.0f));
}

glm::vec4 Theme::textFaint() {
    return pick(glm::vec4(0.5f, 0.53f, 0.56f, 1.0f), glm::vec4(0.52f, 0.55f, 0.58f, 1.0f));
}

glm::vec4 Theme::labelGlow() {
    return pick(glm::vec4(1.0f, 1.0f, 1.0f, 1.0f), glm::vec4(0.08f, 0.09f, 0.10f, 1.0f));
}

glm::vec4 Theme::particles() {
    return pick(glm::vec4(0.66f, 0.75f, 0.82f, 1.0f), glm::vec4(0.26f, 0.31f, 0.37f, 1.0f));
}

void Theme::pickerBackground(uint8_t rgba[4]) {
    const uint8_t light[4] = {240, 243, 246, 250};
    const uint8_t black[4] = {22, 24, 27, 250};
    memcpy(rgba, dark ? black : light, 4);
}

void Theme::pickerPlaceholder(uint8_t rgba[4]) {
    const uint8_t light[4] = {210, 216, 222, 255};
    const uint8_t black[4] = {58, 62, 68, 255};
    memcpy(rgba, dark ? black : light, 4);
}
