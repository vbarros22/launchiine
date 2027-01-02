/****************************************************************************
 * Copyright (C) 2015 Dimok
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 ****************************************************************************/
#include "Application.h"
#include "common/common.h"
#include "game/Folders.h"
#include "gui/GameIcon.h"
#include "utils/logger.h"
#include <algorithm>
#include <cmath>
#include <coreinit/cache.h>
#include <gui/GuiController.h>
#include <gui/GuiIconGrid.h>
#include <gui/video/CVideo.h>
#include <gx2/registers.h>
#include <map>

GuiIconGrid::GuiIconGrid(int32_t w, int32_t h, uint64_t GameIndex, bool sortByName)
    : GuiTitleBrowser(w, h, GameIndex),
      particleBgImage(w, h, 50, 60.0f, 90.0f, 0.6f, 1.0f), folderTint(w, h, (GX2Color){255, 255, 255, 255}), buttonClickSound(Resources::GetSound("button_click.mp3")),
      gameTitle((char *) nullptr, 30, glm::vec4(0.32f, 0.31f, 0.31f, 1.0f)), bubbleText((char *) nullptr, 34, glm::vec4(0.27f, 0.27f, 0.27f, 1.0f)), startText("Start", 26, glm::vec4(1.0f)),
      folderBarText((char *) nullptr, 26, glm::vec4(0.32f, 0.31f, 0.31f, 1.0f)),
      touchTrigger(GuiTrigger::CHANNEL_1, GuiTrigger::VPAD_TOUCH),
      wpadTouchTrigger(GuiTrigger::CHANNEL_2 | GuiTrigger::CHANNEL_3 | GuiTrigger::CHANNEL_4 | GuiTrigger::CHANNEL_5, GuiTrigger::BUTTON_A),
      leftTrigger(GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_LEFT | GuiTrigger::STICK_L_LEFT, true),
      rightTrigger(GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_RIGHT | GuiTrigger::STICK_L_RIGHT, true),
      downTrigger(GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_DOWN | GuiTrigger::STICK_L_DOWN, true), upTrigger(GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_UP | GuiTrigger::STICK_L_UP, true),
      buttonATrigger(GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_A, true), buttonLTrigger(GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_L, true),
      buttonRTrigger(GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_R, true),
      buttonBTrigger(GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_B, true),
      buttonYTrigger(GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_Y, true),
      backButton(w, h), folderToggleButton(w, h), leftButton(w, h), rightButton(w, h), downButton(w, h), upButton(w, h), launchButton(w, h),
      arrowRightImageData(Resources::GetImageData("rightArrow.png")), arrowLeftImageData(Resources::GetImageData("leftArrow.png")), arrowRightImage(arrowRightImageData),
      arrowLeftImage(arrowLeftImageData), arrowRightButton(arrowRightImage.getWidth(), arrowRightImage.getHeight()), arrowLeftButton(arrowLeftImage.getWidth(), arrowLeftImage.getHeight()),
      noIcon(Resources::GetFile("noGameIcon.png"), Resources::GetFileSize("noGameIcon.png"), GX2_TEX_CLAMP_MODE_MIRROR),
      emptyIcon(Resources::GetFile("iconEmpty.png"), Resources::GetFileSize("iconEmpty.png"), GX2_TEX_CLAMP_MODE_MIRROR) {

    //! light background with soft controller shapes, like the Wii U Menu
    backgroundData  = Resources::GetImageData("background.jpg");
    backgroundImage = new GuiImage(backgroundData);
    backgroundImage->setScaleX((float) w / backgroundImage->getWidth());
    backgroundImage->setScaleY((float) h / backgroundImage->getHeight());
    backgroundImage->setParent(this);
    particleBgImage.setParent(this);
    //! inside a folder the whole screen takes on the folder's color
    folderTint.setParent(this);
    folderTint.setAlpha(0.0f);

    loadDecorations();
    //! GameIndex is the title id to select once the list is loaded
    setSelectedGame(GameIndex);
    listOffset          = 0;
    targetLeftPosition  = 0;
    currentLeftPosition = 0;

    leftButton.setTrigger(&leftTrigger);
    leftButton.clicked.connect(this, &GuiIconGrid::OnLeftClick);
    this->append(&leftButton);

    rightButton.setTrigger(&rightTrigger);
    rightButton.clicked.connect(this, &GuiIconGrid::OnRightClick);
    this->append(&rightButton);

    downButton.setTrigger(&downTrigger);
    downButton.clicked.connect(this, &GuiIconGrid::OnDownClick);
    this->append(&downButton);

    upButton.setTrigger(&upTrigger);
    upButton.clicked.connect(this, &GuiIconGrid::OnUpClick);
    this->append(&upButton);

    launchButton.setTrigger(&buttonATrigger);
    launchButton.setSoundClick(buttonClickSound);
    launchButton.clicked.connect(this, &GuiIconGrid::OnLaunchClick);
    this->append(&launchButton);

    backButton.setTrigger(&buttonBTrigger);
    backButton.clicked.connect(this, &GuiIconGrid::OnBackClick);
    this->append(&backButton);

    folderToggleButton.setTrigger(&buttonYTrigger);
    folderToggleButton.clicked.connect(this, &GuiIconGrid::OnFolderToggleClick);
    this->append(&folderToggleButton);

    //! the textures are 1.5x the layout size (sharp on a 1080p TV)
    arrowLeftImage.setScale(TEXTURE_TO_LAYOUT);
    arrowRightImage.setScale(TEXTURE_TO_LAYOUT);
    arrowLeftButton.setSize(arrowLeftImage.getWidth() * TEXTURE_TO_LAYOUT, arrowLeftImage.getHeight() * TEXTURE_TO_LAYOUT);
    arrowRightButton.setSize(arrowRightImage.getWidth() * TEXTURE_TO_LAYOUT, arrowRightImage.getHeight() * TEXTURE_TO_LAYOUT);
    //! the arrows are drawn by draw() on top of everything, without depth: drawn by the
    //! button, the icons of the next page (which write depth) showed through them
    arrowLeftImage.setParent(&arrowLeftButton);
    arrowLeftButton.setEffectGrow();
    arrowLeftButton.setPosition(22, 4);
    arrowLeftButton.setAlignment(ALIGN_LEFT | ALIGN_MIDDLE);
    arrowLeftButton.setTrigger(&touchTrigger);
    arrowLeftButton.setTrigger(&wpadTouchTrigger);
    arrowLeftButton.setTrigger(&buttonLTrigger);
    arrowLeftButton.setSoundClick(buttonClickSound);
    arrowLeftButton.clicked.connect(this, &GuiIconGrid::OnLeftArrowClick);

    append(&arrowLeftButton);

    arrowRightImage.setParent(&arrowRightButton);
    arrowRightButton.setEffectGrow();
    arrowRightButton.setPosition(-22, 4);
    arrowRightButton.setAlignment(ALIGN_RIGHT | ALIGN_MIDDLE);
    arrowRightButton.setTrigger(&touchTrigger);
    arrowRightButton.setTrigger(&wpadTouchTrigger);
    arrowRightButton.setTrigger(&buttonRTrigger);
    arrowRightButton.setSoundClick(buttonClickSound);
    arrowRightButton.clicked.connect(this, &GuiIconGrid::OnRightArrowClick);
    append(&arrowRightButton);

    //! the page on screen and the edges of the pages next to it (and both while scrolling)
    for (int i = 0; i < MAX_COLS * MAX_ROWS * 4; i++) {
        GameIcon *image = new GameIcon(&emptyIcon);
        image->setTileOnly(true);
        emptyIcons.push_back(image);
        GuiButton *button = new GuiButton(emptyIcon.getWidth(), emptyIcon.getHeight());
        button->setImage(image);
        button->setPosition(0, 0);
        //button->setEffectGrow();
        button->setTrigger(&touchTrigger);
        emptyButtons.push_back(button);
    }

    //! messages ("Moved out of the folder", "No matches") at the bottom; the name of the
    //! selected title is in the bubble over it
    gameTitle.setPosition(0, -300);
    gameTitle.setText("");
    append(&gameTitle);

    //! text is sharp on both screens: libgui/README.md
    bubbleText.setMaxWidth(BUBBLE_MAX_TEXT, GuiText::DOTTED);
    folderBarText.setMaxWidth(560, GuiText::DOTTED);
    //! white with a dark teal outline, like "Iniciar" in the Wii U Menu
    startText.setParent(this);
    startText.setOutline(1.4f, glm::vec4(0.03f, 0.25f, 0.31f, 0.9f));
    //! white names with a dark drop shadow (a second, dark copy drawn first, a bit lower)
    for (int i = 0; i < 2; i++) {
        for (GuiText *label : {&folderLabels[i], &folderLabelShadows[i]}) {
            label->setFontSize(26);
            label->setMaxWidth(124, GuiText::WRAP);
            label->setParent(this);
        }
        folderLabels[i].setColor(glm::vec4(1.0f));
        folderLabelShadows[i].setColor(glm::vec4(0.12f, 0.12f, 0.12f, 1.0f));
        folderLabelShadows[i].setBlurGlowColor(4.0f, glm::vec4(0.1f, 0.1f, 0.1f, 0.85f));
    }

    //! back to the main grid: the round corner at the bottom left (B does the same)
    cornerBackButton.setSize(150, 100);
    cornerBackButton.setImage(&cornerImage);
    cornerBackButton.setIcon(&backIconImage);
    cornerBackButton.setAlignment(ALIGN_LEFT | ALIGN_BOTTOM);
    cornerBackButton.setTrigger(&touchTrigger);
    cornerBackButton.setTrigger(&wpadTouchTrigger);
    cornerBackButton.setSoundClick(buttonClickSound);
    cornerBackButton.clicked.connect(this, &GuiIconGrid::OnBackClick);
    cornerBackButton.setVisible(false);
    append(&cornerBackButton);
}

