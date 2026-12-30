**Beta** – community continuation of [launchiine by Maschell](https://github.com/wiiu-env/launchiine), a Wii U Menu replacement for Aroma.
Nothing is written to the NAND: deleting `men.rpx` from the SD card brings back the original Wii U Menu.

### Installation
Extract `launchiine-v0.4.zip` to the root of the SD card (or copy `men.rpx` to `sd:/wiiu/environments/aroma/men.rpx` and `launchiine_helper.wps` to `sd:/wiiu/environments/aroma/plugins/`) and start the console as usual.
Coming from an older version: just overwrite the files. Your folders and settings in `sd:/wiiu/launchiine/` are kept; the new `launchiine_helper.wps` plugin is only needed for the *Original Wii U Menu* option.

## Coming in the next version (not released yet)
- **Tidy SD card:** everything in `sd:/wiiu/launchiine/` is sorted into `settings/`, `cache/` and `custom/`. Files of older versions are moved automatically on the first start; your own font, music and sounds now go into `custom/`.
- **Your own covers:** a `.png` / `.jpg` named after the title ID in `custom/covers/` gives any title a cover, homebrew and system apps too.
- **Menu texts in the console language:** French, German, Italian, Spanish and Portuguese.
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

## New in v0.4
- **Dark theme:** ZL menu → *Dark theme* (B on the main grid with the Wii Remote). Launchiine restarts with dark backgrounds, tiles, bubbles, dialogs and folder bar; *Light theme* switches back.
- **Your own font:** `font.ttf` (or `.otf` / `.ttc`) in `sd:/wiiu/launchiine/`. A broken file or a font without Latin letters is ignored.
- **Covers GameTDB doesn't have** are remembered for a week instead of being asked for again (up to 21 requests per game) at every start.
- **Long descriptions** use the space down to the bottom of the screen: with a wider font (your own `font.ttf`) the text was cut off with "..." too early.
- **Fewer SD card reads:** the covers of the page and the two next to it now all fit in memory, so paging back and forth no longer reads the same covers again.

## New in v0.3.3
Fixes from the first tester feedback.

- **Changing pages from any row:** right on the right column (and left on the left column) now reaches the next page from every row. Before, it only worked from the top row when the next page had fewer titles – often the last page.
- **Wii Remote pointer:** with the grid on the GamePad, the TV only shows the game info, so the pointer had nothing to click there and A started the game selected on the GamePad. A with the pointer on the TV now brings the grid to the TV, where the pointer selects and starts titles.
- **Wii Remote menu:** HOME opens the system's HOME Menu (the system keeps that button), so **B on the main grid** now opens the launchiine menu (System Settings, original Wii U Menu). In a folder or a search B still goes back.
- **Search bar:** while a search is shown, the bar at the bottom shows the searched words in quotes with a back tab, like in a folder. B or the back tab leaves the search and keeps the selected title (before, the only way out was an empty search).
- **L / R no longer get stuck:** after L went to the first page (or R to the last one), the next press was ignored, which looked like L had stopped working. The same happened to the back tab of folders. Both fixed – this bug came from the original launchiine.
- **Info screen:** an empty icon tile could show over the cover for a moment; the icon is now hidden whenever a cover is shown.
- **Pairing controllers:** the README explains it – HOME → *Controller Settings* → *Pair*, like on the original menu.

## New in v0.3.2
### Wii and GameCube games
- **Display option like the Wii U Menu:** Wii Virtual Console titles and injects (also GameCube games through Nintendont) ask how to play before they start – GamePad as a controller, TV only, TV and GamePad, or GamePad only. The last choice of every game is remembered.
- **Covers and info for injects:** GameCube games are found on GameTDB now (the database is downloaded with GameCube and WiiWare games), with high quality covers; names are compared word by word, so small differences ("Zero" / "0", roman numbers, missing words) don't matter.

### Pro Controller, Classic Controller and Wii Remote
- **Wii U Pro Controller and Classic Controller:** all buttons and both sticks work, everywhere – the grid, folders, dialogs, the keyboard.
- **Wii Remote** (with or without Nunchuk), buttons like in the Wii U Menu: 1 switches the screens, 2 moves a title / creates a folder, - and + change the page. The pointer works on the TV (new pointer graphics).
- The wireless controllers control the grid wherever it is (GamePad or TV).
- The **keyboard** (search, folder names) can be used with the controller that opened it, on the TV; B closes it.
- **Folder settings** are in the ZL menu inside a folder, for controllers that can't tap the wrench.
- No button hints on screen anymore, like in the Wii U Menu – the switch button shows its button (X, or 1 for the Wii Remote). The controls are in the README.

### Sounds and starting games
- **Menu sounds:** own, synthesized sounds for moving the selection, changing pages, folders, dialogs. Each one can be replaced with your own file in `sd:/wiiu/launchiine/sounds/`.
- **Your own music:** `music.mp3`, `music.ogg` or `music.wav` (up to 5 MB) in `sd:/wiiu/launchiine/`.
- **Games start with their own intro** like in the Wii U Menu: boot image with its animation and the boot sound.

### Fixes
- On the TV the folder bar stayed on screen, folders opened and closed again with the Pro Controller, a moved title stayed outside its folder and the Homebrew folder looked empty – all fixed.
- X (switch screens) always brings the game info back to the TV; the ZR mirror mode is gone.
- The Wii / GameCube database download is no longer cut off after 2 minutes.

## Changes in v0.3 / v0.3.1 (since v0.2.1)

### Looks like the Wii U Menu
All graphics are new drawings, no Nintendo files are included.
- **Light theme** like the original: bright background with floating bubbles, glass tiles behind every icon, cyan selection frame with a *Start* band.
- **Name bubble** over the selected icon (below it on the top row) instead of a title bar.
- **Paging like the original:** the neighbouring pages peek in at the screen edges, big white page arrows, page dots and eased scrolling.
- **Folders like the original:** folder icon in the folder color with a 3x3 grid and the folder's name, colored background inside the folder, name bar at the bottom with a settings (wrench) and a back tab.
- **Dialogs like the original:** white panel, dark header, glossy options with selection brackets and a *Back* button; light user picker.
- **Your Mii** in the top left corner in a glass tile, with a badge for accounts linked to an online network (Nintendo Network / Pretendo).
- **Sharper on the TV:** rendered at the console's resolution (1080p when set) with higher resolution tiles; the GamePad layout stays the same.
- Button hints at the bottom of the GamePad: *A Open · B Back · Y Move / New folder · + Search · X Screens · - User · L/R Pages · ZL Menu* (removed again in v0.3.2, like the Wii U Menu).

### TV view with game info (new)
- The TV shows the selected game's **cover, title, publisher, year, genre, players and official description** from [GameTDB](https://www.gametdb.com), in the console language with English filling in missing translations.
- Downloaded once and kept on the SD card (`sd:/wiiu/launchiine/`); covers of the pages around the selection are kept in memory, so they show up almost instantly.
- eShop games are found by their short GameTDB id; Virtual Console injects are looked up by name.
- Homebrew, system apps and games without a cover show their icon instead.
- Smooth: the background and texts are drawn once and reused, no stutter while browsing or changing pages.

### Switch screens (new)
- **X** or the new button in the top right corner swaps the screens like the Wii U Menu: the icon grid on the TV and the game info on the GamePad – for playing with a Pro Controller or Wii Remote.
- The choice is remembered across restarts.

### New features
- **User folders:** create your own folders, move titles in and out with Y, rename, delete and **change the folder color**. The fixed *System* and *Homebrew* folders stay.
- **Accounts (experimental):** the current user's Mii on screen, a user picker (- or a tap on the Mii) and the question at boot when the console has no default account. Only tested with a single account – please report how it works for you.
- **Game update notice:** launchiine checks Nintendo's title version list; titles with a newer update get an orange badge and *Update available* (only announced, not downloaded).
- **Original Wii U Menu:** ZL opens a small menu with *System Settings* and *Original Wii U Menu*. The original menu starts once; the included `launchiine_helper.wps` plugin brings launchiine back for the next start.
- **Touch:** tap an icon to select it, tap the selected icon to open it; folder buttons and dialogs work by touch.
- Works with the GamePad's **Quick Start Menu** (handled by Aroma).

### Faster and more stable
- **Icon cache** on the SD card (in addition to the name cache): the menu is complete in well under a second; cached icons are checked against the real files in the background.
- The hidden screen is no longer drawn, and slow frames are written to the network log to track down stutter.
- Fixed the frame timing of the main loop.
- Faster SD card reads (large blocks).

### Removed
- The settings tab (gear) – ZL opens the menu instead, the corner now belongs to the Mii.

## Already in v0.2.1 (since Maschell's WIP)
- Fixed the random freezes and crashes (icon loader threading, GPU commands from a second thread, GUI objects deleted on another thread, file reads overwriting neighbouring memory, hangs on exit).
- GamePad controls (D-pad / left stick, A, L/R pages); alphabetical order by full name, system apps first.
- Fixed *System* and *Homebrew* folders; homebrew from `sd:/wiiu/apps` (`.rpx` / `.wuhb`) via Aroma's homebrew_on_menu plugin.
- Search (+): short and full names, ignores case, accents and punctuation, also finds titles inside folders.
- Names cached on the SD card; opens on the last started title; names in the console language.

### Known limitations
- The Wii U Menu's own music and sounds are not included (no Nintendo files) – you can add your own.
- Starting a Wii U game shows the system's loading screen before the game's intro.
- No Wara Wara Plaza.
- Some games have no cover or description on GameTDB; injects are found by their name, so a name far from the GameTDB title is not found.
- Updates are only announced, not downloaded.

Tested on a Wii U with the latest system update and the latest Aroma (November 2026), also together with Pretendo Network / Inkay.

Please report problems with the network log attached – see the README for a one-line log receiver.

*Developed with AI assistance (Claude by Anthropic) and tested on a real console. All credit for launchiine, Aroma, Mocha and libgui goes to Maschell and the wiiu-env contributors.*
