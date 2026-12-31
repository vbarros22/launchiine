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
#include "MainWindow.h"
#include "Application.h"
#include "common/Paths.h"
#include "game/Lang.h"
#include "utils/StringTools.h"
#include "utils/logger.h"

#include "GameSplashScreen.h"
#include "TvCarouselFrame.h"
#include "TvInfoFrame.h"
#include "fs/FSUtils.h"
#include "game/Folders.h"
#include "game/GameDb.h"
#include "game/Sounds.h"
#include "game/Theme.h"
#include "game/WiiDisplay.h"
#include "gui/GuiIconGrid.h"
#include "gui/GuiTitleBrowser.h"
#include "gui/WPadInput.h"
#include "resources/Resources.h"
#include "utils/AsyncExecutor.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cinttypes>
#include <coreinit/time.h>
#include <coreinit/title.h>
#include <cstdio>
#include <dirent.h>
#include <future>
#include <malloc.h>
#include <nn/acp/title.h>
#include <sys/stat.h>
#include <sysapp/launch.h>

MainWindow::MainWindow(int32_t w, int32_t h)
    : width(w), height(h), gameClickSound(Resources::GetSound("game_click.mp3")), mainSwitchButtonFrame(nullptr), currentTvFrame(nullptr), currentDrcFrame(nullptr) {
    for (int32_t i = 0; i < 4; i++) {
        std::string filename = StringTools::strfmt("player%i_point.png", i + 1);
        pointerImgData[i]    = Resources::GetImageData(filename.c_str());
        pointerImg[i]        = new GuiImage(pointerImgData[i]);
        pointerImg[i]->setScale(1.5f);
        pointerValid[i] = false;
    }
    SetupMainView();
    gameList.titleListChanged.connect(this, &MainWindow::OnGameTitleListChanged);
    gameList.titleUpdated.connect(this, &MainWindow::OnGameTitleUpdated);
    gameList.titleAdded.connect(this, &MainWindow::OnGameTitleAdded);
    //! own thread (not the AsyncExecutor) so we can stop and join it before launching a title
    titleLoader = std::async(std::launch::async, [this] { gameList.load(startTitle); });

    setupUserButton();
    //! like the Wii U Menu: no default user, ask who is playing (once per boot)
    if (Accounts::shouldAskAtStart()) {
        openAccountSelect(false);
    }
}

void MainWindow::setupUserButton() {
    auto accounts   = Accounts::list();
    uint8_t current = Accounts::currentSlot();
    DEBUG_FUNCTION_LINE("%d accounts, current slot %u, default slot %u", (int) accounts.size(), current, Accounts::defaultSlot());
    const Accounts::Account *account = nullptr;
    for (auto &a : accounts) {
        if (a.slot == current) {
            account = &a;
        }
    }
    if (account == nullptr) {
        return;
    }

    //! a framed tile with the Mii, like the user icon of the Wii U Menu
    userFrameData  = Resources::GetImageData("userFrame.png");
    userFrameImage = new GuiImage(userFrameData);
    userFrameImage->setScale(1.0f / 1.5f); // 1.5x texture for 1080p
    userButton = new GuiButton(userFrameImage->getWidth() / 1.5f, userFrameImage->getHeight() / 1.5f);
    userButton->setImage(userFrameImage);
    if (!account->miiTga.empty()) {
        userMiiData = new GuiImageData(account->miiTga.data(), account->miiTga.size(), GX2_TEX_CLAMP_MODE_MIRROR);
        if (userMiiData->getTexture()) {
            userMiiImage = new GuiImage(userMiiData);
            userMiiImage->setScale(0.68f);
            userMiiImage->setAlignment(ALIGN_CENTER | ALIGN_MIDDLE);
            userButton->setIcon(userMiiImage);
        }
    }

    //! top left corner, like the Wii U Menu (top right: switch screens);
    //! the minus button opens the user picker as well (see update)
    userButton->setAlignment(ALIGN_LEFT | ALIGN_TOP);
    userButton->setPosition(16, -6);
    userButton->setTrigger(&userTouchTrigger);
    userButton->setTrigger(&userWpadTrigger);
    userButton->setEffectGrow();
    userButton->clicked.connect(this, &MainWindow::OnUserButtonClicked);
    //! alignment is relative to the parent: without a full screen frame the button would
    //! sit in the middle of the screen
    userFrame = new GuiFrame(width, height);
    userFrame->append(userButton);

    //! like the Wii U Menu's badge for a linked online account (own design, not a network logo)
    if (account->isNetwork) {
        //! your own badge picture for the network (custom/badges/...) in the same 34 px box
        GuiImageData *custom = Accounts::customBadge();
        onlineBadgeData      = custom ? custom : Resources::GetImageData("onlineBadge.png");
        onlineBadgeImage     = new GuiImage(onlineBadgeData);
        float badgeSize      = std::max(onlineBadgeImage->getWidth(), onlineBadgeImage->getHeight());
        onlineBadgeImage->setScale(custom ? 34.0f / std::max(1.0f, badgeSize) : 1.0f / 1.5f);
        onlineBadgeImage->setAlignment(ALIGN_LEFT | ALIGN_TOP);
        onlineBadgeImage->setPosition(userButton->getOffsetX() + userButton->getWidth() - 30.0f, userButton->getOffsetY() + 6.0f);
        userFrame->append(onlineBadgeImage);
    }
    appendDrc(userFrame);
}

void MainWindow::OnUserButtonClicked(GuiButton *button, const GuiController *controller, GuiTrigger *trigger) {
    openAccountSelect(true);
}

void MainWindow::openAccountSelect(bool allowCancel) {
    if (accountFrame != nullptr || launchInProgress) {
        return;
    }
    auto accounts = Accounts::list();
    if (accounts.empty()) {
        DEBUG_FUNCTION_LINE("No accounts found");
        return;
    }
    accountFrame = new AccountSelectFrame(width, height, accounts, Accounts::currentSlot(), allowCancel);
    accountFrame->accountChosen.connect(this, &MainWindow::OnAccountChosen);
    accountFrame->cancelled.connect(this, &MainWindow::OnAccountSelectCancelled);
    append(accountFrame);
}

void MainWindow::closeAccountSelect() {
    if (accountFrame == nullptr) {
        return;
    }
    accountFrame->accountChosen.disconnect(this);
    accountFrame->cancelled.disconnect(this);
    remove(accountFrame);
    AsyncExecutor::pushForDelete(accountFrame);
    accountFrame = nullptr;
    //! the A/B press that closed the picker must not reach the grid
    inputCooldown = 15;
}

void MainWindow::OnAccountChosen(AccountSelectFrame *frame, uint8_t slot) {
    Accounts::rememberChosenThisBoot();
    if (slot == Accounts::currentSlot()) {
        closeAccountSelect();
        return;
    }
    DEBUG_FUNCTION_LINE("Switching to account slot %u", slot);
    launchInProgress = true;
    gameList.setPaused(true);
    stopTitleLoader();
    if (!Accounts::switchTo(slot)) {
        DEBUG_FUNCTION_LINE("Switching account failed");
        closeAccountSelect();
        launchInProgress = false;
    }
}

void MainWindow::OnAccountSelectCancelled(AccountSelectFrame *frame) {
    closeAccountSelect();
}

namespace {
    constexpr const char *SETTINGS_DIR    = LAUNCHIINE_SETTINGS;
    constexpr const char *LAST_TITLE_FILE = LAUNCHIINE_SETTINGS "/lastTitle.txt";
} // namespace

uint64_t MainWindow::loadLastTitle() {
    uint8_t *buffer = nullptr;
    uint32_t size   = 0;
    if (FSUtils::LoadFileToMem(LAST_TITLE_FILE, &buffer, &size) <= 0 || buffer == nullptr) {
        return 0;
    }
    std::string text((const char *) buffer, size);
    free(buffer);
    uint64_t titleId = strtoull(text.c_str(), nullptr, 16);
    DEBUG_FUNCTION_LINE("Last title: %016llX", titleId);
    return titleId;
}

void MainWindow::saveLastTitle(uint64_t titleId) {
    if (titleId == 0) {
        return;
    }
    FSUtils::CreateSubfolder(SETTINGS_DIR);
    char text[32];
    int len = snprintf(text, sizeof(text), "%016" PRIX64 "\n", titleId);
    if (FSUtils::saveBufferToFile(LAST_TITLE_FILE, text, len) != len) {
        DEBUG_FUNCTION_LINE("Failed to save last title");
    }
}

void MainWindow::stopTitleLoader() {
    gameList.stopLoading();
    GameDb::stop();
    if (titleLoader.valid()) {
        DEBUG_FUNCTION_LINE("Waiting for the title loader to stop");
        titleLoader.wait();
        DEBUG_FUNCTION_LINE("Title loader stopped");
    }
}

MainWindow::~MainWindow() {
    stopTitleLoader();
    gameList.titleListChanged.disconnect(this);
    gameList.titleUpdated.disconnect(this);
    gameList.titleAdded.disconnect(this);
    while (!tvElements.empty()) {
        delete tvElements[0];
        remove(tvElements[0]);
    }
    while (!drcElements.empty()) {
        delete drcElements[0];
        remove(drcElements[0]);
    }
    for (int32_t i = 0; i < 4; i++) {
        delete pointerImg[i];
        Resources::RemoveImageData(pointerImgData[i]);
    }

    Resources::RemoveSound(gameClickSound);

    delete keyboardInstance;
    keyboardInstance = nullptr;

    //! user button and picker; textures are freed with the process on exit anyway
    if (accountFrame) {
        remove(accountFrame);
        accountFrame = nullptr;
    }
    if (userFrame) {
        remove(userFrame);
    }
}

