#include "AccountSelectFrame.h"
#include "game/Lang.h"
#include "game/Theme.h"
#include "resources/Resources.h"
#include "utils/logger.h"
#include <algorithm>
#include <coreinit/dynload.h>
#include <sys/stat.h>

namespace {
    //! Which online network the console uses, for the label of the account ID. Inkay
    //! (Pretendo) is an Aroma module that reports whether it patched the console; OpenPak
    //! ships its own build of it next to the Pretendo one.
    const char *networkIdLabel() {
        struct stat st {};
        if (stat("fs:/vol/external01/wiiu/environments/aroma/modules/Inkay-openpak.wms", &st) == 0) {
            return "Online ID";
        }
        OSDynLoad_Module module = nullptr;
        if (OSDynLoad_Acquire("inkay", &module) != OS_DYNLOAD_OK) {
            return "Nintendo Network ID";
        }
        int32_t (*getStatus)() = nullptr;
        int32_t status         = -1;
        if (OSDynLoad_FindExport(module, {} /* function export */, "Inkay_GetStatus", reinterpret_cast<void **>(&getStatus)) == OS_DYNLOAD_OK && getStatus != nullptr) {
            status = getStatus(); // 0 not ready, 1 Nintendo, 2 Pretendo
        }
        OSDynLoad_Release(module);
        DEBUG_FUNCTION_LINE("Inkay status %d", status);
        return status == 2 ? "Pretendo Network ID" : "Nintendo Network ID";
    }

    //! layout units (1280 x 720, 0/0 in the middle, y up); the images are 1.5x for 1080p
    constexpr float HIDPI      = 1.0f / 1.5f;
    constexpr float TILE_SCALE = 0.5f; // tile.png is 384 px: a 192 tile with the corners
    constexpr float TILE_SIZE  = 192.0f;
    constexpr float TILE_GAP   = 16.0f;
    constexpr float ROW_Y      = 80.0f;  // one row of users
    constexpr float BIG_MII    = 1.35f;  // the Mii in the panel (128 px image)
    constexpr float PANEL_TEXT = 292.0f; // left edge of the nickname, from the left

    GX2Color dividerColor() {
        glm::vec4 c = Theme::textMuted();
        return (GX2Color){(uint8_t) (c.r * 255), (uint8_t) (c.g * 255), (uint8_t) (c.b * 255), 90};
    }

    GuiImage *hidpiImage(GuiImageData *data) {
        auto *image = new GuiImage(data);
        image->setScale(HIDPI);
        return image;
    }
} // namespace

