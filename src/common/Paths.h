#pragma once

//! Where launchiine keeps its files on the SD card. Nothing lies loose in sd:/wiiu/launchiine/:
//!   settings/  what you chose: folders, theme, screens, Wii display options, last title
//!   cache/     what launchiine downloads or builds itself and can rebuild: names, icons,
//!              GameTDB info and covers, update versions (safe to delete)
//!   custom/    what you add: font, music, sounds, your own covers, a wiiutdb.zip
//! Only restore-men.txt stays in sd:/wiiu/launchiine/ for a moment while the original Wii U
//! Menu starts, because the helper plugin looks for it there.
#define LAUNCHIINE_DIR      "fs:/vol/external01/wiiu/launchiine"
#define LAUNCHIINE_SETTINGS LAUNCHIINE_DIR "/settings"
#define LAUNCHIINE_CACHE    LAUNCHIINE_DIR "/cache"
#define LAUNCHIINE_CUSTOM   LAUNCHIINE_DIR "/custom"

namespace Paths {
    //! Moves the files of older versions (all directly in sd:/wiiu/launchiine/) into the
    //! folders above, once, before anything reads them. A file that already exists in its new
    //! place is left as it is.
    void migrate();
} // namespace Paths
