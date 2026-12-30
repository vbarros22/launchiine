# Roadmap

Ideas and requests for the next versions. Not promises – just what's on the list.

## Done in v0.5
- **Your own covers** – any title, homebrew too, from `custom/covers/`.
- **Your own online badge** and a user picker like the Wii U Menu's, with Pretendo detection.
- **RetroArch freeze** when changing core or game – fixed.
- **Late USB titles** (issue #4) – added while the menu runs.

## Done in v0.4
- **Custom font** – `sd:/wiiu/launchiine/font.ttf` instead of the built-in one.
- **Dark theme** – chosen in the ZL menu and remembered.

## To check
- **More than 300 titles** – works with 300+ titles; a tester with 700+ is trying it.
- **Covers for games GameTDB doesn't have** (homebrew, some injects) – e.g. SteamGridDB, which needs an API key per user and HTTPS.

## Next
- **Covers by name** – a picture in `custom/covers/` named like the title on the grid (`RetroArch.png`), not only by title ID.
  Strict matching: the name exactly as the bubble shows it, case ignored, characters a file name can't hold
  (`: / \\ ? * " < > |`) written as `_`. The title ID wins over the name, and a name shared by several titles gives all
  of them that cover. GameTDB is not involved: games keep their GameTDB ID or title ID.
- **Carousel on the TV** – covers in 3D like WiiFlow / Loadiine GX2, the text on a button.
- **SteamGridDB** – optional cover source with your own API key, after GameTDB (issue #5).
- **Your own theme** – a `custom/theme/` folder with your own background image and colors (tiles, name bubble, folder bar),
  maybe also the arrows and the selection, on top of the light and dark themes. Themes made for the original Wii U Menu
  (Themiify, StyleMiiU) can't be used: they patch the menu's own layout files, which launchiine doesn't use.

## Maybe
- Offer the improvements to Maschell's original launchiine.
