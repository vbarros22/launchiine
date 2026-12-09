#include "CustomFont.h"
#include "fs/FSUtils.h"
#include "utils/logger.h"
#include <cstdlib>
#include <cstring>
#include <ft2build.h>
#include <vector>
#include FT_FREETYPE_H

namespace {
    const char *const FONT_FILES[] = {
            "fs:/vol/external01/wiiu/launchiine/font.ttf",
            "fs:/vol/external01/wiiu/launchiine/font.otf",
            "fs:/vol/external01/wiiu/launchiine/font.ttc",
    };

    //! big enough for fonts with Japanese / Chinese / Korean glyphs (~16 MB)
    constexpr uint32_t MAX_FONT_SIZE = 32 * 1024 * 1024;

    //! the menu needs at least these to be readable
    const char USED_CHARS[] = "AZaz09.";

    //! opened like FreeTypeGX opens it (the last face of the file)
    bool isUsable(const uint8_t *buffer, uint32_t size) {
        FT_Library library = nullptr;
        if (FT_Init_FreeType(&library) != 0) {
            return false;
        }
        bool usable  = false;
        FT_Face face = nullptr;
        if (FT_New_Memory_Face(library, buffer, (FT_Long) size, -1, &face) == 0 && face != nullptr) {
            FT_Long faces = face->num_faces;
            FT_Done_Face(face);
            face = nullptr;
            if (faces > 0 && FT_New_Memory_Face(library, buffer, (FT_Long) size, faces - 1, &face) == 0 && face != nullptr) {
                usable = FT_IS_SCALABLE(face) && face->charmap != nullptr;
                for (const char *c = USED_CHARS; usable && *c != '\0'; c++) {
                    usable = FT_Get_Char_Index(face, (FT_ULong) (unsigned char) *c) != 0;
                }
                FT_Done_Face(face);
            }
        }
        FT_Done_FreeType(library);
        return usable;
    }
    uint32_t readU32(const uint8_t *p) {
        return ((uint32_t) p[0] << 24) | ((uint32_t) p[1] << 16) | ((uint32_t) p[2] << 8) | p[3];
    }

    //! libgui (FreeTypeGX) breaks the wrapping of long texts with fonts that have kerning:
    //! getCharWidth() adds the pair kerning to an uint16_t, so a negative kerning bigger than
    //! a narrow character (",", "-", " ") wraps around to ~65535 and the line is cut there
    //! ("City," / "T-" alone on a line). The kerning is also taken at whatever size the font
    //! was last used with, so it happens only sometimes. FreeTypeGX turns kerning on when the
    //! font has a "kern" table: renaming that table in the font's table list (our copy in
    //! memory, not the file) hides it. Letters are spaced by their own advance instead.
    uint32_t hideKerning(uint8_t *buffer, uint32_t size) {
        std::vector<uint32_t> tables; // offsets of the table lists (several in a .ttc)
        if (size >= 12 && memcmp(buffer, "ttcf", 4) == 0) {
            uint32_t fonts = readU32(buffer + 8);
            for (uint32_t i = 0; i < fonts && 12 + 4 * (uint64_t) i + 4 <= size; i++) {
                tables.push_back(readU32(buffer + 12 + 4 * i));
            }
        } else {
            tables.push_back(0);
        }
        uint32_t hidden = 0;
        for (uint32_t list : tables) {
            if ((uint64_t) list + 12 > size) {
                continue;
            }
            uint32_t count = ((uint32_t) buffer[list + 4] << 8) | buffer[list + 5];
            for (uint32_t i = 0; i < count; i++) {
                uint64_t record = (uint64_t) list + 12 + 16 * (uint64_t) i;
                if (record + 16 > size) {
                    break;
                }
                if (memcmp(buffer + record, "kern", 4) == 0) {
                    memcpy(buffer + record, "kerm", 4); // a tag no font program looks for
                    hidden++;
                }
            }
        }
        return hidden;
    }
} // namespace

bool CustomFont::load(uint8_t **buffer, uint32_t *size) {
    *buffer = nullptr;
    *size   = 0;
    for (const char *path : FONT_FILES) {
        uint8_t *data     = nullptr;
        uint32_t dataSize = 0;
        if (FSUtils::LoadFileToMem(path, &data, &dataSize) < 0 || data == nullptr) {
            continue;
        }
        if (dataSize > MAX_FONT_SIZE) {
            DEBUG_FUNCTION_LINE("Custom font %s is too big (%u bytes), using the built-in font", path, dataSize);
        } else if (!isUsable(data, dataSize)) {
            DEBUG_FUNCTION_LINE("Custom font %s can't be used (not a font, or no Latin letters), using the built-in font", path);
        } else {
            uint32_t hidden = hideKerning(data, dataSize);
            DEBUG_FUNCTION_LINE("Using the custom font %s (%u bytes%s)", path, dataSize, hidden > 0 ? ", kerning off" : "");
            *buffer = data;
            *size   = dataSize;
            return true;
        }
        free(data);
        return false; // the first file found decides, a broken font.ttf does not fall through to font.otf
    }
    return false;
}
