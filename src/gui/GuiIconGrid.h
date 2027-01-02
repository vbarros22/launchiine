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
#pragma once

#include "gui/GameIcon.h"
#include "gui/GuiDragListener.h"
#include "gui/GuiTitleBrowser.h"
#include "utils/AsyncExecutor.h"
#include "utils/logger.h"
#include <gui/GuiParticleImage.h>
#include <map>

class GuiIconGrid : public GuiTitleBrowser, public sigslot::has_slots<> {
public:
    GuiIconGrid(int32_t w, int32_t h, uint64_t selectedTitleId, bool sortByName);

    virtual ~GuiIconGrid();

    void setSelectedGame(uint64_t idx);

    uint64_t getSelectedGame(void);

    void update(GuiController *t);

    void draw(CVideo *pVideo);

    void process();

    void OnGameTitleListUpdated(GameList *list);

    void OnAddGameTitle(gameInfo *info);

    void OnGameTitleUpdated(gameInfo *info);

    void OnGameTitleAdded(gameInfo *info);

    void setFilter(const std::string &filter) override;

    void openFolder(uint64_t folder) override;

    void refreshFolders() override;

    std::vector<uint64_t> getDisplayOrder() override {
        return currentLayout();
    }

    uint32_t getDisplayOrderVersion() override {
        return displayOrderVersion;
    }

private:
    //! titles in display order; the user's order, or only the matches while a filter is active
    std::vector<uint64_t> currentLayout();

    uint64_t firstTitleInLayout();

    //! scroll by whole pages and take the selection along
    void changePage(int32_t delta);

    uint64_t titleNearSlot(const std::vector<uint64_t> &layout, int32_t target);

    //! alphabetical order (system apps first), recomputed when names change
    void resortPositions();

    void setTitleText(const std::string &text);

    void showMessage(const std::string &text);

    void loadDecorations();

    void drawFolderLabels(CVideo *pVideo);

    void drawPageDots(CVideo *pVideo);

    void drawFolderBar(CVideo *pVideo);

    void drawBubble(CVideo *pVideo);

    bool isPlaced(GuiButton *button);

    void attachSmall(GuiImage *image, const char *name);

    std::vector<GuiImageData *> smallImages;

    struct BgObject {
        int kind;
        float x, y, vx, vy, angle, phase, rock, scale, radius, alpha;
    };
    static constexpr int BG_KINDS   = 20;
    static constexpr int BG_OBJECTS = 24;
    BgObject bgObjects[BG_OBJECTS]{};
    GuiImageData *bgObjectData[BG_KINDS]{};
    GuiImage *bgObjectImage[BG_KINDS]{};
    uint32_t bgSeed = 0x1234567u;

    float bgRandom(float lo, float hi);

    void placeFree(int index, bool fromLeft = false);

    static uint32_t folderColor(uint64_t folder);

    //! layout of the Wii U Menu (1280 x 720, y up from the middle)
    static constexpr float COL_PITCH                = 188.0f;
    static constexpr float ROW_PITCH                = 175.0f;
    static constexpr float FIRST_ROW_Y              = 195.0f;
    static constexpr int32_t PAGE_PITCH             = 976; // the next page's first column peeks in at the edge
    static constexpr float DOTS_Y                   = 319.0f;
    static constexpr float TEXTURE_TO_LAYOUT        = 1.0f / 1.5f; // textures are drawn for 1080p
    static constexpr float BUBBLE_MAX_TEXT          = 640.0f;
    static constexpr uint32_t FOLDER_COLOR_SYSTEM   = 0xF97DB7; // pink, like the System folder of the Wii U Menu
    static constexpr uint32_t FOLDER_COLOR_HOMEBREW = 0xF5D105; // yellow

    std::string bubbleName;
    std::string folderBarName;
    std::string folderLabelNames[2];
    int32_t messageFrames = 0;
    int32_t pageCount     = 1;
    uint64_t lastFolder   = 0;

    bool bResort                 = false;
    uint32_t displayOrderVersion = 0;

    //! folder whose content is shown, 0 for the main grid
    uint64_t currentFolder = 0;
    gameInfo folderInfos[2]{};
    GuiImageData *folderImages[2]{};

    void setupFolders();

    bool folderHasTitles(uint64_t folder);

    //! after the folder content changed: valid selection, page and redraw
    void afterFolderChange(uint64_t preferredSelection);

