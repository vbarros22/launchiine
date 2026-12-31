**Beta** – community continuation of [launchiine by Maschell](https://github.com/wiiu-env/launchiine), a Wii U Menu replacement for Aroma.
Nothing is written to the NAND: deleting `men.rpx` from the SD card brings back the original Wii U Menu.

### Installation
Extract `launchiine-v0.5.zip` to the root of the SD card (or copy `men.rpx` to `sd:/wiiu/environments/aroma/men.rpx` and `launchiine_helper.wps` to `sd:/wiiu/environments/aroma/plugins/`) and start the console as usual.
Coming from an older version: just overwrite the files. Your folders and settings in `sd:/wiiu/launchiine/` are kept; the new `launchiine_helper.wps` plugin is only needed for the *Original Wii U Menu* option.

## Coming in the next version (not released yet)
- **`cache/missing-covers.txt`** (was `cache/covers/missing.txt`) lists the games without a cover with their name, not only their ID.
- **Download versions of disc games** get their info and cover from GameTDB too, found by their game code or by their name without notes like "(DL)" (e.g. Tank! Tank! Tank! from the eShop, listed there as the disc version).
- **3D covers:** the covers are boxes in 3D with their spine, in the TV view and in the carousel, made from GameTDB's full covers in high quality.
- **Covers for folders:** a picture named like the folder in `custom/covers/` (`Homebrew.png`). In the carousel, folders without one are boxes in their color with their icon.
- **Carousel:** left / right go to the previous / next cover, in the carousel's order (they followed the grid before and skipped titles); held, they go faster and faster.
- **Carousel:** the covers in a row in 3D, the selected one big in the middle with its name below, a reflection on the floor – on the TV and the GamePad from the start. ZL menu → *Screens*: carousel on both, grid on both, or grid on the GamePad with the carousel on the TV. ZR shows the description on the TV and the GamePad in every layout (a tap or ZR turns its page), B goes back; L / R jump by letter; on the GamePad a tap moves or starts. X no longer swaps the screens.
- **Covers come faster:** 3D boxes are shown from the front at once, GameTDB's full cover replaces it when it arrives; covers are prepared about 4 times faster. GameTDB's database updates in the background, so the covers on the SD card no longer wait for it; boxes made from your own covers are kept on the SD card too.
- **3D boxes:** the opening side is the blue plastic of a Wii U case, not the picture stretched.
- **No more crackling** of the move sound when left / right are held.
- **Safer menu sound at start and exit:** libgui's audio callback no longer runs before its sound handler exists or while it is deleted (approach from Victor Villacis' fork).
- **Smoother page turns** on the grid; the page sound only when the grid is seen, and only from the GamePad when the TV shows the carousel.
- **More covers for eShop games:** when GameTDB has no cover under a game's own ID (often eShop games, e.g. Axiom Verge), the cover of the same game from another region is used.
- **Your own theme:** images in `custom/theme/` replace launchiine's own (background, tiles, arrows, dialogs, folder bar …), `colors.txt` changes the text colors and the background bubbles.
- **Covers by name:** a cover in `custom/covers/` can be named like the title in the bubble (`RetroArch.png`), not only after the title ID.

## New in v0.5
- **launchiine speaks the console language:** the menu's own texts (dialogs, folder menu, user picker, TV info) follow the language set on the console – English, French, German, Italian, Spanish or Portuguese. Game names and GameTDB descriptions follow it too.
- **Tidy SD card:** everything in `sd:/wiiu/launchiine/` is sorted into `settings/`, `cache/` and `custom/`. Files of older versions are moved automatically on the first start; your own font, music and sounds now go into `custom/`.
- **Your own covers:** a `.png` / `.jpg` named after the title ID in `custom/covers/` gives any title a cover, homebrew and system apps too.
- **Long descriptions turn their pages:** a description that doesn't fit (big fonts like the console's own) is shown page by page, each page for as long as it takes to read it (ZR turns the page right away), then from the start again. The page number is shown below.
- **Descriptions keep their layout:** paragraphs and list items ("Features:", "•") start on their own line instead of running together, and a short tagline in front of a long text is left out.
- **RetroArch no longer freezes when changing core or game:** the console froze the second time RetroArch, started from launchiine, opened a new core or game (or went back to the menu). Every launchiine version had it. The Wii U Menu prepares the update of Health & Safety (the app homebrew runs in) before starting a homebrew; launchiine now does the same.
- **Games on a USB drive no longer go missing:** when the drive wasn't ready yet at startup, part of the library was missing until the next start, and the name and icon caches lost those titles. launchiine now watches the title list for 3 minutes after the start and adds the titles that show up, and keeps every title in its caches (issue #4, thanks ppng222).
- **Your own online badge:** `custom/badges/nintendo.png`, `pretendo.png` or `online.png` (or `.jpg`) replaces the badge for the network the console connects to, with rounded corners.
- **Dark theme:** the page arrows are dark too, and the background no longer shows bands.
- **Any title into the Homebrew or System folder:** Y offers both fixed folders for every title, e.g. The Homebrew Channel (a Wii channel) into Homebrew.
- **New user picker:** looks like the Wii U Menu's: the Miis in tiles with the cyan selection, a *Select this user* bubble, a white panel at the bottom with the Mii, its nickname and the Nintendo Network ID (Pretendo Network ID when Inkay connects to Pretendo), the controls in a tab in the corner.
- **No more update check:** the update notice (orange badge, *Update available*) is gone, and launchiine no longer contacts Nintendo's servers at start. On a console with homebrew, games and their updates are installed together anyway.
- **Original Wii U Menu until restart:** after *Original Wii U Menu* in the ZL menu, leaving a game or homebrew goes back to the original menu, not to launchiine. launchiine comes back when the console restarts (needs the new `launchiine_helper.wps`).

## Known limitations
- The Wii U Menu's own music and sounds are not included (no Nintendo files) – you can add your own.
- Starting a Wii U game shows the system's loading screen before the game's intro.
- No Wara Wara Plaza.
- Some games have no description on GameTDB (a missing cover can be added as your own cover); injects are found by their name, so a name far from the GameTDB title is not found.

Tested on a Wii U with the latest system update and the latest Aroma (November 2026), also together with Pretendo Network / Inkay.

Please report problems with the network log attached – see the README for a one-line log receiver.

*Developed with AI assistance (Claude by Anthropic) and tested on a real console. All credit for launchiine, Aroma, Mocha and libgui goes to Maschell and the wiiu-env contributors.*

Changes of earlier versions: [CHANGELOG.md](https://github.com/vbarros22/launchiine/blob/master/CHANGELOG.md)
