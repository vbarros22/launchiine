#include "TvInfoFrame.h"
#include "game/GameDb.h"
#include "game/Lang.h"
#include "game/Theme.h"
#include "resources/Resources.h"
#include "utils/AsyncExecutor.h"
#include "utils/logger.h"
#include <algorithm>
#include <coreinit/time.h>
#include <gui/video/CVideo.h>
#include <gui/video/shaders/Texture2DShader.h>
#include <gx2/clear.h>
#include <gx2/draw.h>
#include <gx2/mem.h>
#include <gx2/registers.h>
#include <gx2/state.h>
#include <malloc.h>

namespace {
    //! layout units (1280x720, origin in the middle)
    constexpr float COVER_X     = -330.0f;
    constexpr float COVER_MAX_W = 430.0f;
    constexpr float COVER_MAX_H = 600.0f;
    constexpr float TEXT_LEFT   = -70.0f; // left edge of the text column
    constexpr int32_t TEXT_W    = 650;
    constexpr float TEXT_TOP    = 110.0f; // from the top of the screen
    //! the description ends this far above the bottom (room for the GameTDB credit)
    constexpr float SYNOPSIS_BOTTOM = 56.0f;
    //! a cover usually arrives within a few frames; show the icon when it takes longer
    constexpr int32_t ICON_AFTER_FRAMES = 45;
    //! redraw the texts once the selection rests (not on every step while paging)
    constexpr int32_t TEXT_AFTER_FRAMES = 6;

    //! a page stays at least this long, longer pages longer (about 25 letters per second);
    //! by the clock, not by frames: a busy frame rate made the pages wait far too long
    constexpr int32_t PAGE_MIN_MS      = 6000;
    constexpr int32_t PAGE_MS_PER_CHAR = 40;

    //! GameTDB's text keeps its line breaks: paragraphs and list items ("Features:", "•", "*")
    //! each start a new line (no empty lines between them, the TV has room for ~16 lines).
    //! A short tagline in front ("The Witch is Back.") is left out when a real text follows.
    std::string formatSynopsis(const std::string &in) {
        std::vector<std::string> lines;
        size_t pos = 0;
        while (pos <= in.size()) {
            size_t end       = in.find('\n', pos);
            std::string line = in.substr(pos, end == std::string::npos ? std::string::npos : end - pos);
            pos              = end == std::string::npos ? in.size() + 1 : end + 1;
            //! trim, and spaces inside the line to one
            std::string clean;
            for (char c : line) {
                if (c == '\r' || c == '\t') {
                    c = ' ';
                }
                if (c == ' ' && (clean.empty() || clean.back() == ' ')) {
                    continue;
                }
                clean += c;
            }
            while (!clean.empty() && clean.back() == ' ') {
                clean.pop_back();
            }
            if (clean.empty()) {
                continue;
            }
            //! list items: "•Text", "* Text", "- Text" -> "• Text"
            static const std::string BULLET = "\xE2\x80\xA2"; // •
            std::string rest;
            if (clean.compare(0, BULLET.size(), BULLET) == 0) {
                rest = clean.substr(BULLET.size());
            } else if ((clean[0] == '*' || clean[0] == '-') && clean.size() > 1 && clean[1] != '-') {
                rest = clean.substr(1);
            }
            if (!rest.empty()) {
                while (!rest.empty() && rest[0] == ' ') {
                    rest.erase(0, 1);
                }
                clean = BULLET + " " + rest;
            }
            lines.push_back(clean);
        }
        //! a tagline: a short first line, followed by a long text
        if (lines.size() > 1 && lines[0].size() <= 60) {
            size_t restSize = 0;
            for (size_t i = 1; i < lines.size(); i++) {
                restSize += lines[i].size();
            }
            if (restSize >= 200 && lines[0].compare(0, 3, "\xE2\x80\xA2") != 0 && lines[0].back() != ':') {
                lines.erase(lines.begin());
            }
        }
        std::string out;
        for (auto &line : lines) {
            out += (out.empty() ? "" : "\n") + line;
        }
        return out;
    }
} // namespace