void MainWindow::updateEffects() {
    //! dont read behind the initial elements in case one was added
    uint32_t tvSize  = tvElements.size();
    uint32_t drcSize = drcElements.size();

    for (uint32_t i = 0; (i < drcSize) && (i < drcElements.size()); ++i) {
        drcElements[i]->updateEffects();
    }

    //! only update TV elements that are not updated yet because they are on DRC
    for (uint32_t i = 0; (i < tvSize) && (i < tvElements.size()); ++i) {
        uint32_t n;
        for (n = 0; (n < drcSize) && (n < drcElements.size()); n++) {
            if (tvElements[i] == drcElements[n])
                break;
        }
        if (n == drcElements.size()) {
            tvElements[i]->updateEffects();
        }
    }
}

//! a title's name as a cover file name: like the bubble shows it (line breaks and repeated
//! spaces as one space), characters a file name can't hold as "_", no dots or spaces at the
//! end (Windows drops them), upper case like the keys of customCoverFiles()
static std::string coverFileKey(const std::string &name) {
    std::string out;
    for (char c : name) {
        if (c == '\n' || c == '\r' || c == '\t') {
            c = ' ';
        }
        if (c == ' ' && (out.empty() || out.back() == ' ')) {
            continue;
        }
        if (strchr(":/\\?*\"<>|", c) != nullptr) {
            c = '_';
        }
        out += (char) toupper((unsigned char) c);
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '.')) {
        out.pop_back();
    }
    return out;
}

//! the image files in custom/covers/ by their upper-case name without extension
std::map<std::string, std::string> MainWindow::customCoverFiles() {
    std::map<std::string, std::string> files;
    DIR *dir = opendir(LAUNCHIINE_CUSTOM "/covers");
    if (dir == nullptr) {
        return files;
    }
    while (struct dirent *entry = readdir(dir)) {
        std::string name = entry->d_name;
        size_t dot       = name.rfind('.');
        if (name[0] == '.' || dot == std::string::npos) {
            continue;
        }
        std::string ext = name.substr(dot + 1);
        for (char &ch : ext) {
            ch = (char) tolower((unsigned char) ch);
        }
        if (ext != "png" && ext != "jpg" && ext != "jpeg") {
            continue;
        }
        std::string stem = name.substr(0, dot);
        for (char &ch : stem) {
            ch = (char) toupper((unsigned char) ch);
        }
        files[stem] = std::string(LAUNCHIINE_CUSTOM "/covers/") + name;
    }
    closedir(dir);
    return files;
}

void MainWindow::process() {
    //! apply results of the background title loader on this (the render) thread
    gameList.pollEvents();

    if (currentDrcFrame && currentDrcFrame->getDisplayOrderVersion() != displayOrderVersionSent) {
        displayOrderVersionSent = currentDrcFrame->getDisplayOrderVersion();
        gameList.setDisplayOrder(currentDrcFrame->getDisplayOrder());
    }

    if (inputCooldown > 0) {
        inputCooldown--;
    }

    //! GameTDB info for the TV once all titles (and their product codes) are known: after the
    //! first loading pass, not after the whole loader (its background checks take ~30 s)
    if (!gameDbStarted && gameList.isFirstPassDone()) {
        if (++loaderDoneFrames > 10) { // let the events of the first pass reach the list
            gameDbStarted = true;
            //! games only (00050000, demos 00050002): homebrew and system apps never have GameTDB
            //! data, the TV shows their icon right away. Titles sharing a product code (injects
            //! built from the same base) get their own key and are found by name.
            std::map<std::string, int> uses;
            std::vector<std::pair<uint64_t, std::string>> candidates;
            std::map<uint64_t, std::string> names;
            //! your own covers: custom/covers/<title id>.png|jpg for any title (homebrew too),
            //! or <GameTDB id>.png|jpg for a game
            std::map<std::string, std::string> customFiles = customCoverFiles(); // upper-case name -> path
            std::map<std::string, std::string> customCovers;                     // GameDb key -> path
            std::map<uint64_t, std::string> customByTitle;
            std::map<uint64_t, std::string> customByName;
            char hex[17];
            gameList.lock();
            for (auto *info : gameList.getFullGameList()) {
                snprintf(hex, sizeof(hex), "%016llX", (unsigned long long) info->titleId);
                auto file = customFiles.find(hex);
                if (file != customFiles.end()) {
                    customByTitle[info->titleId] = file->second;
                } else {
                    //! by name: the full name the bubble shows, or the short one. Comes after
                    //! the title ID and, for games, after the GameTDB ID
                    for (const std::string *n : {&info->longName, &info->name}) {
                        std::string byName = coverFileKey(*n);
                        if (!byName.empty() && (file = customFiles.find(byName)) != customFiles.end()) {
                            customByName[info->titleId] = file->second;
                            break;
                        }
                    }
                }
                uint32_t type = (uint32_t) (info->titleId >> 32);
                if (type != 0x00050000 && type != 0x00050002) {
                    if (file != customFiles.end()) {
                        //! homebrew / system app: only your cover, no GameTDB lookup
                        std::string key           = std::string("custom:") + hex;
                        gameDbKeys[info->titleId] = key;
                        customCovers[key]         = file->second;
                    }
                    continue;
                }
                std::string id = GameDb::idFromProductCode(info->productCode);
                candidates.emplace_back(info->titleId, id);
                names[info->titleId] = info->longName.empty() ? info->name : info->longName;
                if (!id.empty()) {
                    uses[id]++;
                }
            }
            gameList.unlock();
            std::vector<std::pair<std::string, std::string>> games;
            char key[24];
            for (auto &c : candidates) {
                if (c.second.empty() || uses[c.second] > 1) {
                    snprintf(key, sizeof(key), "T%016llX", (unsigned long long) c.first);
                    c.second = key;
                }
                gameDbKeys[c.first] = c.second;
                games.emplace_back(c.second, names[c.first]);
                auto byTitle = customByTitle.find(c.first);
                auto byTdbId = customFiles.find(c.second);
                if (byTitle != customByTitle.end()) {
                    customCovers[c.second] = byTitle->second;
                } else if (byTdbId != customFiles.end()) {
                    customCovers[c.second] = byTdbId->second;
                } else if (customByName.count(c.first) != 0) {
                    customCovers[c.second] = customByName[c.first];
                }
            }
            //! folders: a cover named like the folder ("Homebrew.png", "Emulators.jpg")
            std::vector<uint64_t> folderIds = {Folders::FOLDER_SYSTEM, Folders::FOLDER_HOMEBREW};
            for (auto &folder : Folders::userFolders()) {
                folderIds.push_back(folder.id);
            }
            for (uint64_t folder : folderIds) {
                auto file = customFiles.find(coverFileKey(Folders::folderName(folder)));
                if (file != customFiles.end()) {
                    snprintf(hex, sizeof(hex), "%016llX", (unsigned long long) folder);
                    std::string folderKey   = std::string("custom:") + hex;
                    gameDbKeys[folder]      = folderKey;
                    customCovers[folderKey] = file->second;
                }
            }
            GameDb::setCustomCovers(customCovers);
            DEBUG_FUNCTION_LINE("GameTDB: %d games", (int) games.size());
            GameDb::start(games);
        }
    }
    if (tvInfo != nullptr && currentTvFrame != nullptr) {
        //! grid on the TV: the info is on the GamePad
        //! only on changes: GuiFrame::setVisible shows every child again (icons inside
        //! folders, the folder bar, the cover or the icon of the TV view)
        //! grid on both: the TV shows the grid (like the GamePad) until ZR shows the info
        tvInfoEnabled    = screenMode != 1 || carouselInfoShown;
        bool carousel    = carouselOnTv() && !carouselInfoShown && tvCarousel != nullptr;
        bool onDrc       = carouselOnDrc() && drcCarousel != nullptr;
        bool gridVisible = gridOnTv || !tvInfoEnabled;
        bool infoVisible = gridOnTv || (tvInfoEnabled && !carousel);
        if (currentTvFrame->isVisible() != gridVisible) {
            currentTvFrame->setVisible(gridVisible);
        }
        if (tvInfo->isVisible() != infoVisible) {
            tvInfo->setVisible(infoVisible);
        }
        if (tvCarousel != nullptr && tvCarousel->isVisible() != carousel) {
            tvCarousel->setVisible(carousel);
        }
        if (drcCarousel != nullptr && drcCarousel->isVisible() != onDrc) {
            drcCarousel->setVisible(onDrc);
        }
        //! ZR: the info on the GamePad too, over the grid or the carousel (B goes back)
        bool drcInfoVisible = carouselInfoShown && !gridOnTv;
        if (drcInfo != nullptr && drcInfo->isVisible() != drcInfoVisible) {
            drcInfo->setVisible(drcInfoVisible);
        }
        if (swapFrame != nullptr && swapFrame->isVisible()) {
            swapFrame->setVisible(false); // no more swapping: ZL → Screens
        }
        if (currentDrcFrame != nullptr) {
            //! the page sound only when the grid is seen; behind the carousel no page animation
            //! page sound: none behind the carousel, only on the GamePad when the TV shows the carousel
            currentDrcFrame->setLinearNavigation(carouselOnTv() || onDrc, onDrc ? 0 : (carouselOnTv() ? 1 : 2), onDrc);
        }
        if (onDrc && currentDrcFrame != nullptr) {
            uint32_t version = currentDrcFrame->getDisplayOrderVersion();
            if (version != drcCarouselOrderVersion) {
                drcCarouselOrderVersion = version;
                drcCarousel->show(currentDrcFrame->getDisplayOrder(), version, currentDrcFrame->getSelectedGame());
            } else {
                drcCarousel->show({}, version, currentDrcFrame->getSelectedGame());
            }
        }
        if (carousel && currentDrcFrame != nullptr) {
            uint32_t version = currentDrcFrame->getDisplayOrderVersion();
            if (version != carouselOrderVersion) {
                carouselOrderVersion = version;
                tvCarousel->show(currentDrcFrame->getDisplayOrder(), version, currentDrcFrame->getSelectedGame());
            } else {
                tvCarousel->show({}, version, currentDrcFrame->getSelectedGame());
            }
        }
        if (currentDrcFrame != nullptr) {
            updateTvInfo(currentDrcFrame->getSelectedGame());
        }
        //! full covers that replaced boxes made from the front
        for (auto &key : GameDb::takeUpgradedCovers()) {
            TvCarouselFrame::dropCover(key);
            if (tvInfo->currentGameDbId() == key) {
                tvInfo->reloadCover();
            }
            if (drcInfo != nullptr && drcInfo->currentGameDbId() == key) {
                drcInfo->reloadCover();
            }
        }
    }

    //! dont read behind the initial elements in case one was added
    uint32_t tvSize  = tvElements.size();
    uint32_t drcSize = drcElements.size();

    for (uint32_t i = 0; (i < drcSize) && (i < drcElements.size()); ++i) {
        drcElements[i]->process();
    }

    //! only update TV elements that are not updated yet because they are on DRC
    for (uint32_t i = 0; (i < tvSize) && (i < tvElements.size()); ++i) {
        uint32_t n;
        for (n = 0; (n < drcSize) && (n < drcElements.size()); n++) {
            if (tvElements[i] == drcElements[n])
                break;
        }
        if (n == drcElements.size()) {
            tvElements[i]->process();
        }
    }

    if (pendingKeyboardFrames > 0 && --pendingKeyboardFrames == 0) {
        openTextKeyboard(pendingKeyboardMaxLength);
    }

    if (keyboardInstance != nullptr && keyboardInstance->isReady()) {
        //! must run every frame, also while the keyboard is fading out
        if (keyboardInstance->checkResult()) {
            std::string result = keyboardInstance->getResult();
            bool confirmed     = keyboardInstance->wasConfirmed();

            currentTvFrame->clearState(GuiElement::STATE_DISABLED);
            currentDrcFrame->clearState(GuiElement::STATE_DISABLED);
            mainSwitchButtonFrame->clearState(GuiElement::STATE_DISABLED);
            inputCooldown = 15;

            if (keyboardPurpose == KeyboardPurpose::Search) {
                if (confirmed) {
                    DEBUG_FUNCTION_LINE("Search filter: \"%s\"", result.c_str());
                    currentTvFrame->setFilter(result);
                    if (currentDrcFrame != currentTvFrame) {
                        currentDrcFrame->setFilter(result);
                    }
                }
            } else {
                //! folder names: one line, no surrounding spaces
                std::string name;
                for (char c : result) {
                    name += (c == '\t' || c == '\n' || c == '\r') ? ' ' : c;
                }
                name.erase(0, name.find_first_not_of(' '));
                name.erase(name.find_last_not_of(' ') + 1);

                if (!confirmed || name.empty()) {
                    // nothing to do
                } else if (keyboardPurpose == KeyboardPurpose::NewFolder) {
                    uint64_t folder = Folders::createFolder(name);
                    moveTitle(menuTarget, folder);
                } else {
                    Folders::renameFolder(menuTarget, name);
                    refreshFolderViews({menuTarget}, Lang::trf("Renamed to \"%s\"", name));
                }
            }
            keyboardPurpose = KeyboardPurpose::Search;
        }
    }
}

