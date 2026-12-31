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
#include "Application.h"
#include "common/common.h"
#include "resources/Resources.h"
#include "system/MenuAudio.h"
#include "utils/AsyncExecutor.h"
#include "utils/logger.h"
#include <coreinit/core.h>
#include <coreinit/foreground.h>
#include <coreinit/memory.h>
#include <coreinit/title.h>
#include <gui/FreeTypeGX.h>
#include <gui/VPadController.h>
#include <gui/WPadController.h>
#include <gui/memory.h>
#include <gui/sounds/SoundHandler.hpp>
#include <proc_ui/procui.h>
#include <sysapp/launch.h>
#include <thread>

//! every screen is laid out in these units (see src/video/CVideo.cpp)
static constexpr int32_t LAYOUT_WIDTH  = 1280;
static constexpr int32_t LAYOUT_HEIGHT = 720;

Application *Application::applicationInstance = nullptr;
bool Application::exitApplication             = false;
bool Application::quitRequest                 = false;

Application::Application()
    : CThread(CThread::eAttributeAffCore1 | CThread::eAttributePinnedAff, 0, 0x800000), bgMusic(nullptr), video(nullptr), mainWindow(nullptr), fontSystem(nullptr), exitCode(0) {
    controller[0] = new VPadController(GuiTrigger::CHANNEL_1);
    controller[1] = new WPadController(GuiTrigger::CHANNEL_2);
    controller[2] = new WPadController(GuiTrigger::CHANNEL_3);
    controller[3] = new WPadController(GuiTrigger::CHANNEL_4);
    controller[4] = new WPadController(GuiTrigger::CHANNEL_5);

    //! The system starts the menu (us) in the background as soon as a title is launched and
    //! keeps it there while the title runs. In the background we only register with ProcUI:
    //! the audio (menu music) waits for the first time we get the foreground
    //! (startForegroundServices). Before, the background instance played the menu music while
    //! e.g. RetroArch ran, and RetroArch froze the console when it switched to another .rpx.
    exitApplication = false;
    ProcUIInit(OSSavesDone_ReadyToRelease);
}

//! once, the first time we get the foreground (see the constructor)
void Application::startForegroundServices() {
    if (foregroundServicesStarted) {
        return;
    }
    foregroundServicesStarted = true;

    //! the sound handler first, with its frame callback guarded (see MenuAudio)
    MenuAudio::start();
    bgMusic = new GuiSound(Resources::GetFile("bgMusic.ogg"), Resources::GetFileSize("bgMusic.ogg"));
    bgMusic->SetLoop(true);
    bgMusic->Play();
    bgMusic->SetVolume(50);
}

Application::~Application() {
    DEBUG_FUNCTION_LINE("Destroy music");
    delete bgMusic;

    DEBUG_FUNCTION_LINE("Destroy controller");

    for (auto &i : controller) {
        delete i;
    }

    DEBUG_FUNCTION_LINE("Clear resources");
    Resources::Clear();

    //! Resources::Clear queues its images and sounds. Never delete them now: a GuiSound
    //! destructor waits for the sound thread (or starts a new SoundHandler) and hangs.
    AsyncExecutor::abandonDeletes();

    DEBUG_FUNCTION_LINE("Stop sound handler");
    MenuAudio::shutdown();

    DEBUG_FUNCTION_LINE("Clear AsyncExecutor");
    AsyncExecutor::destroyInstance();

    ProcUIShutdown();
}

int32_t Application::exec() {
    //! start main GX2 thread
    resumeThread();
    //! now wait for thread to finish
    shutdownThread();

    return exitCode;
}

void Application::quit(int32_t code) {
    exitCode        = code;
    exitApplication = true;
    quitRequest     = true;
}

void Application::fadeOut() {
    GuiImage fadeOut(LAYOUT_WIDTH, LAYOUT_HEIGHT, (GX2Color){0, 0, 0, 255});

    for (int32_t i = 0; i < 255; i += 10) {
        if (i > 255)
            i = 255;

        fadeOut.setAlpha(i / 255.0f);

        //! start rendering DRC
        video->prepareDrcRendering();
        mainWindow->drawDrc(video);

        GX2SetDepthOnlyControl(GX2_DISABLE, GX2_DISABLE, GX2_COMPARE_FUNC_ALWAYS);
        fadeOut.draw(video);
        GX2SetDepthOnlyControl(GX2_ENABLE, GX2_ENABLE, GX2_COMPARE_FUNC_LEQUAL);

        video->drcDrawDone();

        //! start rendering TV
        video->prepareTvRendering();

        mainWindow->drawTv(video);

        GX2SetDepthOnlyControl(GX2_DISABLE, GX2_DISABLE, GX2_COMPARE_FUNC_ALWAYS);
        fadeOut.draw(video);
        GX2SetDepthOnlyControl(GX2_ENABLE, GX2_ENABLE, GX2_COMPARE_FUNC_LEQUAL);

        video->tvDrawDone();

        //! as last point update the effects as it can drop elements
        mainWindow->updateEffects();

        video->waitForVSync();
    }
}