TvInfoFrame::TvInfoFrame(int32_t w, int32_t h)
    : GuiFrame(w, h),
      titleText((char *) nullptr, 46, Theme::textStrong()),
      metaText((char *) nullptr, 26, Theme::textMuted()),
      synopsisText((char *) nullptr, 25, Theme::text()),
      creditText(Lang::tr("Info & covers: GameTDB.com"), 18, Theme::textFaint()),
      pageText((char *) nullptr, 18, Theme::textFaint()) {
    backgroundData = Resources::GetImageData("background.png");
    background     = new GuiImage(backgroundData);
    background->setScaleX((float) w / background->getWidth());
    background->setScaleY((float) h / background->getHeight());
    background->setParent(this);

    float textX = TEXT_LEFT + w * 0.5f; // offset from the left edge
    for (GuiText *text : {&titleText, &metaText, (GuiText *) &synopsisText}) {
        text->setAlignment(ALIGN_LEFT | ALIGN_TOP);
        text->setMaxWidth(TEXT_W, GuiText::WRAP);
        text->setPosition(textX, -TEXT_TOP);
        text->setParent(this);
    }
    titleText.setLinesToDraw(2);
    metaText.setLinesToDraw(2);
    synopsisText.setLinesToDraw(12); // updated in updateText() for the space left

    creditText.setAlignment(ALIGN_RIGHT | ALIGN_BOTTOM);
    creditText.setPosition(-24, 16);
    creditText.setVisible(false);
    creditText.setParent(this);

    pageText.setAlignment(ALIGN_LEFT | ALIGN_BOTTOM);
    pageText.setPosition(textX, 16);
    pageText.setVisible(false);
    pageText.setParent(this);
}

//! wraps the whole text (not only the lines to draw) and gives the lines back
std::vector<std::wstring> TvInfoFrame::PagedText::allLines(int32_t cap) {
    std::lock_guard<std::recursive_mutex> lock(textMutex);
    std::vector<std::wstring> lines;
    if (text == nullptr) {
        return lines;
    }
    int32_t saved = linestodraw;
    linestodraw   = cap;
    clearDynamicText();
    wrapText();
    for (auto *line : textDyn) {
        lines.emplace_back(line != nullptr ? line : L"");
    }
    clearDynamicText();
    linestodraw = saved;
    return lines;
}

void TvInfoFrame::showSynopsisPage(size_t page) {
    synopsisPage = page;
    pageShownAt  = OSGetTime();
    synopsisText.setText(synopsisPages[page].c_str());
    char buffer[16];
    snprintf(buffer, sizeof(buffer), "%u/%u", (uint32_t) page + 1, (uint32_t) synopsisPages.size());
    pageText.setText(buffer);
}

//! the next page of a long description (by itself after a while, or ZR)
void TvInfoFrame::nextPage() {
    if (synopsisPages.size() < 2) {
        return;
    }
    showSynopsisPage((synopsisPage + 1) % synopsisPages.size());
    DEBUG_FUNCTION_LINE_VERBOSE("Description page %u/%u", (uint32_t) synopsisPage + 1, (uint32_t) synopsisPages.size());
    //! the old page stays on screen until the new one is drawn into the layer
    layerDirty            = true;
    framesSinceTextChange = TEXT_AFTER_FRAMES;
}

TvInfoFrame::~TvInfoFrame() {
    delete background;
    free(layerBuffer.surface.image);
    free(layerContext);
    Resources::RemoveImageData(backgroundData);
    if (coverImage != nullptr) {
        remove(coverImage);
        AsyncExecutor::pushForDelete(coverImage);
    }
    if (iconImage != nullptr) {
        remove(iconImage);
        delete iconImage;
    }
}

void TvInfoFrame::setCover(RawImage *image) {
    if (coverImage != nullptr) {
        remove(coverImage);
        AsyncExecutor::pushForDelete(coverImage); // deleted once the GPU is done with it
        coverImage = nullptr;
    }
    if (image == nullptr) {
        return;
    }
    if (!image->isValid()) {
        delete image;
        return;
    }
    coverImage = image;
    //! the cover replaces the icon (its tile showed behind a wide cover of your own)
    showIcon(false);
    //! a box: its front fills the space (the spine is seen from the side)
    float scale = std::min(COVER_MAX_W / coverImage->getFrontWidth(), COVER_MAX_H / coverImage->getHeight());
    coverImage->setScale(scale);
    coverImage->setPosition(COVER_X, 0);
    append(coverImage);
}

