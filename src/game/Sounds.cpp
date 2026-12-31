#include "Sounds.h"
#include "common/Paths.h"
#include "resources/Resources.h"
#include "utils/logger.h"
#include <cstring>
#include <gui/GuiSound.h>
#include <gui/sounds/SoundHandler.hpp>
#include <sndcore2/core.h>
#include <sndcore2/device.h>
#include <sndcore2/voice.h>
#include <string>
#include <sys/stat.h>

namespace {
    constexpr const char *NAMES[]  = {"select", "page", "open", "folder", "back", "launch", "menu", "error"};
    constexpr const char *USER_DIR = LAUNCHIINE_CUSTOM "/sounds/";
    //! a sound effect is short; a big file would only eat memory (it is loaded completely)
    constexpr off_t MAX_USER_SIZE = 2 * 1024 * 1024;

    GuiSound *sounds[(int) Sounds::Id::Count] = {};

    //! GuiSound keeps its voice number to itself
    struct SoundVoice : GuiSound {
        int32_t index() const {
            return voice;
        }
    };

    //! the routing each voice has now (changing it while it plays crackles)
    int8_t routed[64];
    void *routedVoice[64];
    bool routedInit = false;

    //! TV and GamePad volume of the voice of a sound (0x8000: full, like libgui sets it)
    void route(GuiSound *sound, bool tv) {
        int32_t index = static_cast<SoundVoice *>(sound)->index();
        Voice *v      = SoundHandler::instance()->getVoice(index);
        auto *ax      = v != nullptr ? (AXVoice *) v->getVoice() : nullptr;
        if (ax == nullptr) {
            return;
        }
        if (!routedInit) {
            memset(routed, -1, sizeof(routed));
            memset(routedVoice, 0, sizeof(routedVoice));
            routedInit = true;
        }
        if (index >= 0 && index < 64) {
            if (routed[index] == (tv ? 1 : 0) && routedVoice[index] == ax) {
                return;
            }
            routed[index]      = tv ? 1 : 0;
            routedVoice[index] = ax;
        }
        AXVoiceDeviceMixData mix[6];
        memset(mix, 0, sizeof(mix));
        mix[0].bus[0].volume = tv ? 0x8000 : 0;
        mix[1].bus[0].volume = tv ? 0x8000 : 0;
        AXVoiceBegin(ax);
        AXSetVoiceDeviceMix(ax, AX_DEVICE_TYPE_TV, 0, mix);
        mix[0].bus[0].volume = 0x8000;
        mix[1].bus[0].volume = 0x8000;
        AXSetVoiceDeviceMix(ax, AX_DEVICE_TYPE_DRC, 0, mix);
        AXVoiceEnd(ax);
    }
    bool loaded = false;
} // namespace

namespace Sounds {
    void init() {
        if (loaded) {
            return;
        }
        loaded    = true;
        int users = 0;
        for (int i = 0; i < (int) Id::Count; i++) {
            //! .mp3 / .ogg first: libgui plays a .wav only once (it doesn't rewind it right)
            for (const char *ext : {".mp3", ".ogg", ".wav"}) {
                std::string path = std::string(USER_DIR) + NAMES[i] + ext;
                struct stat st {};
                if (stat(path.c_str(), &st) != 0 || st.st_size <= 0) {
                    continue;
                }
                if (st.st_size > MAX_USER_SIZE) {
                    DEBUG_FUNCTION_LINE("Sound %s: %d bytes, too big (max %d), using the built-in one", path.c_str(), (int) st.st_size, (int) MAX_USER_SIZE);
                    break;
                }
                sounds[i] = new GuiSound(path.c_str());
                users++;
                break;
            }
            if (sounds[i] == nullptr) {
                std::string builtIn = std::string("sfx_") + NAMES[i] + ".mp3";
                sounds[i]           = Resources::GetSound(builtIn.c_str());
            }
        }
        DEBUG_FUNCTION_LINE("Sounds: %d of %d from the SD card", users, (int) Id::Count);
    }

    void play(Id id, Device device) {
        if (!loaded) {
            init();
        }
        GuiSound *sound = sounds[(int) id];
        if (sound != nullptr) {
            route(sound, device == Device::Both);
            sound->Play();
        }
    }
} // namespace Sounds
