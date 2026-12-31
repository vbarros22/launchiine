#include "MenuAudio.h"
#include "utils/logger.h"
#include <atomic>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <gui/sounds/SoundHandler.hpp>
#include <sndcore2/core.h>

//! the linker sends libgui's call here (-Wl,--wrap=AXRegisterAppFrameCallback in the Makefile)
extern "C" AXResult __real_AXRegisterAppFrameCallback(AXFrameCallback callback);

namespace {
    constexpr uint32_t READY  = 1; // the handler exists: frames may mix
    constexpr uint32_t MIXING = 2; // a frame is inside libgui right now
    std::atomic<uint32_t> state{0};
    std::atomic<int32_t> registration{-1};

    //! reaches the protected callback without changing libgui
    struct GuardedHandler : private SoundHandler {
        static bool owns(AXFrameCallback callback) {
            return callback == axFrameCallback;
        }

        static void frame() {
            uint32_t idle = READY;
            if (!state.compare_exchange_strong(idle, READY | MIXING, std::memory_order_acquire)) {
                return; // not ready yet, or shutting down
            }
            axFrameCallback();
            state.fetch_and(~MIXING, std::memory_order_release);
        }
    };
} // namespace

extern "C" AXResult __wrap_AXRegisterAppFrameCallback(AXFrameCallback callback) {
    if (callback == nullptr || !GuardedHandler::owns(callback)) {
        return __real_AXRegisterAppFrameCallback(callback);
    }
    AXResult result = __real_AXRegisterAppFrameCallback(GuardedHandler::frame);
    registration.store(result, std::memory_order_release);
    return result;
}

namespace MenuAudio {
    bool start() {
        if (state.load(std::memory_order_relaxed) & READY) {
            return true;
        }
        SoundHandler::instance(); // its constructor returns once the sound thread registered
        int32_t result = registration.load(std::memory_order_acquire);
        if (result != AX_RESULT_SUCCESS) {
            DEBUG_FUNCTION_LINE("Audio callback not registered (%d): no menu sounds", (int) result);
            return false;
        }
        state.store(READY, std::memory_order_release);
        return true;
    }

    void shutdown() {
        if (state.fetch_and(~READY, std::memory_order_acq_rel) & READY) {
            AXResult result = AXDeregisterAppFrameCallback(GuardedHandler::frame);
            if (result != AX_RESULT_SUCCESS) {
                DEBUG_FUNCTION_LINE("Audio callback removal failed (%d)", (int) result);
            }
            //! a frame already inside libgui: wait for it, never free the handler under it
            for (int i = 0; state.load(std::memory_order_acquire) & MIXING; i++) {
                if (i == 100) {
                    DEBUG_FUNCTION_LINE("Audio frame still running at exit, sound handler kept");
                    return;
                }
                OSSleepTicks(OSMillisecondsToTicks(1));
            }
        }
        SoundHandler::DestroyInstance();
    }
} // namespace MenuAudio