AccountSelectFrame::AccountSelectFrame(int32_t w, int32_t h, const std::vector<Accounts::Account> &accounts, uint8_t currentSlot, bool allowCancel)
    : GuiFrame(w, h),
      allowCancel(allowCancel),
      divider(2, 108, dividerColor()),
      hintText(Lang::tr(allowCancel ? "A Select    B Cancel" : "A Select"), 30, Theme::textStrong()),
      bubbleText(Lang::tr("Select this user"), 34, Theme::text()),
      nickLabel(Lang::tr("Nickname"), 30, Theme::textMuted()),
      nickText((char *) nullptr, 36, Theme::textStrong()),
      idLabel(Lang::tr(networkIdLabel()), 30, Theme::textMuted()),
      idText((char *) nullptr, 36, glm::vec4(1.0f, 0.55f, 0.0f, 1.0f)),
      touchTrigger(GuiTrigger::CHANNEL_1, GuiTrigger::VPAD_TOUCH),
      wpadTouchTrigger(GuiTrigger::CHANNEL_2 | GuiTrigger::CHANNEL_3 | GuiTrigger::CHANNEL_4 | GuiTrigger::CHANNEL_5, GuiTrigger::BUTTON_A),
      leftTrigger(GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_LEFT | GuiTrigger::STICK_L_LEFT, true),
      rightTrigger(GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_RIGHT | GuiTrigger::STICK_L_RIGHT, true),
      upTrigger(GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_UP | GuiTrigger::STICK_L_UP, true),
      downTrigger(GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_DOWN | GuiTrigger::STICK_L_DOWN, true),
      aTrigger(GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_A, true),
      bTrigger(GuiTrigger::CHANNEL_ALL, GuiTrigger::BUTTON_B, true),
      leftButton(w, h), rightButton(w, h), upButton(w, h), downButton(w, h), confirmButton(w, h), cancelButton(w, h) {

    //! the menu's own background, the white panel at the bottom and the tab in the corner
    backgroundData = Resources::GetImageData("background.png");
    background     = new GuiImage(backgroundData);
    background->setScaleX((float) w / background->getWidth());
    background->setScaleY((float) h / background->getHeight());
    append(background);

    panelData = Resources::GetImageData("userPanel.png");
    panel     = hidpiImage(panelData);
    panel->setAlignment(ALIGN_CENTER | ALIGN_BOTTOM);
    append(panel);

    tabData = Resources::GetImageData("userTab.png");
    tab     = hidpiImage(tabData);
    tab->setAlignment(ALIGN_RIGHT | ALIGN_TOP);
    append(tab);

    hintText.setAlignment(ALIGN_RIGHT | ALIGN_TOP);
    hintText.setPosition(-36, -30);
    append(&hintText);

    //! the users: up to COLUMNS per row, rows centered
    tileData    = Resources::GetImageData("tile.png");
    tileSelData = Resources::GetImageData("tileSelected.png");
    cornersData = Resources::GetImageData("userSelect.png");
    badgeData   = Resources::GetImageData("onlineBadge.png");

    int32_t count = (int32_t) accounts.size();
    int32_t rows  = (count + COLUMNS - 1) / COLUMNS;
    for (int32_t i = 0; i < count; i++) {
        const auto &account = accounts[i];
        Entry entry;
        entry.slot      = account.slot;
        entry.name      = account.name;
        entry.accountId = account.accountId;

        int32_t row   = i / COLUMNS;
        int32_t col   = i % COLUMNS;
        int32_t inRow = std::min(COLUMNS, count - row * COLUMNS);
        entry.x       = (col - (inRow - 1) / 2.0f) * (TILE_SIZE + TILE_GAP);
        entry.y       = rows == 1 ? ROW_Y : ROW_Y + 70.0f - row * (TILE_SIZE + 10.0f);

        entry.button    = new GuiButton(TILE_SIZE, TILE_SIZE);
        entry.tileImage = new GuiImage(tileData);
        entry.tileImage->setScale(TILE_SCALE);
        entry.button->setImage(entry.tileImage);
        if (!account.miiTga.empty()) {
            entry.miiData = new GuiImageData(account.miiTga.data(), account.miiTga.size(), GX2_TEX_CLAMP_MODE_MIRROR);
            if (entry.miiData->getTexture()) {
                entry.miiImage = new GuiImage(entry.miiData);
                entry.miiImage->setScale(0.95f);
                entry.button->setIcon(entry.miiImage);
            }
        }
        entry.button->setAlignment(ALIGN_CENTER | ALIGN_MIDDLE);
        entry.button->setPosition(entry.x, entry.y);
        entry.button->setTrigger(&touchTrigger);
        entry.button->setTrigger(&wpadTouchTrigger);
        entry.button->clicked.connect(this, &AccountSelectFrame::OnEntryClick);
        append(entry.button);

        if (account.slot == currentSlot) {
            selected = i;
        }
        entries.push_back(entry);
    }

    //! the selection corners and the online badges over the tiles
    corners = new GuiImage(cornersData);
    corners->setScale(TILE_SCALE);
    append(corners);
    for (auto &entry : entries) {
        if (entry.accountId.empty()) {
            continue;
        }
        entry.badgeImage = new GuiImage(badgeData);
        entry.badgeImage->setScale(0.85f);
        entry.badgeImage->setPosition(entry.x + 58.0f, entry.y + 58.0f);
        append(entry.badgeImage);
    }

    //! "Select this user" above the selected tile
    const char *bubbleNames[4] = {"bubbleLeft.png", "bubbleMid.png", "bubbleRight.png", "bubblePointerDown.png"};
    GuiImage **bubbleImages[4] = {&bubbleLeft, &bubbleMid, &bubbleRight, &bubblePointer};
    for (int32_t i = 0; i < 4; i++) {
        bubbleData[i]    = Resources::GetImageData(bubbleNames[i]);
        *bubbleImages[i] = hidpiImage(bubbleData[i]);
        append(*bubbleImages[i]);
    }
    append(&bubbleText);

    //! the panel: the Mii, its nickname and the online ID
    nickLabel.setAlignment(ALIGN_LEFT | ALIGN_MIDDLE);
    nickLabel.setPosition(PANEL_TEXT, -217);
    nickText.setAlignment(ALIGN_LEFT | ALIGN_MIDDLE);
    nickText.setPosition(PANEL_TEXT, -272);
    divider.setAlignment(ALIGN_LEFT | ALIGN_MIDDLE);
    divider.setPosition(645, -250);
    idLabel.setAlignment(ALIGN_LEFT | ALIGN_MIDDLE);
    idLabel.setPosition(670, -217);
    idText.setAlignment(ALIGN_LEFT | ALIGN_MIDDLE);
    idText.setPosition(670, -272);
    nickText.setMaxWidth(330, GuiText::DOTTED);
    idLabel.setMaxWidth(580, GuiText::DOTTED);
    for (GuiElement *e : std::initializer_list<GuiElement *>{&nickLabel, &nickText, &divider, &idLabel, &idText}) {
        append(e);
    }

    for (auto *button : {&leftButton, &rightButton, &upButton, &downButton}) {
        button->clicked.connect(this, &AccountSelectFrame::OnMove);
        append(button);
    }
    leftButton.setTrigger(&leftTrigger);
    rightButton.setTrigger(&rightTrigger);
    upButton.setTrigger(&upTrigger);
    downButton.setTrigger(&downTrigger);

    confirmButton.setTrigger(&aTrigger);
    confirmButton.clicked.connect(this, &AccountSelectFrame::OnConfirm);
    append(&confirmButton);

    cancelButton.setTrigger(&bTrigger);
    cancelButton.clicked.connect(this, &AccountSelectFrame::OnCancel);
    append(&cancelButton);

    select(selected);
}