//! true when the cover is known (shown, or the game has none)
bool TvInfoFrame::tryCover() {
    std::shared_ptr<const GameDb::Cover> cover;
    auto state = GameDb::getCover(gameDbId, cover);
    if (state == GameDb::CoverState::Ready) {
        //! raw pixels from the worker: a row copy, nothing to decode here
        setCover(new RawImage(cover->width, cover->height, cover->pixels.data(), cover->spine));
        coverLoaded = coverImage != nullptr;
        showIcon(!coverLoaded);
        if (creditText.isVisible() != (hasInfo || coverLoaded)) {
            creditShown = hasInfo || coverLoaded;
            creditText.setVisible(creditShown);
            layerDirty = true;
        }
        return true;
    }
    if (state == GameDb::CoverState::None) {
        showIcon(true);
        return true;
    }
    return false;
}

void TvInfoFrame::showIcon(bool show) {
    iconShown = show;
    if (iconImage != nullptr) {
        iconImage->setVisible(show && isVisible());
    }
}

void TvInfoFrame::setVisible(bool v) {
    if (!v && isVisible()) {
        creditShown = creditText.isVisible();
    }
    GuiFrame::setVisible(v);
    if (v) {
        creditText.setVisible(creditShown);
        pageText.setVisible(!synopsisPages.empty());
        if (iconImage != nullptr) {
            iconImage->setVisible(iconShown);
        }
        layerDirty = true;
    }
}

void TvInfoFrame::showTitle(uint64_t id, const std::string &titleName, const std::string &dbId, GuiImageData *titleIcon) {
    if (id == titleId && dbId == gameDbId && titleIcon == icon && titleName == name) {
        return;
    }
    bool sameTitle = id == titleId && dbId == gameDbId;
    titleId        = id;
    name           = titleName;
    gameDbId       = dbId;
    icon           = titleIcon;
    if (!sameTitle) {
        framesSinceShown = 0;
        coverLoaded      = false;
        setCover(nullptr);
    }

    if (iconImage != nullptr) {
        remove(iconImage);
        AsyncExecutor::pushForDelete(iconImage);
        iconImage = nullptr;
    }
    if (icon != nullptr) {
        iconImage = new GameIcon(icon);
        iconImage->setScale(300.0f / std::max(1.0f, (float) iconImage->getWidth()));
        iconImage->setPosition(COVER_X, 0);
        append(iconImage);
        //! games: wait a moment for the cover instead of flashing the icon
        showIcon(!coverLoaded && (gameDbId.empty() || framesSinceShown >= ICON_AFTER_FRAMES));
    }
    refreshText();
    if (!sameTitle && !gameDbId.empty()) {
        tryCover(); // usually already in memory: shown in this very frame
    }
}

void TvInfoFrame::refreshText() {
    GameDb::Info info;
    hasInfo = !gameDbId.empty() && GameDb::get(gameDbId, info);

    std::string title = hasInfo && !info.title.empty() ? info.title : name;

    std::string meta;
    if (hasInfo) {
        auto add = [&meta](const std::string &part) {
            if (!part.empty()) {
                meta += (meta.empty() ? "" : "  ·  ") + part;
            }
        };
        add(info.publisher.empty() ? info.developer : info.publisher);
        add(info.year);
        add(info.genre);
        if (!info.players.empty() && info.players != "0") {
            add(info.players == "1" ? std::string(Lang::tr("1 player")) : Lang::trf("1-%s players", info.players));
        }
    }
    std::string synopsis = hasInfo ? formatSynopsis(info.synopsis) : "";
    bool credit          = hasInfo || coverLoaded;
    if (title == shownTitle && meta == shownMeta && synopsis == shownSynopsis && credit == creditText.isVisible()) {
        return; // nothing to redraw
    }
    shownTitle    = title;
    shownMeta     = meta;
    shownSynopsis = synopsis;
    titleText.setText(title.c_str());
    metaText.setText(meta.c_str());
    synopsisText.setText(synopsis.c_str());

    //! stack the texts under each other
    float y = -TEXT_TOP;
    titleText.setPosition(titleText.getOffsetX(), y);
    y -= titleText.getTextHeight() + 14.0f;
    metaText.setPosition(metaText.getOffsetX(), y);
    if (!meta.empty()) {
        y -= metaText.getTextHeight() + 26.0f;
    }
    synopsisText.setPosition(synopsisText.getOffsetX(), y);
    //! as many lines as fit above the GameTDB credit: a wider font (your own font.ttf) needs
    //! more lines for the same text, a fixed number cut it off with "..." too early
    float space   = getHeight() + y - SYNOPSIS_BOTTOM;
    int32_t lines = (int32_t) (space / std::max(1.0f, synopsisText.getLineHeight()));
    lines         = std::max(3, std::min(lines, 20));
    synopsisText.setLinesToDraw(lines);

    //! longer than the space: pages of whole lines that turn by themselves (the font of the
    //! console or your own font.ttf can need twice the lines of the built-in one)
    synopsisPages.clear();
    std::vector<std::wstring> all = synopsis.empty() ? std::vector<std::wstring>() : synopsisText.allLines(300);
    if ((int32_t) all.size() > lines) {
        for (size_t first = 0; first < all.size(); first += lines) {
            std::wstring page;
            for (size_t i = first; i < std::min(all.size(), first + lines); i++) {
                //! every wrapped line as its own line: each one fits, so the page shows the
                //! same lines again (the line breaks of the text stay where they were)
                std::wstring line = all[i];
                while (!line.empty() && (line.back() == L'\n' || line.back() == L' ')) {
                    line.pop_back();
                }
                if (line.empty() && page.empty()) {
                    continue;
                }
                page += (page.empty() ? L"" : L"\n") + line;
            }
            synopsisPages.push_back(page);
        }
        showSynopsisPage(0);
    }
    pageText.setVisible(!synopsisPages.empty());
    creditShown = credit;
    creditText.setVisible(credit);
    layerDirty            = true;
    layerValid            = false; // no stale texts meanwhile
    framesSinceTextChange = 0;
}