//! page dots, name bubble, folder bar: own drawings (tools/gen_menu_assets.py)
void GuiIconGrid::loadDecorations() {
    auto load = [this](const char *name, GuiImageData *&data, GuiImage *&image) {
        data  = Resources::GetImageData(name);
        image = new GuiImage(data);
        image->setScale(TEXTURE_TO_LAYOUT);
        image->setParent(this);
        attachSmall(image, name);
    };
    load("pageDot.png", dotData, dotImage);
    load("pageDotActive.png", dotActiveData, dotActiveImage);
    load("bubbleLeft.png", bubbleLeftData, bubbleLeft);
    load("bubbleMid.png", bubbleMidData, bubbleMid);
    load("bubbleRight.png", bubbleRightData, bubbleRight);
    load("bubblePointerDown.png", bubbleDownData, bubbleDown);
    load("bubblePointerUp.png", bubbleUpData, bubbleUp);
    load("folderBarLeft.png", barLeftData, barLeft);
    load("folderBarMid.png", barMidData, barMid);
    load("folderBarRight.png", barRightData, barRight);

    //! the white pieces floating in the background, like in the Wii U Menu (the menu's button
    //! and icon symbols as thick white plates): they drift slowly and rock a little; near ones
    //! are bigger, faster and fainter. They never pass through each other.
    const char *kinds[BG_KINDS] = {"bg_coinA.png", "bg_coinB.png", "bg_coinX.png", "bg_coin2.png", "bg_pillL.png", "bg_pillR.png", "bg_home.png",
                                   "bg_gamepad.png", "bg_remote.png", "bg_dpad.png", "bg_globe.png", "bg_bubble.png", "bg_bubbleLines.png", "bg_wrench.png",
                                   "bg_hand.png", "bg_back.png", "bg_diamondX.png", "bg_bag.png", "bg_screen.png", "bg_at.png"};
    for (int i = 0; i < BG_KINDS; i++) {
        load(kinds[i], bgObjectData[i], bgObjectImage[i]);
    }
    for (int i = 0; i < BG_OBJECTS; i++) {
        BgObject &o = bgObjects[i];
        o.kind      = i % BG_KINDS;
        float depth = bgRandom(0.0f, 1.0f); // 0 far, 1 near
        o.scale     = (0.55f + depth * 0.75f) * TEXTURE_TO_LAYOUT;
        o.radius    = 46.0f * o.scale / TEXTURE_TO_LAYOUT;
        o.alpha     = 0.95f - depth * 0.35f;
        o.vx        = bgRandom(0.10f, 0.22f) * (0.6f + depth);
        o.vy        = bgRandom(-0.10f, 0.10f) * (0.6f + depth);
        o.phase     = bgRandom(0.0f, 6.283f);
        o.rock      = bgRandom(0.004f, 0.010f);
        placeFree(i);
    }
    bubbleText.setParent(this);
    folderBarText.setParent(this);

    cornerData = Resources::GetImageData("cornerButton.png");
    cornerImage.setImageData(cornerData);
    cornerImage.setScale(TEXTURE_TO_LAYOUT);
    attachSmall(&cornerImage, "cornerButton.png");
    backIconData = Resources::GetImageData("backIcon.png");
    backIconImage.setImageData(backIconData);
    backIconImage.setScale(TEXTURE_TO_LAYOUT);
    attachSmall(&backIconImage, "backIcon.png");
    attachSmall(&arrowLeftImage, "leftArrow.png");
    attachSmall(&arrowRightImage, "rightArrow.png");
    backIconImage.setPosition(-14, 0);
}

GuiIconGrid::~GuiIconGrid() {
    containerMutex.lock();
    for (auto const &x : gameInfoContainers) {
        remove(x.second->button);
        delete x.second;
    }
    gameInfoContainers.clear();
    containerMutex.unlock();

    for (auto const &x : emptyButtons) {
        delete x;
    }

    for (auto const &x : emptyIcons) {
        delete x;
    }

    emptyButtons.clear();
    emptyIcons.clear();

    for (auto &image : folderImages) {
        delete image;
        image = nullptr;
    }
    delete backgroundImage;
    Resources::RemoveImageData(backgroundData);
    for (int i = 0; i < BG_KINDS; i++) {
        delete bgObjectImage[i];
        Resources::RemoveImageData(bgObjectData[i]);
    }
    for (GuiImage *image : {dotImage, dotActiveImage, bubbleLeft, bubbleMid, bubbleRight, bubbleDown, bubbleUp, barLeft, barMid, barRight}) {
        delete image;
    }
    for (GuiImageData *data : smallImages) {
        Resources::RemoveImageData(data);
    }
    for (GuiImageData *data : {dotData, dotActiveData, bubbleLeftData, bubbleMidData, bubbleRightData, bubbleDownData, bubbleUpData, barLeftData, barMidData, barRightData, cornerData, backIconData}) {
        Resources::RemoveImageData(data);
    }
}

