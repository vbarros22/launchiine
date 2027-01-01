# libgui (part of launchiine)

This is [libgui](https://github.com/wiiu-env/libgui) by Maschell and Dimok, as of
2022-01-09 (commit 7895e05, the `wiiuenv/libgui:20220109` image launchiine was built with),
GPL-3.0 like launchiine. It is built together with the menu so it can be changed for it.

Changes for launchiine:
- `source/fs` removed: launchiine's own `src/fs/CFile` is used.
- `source/video/CVideo.cpp`: the TV is rendered at the console's resolution (1080p when set)
  with a 1280x720 layout; TV buffers fall back to MEM2.
- Text: see `source/gui/GuiText.cpp` and `source/gui/FreeTypeGX.cpp` (glyphs at each screen's
  own pixel size, no blur).