void TvInfoFrame::process() {
    uint32_t generation = GameDb::generation();
    if (generation != seenGeneration) {
        seenGeneration = generation;
        refreshText();
        if (!coverLoaded) {
            framesSinceShown = std::min(framesSinceShown, ICON_AFTER_FRAMES); // a cover may have arrived
        }
    }

    if (!coverLoaded && !gameDbId.empty() && framesSinceShown <= ICON_AFTER_FRAMES) {
        framesSinceShown++;
        if (!tryCover() && framesSinceShown == ICON_AFTER_FRAMES) {
            showIcon(true);
        }
    }

    framesSinceTextChange++;
    if (synopsisPages.size() > 1 && isVisible() && !layerDirty) {
        int32_t pageMs = std::max(PAGE_MIN_MS, (int32_t) synopsisPages[synopsisPage].size() * PAGE_MS_PER_CHAR);
        if (OSTicksToMilliseconds(OSGetTime() - pageShownAt) >= pageMs) {
            nextPage();
        }
    }
    //! here, before this frame's GamePad and TV passes start (they set their own GPU state)
    if (layerDirty && video != nullptr && isVisible() && framesSinceTextChange >= TEXT_AFTER_FRAMES) {
        renderStaticLayer(video);
    }
    GuiFrame::process();
}