void GuiIconGrid::setupFolders() {
    const uint64_t ids[2]    = {Folders::FOLDER_SYSTEM, Folders::FOLDER_HOMEBREW};
    const uint32_t colors[2] = {FOLDER_COLOR_SYSTEM, FOLDER_COLOR_HOMEBREW};
    for (int i = 0; i < 2; i++) {
        if (folderImages[i] == nullptr) {
            auto tga        = Folders::makeFolderIconTga(colors[i]);
            folderImages[i] = new GuiImageData(tga.data(), tga.size(), GX2_TEX_CLAMP_MODE_MIRROR);
        }
        gameInfo &info = folderInfos[i];
        info.titleId   = ids[i];
        info.appType   = (MCPAppType) 0;
        info.name      = Folders::folderName(ids[i]);
        info.longName  = "";
        info.imageData = folderImages[i];

        containerMutex.lock();
        bool exists = gameInfoContainers.find(ids[i]) != gameInfoContainers.end();
        containerMutex.unlock();
        if (!exists) {
            OnGameTitleAdded(&info);
        }
    }
}

bool GuiIconGrid::folderHasTitles(uint64_t folder) {
    std::lock_guard<std::recursive_mutex> positionLock(positionMutex);
    for (auto titleId : position) {
        if (!Folders::isFolder(titleId) && Folders::folderOf(titleId) == folder) {
            return true;
        }
    }
    return false;
}

void GuiIconGrid::afterFolderChange(uint64_t preferredSelection) {
    //! a folder that became empty closes
    if (currentFolder != 0 && !folderHasTitles(currentFolder)) {
        preferredSelection = currentFolder;
        currentFolder      = 0;
    }
    displayOrderVersion++;
    bUpdatePositions = true;

    uint64_t selection = preferredSelection;
    if (offsetForTitleId(selection) < 0) {
        selection = firstTitleInLayout();
    }
    setSelectedGame(selection);
    gameSelectionChanged(this, selectedGame);

    int32_t offset = offsetForTitleId(selectedGame);
    curPage        = offset >= 0 ? offset / (MAX_COLS * MAX_ROWS) : 0;
}

void GuiIconGrid::openFolder(uint64_t folder) {
    if (folder == currentFolder) {
        return;
    }
    uint64_t previous = currentFolder;
    currentFolder     = folder;
    //! entering: first title of the folder; leaving: the folder icon
    afterFolderChange(folder != 0 ? 0 : previous);
}

void GuiIconGrid::refreshFolders() {
    afterFolderChange(selectedGame);
}

void GuiIconGrid::OnBackClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger) {
    if (currentFolder == 0) {
        return;
    }
    openFolder(0);
    folderOpened(this, 0);
}

void GuiIconGrid::OnFolderToggleClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger) {
    uint64_t titleId = selectedGame;
    uint64_t folder  = Folders::naturalFolder(titleId);
    if (folder == 0 || !filterText.empty()) {
        return; // not a folder title, or the search shows everything flat anyway
    }
    bool takeOut = !Folders::isTakenOut(titleId);
    Folders::setTakenOut(titleId, takeOut);
    DEBUG_FUNCTION_LINE("%016llX %s the %s folder", titleId, takeOut ? "taken out of" : "put back into", Folders::folderName(folder));

    //! taken out: stay in the folder on the next title; put back: select the folder icon
    uint64_t next = titleId;
    if (takeOut) {
        auto layout = currentLayout();
        next        = 0;
        for (size_t i = 0; i < layout.size(); i++) {
            if (layout[i] == titleId) {
                next = i + 1 < layout.size() ? layout[i + 1] : (i > 0 ? layout[i - 1] : 0);
                break;
            }
        }
    } else {
        next = folder;
    }
    afterFolderChange(next);
    folderMembershipChanged(this);

    std::string message = std::string(takeOut ? "Moved out of the " : "Moved back into the ") + Folders::folderName(folder) + " folder";
    showMessage(message);
}

int32_t GuiIconGrid::offsetForTitleId(uint64_t titleId) {
    if (titleId == 0) {
        return -1;
    }
    auto layout = currentLayout();
    for (uint32_t i = 0; i < layout.size(); i++) {
        if (layout[i] == titleId) {
            return i;
        }
    }
    return -1;
}

//! Lower case, strip accents of Latin-1 letters (é -> e, ç -> c), and turn punctuation and
//! whitespace into single spaces. "The Legend of Zelda: Breath" -> " the legend of zelda breath "
static std::string normalizeForSearch(const std::string &in) {
    static const char latin1Fold[64 + 1] =
            "aaaaaaaceeeeiiii"  // C0-CF
            "dnooooo*ouuuuyts"  // D0-DF
            "aaaaaaaceeeeiiii"  // E0-EF
            "dnooooo/ouuuuyty"; // F0-FF
    std::string out = " ";
    for (size_t i = 0; i < in.size(); i++) {
        auto c   = (unsigned char) in[i];
        char add = 0;
        if (c >= 'A' && c <= 'Z') {
            add = (char) (c - 'A' + 'a');
        } else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            add = (char) c;
        } else if (c == 0xC3 && i + 1 < in.size()) {
            //! UTF-8 for U+00C0..U+00FF
            auto next = (unsigned char) in[i + 1];
            if (next >= 0x80 && next <= 0xBF) {
                add = latin1Fold[(next - 0x80) + 0x00];
                if (add == '*' || add == '/') {
                    add = ' ';
                }
                i++;
            }
        } else if (c >= 0x80) {
            //! other non ASCII (Japanese, symbols like ™): keep as is so it can still match
            out += (char) c;
            continue;
        }
        if (add == 0) {
            add = ' ';
        }
        if (add == ' ' && out.back() == ' ') {
            continue;
        }
        out += add;
    }
    if (out.back() != ' ') {
        out += ' ';
    }
    return out;
}

static std::vector<std::string> splitWords(const std::string &normalized) {
    std::vector<std::string> words;
    std::string current;
    for (char c : normalized) {
        if (c == ' ') {
            if (!current.empty()) {
                words.push_back(current);
                current.clear();
            }
        } else {
            current += c;
        }
    }
    if (!current.empty()) {
        words.push_back(current);
    }
    return words;
}

//! full name for the title bar, line breaks of the two line long name become spaces.
//! Falls back to the short name.
static std::string displayName(const gameInfo *info) {
    std::string result;
    for (char c : info->longName) {
        if (c == '\n' || c == '\r' || c == '\t') {
            c = ' ';
        }
        if (c == ' ' && (result.empty() || result.back() == ' ')) {
            continue;
        }
        result += c;
    }
    while (!result.empty() && result.back() == ' ') {
        result.pop_back();
    }
    return result.empty() ? info->name : result;
}

