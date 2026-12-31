#include "RawImage.h"
#include <glm/gtc/matrix_transform.hpp>
#include <gui/video/CVideo.h>
#include <gui/video/shaders/Shader3D.h>
#include <gui/video/shaders/Texture2DShader.h>
#include <gx2/mem.h>
#include <gx2/registers.h>
#include <malloc.h>

RawImage::RawImage(uint32_t w, uint32_t h, const uint16_t *rgb565, uint32_t spineWidth) : GuiElement() {
    width  = w;
    height = h;
    spine  = spineWidth < w ? spineWidth : 0;
    //! RGBA8 like GuiImageData (the RGB565 texture format came out with mixed up colors);
    //! the pixels are stored as RGB565 to keep files and memory small
    GX2InitTexture(&texture, w, h, 1, 0, GX2_SURFACE_FORMAT_UNORM_R8_G8_B8_A8, GX2_SURFACE_DIM_TEXTURE_2D, GX2_TILE_MODE_LINEAR_ALIGNED);
    if (texture.surface.imageSize == 0) {
        return;
    }
    texture.surface.image = memalign(texture.surface.alignment, texture.surface.imageSize);
    if (texture.surface.image == nullptr) {
        return;
    }
    //! one table lookup a pixel (a cover box is 365 000 pixels: the shifts took ~18 ms a frame)
    static uint32_t *lut = nullptr;
    if (lut == nullptr) {
        lut = (uint32_t *) malloc(65536 * sizeof(uint32_t));
        if (lut != nullptr) {
            for (uint32_t c = 0; c < 65536; c++) {
                uint32_t r = (c >> 11) & 0x1F, g = (c >> 5) & 0x3F, b = c & 0x1F;
                lut[c] = (((r << 3) | (r >> 2)) << 24) | (((g << 2) | (g >> 4)) << 16) | (((b << 3) | (b >> 2)) << 8) | 0xFF;
            }
        }
    }
    if (lut == nullptr) {
        free(texture.surface.image);
        texture.surface.image = nullptr;
        return;
    }
    auto *dst = (uint32_t *) texture.surface.image;
    for (uint32_t y = 0; y < h; y++) {
        uint32_t *row       = dst + y * texture.surface.pitch;
        const uint16_t *src = rgb565 + y * w;
        for (uint32_t x = 0; x < w; x++) {
            row[x] = lut[src[x]];
        }
    }
    GX2Invalidate(GX2_INVALIDATE_MODE_CPU_TEXTURE, texture.surface.image, texture.surface.imageSize);
    GX2InitSampler(&sampler, GX2_TEX_CLAMP_MODE_CLAMP, GX2_TEX_XY_FILTER_MODE_LINEAR);
}

RawImage::~RawImage() {
    if (texture.surface.image != nullptr) {
        free(texture.surface.image);
        texture.surface.image = nullptr;
    }
}

namespace {
    //! the spine's share of a box picture: 60 px next to a 480 px front
    constexpr float SPINE_U = 60.0f / 540.0f;
    //! the quad's corners like Shader3D's default quad, and the parts of the picture
    float *quadPos    = nullptr;
    float *frontUv    = nullptr;
    float *spineUv    = nullptr;
    float *edgeUv     = nullptr;
    RawImage *plastic = nullptr; // the opening side of a Wii U case: blue plastic, a groove

    float *gpuArray(std::initializer_list<float> values) {
        auto *array = (float *) memalign(GX2_VERTEX_BUFFER_ALIGNMENT, values.size() * sizeof(float));
        if (array != nullptr) {
            std::copy(values.begin(), values.end(), array);
            GX2Invalidate(GX2_INVALIDATE_MODE_CPU_ATTRIBUTE_BUFFER, array, values.size() * sizeof(float));
        }
        return array;
    }

    //! u from u0 to u1, v like the default quad (1 at the bottom)
    float *uvRange(float u0, float u1) {
        return gpuArray({u0, 1.0f, u1, 1.0f, u1, 0.0f, u0, 0.0f});
    }

