#pragma once

#include <cstdint>
#include <string>
#include <vector>

/**
 * Display choice for Wii games (Wii Virtual Console titles and injects).
 *
 * The Wii U Menu asks "how do you want to play" before it starts a Wii title and stores the
 * answer in the compat (vWii) settings, which the title reads when it switches to Wii mode.
 * launchiine starts titles directly, so it has to ask and store the answer itself.
 */
namespace WiiDisplay {
    enum class Option : int32_t {
        GamePadAsController = 0, // TV and GamePad, the GamePad works as a (classic) controller
        TvOnly              = 1,
        TvAndGamePad        = 2, // picture on both, Wii Remote
        GamePadOnly         = 3,
    };

    //! Wii VC title or inject: Wii app type, or Wii mode firmware in the title's code folder
    bool isWiiTitle(uint64_t titleId, uint32_t appType, const char *titlePath);

    //! the title uses the GamePad as a controller (meta.xml drc_use)
    bool supportsGamePad(uint64_t titleId);

    //! the options for this title, in menu order
    std::vector<Option> optionsFor(bool gamePadSupported);
    std::string label(Option option);

    //! stores the choice for the next Wii title start; false if the compat library failed
    bool apply(Option option);

    //! last choice for this title (remembered on the SD card), or false if there is none
    bool lastChoice(uint64_t titleId, Option &out);
    void saveChoice(uint64_t titleId, Option option);
} // namespace WiiDisplay
