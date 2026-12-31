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
#include "game/Lang.h"
#include "game/Sounds.h"
#include "game/Theme.h"
#include "gui/GameIcon.h"
#include "utils/logger.h"
#include <algorithm>
#include <coreinit/cache.h>
#include <gui/GuiController.h>
#include <gui/GuiIconGrid.h>
#include <gui/video/CVideo.h>
#include <map>
#include <set>

GuiIconGrid::GuiIconGrid(int32_t w, int32_t h, uint64_t GameIndex, bool sortByName)
    : GuiTitleBrowser(w, h, GameIndex),
      particleBgImage(w, h, 50, 60.0f, 90.0f, 0.6f, 1.0f), folderTint(w, h, (GX2Color){0, 0, 0, 255}), buttonClickSound(Resources::GetSound("button_click.mp3")), gameTitle((char *) nullptr, 52, Theme::textStrong()), bubbleText((char *) nullptr, 34, Theme::text()), folderBarText((char *) nullptr, 30, Theme::text()),
      touchTrigger(GuiTrigger::CHANNEL_1, GuiTrigger::VPAD_TOUCH),
      wpadTouchTrigger(GuiTrigger::CHANNEL_2 | GuiTrigger::CHANNEL_3 | GuiTrigger::CHANNEL_4 | GuiTrigger::CHANNEL_5, GuiTrigger::BUTTON_A),
      leftTrigger(GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_LEFT | GuiTrigger::STICK_L_LEFT, true),
      rightTrigger(GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_RIGHT | GuiTrigger::STICK_L_RIGHT, true),
      downTrigger(GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_DOWN | GuiTrigger::STICK_L_DOWN, true), upTrigger(GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_UP | GuiTrigger::STICK_L_UP, true),
      buttonATrigger(GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_A, true), buttonLTrigger(GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_L, true),
      buttonRTrigger(GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_R, true),
      buttonBTrigger(GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_B, true),
      buttonYTrigger(GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_Y, true),
      backButton(w, h), folderMenuButton(w, h), leftButton(w, h), rightButton(w, h), downButton(w, h), upButton(w, h), launchButton(w, h),
      arrowRightImageData(Resources::GetImageData("rightArrow.png")), arrowLeftImageData(Resources::GetImageData("leftArrow.png")), arrowRightImage(arrowRightImageData),
      arrowLeftImage(arrowLeftImageData), arrowRightButton(arrowRightImage.getWidth() / 1.5f, arrowRightImage.getHeight() / 1.5f), arrowLeftButton(arrowLeftImage.getWidth() / 1.5f, arrowLeftImage.getHeight() / 1.5f),
      noIcon(Resources::GetFile("noGameIcon.png"), Resources::GetFileSize("noGameIcon.png"), GX2_TEX_CLAMP_MODE_MIRROR),
      emptyIcon(Resources::GetFile("iconEmpty.png"), Resources::GetFileSize("iconEmpty.png"), GX2_TEX_CLAMP_MODE_MIRROR) {

    //! light background, stored at half size
    backgroundData  = Resources::GetImageData("background.png");
    backgroundImage = new GuiImage(backgroundData);
    backgroundImage->setScaleX((float) w / backgroundImage->getWidth());
    backgroundImage->setScaleY((float) h / backgroundImage->getHeight());
    backgroundImage->setParent(this);
    particleBgImage.setParent(this);
    //! grey-blue bubbles, the default white ones are invisible on the light background
    particleBgImage.setColorIntensity(Theme::particles());
    folderTint.setParent(this);
    folderTint.setAlpha(0.0f);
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
    launchButton.clicked.connect(this, &GuiIconGrid::OnLaunchClick);
    this->append(&launchButton);

    backButton.setTrigger(&buttonBTrigger);
    backButton.clicked.connect(this, &GuiIconGrid::OnBackClick);
    this->append(&backButton);

    folderMenuButton.setTrigger(&buttonYTrigger);
    folderMenuButton.clicked.connect(this, &GuiIconGrid::OnFolderMenuClick);
    this->append(&folderMenuButton);

    //! the arrow textures are 1.5x for 1080p
    arrowLeftImage.setScale(1.0f / 1.5f);
    arrowRightImage.setScale(1.0f / 1.5f);
    arrowLeftButton.setImage(&arrowLeftImage);
    arrowLeftButton.setEffectGrow();
    arrowLeftButton.setPosition(6, 0);
    arrowLeftButton.setAlignment(ALIGN_LEFT | ALIGN_MIDDLE);
    arrowLeftButton.setTrigger(&touchTrigger);
    arrowLeftButton.setTrigger(&wpadTouchTrigger);
    arrowLeftButton.setTrigger(&buttonLTrigger);
    arrowLeftButton.clicked.connect(this, &GuiIconGrid::OnLeftArrowClick);

    append(&arrowLeftButton);

    arrowRightButton.setImage(&arrowRightImage);
    arrowRightButton.setEffectGrow();
    arrowRightButton.setPosition(-6, 0);
    arrowRightButton.setAlignment(ALIGN_RIGHT | ALIGN_MIDDLE);
    arrowRightButton.setTrigger(&touchTrigger);
    arrowRightButton.setTrigger(&wpadTouchTrigger);
    arrowRightButton.setTrigger(&buttonRTrigger);
    arrowRightButton.clicked.connect(this, &GuiIconGrid::OnRightArrowClick);
    append(&arrowRightButton);

    // while scrolling up to 4 pages are on screen (2 full ones and the 2 peeking in)
    for (int i = 0; i < MAX_COLS * MAX_ROWS * 4; i++) {
        GameIcon *image = new GameIcon(&emptyIcon);
        emptyIcons.push_back(image);
        GuiButton *button = new GuiButton(emptyIcon.getWidth(), emptyIcon.getHeight());
        button->setImage(image);
        button->setPosition(0, 0);
        //button->setEffectGrow();
        button->setTrigger(&touchTrigger);
        emptyButtons.push_back(button);
    }

    gameTitle.setPosition(0, -292);
    setTitleText("");
    append(&gameTitle);

    //! name bubble pieces, the textures are 1.5x for 1080p
    const char *bubbleFiles[5] = {"bubbleLeft.png", "bubbleMid.png", "bubbleRight.png", "bubblePointerDown.png", "bubblePointerUp.png"};
    GuiImage **bubbleImages[5] = {&bubbleLeft, &bubbleMid, &bubbleRight, &bubblePtrDown, &bubblePtrUp};
    for (int i = 0; i < 5; i++) {
        bubbleData[i]    = Resources::GetImageData(bubbleFiles[i]);
        *bubbleImages[i] = new GuiImage(bubbleData[i]);
        (*bubbleImages[i])->setParent(this);
        (*bubbleImages[i])->setScale(1.0f / 1.5f);
    }
    pageDotData       = Resources::GetImageData("pageDot.png");
    pageDotActiveData = Resources::GetImageData("pageDotActive.png");
    pageDot           = new GuiImage(pageDotData);
    pageDotActive     = new GuiImage(pageDotActiveData);
    for (auto *dot : {pageDot, pageDotActive}) {
        dot->setParent(this);
        dot->setScale(1.0f / 1.5f);
    }

    //! folder bar (textures 1.5x)
    folderBarData     = Resources::GetImageData("folderBar.png");
    folderWrenchData  = Resources::GetImageData("folderWrench.png");
    folderBackData    = Resources::GetImageData("folderBack.png");
    folderBarImage    = new GuiImage(folderBarData);
    folderWrenchImage = new GuiImage(folderWrenchData);
    folderBackImage   = new GuiImage(folderBackData);
    for (auto *image : {folderBarImage, folderWrenchImage, folderBackImage}) {
        image->setScale(1.0f / 1.5f);
    }
    constexpr float FOLDER_BAR_Y = -292.0f;
    folderBarImage->setPosition(0, FOLDER_BAR_Y);
    folderBarText.setPosition(0, FOLDER_BAR_Y);
    folderBarText.setMaxWidth(540, GuiText::DOTTED);
    append(folderBarImage);
    append(&folderBarText);

    folderWrenchButton = new GuiButton(folderWrenchImage->getWidth() / 1.5f, folderWrenchImage->getHeight() / 1.5f);
    folderWrenchButton->setImage(folderWrenchImage);
    folderWrenchButton->setPosition(360, FOLDER_BAR_Y);
    folderWrenchButton->setTrigger(&touchTrigger);
    folderWrenchButton->setTrigger(&wpadTouchTrigger);
    folderWrenchButton->setEffectGrow();
    folderWrenchButton->clicked.connect(this, &GuiIconGrid::OnFolderWrenchClick);
    append(folderWrenchButton);

    folderBackButton = new GuiButton(folderBackImage->getWidth() / 1.5f, folderBackImage->getHeight() / 1.5f);
    folderBackButton->setImage(folderBackImage);
    folderBackButton->setAlignment(ALIGN_LEFT | ALIGN_BOTTOM);
    folderBackButton->setTrigger(&touchTrigger);
    folderBackButton->setTrigger(&wpadTouchTrigger);
    folderBackButton->clicked.connect(this, &GuiIconGrid::OnBackClick);
    append(folderBackButton);

    bubbleText.setParent(this);
    bubbleText.setMaxWidth(700, GuiText::DOTTED);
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

    for (auto &x : folderInfos) {
        delete x.second;
    }
    folderInfos.clear();
    for (auto &x : folderImages) {
        delete x.second;
    }
    folderImages.clear();

    delete backgroundImage;
    Resources::RemoveImageData(backgroundData);
    delete bubbleLeft;
    delete bubbleMid;
    delete bubbleRight;
    delete bubblePtrDown;
    delete bubblePtrUp;
    for (auto *data : bubbleData) {
        Resources::RemoveImageData(data);
    }
    remove(folderBarImage);
    remove(&folderBarText);
    remove(folderWrenchButton);
    remove(folderBackButton);
    delete folderWrenchButton;
    delete folderBackButton;
    delete folderBarImage;
    delete folderWrenchImage;
    delete folderBackImage;
    Resources::RemoveImageData(folderBarData);
    Resources::RemoveImageData(folderWrenchData);
    Resources::RemoveImageData(folderBackData);
    for (auto &x : folderLabels) {
        delete x.second;
    }
    folderLabels.clear();
    delete pageDot;
    delete pageDotActive;
    Resources::RemoveImageData(pageDotData);
    Resources::RemoveImageData(pageDotActiveData);
}

