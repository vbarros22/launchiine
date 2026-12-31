#pragma once

#include "gui/RawImage.h"
#include <cstdint>
#include <functional>
#include <gui/GuiFrame.h>
#include <gui/GuiImage.h>
#include <gui/GuiImageData.h>
#include <gui/GuiText.h>
#include <list>
#include <map>
#include <string>
#include <vector>

/**
 * TV view as a carousel: the covers of the titles in the order of the grid, the selected one
 * big in the middle, the others turned to the sides in 3D with a reflection on the floor.
 * Below the middle cover its name and the publisher / year line. Follows the selection of the
 * grid on the GamePad; the description is one button away (the info view, see MainWindow).
 * Titles without a cover show their icon.
 */
class TvCarouselFrame : public GuiFrame {
public:
    struct Item {
        std::string name;
        std::string gameDbId; // empty: no GameTDB data, the icon is shown
        GuiImageData *icon   = nullptr;
        bool folder          = false; // without a cover of its own: a box in its color
        uint32_t folderColor = 0;     // 0xRRGGBB
    };

    //! resolver: a title or folder id -> what to show; called on the render thread
    TvCarouselFrame(int32_t w, int32_t h, std::function<Item(uint64_t)> resolver);
    ~TvCarouselFrame() override;

    //! render thread: the titles in grid order and the selected one (cheap when unchanged)
    void show(const std::vector<uint64_t> &order, uint32_t orderVersion, uint64_t selected);

    //! the cover style changed (flat / 3D): load the covers again
    void reloadCovers();

    //! a better cover arrived for this key (shared textures: once for both carousels)
    static void dropCover(const std::string &gameDbId);

    void process() override;
    void draw(CVideo *pVideo) override;

private:
    struct Cover {
        RawImage *image = nullptr;
        bool none       = false; // GameTDB has none: the icon is shown
    };

    Cover *coverFor(const std::string &gameDbId, bool &budget);
    //! a small box picture in a folder's color (spine darker), its icon is drawn on the front
    RawImage *folderBox(uint32_t rgb);
    static std::map<uint32_t, RawImage *> folderBoxes;
    void updateTexts();
    void drawItem(CVideo *pVideo, uint64_t id, float offset, const glm::mat4 &projection, const glm::mat4 &view, bool reflection);

    std::function<Item(uint64_t)> resolver;

    GuiImageData *backgroundData = nullptr;
    GuiImage *background         = nullptr;
    GuiText titleText;
    GuiText metaText;

    std::vector<uint64_t> order;
    uint32_t orderVersion = 0xFFFFFFFF;
    uint64_t selected     = 0;
    int32_t selectedIndex = 0;
    float position        = 0.0f; // the index in the middle, moves smoothly to selectedIndex
    bool positionSet      = false;

    std::map<uint64_t, Item> items; // resolved items of the visible range
    //! shared by the carousels on the TV and the GamePad: the same textures once
    static std::map<std::string, Cover> covers;
    static std::list<std::string> coverAge; // least recently used first
    static int32_t instances;
    std::string shownTitle;
    uint64_t textFor         = 0;
    uint32_t textVersion     = 0;
    uint32_t coverGeneration = 0;
};