bool MainWindow::isKeyboardOpen() const {
    return keyboardInstance != nullptr && keyboardInstance->isOpen();
}

void MainWindow::OnGameTitleListChanged(GameList *list) {
    currentTvFrame->OnGameTitleListUpdated(list);
    if (currentTvFrame != currentDrcFrame) {
        currentDrcFrame->OnGameTitleListUpdated(list);
    }
}

void MainWindow::OnGameTitleUpdated(gameInfo *info) {
    currentTvFrame->OnGameTitleUpdated(info);
    if (currentTvFrame != currentDrcFrame) {
        currentDrcFrame->OnGameTitleUpdated(info);
    }
}

void MainWindow::OnGameTitleAdded(gameInfo *info) {
    currentTvFrame->OnGameTitleAdded(info);
    if (currentTvFrame != currentDrcFrame) {
        currentDrcFrame->OnGameTitleAdded(info);
    }
}

void MainWindow::update(GuiController *controller) {
    //! dont read behind the initial elements in case one was added
    //uint32_t tvSize = tvElements.size();

    //! the switch button badge follows the controller used last
    if (controller->data.buttons_d != 0) {
        lastWpadChannel = (controller->chan & GuiTrigger::CHANNEL_1) ? -1 : controller->chanIdx - 1;
        bool wiiRemote  = (controller->chan & GuiTrigger::CHANNEL_1) == 0 && static_cast<const WPadInput *>(controller)->isWiiRemote();
        setBadgeController(wiiRemote);
    }

    //! buttons for every controller (Pro Controller / Wii Remote too, without a GamePad)
    bool idle = accountFrame == nullptr && listMenu == nullptr && !isKeyboardOpen() && pendingKeyboardFrames == 0 && !launchInProgress && !isInputBlocked();
    if (idle && currentDrcFrame != nullptr && tvInfo != nullptr) {
        if ((controller->data.buttons_d & GuiTrigger::BUTTON_X) && false) {
            //! back to the GamePad: the TV shows the game info again (not the ZR mirror)
            if (gridOnTv && !tvInfoEnabled) {
                tvInfoEnabled = true;
            }
            setGridOnTv(!gridOnTv);
            return;
        }
        if (controller->data.buttons_d & GuiTrigger::BUTTON_MINUS) {
            openAccountSelect(true);
            return;
        }
        //! ZR: next page of a long description on the TV. With the carousel: the info of the
        //! selected title, ZR again turns its pages (or goes back to the carousel)
        if (controller->data.buttons_d & GuiTrigger::BUTTON_ZR) {
            if (!carouselInfoShown) {
                carouselInfoShown = true; // the info on the TV, in every screen layout
            } else {
                if (tvInfo->isVisible()) {
                    tvInfo->nextPage();
                }
                if (drcInfo != nullptr && drcInfo->isVisible()) {
                    drcInfo->nextPage();
                }
            }
        }
        //! B: from the info back to the carousel (and nothing else: a folder stays open)
        if ((controller->data.buttons_d & GuiTrigger::BUTTON_B) && carouselInfoShown) {
            carouselInfoShown = false;
            Sounds::play(Sounds::Id::Back);
            return;
        }
        //! L / R with the carousel on the GamePad: the next / previous letter, not a page
        if (carouselOnDrc() && (controller->data.buttons_d & (GuiTrigger::BUTTON_L | GuiTrigger::BUTTON_R))) {
            jumpLetter((controller->data.buttons_d & GuiTrigger::BUTTON_R) ? 1 : -1);
            auto *pad = const_cast<GuiController *>(controller);
            pad->data.buttons_d &= ~(GuiTrigger::BUTTON_L | GuiTrigger::BUTTON_R);
            pad->data.buttons_h &= ~(GuiTrigger::BUTTON_L | GuiTrigger::BUTTON_R);
        }
        //! Wii Remote: the system keeps HOME for its HOME Menu, so B opens the launchiine menu
        //! on the main grid, where B has nothing to close (in a folder or a search it goes back)
        bool wiiRemote = (controller->chan & GuiTrigger::CHANNEL_1) == 0 && static_cast<const WPadInput *>(controller)->isWiiRemote();
        if (wiiRemote && (controller->data.buttons_d & GuiTrigger::BUTTON_B)) {
            GuiTitleBrowser *grid = gridOnTv ? currentTvFrame : currentDrcFrame;
            if (grid != nullptr && grid->getCurrentFolder() == 0 && !grid->isSearching()) {
                OnSettingsButtonClicked(nullptr);
                return;
            }
        }
    }

    if (accountFrame != nullptr) {
        //! the user picker takes all input while it is open
        accountFrame->update(controller);
    } else if (listMenu != nullptr) {
        listMenu->update(controller);
    } else if (controller->chan & GuiTrigger::CHANNEL_1) {
        uint32_t drcSize = drcElements.size();
        auto *pad        = const_cast<GuiController *>(controller);
        bool onDrc       = carouselOnDrc() && drcCarousel != nullptr && drcCarousel->isVisible();
        //! carousel on the GamePad: a tap on the left / right third moves one cover, in the
        //! middle it is A (start / open the folder). The hidden grid gets no touches.
        bool tap         = pad->data.touched && pad->data.validPointer && !drcTouchedBefore;
        drcTouchedBefore = pad->data.touched;
        //! the info on the GamePad: a tap turns its page, the grid under it gets no touches
        bool drcInfoShown = drcInfo != nullptr && drcInfo->isVisible();
        if (drcInfoShown && tap && idle && pad->data.y > -260 && pad->data.y < 250) {
            drcInfo->nextPage();
        }
        onDrc = onDrc || drcInfoShown;
        if (onDrc && !drcInfoShown && tap && idle && pad->data.y > -260 && pad->data.y < 250) {
            int32_t third = width / 6;
            if (pad->data.x < -third || pad->data.x > third) {
                auto order = currentDrcFrame->getDisplayOrder();
                order.erase(std::remove(order.begin(), order.end(), 0ULL), order.end());
                auto it = std::find(order.begin(), order.end(), currentDrcFrame->getSelectedGame());
                if (it != order.end()) {
                    if (pad->data.x < -third && it != order.begin()) {
                        currentDrcFrame->selectTitle(*(it - 1));
                    } else if (pad->data.x > third && it + 1 != order.end()) {
                        currentDrcFrame->selectTitle(*(it + 1));
                    }
                }
            } else {
                uint64_t selected = currentDrcFrame->getSelectedGame();
                if (Folders::isFolder(selected)) {
                    currentDrcFrame->openFolder(selected);
                    OnFolderOpened(currentDrcFrame, selected);
                } else if (selected != 0) {
                    currentDrcFrame->gameLaunchClicked(currentDrcFrame, selected);
                }
            }
        }

        for (uint32_t i = 0; (i < drcSize) && (i < drcElements.size()); ++i) {
            if (onDrc && (drcElements[i] == currentDrcFrame || drcElements[i] == drcCarousel)) {
                bool touched           = pad->data.touched;
                bool validPointer      = pad->data.validPointer;
                pad->data.touched      = false;
                pad->data.validPointer = false;
                drcElements[i]->update(controller);
                pad->data.touched      = touched;
                pad->data.validPointer = validPointer;
                continue;
            }
            drcElements[i]->update(controller);
        }
        //! grid on the TV: the GamePad buttons drive it, touches on the GamePad stay there
        if (gridOnTv && currentTvFrame != nullptr) {
            auto *pad              = const_cast<GuiController *>(controller);
            bool touched           = pad->data.touched;
            bool validPointer      = pad->data.validPointer;
            pad->data.touched      = false;
            pad->data.validPointer = false;
            currentTvFrame->update(controller);
            pad->data.touched      = touched;
            pad->data.validPointer = validPointer;
        }
    } else {
        //! wireless controllers (Pro Controller, Wii Remote, Classic Controller) drive the grid
        //! wherever it is. Their pointer only makes sense on the TV.
        auto *pad         = const_cast<GuiController *>(controller);
        bool validPointer = pad->data.validPointer;
        int32_t pointerX  = pad->data.x;
        int32_t pointerY  = pad->data.y;
        //! the TV pointer must not click anything on the GamePad screen
        auto pointerOff = [pad]() {
            pad->data.validPointer = false;
            pad->data.x            = WPadInput::OFF_SCREEN;
            pad->data.y            = WPadInput::OFF_SCREEN;
        };
        auto pointerBack = [pad, validPointer, pointerX, pointerY]() {
            pad->data.validPointer = validPointer;
            pad->data.x            = pointerX;
            pad->data.y            = pointerY;
        };
        bool tvShowsInfo = !gridOnTv && tvInfoEnabled && tvInfo != nullptr;
        if (tvShowsInfo && false && validPointer && (pad->data.buttons_d & GuiTrigger::BUTTON_A) && idle) {
            //! a Wii Remote pointing at the TV while the TV only shows the game info: there is
            //! nothing to click there, and A used to launch the game selected on the GamePad.
            //! Bring the grid to the TV instead, so the pointer can select and launch.
            setGridOnTv(true);
            return;
        }
        if (tvShowsInfo) {
            //! grid on the GamePad, game info on the TV
            pointerOff();
            uint32_t drcSize = drcElements.size();
            for (uint32_t i = 0; (i < drcSize) && (i < drcElements.size()); ++i) {
                drcElements[i]->update(controller);
            }
            pointerBack();
        } else {
            uint32_t tvSize = tvElements.size();
            for (uint32_t i = 0; (i < tvSize) && (i < tvElements.size()); ++i) {
                tvElements[i]->update(controller);
            }
            //! the menu buttons (ZL, ZR, +) stay on the GamePad
            if (gridOnTv && mainSwitchButtonFrame != nullptr) {
                pointerOff();
                mainSwitchButtonFrame->update(controller);
                pointerBack();
            }
        }
    }

    //    //! only update TV elements that are not updated yet because they are on DRC
    //    for(uint32_t i = 0; (i < tvSize) && (i < tvElements.size()); ++i)
    //    {
    //        uint32_t n;
    //        for(n = 0; (n < drcSize) && (n < drcElements.size()); n++)
    //        {
    //            if(tvElements[i] == drcElements[n])
    //                break;
    //        }
    //        if(n == drcElements.size())
    //        {
    //            tvElements[i]->update(controller);
    //        }
    //    }

    if (controller->chanIdx >= 1 && controller->chanIdx <= 4 && controller->data.validPointer) {
        int32_t wpadIdx = controller->chanIdx - 1;
        float posX      = controller->data.x;
        float posY      = controller->data.y;
        pointerImg[wpadIdx]->setPosition(posX, posY);
        pointerImg[wpadIdx]->setAngle(controller->data.pointerAngle);
        pointerValid[wpadIdx] = true;
    }
}