AccountSelectFrame::~AccountSelectFrame() {
    for (auto &entry : entries) {
        remove(entry.button);
        if (entry.badgeImage) {
            remove(entry.badgeImage);
        }
        delete entry.button;
        delete entry.tileImage;
        delete entry.miiImage;
        delete entry.badgeImage;
        delete entry.miiData;
    }
    entries.clear();
    for (GuiImage *image : {background, panel, tab, corners, bubbleLeft, bubbleMid, bubbleRight, bubblePointer, bigMii}) {
        if (image) {
            remove(image);
            delete image;
        }
    }
    for (GuiImageData *data : {backgroundData, tileData, tileSelData, cornersData, badgeData, panelData, tabData, bubbleData[0], bubbleData[1], bubbleData[2], bubbleData[3]}) {
        if (data) {
            Resources::RemoveImageData(data);
        }
    }
}

void AccountSelectFrame::process() {
    GuiFrame::process();
}

void AccountSelectFrame::placeBubble() {
    const Entry &entry = entries[selected];
    //! like the name bubble of the icon grid: the pointer tip touches the selection corners
    constexpr float BODY_H    = 64.0f;
    constexpr float RADIUS    = 32.0f;
    constexpr float PADDING   = 28.0f;
    constexpr float TIP_DIST  = 90.0f;
    constexpr float BODY_DIST = TIP_DIST + 49.0f;
    float halfW               = getWidth() * 0.5f;
    float textW               = std::min(bubbleText.getTextWidth(), 700);
    float bodyW               = std::max(textW + PADDING * 2.0f, 120.0f);
    float bodyX               = std::max(-halfW + bodyW * 0.5f + 8.0f, std::min(halfW - bodyW * 0.5f - 8.0f, entry.x));
    float bodyY               = entry.y + BODY_DIST;
    float left                = bodyX - bodyW * 0.5f;
    float right               = bodyX + bodyW * 0.5f;

    bubbleLeft->setPosition(left + 10.0f, bodyY);
    bubbleRight->setPosition(right - 10.0f, bodyY);
    bubbleMid->setScaleX((bodyW - RADIUS * 2.0f + 2.0f) / bubbleMid->getWidth());
    bubbleMid->setPosition(bodyX, bodyY);
    bubblePointer->setPosition(std::max(left + 40.0f, std::min(right - 40.0f, entry.x)), bodyY - BODY_H * 0.5f - 7.0f);
    bubbleText.setPosition(bodyX, bodyY);
}