//! the name in the bubble over the selected title
void GuiIconGrid::setTitleText(const std::string &text) {
    if (text != bubbleName) {
        bubbleName = text;
        bubbleText.setText(text.c_str());
    }
}

//! a message at the bottom for a few seconds
void GuiIconGrid::showMessage(const std::string &text) {
    gameTitle.setMaxWidth(1150, GuiText::DOTTED);
    gameTitle.setText(text.c_str());
    messageFrames = 240;
}

//! System apps (System Settings, eShop, ...) first, then games, each group sorted by the
//! full name.
static bool isSystemTitle(const gameInfo *info) {
    //! by title id: homebrew without splash screens reports a system app type
    return isSystemTitleId(info->titleId);
}

void GuiIconGrid::resortPositions() {
    struct Entry {
        int group; // 0 folders, 1 system apps, 2 everything else
        std::string key;
        uint64_t titleId;
    };
    std::vector<Entry> entries;
    containerMutex.lock();
    for (auto &x : gameInfoContainers) {
        const gameInfo *info = x.second->info;
        int group            = Folders::isFolder(x.first) ? 0 : (isSystemTitle(info) ? 1 : 2);
        //! folders keep their fixed order (System, Homebrew)
        std::string key = group == 0 ? "" : normalizeForSearch(displayName(info));
        entries.push_back({group, key, x.first});
    }
    containerMutex.unlock();

    std::sort(entries.begin(), entries.end(), [](const Entry &l, const Entry &r) {
        if (l.group != r.group) {
            return l.group < r.group;
        }
        if (l.key != r.key) {
            return l.key < r.key;
        }
        return l.titleId < r.titleId;
    });

    std::vector<uint64_t> newPosition;
    newPosition.reserve(entries.size());
    for (auto &entry : entries) {
        newPosition.push_back(entry.titleId);
    }

    positionMutex.lock();
    bool changed = newPosition != position;
    position.swap(newPosition);
    positionMutex.unlock();

    if (changed) {
        displayOrderVersion++;
        bUpdatePositions = true;
        //! keep the selection on screen when it moved to another page
        setSelectedGame(selectedGame);
    }
}

bool GuiIconGrid::matchesFilter(const gameInfo *info) const {
    if (filterWords.empty()) {
        return true;
    }
    if (info == nullptr) {
        return false;
    }
    //! every typed word has to show up somewhere in the name, in any order
    std::string name = normalizeForSearch(info->name + " " + info->longName);
    for (auto &word : filterWords) {
        if (name.find(word) == std::string::npos) {
            return false;
        }
    }
    return true;
}

std::vector<uint64_t> GuiIconGrid::currentLayout() {
    std::lock_guard<std::recursive_mutex> positionLock(positionMutex);
    std::vector<uint64_t> result;
    if (!filterText.empty()) {
        //! search: every matching title, also those inside folders, without the folder icons
        std::lock_guard<std::recursive_mutex> containerLock(containerMutex);
        for (auto titleId : position) {
            if (titleId == 0 || Folders::isFolder(titleId)) {
                continue;
            }
            auto it = gameInfoContainers.find(titleId);
            if (it != gameInfoContainers.end() && matchesFilter(it->second->info)) {
                result.push_back(titleId);
            }
        }
        return result;
    }
    if (currentFolder != 0) {
        for (auto titleId : position) {
            if (!Folders::isFolder(titleId) && Folders::folderOf(titleId) == currentFolder) {
                result.push_back(titleId);
            }
        }
        return result;
    }
    //! main grid: folders that have something in them, and every title outside of folders
    for (auto titleId : position) {
        if (Folders::isFolder(titleId)) {
            if (folderHasTitles(titleId)) {
                result.push_back(titleId);
            }
        } else if (Folders::folderOf(titleId) == 0) {
            result.push_back(titleId);
        }
    }
    return result;
}

uint64_t GuiIconGrid::firstTitleInLayout() {
    for (auto titleId : currentLayout()) {
        if (titleId != 0) {
            return titleId;
        }
    }
    return 0;
}

void GuiIconGrid::setFilter(const std::string &filter) {
    std::string newFilter = normalizeForSearch(filter);
    if (newFilter == " ") {
        newFilter.clear();
    }
    if (newFilter == filterText) {
        return;
    }
    filterText  = newFilter;
    filterWords = splitWords(newFilter);
    displayOrderVersion++;
    DEBUG_FUNCTION_LINE_VERBOSE("Filter words: %d", (int) filterWords.size());

    curPage          = 0;
    bUpdatePositions = true;

    uint64_t first = firstTitleInLayout();
    setSelectedGame(first);
    if (first == 0 && !filterText.empty()) {
        std::string text = "No matches for \"" + filter + "\"";
        showMessage(text);
    }
}

void GuiIconGrid::setSelectedGame(uint64_t idx) {
    this->selectedGame = idx;
    if (idx == 0) {
        setTitleText("");
    }

    containerMutex.lock();
    GameInfoContainer *container = nullptr;
    for (auto const &x : gameInfoContainers) {
        container = x.second;
        if (x.first == idx) {
            container->image->setSelected(true);
            setTitleText(displayName(container->info));
        } else {
            container->image->setSelected(false);
        }
    }
    containerMutex.unlock();

    int32_t offset = offsetForTitleId(getSelectedGame());
    if (offset >= 0) {
        uint32_t newPage = offset / (MAX_COLS * MAX_ROWS);
        if (newPage != (uint32_t) curPage) {
            curPage          = newPage;
            bUpdatePositions = true;
        }
    }
}

uint64_t GuiIconGrid::getSelectedGame(void) {
    return selectedGame;
}

void GuiIconGrid::OnGameTitleListUpdated(GameList *gameList) {
    gameList->lock();
    containerMutex.lock();
    positionMutex.lock();
    // At first delete the ones that were deleted;
    auto it = gameInfoContainers.begin();
    while (it != gameInfoContainers.end()) {
        bool wasFound = Folders::isFolder(it->first);
        for (int32_t i = 0; i < gameList->size() && !wasFound; i++) {
            gameInfo *info = gameList->at(i);
            if (info != nullptr && info->titleId == it->first) {
                wasFound = true;
                break;
            }
        }

        if (!wasFound) {
            DEBUG_FUNCTION_LINE("Removing %016llX", it->first);
            remove(it->second->button);
            delete it->second;
            it = gameInfoContainers.erase(it);
        } else {
            ++it;
        }
    }

    for (int32_t i = 0; i < gameList->size(); i++) {
        gameInfo *info               = gameList->at(i);
        GameInfoContainer *container = nullptr;

        for (auto const &x : gameInfoContainers) {
            if (info->titleId == x.first) {
                container = x.second;
                break;
            }
        }
        if (container == nullptr) {
            OnGameTitleAdded(info);
        }
    }
    positionMutex.unlock();
    containerMutex.unlock();
    gameList->unlock();

    setupFolders();

    bResort = false;
    resortPositions();

    //! the menu opens on the last launched title, open its folder if it is in one
    currentFolder = Folders::folderOf(selectedGame);
    displayOrderVersion++;

    uint64_t newSelection = selectedGame;
    containerMutex.lock();
    bool selectionExists = gameInfoContainers.find(selectedGame) != gameInfoContainers.end();
    containerMutex.unlock();
    if (!selectionExists || offsetForTitleId(selectedGame) < 0) {
        newSelection = firstTitleInLayout();
    }
    setSelectedGame(newSelection);
    gameSelectionChanged(this, selectedGame);

    //! show the page of the selected title right away, without scrolling there
    int32_t offset      = offsetForTitleId(selectedGame);
    curPage             = offset >= 0 ? offset / (MAX_COLS * MAX_ROWS) : 0;
    targetLeftPosition  = -curPage * getWidth();
    currentLeftPosition = targetLeftPosition;
    bUpdatePositions    = true;
}