void MainWindow::drawDrc(CVideo *video) {
    for (uint32_t i = 0; i < drcElements.size(); ++i) {
        drcElements[i]->draw(video);
    }

    for (int32_t i = 0; i < 4; i++) {
        if (pointerValid[i]) {
            pointerImg[i]->setAlpha(0.5f);
            pointerImg[i]->draw(video);
            pointerImg[i]->setAlpha(1.0f);
        }
    }

    if (keyboardInstance != nullptr && keyboardInstance->isReady()) {
        keyboardInstance->drawDRC();
    }
}

void MainWindow::drawTv(CVideo *video) {
    for (uint32_t i = 0; i < tvElements.size(); ++i) {
        tvElements[i]->draw(video);
    }

    for (int32_t i = 0; i < 4; i++) {
        if (pointerValid[i]) {
            pointerImg[i]->draw(video);
            pointerValid[i] = false;
        }
    }
    if (keyboardInstance != nullptr && keyboardInstance->isReady()) {
        keyboardInstance->drawTV();
    }
}

void MainWindow::SetupMainView() {
    //! start on the title that was launched last
    uint64_t lastTitle = loadLastTitle();
    startTitle         = lastTitle;

    currentTvFrame = new GuiIconGrid(width, height, lastTitle, true);

    currentTvFrame->setEffect(EFFECT_FADE, 10, 255);
    currentTvFrame->setState(GuiElement::STATE_DISABLED);
    currentTvFrame->effectFinished.connect(this, &MainWindow::OnOpenEffectFinish);

    appendTv(currentTvFrame);

    currentDrcFrame = new GuiIconGrid(width, height, lastTitle, false);
    currentDrcFrame->setEffect(EFFECT_FADE, 10, 255);
    currentDrcFrame->setState(GuiElement::STATE_DISABLED);
    currentDrcFrame->effectFinished.connect(this, &MainWindow::OnOpenEffectFinish);

    if (currentTvFrame != currentDrcFrame) {
        currentDrcFrame->setEffect(EFFECT_FADE, 10, 255);
        currentDrcFrame->setState(GuiElement::STATE_DISABLED);
        currentDrcFrame->effectFinished.connect(this, &MainWindow::OnOpenEffectFinish);
    }

    //! reconnect only to DRC game selection change
    currentTvFrame->gameSelectionChanged.disconnect(this);
    currentDrcFrame->gameSelectionChanged.disconnect(this);
    currentTvFrame->gameLaunchClicked.disconnect(this);
    currentDrcFrame->gameLaunchClicked.disconnect(this);


    if (currentTvFrame != currentDrcFrame) {
        currentTvFrame->gameSelectionChanged.connect(this, &MainWindow::OnGameSelectionChange);
        currentTvFrame->gameLaunchClicked.connect(this, &MainWindow::OnGameLaunchSplashScreen);
    }

    currentDrcFrame->gameSelectionChanged.connect(this, &MainWindow::OnGameSelectionChange);
    currentDrcFrame->gameLaunchClicked.connect(this, &MainWindow::OnGameLaunchSplashScreen);
    connectFolderSignals();

    mainSwitchButtonFrame = new MainDrcButtonsFrame(width, height);
    mainSwitchButtonFrame->settingsButtonClicked.connect(this, &MainWindow::OnSettingsButtonClicked);
    mainSwitchButtonFrame->gameListFilterClicked.connect(this, &MainWindow::OnGameListFilterButtonClicked);
    mainSwitchButtonFrame->setState(GuiElement::STATE_DISABLED);
    mainSwitchButtonFrame->setEffect(EFFECT_FADE, 10, 255);
    mainSwitchButtonFrame->setState(GuiElement::STATE_DISABLED);
    mainSwitchButtonFrame->effectFinished.connect(this, &MainWindow::OnOpenEffectFinish);

    appendDrc(currentDrcFrame);
    append(mainSwitchButtonFrame);

    tvInfo = new TvInfoFrame(width, height);
    appendTv(tvInfo);
    auto carouselResolver = [this](uint64_t id) {
        TvCarouselFrame::Item item;
        if (Folders::isFolder(id)) {
            item.name        = Folders::folderName(id);
            item.icon        = currentDrcFrame != nullptr ? currentDrcFrame->folderIcon(id) : nullptr;
            item.folder      = true;
            item.folderColor = Folders::folderColor(id);
            auto key         = gameDbKeys.find(id);
            item.gameDbId    = key != gameDbKeys.end() ? key->second : "";
        } else if (gameInfo *info = gameList.getGameInfo(id)) {
            item.name     = info->longName.empty() ? info->name : info->longName;
            auto key      = gameDbKeys.find(id);
            item.gameDbId = key != gameDbKeys.end() ? key->second : "";
            item.icon     = info->imageData;
        }
        return item;
    };
    tvCarousel = new TvCarouselFrame(width, height, carouselResolver);
    tvCarousel->setVisible(false);
    appendTv(tvCarousel);
    //! GamePad: over the grid (which keeps the buttons: A, B, Y, +), under the user button,
    //! the switch button and the ZL / ZR / + buttons
    drcCarousel = new TvCarouselFrame(width, height, carouselResolver);
    drcCarousel->setVisible(false);
    for (uint32_t i = 0; i < drcElements.size(); i++) {
        if (drcElements[i] == currentDrcFrame) {
            insertDrc(i + 1, drcCarousel);
            break;
        }
    }
    //! ZR on the GamePad: the same info as on the TV, over the grid and the carousel
    drcInfo = new TvInfoFrame(width, height);
    drcInfo->setVisible(false);
    for (uint32_t i = 0; i < drcElements.size(); i++) {
        if (drcElements[i] == drcCarousel) {
            insertDrc(i + 1, drcInfo);
            break;
        }
    }
    appendDrc(userFrame);

    setupSwapButton();
    loadScreenSettings();
}