void GuiIconGrid::setupFolders() {
    std::vector<Folders::UserFolder> wanted = {{Folders::FOLDER_SYSTEM, Folders::folderName(Folders::FOLDER_SYSTEM)},
                                               {Folders::FOLDER_HOMEBREW, Folders::folderName(Folders::FOLDER_HOMEBREW)}};
    for (auto &folder : Folders::userFolders()) {
        wanted.push_back(folder);
    }

    //! folders that were deleted
    for (auto it = folderInfos.begin(); it != folderInfos.end();) {
        bool keep = false;
        for (auto &folder : wanted) {
            keep |= folder.id == it->first;
        }
        if (keep) {
            ++it;
            continue;
        }
        DEBUG_FUNCTION_LINE("Removing folder icon %016llX", it->first);
        containerMutex.lock();
        auto container = gameInfoContainers.find(it->first);
        if (container != gameInfoContainers.end()) {
            remove(container->second->button);
            delete container->second;
            gameInfoContainers.erase(container);
        }
        containerMutex.unlock();
        positionMutex.lock();
        position.erase(std::remove(position.begin(), position.end(), it->first), position.end());
        positionMutex.unlock();
        if (currentFolder == it->first) {
            currentFolder = 0;
        }
        auto label = folderLabels.find(it->first);
        if (label != folderLabels.end()) {
            AsyncExecutor::pushForDelete(label->second);
            folderLabels.erase(label);
        }
        delete it->second;
        it               = folderInfos.erase(it);
        bResort          = true;
        bUpdatePositions = true;
    }

    for (auto &folder : wanted) {
        uint32_t color       = Folders::folderColor(folder.id);
        GuiImageData *&image = folderImages[color];
        if (image == nullptr) {
            auto tga = Folders::makeFolderIconTga(color);
            image    = new GuiImageData(tga.data(), tga.size(), GX2_TEX_CLAMP_MODE_MIRROR);
        }
        gameInfo *&info = folderInfos[folder.id];
        if (info == nullptr) {
            info          = new gameInfo{};
            info->titleId = folder.id;
            info->appType = (MCPAppType) 0;
        }
        if (info->name != folder.name) {
            info->name = folder.name;
            bResort    = true;
        }
        info->imageData = image;

        GuiText *&label = folderLabels[folder.id];
        if (label == nullptr) {
            //! dark text with a white halo, readable on the light squares
            //! (the same in the dark theme: the squares of the folder icon are light there too)
            label = new GuiText((char *) nullptr, 24, Theme::labelText());
            label->setParent(this);
            label->setMaxWidth(118, GuiText::DOTTED);
            label->setBlurGlowColor(6.0f, glm::vec4(1.0f, 1.0f, 1.0f, 1.0f));
        }
        label->setText(folder.name.c_str());

        containerMutex.lock();
        auto existing = gameInfoContainers.find(folder.id);
        bool exists   = existing != gameInfoContainers.end();
        if (exists && existing->second->image != nullptr) {
            existing->second->image->setImageData(image); // the color may have changed
        }
        containerMutex.unlock();
        if (!exists) {
            OnGameTitleAdded(info);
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

void GuiIconGrid::refreshFolders(const std::vector<uint64_t> &preferred) {
    setupFolders();
    folderTintFor = 0; // pick up a changed folder color
    resortPositions();
    bResort = false;

    //! a folder that became empty closes
    if (currentFolder != 0 && !folderHasTitles(currentFolder)) {
        currentFolder = 0;
    }
    uint64_t selection = selectedGame;
    for (auto titleId : preferred) {
        if (offsetForTitleId(titleId) >= 0) {
            selection = titleId;
            break;
        }
    }
    afterFolderChange(selection);
}

uint64_t GuiIconGrid::neighborOf(uint64_t titleId) {
    auto layout = currentLayout();
    for (size_t i = 0; i < layout.size(); i++) {
        if (layout[i] == titleId) {
            return i + 1 < layout.size() ? layout[i + 1] : (i > 0 ? layout[i - 1] : 0);
        }
    }
    return 0;
}

void GuiIconGrid::OnBackClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger) {
    if (!filterText.empty()) {
        //! leave the search first (B or the back tab), keeping the selected title
        Sounds::play(Sounds::Id::Back);
        uint64_t selected = selectedGame;
        setFilter("");
        if (selected != 0 && offsetForTitleId(selected) >= 0) {
            setSelectedGame(selected);
        }
        searchCleared(this);
        gameSelectionChanged(this, selectedGame);
        return;
    }
    if (currentFolder == 0) {
        return;
    }
    Sounds::play(Sounds::Id::Back);
    openFolder(0);
    folderOpened(this, 0);
}

void GuiIconGrid::OnFolderMenuClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger) {
    uint64_t titleId = selectedGame;
    if (titleId == 0) {
        return;
    }
    folderMenuRequested(this, titleId);
}

void GuiIconGrid::OnFolderWrenchClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger) {
    if (currentFolder != 0) {
        folderMenuRequested(this, currentFolder);
    }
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

//! Shrinks the font until the whole name fits above the grid, cutting it with "..." only
//! when even the smallest size is too wide. Sizes are even numbers so the font keeps few
//! glyph caches.
void GuiIconGrid::setTitleText(const std::string &text) {
    constexpr int32_t MAX_WIDTH = 1150;
    constexpr int32_t MAX_SIZE  = 40;
    constexpr int32_t MIN_SIZE  = 26;

    messageShown = !text.empty();
    messageText  = text;
    gameTitle.setMaxWidth(0, GuiText::DOTTED); // measure without clamping
    gameTitle.setFontSize(MAX_SIZE);
    gameTitle.setText(text.c_str());

    int32_t width = gameTitle.getTextWidth();
    if (width > MAX_WIDTH) {
        int32_t size = (MAX_SIZE * MAX_WIDTH / width) & ~1;
        size         = std::max(size, MIN_SIZE);
        gameTitle.setFontSize(size);
        while (size > MIN_SIZE && gameTitle.getTextWidth() > MAX_WIDTH) {
            size -= 2;
            gameTitle.setFontSize(size);
        }
    }
    gameTitle.setMaxWidth(MAX_WIDTH, GuiText::DOTTED);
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
        //! folders: System, Homebrew, then the user's folders by name
        std::string key;
        if (x.first == Folders::FOLDER_SYSTEM) {
            key = "\x01";
        } else if (x.first == Folders::FOLDER_HOMEBREW) {
            key = "\x02";
        } else {
            key = (group == 0 ? "\x03" : "") + normalizeForSearch(displayName(info));
        }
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
    //! what was typed, for the search bar
    filterLabel = filterText.empty() ? "" : filter;
    filterLabel.erase(0, filterLabel.find_first_not_of(" \t\r\n"));
    filterLabel.erase(filterLabel.find_last_not_of(" \t\r\n") + 1);
    for (char &c : filterLabel) {
        if (c == '\t' || c == '\r' || c == '\n') {
            c = ' ';
        }
    }
    displayOrderVersion++;
    DEBUG_FUNCTION_LINE_VERBOSE("Filter words: %d", (int) filterWords.size());

    curPage          = 0;
    bUpdatePositions = true;

    uint64_t first = firstTitleInLayout();
    setSelectedGame(first);
    if (first == 0 && !filterText.empty()) {
        std::string text = Lang::trf("No matches for \"%s\"", filter);
        setTitleText(text);
    }
}

void GuiIconGrid::setSelectedGame(uint64_t idx) {
    this->selectedGame = idx;
    //! the bottom text only shows messages now, they last until the selection moves
    setTitleText("");
    bubbleName.clear();

    containerMutex.lock();
    GameInfoContainer *container = nullptr;
    for (auto const &x : gameInfoContainers) {
        container = x.second;
        if (x.first == idx) {
            container->image->setSelected(true);
            bubbleName = displayName(container->info);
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
    targetLeftPosition  = -curPage * PAGE_STRIDE;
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
    playPageSound();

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

void GuiIconGrid::OnLeftArrowClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger) {
    changePage(-1);
}

void GuiIconGrid::OnRightArrowClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger) {
    changePage(1);
}

uint64_t GuiIconGrid::linearNeighbor(const std::vector<uint64_t> &layout, int32_t offset, int32_t step) {
    for (int32_t i = offset + step; i >= 0 && i < (int32_t) layout.size(); i += step) {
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
    if (linearNavigation) {
        newTitleId = linearNeighbor(layout, offset, -1);
    } else if ((offset % MAX_COLS) == 0) {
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
        int32_t pageBefore = curPage;
        setSelectedGame(newTitleId);
        gameSelectionChanged(this, selectedGame);
        playMoveSound(pageBefore);
    }
}

void GuiIconGrid::OnRightClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger) {
    auto layout    = currentLayout();
    int32_t offset = offsetForTitleId(getSelectedGame());
    if (offset < 0) {
        return;
    }
    uint64_t newTitleId = 0;
    if (linearNavigation) {
        newTitleId = linearNeighbor(layout, offset, 1);
    } else if ((offset % MAX_COLS) == MAX_COLS - 1) {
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
        int32_t pageBefore = curPage;
        setSelectedGame(newTitleId);
        gameSelectionChanged(this, selectedGame);
        playMoveSound(pageBefore);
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
        int32_t pageBefore = curPage;
        setSelectedGame(newTitleId);
        gameSelectionChanged(this, selectedGame);
        playMoveSound(pageBefore);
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
        int32_t pageBefore = curPage;
        setSelectedGame(newTitleId);
        gameSelectionChanged(this, selectedGame);
        playMoveSound(pageBefore);
    }
}

void GuiIconGrid::OnLaunchClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger) {
    //! do not auto launch when wiimote is pointing to screen and presses A
    if ((trigger == &buttonATrigger) && (controller->chan & (GuiTrigger::CHANNEL_2 | GuiTrigger::CHANNEL_3 | GuiTrigger::CHANNEL_4 | GuiTrigger::CHANNEL_5)) && controller->data.validPointer) {
        return;
    }
    uint64_t titleId = getSelectedGame();
    if (Folders::isFolder(titleId)) {
        Sounds::play(Sounds::Id::Folder);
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
            //! like the Wii U Menu: the first tap selects, a tap on the selected icon opens it
            //! (before it had to be a double tap within half a second, slower taps did nothing)
            if (selectedGame == (x.second->info->titleId)) {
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
            bubbleName = displayName(info);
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

    //! ease out (cubic) over 0.3 s; hidden behind the carousel: at once
    if (currentLeftPosition != targetLeftPosition) {
        constexpr int64_t PAGE_ANIM_MS = 300;
        OSTime now                     = OSGetTime();
        if (targetLeftPosition != pageAnimTarget) {
            pageAnimFrom   = currentLeftPosition;
            pageAnimTarget = targetLeftPosition;
            pageAnimStart  = now;
        }
        float t = (float) OSTicksToMilliseconds(now - pageAnimStart) / PAGE_ANIM_MS;
        if (instantPages || t >= 1.0f) {
            currentLeftPosition = targetLeftPosition;
        } else {
            float e             = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
            currentLeftPosition = pageAnimFrom + (int32_t) ((targetLeftPosition - pageAnimFrom) * e);
        }
        bUpdatePositions = true;
    } else {
        pageAnimTarget = targetLeftPosition;
    }

    if (bUpdatePositions) {
        bUpdatePositions = false;
        updateButtonPositions();
    }
    gameLaunchTimer++;

    //! fade the folder color in when a folder opens and out when it closes
    if (currentFolder != 0 && currentFolder != folderTintFor) {
        uint32_t rgb = Folders::folderColor(currentFolder);
        folderTint.setImageColor((GX2Color){(uint8_t) (rgb >> 16), (uint8_t) (rgb >> 8), (uint8_t) rgb, 255});
        folderTintFor = currentFolder;
    }
    float tintTarget = currentFolder != 0 ? 0.35f : 0.0f;
    if (folderTintAlpha < tintTarget) {
        folderTintAlpha = std::min(tintTarget, folderTintAlpha + 0.035f);
    } else if (folderTintAlpha > tintTarget) {
        folderTintAlpha = std::max(tintTarget, folderTintAlpha - 0.035f);
    }
    folderTint.setAlpha(folderTintAlpha);

    //! inside a folder or a search the bottom bar replaces the message line
    bool searching = !filterText.empty();
    bool inFolder  = currentFolder != 0 || searching;
    if (inFolder != folderBarVisible || searching != searchBarShown) {
        applyFolderBar(currentFolder != 0, searching);
    }
    if (inFolder) {
        std::string label   = searching ? "\"" + filterLabel + "\"" : Folders::folderName(currentFolder);
        std::string barText = messageShown ? messageText : label;
        if (barText != folderBarShown) {
            folderBarShown = barText;
            folderBarText.setText(barText.c_str());
        }
    }

    GuiFrame::process();
}

//! the bar at the bottom: folder name with the wrench and the back tab, or in a search the
//! searched words in quotes with the back tab (no wrench, a search has no settings)
void GuiIconGrid::applyFolderBar(bool inFolder, bool searching) {
    bool bar         = inFolder || searching;
    bool wrench      = inFolder && !searching;
    folderBarVisible = bar;
    searchBarShown   = searching;
    for (GuiElement *e : std::initializer_list<GuiElement *>{folderBarImage, &folderBarText, folderBackButton}) {
        e->setVisible(bar);
    }
    folderWrenchButton->setVisible(wrench);
    //! setState only adds state bits, enabling needs clearState. The back tab is only hidden,
    //! never disabled: the tap that closes the folder would stay pressed on a disabled button
    //! and the next tap on the tab would be ignored (OnBackClick does nothing on the main grid).
    if (wrench) {
        folderWrenchButton->clearState(GuiElement::STATE_DISABLED);
    } else {
        folderWrenchButton->setState(GuiElement::STATE_DISABLED);
    }
    folderBackButton->clearState(GuiElement::STATE_DISABLED);
    gameTitle.setVisible(!bar);
    folderBarShown.clear(); // set the text again for the new mode
}

void GuiIconGrid::setVisible(bool v) {
    GuiFrame::setVisible(v);
    if (v) {
        //! hide again what isn't on the current page / in the current folder
        applyFolderBar(currentFolder != 0, !filterText.empty());
        updateButtonPositions();
    }
}

void GuiIconGrid::linearStep(int32_t dir, int32_t steps) {
    auto layout    = currentLayout();
    int32_t offset = offsetForTitleId(getSelectedGame());
    if (offset < 0) {
        return;
    }
    uint64_t target = 0;
    for (int32_t i = 0; i < steps; i++) {
        uint64_t next = linearNeighbor(layout, offset, dir);
        if (next == 0) {
            break; // the first / last title
        }
        target = next;
        offset = offsetForTitleId(next);
    }
    if (target != 0) {
        int32_t pageBefore = curPage;
        setSelectedGame(target);
        gameSelectionChanged(this, selectedGame);
        playMoveSound(pageBefore);
    }
}

void GuiIconGrid::playMoveSound(int32_t pageBefore) {
    //! held left / right: at most a sound every 0.12 s (restarting it faster crackles)
    static OSTime lastSound = 0;
    OSTime now              = OSGetTime();
    if (OSTicksToMilliseconds(now - lastSound) < 120) {
        return;
    }
    lastSound = now;
    if (curPage != pageBefore && pageSounds != 0) {
        playPageSound();
    } else {
        Sounds::play(Sounds::Id::Select);
    }
}

void GuiIconGrid::playPageSound() {
    Sounds::play(Sounds::Id::Page, pageSounds == 1 ? Sounds::Device::GamePad : Sounds::Device::Both);
}

void GuiIconGrid::selectTitle(uint64_t id) {
    if (id == 0 || offsetForTitleId(id) < 0) {
        return;
    }
    int32_t pageBefore = curPage;
    setSelectedGame(id);
    gameSelectionChanged(this, selectedGame);
    playMoveSound(pageBefore);
}

void GuiIconGrid::update(GuiController *c) {
    GuiFrame::update(c);
    if (!linearNavigation || c == nullptr) {
        holds.clear();
        return;
    }
    //! the press itself moved one title (OnLeftClick / OnRightClick); held: after 0.4 s it
    //! repeats every 0.16 s, faster to every 0.06 s, and after 2 s / 4 s in steps of 2 / 4
    uint32_t held = c->data.buttons_h;
    int32_t dir   = (held & (GuiTrigger::BUTTON_LEFT | GuiTrigger::STICK_L_LEFT))     ? -1
                    : (held & (GuiTrigger::BUTTON_RIGHT | GuiTrigger::STICK_L_RIGHT)) ? 1
                                                                                      : 0;
    Hold &hold    = holds[c->chan];
    OSTime now    = OSGetTime();
    if (dir == 0 || dir != hold.dir) {
        hold.dir   = dir;
        hold.start = now;
        hold.next  = now + OSMillisecondsToTicks(400);
        return;
    }
    if (now < hold.next) {
        return;
    }
    int64_t heldMs   = OSTicksToMilliseconds(now - hold.start);
    int64_t interval = std::max<int64_t>(60, 160 - (heldMs - 400) / 15);
    int32_t steps    = heldMs > 4000 ? 4 : (heldMs > 2000 ? 2 : 1);
    hold.next        = now + OSMillisecondsToTicks(interval);
    linearStep(dir, steps);
}

void GuiIconGrid::updateButtonPositions() {
    positionMutex.lock();
    //! The arrows are only hidden on the first / last page, never disabled: a button that
    //! gets disabled while its trigger is held (L that just went to the first page) never
    //! sees the release, keeps the press and ignored L (or R, or a tap) afterwards.
    //! changePage() itself stops at the first and the last page.
    arrowRightButton.setVisible(false);
    arrowLeftButton.setVisible(false);


    // create an empty vector of pairs
    std::vector<std::pair<uint64_t, GameInfoContainer *>> vec;

    containerMutex.lock();

    // copy key-value pairs from the map to the vector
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

    uint32_t elementSize = layout.size();
    uint32_t pages       = (elementSize / (MAX_COLS * MAX_ROWS)) + 1;
    if (elementSize % (MAX_COLS * MAX_ROWS) == 0 && pages > 1) {
        pages--;
    }

    uint32_t emptyIconUse = 0;

    if (curPage < 0) {
        curPage = 0;
    }
    if ((uint32_t) curPage >= pages) {
        curPage = pages - 1;
    }

    targetLeftPosition = -curPage * PAGE_STRIDE;
    pageCount          = pages;

    if ((uint32_t) curPage < (pages - 1)) {
        arrowRightButton.setVisible(true);
        bringToFront(&arrowRightButton);
    }
    if (curPage > 0) {
        arrowLeftButton.setVisible(true);
        bringToFront(&arrowLeftButton);
    }

    constexpr int32_t PER_PAGE = MAX_COLS * MAX_ROWS;
    const float colStride      = noIcon.getWidth() * 1.5f;
    const float rowStride      = noIcon.getHeight() * 1.5f;
    //! a page is drawn when any of its tiles (half width ~93) reaches into the screen
    const float reach = getWidth() * 0.5f + (MAX_COLS * 0.5f - 0.5f) * colStride + 100.0f;

    //! empty slots mark free space on the main grid like in the Wii U Menu; in search
    //! results and folders they only bury the few real entries, leave the slot blank
    bool showEmptySlot = filterText.empty() && currentFolder == 0;

    positionButtons.assign(pages * PER_PAGE, nullptr);
    for (uint32_t page = 0; page < pages; page++) {
        float pageX = currentLeftPosition + (float) page * PAGE_STRIDE;
        if (pageX < -reach || pageX > reach) {
            continue;
        }
        for (int32_t slot = 0; slot < PER_PAGE; slot++) {
            uint32_t i         = page * PER_PAGE + slot;
            int32_t col        = slot % MAX_COLS;
            int32_t row        = slot / MAX_COLS;
            GuiButton *element = nullptr;
            if (i < layout.size() && layout.at(i) > 0) {
                containerMutex.lock();
                auto it = gameInfoContainers.find(layout.at(i));
                if (it != gameInfoContainers.end()) {
                    element = it->second->button;
                }
                containerMutex.unlock();
            }
            if (element == nullptr && showEmptySlot && emptyIconUse < emptyButtons.size()) {
                element = emptyButtons.at(emptyIconUse++);
            }
            if (element == nullptr) {
                continue;
            }
            float posX = pageX + (col - (MAX_COLS * 0.5f - 0.5f)) * colStride;
            float posY = -row * rowStride + (MAX_ROWS * 0.5f - 0.5f) * rowStride + 30.0f;
            element->setPosition(posX, posY);
            //! GuiFrame::setVisible(false) hid the icons that were on the grid back then; one
            //! that comes back (another page, a folder) has to be shown again
            element->setVisible(true);
            append(element);
            positionButtons[i] = element;
        }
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
    positionMutex.unlock();
}

void GuiIconGrid::draw(CVideo *pVideo) {
    if (!isVisible()) {
        return; // the TV grid while the TV shows the game info
    }
    //! the BG needs to be rendered to stencil
    pVideo->setStencilRender(true);
    backgroundImage->draw(pVideo);
    particleBgImage.draw(pVideo);
    //! drawn with the BG, where depth writes are off; with depth on this full screen
    //! quad would hide every icon behind it
    if (folderTintAlpha > 0.0f) {
        folderTint.draw(pVideo);
    }
    pVideo->setStencilRender(false);

    containerMutex.lock();
    positionMutex.lock();
    GuiFrame::draw(pVideo);
    drawIconOverlays(pVideo);
    drawPageDots(pVideo);
    drawNameBubble(pVideo);
    positionMutex.unlock();
    containerMutex.unlock();
}

//! containerMutex and positionMutex are held
void GuiIconGrid::drawIconOverlays(CVideo *pVideo) {
    std::set<GuiButton *> onScreen;
    for (auto *button : positionButtons) {
        if (button != nullptr) {
            onScreen.insert(button);
        }
    }
    float reach = getWidth() * 0.5f + 100.0f;
    GX2SetDepthOnlyControl(GX2_DISABLE, GX2_DISABLE, GX2_COMPARE_FUNC_ALWAYS);
    for (auto const &x : gameInfoContainers) {
        GameInfoContainer *container = x.second;
        if (container->button == nullptr || onScreen.count(container->button) == 0) {
            continue;
        }
        float cx = container->button->getCenterX();
        float cy = container->button->getCenterY();
        if (cx < -reach || cx > reach) {
            continue;
        }
        auto label = folderLabels.find(x.first);
        if (label != folderLabels.end()) {
            label->second->setPosition(cx, cy);
            label->second->draw(pVideo);
        }
    }
    GX2SetDepthOnlyControl(GX2_ENABLE, GX2_ENABLE, GX2_COMPARE_FUNC_LEQUAL);
}

//! page indicator at the top: one dot per page, the current one wider and cyan
void GuiIconGrid::drawPageDots(CVideo *pVideo) {
    if (pageCount <= 1) {
        return;
    }
    constexpr float SPACING = 32.0f;
    constexpr float POS_Y   = 334.0f;
    float first             = -(pageCount - 1) * SPACING * 0.5f;
    for (uint32_t i = 0; i < pageCount; i++) {
        GuiImage *dot = i == (uint32_t) curPage ? pageDotActive : pageDot;
        dot->setPosition(first + i * SPACING, POS_Y);
        dot->draw(pVideo);
    }
}

//! containerMutex and positionMutex are held
void GuiIconGrid::drawNameBubble(CVideo *pVideo) {
    if (selectedGame == 0 || bubbleName.empty()) {
        return;
    }
    auto it = gameInfoContainers.find(selectedGame);
    if (it == gameInfoContainers.end() || it->second->button == nullptr) {
        return;
    }
    GuiButton *button = it->second->button;
    if (std::find(positionButtons.begin(), positionButtons.end(), button) == positionButtons.end()) {
        return; // not on the visible pages
    }
    float halfW = getWidth() * 0.5f;
    float cx    = button->getCenterX();
    float cy    = button->getCenterY();
    if (cx < -halfW || cx > halfW) {
        return; // scrolled out while changing pages
    }

    if (bubbleShownName != bubbleName) {
        bubbleShownName = bubbleName;
        bubbleText.setText(bubbleName.c_str());
    }

    //! layout units; the tile around a 128 icon is ~186 wide, the pointer tip touches it
    constexpr float BODY_H    = 64.0f;
    constexpr float RADIUS    = 32.0f;
    constexpr float PADDING   = 28.0f;
    constexpr float TIP_DIST  = 87.0f;
    constexpr float BODY_DIST = TIP_DIST + 49.0f;
    float textW               = std::min(bubbleText.getTextWidth(), 700);
    float bodyW               = std::max(textW + PADDING * 2.0f, 120.0f);
    bool below                = cy > 150.0f; // top row: no room above
    float bodyX               = std::max(-halfW + bodyW * 0.5f + 8.0f, std::min(halfW - bodyW * 0.5f - 8.0f, cx));
    float bodyY               = below ? cy - BODY_DIST : cy + BODY_DIST;
    float left                = bodyX - bodyW * 0.5f;
    float right               = bodyX + bodyW * 0.5f;

    bubbleLeft->setPosition(left + 10.0f, bodyY);
    bubbleRight->setPosition(right - 10.0f, bodyY);
    bubbleMid->setScaleX((bodyW - RADIUS * 2.0f + 2.0f) / bubbleMid->getWidth());
    bubbleMid->setPosition(bodyX, bodyY);
    float ptrX    = std::max(left + 40.0f, std::min(right - 40.0f, cx));
    GuiImage *ptr = below ? bubblePtrUp : bubblePtrDown;
    ptr->setPosition(ptrX, below ? bodyY + BODY_H * 0.5f + 7.0f : bodyY - BODY_H * 0.5f - 7.0f);
    bubbleText.setPosition(bodyX, bodyY);

    //! on top of the icons, which write depth
    GX2SetDepthOnlyControl(GX2_DISABLE, GX2_DISABLE, GX2_COMPARE_FUNC_ALWAYS);
    bubbleLeft->draw(pVideo);
    bubbleMid->draw(pVideo);
    bubbleRight->draw(pVideo);
    ptr->draw(pVideo);
    bubbleText.draw(pVideo);
    GX2SetDepthOnlyControl(GX2_ENABLE, GX2_ENABLE, GX2_COMPARE_FUNC_LEQUAL);
}