void GuiIconGrid::changePage(int32_t delta) {
    const int32_t perPage = MAX_COLS * MAX_ROWS;
    auto layout           = currentLayout();

    //! last page that holds at least one title
    int32_t lastPage = 0;
    for (int32_t i = (int32_t) layout.size() - 1; i >= 0; i--) {
        if (layout[i] != 0) {
            lastPage = i / perPage;
            break;
        }
    }

    int32_t newPage = curPage + delta;
    if (newPage < 0 || newPage > lastPage) {
        return;
    }

    //! keep the selection in the same slot (row/column) on the new page
    int32_t offset        = offsetForTitleId(selectedGame);
    int32_t slot          = offset >= 0 ? offset % perPage : 0;
    uint64_t newSelection = titleNearSlot(layout, newPage * perPage + slot);

    curPage          = newPage;
    bUpdatePositions = true;
    if (newSelection != 0) {
        setSelectedGame(newSelection);
        gameSelectionChanged(this, selectedGame);
    }
}

void GuiIconGrid::OnLeftArrowClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger) {
    changePage(-1);
}

void GuiIconGrid::OnRightArrowClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger) {
    changePage(1);
}

//! The title in that slot or, when the slot is empty or behind the end of the list, the
//! closest title before it on the same page, then after it. 0 when the page is empty.
uint64_t GuiIconGrid::titleNearSlot(const std::vector<uint64_t> &layout, int32_t target) {
    const int32_t perPage = MAX_COLS * MAX_ROWS;
    if (target < 0) {
        return 0;
    }
    int32_t start = (target / perPage) * perPage;
    int32_t end   = std::min<int32_t>(start + perPage, layout.size());
    if (start >= end) {
        return 0;
    }
    for (int32_t i = std::min(target, end - 1); i >= start; i--) {
        if (layout[i] != 0) {
            return layout[i];
        }
    }
    for (int32_t i = target + 1; i < end; i++) {
        if (layout[i] != 0) {
            return layout[i];
        }
    }
    return 0;
}

void GuiIconGrid::OnLeftClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger) {
    auto layout    = currentLayout();
    int32_t offset = offsetForTitleId(getSelectedGame());
    if (offset < 0) {
        return;
    }
    uint64_t newTitleId = 0;
    if ((offset % MAX_COLS) == 0) {
        //! from the left column to the right column of the same row on the previous page;
        //! a gap there (folders, search results) takes the closest title of that page
        offset -= ((MAX_COLS * MAX_ROWS) - MAX_COLS) + 1;
        if (offset < 0 || layout.empty()) {
            return;
        }
        newTitleId = titleNearSlot(layout, offset);
    } else {
        offset--;
        if (offset < 0 || layout.empty()) {
            return;
        }
        newTitleId = layout.at(offset);
    }
    if (newTitleId > 0) {
        setSelectedGame(newTitleId);
        gameSelectionChanged(this, selectedGame);
    }
}

void GuiIconGrid::OnRightClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger) {
    auto layout    = currentLayout();
    int32_t offset = offsetForTitleId(getSelectedGame());
    if (offset < 0) {
        return;
    }
    uint64_t newTitleId = 0;
    if ((offset % MAX_COLS) == MAX_COLS - 1) {
        //! from the right column to the left column of the same row on the next page. When
        //! that page has fewer titles (the last page often has only a row or two), take the
        //! closest one instead of staying put: before, only the top row reached the next page.
        offset += ((MAX_COLS * MAX_ROWS) - MAX_COLS) + 1;
        newTitleId = titleNearSlot(layout, offset);
    } else {
        offset++;
        if ((uint32_t) offset >= layout.size()) {
            return;
        }
        newTitleId = layout.at(offset);
    }
    if (newTitleId > 0) {
        setSelectedGame(newTitleId);
        gameSelectionChanged(this, selectedGame);
    }
}

void GuiIconGrid::OnDownClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger) {
    auto layout    = currentLayout();
    int32_t offset = offsetForTitleId(getSelectedGame());
    if (offset < 0) {
        return;
    }
    if (offset % (MAX_COLS * MAX_ROWS) < (MAX_COLS * MAX_ROWS) - MAX_COLS) {
        offset = offset + MAX_COLS;
    } else {
        return;
    }

    if ((uint32_t) offset >= layout.size()) {
        return;
    }
    uint64_t newTitleId = layout.at(offset);
    if (newTitleId > 0) {
        setSelectedGame(newTitleId);
        gameSelectionChanged(this, selectedGame);
    }
}

void GuiIconGrid::OnUpClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger) {
    auto layout    = currentLayout();
    int32_t offset = offsetForTitleId(getSelectedGame());
    if (offset < 0) {
        return;
    }
    if (offset % (MAX_COLS * MAX_ROWS) >= MAX_COLS) {
        offset = offset - MAX_COLS;
    } else {
        return;
    }

    if (offset < 0) {
        return;
    }
    uint64_t newTitleId = layout.at(offset);
    if (newTitleId > 0) {
        setSelectedGame(newTitleId);
        gameSelectionChanged(this, selectedGame);
    }
}

void GuiIconGrid::OnLaunchClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger) {
    //! do not auto launch when wiimote is pointing to screen and presses A
    if ((trigger == &buttonATrigger) && (controller->chan & (GuiTrigger::CHANNEL_2 | GuiTrigger::CHANNEL_3 | GuiTrigger::CHANNEL_4 | GuiTrigger::CHANNEL_5)) && controller->data.validPointer) {
        return;
    }
    uint64_t titleId = getSelectedGame();
    if (Folders::isFolder(titleId)) {
        openFolder(titleId);
        folderOpened(this, titleId);
        return;
    }
    containerMutex.lock();
    auto it    = gameInfoContainers.find(titleId);
    bool valid = it != gameInfoContainers.end() && it->second->info != nullptr;
    containerMutex.unlock();
    if (!valid) {
        DEBUG_FUNCTION_LINE("Nothing selected (%016llX), ignoring launch", titleId);
        return;
    }
    DEBUG_FUNCTION_LINE("Tried to launch %s (%016llX)", it->second->info->name.c_str(), titleId);
    gameLaunchClicked(this, titleId);
}


void GuiIconGrid::OnGameButtonPointedOn(GuiButton *button, const GuiController *controller) {
}

void GuiIconGrid::OnGameButtonPointedOff(GuiButton *button, const GuiController *controller) {
}