namespace {
    constexpr const char *SCREEN_SETTINGS = LAUNCHIINE_SETTINGS "/screens.txt";
}

void MainWindow::setupSwapButton() {
    //! GamePad: round button top right (textures 1.5x)
    swapData  = Resources::GetImageData("swapButton.png");
    swapImage = new GuiImage(swapData);
    swapImage->setScale(1.0f / 1.5f);
    swapButton = new GuiButton(swapImage->getWidth() / 1.5f, swapImage->getHeight() / 1.5f);
    swapButton->setImage(swapImage);
    swapButton->setAlignment(ALIGN_RIGHT | ALIGN_TOP);
    swapButton->setPosition(-6, 2);
    swapButton->setTrigger(&swapTouchTrigger);
    swapButton->setEffectGrow();
    swapButton->clicked.connect(this, &MainWindow::OnSwapButtonClicked);
    swapFrame = new GuiFrame(width, height);
    swapFrame->append(swapButton);

    //! small round badge with the button, on the switch button's lower right edge
    badgeData = Resources::GetImageData("buttonBadge.png");
    swapFrame->append(makeBadge(badgeImage, badgeText, ALIGN_RIGHT | ALIGN_TOP, -2, -64));
    appendDrc(swapFrame);

    //! TV: corner piece bottom right while the grid is on the TV (a hint for the X button)
    swapTvData  = Resources::GetImageData("swapTvCorner.png");
    swapTvImage = new GuiImage(swapTvData);
    swapTvImage->setScale(1.0f / 1.5f);
    swapTvImage->setAlignment(ALIGN_RIGHT | ALIGN_BOTTOM);
    swapTvFrame = new GuiFrame(width, height);
    swapTvFrame->append(swapTvImage);
    swapTvFrame->append(makeBadge(badgeTvImage, badgeTvText, ALIGN_RIGHT | ALIGN_BOTTOM, -10, 10));
}

GuiFrame *MainWindow::makeBadge(GuiImage *&image, GuiText *&text, int32_t alignment, float x, float y) {
    auto *frame = new GuiFrame(36, 36);
    frame->setAlignment(alignment);
    frame->setPosition(x, y);
    image = new GuiImage(badgeData);
    image->setScale(1.0f / 1.5f);
    image->setAlignment(ALIGN_CENTER | ALIGN_MIDDLE);
    text = new GuiText(badgeWiiRemote ? "1" : "X", 22, Theme::textMuted());
    text->setAlignment(ALIGN_CENTER | ALIGN_MIDDLE);
    text->setPosition(0, 1);
    frame->append(image);
    frame->append(text);
    badgeFrames.push_back(frame);
    return frame;
}

void MainWindow::setBadgeController(bool wiiRemote) {
    if (wiiRemote == badgeWiiRemote || badgeText == nullptr || badgeTvText == nullptr) {
        return;
    }
    badgeWiiRemote = wiiRemote;
    badgeText->setText(wiiRemote ? "1" : "X");
    badgeTvText->setText(wiiRemote ? "1" : "X");
}

void MainWindow::OnSwapButtonClicked(GuiButton *button, const GuiController *controller, GuiTrigger *trigger) {
    if (listMenu == nullptr && accountFrame == nullptr && !launchInProgress) {
        if (gridOnTv && !tvInfoEnabled) {
            tvInfoEnabled = true;
        }
        setGridOnTv(!gridOnTv);
    }
}

void MainWindow::setScreenMode(int32_t mode) {
    if (gridOnTv) {
        setGridOnTv(false); // the grid stays on the GamePad (the TV shows a copy or the carousel)
    }
    screenMode        = mode;
    carouselInfoShown = false;
    tvInfoEnabled     = true;
    DEBUG_FUNCTION_LINE("Screens: %s", mode == 0 ? "carousel on both" : (mode == 1 ? "grid on both" : "grid on the GamePad, carousel on the TV"));
    saveScreenSettings();
}

void MainWindow::jumpLetter(int32_t dir) {
    if (currentDrcFrame == nullptr) {
        return;
    }
    auto order = currentDrcFrame->getDisplayOrder();
    order.erase(std::remove(order.begin(), order.end(), 0ULL), order.end());
    auto letterOf = [this](uint64_t id) -> char {
        std::string name;
        if (Folders::isFolder(id)) {
            return '\x01'; // the folders come first, as one group
        }
        if (gameInfo *info = gameList.getGameInfo(id)) {
            name = info->longName.empty() ? info->name : info->longName;
        }
        for (char c : name) {
            if (isalpha((unsigned char) c)) {
                return (char) toupper((unsigned char) c);
            }
            if (isdigit((unsigned char) c)) {
                return '#';
            }
            if ((unsigned char) c >= 0x80) {
                return c; // a letter with an accent: its first byte
            }
        }
        return '\x02';
    };
    auto it = std::find(order.begin(), order.end(), currentDrcFrame->getSelectedGame());
    if (it == order.end()) {
        return;
    }
    int32_t i      = (int32_t) (it - order.begin());
    char letter    = letterOf(order[i]);
    int32_t target = i;
    if (dir > 0) {
        while (target < (int32_t) order.size() && letterOf(order[target]) == letter) {
            target++;
        }
        if (target >= (int32_t) order.size()) {
            return; // the last letter
        }
    } else {
        //! L: the first title of this letter; already there, the first of the letter before
        while (target > 0 && letterOf(order[target - 1]) == letter) {
            target--;
        }
        if (target == i && target > 0) {
            char before = letterOf(order[target - 1]);
            target--;
            while (target > 0 && letterOf(order[target - 1]) == before) {
                target--;
            }
        }
        if (target == i) {
            return;
        }
    }
    currentDrcFrame->selectTitle(order[target]);
}

void MainWindow::setGridOnTv(bool onTv) {
    if (tvInfo == nullptr || currentTvFrame == nullptr || currentDrcFrame == nullptr) {
        return;
    }
    gridOnTv = onTv;
    if (onTv) {
        //! TV: the grid and the corner hint. GamePad: the game info under its buttons
        removeTv(tvInfo);
        insertDrc(0, tvInfo);
        removeDrc(currentDrcFrame);
        appendTv(swapTvFrame);
    } else {
        removeDrc(tvInfo);
        removeTv(swapTvFrame);
        insertDrc(0, currentDrcFrame);
        appendTv(tvInfo);
    }
    //! the same selection on both grids
    currentTvFrame->setSelectedGame(currentDrcFrame->getSelectedGame());
    DEBUG_FUNCTION_LINE("Icon grid on the %s", onTv ? "TV" : "GamePad");
    saveScreenSettings();
}

void MainWindow::loadScreenSettings() {
    uint8_t *buffer = nullptr;
    uint32_t size   = 0;
    if (FSUtils::LoadFileToMem(SCREEN_SETTINGS, &buffer, &size) <= 0 || buffer == nullptr) {
        return;
    }
    std::string text((const char *) buffer, size);
    free(buffer);
    //! the ZR mirror mode is gone: the TV always shows the game info when the grid is on the GamePad
    tvInfoEnabled = true;
    //! "layout=N"; before: "screens=" (0 both, 1 TV carousel, 2 grid + info) and "carousel=1"
    size_t layout  = text.find("layout=");
    size_t screens = text.find("screens=");
    if (layout != std::string::npos) {
        screenMode = std::clamp(atoi(text.c_str() + layout + 7), 0, 2);
    } else if (screens != std::string::npos) {
        int32_t old = atoi(text.c_str() + screens + 8);
        screenMode  = old == 1 ? 2 : (old == 2 ? 1 : 0);
    } else if (text.find("carousel=") != std::string::npos) {
        screenMode = text.find("carousel=1") != std::string::npos ? 2 : 1;
    }
}

void MainWindow::saveScreenSettings() {
    std::string text = std::string("gridOnTv=") + (gridOnTv ? "1" : "0") + "\ntvInfo=" + (tvInfoEnabled ? "1" : "0") + "\nlayout=" + std::to_string(screenMode) + "\n";
    FSUtils::CreateSubfolder(LAUNCHIINE_SETTINGS);
    FSUtils::saveBufferToFile(SCREEN_SETTINGS, (void *) text.data(), text.size());
}

void MainWindow::updateTvInfo(uint64_t titleId) {
    if (titleId != carouselSelected) {
        carouselSelected  = titleId;
        carouselInfoShown = false; // the selection moved: back to the carousel
    }
    std::string name;
    std::string dbId;
    GuiImageData *icon = nullptr;
    if (Folders::isFolder(titleId)) {
        name     = Folders::folderName(titleId);
        auto key = gameDbKeys.find(titleId); // a cover of its own, named like the folder
        dbId     = key != gameDbKeys.end() ? key->second : "";
        icon     = currentDrcFrame != nullptr ? currentDrcFrame->folderIcon(titleId) : nullptr;
    } else {
        gameInfo *info = gameList.getGameInfo(titleId);
        if (info != nullptr) {
            name     = info->longName.empty() ? info->name : info->longName;
            auto key = gameDbKeys.find(titleId);
            dbId     = key != gameDbKeys.end() ? key->second : "";
            icon     = info->imageData;
        }
    }
    tvInfo->showTitle(titleId, name, dbId, icon); // cheap when nothing changed
    if (drcInfo != nullptr && drcInfo->isVisible()) {
        drcInfo->showTitle(titleId, name, dbId, icon);
    }

    //! load the covers of this page and the ones next to it, so paging with L/R shows them at once
    if (gameDbStarted && currentDrcFrame != nullptr) {
        constexpr int32_t PER_PAGE  = 15;
        std::vector<uint64_t> order = currentDrcFrame->getDisplayOrder();
        auto it                     = std::find(order.begin(), order.end(), titleId);
        int32_t page                = it == order.end() ? 0 : (int32_t) (it - order.begin()) / PER_PAGE;
        int64_t key                 = ((int64_t) currentDrcFrame->getDisplayOrderVersion() << 16) | page;
        if (key != prefetchKey) {
            prefetchKey = key;
            std::vector<std::string> ids;
            for (int32_t p : {page, page + 1, page - 1}) {
                for (int32_t i = p * PER_PAGE; i >= 0 && i < (p + 1) * PER_PAGE && i < (int32_t) order.size(); i++) {
                    auto key       = gameDbKeys.find(order[i]);
                    std::string id = key != gameDbKeys.end() ? key->second : "";
                    if (!id.empty()) {
                        ids.push_back(id);
                    }
                }
            }
            GameDb::prefetchCovers(ids);
        }
    }
}

