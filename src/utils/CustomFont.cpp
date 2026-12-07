#include "CustomFont.h"
#include "fs/FSUtils.h"
#include "utils/logger.h"
#include <cstdlib>
#include <ft2build.h>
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
            DEBUG_FUNCTION_LINE("Using the custom font %s (%u bytes)", path, dataSize);
            *buffer = data;
            *size   = dataSize;
            return true;
        }
        free(data);
        return false; // the first file found decides, a broken font.ttf does not fall through to font.otf
    }
    return false;
}
