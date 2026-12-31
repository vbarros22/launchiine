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
#ifndef _MAIN_WINDOW_H_
#define _MAIN_WINDOW_H_

#include "AccountSelectFrame.h"
#include "KeyboardHelper.h"
#include "ListMenuFrame.h"
#include "MainDrcButtonsFrame.h"
#include "game/Accounts.h"
#include "game/GameList.h"
#include "gui/GuiTitleBrowser.h"
#include <future>
#include <gui/Gui.h>
#include <map>
#include <queue>
#include <vector>

class CVideo;

class MainWindow : public sigslot::has_slots<> {
public:
    MainWindow(int32_t w, int32_t h);

    virtual ~MainWindow();

    void appendTv(GuiElement *e) {
        if (!e)
            return;

        removeTv(e);
        tvElements.push_back(e);
    }

    void appendDrc(GuiElement *e) {
        if (!e)
            return;

        removeDrc(e);
        drcElements.push_back(e);
    }

    void append(GuiElement *e) {
        appendTv(e);
        appendDrc(e);
    }

    void insertTv(uint32_t pos, GuiElement *e) {
        if (!e)
            return;

        removeTv(e);
        tvElements.insert(tvElements.begin() + pos, e);
    }

    void insertDrc(uint32_t pos, GuiElement *e) {
        if (!e)
            return;

        removeDrc(e);
        drcElements.insert(drcElements.begin() + pos, e);
    }

    void insert(uint32_t pos, GuiElement *e) {
        insertTv(pos, e);
        insertDrc(pos, e);
    }

    void removeTv(GuiElement *e) {
        for (uint32_t i = 0; i < tvElements.size(); ++i) {
            if (e == tvElements[i]) {
                tvElements.erase(tvElements.begin() + i);
                break;
            }
        }
    }

    void removeDrc(GuiElement *e) {
        for (uint32_t i = 0; i < drcElements.size(); ++i) {
            if (e == drcElements[i]) {
                drcElements.erase(drcElements.begin() + i);
                break;
            }
        }
    }

    void remove(GuiElement *e) {
        removeTv(e);
        removeDrc(e);
    }

    void removeAll() {
        tvElements.clear();
        drcElements.clear();
    }

    void drawDrc(CVideo *video);

    void drawTv(CVideo *video);

    void update(GuiController *controller);

    void updateEffects();

    void process();

    bool isKeyboardOpen() const;

    bool isInputBlocked() const {
        return inputCooldown > 0;
    }

    void lockGUI() {
        guiMutex.lock();
    }

    void unlockGUI() {
        guiMutex.unlock();
    }

private:
    void SetupMainView(void);

    void OnOpenEffectFinish(GuiElement *element);

    void OnCloseEffectFinish(GuiElement *element);

    bool OnGameLaunch(uint64_t titleId);

    //! stop the background title loader and wait for it, must happen before we leave the foreground for good
    void stopTitleLoader();

    static uint64_t loadLastTitle();

    static void saveLastTitle(uint64_t titleId);

    void OnGameLaunchSplashScreenFinished(GuiElement *element, gameInfo *info, bool launchGame);

    void OnGameLaunchSplashScreen(GuiTitleBrowser *element, uint64_t titleId);
    //! Wii games: ask for the display option first, like the Wii U Menu
    bool askWiiDisplay(uint64_t titleId);
    void startLaunch(uint64_t titleId);


public:
    //! set by the Application: fades out the menu music
    std::function<void()> stopMusic = [] {};

private:
    void OnGameSelectionChange(GuiTitleBrowser *element, uint64_t titleId);

    void connectFolderSignals();

    //! current user (top right) and the user picker
    void setupUserButton();

    void openAccountSelect(bool allowCancel);

    void closeAccountSelect();

    void OnUserButtonClicked(GuiButton *button, const GuiController *controller, GuiTrigger *trigger);

    void OnAccountChosen(AccountSelectFrame *frame, uint8_t slot);

    void OnAccountSelectCancelled(AccountSelectFrame *frame);

    void OnFolderOpened(GuiTitleBrowser *element, uint64_t folder);