void MainWindow::OnGameListFilterButtonClicked(GuiElement *element) {
    if (!currentTvFrame || !currentDrcFrame || !mainSwitchButtonFrame) {
        return;
    }

    if (listMenu != nullptr || pendingKeyboardFrames > 0) {
        return;
    }
    keyboardPurpose = KeyboardPurpose::Search;
    openTextKeyboard(-1);
}

void MainWindow::openTextKeyboard(int32_t maxTextLength) {
    if (keyboardInstance == nullptr) {
        keyboardInstance = new KeyboardHelper();
    }
    if (keyboardInstance->isReady() && !keyboardInstance->isOpen()) {
        if (keyboardInstance->openKeyboard(maxTextLength, lastWpadChannel)) {
            currentTvFrame->setState(GuiElement::STATE_DISABLED);
            currentDrcFrame->setState(GuiElement::STATE_DISABLED);
            mainSwitchButtonFrame->setState(GuiElement::STATE_DISABLED);
            return;
        }
    }
    keyboardPurpose = KeyboardPurpose::Search;
}

void MainWindow::OnOpenEffectFinish(GuiElement *element) {
    //! once the menu is open reset its state and allow it to be "clicked/hold"
    element->effectFinished.disconnect(this);
    element->clearState(GuiElement::STATE_DISABLED);
}

void MainWindow::OnCloseEffectFinish(GuiElement *element) {
    DEBUG_FUNCTION_LINE("Remove %08X", element);
    //! remove element from draw list and push to delete queue
    remove(element);
    AsyncExecutor::pushForDelete(element);
}

void MainWindow::OnSettingsButtonClicked(GuiElement *element) {
    if (listMenu != nullptr || accountFrame != nullptr || launchInProgress || isKeyboardOpen() || pendingKeyboardFrames > 0) {
        return;
    }
    menuKind = MenuKind::Settings;
    //! inside a folder: its settings too, for controllers that can't tap the wrench
    GuiTitleBrowser *grid = gridOnTv ? currentTvFrame : currentDrcFrame;
    menuFolder            = grid != nullptr ? grid->getCurrentFolder() : 0;
    std::string theme     = Lang::tr(Theme::isDark() ? "Light theme" : "Dark theme");
    std::string tvView    = Lang::tr("Screens");
    if (menuFolder != 0) {
        openListMenu("launchiine", {Lang::tr("Folder settings"), Lang::tr("System Settings"), Lang::tr("Original Wii U Menu"), tvView, theme});
    } else {
        openListMenu("launchiine", {Lang::tr("System Settings"), Lang::tr("Original Wii U Menu"), tvView, theme});
    }
}

namespace {
    constexpr const char *ENVIRONMENTS_DIR = "fs:/vol/external01/wiiu/environments";
    //! stays in sd:/wiiu/launchiine/: the helper plugin reads it there (see Paths.h)
    constexpr const char *RESTORE_MARKER = LAUNCHIINE_DIR "/restore-men.txt";
    constexpr const char *HELPER_PLUGIN  = "launchiine_helper.wps";

    bool fileExists(const std::string &path) {
        struct stat st {};
        return stat(path.c_str(), &st) == 0;
    }

    //! the environment launchiine runs from: aroma, or the only one with a men.rpx
    std::string launchiineEnvironment() {
        std::string aroma = std::string(ENVIRONMENTS_DIR) + "/aroma";
        if (fileExists(aroma + "/men.rpx")) {
            return aroma;
        }
        std::string found;
        DIR *dir = opendir(ENVIRONMENTS_DIR);
        if (dir != nullptr) {
            struct dirent *entry;
            while ((entry = readdir(dir)) != nullptr) {
                std::string path = std::string(ENVIRONMENTS_DIR) + "/" + entry->d_name;
                if (entry->d_name[0] != '.' && fileExists(path + "/men.rpx")) {
                    found = path;
                    break;
                }
            }
            closedir(dir);
        }
        return found;
    }
} // namespace

void MainWindow::openOriginalMenu() {
    std::string environment = launchiineEnvironment();
    if (environment.empty()) {
        refreshFolderViews({}, Lang::tr("men.rpx not found on the SD card"));
        return;
    }
    //! without the helper nothing would rename men.rpx back: the console would stay on the
    //! original menu until the file is renamed on a PC
    if (!fileExists(environment + "/plugins/" + HELPER_PLUGIN)) {
        refreshFolderViews({}, Lang::trf("Needs %s in the plugins folder (see README)", HELPER_PLUGIN));
        return;
    }
    std::string men      = environment + "/men.rpx";
    std::string disabled = environment + "/men.rpx.launchiine-off";
    std::string marker   = disabled + "\n" + men + "\n";
    FSUtils::CreateSubfolder(LAUNCHIINE_DIR);
    if (FSUtils::saveBufferToFile(RESTORE_MARKER, (void *) marker.data(), marker.size()) != (int32_t) marker.size()) {
        refreshFolderViews({}, Lang::tr("Could not write to the SD card"));
        return;
    }
    if (rename(men.c_str(), disabled.c_str()) != 0) {
        ::remove(RESTORE_MARKER);
        refreshFolderViews({}, Lang::tr("Could not rename men.rpx"));
        return;
    }
    DEBUG_FUNCTION_LINE("Starting the original Wii U Menu (%s renamed, the helper plugin restores it)", men.c_str());
    launchInProgress = true;
    gameList.setPaused(true);
    stopTitleLoader();
    SYSLaunchMenu();
}

//! Saves the other theme and starts launchiine again (the Wii U Menu title is launchiine
//! itself), so every screen is built with the new images and colors.
void MainWindow::switchTheme() {
    bool dark = !Theme::isDark();
    if (!Theme::saveDark(dark)) {
        refreshFolderViews({}, Lang::tr("Could not write to the SD card"));
        return;
    }
    DEBUG_FUNCTION_LINE("Theme: switching to %s, restarting", dark ? "dark" : "light");
    launchInProgress = true;
    gameList.setPaused(true);
    stopTitleLoader();
    SYSLaunchMenu();
}

void MainWindow::openSystemSettings() {
    //! _SYSLaunchSettings() blocks forever when called from the menu. Launch the System
    //! Settings title the same way as tapping its icon instead.
    uint64_t settingsTitleId = 0;
    gameList.lock();
    for (auto *info : gameList.getFullGameList()) {
        if (info->appType == MCP_APP_TYPE_SYSTEM_SETTINGS) {
            settingsTitleId = info->titleId;
            break;
        }
    }
    gameList.unlock();

    if (settingsTitleId == 0) {
        DEBUG_FUNCTION_LINE("System Settings not found");
        return;
    }
    DEBUG_FUNCTION_LINE("Open System Settings %016llX", settingsTitleId);
    OnGameLaunchSplashScreen(nullptr, settingsTitleId);
}

void MainWindow::connectFolderSignals() {
    for (auto *frame : {currentTvFrame, currentDrcFrame}) {
        frame->folderOpened.disconnect(this);
        frame->folderMembershipChanged.disconnect(this);
        frame->searchCleared.disconnect(this);
        frame->folderMenuRequested.disconnect(this);
        frame->folderOpened.connect(this, &MainWindow::OnFolderOpened);
        frame->folderMembershipChanged.connect(this, &MainWindow::OnFolderMembershipChanged);
        frame->searchCleared.connect(this, &MainWindow::OnSearchCleared);
        frame->folderMenuRequested.connect(this, &MainWindow::OnFolderMenuRequested);
    }
}

std::string MainWindow::titleName(uint64_t titleId) {
    if (Folders::isFolder(titleId)) {
        return Folders::folderName(titleId);
    }
    std::string name;
    gameList.lock();
    for (int32_t i = 0; i < gameList.size(); i++) {
        gameInfo *info = gameList.at(i);
        if (info != nullptr && info->titleId == titleId) {
            name = info->name;
            break;
        }
    }
    gameList.unlock();
    return name;
}

void MainWindow::OnFolderMenuRequested(GuiTitleBrowser *element, uint64_t titleId) {
    if (listMenu != nullptr || accountFrame != nullptr || launchInProgress || isKeyboardOpen() || pendingKeyboardFrames > 0) {
        return;
    }
    menuTarget   = titleId;
    menuNeighbor = element->neighborOf(titleId);
    menuDestinations.clear();

    if (Folders::isFolder(titleId)) {
        //! like the Wii U Menu's folder settings; the built-in folders only change color
        menuKind                        = MenuKind::FolderOptions;
        std::vector<std::string> labels = {Lang::tr("Change color")};
        menuDestinations.push_back(FOLDER_ACTION_COLOR);
        if (Folders::isUserFolder(titleId)) {
            labels.emplace_back(Lang::tr("Rename"));
            menuDestinations.push_back(FOLDER_ACTION_RENAME);
            labels.emplace_back(Lang::tr("Delete folder"));
            menuDestinations.push_back(FOLDER_ACTION_DELETE);
        }
        openListMenu(Lang::trf("Folder settings: %s", Folders::folderName(titleId)), labels);
        return;
    }

    menuKind         = MenuKind::MoveTitle;
    uint64_t current = Folders::folderOf(titleId);
    uint64_t natural = Folders::naturalFolder(titleId);
    std::vector<std::string> labels;
    if (current != 0) {
        menuDestinations.push_back(0);
        labels.emplace_back(Lang::tr("Main grid"));
    }
    //! the fixed folders take any title (a forwarder like The Homebrew Channel into Homebrew),
    //! the title's own one first
    for (uint64_t fixed : {natural, Folders::FOLDER_HOMEBREW, Folders::FOLDER_SYSTEM}) {
        if (fixed == 0 || fixed == current || std::find(menuDestinations.begin(), menuDestinations.end(), fixed) != menuDestinations.end()) {
            continue;
        }
        menuDestinations.push_back(fixed);
        labels.push_back(Lang::trf("%s folder", Folders::folderName(fixed)));
    }
    for (auto &folder : Folders::userFolders()) {
        if (folder.id != current) {
            menuDestinations.push_back(folder.id);
            labels.push_back(folder.name);
        }
    }
    menuDestinations.push_back(NEW_FOLDER);
    labels.emplace_back(Lang::tr("New folder..."));

    std::string name = titleName(titleId);
    openListMenu(name.empty() ? std::string(Lang::tr("Move to")) : Lang::trf("Move \"%s\" to", name), labels);
}