    bool boxBuffers() {
        if (quadPos == nullptr) {
            quadPos = gpuArray({-1.0f, -1.0f, 0.0f, 1.0f, -1.0f, 0.0f, 1.0f, 1.0f, 0.0f, -1.0f, 1.0f, 0.0f});
            frontUv = uvRange(SPINE_U, 1.0f);
            spineUv = uvRange(0.0f, SPINE_U);
            edgeUv  = uvRange(0.0f, 1.0f); // the pages side: the whole plastic picture
        }
        if (plastic == nullptr) {
            //! across the depth (u: front -> back): rim, side, a groove in the middle, side, rim
            constexpr int W = 16, H = 4;
            static const uint8_t shades[W] = {235, 205, 200, 196, 192, 150, 110, 150, 192, 196, 200, 205, 210, 214, 205, 170};
            uint16_t pixels[W * H];
            for (int x = 0; x < W; x++) {
                float f = shades[x] / 255.0f;
                int r = (int) (40 * f), g = (int) (165 * f), b = (int) (225 * f); // Wii U case blue
                uint16_t rgb = (uint16_t) (((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
                for (int y = 0; y < H; y++) {
                    pixels[y * W + x] = rgb;
                }
            }
            plastic = new RawImage(W, H, pixels, 0);
        }
        return quadPos != nullptr && frontUv != nullptr && spineUv != nullptr && edgeUv != nullptr;
    }
} // namespace

void RawImage::drawBox(const GX2Texture *texture, const GX2Sampler *sampler, float halfW, float halfH, const glm::mat4 &world,
                       const glm::mat4 &projection, const glm::mat4 &view, const glm::vec3 &camera, const glm::vec4 &color, bool mirrored,
                       float floorY) {
    if (texture == nullptr || !boxBuffers()) {
        return;
    }
    float halfD = halfW * 0.125f; // a Wii U case: 17 mm deep, 135 mm wide
    glm::mat4 mirror(1.0f);
    if (mirrored) {
        mirror = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, floorY, 0.0f));
        mirror = glm::scale(mirror, glm::vec3(1.0f, -1.0f, 1.0f));
        mirror = glm::translate(mirror, glm::vec3(0.0f, -floorY, 0.0f));
    }
    struct Face {
        glm::vec3 center, normal;
        float angle, halfWidth;
        const float *uv;
        float shade;
    };
    const Face faces[] = {
            {{0.0f, 0.0f, halfD}, {0.0f, 0.0f, 1.0f}, 0.0f, halfW, frontUv, 1.0f},
            {{-halfW, 0.0f, 0.0f}, {-1.0f, 0.0f, 0.0f}, -90.0f, halfD, spineUv, 0.82f},
            {{halfW, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, 90.0f, halfD, edgeUv, 1.0f},
    };
    GX2SetDepthOnlyControl(GX2_DISABLE, GX2_DISABLE, GX2_COMPARE_FUNC_ALWAYS);
    Shader3D::instance()->setShaders();
    Shader3D::instance()->setProjectionMtx(projection);
    Shader3D::instance()->setViewMtx(glm::mat4(1.0f));
    Shader3D::instance()->setTextureAndSampler(texture, sampler);
    Shader3D::instance()->setAlphaFadeOut(glm::vec4(0.0f));
    Shader3D::instance()->setDistanceFadeOut(0.0f);
    //! the sides first: they never overlap the front of the same box
    for (int i = 2; i >= 0; i--) {
        const Face &f = faces[i];
        glm::vec3 c   = glm::vec3(world * glm::vec4(f.center, 1.0f));
        glm::vec3 n   = glm::mat3(world) * f.normal;
        if (glm::dot(n, camera - c) <= 0.0f) {
            continue; // turned away
        }
        glm::mat4 model = glm::translate(world, f.center);
        model           = glm::rotate(model, f.angle * 3.14159265f / 180.0f, glm::vec3(0.0f, 1.0f, 0.0f));
        model           = glm::scale(model, glm::vec3(f.halfWidth, halfH, 1.0f));
        //! the pages side shows the case's plastic, not the picture stretched thin
        if (i == 2 && plastic != nullptr && plastic->isValid()) {
            Shader3D::instance()->setTextureAndSampler(plastic->getTexture(), plastic->getSampler());
        } else {
            Shader3D::instance()->setTextureAndSampler(texture, sampler);
        }
        Shader3D::instance()->setModelViewMtx(view * mirror * model);
        Shader3D::instance()->setColorIntensity(glm::vec4(color.r * f.shade, color.g * f.shade, color.b * f.shade, color.a));
        Shader3D::instance()->setAttributeBuffer(4, quadPos, f.uv);
        Shader3D::instance()->draw(GX2_PRIMITIVE_MODE_QUADS, 4);
    }
    GX2SetDepthOnlyControl(GX2_ENABLE, GX2_ENABLE, GX2_COMPARE_FUNC_LEQUAL);
}

void RawImage::draw(CVideo *pVideo) {
    if (!isVisible() || !isValid()) {
        return;
    }
    if (spine != 0) {
        //! a box, where the flat picture would be, turned a little to show its spine
        constexpr float CAMERA_Z = 2.4142f; // the screen is 2 high at z = 0 (45 degrees)
        float aspect             = 16.0f / 9.0f;
        float x                  = getCenterX() * pVideo->getWidthScaleFactor() * 2.0f * aspect;
        float y                  = getCenterY() * pVideo->getHeightScaleFactor() * 2.0f;
        float halfH              = getScaleY() * getHeight() * pVideo->getHeightScaleFactor();
        float halfW              = halfH * getFrontWidth() / (float) getHeight();
        glm::mat4 projection     = glm::perspective(45.0f * 3.14159265f / 180.0f, aspect, 0.1f, 100.0f);
        glm::mat4 view           = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, -CAMERA_Z));
        glm::mat4 world          = glm::translate(glm::mat4(1.0f), glm::vec3(x, y, 0.0f));
        world                    = glm::rotate(world, 24.0f * 3.14159265f / 180.0f, glm::vec3(0.0f, 1.0f, 0.0f));
        drawBox(&texture, &sampler, halfW, halfH, world, projection, view, glm::vec3(0.0f, 0.0f, CAMERA_Z), glm::vec4(1.0f, 1.0f, 1.0f, getAlpha()));
        return;
    }
    glm::vec3 offset(getCenterX() * pVideo->getWidthScaleFactor() * 2.0f, getCenterY() * pVideo->getHeightScaleFactor() * 2.0f,
                     getDepth() * pVideo->getDepthScaleFactor() * 2.0f);
    glm::vec3 scale(getScaleX() * getWidth() * pVideo->getWidthScaleFactor(), getScaleY() * getHeight() * pVideo->getHeightScaleFactor(), getScaleZ());
    glm::vec4 color(1.0f, 1.0f, 1.0f, getAlpha());

    Texture2DShader::instance()->setShaders();
    Texture2DShader::instance()->setAttributeBuffer(); // default quad
    Texture2DShader::instance()->setAngle(0.0f);
    Texture2DShader::instance()->setOffset(offset);
    Texture2DShader::instance()->setScale(scale);
    Texture2DShader::instance()->setColorIntensity(color);
    Texture2DShader::instance()->setBlurring(glm::vec3(0.0f));
    Texture2DShader::instance()->setTextureAndSampler(&texture, &sampler);
    Texture2DShader::instance()->draw(GX2_PRIMITIVE_MODE_QUADS, 4);
}
