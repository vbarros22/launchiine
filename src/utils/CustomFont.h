#pragma once

#include <cstdint>

//! Your own font from the SD card: sd:/wiiu/launchiine/font.ttf (or .otf / .ttc).
//! libgui's FreeTypeGX does not check the font at all (an unreadable file would crash the
//! menu), so the file is opened with FreeType first and only used when it is a scalable
//! font with the basic Latin letters and digits. Otherwise the built-in font is used.
namespace CustomFont {
    //! true and a buffer from memalign() (keep it while the font is in use, free() it after)
    //! when a usable font was found; false and nothing allocated otherwise
    bool load(uint8_t **buffer, uint32_t *size);
} // namespace CustomFont