void MainWindow::openListMenu(const std::string &title, const std::vector<std::string> &options) {
    closeListMenu();
    listMenu = new ListMenuFrame(width, height, title, options);
    listMenu->optionChosen.connect(this, &MainWindow::OnListMenuChosen);
    listMenu->cancelled.connect(this, &MainWindow::OnListMenuCancelled);
    append(listMenu);
}

void MainWindow::closeListMenu() {
    if (listMenu == nullptr) {
        return;
    }
    listMenu->optionChosen.disconnect(this);
    listMenu->cancelled.disconnect(this);
    remove(listMenu);
    AsyncExecutor::pushForDelete(listMenu);
    listMenu = nullptr;
    //! the A/B press that closed the menu must not reach the grid
    inputCooldown = 15;
}

void MainWindow::OnListMenuCancelled(ListMenuFrame *menu) {
    closeListMenu();
    menuKind = MenuKind::None;
}

void MainWindow::OnListMenuChosen(ListMenuFrame *menu, int32_t index) {
    MenuKind kind = menuKind;
    closeListMenu();
    menuKind = MenuKind::None;

    switch (kind) {
        case MenuKind::MoveTitle: {
            if (index < 0 || index >= (int32_t) menuDestinations.size()) {
                return;
            }
            uint64_t destination = menuDestinations[index];
            if (destination == NEW_FOLDER) {
                keyboardPurpose          = KeyboardPurpose::NewFolder;
                pendingKeyboardMaxLength = 32;
                pendingKeyboardFrames    = 10;
            } else {
                moveTitle(menuTarget, destination);
            }
            break;
        }
        case MenuKind::FolderOptions: {
            if (index < 0 || index >= (int32_t) menuDestinations.size()) {
                return;
            }
            uint64_t action = menuDestinations[index];
            if (action == FOLDER_ACTION_COLOR) {
                menuKind = MenuKind::FolderColor;
                std::vector<std::string> names;
                for (auto &choice : Folders::colorChoices()) {
                    names.emplace_back(Lang::tr(choice.name));
                }
                openListMenu(Lang::trf("Color of %s", Folders::folderName(menuTarget)), names);
            } else if (action == FOLDER_ACTION_RENAME) {
                keyboardPurpose          = KeyboardPurpose::RenameFolder;
                pendingKeyboardMaxLength = 32;
                pendingKeyboardFrames    = 10;
            } else {
                menuKind = MenuKind::ConfirmDelete;
                openListMenu(Lang::trf("Delete \"%s\"?", Folders::folderName(menuTarget)), {Lang::tr("Delete (games go to the main grid)"), Lang::tr("Cancel")});
            }
            break;
        }
        case MenuKind::WiiDisplay: {
            if (index < 0 || index >= (int32_t) wiiDisplayOptions.size()) {
                return;
            }
            auto option = (WiiDisplay::Option) wiiDisplayOptions[index];
            if (!WiiDisplay::apply(option)) {
                DEBUG_FUNCTION_LINE("Could not set the display option, launching anyway");
            }
            WiiDisplay::saveChoice(menuTarget, option);
            startLaunch(menuTarget);
            break;
        }
        case MenuKind::Settings:
            if (menuFolder != 0) {
                if (index == 0) {
                    OnFolderMenuRequested(gridOnTv ? currentTvFrame : currentDrcFrame, menuFolder);
                    break;
                }
                index--;
            }
            if (index == 0) {
                openSystemSettings();
            } else if (index == 1) {
                openOriginalMenu();
            } else if (index == 2) {
                menuKind = MenuKind::Screens;
                openListMenu(Lang::tr("Screens"), {Lang::tr("Carousel on the TV and the GamePad"), Lang::tr("Grid on the TV and the GamePad"),
                                                   Lang::tr("Grid on the GamePad, carousel on the TV")});
            } else if (index == 3) {
                switchTheme();
            }
            break;
        case MenuKind::Screens:
            if (index >= 0 && index <= 2) {
                setScreenMode(index);
            }
            break;
        case MenuKind::FolderColor: {
            auto &choices = Folders::colorChoices();
            if (index < 0 || index >= (int32_t) choices.size()) {
                return;
            }
            Folders::setFolderColor(menuTarget, choices[index].rgb);
            refreshFolderViews({menuTarget}, "");
            break;
        }
        case MenuKind::ConfirmDelete:
            if (index == 0) {
                std::string name = Folders::folderName(menuTarget);
                Folders::deleteFolder(menuTarget);
                refreshFolderViews({menuNeighbor}, Lang::trf("Deleted the folder \"%s\"", name));
            }
            break;
        default:
            break;
    }
}

void MainWindow::moveTitle(uint64_t titleId, uint64_t folder) {
    uint64_t source = Folders::folderOf(titleId);
    Folders::moveTo(titleId, folder);
    DEBUG_FUNCTION_LINE("Moved %016llX from %016llX to %016llX", titleId, source, folder);

    //! a user folder that is now empty is removed
    if (Folders::isUserFolder(source)) {
        bool empty = true;
        gameList.lock();
        for (int32_t i = 0; i < gameList.size() && empty; i++) {
            gameInfo *info = gameList.at(i);
            if (info != nullptr && Folders::folderOf(info->titleId) == source) {
                empty = false;
            }
        }
        gameList.unlock();
        if (empty) {
            Folders::deleteFolder(source);
        }
    }

    std::string message = folder == 0 ? std::string(Lang::tr("Moved to the main grid")) : Lang::trf("Moved to \"%s\"", Folders::folderName(folder));
    //! still visible (e.g. search results): keep it selected; otherwise the title next to it,
    //! or the folder it went into
    refreshFolderViews({titleId, menuNeighbor, folder}, message);
}

void MainWindow::refreshFolderViews(const std::vector<uint64_t> &preferred, const std::string &message) {
    currentDrcFrame->refreshFolders(preferred);
    if (currentTvFrame != currentDrcFrame) {
        currentTvFrame->refreshFolders(preferred);
    }
    currentDrcFrame->showMessage(message);
    if (currentTvFrame != currentDrcFrame) {
        currentTvFrame->showMessage(message);
    }
}

void MainWindow::OnFolderOpened(GuiTitleBrowser *element, uint64_t folder) {
    GuiTitleBrowser *other = element == currentDrcFrame ? currentTvFrame : currentDrcFrame;
    if (other && other != element) {
        other->openFolder(folder);
    }
}

void MainWindow::OnSearchCleared(GuiTitleBrowser *element) {
    GuiTitleBrowser *other = element == currentDrcFrame ? currentTvFrame : currentDrcFrame;
    if (other && other != element) {
        other->setFilter("");
        other->setSelectedGame(element->getSelectedGame());
    }
}

void MainWindow::OnFolderMembershipChanged(GuiTitleBrowser *element) {
    GuiTitleBrowser *other = element == currentDrcFrame ? currentTvFrame : currentDrcFrame;
    if (other && other != element) {
        other->refreshFolders();
    }
}

void MainWindow::OnGameSelectionChange(GuiTitleBrowser *element, uint64_t selectedIdx) {
    if (!currentDrcFrame || !currentTvFrame)
        return;

    //! load icons around what the user is looking at first
    gameList.setFocusTitle(selectedIdx);

    if (element == currentDrcFrame && currentDrcFrame != currentTvFrame) {
        currentTvFrame->setSelectedGame(selectedIdx);
    } else if (element == currentTvFrame && currentDrcFrame != currentTvFrame) {
        currentDrcFrame->setSelectedGame(selectedIdx);
    }
}

void MainWindow::OnGameLaunchSplashScreen(GuiTitleBrowser *element, uint64_t titleID) {
    if (launchInProgress || listMenu != nullptr) {
        //! A pressed twice, or touch + button in the same frame, or a menu is open
        DEBUG_FUNCTION_LINE("Launch already in progress, ignoring %016llX", titleID);
        return;
    }
    if (askWiiDisplay(titleID)) {
        return;
    }
    startLaunch(titleID);
}

