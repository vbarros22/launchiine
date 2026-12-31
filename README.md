## Launchiine (community continuation, v0.5 beta)

A Wii U Menu replacement for [Aroma](https://aroma.foryour.cafe/), based on [launchiine by Maschell](https://github.com/wiiu-env/launchiine).
The original was published as an unfinished work in progress; this fork picks it up and makes it usable day to day.

> **Made with AI, tested on real hardware.** The new code in this fork was written with AI (Claude by Anthropic), directed by vbarros22.
> Every release is tested on a real Wii U before it is published – not only in an emulator.

> **Beta.** It has been tested on one console with ~190 titles (Wii U games, Virtual Console, Wii and GameCube injects and 30+ homebrew apps).
> Nothing is written to the NAND: deleting `men.rpx` from the SD card brings back the original Wii U Menu.

### Screenshots
| | |
|:---:|:---:|
| ![Icon grid, light theme](docs/screenshots/grid-light.png)<br>Icon grid on the GamePad (light theme) | ![Icon grid, dark theme](docs/screenshots/grid-dark.png)<br>Dark theme with folders |
| ![User picker, light theme](docs/screenshots/user-light.png)<br>User picker, like the Wii U Menu | ![User picker, dark theme](docs/screenshots/user-dark.png)<br>Dark theme, your own online badge, Pretendo ID |
| ![Game info with cover](docs/screenshots/tv-info.png)<br>Game info and cover from GameTDB | ![Your own cover](docs/screenshots/custom-cover.png)<br>Your own cover, for homebrew too |
| ![Folder](docs/screenshots/folder.png)<br>Folder with its bar, back tab and wrench | ![Move to a folder](docs/screenshots/move-folder.png)<br>Any title can go to any folder |
| ![Search](docs/screenshots/search.png)<br>Search results with the searched words | ![Wii Remote pointer](docs/screenshots/tv-grid-pointer.png)<br>Grid on the TV with the Wii Remote pointer |
| ![ZL menu](docs/screenshots/menu.png)<br>ZL menu: System Settings, original Wii U Menu, theme | ![GameCube inject](docs/screenshots/inject-info.png)<br>Wii / GameCube injects get covers too |
| ![Long description](docs/screenshots/long-description.png)<br>Long descriptions keep their layout and turn their pages | |

### What changed compared to the original
**Tries to look like the Wii U Menu** (all graphics are new drawings, no Nintendo files are included)
- **Alphabetical order** by full name, system apps first.
- **Console language:** the menu's own texts in French, German, Italian, Spanish or Portuguese, like the console (English otherwise); game names follow the console language too.
- **Dark and white themes:** the white Wii U Menu look or a dark one (background, tiles, name bubble, dialogs and folder bar),
  switched in the ZL menu (B on the main grid with the Wii Remote) and remembered (in `theme.txt`); launchiine restarts with the new look.
- **Every controller:** GamePad (buttons and touch), Wii U Pro Controller, Classic Controller and Wii Remote (with or without Nunchuk, pointer on the TV) – they control the grid wherever it is. The keyboard (search, folder names) works with them too. See [Controls](#controls).
- **Fast start:** names and icons are cached on the SD card; the menu is complete in well under a second.
- Folders with a grid icon and their name, a colored background inside, name bar, folder settings (wrench) and back tab.
- **Folders:** fixed *System* and *Homebrew* folders plus your own folders (create, move titles, rename, delete, change color).
- **Games start with their own intro** (boot image and sound), like in the Wii U Menu.
- Glass tiles, cyan selection with a *Start* band, name bubble over the selected icon; dialogs with a white panel, dark header and glossy buttons.
- **Homebrew:** `.rpx` / `.wuhb` apps from `sd:/wiiu/apps` show up and start like in the original menu
  (needs the [homebrew_on_menu](https://github.com/wiiu-env/homebrew_on_menu_plugin) plugin, included in Aroma).
- **Menu sounds** (own ones, each replaceable) and your own background music – see [Music and sounds](#music-and-sounds).
- **Search** (+ button): matches words in the short and the full name, ignores case, accents and punctuation,
  also finds titles inside folders. A bar at the bottom shows the searched words, B or the back tab leaves the search.
- **Stability:** fixed the random freezes and crashes (threading in the icon loader, GPU commands sent from a second thread,
  GUI objects deleted on another thread, file reads overwriting neighbouring memory, a hang on exit).
- **Switch screens** (X or the button top right), like the Wii U Menu: the icon grid on the TV and the game info
  on the GamePad, for playing with a Pro Controller or Wii Remote. The choice is remembered.
- The menu opens on the last started title (inside its folder if needed).
- The TV is rendered at the console resolution (1080p when set).
- The user's Mii in the top left corner: tap it or press - to switch users; without a default account launchiine asks at boot.
- **TV view:** the selected game's cover, publisher, year, genre, players and official description
  from [GameTDB](https://www.gametdb.com) (console language, English where there is no translation).
  A description longer than the screen turns its pages by itself, or with ZR (page number at the bottom).
  Downloaded once and kept on the SD card.
  Homebrew, system apps and games without a cover show their icon.
- **3D covers:** the covers are boxes in 3D, with their spine, on the TV view and in the carousel – made from GameTDB's full covers
  (back, spine and front), or from the front with a plain spine. Kept in `cache/covers3d/`.
- **Carousel** (the start; ZL menu → *Screens*): the covers in a row in 3D, the selected one big in the middle, with its name below –
  on the TV and the GamePad, or on the TV with the grid on the GamePad, or the grid with the game info on the TV like before.
  Left / right go through the covers in their order (held, faster and faster), L / R jump to the next / previous letter.
  On the GamePad a tap on the left or right moves one cover, a tap in the middle starts it. ZR shows the description, B goes back to the carousel.
  Folders are boxes in their color with their icon, or show a cover of their own.
- **Wii and GameCube games:** Wii and GameCube injects get high quality covers and info from GameTDB, found by their name.
- **Your own covers:** a picture in `custom/covers/` gives any title a cover, homebrew too – see [Your own covers](#your-own-covers).
- **Your own font:** a `font.ttf` in `custom/` replaces the built-in font – see [Your own font](#your-own-font).
- **Your own theme:** your own background, tiles, arrows and colors from `custom/theme/` – see [Your own theme](#your-own-theme).
- ZL opens a small menu: System Settings, the **original Wii U Menu** or the other theme.
  The original menu needs the included `launchiine_helper.wps` plugin (in `wiiu/environments/aroma/plugins/`):
  launchiine steps aside and the original menu stays (also after leaving a game or homebrew)
  until the console restarts. At the next boot the plugin brings launchiine back.

### Installation
1. Download the latest release from the [Releases page](https://github.com/vbarros22/launchiine/releases).
2. Extract `launchiine-<version>.zip` to the root of the SD card, or copy `men.rpx` to `sd:/wiiu/environments/aroma/men.rpx`
   and `launchiine_helper.wps` to `sd:/wiiu/environments/aroma/plugins/`.
3. Start the console as usual; launchiine shows up instead of the Wii U Menu.

Use a 2024 or newer Aroma: the GamePad's Quick Start Menu and external storage are handled by Aroma's
[AutobootModule](https://github.com/wiiu-env/AutobootModule), and older versions had problems with the Quick Start Menu.

Development builds of every commit are available as the `men-rpx` artifact in the Actions tab.

To go back to the original menu, delete (or rename) `men.rpx`.

### Tested on
- Wii U with the latest system update, latest Aroma (November 2026), games on internal memory and USB.
- Up to three user accounts, and by testers with more than 300 titles.
- Works together with [Pretendo Network](https://pretendo.network) / Inkay.

### Controls
There are no button hints on screen, like in the Wii U Menu – only the switch button shows its button (X, or 1 when a Wii Remote was used last).

| GamePad / Pro Controller / Classic Controller | Wii Remote | Action |
|---|---|---|
| D-pad / left stick / touch | D-pad / Nunchuk stick / pointer | Select |
| A (or tap the selected icon) | A | Start the title / open the folder |
| B (or the back tab) | B | Leave the folder or the search / close a dialog |
| Y | 2 | Move the selected title (to a folder, the main grid or a new folder); on a folder: folder settings |
| X (or the button top right) | 1 | Grid and game info (ZL → Screens): switch screens – grid on the TV, game info on the GamePad (remembered) |
| L / R | - / + | Previous / next page; carousel on the GamePad: next / previous letter |
| + | – | Search (empty search shows everything again) |
| - (or tap the Mii) | – | Choose the user |
| ZR | – | Carousel: the description of the selected title (B goes back); in the description its next page (the pages also turn by themselves) |
| ZL | B (on the main grid) | Menu: System Settings / original Wii U Menu / Screens / theme; inside a folder also its settings (like the wrench) |
| HOME | HOME | Wii U HOME Menu (from the system, e.g. to pair controllers) |

**Pairing new controllers** (Wii Remote, Pro Controller): press HOME to open the Wii U HOME Menu, choose *Controller Settings* → *Pair* and press the SYNC button on the controller, like on the original menu. Launchiine has no pairing screen of its own.

Wii games (Wii Virtual Console and injects) ask for the display option before they start, like in the Wii U Menu: GamePad as a controller, TV only, TV and GamePad, or GamePad only. The last choice of every game is remembered.

### Music and sounds
- **Music:** put your own `music.ogg`, `music.mp3` or `music.wav` in `sd:/wiiu/launchiine/custom/` (if there are several, they are tried in that order). It loops while the menu is open. At most 5 MB (bigger files are ignored); `.ogg` is the lightest to play.
- **Sounds:** the built-in sounds are own, synthesized ones. Any of them can be replaced with a file in `sd:/wiiu/launchiine/custom/sounds/` (`.mp3` or `.ogg`, at most 2 MB each; `.wav` and sounds shorter than about half a second may only play once – add some silence at the end):

| File | Plays when |
|---|---|
| `select` | the selection moves |
| `page` | the page changes |
| `folder` | a folder opens |
| `back` | a folder closes / a dialog is cancelled |
| `launch` | a title is started |
| `menu` | a dialog opens |
| `open` | a dialog option is chosen |
| `error` | something didn't work |

- **Games:** like the Wii U Menu, a game starts with its own boot image and boot sound.

### Your own font
Put a `font.ttf` (or `font.otf` / `font.ttc`) in `sd:/wiiu/launchiine/custom/` and restart the menu. It must have at least the Latin letters and digits, otherwise (or if the file is broken) the built-in font is used. Letters missing in your font are left out of names, so use a font that covers the languages of your game names. At most 32 MB. The font's kerning is not used (the GUI library wraps long texts wrongly with it), so letters are spaced a little wider than in other programs.

### Your own covers
Put a `.png` or `.jpg` in `sd:/wiiu/launchiine/custom/covers/` named after the title ID (for example `0005000F92533096.png`)
to give any title a cover: homebrew, system apps, injects or a game whose GameTDB cover you don't like. For a game, its GameTDB ID works too (`ASVE52.jpg`).
The name of the title works too, exactly as the bubble shows it (`RetroArch.png`, `The Homebrew Channel.jpg`); upper or lower case
doesn't matter, and characters a file name can't hold (`: / \ ? * " < > |`) are written as `_` (`Batman_ Arkham Origins.png`).
The title ID comes first, then the GameTDB ID, then the name; titles with the same name all get that cover.
Folders get a cover the same way, named like the folder (`Homebrew.png`, `Emulators.jpg`); restart the menu after renaming a folder.
Your cover is used instead of GameTDB's; restart the menu after adding one. The title ID of a title is in the log when you start it (`Tried to launch …`).
It is shown as big as a GameTDB cover: any other shape is cut to the shape of a Wii U case (keeping the middle), so a portrait image about 480 × 680 pixels looks best.

### Your own theme
Put images in `sd:/wiiu/launchiine/custom/theme/` to replace launchiine's own: a file with the name of a built-in image
(`.png` or `.jpg`) is used instead of it, in both themes. `dark_<name>` is used only in the dark theme. Restart the menu after a change.
The built-in images are in [data/images](data/images) – use them as templates and keep their size (the background is stretched
to the screen, so any 16:9 picture works, 1920 × 1080 is best). The most useful ones:

| File | What it is |
|---|---|
| `background.png` | background of every screen |
| `tile.png`, `tileSelected.png` | the glass tile behind every icon, and the selected one |
| `leftArrow.png`, `rightArrow.png` | page arrows |
| `folderBar.png`, `folderBack.png` | bar at the bottom of a folder, and its back tab |
| `dialogRow.png`, `dialogSelect.png` | rows of the dialogs, and the selected row |
| `userPanel.png`, `userTab.png` | panel and button tab of the user picker |

Colors go in `custom/theme/colors.txt` (both themes) or `dark_colors.txt` (dark theme only), one per line as `#RRGGBB`
(or `#RRGGBBAA`):

```
text-strong = #FFFFFF
text = #E0E0E0
text-muted = #A0A0A0
text-faint = #808080
folder-name = #202020
folder-name-glow = #FFFFFF
bubbles = none
user-picker-background = #101418
```

`text-strong` is used for names and titles, `text` for descriptions, `text-muted` for the second line of the TV view, `text-faint`
for the smallest print; `bubbles` are the floating bubbles of the background (`none` hides them). An image or color
that can't be read is left out, and the log says why. Themes made for the original Wii U Menu (Themiify, StyleMiiU)
can't be used: they change the menu's own files, which launchiine doesn't use.

### Your own online badge
The small badge on a Mii with a linked online account is launchiine's own design. To use another picture, put a square `.png` or `.jpg`
in `sd:/wiiu/launchiine/custom/badges/`: `nintendo.png` is used when the console connects to Nintendo Network,
`pretendo.png` when Inkay connects it to Pretendo Network and `online.png` with OpenPak. The ID label in the user picker
follows the network too (*Pretendo Network ID* with Pretendo). Its corners are rounded like the built-in badge. Network logos are not included: they belong to their owners.

### Files on the SD card
Everything lives in `sd:/wiiu/launchiine/`, sorted into three folders. Files of older versions are moved there automatically.

`settings/` – what you chose:
- `folders.txt` – your folders, their colors and which titles were moved
- `theme.txt` – light or dark theme
- `screens.txt` – screen layout (X choice)
- `wiidisplay.txt` – last display option of every Wii game
- `lastTitle.txt` – last started title
- `accountChosen.txt` – remembers that the user was already chosen since the console was turned on

`cache/` – what launchiine downloads or builds itself (safe to delete, it is rebuilt):
- `names.txt`, `icons.bin` – title names and icons
- `gamedb8.txt` – GameTDB info of your games
- `covers3d/` – the 3D covers (boxes)
- `covers/` – downloaded covers (about 600 KB each)
- `missing-covers.txt` – the games GameTDB has no cover for (ID, date and the name as the menu shows it), asked again after a week

`custom/` – what you add (all optional):
- `font.ttf` / `font.otf` / `font.ttc` – your own font
- `music.ogg` / `music.mp3` / `music.wav` – your own background music
- `sounds/` – your own menu sounds
- `covers/` – your own covers
- `badges/` – your own online badge (`nintendo.png`, `pretendo.png`, `online.png`)
- `wiiutdb.zip` – the GameTDB database copied by hand, if the console cannot download it

`restore-men.txt` only exists in `sd:/wiiu/launchiine/` while the original Wii U Menu is in use (until the console restarts).

### Known limitations
Things launchiine itself doesn't do (yet):
- No Wara Wara Plaza; the TV shows the selected game's info instead.
- Some games have no description on GameTDB, especially eShop titles (a missing cover can be added as
  [your own cover](#your-own-covers)). Wii / GameCube injects are looked up by their name, so a name far from
  the GameTDB title is not found.
- Starting a Wii U game shows the system's loading screen before the game's intro.

### Roadmap
Planned and requested features are in [ROADMAP.md](ROADMAP.md).

### Reporting problems
Launchiine logs over the network (UDP port 4405, the usual Aroma logging). Please attach the log when reporting a freeze.
A PowerShell one-liner that receives and saves it:
```
$u = New-Object System.Net.Sockets.UdpClient 4405; $ep = New-Object System.Net.IPEndPoint ([System.Net.IPAddress]::Any, 0); while ($true) { $l = [Text.Encoding]::UTF8.GetString($u.Receive([ref]$ep)); $l; Add-Content "$env:USERPROFILE\Downloads\launchiine-log.txt" $l }
```
Builds made with `make VERBOSE=1` additionally log every title, texture and a render heartbeat.

### Building
With Docker (nothing else needed on the host):
```
# Build docker image (only needed once)
docker build . -t launchiine-builder

# make
docker run -it --rm -v ${PWD}:/project launchiine-builder make

# verbose logging build
docker run -it --rm -v ${PWD}:/project launchiine-builder make VERBOSE=1

# make clean
docker run -it --rm -v ${PWD}:/project launchiine-builder make clean
```
Without Docker: install [wut](https://github.com/devkitPro/wut) and [libgui](https://github.com/wiiu-env/libgui), then run `make`.

### Credits
- [Maschell](https://github.com/Maschell) – original launchiine, Aroma, Mocha, libgui and most of the Wii U homebrew environment
- Dimok – the original libgui / GUI code this is built on
- Continuation by vbarros22: direction, decisions, testing on a real Wii U and releases.
- The new code of this continuation was written with AI – Claude by Anthropic – under that direction. Each change was built by the CI and tested on real hardware before it went into a release.
