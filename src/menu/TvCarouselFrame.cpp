#include "TvCarouselFrame.h"
#include "game/GameDb.h"
#include "game/Lang.h"
#include "game/Theme.h"
#include "resources/Resources.h"
#include "utils/AsyncExecutor.h"
#include "utils/logger.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include <gui/video/CVideo.h>
#include <gui/video/shaders/Shader3D.h>
#include <gx2/registers.h>
#include <set>

namespace {
    //! world units: the screen is 2 high (camera at CAMERA_Z, 45 degrees), 3.56 wide
    constexpr float CAMERA_Z     = 2.4142f; // 1 / tan(22.5 degrees)
    constexpr float COVER_H      = 0.50f;   // half the height of the middle cover
    constexpr float COVER_ASPECT = 135.0f / 190.0f;
    constexpr float CENTER_Y     = 0.16f;  // the middle cover a little above the middle
    constexpr float FIRST_X      = 0.78f;  // the covers next to the middle one
    constexpr float NEXT_X       = 0.34f;  // the ones after them, closer together
    constexpr float SIDE_Z       = -0.55f; // the sides further back
    constexpr float SIDE_ANGLE   = 62.0f;  // turned towards the middle
    constexpr int32_t VISIBLE    = 6;      // covers on each side
    constexpr size_t TEXTURES    = 2 * VISIBLE + 5;
    constexpr float FOLLOW       = 0.22f; // share of the way to the selection per frame

    float rad(float degrees) {
        return degrees * 3.14159265f / 180.0f;
    }
} // namespace

std::map<std::string, TvCarouselFrame::Cover> TvCarouselFrame::covers;
std::list<std::string> TvCarouselFrame::coverAge;
std::map<uint32_t, RawImage *> TvCarouselFrame::folderBoxes;
int32_t TvCarouselFrame::instances = 0;

TvCarouselFrame::TvCarouselFrame(int32_t w, int32_t h, std::function<Item(uint64_t)> r)
    : GuiFrame(w, h),
      resolver(std::move(r)),
      titleText((char *) nullptr, 42, Theme::textStrong()),
      metaText((char *) nullptr, 26, Theme::textMuted()) {
    instances++;
    backgroundData = Resources::GetImageData("background.png");
    background     = new GuiImage(backgroundData);
    background->setScaleX((float) w / background->getWidth());
    background->setScaleY((float) h / background->getHeight());
    background->setParent(this);

    for (GuiText *text : {&titleText, &metaText}) {
        text->setAlignment(ALIGN_CENTER | ALIGN_BOTTOM);
        text->setMaxWidth(w - 160, GuiText::DOTTED);
        text->setParent(this);
    }
    titleText.setPosition(0, 92);
    metaText.setPosition(0, 50);
}

TvCarouselFrame::~TvCarouselFrame() {
    delete background;
    Resources::RemoveImageData(backgroundData);
    if (--instances > 0) {
        return; // the other carousel still uses the textures
    }
    for (auto &box : folderBoxes) {
        if (box.second != nullptr) {
            AsyncExecutor::pushForDelete(box.second);
        }
    }
    folderBoxes.clear();
    for (auto &cover : covers) {
        if (cover.second.image != nullptr) {
            AsyncExecutor::pushForDelete(cover.second.image);
        }
    }
    covers.clear();
    coverAge.clear();
}

void TvCarouselFrame::show(const std::vector<uint64_t> &newOrder, uint32_t version, uint64_t newSelected) {
    if (version != orderVersion) {
        orderVersion = version;
        order.clear();
        for (uint64_t id : newOrder) {
            if (id != 0) { // gaps of the grid (folders, search results)
                order.push_back(id);
            }
        }
        items.clear(); // names and icons may have changed with the order
    }
    selected   = newSelected;
    auto it    = std::find(order.begin(), order.end(), selected);
    int32_t ix = it == order.end() ? 0 : (int32_t) (it - order.begin());
    if (!positionSet || std::fabs(position - (float) ix) > VISIBLE * 2) {
        position    = (float) ix; // far away (another page, a folder): jump there
        positionSet = true;
    }
    selectedIndex = ix;
}