void GuiIconGrid::OnGameButtonClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger) {
    containerMutex.lock();
    for (auto const &x : gameInfoContainers) {
        if (x.second->button == button) {
            if (selectedGame == (x.second->info->titleId)) {
                if (gameLaunchTimer < 30)
                    OnLaunchClick(button, controller, trigger);
            } else {
                setSelectedGame(x.second->info->titleId);
                gameSelectionChanged(this, selectedGame);
            }
            gameLaunchTimer = 0;
            break;
        }
    }
    containerMutex.unlock();
}

void GuiIconGrid::OnGameTitleAdded(gameInfo *info) {
    DEBUG_FUNCTION_LINE_VERBOSE("Adding %016llX", info->titleId);
    GuiImageData *imageData = &noIcon;
    if (info->imageData != nullptr) {
        imageData = info->imageData;
    }
    GameIcon *image = new GameIcon(imageData);
    image->setRenderReflection(false);
    image->setStrokeRender(false);
    image->setSelected(info->titleId == selectedGame);
    image->setRenderIconLast(true);

    GuiButton *button = new GuiButton(noIcon.getWidth(), noIcon.getHeight());
    button->setImage(image);
    button->setPosition(0, 0);
    button->setEffectGrow();
    button->setTrigger(&touchTrigger);
    button->setTrigger(&wpadTouchTrigger);
    button->setSoundClick(buttonClickSound);
    //button->setClickable( (idx < gameList->size()) );
    //button->setSelectable( (idx < gameList->size()) );
    button->clicked.connect(this, &GuiIconGrid::OnGameButtonClick);
    button->pointedOn.connect(this, &GuiIconGrid::OnGameButtonPointedOn);
    button->pointedOff.connect(this, &GuiIconGrid::OnGameButtonPointedOff);

    GameInfoContainer *container = new GameInfoContainer(button, image, info);
    containerMutex.lock();
    gameInfoContainers[info->titleId] = container;
    containerMutex.unlock();
    this->append(button);

    positionMutex.lock();
    position.push_back(info->titleId);
    positionMutex.unlock();

    bResort          = true;
    bUpdatePositions = true;
}

void GuiIconGrid::OnGameTitleUpdated(gameInfo *info) {
    DEBUG_FUNCTION_LINE_VERBOSE("Updating infos of %016llX", info->titleId);
    GameInfoContainer *container = nullptr;
    containerMutex.lock();
    for (auto const &x : gameInfoContainers) {
        if (info->titleId == x.first) {
            container = x.second;
            break;
        }
    }

    // keep the lock to delay the draw() until the image data is ready.
    if (container != nullptr) {
        container->updateImageData();
        if (info->titleId == selectedGame) {
            setTitleText(displayName(info));
        }
    }

    containerMutex.unlock();

    bResort          = true;
    bUpdatePositions = true;
}

void GuiIconGrid::process() {
    if (bResort) {
        bResort = false;
        resortPositions();
    }

    //! the background pieces drift (leaving the right side, they come back on the left)
    for (int i = 0; i < BG_OBJECTS; i++) {
        BgObject &o = bgObjects[i];
        o.x += o.vx;
        o.y += o.vy;
        o.phase += o.rock;
        o.angle = sinf(o.phase) * 14.0f;
        if (o.x > 700.0f || o.y > 440.0f || o.y < -440.0f) {
            placeFree(i, true);
        }
    }
    //! two pieces that touch bounce off each other: they never pass through one another
    for (int i = 0; i < BG_OBJECTS; i++) {
        for (int j = i + 1; j < BG_OBJECTS; j++) {
            BgObject &a = bgObjects[i], &b = bgObjects[j];
            float dx = b.x - a.x, dy = b.y - a.y;
            float minDist = a.radius + b.radius;
            float dist2   = dx * dx + dy * dy;
            if (dist2 >= minDist * minDist || dist2 < 0.0001f) {
                continue;
            }
            float dist = sqrtf(dist2);
            float nx = dx / dist, ny = dy / dist;
            //! apart, then their speeds along the contact swapped (an even bounce)
            float push = (minDist - dist) * 0.5f;
            a.x -= nx * push;
            a.y -= ny * push;
            b.x += nx * push;
            b.y += ny * push;
            float va = a.vx * nx + a.vy * ny, vb = b.vx * nx + b.vy * ny;
            if (va - vb > 0.0f) {
                a.vx += (vb - va) * nx;
                a.vy += (vb - va) * ny;
                b.vx += (va - vb) * nx;
                b.vy += (va - vb) * ny;
            }
            //! always keep drifting to the right, like the menu's pieces
            if (a.vx < 0.05f) {
                a.vx = 0.05f;
            }
            if (b.vx < 0.05f) {
                b.vx = 0.05f;
            }
        }
    }

    //! eased page scrolling: fast at first, slowing down at the end
    if (currentLeftPosition != targetLeftPosition) {
        int32_t step = (targetLeftPosition - currentLeftPosition) / 5;
        if (step == 0) {
            step = targetLeftPosition > currentLeftPosition ? 1 : -1;
        }
        currentLeftPosition += step;
        bUpdatePositions = true;
    }
    if (messageFrames > 0 && --messageFrames == 0) {
        gameTitle.setText("");
    }
    //! the folder's color fades in and out
    float tintTarget = currentFolder != 0 ? 0.42f : 0.0f;
    float tint       = folderTint.getAlpha();
    if (tint != tintTarget) {
        tint += (tintTarget - tint) * 0.25f;
        if (fabsf(tint - tintTarget) < 0.01f) {
            tint = tintTarget;
        }
        folderTint.setAlpha(tint);
    }

    if (bUpdatePositions) {
        bUpdatePositions = false;
        updateButtonPositions();
    }
    gameLaunchTimer++;

    GuiFrame::process();
}

void GuiIconGrid::update(GuiController *c) {
    GuiFrame::update(c);
}