bool Application::procUI() {
    bool executeProcess = false;

    switch (ProcUIProcessMessages(true)) {
        case PROCUI_STATUS_EXITING: {
            DEBUG_FUNCTION_LINE("PROCUI_STATUS_EXITING");
            exitCode        = EXIT_SUCCESS;
            exitApplication = true;
            break;
        }
        case PROCUI_STATUS_RELEASE_FOREGROUND: {
            DEBUG_FUNCTION_LINE("PROCUI_STATUS_RELEASE_FOREGROUND");
            if (video != nullptr) {
                // we can turn ofF the screen but we don't need to and it will display the last image
                video->tvEnable(true);
                video->drcEnable(true);

                //! Keep the font alive: every GuiText stores a pointer to the font it was created
                //! with, and the glyph textures live in MEM2, which is not released here.

                DEBUG_FUNCTION_LINE("delete video");
                delete video;
                video = nullptr;

                DEBUG_FUNCTION_LINE("deinitialze memory");
                libgui_memoryRelease();
                ProcUIDrawDoneRelease();
            } else {
                ProcUIDrawDoneRelease();
            }
            break;
        }
        case PROCUI_STATUS_IN_FOREGROUND: {
            if (!quitRequest) {
                if (video == nullptr) {
                    DEBUG_FUNCTION_LINE("PROCUI_STATUS_IN_FOREGROUND");
                    startForegroundServices();
                    DEBUG_FUNCTION_LINE("initialze memory");
                    libgui_memoryInitialize();

                    DEBUG_FUNCTION_LINE("Initialize video");
                    //! TV at the console's output resolution (up to 1080p), layout in 1280x720 units
                    video = new CVideo(-1, GX2_DRC_RENDER_MODE_SINGLE);
                    DEBUG_FUNCTION_LINE("Video size %i x %i", video->getTvWidth(), video->getTvHeight());

                    //! setup default Font (only once, see PROCUI_STATUS_RELEASE_FOREGROUND)
                    if (fontSystem == nullptr) {
                        DEBUG_FUNCTION_LINE("Initialize main font system");
                        //! the console's own font (the one of the Wii U Menu), read from the system
                        //! at run time; the bundled font only if the system doesn't give it
                        void *sharedFont    = nullptr;
                        uint32_t sharedSize = 0;
                        if (OSGetSharedData(OS_SHAREDDATATYPE_FONT_STANDARD, 0, &sharedFont, &sharedSize) && sharedFont != nullptr && sharedSize > 0) {
                            DEBUG_FUNCTION_LINE("Font: the system's (%u bytes)", sharedSize);
                            fontSystem = new FreeTypeGX((const uint8_t *) sharedFont, sharedSize, true);
                        } else {
                            DEBUG_FUNCTION_LINE("Font: built-in (the system font is not available)");
                            fontSystem = new FreeTypeGX(Resources::GetFile("font.ttf"), Resources::GetFileSize("font.ttf"), true);
                        }
                        GuiText::setPresetFont(fontSystem);
                    }

                    if (mainWindow == nullptr) {
                        DEBUG_FUNCTION_LINE("Initialize main window");
                        mainWindow = new MainWindow(LAYOUT_WIDTH, LAYOUT_HEIGHT);
                    }
                }
                executeProcess = true;
            }
            break;
        }
        case PROCUI_STATUS_IN_BACKGROUND:
        default:
            break;
    }

    return executeProcess;
}

void Application::executeThread() {
    DEBUG_FUNCTION_LINE("Entering main loop");
    uint32_t renderedFrames = 0;

    //! main GX2 loop (60 Hz cycle with max priority on core 1)
    while (!exitApplication) {
        if (!procUI()) {
            continue;
        }

        mainWindow->lockGUI();
        mainWindow->process();

        //! Read out inputs. While the software keyboard is open it reads the GamePad itself;
        //! a second VPADRead per frame would steal button presses from one of the two.
        const bool keyboardOpen = mainWindow->isKeyboardOpen();
        for (auto &i : controller) {
            if (keyboardOpen) {
                break;
            }
            if (!i->update(LAYOUT_WIDTH, LAYOUT_HEIGHT))
                continue;

            //! still read the controllers so their "last state" is fresh, but don't act on it
            //! (e.g. the finger that just tapped OK on the keyboard must not tap an icon)
            if (mainWindow->isInputBlocked())
                continue;

            //! update controller states
            mainWindow->update(i);
        }
        OSTime inputDone = OSGetTime();

        //! start rendering DRC
        video->prepareDrcRendering();
        mainWindow->drawDrc(video);
        video->drcDrawDone();

        //! start rendering TV
        video->prepareTvRendering();
        mainWindow->drawTv(video);
        video->tvDrawDone();

        //! enable screen after first frame render
        if (video->getFrameCount() == 0) {
            video->tvEnable(true);
            video->drcEnable(true);
        }

        //! as last point update the effects as it can drop elements
        mainWindow->updateEffects();
        mainWindow->unlockGUI();

        video->waitForVSync();

        //! GUI objects removed during the last frames are deleted here, on this thread
        AsyncExecutor::processDeletes();

        //! heartbeat: tells a frozen render thread apart from a stuck loader in the logs
        if (++renderedFrames % 30 == 0) {
            DEBUG_FUNCTION_LINE_VERBOSE("render thread alive, frame %u", renderedFrames);
        }
    }

    if (bgMusic) {
        bgMusic->SetVolume(0);
    }

    DEBUG_FUNCTION_LINE("delete mainWindow");
    delete mainWindow;
    mainWindow = nullptr;

    //! the queued icons, buttons, textures and sounds go away with the process
    AsyncExecutor::abandonDeletes();

    DEBUG_FUNCTION_LINE("delete fontSystem");
    delete fontSystem;
    fontSystem = nullptr;

    DEBUG_FUNCTION_LINE("delete video");
    delete video;
    video = nullptr;

    DEBUG_FUNCTION_LINE("deinitialize memory");
    libgui_memoryRelease();
}
