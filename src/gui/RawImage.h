#pragma once

#include <glm/glm.hpp>
#include <gui/GuiElement.h>
#include <gx2/sampler.h>
#include <gx2/texture.h>

/**
 * Image made directly from RGB565 pixels (expanded to an RGBA8 texture), no image decoding
 * on the render thread (GuiImageData converts every pixel through libgd, which stalls the
 * menu for large pictures like covers). Create, draw and delete on the render thread; delete
 * through AsyncExecutor::pushForDelete so the GPU is done with the texture.
 */
class RawImage : public GuiElement {
public:
    //! spine: a 3D cover box, the left this many pixels are the spine, the rest the front
    //! (drawn as a box turned a little to show its spine); 0: a flat picture
    RawImage(uint32_t width, uint32_t height, const uint16_t *rgb565, uint32_t spine = 0);
    ~RawImage() override;

    bool isValid() const {
        return texture.surface.image != nullptr;
    }

    void draw(CVideo *pVideo) override;

    uint32_t getSpine() const {
        return spine;
    }

    //! the width of the front (without the spine)
    float getFrontWidth() const {
        return (float) (width - spine);
    }

    //! Draws a cover box (texture: spine | front, the spine 1/9 of the width) in 3D: its
    //! front halfW x halfH, as deep as the spine is wide. world: where the box stands and how
    //! it is turned (its middle at the origin). Only the faces turned to the camera are drawn.
    //! mirrored: its reflection on the floor at floorY. Depth test off: draw far boxes first.
    static void drawBox(const GX2Texture *texture, const GX2Sampler *sampler, float halfW, float halfH, const glm::mat4 &world,
                        const glm::mat4 &projection, const glm::mat4 &view, const glm::vec3 &camera, const glm::vec4 &color,
                        bool mirrored = false, float floorY = 0.0f);

    //! for drawing it in 3D (TvCarouselFrame)
    const GX2Texture *getTexture() const {
        return &texture;
    }

    const GX2Sampler *getSampler() const {
        return &sampler;
    }

private:
    GX2Texture texture{};
    GX2Sampler sampler{};
    uint32_t spine = 0;
};