void TvInfoFrame::renderStaticLayer(CVideo *pVideo) {
    if (layerContext == nullptr) {
        //! a render target with the TV's size, sampled as a texture afterwards
        uint32_t w = pVideo->getTvWidth(), h = pVideo->getTvHeight();
        GX2InitColorBuffer(&layerBuffer, GX2_SURFACE_DIM_TEXTURE_2D, w, h, 1, GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8, GX2_AA_MODE1X);
        layerBuffer.surface.image = memalign(layerBuffer.surface.alignment, layerBuffer.surface.imageSize);
        layerContext              = (GX2ContextState *) memalign(GX2_CONTEXT_STATE_ALIGNMENT, sizeof(GX2ContextState));
        if (layerBuffer.surface.image == nullptr || layerContext == nullptr) {
            DEBUG_FUNCTION_LINE("No memory for the TV text layer");
            free(layerBuffer.surface.image);
            free(layerContext);
            layerBuffer.surface.image = nullptr;
            layerContext              = nullptr;
            layerDirty                = false; // texts are drawn directly then
            return;
        }
        GX2Invalidate(GX2_INVALIDATE_MODE_CPU, layerBuffer.surface.image, layerBuffer.surface.imageSize);
        GX2SetupContextStateEx(layerContext, GX2_TRUE);
        GX2SetContextState(layerContext);
        GX2SetColorBuffer(&layerBuffer, GX2_RENDER_TARGET_0);

        GX2InitTexture(&layerTexture, w, h, 1, 0, GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8, GX2_SURFACE_DIM_TEXTURE_2D, GX2_TILE_MODE_DEFAULT);
        layerTexture.surface.image     = layerBuffer.surface.image;
        layerTexture.surface.imageSize = layerBuffer.surface.imageSize;
        layerTexture.surface.mipmaps   = layerBuffer.surface.mipmaps;
        GX2InitSampler(&layerSampler, GX2_TEX_CLAMP_MODE_CLAMP, GX2_TEX_XY_FILTER_MODE_LINEAR);
    }

    GX2SetContextState(layerContext);
    GX2SetViewport(0.0f, 0.0f, layerBuffer.surface.width, layerBuffer.surface.height, 0.0f, 1.0f);
    GX2SetScissor(0, 0, layerBuffer.surface.width, layerBuffer.surface.height);
    GX2SetDepthOnlyControl(GX2_DISABLE, GX2_DISABLE, GX2_COMPARE_FUNC_ALWAYS);
    GX2SetColorControl(GX2_LOGIC_OP_COPY, 1, GX2_DISABLE, GX2_ENABLE);
    GX2SetBlendControl(GX2_RENDER_TARGET_0, GX2_BLEND_MODE_SRC_ALPHA, GX2_BLEND_MODE_INV_SRC_ALPHA, GX2_BLEND_COMBINE_MODE_ADD, GX2_ENABLE,
                       GX2_BLEND_MODE_ONE, GX2_BLEND_MODE_INV_SRC_ALPHA, GX2_BLEND_COMBINE_MODE_ADD);
    GX2SetCullOnlyControl(GX2_FRONT_FACE_CCW, GX2_DISABLE, GX2_ENABLE);

    background->draw(pVideo); // opaque, covers the whole layer
    titleText.draw(pVideo);
    metaText.draw(pVideo);
    synopsisText.draw(pVideo);
    creditText.draw(pVideo);
    pageText.draw(pVideo);

    GX2Invalidate((GX2InvalidateMode) (GX2_INVALIDATE_MODE_COLOR_BUFFER | GX2_INVALIDATE_MODE_TEXTURE), layerBuffer.surface.image, layerBuffer.surface.imageSize);
    layerDirty = false;
    layerValid = true;
}

void TvInfoFrame::drawStaticLayer(CVideo *pVideo) {
    Texture2DShader::instance()->setShaders();
    Texture2DShader::instance()->setAttributeBuffer(); // full screen quad
    Texture2DShader::instance()->setAngle(0.0f);
    Texture2DShader::instance()->setOffset(glm::vec3(0.0f));
    Texture2DShader::instance()->setScale(glm::vec3(1.0f, 1.0f, 1.0f));
    Texture2DShader::instance()->setColorIntensity(glm::vec4(1.0f));
    Texture2DShader::instance()->setBlurring(glm::vec3(0.0f));
    Texture2DShader::instance()->setTextureAndSampler(&layerTexture, &layerSampler);
    Texture2DShader::instance()->draw();
}

void TvInfoFrame::draw(CVideo *pVideo) {
    if (!isVisible()) {
        return;
    }
    video = pVideo;
    //! the background must not write depth: the icon (a 3D model) is drawn behind z = 0
    GX2SetDepthOnlyControl(GX2_DISABLE, GX2_DISABLE, GX2_COMPARE_FUNC_ALWAYS);
    if (layerValid) {
        drawStaticLayer(pVideo);
    } else {
        background->draw(pVideo);
        if (layerContext == nullptr && !layerDirty) {
            //! no layer (out of memory): the texts directly
            titleText.draw(pVideo);
            metaText.draw(pVideo);
            synopsisText.draw(pVideo);
            creditText.draw(pVideo);
            pageText.draw(pVideo);
        }
    }
    GX2SetDepthOnlyControl(GX2_ENABLE, GX2_ENABLE, GX2_COMPARE_FUNC_LEQUAL);
    //! the icon only stands in for a missing cover: never draw it over one (an empty icon
    //! tile was seen over a cover for a moment, after the grid moved to the TV)
    if (iconImage != nullptr && coverImage != nullptr) {
        iconShown = false;
        iconImage->setVisible(false);
    }
    GuiFrame::draw(pVideo); // cover / icon
}