    void OnBackClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger);

    void OnFolderToggleClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger);

    bool matchesFilter(const gameInfo *info) const;

    std::string filterText;
    std::vector<std::string> filterWords;

    static const int32_t MAX_ROWS = 3;
    static const int32_t MAX_COLS = 5;

    GuiImageData *backgroundData = nullptr;
    GuiImage *backgroundImage    = nullptr;
    GuiParticleImage particleBgImage;
    GuiImage folderTint;

    GuiSound *buttonClickSound;

    GuiText gameTitle;
    GuiText bubbleText;
    GuiText startText;
    std::string startName = "Start";
    GuiText folderBarText;
    GuiText folderLabels[2];
    GuiText folderLabelShadows[2];

    GuiImageData *dotData = nullptr, *dotActiveData = nullptr;
    GuiImage *dotImage = nullptr, *dotActiveImage = nullptr;
    GuiImageData *bubbleLeftData = nullptr, *bubbleMidData = nullptr, *bubbleRightData = nullptr, *bubbleDownData = nullptr, *bubbleUpData = nullptr;
    GuiImage *bubbleLeft = nullptr, *bubbleMid = nullptr, *bubbleRight = nullptr, *bubbleDown = nullptr, *bubbleUp = nullptr;
    GuiImageData *barLeftData = nullptr, *barMidData = nullptr, *barRightData = nullptr;
    GuiImage *barLeft = nullptr, *barMid = nullptr, *barRight = nullptr;
    GuiImageData *cornerData = nullptr, *backIconData = nullptr;
    GuiImage cornerImage{(GuiImageData *) nullptr};
    GuiImage backIconImage{(GuiImageData *) nullptr};
    GuiButton cornerBackButton{150, 100};
    GuiTrigger touchTrigger;
    GuiTrigger wpadTouchTrigger;
    GuiTrigger leftTrigger;
    GuiTrigger rightTrigger;
    GuiTrigger downTrigger;
    GuiTrigger upTrigger;
    GuiTrigger buttonATrigger;
    GuiTrigger buttonLTrigger;
    GuiTrigger buttonRTrigger;
    GuiTrigger buttonBTrigger;
    GuiTrigger buttonYTrigger;
    GuiButton backButton;
    GuiButton folderToggleButton;
    GuiButton leftButton;
    GuiButton rightButton;
    GuiButton downButton;
    GuiButton upButton;
    GuiButton launchButton;

    GuiImageData *arrowRightImageData;
    GuiImageData *arrowLeftImageData;
    GuiImage arrowRightImage;
    GuiImage arrowLeftImage;
    GuiButton arrowRightButton;
    GuiButton arrowLeftButton;

    GuiImageData noIcon;
    GuiImageData emptyIcon;

    void OnLeftArrowClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger);

    void OnRightArrowClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger);

    void OnLeftClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger);

    void OnRightClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger);

    void OnDownClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger);

    void OnUpClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger);

    void OnLaunchClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger);

    void OnGameButtonClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger);

    void OnGameButtonPointedOn(GuiButton *button, const GuiController *controller);

    void OnGameButtonPointedOff(GuiButton *button, const GuiController *controller);

    void updateButtonPositions();

    int32_t offsetForTitleId(uint64_t titleId);


    int32_t curPage = 0;
    int32_t listOffset;
    uint64_t selectedGame;
    int32_t currentLeftPosition;
    int32_t targetLeftPosition;
    uint32_t gameLaunchTimer;
    bool bUpdatePositions = false;

    class GameInfoContainer {
    public:
        GameInfoContainer(GuiButton *button, GameIcon *image, gameInfo *info) {
            this->image  = image;
            this->info   = info;
            this->button = button;
        }

        ~GameInfoContainer() {
            if (button != nullptr) {
                AsyncExecutor::pushForDelete(button);
            }
            if (image != nullptr) {
                AsyncExecutor::pushForDelete(image);
            }
        }

        void updateImageData() {
            if (image != nullptr && info != nullptr && info->imageData != nullptr) {
                image->setImageData(info->imageData);
            }
        }

        GameIcon *image;
        gameInfo *info;
        GuiButton *button;
    };

    std::recursive_mutex positionMutex;
    std::recursive_mutex containerMutex;
    std::map<uint64_t, GameInfoContainer *> gameInfoContainers;
    std::vector<uint64_t> position;
    std::vector<GuiButton *> positionButtons;

    std::vector<GuiImage *> emptyIcons;
    std::vector<GuiButton *> emptyButtons;
};
