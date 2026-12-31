#pragma once

#include "gui/GameIcon.h"
#include "gui/RawImage.h"
#include <coreinit/time.h>
#include <gui/GuiFrame.h>
#include <gui/GuiImage.h>
#include <gui/GuiImageData.h>
#include <gui/GuiText.h>
#include <gx2/context.h>
#include <gx2/sampler.h>
#include <gx2/surface.h>
#include <gx2/texture.h>
#include <string>
#include <utility>
#include <vector>

/**
 * TV view: the selected game's cover with its name, publisher, year, genre, players and the
 * official description from GameTDB. Titles without GameTDB data (homebrew, system apps,
 * folders) show their icon and name.
 */
class TvInfoFrame : public GuiFrame {
public:
    TvInfoFrame(int32_t w, int32_t h);
    ~TvInfoFrame() override;

    //! render thread
    void showTitle(uint64_t titleId, const std::string &name, const std::string &gameDbId, GuiImageData *icon);

    void process() override;
    //! GuiFrame::setVisible changes every child: keep the cover / icon / credit choice
    void setVisible(bool v) override;
    void draw(CVideo *pVideo) override;
    void nextPage();

    //! the description is longer than the screen (turns its pages)
    //! the cover style changed (flat / 3D): load the cover again
    const std::string &currentGameDbId() const {
        return gameDbId;
    }

    void reloadCover() {
        framesSinceShown = 0;
        coverLoaded      = false;
        setCover(nullptr);
        if (!gameDbId.empty()) {
            tryCover();
        }
    }

    bool hasPages() const {
        return synopsisPages.size() > 1;
    }

private:
    void refreshText();
    void setCover(RawImage *image);
    bool tryCover();

    GuiImageData *backgroundData = nullptr;
    GuiImage *background         = nullptr;

    RawImage *coverImage = nullptr;
    GameIcon *iconImage  = nullptr; // when there is no cover: the icon, rounded like on the grid

    //! GuiText that can hand out all its wrapped lines, to show a long description page by page
    class PagedText : public GuiText {
    public:
        using GuiText::GuiText;
        std::vector<std::wstring> allLines(int32_t cap);
    };

    GuiText titleText;
    GuiText metaText;
    PagedText synopsisText;
    GuiText creditText;
    GuiText pageText; // "1/3" while a long description turns its pages

    //! a description longer than its space is shown in pages that turn by themselves
    std::vector<std::wstring> synopsisPages;
    size_t synopsisPage = 0;
    OSTime pageShownAt  = 0;
    void showSynopsisPage(size_t page);

    uint64_t titleId = 0;
    std::string name;
    std::string gameDbId;
    GuiImageData *icon       = nullptr;
    uint32_t seenGeneration  = 0;
    int32_t framesSinceShown = 0;
    void showIcon(bool show);
    bool iconShown   = false;
    bool creditShown = false;
    bool coverLoaded = false;
    bool hasInfo     = false;

    //! The background and the texts are drawn once into a texture ("static layer") and that is
    //! shown every frame: drawing a description letter by letter took 50-80 ms per frame.
    void renderStaticLayer(CVideo *pVideo);
    void drawStaticLayer(CVideo *pVideo);
    CVideo *video                 = nullptr;
    GX2ContextState *layerContext = nullptr;
    GX2ColorBuffer layerBuffer{};
    GX2Texture layerTexture{};
    GX2Sampler layerSampler{};
    bool layerValid               = false; // layerBuffer shows the current texts
    bool layerDirty               = true;
    int32_t framesSinceTextChange = 0;
    std::string shownTitle, shownMeta, shownSynopsis;
};
