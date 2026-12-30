#pragma once

#include "game/Accounts.h"
#include <gui/GuiButton.h>
#include <gui/GuiFrame.h>
#include <gui/GuiImage.h>
#include <gui/GuiImageData.h>
#include <gui/GuiParticleImage.h>
#include <gui/GuiText.h>
#include <gui/GuiTrigger.h>
#include <gui/sigslot.h>
#include <vector>

/**
 * Full screen "who is using the Wii U?" picker in the style of the Wii U Menu's: the Miis in
 * tiles, a bubble over the chosen one, its nickname and online ID in a panel at the bottom.
 * D-pad or touch to choose, A (or a second tap) to confirm, B to cancel (when allowed).
 */
class AccountSelectFrame : public GuiFrame, public sigslot::has_slots<> {
public:
    AccountSelectFrame(int32_t w, int32_t h, const std::vector<Accounts::Account> &accounts, uint8_t currentSlot, bool allowCancel);

    ~AccountSelectFrame() override;

    void process() override;

    sigslot::signal2<AccountSelectFrame *, uint8_t> accountChosen;
    sigslot::signal1<AccountSelectFrame *> cancelled;

private:
    struct Entry {
        uint8_t slot = 0;
        std::string name;
        std::string accountId;
        GuiImageData *miiData = nullptr;
        GuiImage *miiImage    = nullptr; // in the tile
        GuiImage *tileImage   = nullptr;
        GuiImage *badgeImage  = nullptr; // online account
        GuiButton *button     = nullptr;
        float x               = 0.0f; // tile center
        float y               = 0.0f;
    };

    void select(int32_t index);
    void placeBubble();

    void OnEntryClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger);
    void OnMove(GuiButton *button, const GuiController *controller, GuiTrigger *trigger);
    void OnConfirm(GuiButton *button, const GuiController *controller, GuiTrigger *trigger);
    void OnCancel(GuiButton *button, const GuiController *controller, GuiTrigger *trigger);

    static constexpr int32_t COLUMNS = 6;

    bool allowCancel;
    bool done        = false;
    int32_t selected = 0;
    std::vector<Entry> entries;

    GuiImageData *backgroundData = nullptr;
    GuiImageData *tileData       = nullptr;
    GuiImageData *tileSelData    = nullptr;
    GuiImageData *cornersData    = nullptr;
    GuiImageData *badgeData      = nullptr;
    GuiImageData *panelData      = nullptr;
    GuiImageData *tabData        = nullptr;
    GuiImageData *bubbleData[4]  = {};

    GuiImage *background = nullptr;
    GuiImage *panel      = nullptr;
    GuiImage *tab        = nullptr;
    GuiImage *corners    = nullptr;
    GuiImage *bubbleLeft = nullptr, *bubbleMid = nullptr, *bubbleRight = nullptr, *bubblePointer = nullptr;
    GuiImage *bigMii = nullptr;
    bool customBadge = false;
    GuiParticleImage particles;
    GuiImage divider;

    GuiText hintText;
    GuiText bubbleText;
    GuiText nickLabel, nickText;
    GuiText idLabel, idText;

    GuiTrigger touchTrigger;
    GuiTrigger wpadTouchTrigger;
    GuiTrigger leftTrigger, rightTrigger, upTrigger, downTrigger;
    GuiTrigger aTrigger, bTrigger;
    GuiButton leftButton, rightButton, upButton, downButton, confirmButton, cancelButton;
};
