#pragma once

#include <glm/glm.hpp>
#include <string>

//! Light (like the Wii U Menu) or dark theme, chosen in the ZL menu and kept in
//! sd:/wiiu/launchiine/theme.txt. The theme is read once at start: changing it restarts
//! launchiine, so every screen is built with the new look.
//!
//! Images: Resources picks data/images/dark_<name> for <name> in the dark theme when it
//! exists (made by tools/make_dark_images.py), so screens only ask for the light name.
//! Texts: the colors below.
namespace Theme {
    void load();

    bool isDark();

    //! saves the choice for the next start (the running menu keeps its look); false if the
    //! SD card could not be written
    bool saveDark(bool dark);

    //! the dark variant of a resource name in the dark theme ("dark_tile.png"), else the name
    std::string resourceName(const char *name);

    //! titles and names on the background or on glass (bubble, folder bar, dialog rows)
    glm::vec4 textStrong();

    //! running text (game description)
    glm::vec4 text();

    //! secondary lines (publisher / year, the switch badge letter, hints)
    glm::vec4 textMuted();

    //! the smallest print (GameTDB credit)
    glm::vec4 textFaint();

    //! folder names over the folder icon (the same in both themes: the folder icon is light)
    glm::vec4 labelText();

    //! glow behind folder names over the folder icon
    glm::vec4 labelGlow();

    //! floating bubbles of the background
    glm::vec4 particles();

    //! background of the user picker (r, g, b, a: 0-255)
    void pickerBackground(uint8_t rgba[4]);

    //! Mii placeholder of the user picker (r, g, b, a: 0-255)
    void pickerPlaceholder(uint8_t rgba[4]);
} // namespace Theme
