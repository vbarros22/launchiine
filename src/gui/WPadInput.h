#pragma once

#include <gui/GuiController.h>
#include <padscore/kpad.h>
#include <padscore/wpad.h>

/**
 * Wireless controllers: Wii Remote (alone or with Nunchuk), Classic Controller (Pro) and
 * Wii U Pro Controller, mapped to the GamePad's buttons.
 *
 * Replaces libgui's WPadController, which read the Pro Controller's buttons with the Classic
 * Controller's bit layout, ignored the sticks and read the 3rd controller on the wrong channel.
 *
 * Wii Remote, like in the Wii U Menu: D-pad, A, B, 1 = X (switch screens), - and + = L and R
 * (pages), 2 = Y (move / new folder). HOME opens the system's HOME Menu (the system keeps it);
 * B on the main grid opens the launchiine menu instead (MainWindow). Nunchuk: the stick moves too.
 */
class WPadInput : public GuiController {
public:
    explicit WPadInput(int32_t channel)
        : GuiController(channel) {
        memset(&kpadData, 0, sizeof(kpadData));
    }

    bool update(int32_t width, int32_t height) override {
        lastData  = data;
        auto chan = (WPADChan) (chanIdx - 1); // CHANNEL_2..5 -> WPAD_CHAN_0..3

        WPADExtensionType type;
        if (WPADProbe(chan, &type) != 0) {
            //! disconnected: release everything
            heldButtons    = 0;
            data.buttons_h = data.buttons_d = data.buttons_r = 0;
            data.validPointer                                = false;
            data.x = data.y = OFF_SCREEN;
            return false;
        }

        if (KPADRead(chan, &kpadData, 1) > 0) {
            heldButtons = mapButtons(kpadData);
            remote      = kpadData.extensionType != WPAD_EXT_CLASSIC && kpadData.extensionType != WPAD_EXT_MPLUS_CLASSIC &&
                     kpadData.extensionType != WPAD_EXT_PRO_CONTROLLER;
        }

        //! pressed / released computed from the held state, so the stick directions work too
        uint32_t previous = data.buttons_h;
        data.buttons_h    = heldButtons;
        data.buttons_d    = heldButtons & ~previous;
        data.buttons_r    = previous & ~heldButtons;

        bool pointing = kpadData.extensionType != WPAD_EXT_CLASSIC && kpadData.extensionType != WPAD_EXT_MPLUS_CLASSIC &&
                        kpadData.extensionType != WPAD_EXT_PRO_CONTROLLER;
        data.validPointer = pointing && (kpadData.posValid == 1 || kpadData.posValid == 2) &&
                            kpadData.pos.x >= -1.0f && kpadData.pos.x <= 1.0f && kpadData.pos.y >= -1.0f && kpadData.pos.y <= 1.0f;
        if (!data.validPointer) {
            //! libgui clicks a button when A is pressed and (x, y) is inside it, even without a
            //! valid pointer: keep it off the screen (the centre would click the middle icon)
            data.x = OFF_SCREEN;
            data.y = OFF_SCREEN;
        } else {
            data.x = (width >> 1) * kpadData.pos.x;
            data.y = (height >> 1) * (-kpadData.pos.y);
            if (kpadData.angle.y > 0.0f) {
                data.pointerAngle = (-kpadData.angle.x + 1.0f) * 0.5f * 180.0f;
            } else {
                data.pointerAngle = (kpadData.angle.x + 1.0f) * 0.5f * 180.0f - 180.0f;
            }
        }
        return true;
    }

    //! Wii Remote (with or without Nunchuk): it has other buttons than the GamePad
    static constexpr int32_t OFF_SCREEN = -100000;

    bool isWiiRemote() const {
        return remote;
    }

private:
    struct Mapping {
        uint32_t from;
        uint32_t to;
    };

