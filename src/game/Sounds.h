#pragma once

#include <cstdint>

/**
 * Menu sounds. Built-in sounds (own, synthesized) unless the SD card has the user's own:
 * sd:/wiiu/launchiine/sounds/<name>.mp3 / .ogg / .wav (tried in that order) with the names below.
 */
namespace Sounds {
    enum class Id : int32_t {
        Select = 0, // selection moved
        Page,       // page changed
        Open,       // dialog option chosen
        Folder,     // folder opened
        Back,       // folder closed / dialog cancelled
        Launch,     // title started
        Menu,       // dialog / menu opened
        Error,      // something didn't work
        Count
    };

    //! loads the sounds (call once the sound system runs)
    void init();
    void play(Id id);
} // namespace Sounds