//! budget: true when this call may make a new texture (it becomes false when it did)
TvCarouselFrame::Cover *TvCarouselFrame::coverFor(const std::string &gameDbId, bool &budget) {
    if (gameDbId.empty()) {
        return nullptr;
    }
    auto it = covers.find(gameDbId);
    if (it != covers.end()) {
        coverAge.remove(gameDbId);
        coverAge.push_back(gameDbId);
        return &it->second;
    }
    //! one new texture per frame: copying a cover takes a few milliseconds
    if (!budget) {
        return nullptr;
    }
    std::shared_ptr<const GameDb::Cover> data;
    auto state = GameDb::getCover(gameDbId, data);
    if (state == GameDb::CoverState::Pending) {
        budget = false; // only the nearest missing cover is asked for (one request at a time)
        return nullptr;
    }
    Cover cover;
    if (state == GameDb::CoverState::Ready && data != nullptr) {
        budget      = false;
        cover.image = new RawImage(data->width, data->height, data->pixels.data(), data->spine);
        if (!cover.image->isValid()) {
            delete cover.image;
            cover.image = nullptr;
            cover.none  = true;
        }
    } else {
        cover.none = true;
    }
    covers[gameDbId] = cover;
    coverAge.push_back(gameDbId);
    while (coverAge.size() > TEXTURES) {
        auto old = covers.find(coverAge.front());
        if (old != covers.end()) {
            if (old->second.image != nullptr) {
                AsyncExecutor::pushForDelete(old->second.image);
            }
            covers.erase(old);
        }
        coverAge.pop_front();
    }
    return &covers[gameDbId];
}