    void OnFolderMembershipChanged(GuiTitleBrowser *element);

    void OnSearchCleared(GuiTitleBrowser *element);

    //! Y: move a title / rename or delete a user folder
    void OnFolderMenuRequested(GuiTitleBrowser *element, uint64_t titleId);

    void openListMenu(const std::string &title, const std::vector<std::string> &options);

    void closeListMenu();

    void OnListMenuChosen(ListMenuFrame *menu, int32_t index);

    void OnListMenuCancelled(ListMenuFrame *menu);

    void moveTitle(uint64_t titleId, uint64_t folder);

    //! refresh both screens and select the first visible of preferred
    void refreshFolderViews(const std::vector<uint64_t> &preferred, const std::string &message);

    std::string titleName(uint64_t titleId);

    void openTextKeyboard(int32_t maxTextLength);

    void OnSettingsButtonClicked(GuiElement *element);
    void switchTheme();

    std::map<std::string, std::string> customCoverFiles();

    void openSystemSettings();
    //! starts the original Wii U Menu once (needs the launchiine helper plugin to come back)
    void openOriginalMenu();


    void OnGameListFilterButtonClicked(GuiElement *element);

    void OnGameTitleListChanged(GameList *list);

    void OnGameTitleUpdated(gameInfo *info);

    void OnGameTitleAdded(gameInfo *info);

    int32_t width, height;
    std::vector<GuiElement *> drcElements;
    std::vector<GuiElement *> tvElements;

    GuiSound *gameClickSound;

    MainDrcButtonsFrame *mainSwitchButtonFrame;

    GuiTitleBrowser *currentTvFrame;
    GuiTitleBrowser *currentDrcFrame;

    GuiImageData *pointerImgData[4];
    GuiImage *pointerImg[4];
    bool pointerValid[4];

    GameList gameList;
    std::future<void> titleLoader;
    uint64_t startTitle              = 0;
    uint32_t displayOrderVersionSent = 0xFFFFFFFF;

    std::recursive_mutex guiMutex;
    KeyboardHelper *keyboardInstance = nullptr;

    AccountSelectFrame *accountFrame = nullptr;

    enum class MenuKind { None,
                          MoveTitle,
                          FolderOptions,
                          FolderColor,
                          ConfirmDelete,
                          Settings,
                          Screens,
                          WiiDisplay };
    enum class KeyboardPurpose { Search,
                                 NewFolder,
                                 RenameFolder };
    //! special destination in the "Move to" menu
    static constexpr uint64_t NEW_FOLDER = 1;
    //! actions of the folder settings menu (kept in menuDestinations)
    static constexpr uint64_t FOLDER_ACTION_COLOR  = 1;
    static constexpr uint64_t FOLDER_ACTION_RENAME = 2;
    static constexpr uint64_t FOLDER_ACTION_DELETE = 3;