void GuiIconGrid::updateButtonPositions() {
    positionMutex.lock();
    //! The arrows are only hidden on the first / last page, never disabled: a button that
    //! gets disabled while its trigger is held (L that just went to the first page) never
    //! sees the release, keeps the press and ignored L (or R, or a tap) afterwards.
    //! changePage() itself stops at the first and the last page.
    arrowRightButton.setVisible(false);
    arrowLeftButton.setVisible(false);

    std::vector<std::pair<uint64_t, GameInfoContainer *>> vec;
    containerMutex.lock();
    std::copy(gameInfoContainers.begin(), gameInfoContainers.end(), std::back_inserter<std::vector<std::pair<uint64_t, GameInfoContainer *>>>(vec));
    containerMutex.unlock();

    for (auto const &x : vec) {
        remove(x.second->button);
    }
    for (auto const &x : emptyButtons) {
        remove(x);
    }

    //! always the same list the navigation uses: search results, folder content or the
    //! main grid (which hides what is inside folders)
    const std::vector<uint64_t> layout = currentLayout();
    const int32_t perPage              = MAX_COLS * MAX_ROWS;

    int32_t elementSize = layout.size();
    int32_t pages       = elementSize / perPage + 1;
    if (elementSize % perPage == 0 && pages > 1) {
        pages--;
    }
    pageCount = pages;
    if (curPage < 0) {
        curPage = 0;
    }
    if (curPage >= pages) {
        curPage = pages - 1;
    }

    targetLeftPosition = -curPage * PAGE_PITCH;

    if (curPage < pages - 1) {
        arrowRightButton.setVisible(true);
    }
    if (curPage > 0) {
        arrowLeftButton.setVisible(true);
    }

    //! inside a folder the tiles take on its color
    glm::vec4 tint(1.0f);
    if (currentFolder != 0) {
        uint32_t c = folderColor(currentFolder);
        tint       = glm::vec4(0.55f + 0.45f * ((c >> 16) & 0xFF) / 255.0f, 0.55f + 0.45f * ((c >> 8) & 0xFF) / 255.0f, 0.55f + 0.45f * (c & 0xFF) / 255.0f, 1.0f);
    }

    //! the pages on screen: the current one and the edges of its neighbours (like the Wii U
    //! Menu, they peek in at the sides), more while scrolling
    float shown   = (float) -currentLeftPosition / PAGE_PITCH;
    int32_t first = std::max(0, (int32_t) floorf(shown) - 1);
    int32_t last  = std::min(pages - 1, (int32_t) ceilf(shown) + 1);
    //! empty slots mark free space like in the Wii U Menu (in folders too); search results
    //! only show what was found
    bool showEmptySlot    = filterText.empty();
    uint32_t emptyIconUse = 0;

    positionButtons.clear();
    for (int32_t i = 0; i < first * perPage; i++) {
        positionButtons.push_back(nullptr);
    }

    for (int32_t i = first * perPage; i < (last + 1) * perPage; i++) {
        int32_t page = i / perPage;
        int32_t slot = i % perPage;
        int32_t col  = slot % MAX_COLS;
        int32_t row  = slot / MAX_COLS;
        float posX   = currentLeftPosition + page * PAGE_PITCH + (col - (MAX_COLS - 1) * 0.5f) * COL_PITCH;
        float posY   = FIRST_ROW_Y - row * ROW_PITCH;
        //! neighbour pages: only the column next to the screen edge is visible
        if (fabsf(posX) > 640.0f + 90.0f) {
            positionButtons.push_back(nullptr);
            continue;
        }

        GuiButton *element = nullptr;
        GameIcon *icon     = nullptr;
        if (i < (int32_t) layout.size() && layout[i] > 0) {
            containerMutex.lock();
            auto it = gameInfoContainers.find(layout[i]);
            if (it != gameInfoContainers.end()) {
                element = it->second->button;
                icon    = it->second->image;
            }
            containerMutex.unlock();
        }
        if (element == nullptr && showEmptySlot) {
            if (emptyIconUse >= emptyButtons.size()) {
                positionButtons.push_back(nullptr);
                continue;
            }
            element = emptyButtons.at(emptyIconUse);
            icon    = (GameIcon *) emptyIcons.at(emptyIconUse);
            emptyIconUse++;
        }
        positionButtons.push_back(element);
        if (element == nullptr) {
            continue;
        }
        //! the pages next to the screen are pale
        float distance = fabsf(posX) - 470.0f;
        float alpha    = distance <= 0.0f ? 1.0f : std::max(0.45f, 1.0f - distance / 300.0f);
        element->setAlpha(alpha);
        if (icon != nullptr) {
            icon->setTileTint(tint);
        }
        element->setPosition(posX, posY);
        append(element);
    }

    //! The arrows have to be drawn after the icons: they write depth for their whole
    //! (partly transparent) rectangle, so icons drawn later and scrolling under them were
    //! cut out, which showed up as a dark band behind the arrows while changing pages.
    if (arrowRightButton.isVisible()) {
        bringToFront(&arrowRightButton);
    }
    if (arrowLeftButton.isVisible()) {
        bringToFront(&arrowLeftButton);
    }
    cornerBackButton.setVisible(currentFolder != 0);
    bringToFront(&cornerBackButton);
    positionMutex.unlock();
}

//! the GamePad's version of a picture ("name_drc.png"), drawn there instead of shrinking the
//! TV's version more than 2x
void GuiIconGrid::attachSmall(GuiImage *image, const char *name) {
    std::string small = name;
    small.insert(small.rfind('.'), "_drc");
    GuiImageData *data = Resources::GetImageData(small.c_str());
    if (data != nullptr) {
        smallImages.push_back(data);
        image->setImageDataSmall(data);
    }
}

float GuiIconGrid::bgRandom(float lo, float hi) {
    bgSeed = bgSeed * 1664525u + 1013904223u;
    return lo + (hi - lo) * ((bgSeed >> 8) & 0xFFFF) / 65535.0f;
}

//! a place for a background piece where it touches no other one (re-entering: at the left)
void GuiIconGrid::placeFree(int index, bool fromLeft) {
    BgObject &o = bgObjects[index];
    for (int attempt = 0; attempt < 40; attempt++) {
        o.x       = fromLeft ? bgRandom(-760.0f, -690.0f) : bgRandom(-680.0f, 680.0f);
        o.y       = bgRandom(-400.0f, 400.0f);
        bool free = true;
        for (int j = 0; j < BG_OBJECTS && free; j++) {
            if (j == index || bgObjects[j].radius <= 0.0f) {
                continue;
            }
            float dx = bgObjects[j].x - o.x, dy = bgObjects[j].y - o.y, r = bgObjects[j].radius + o.radius;
            free = dx * dx + dy * dy >= r * r;
        }
        if (free) {
            break;
        }
    }
    if (o.vx < 0.05f) {
        o.vx = 0.05f;
    }
}

//! on screen now (placed by updateButtonPositions)
bool GuiIconGrid::isPlaced(GuiButton *button) {
    return std::find(positionButtons.begin(), positionButtons.end(), button) != positionButtons.end();
}

uint32_t GuiIconGrid::folderColor(uint64_t folder) {
    return folder == Folders::FOLDER_HOMEBREW ? FOLDER_COLOR_HOMEBREW : FOLDER_COLOR_SYSTEM;
}

void GuiIconGrid::draw(CVideo *pVideo) {
    //! the BG needs to be rendered to stencil
    pVideo->setStencilRender(true);
    backgroundImage->draw(pVideo);
    for (auto &o : bgObjects) {
        GuiImage *image = bgObjectImage[o.kind];
        if (image == nullptr) {
            continue;
        }
        image->setScale(o.scale);
        image->setAngle(o.angle);
        image->setAlpha(o.alpha);
        image->setPosition(o.x, o.y);
        image->draw(pVideo);
    }
    if (folderTint.getAlpha() > 0.0f) {
        uint32_t c = folderColor(currentFolder != 0 ? currentFolder : lastFolder);
        folderTint.setImageColor((GX2Color){(uint8_t) (c >> 16), (uint8_t) (c >> 8), (uint8_t) c, 255});
        folderTint.draw(pVideo);
    }
    pVideo->setStencilRender(false);
    if (currentFolder != 0) {
        lastFolder = currentFolder;
    }

    containerMutex.lock();
    positionMutex.lock();
    GuiFrame::draw(pVideo);

    //! on top of the icons, without depth: they would be cut by the icons' depth
    GX2SetDepthOnlyControl(GX2_DISABLE, GX2_DISABLE, GX2_COMPARE_FUNC_ALWAYS);
    drawFolderLabels(pVideo);
    for (GuiButton *arrow : {&arrowLeftButton, &arrowRightButton}) {
        if (arrow->isVisible()) {
            (arrow == &arrowLeftButton ? arrowLeftImage : arrowRightImage).draw(pVideo);
        }
    }
    drawPageDots(pVideo);
    drawFolderBar(pVideo);
    drawBubble(pVideo);
    GX2SetDepthOnlyControl(GX2_ENABLE, GX2_ENABLE, GX2_COMPARE_FUNC_LEQUAL);
    positionMutex.unlock();
    containerMutex.unlock();
}