bool MainWindow::askWiiDisplay(uint64_t titleId) {
    gameInfo *info = gameList.getGameInfo(titleId);
    if (info == nullptr || isHomebrewTitle(titleId) || isSystemTitleId(titleId)) {
        return false;
    }
    char titlePath[sizeof(info->mcpInfo.path) + 1] = {};
    memcpy(titlePath, info->mcpInfo.path, sizeof(info->mcpInfo.path));
    bool isWii = WiiDisplay::isWiiTitle(titleId, (uint32_t) info->appType, titlePath);
    DEBUG_FUNCTION_LINE("Launch %016llX: appType %08X, path \"%s\", Wii title %d", titleId, (uint32_t) info->appType, titlePath, isWii);
    if (!isWii) {
        return false;
    }
    bool gamePad = WiiDisplay::supportsGamePad(titleId);
    auto options = WiiDisplay::optionsFor(gamePad);
    std::vector<std::string> labels;
    wiiDisplayOptions.clear();
    int32_t selection = 0;
    WiiDisplay::Option last;
    bool hasLast = WiiDisplay::lastChoice(titleId, last);
    for (size_t i = 0; i < options.size(); i++) {
        labels.push_back(WiiDisplay::label(options[i]));
        wiiDisplayOptions.push_back((int32_t) options[i]);
        if (hasLast && options[i] == last) {
            selection = (int32_t) i;
        }
    }
    DEBUG_FUNCTION_LINE("Wii title %016llX (GamePad %d): asking for the display option", titleId, gamePad);
    menuKind   = MenuKind::WiiDisplay;
    menuTarget = titleId;
    closeListMenu();
    listMenu = new ListMenuFrame(width, height, Lang::tr("Select a display option"), labels, selection);
    listMenu->optionChosen.connect(this, &MainWindow::OnListMenuChosen);
    listMenu->cancelled.connect(this, &MainWindow::OnListMenuCancelled);
    append(listMenu);
    return true;
}

void MainWindow::startLaunch(uint64_t titleID) {
    if (launchInProgress) {
        return;
    }
    gameInfo *info = gameList.getGameInfo(titleID);
    if (info != nullptr) {
        launchInProgress = true;
        //! nothing else heavy while launching: the splash screen and the launch get the
        //! render thread and the file system for themselves
        gameList.setPaused(true);
        DEBUG_FUNCTION_LINE("Launch requested for %016llX, loader paused", titleID);
        if (!isHomebrewTitle(titleID)) {
            //! no splash screen of our own: the system shows the game's intro (ours in front
            //! of it made it appear twice, with a cut in between)
            stopMusic();
            OnGameLaunchSplashScreenFinished(nullptr, info, true);
            return;
        }
        Sounds::play(Sounds::Id::Launch);
        auto *splashScreenDRC = new GameSplashScreen(width, height, info, false);
        splashScreenDRC->setEffect(EFFECT_FADE, 15, 255);
        splashScreenDRC->setState(GuiElement::STATE_DISABLED);
        splashScreenDRC->effectFinished.connect(this, &MainWindow::OnOpenEffectFinish);
        splashScreenDRC->gameGameSplashScreenFinished.connect(this, &MainWindow::OnGameLaunchSplashScreenFinished);
        appendDrc(splashScreenDRC);

        auto *splashScreenTV = new GameSplashScreen(width, height, info, true);
        splashScreenTV->setEffect(EFFECT_FADE, 15, 255);
        splashScreenTV->setState(GuiElement::STATE_DISABLED);
        splashScreenTV->effectFinished.connect(this, &MainWindow::OnOpenEffectFinish);
        splashScreenTV->gameGameSplashScreenFinished.connect(this, &MainWindow::OnGameLaunchSplashScreenFinished);
        appendTv(splashScreenTV);
    } else {
        DEBUG_FUNCTION_LINE("Failed to find gameInfo for titleId %016llX", titleID);
    }
}

void MainWindow::OnGameLaunchSplashScreenFinished(GuiElement *element, gameInfo *info, bool launchGame) {
    if (info == nullptr) {
        return;
    }
    if (launchGame) {
        //! when a full title launch was started this process is about to exit.
        //! For everything else (failure, applets that put us into background) allow launching again.
        if (!OnGameLaunch(info->titleId)) {
            //! applets (eShop, browser, ...) come back to us, a failed launch too
            launchInProgress = false;
            gameList.setPaused(false);
            DEBUG_FUNCTION_LINE("No full launch, loader resumed");
        }
    }
    if (element) {
        // immediately remove the splashScreen
        MainWindow::OnCloseEffectFinish(element);
    }
}

extern "C" int32_t SYSSwitchToBrowser(void *);
extern "C" int32_t ACPCheckTitleLaunchByTitleListTypeEx(MCPTitleListType *title, uint32_t unk);
extern "C" int32_t _SYSLaunchTitleByPathFromLauncher(const char *path, uint32_t pathLength);
extern "C" int32_t SYSSwitchToEShop(void *);
extern "C" int32_t _SYSSwitchTo(uint32_t pfid);

bool MainWindow::OnGameLaunch(uint64_t titleId) {

    if (titleId == 0x0005001010040000L ||
        titleId == 0x0005001010040100L ||
        titleId == 0x0005001010040200L) {
        DEBUG_FUNCTION_LINE("Skip launching the Wii U Menu");
        return false;
    }

    if (titleId == 0x000500301001220AL ||
        titleId == 0x000500301001210AL ||
        titleId == 0x000500301001200AL) {
        DEBUG_FUNCTION_LINE("Launching the browser");
        SYSSwitchToBrowser(nullptr);
        return false;
    }
    if (titleId == 0x000500301001400AL ||
        titleId == 0x000500301001410AL ||
        titleId == 0x000500301001420AL) {
        DEBUG_FUNCTION_LINE("Launching the Eshop");
        SYSSwitchToEShop(nullptr);

        return false;
    }
    if (titleId == 0x000500301001800AL ||
        titleId == 0x000500301001810AL ||
        titleId == 0x000500301001820AL) {
        DEBUG_FUNCTION_LINE("Launching the Download Management");
        _SYSSwitchTo(12);
        return false;
    }
    if (titleId == 0x000500301001600AL ||
        titleId == 0x000500301001610AL ||
        titleId == 0x000500301001620AL) {
        DEBUG_FUNCTION_LINE("Launching Miiverse");
        _SYSSwitchTo(9);
        return false;
    }
    if (titleId == 0x000500301001500AL ||
        titleId == 0x000500301001510AL ||
        titleId == 0x000500301001520AL) {
        DEBUG_FUNCTION_LINE("Launching Friendlist");
        _SYSSwitchTo(11);
        return false;
    }
    if (titleId == 0x000500301001300AL ||
        titleId == 0x000500301001310AL ||
        titleId == 0x000500301001320AL) {
        DEBUG_FUNCTION_LINE("Launching TVii");
        _SYSSwitchTo(3);
        return false;
    }

    if (isHomebrewTitle(titleId)) {
        //! Same calls as the Wii U Menu. The homebrew_on_menu plugin hooks both: the first
        //! prepares the RPX loader, the second starts it in place of Health & Safety.
        gameInfo *info = gameList.getGameInfo(titleId);
        if (info == nullptr) {
            DEBUG_FUNCTION_LINE("Unknown homebrew %016llX", titleId);
            return false;
        }
        MCPTitleListType homebrewInfo = info->mcpInfo;
        stopTitleLoader();
        saveLastTitle(titleId);
        //! The Wii U Menu runs the update (patch) check of the title it starts, which the
        //! homebrew_on_menu plugin points at Health & Safety, the app homebrew runs in.
        //! Without it RetroArch froze at the second time it started a new core or game
        //! (it starts Health & Safety again each time), so assign that update like for a game.
        {
            uint64_t region = (OSGetTitleID() >> 8) & 0xF;
            uint64_t hsId   = 0x000500101004E000ULL | (region << 8);
            MCPTitleListType hsInfo{};
            int32_t mcp  = MCP_Open();
            MCPError err = MCP_GetTitleInfo(mcp, hsId, &hsInfo);
            MCP_Close(mcp);
            if (err == 0) {
                ACPResult res = ACPAssignTitlePatch(&hsInfo);
                DEBUG_FUNCTION_LINE("Health & Safety %016llX: update assigned (%d)", hsId, res);
            } else {
                DEBUG_FUNCTION_LINE("Health & Safety %016llX: no title info (%d)", hsId, err);
            }
        }
        int32_t check = ACPCheckTitleLaunchByTitleListTypeEx(&homebrewInfo, 0);
        DEBUG_FUNCTION_LINE("Launching homebrew %016llX (%s), check %d", titleId, homebrewInfo.path, check);
        if (check != 0) {
            return false;
        }
        char path[sizeof(homebrewInfo.path) + 1] = {};
        memcpy(path, homebrewInfo.path, sizeof(homebrewInfo.path));
        _SYSLaunchTitleByPathFromLauncher(path, strlen(path));
        return true;
    }

    MCPTitleListType titleInfo;
    int32_t handle = MCP_Open();
    auto err       = MCP_GetTitleInfo(handle, titleId, &titleInfo);
    MCP_Close(handle);
    if (err == 0) {
        //! IPC from the loader thread while the system switches titles can hang the exit,
        //! so stop it first. This takes at most the time to load one icon.
        stopTitleLoader();
        //! remember games, not system titles like System Settings
        if (!isSystemTitleId(titleId)) {
            saveLastTitle(titleId);
        }
        ACPAssignTitlePatch(&titleInfo);
        DEBUG_FUNCTION_LINE("Launching %016llX", titleId);
        //! NoSplash: our splash screen already shows the boot image and plays the boot sound
        //! (SYSLaunchTitle showed the system's white loading screen and the intro a second time)
        char titlePath[sizeof(titleInfo.path) + 1] = {};
        memcpy(titlePath, titleInfo.path, sizeof(titleInfo.path));
        if (WiiDisplay::isWiiTitle(titleId, (uint32_t) titleInfo.appType, titlePath)) {
            //! Wii VC titles and injects (also GameCube via Nintendont) don't start this way
            //! ("The software could not be started"): no system intro for them
            _SYSLaunchTitleWithStdArgsInNoSplash(titleId, nullptr);
        } else {
            //! like the Wii U Menu: the system shows the game's boot image (with its
            //! animation) and plays the whole boot sound while the game loads
            SYSLaunchTitle(titleId);
        }
        return true;
    }

    DEBUG_FUNCTION_LINE("Failed launch titleId %016llX", titleId);
    Sounds::play(Sounds::Id::Error);
    return false;
}