void AccountSelectFrame::select(int32_t index) {
    if (entries.empty()) {
        return;
    }
    index    = std::max(0, std::min(index, (int32_t) entries.size() - 1));
    selected = index;
    for (int32_t i = 0; i < (int32_t) entries.size(); i++) {
        bool isSelected = i == selected;
        entries[i].tileImage->setImageData(isSelected ? tileSelData : tileData);
        entries[i].button->setAlpha(isSelected ? 1.0f : 0.85f);
    }
    const Entry &entry = entries[selected];
    corners->setPosition(entry.x, entry.y);
    placeBubble();

    //! the panel shows the chosen user
    if (bigMii) {
        remove(bigMii);
        delete bigMii;
        bigMii = nullptr;
    }
    if (entry.miiData && entry.miiData->getTexture()) {
        bigMii = new GuiImage(entry.miiData);
        bigMii->setScale(BIG_MII);
        bigMii->setAlignment(ALIGN_LEFT | ALIGN_BOTTOM);
        bigMii->setPosition(40, 40);
        append(bigMii);
    }
    nickText.setText(entry.name.c_str());
    bool hasId = !entry.accountId.empty();
    idText.setText(hasId ? entry.accountId.c_str() : "");
    idLabel.setVisible(hasId);
    idText.setVisible(hasId);
    divider.setVisible(hasId);
}

void AccountSelectFrame::OnEntryClick(GuiButton *button, const GuiController *controller, GuiTrigger *trigger) {
    for (int32_t i = 0; i < (int32_t) entries.size(); i++) {
        if (entries[i].button == button) {
            if (i == selected) {
                //! second tap on the same Mii confirms, like the icon grid
                OnConfirm(nullptr, controller, trigger);
            } else {
                select(i);
            }
            return;
        }
    }
}

void AccountSelectFrame::OnMove(GuiButton *button, const GuiController *controller, GuiTrigger *trigger) {
    int32_t next = selected;
    if (button == &leftButton) {
        next = selected - 1;
    } else if (button == &rightButton) {
        next = selected + 1;
    } else if (button == &upButton) {
        next = selected - COLUMNS;
    } else if (button == &downButton) {
        next = selected + COLUMNS;
    }
    if (next >= 0 && next < (int32_t) entries.size()) {
        select(next);
    }
}

void AccountSelectFrame::OnConfirm(GuiButton *button, const GuiController *controller, GuiTrigger *trigger) {
    if (done || entries.empty()) {
        return;
    }
    done = true;
    DEBUG_FUNCTION_LINE("Account slot %u chosen", entries[selected].slot);
    accountChosen(this, entries[selected].slot);
}

void AccountSelectFrame::OnCancel(GuiButton *button, const GuiController *controller, GuiTrigger *trigger) {
    if (done || !allowCancel) {
        return;
    }
    done = true;
    cancelled(this);
}