//! the folder's name over its icon, white with a dark shadow
void GuiIconGrid::drawFolderLabels(CVideo *pVideo) {
    for (int i = 0; i < 2; i++) {
        auto it = gameInfoContainers.find(folderInfos[i].titleId);
        if (it == gameInfoContainers.end() || !isPlaced(it->second->button)) {
            continue;
        }
        GuiButton *button = it->second->button;
        if (folderLabelNames[i] != folderInfos[i].name) {
            folderLabelNames[i] = folderInfos[i].name;
            folderLabels[i].setText(folderLabelNames[i].c_str());
            folderLabelShadows[i].setText(folderLabelNames[i].c_str());
        }
        float x = button->getCenterX() - getCenterX();
        float y = button->getCenterY() - getCenterY();
        //! grows and shrinks with the icon, like in the Wii U Menu
        float scale = it->second->image->getSelectScale();
        folderLabels[i].setScale(scale);
        folderLabelShadows[i].setScale(scale);
        folderLabelShadows[i].setPosition(x + 1.5f, y - 2.0f);
        folderLabelShadows[i].setAlpha(button->getAlpha() * 0.9f);
        folderLabelShadows[i].draw(pVideo);
        folderLabels[i].setPosition(x, y);
        folderLabels[i].setAlpha(button->getAlpha());
        folderLabels[i].draw(pVideo);
    }
}

//! small grey squares at the top, the current page a wider cyan one (the folder's color inside
//! a folder)
void GuiIconGrid::drawPageDots(CVideo *pVideo) {
    if (pageCount <= 1 || dotImage == nullptr) {
        return;
    }
    constexpr float SPACING = 31.6f;
    glm::vec4 active(0.0f, 0.80f, 0.86f, 1.0f);
    glm::vec4 idle(1.0f);
    if (currentFolder != 0) {
        uint32_t c = folderColor(currentFolder);
        active     = glm::vec4(((c >> 16) & 0xFF) / 255.0f, ((c >> 8) & 0xFF) / 255.0f, (c & 0xFF) / 255.0f, 1.0f);
        idle       = glm::vec4(0.72f, 0.72f, 0.72f, 1.0f);
    }
    int32_t shownPage = (int32_t) roundf((float) -currentLeftPosition / PAGE_PITCH);
    for (int32_t i = 0; i < pageCount; i++) {
        float x = (i - (pageCount - 1) * 0.5f) * SPACING;
        if (i == shownPage) {
            dotActiveImage->setColorIntensity(active);
            dotActiveImage->setPosition(x, DOTS_Y);
            dotActiveImage->draw(pVideo);
        } else {
            dotImage->setColorIntensity(idle);
            dotImage->setPosition(x, DOTS_Y);
            dotImage->draw(pVideo);
        }
    }
}

//! inside a folder: its name in a bar at the bottom
void GuiIconGrid::drawFolderBar(CVideo *pVideo) {
    if (currentFolder == 0 || barMid == nullptr) {
        return;
    }
    constexpr float BAR_Y = -301.0f, BAR_W = 644.0f, CAP = 30.0f;
    barLeft->setPosition(-BAR_W / 2 + CAP / 2, BAR_Y);
    barRight->setPosition(BAR_W / 2 - CAP / 2, BAR_Y);
    barMid->setScaleX((BAR_W - 2 * CAP) / barMid->getWidth());
    barMid->setPosition(0, BAR_Y);
    barLeft->draw(pVideo);
    barMid->draw(pVideo);
    barRight->draw(pVideo);
    const char *name = Folders::folderName(currentFolder);
    if (folderBarName != name) {
        folderBarName = name;
        folderBarText.setText(name);
    }
    folderBarText.setPosition(0, BAR_Y + 4);
    folderBarText.draw(pVideo);
}

//! the white bubble with the name of the selected title: over it, below it on the top row
void GuiIconGrid::drawBubble(CVideo *pVideo) {
    if (bubbleName.empty() || bubbleMid == nullptr) {
        return;
    }
    auto it = gameInfoContainers.find(selectedGame);
    if (it == gameInfoContainers.end() || !isPlaced(it->second->button)) {
        return;
    }
    GuiButton *button = it->second->button;
    float x           = button->getCenterX() - getCenterX();
    float y           = button->getCenterY() - getCenterY();
    if (fabsf(x) > 470.0f) {
        return; // on a page next to the screen (scrolling)
    }
    //! "Start" on the cyan band of the selected tile ("Open" for a folder)
    float scale = it->second->image->getSelectScale();
    if (scale > 1.01f) {
        bool folder         = it->first == Folders::FOLDER_SYSTEM || it->first == Folders::FOLDER_HOMEBREW;
        const char *bandTxt = folder ? "Open" : "Start";
        if (startName != bandTxt) {
            startName = bandTxt;
            startText.setText(bandTxt);
        }
        float alpha = button->getAlpha() * (scale - 1.0f) / 0.24f;
        float textY = y - 56.0f * scale;
        startText.setScale(scale / 1.24f);
        startText.setAlpha(alpha);
        startText.setPosition(x, textY);
        startText.draw(pVideo);
    }

    bool below      = y > FIRST_ROW_Y - ROW_PITCH * 0.5f;
    float textWidth = std::min<float>(bubbleText.getTextWidth(), BUBBLE_MAX_TEXT);
    float bodyW     = std::max(80.0f, textWidth + 8.0f);
    //! the body is 96 px, the textures have 8 px of shadow below it
    float bodyY = below ? y - 166.0f : y + 163.0f;
    float texY  = bodyY - 4.0f;
    float cap   = bubbleLeft->getWidth() * TEXTURE_TO_LAYOUT;
    bubbleLeft->setPosition(x - bodyW / 2 - cap / 2, texY);
    bubbleRight->setPosition(x + bodyW / 2 + cap / 2, texY);
    bubbleMid->setScaleX(bodyW / bubbleMid->getWidth());
    bubbleMid->setPosition(x, texY);
    bubbleLeft->draw(pVideo);
    bubbleMid->draw(pVideo);
    bubbleRight->draw(pVideo);
    GuiImage *pointer = below ? bubbleUp : bubbleDown;
    pointer->setPosition(x, below ? bodyY + 48.0f + 7.0f : bodyY - 48.0f - 7.0f);
    pointer->draw(pVideo);
    bubbleText.setPosition(x, bodyY + 1.0f);
    bubbleText.draw(pVideo);
}
