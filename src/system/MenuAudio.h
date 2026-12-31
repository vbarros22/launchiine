#pragma once

//! Guards libgui's audio frame callback (idea and approach by Victor Villacis' launchiine fork):
//! libgui registers it from its sound thread while SoundHandler's constructor still waits for
//! that thread, and the callback uses the instance that is only set after the constructor.
//! At exit the callback could run while the handler is deleted.
namespace MenuAudio {
    //! before the first GuiSound
    bool start();
    //! instead of SoundHandler::DestroyInstance()
    void shutdown();
} // namespace MenuAudio