    ListMenuFrame *listMenu = nullptr;
    //! TV: cover and description of the selected game (X puts the icon grid on the TV instead)
    class TvInfoFrame *tvInfo  = nullptr;
    class TvInfoFrame *drcInfo = nullptr; // ZR on the GamePad
    bool tvInfoEnabled         = true;
    //! the TV shows the carousel instead of the game info (ZL menu); ZR shows the info of the
    //! selected title until the selection moves
    class TvCarouselFrame *tvCarousel = nullptr;
    //! the screens (ZL menu): 0 carousel on the TV and the GamePad (the grid stays behind
    //! the GamePad's carousel for the buttons), 1 grid on both, 2 grid on the GamePad and
    //! carousel on the TV. The game info: ZR (B goes back)
    int32_t screenMode                 = 0;
    class TvCarouselFrame *drcCarousel = nullptr;
    bool carouselInfoShown             = false;
    uint64_t carouselSelected          = 0;
    uint32_t carouselOrderVersion      = 0xFFFFFFFF;
    uint32_t drcCarouselOrderVersion   = 0xFFFFFFFF;
    bool drcTouchedBefore              = false;
    bool carouselOnTv() const {
        return screenMode != 1 && !gridOnTv;
    }
    bool carouselOnDrc() const {
        return screenMode == 0 && !gridOnTv;
    }
    void setScreenMode(int32_t mode);
    //! L / R in the carousel: the first title of the next / previous letter
    void jumpLetter(int32_t dir);
    bool gameDbStarted = false;
    std::map<uint64_t, std::string> gameDbKeys; // title -> GameTDB key (games only)
    int32_t loaderDoneFrames = 0;
    int64_t prefetchKey      = -1; // display order version and page of the last cover prefetch
    void updateTvInfo(uint64_t titleId);
    MenuKind menuKind     = MenuKind::None;
    uint64_t menuTarget   = 0; // the title or folder the menu is about
    uint64_t menuNeighbor = 0; // selected after the title moved away
    std::vector<uint64_t> menuDestinations;
    KeyboardPurpose keyboardPurpose  = KeyboardPurpose::Search;
    int32_t pendingKeyboardFrames    = 0; // open the keyboard after the A press is released
    int32_t pendingKeyboardMaxLength = -1;
    GuiFrame *userFrame              = nullptr;
    GuiButton *userButton            = nullptr;
    GuiImageData *userMiiData        = nullptr;
    GuiImage *userMiiImage           = nullptr;
    GuiImageData *userFrameData      = nullptr;
    GuiImage *userFrameImage         = nullptr;
    GuiImageData *onlineBadgeData    = nullptr;
    GuiImage *onlineBadgeImage       = nullptr;
    GuiTrigger userTouchTrigger{GuiTrigger::CHANNEL_1, GuiTrigger::VPAD_TOUCH};
    GuiTrigger userWpadTrigger{GuiTrigger::CHANNEL_2 | GuiTrigger::CHANNEL_3 | GuiTrigger::CHANNEL_4 | GuiTrigger::CHANNEL_5, GuiTrigger::BUTTON_A};
    GuiTrigger userXTrigger{GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_X, true};

    //! Like the Wii U Menu: X (or the button) puts the icon grid on the TV and the game info on
    //! the GamePad, for playing without looking at the GamePad. Remembered on the SD card.
    bool gridOnTv = false;
    void setGridOnTv(bool onTv);
    void loadScreenSettings();
    void saveScreenSettings();
    void setupSwapButton();
    void OnSwapButtonClicked(GuiButton *button, const GuiController *controller, GuiTrigger *trigger);
    GuiFrame *swapFrame      = nullptr; // GamePad: round button top right
    GuiButton *swapButton    = nullptr;
    GuiImageData *swapData   = nullptr;
    GuiImage *swapImage      = nullptr;
    GuiFrame *swapTvFrame    = nullptr; // TV, while the grid is there: corner bottom right
    GuiImageData *swapTvData = nullptr;
    GuiImage *swapTvImage    = nullptr;
    //! the button that switches the screens, for the controller used last (X or 1), like the
    //! Wii U Menu shows next to its switch button
    GuiImageData *badgeData = nullptr;
    GuiImage *badgeImage    = nullptr;
    GuiImage *badgeTvImage  = nullptr;
    GuiText *badgeText      = nullptr;
    GuiText *badgeTvText    = nullptr;
    bool badgeWiiRemote     = false;
    //! controller used last: -1 GamePad, 0-3 wireless (the keyboard follows it)
    int32_t lastWpadChannel = -1;
    //! folder open when the ZL menu was opened (it offers the folder settings)
    uint64_t menuFolder = 0;
    void setBadgeController(bool wiiRemote);
    GuiFrame *makeBadge(GuiImage *&image, GuiText *&text, int32_t alignment, float x, float y);
    std::vector<GuiFrame *> badgeFrames;
    GuiTrigger swapTouchTrigger{GuiTrigger::CHANNEL_1, GuiTrigger::VPAD_TOUCH};
    bool launchInProgress = false;
    //! options of the open "Select a display option" menu (WiiDisplay::Option values)
    std::vector<int32_t> wiiDisplayOptions;
    uint32_t inputCooldown = 0;
};

#endif //_MAIN_WINDOW_H_