RawImage *TvCarouselFrame::folderBox(uint32_t rgb) {
    auto it = folderBoxes.find(rgb);
    if (it != folderBoxes.end()) {
        return it->second;
    }
    //! 9 x 16: 1 column of spine (1/9 of the width, like a cover box), 8 of front, lighter at the top
    constexpr int W = 9, H = 16;
    uint16_t pixels[W * H];
    int r0 = (rgb >> 16) & 0xFF, g0 = (rgb >> 8) & 0xFF, b0 = rgb & 0xFF;
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            float f = (x == 0 ? 0.70f : 1.0f) * (1.08f - 0.22f * y / (H - 1));
            int r = std::min(255, (int) (r0 * f)), g = std::min(255, (int) (g0 * f)), b = std::min(255, (int) (b0 * f));
            pixels[y * W + x] = (uint16_t) (((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
        }
    }
    auto *image = new RawImage(W, H, pixels, 1);
    if (!image->isValid()) {
        delete image;
        image = nullptr;
    }
    folderBoxes[rgb] = image;
    return image;
}

void TvCarouselFrame::dropCover(const std::string &gameDbId) {
    auto it = covers.find(gameDbId);
    if (it != covers.end()) {
        if (it->second.image != nullptr) {
            AsyncExecutor::pushForDelete(it->second.image);
        }
        covers.erase(it);
        coverAge.remove(gameDbId);
    }
}

void TvCarouselFrame::reloadCovers() {
    for (auto &cover : covers) {
        if (cover.second.image != nullptr) {
            AsyncExecutor::pushForDelete(cover.second.image);
        }
    }
    covers.clear();
    coverAge.clear();
}

void TvCarouselFrame::updateTexts() {
    uint32_t generation = GameDb::generation();
    if (textFor == selected && textVersion == generation) {
        return;
    }
    textFor     = selected;
    textVersion = generation;
    Item item   = resolver(selected);
    GameDb::Info info;
    bool hasInfo      = !item.gameDbId.empty() && GameDb::get(item.gameDbId, info);
    std::string title = hasInfo && !info.title.empty() ? info.title : item.name;
    std::string meta;
    if (hasInfo) {
        for (const std::string &part : {info.publisher.empty() ? info.developer : info.publisher, info.year, info.genre}) {
            if (!part.empty()) {
                meta += (meta.empty() ? "" : "  ·  ") + part;
            }
        }
    }
    titleText.setText(title.c_str());
    metaText.setText(meta.c_str());
}

void TvCarouselFrame::process() {
    //! a cover that just arrived: ask again
    uint32_t generation = GameDb::generation();
    if (generation != coverGeneration) {
        coverGeneration = generation;
        for (auto it = covers.begin(); it != covers.end();) {
            if (it->second.image == nullptr) {
                coverAge.remove(it->first);
                it = covers.erase(it);
            } else {
                ++it;
            }
        }
    }
    float target = (float) selectedIndex;
    position += (target - position) * FOLLOW;
    if (std::fabs(target - position) < 0.002f) {
        position = target;
    }
    updateTexts();
    GuiFrame::process();
}

void TvCarouselFrame::drawItem(CVideo *pVideo, uint64_t id, float offset, const glm::mat4 &projection, const glm::mat4 &view, bool reflection) {
    auto found = items.find(id);
    if (found == items.end()) {
        found = items.emplace(id, resolver(id)).first;
    }
    const Item &item  = found->second;
    bool noNewTexture = false; // made before drawing, see draw()
    Cover *cover      = coverFor(item.gameDbId, noNewTexture);

    const GX2Texture *texture = nullptr;
    const GX2Sampler *sampler = nullptr;
    float halfW = COVER_H * COVER_ASPECT, halfH = COVER_H;
    if (cover != nullptr && cover->image != nullptr) {
        texture = cover->image->getTexture();
        sampler = cover->image->getSampler();
    } else if (item.folder && folderBox(item.folderColor) != nullptr) {
        //! a folder without a cover: a box in its color with its icon on the front
        RawImage *box = folderBox(item.folderColor);
        texture       = box->getTexture();
        sampler       = box->getSampler();
    } else if (item.icon != nullptr && item.icon->getTexture() != nullptr) {
        //! no cover: the icon, square, standing on the same floor
        texture = item.icon->getTexture();
        sampler = item.icon->getSampler();
        halfH   = halfW;
    } else {
        //! once per title: why it shows nothing (no cover yet, no icon)
        static std::set<uint64_t> told;
        if (!reflection && told.insert(id).second) {
            DEBUG_FUNCTION_LINE("Carousel: nothing to show for %016llX \"%s\" (key \"%s\", cover %s, icon %p)", id, item.name.c_str(), item.gameDbId.c_str(),
                                cover == nullptr ? "not loaded" : "none", item.icon);
        }
        return;
    }

    float a = std::fabs(offset);
    float s = offset < 0 ? -1.0f : 1.0f;
    float x, z, angle;
    if (a < 1.0f) {
        x     = offset * FIRST_X;
        z     = a * SIDE_Z;
        angle = -offset * SIDE_ANGLE;
    } else {
        x     = s * (FIRST_X + (a - 1.0f) * NEXT_X);
        z     = SIDE_Z;
        angle = -s * SIDE_ANGLE;
    }
    float fade  = a <= VISIBLE - 1 ? 1.0f : std::max(0.0f, VISIBLE - a); // the outermost fades in
    float floor = CENTER_Y - COVER_H;                                    // every item stands on it

    bool folderBoxShown = !(cover != nullptr && cover->image != nullptr) && item.folder && folderBox(item.folderColor) != nullptr;
    if (folderBoxShown || (cover != nullptr && cover->image != nullptr && cover->image->getSpine() != 0)) {
        //! a 3D box: its front as high as a flat cover, the spine or the pages to the side
        halfW           = folderBoxShown ? COVER_H * COVER_ASPECT : COVER_H * cover->image->getFrontWidth() / (float) cover->image->getHeight();
        glm::mat4 world = glm::translate(glm::mat4(1.0f), glm::vec3(x, floor + halfH, z));
        world           = glm::rotate(world, rad(angle), glm::vec3(0.0f, 1.0f, 0.0f));
        glm::vec4 color(1.0f, 1.0f, 1.0f, fade);
        if (reflection) {
            color = glm::vec4(1.0f, 1.0f, 1.0f, 0.22f * fade);
        } else if (a > 0.5f) {
            color = glm::vec4(0.78f, 0.78f, 0.78f, fade);
        }
        RawImage::drawBox(texture, sampler, halfW, halfH, world, projection, view, glm::vec3(0.0f, 0.0f, CAMERA_Z), color, reflection, floor);
        if (folderBoxShown && item.icon != nullptr && item.icon->getTexture() != nullptr) {
            //! the folder's icon on the front of its box (when the front faces the camera)
            glm::vec3 front = glm::vec3(world * glm::vec4(0.0f, 0.0f, halfW * 0.125f, 1.0f));
            glm::vec3 n     = glm::mat3(world) * glm::vec3(0.0f, 0.0f, 1.0f);
            if (glm::dot(n, glm::vec3(0.0f, 0.0f, CAMERA_Z) - front) > 0.0f) {
                glm::mat4 model = glm::translate(world, glm::vec3(0.0f, 0.0f, halfW * 0.125f + 0.002f));
                model           = glm::scale(model, glm::vec3(halfW * 0.8f, halfW * 0.8f, 1.0f));
                glm::mat4 mirror(1.0f);
                if (reflection) {
                    mirror = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, floor, 0.0f));
                    mirror = glm::scale(mirror, glm::vec3(1.0f, -1.0f, 1.0f));
                    mirror = glm::translate(mirror, glm::vec3(0.0f, -floor, 0.0f));
                }
                Shader3D::instance()->setShaders();
                Shader3D::instance()->setProjectionMtx(projection);
                Shader3D::instance()->setViewMtx(glm::mat4(1.0f));
                Shader3D::instance()->setTextureAndSampler(item.icon->getTexture(), item.icon->getSampler());
                Shader3D::instance()->setAlphaFadeOut(glm::vec4(0.0f));
                Shader3D::instance()->setDistanceFadeOut(0.0f);
                Shader3D::instance()->setModelViewMtx(view * mirror * model);
                Shader3D::instance()->setColorIntensity(color);
                Shader3D::instance()->setAttributeBuffer();
                GX2SetDepthOnlyControl(GX2_DISABLE, GX2_DISABLE, GX2_COMPARE_FUNC_ALWAYS);
                Shader3D::instance()->draw(GX2_PRIMITIVE_MODE_QUADS, 4);
                GX2SetDepthOnlyControl(GX2_ENABLE, GX2_ENABLE, GX2_COMPARE_FUNC_LEQUAL);
            }
        }
        return;
    }

    glm::mat4 model = glm::translate(view, glm::vec3(x, floor + halfH, z));
    model           = glm::rotate(model, rad(angle), glm::vec3(0.0f, 1.0f, 0.0f));
    glm::vec4 color(1.0f, 1.0f, 1.0f, fade);
    if (reflection) {
        //! mirrored under the floor, faint
        model = glm::translate(model, glm::vec3(0.0f, -2.0f * halfH, 0.0f));
        model = glm::scale(model, glm::vec3(halfW, -halfH, 1.0f));
        color = glm::vec4(1.0f, 1.0f, 1.0f, 0.22f * fade);
    } else {
        model = glm::scale(model, glm::vec3(halfW, halfH, 1.0f));
        if (a > 0.5f) {
            color = glm::vec4(0.78f, 0.78f, 0.78f, fade); // the sides a little darker
        }
    }

    Shader3D::instance()->setShaders();
    Shader3D::instance()->setProjectionMtx(projection);
    Shader3D::instance()->setViewMtx(glm::mat4(1.0f));
    Shader3D::instance()->setTextureAndSampler(texture, sampler);
    Shader3D::instance()->setAlphaFadeOut(glm::vec4(0.0f));
    Shader3D::instance()->setDistanceFadeOut(0.0f);
    Shader3D::instance()->setModelViewMtx(model);
    Shader3D::instance()->setColorIntensity(color);
    Shader3D::instance()->setAttributeBuffer(); // default quad
    Shader3D::instance()->draw(GX2_PRIMITIVE_MODE_QUADS, 4);
}