    template<size_t N>
    static uint32_t map(uint32_t buttons, const Mapping (&table)[N]) {
        uint32_t result = 0;
        for (auto &entry : table) {
            if (buttons & entry.from) {
                result |= entry.to;
            }
        }
        return result;
    }

    static uint32_t mapButtons(const KPADStatus &status) {
        switch (status.extensionType) {
            case WPAD_EXT_PRO_CONTROLLER: {
                static const Mapping table[] = {
                        {WPAD_PRO_BUTTON_UP, GuiTrigger::BUTTON_UP},
                        {WPAD_PRO_BUTTON_DOWN, GuiTrigger::BUTTON_DOWN},
                        {WPAD_PRO_BUTTON_LEFT, GuiTrigger::BUTTON_LEFT},
                        {WPAD_PRO_BUTTON_RIGHT, GuiTrigger::BUTTON_RIGHT},
                        {WPAD_PRO_BUTTON_A, GuiTrigger::BUTTON_A},
                        {WPAD_PRO_BUTTON_B, GuiTrigger::BUTTON_B},
                        {WPAD_PRO_BUTTON_X, GuiTrigger::BUTTON_X},
                        {WPAD_PRO_BUTTON_Y, GuiTrigger::BUTTON_Y},
                        {WPAD_PRO_TRIGGER_L, GuiTrigger::BUTTON_L},
                        {WPAD_PRO_TRIGGER_R, GuiTrigger::BUTTON_R},
                        {WPAD_PRO_TRIGGER_ZL, GuiTrigger::BUTTON_ZL},
                        {WPAD_PRO_TRIGGER_ZR, GuiTrigger::BUTTON_ZR},
                        {WPAD_PRO_BUTTON_PLUS, GuiTrigger::BUTTON_PLUS},
                        {WPAD_PRO_BUTTON_MINUS, GuiTrigger::BUTTON_MINUS},
                        {WPAD_PRO_BUTTON_HOME, GuiTrigger::BUTTON_HOME},
                        {WPAD_PRO_STICK_L_EMULATION_UP, GuiTrigger::STICK_L_UP},
                        {WPAD_PRO_STICK_L_EMULATION_DOWN, GuiTrigger::STICK_L_DOWN},
                        {WPAD_PRO_STICK_L_EMULATION_LEFT, GuiTrigger::STICK_L_LEFT},
                        {WPAD_PRO_STICK_L_EMULATION_RIGHT, GuiTrigger::STICK_L_RIGHT},
                        {WPAD_PRO_STICK_R_EMULATION_UP, GuiTrigger::STICK_R_UP},
                        {WPAD_PRO_STICK_R_EMULATION_DOWN, GuiTrigger::STICK_R_DOWN},
                        {WPAD_PRO_STICK_R_EMULATION_LEFT, GuiTrigger::STICK_R_LEFT},
                        {WPAD_PRO_STICK_R_EMULATION_RIGHT, GuiTrigger::STICK_R_RIGHT},
                };
                return map(status.pro.hold, table);
            }
            case WPAD_EXT_CLASSIC:
            case WPAD_EXT_MPLUS_CLASSIC: {
                static const Mapping table[] = {
                        {WPAD_CLASSIC_BUTTON_UP, GuiTrigger::BUTTON_UP},
                        {WPAD_CLASSIC_BUTTON_DOWN, GuiTrigger::BUTTON_DOWN},
                        {WPAD_CLASSIC_BUTTON_LEFT, GuiTrigger::BUTTON_LEFT},
                        {WPAD_CLASSIC_BUTTON_RIGHT, GuiTrigger::BUTTON_RIGHT},
                        {WPAD_CLASSIC_BUTTON_A, GuiTrigger::BUTTON_A},
                        {WPAD_CLASSIC_BUTTON_B, GuiTrigger::BUTTON_B},
                        {WPAD_CLASSIC_BUTTON_X, GuiTrigger::BUTTON_X},
                        {WPAD_CLASSIC_BUTTON_Y, GuiTrigger::BUTTON_Y},
                        {WPAD_CLASSIC_BUTTON_L, GuiTrigger::BUTTON_L},
                        {WPAD_CLASSIC_BUTTON_R, GuiTrigger::BUTTON_R},
                        {WPAD_CLASSIC_BUTTON_ZL, GuiTrigger::BUTTON_ZL},
                        {WPAD_CLASSIC_BUTTON_ZR, GuiTrigger::BUTTON_ZR},
                        {WPAD_CLASSIC_BUTTON_PLUS, GuiTrigger::BUTTON_PLUS},
                        {WPAD_CLASSIC_BUTTON_MINUS, GuiTrigger::BUTTON_MINUS},
                        {WPAD_CLASSIC_BUTTON_HOME, GuiTrigger::BUTTON_HOME},
                        {WPAD_CLASSIC_STICK_L_EMULATION_UP, GuiTrigger::STICK_L_UP},
                        {WPAD_CLASSIC_STICK_L_EMULATION_DOWN, GuiTrigger::STICK_L_DOWN},
                        {WPAD_CLASSIC_STICK_L_EMULATION_LEFT, GuiTrigger::STICK_L_LEFT},
                        {WPAD_CLASSIC_STICK_L_EMULATION_RIGHT, GuiTrigger::STICK_L_RIGHT},
                        {WPAD_CLASSIC_STICK_R_EMULATION_UP, GuiTrigger::STICK_R_UP},
                        {WPAD_CLASSIC_STICK_R_EMULATION_DOWN, GuiTrigger::STICK_R_DOWN},
                        {WPAD_CLASSIC_STICK_R_EMULATION_LEFT, GuiTrigger::STICK_R_LEFT},
                        {WPAD_CLASSIC_STICK_R_EMULATION_RIGHT, GuiTrigger::STICK_R_RIGHT},
                };
                return map(status.classic.hold, table);
            }
            default: {
                //! Wii Remote held upright, like in the Wii U Menu
                static const Mapping remote[] = {
                        {WPAD_BUTTON_UP, GuiTrigger::BUTTON_UP},
                        {WPAD_BUTTON_DOWN, GuiTrigger::BUTTON_DOWN},
                        {WPAD_BUTTON_LEFT, GuiTrigger::BUTTON_LEFT},
                        {WPAD_BUTTON_RIGHT, GuiTrigger::BUTTON_RIGHT},
                        {WPAD_BUTTON_A, GuiTrigger::BUTTON_A},
                        {WPAD_BUTTON_B, GuiTrigger::BUTTON_B},
                        {WPAD_BUTTON_1, GuiTrigger::BUTTON_X},
                        {WPAD_BUTTON_2, GuiTrigger::BUTTON_Y},
                        {WPAD_BUTTON_MINUS, GuiTrigger::BUTTON_L},
                        {WPAD_BUTTON_PLUS, GuiTrigger::BUTTON_R},
                        {WPAD_BUTTON_HOME, GuiTrigger::BUTTON_ZL},
                };
                uint32_t result = map(status.hold, remote);
                if (status.extensionType == WPAD_EXT_NUNCHUK || status.extensionType == WPAD_EXT_MPLUS_NUNCHUK) {
                    static const Mapping nunchuk[] = {
                            {WPAD_NUNCHUK_STICK_EMULATION_UP, GuiTrigger::STICK_L_UP},
                            {WPAD_NUNCHUK_STICK_EMULATION_DOWN, GuiTrigger::STICK_L_DOWN},
                            {WPAD_NUNCHUK_STICK_EMULATION_LEFT, GuiTrigger::STICK_L_LEFT},
                            {WPAD_NUNCHUK_STICK_EMULATION_RIGHT, GuiTrigger::STICK_L_RIGHT},
                    };
                    result |= map(status.nunchuck.hold, nunchuk);
                }
                return result;
            }
        }
    }

    KPADStatus kpadData;
    uint32_t heldButtons = 0;
    bool remote          = false;
};