void TvCarouselFrame::draw(CVideo *pVideo) {
    if (!isVisible()) {
        return;
    }
    background->draw(pVideo);

    if (!order.empty()) {
        float aspect         = (float) getWidth() / (float) std::max(1.0f, getHeight());
        glm::mat4 projection = glm::perspective(rad(45.0f), aspect, 0.1f, 100.0f);
        glm::mat4 view       = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, -CAMERA_Z));

        //! far ones first, the middle one last (no depth test: the order does it)
        int32_t center = (int32_t) std::lround(position);
        std::vector<std::pair<float, uint64_t>> visible;
        for (int32_t i = center - VISIBLE; i <= center + VISIBLE; i++) {
            if (i >= 0 && i < (int32_t) order.size()) {
                visible.emplace_back((float) i - position, order[i]);
            }
        }
        //! resolved again every frame: an icon that arrived later (or was replaced when the
        //! icons were reloaded) is shown, never an old pointer
        items.clear();
        //! at most one new texture per frame, the middle one first
        std::sort(visible.begin(), visible.end(), [](const auto &l, const auto &r) { return std::fabs(l.first) < std::fabs(r.first); });
        bool budget = true;
        for (auto &v : visible) {
            auto found = items.find(v.second);
            if (found == items.end()) {
                found = items.emplace(v.second, resolver(v.second)).first;
            }
            coverFor(found->second.gameDbId, budget);
        }
        std::reverse(visible.begin(), visible.end());

        GX2SetDepthOnlyControl(GX2_DISABLE, GX2_DISABLE, GX2_COMPARE_FUNC_ALWAYS);
        for (bool reflection : {true, false}) {
            for (auto &v : visible) {
                drawItem(pVideo, v.second, v.first, projection, view, reflection);
            }
        }
        GX2SetDepthOnlyControl(GX2_ENABLE, GX2_ENABLE, GX2_COMPARE_FUNC_LEQUAL);
    }

    titleText.draw(pVideo);
    metaText.draw(pVideo);
}
