#include "GameIcon.h"
#include "Application.h"
#include "GameIconModel.h"
#include "resources/Resources.h"
#include "utils/logger.h"
#include "utils/utils.h"
#include <cmath>
#include <gui/video/CVideo.h>
#include <gui/video/shaders/Shader3D.h>
#include <gui/video/shaders/ShaderFractalColor.h>

static const float cfIconMirrorScale = 1.15f;
static const float cfIconMirrorAlpha = 0.45f;

GameIcon::GameIcon(GuiImageData *preloadImage)
    : GuiImage(preloadImage) {
    loadTheme();
    bSelected                        = false;
    bRenderStroke                    = true;
    bRenderReflection                = false;
    bIconLast                        = false;
    strokeFractalEnable              = 1;
    strokeBlurBorder                 = 0.0f;
    distanceFadeout                  = 0.0f;
    rotationX                        = 0.0f;
    reflectionAlpha                  = 0.4f;
    strokeWidth                      = 2.35f;
    colorIntensity                   = glm::vec4(1.0f);
    colorIntensityMirror             = colorIntensity;
    alphaFadeOutNorm                 = glm::vec4(0.0f);
    alphaFadeOutRefl                 = glm::vec4(-1.0f, 0.0f, 0.9f, 1.0f);
    selectionBlurOuterColorIntensity = glm::vec4(0.09411764f * 1.15f, 0.56862745f * 1.15f, 0.96862745098f * 1.15f, 1.0f);
    selectionBlurOuterSize           = 1.65f;
    selectionBlurOuterBorderSize     = 0.5f;
    selectionBlurInnerColorIntensity = glm::vec4(0.46666667f, 0.90588235f, 1.0f, 1.0f);
    selectionBlurInnerSize           = 1.45f;
    selectionBlurInnerBorderSize     = 0.95f;

    vtxCount = sizeof(cfGameIconPosVtxs) / (Shader3D::cuVertexAttrSize);

    //! texture and vertex coordinates
    posVtxs   = (float *) memalign(GX2_VERTEX_BUFFER_ALIGNMENT, sizeof(cfGameIconPosVtxs));
    texCoords = (float *) memalign(GX2_VERTEX_BUFFER_ALIGNMENT, sizeof(cfGameIconTexCoords));

    if (posVtxs) {
        memcpy((float *) posVtxs, cfGameIconPosVtxs, sizeof(cfGameIconPosVtxs));
        GX2Invalidate(GX2_INVALIDATE_MODE_CPU_ATTRIBUTE_BUFFER, (float *) posVtxs, sizeof(cfGameIconPosVtxs));
    }
    if (texCoords) {
        memcpy((float *) texCoords, cfGameIconTexCoords, sizeof(cfGameIconTexCoords));
        GX2Invalidate(GX2_INVALIDATE_MODE_CPU_ATTRIBUTE_BUFFER, (float *) texCoords, sizeof(cfGameIconTexCoords));
    }

    //! create vertexes for the mirror frame
    texCoordsMirror = (float *) memalign(GX2_VERTEX_BUFFER_ALIGNMENT, sizeof(cfGameIconTexCoords));

    if (texCoordsMirror) {
        for (uint32_t i = 0; i < vtxCount; i++) {
            texCoordsMirror[i * 2 + 0] = texCoords[i * 2 + 0] * cfIconMirrorScale - ((cfIconMirrorScale - 1.0f) - (cfIconMirrorScale - 1.0f) * 0.5f);
            texCoordsMirror[i * 2 + 1] = texCoords[i * 2 + 1] * cfIconMirrorScale - ((cfIconMirrorScale - 1.0f) - (cfIconMirrorScale - 1.0f) * 0.5f);
        }
        GX2Invalidate(GX2_INVALIDATE_MODE_CPU_ATTRIBUTE_BUFFER, texCoordsMirror, sizeof(cfGameIconTexCoords));
    }

    //! setup stroke of the icon
    strokePosVtxs = (float *) memalign(GX2_VERTEX_BUFFER_ALIGNMENT, sizeof(cfGameIconStrokeVtxs));
    if (strokePosVtxs) {
        memcpy(strokePosVtxs, cfGameIconStrokeVtxs, sizeof(cfGameIconStrokeVtxs));
        GX2Invalidate(GX2_INVALIDATE_MODE_CPU_ATTRIBUTE_BUFFER, strokePosVtxs, sizeof(cfGameIconStrokeVtxs));
    }
    strokeTexCoords = (float *) memalign(GX2_VERTEX_BUFFER_ALIGNMENT, cuGameIconStrokeVtxCount * Shader::cuTexCoordAttrSize);
    if (strokeTexCoords) {
        for (size_t i = 0, n = 0; i < cuGameIconStrokeVtxCount; n += 2, i += 3) {
            strokeTexCoords[n]     = (1.0f + strokePosVtxs[i]) * 0.5f;
            strokeTexCoords[n + 1] = 1.0f - (1.0f + strokePosVtxs[i + 1]) * 0.5f;
        }
        GX2Invalidate(GX2_INVALIDATE_MODE_CPU_ATTRIBUTE_BUFFER, strokeTexCoords, cuGameIconStrokeVtxCount * Shader::cuTexCoordAttrSize);
    }
    strokeColorVtxs = (uint8_t *) memalign(GX2_VERTEX_BUFFER_ALIGNMENT, cuGameIconStrokeVtxCount * Shader::cuColorAttrSize);
    if (strokeColorVtxs) {
        for (size_t i = 0; i < (cuGameIconStrokeVtxCount * Shader::cuColorAttrSize); i++)
            strokeColorVtxs[i] = 0xff;
        GX2Invalidate(GX2_INVALIDATE_MODE_CPU_ATTRIBUTE_BUFFER, strokeColorVtxs, cuGameIconStrokeVtxCount * Shader::cuColorAttrSize);
    }
}

GameIcon::~GameIcon() {
    //! remove image so it can not be drawn anymore from this point on
    imageData = nullptr;

    //! main image vertexes
    if (posVtxs) {
        free((void *) posVtxs);
        posVtxs = nullptr;
    }
    if (texCoords) {
        free((void *) texCoords);
        texCoords = nullptr;
    }
    //! mirror image vertexes
    if (texCoordsMirror) {
        free(texCoordsMirror);
        texCoordsMirror = nullptr;
    }
    //! stroke image vertexes
    if (strokePosVtxs) {
        free(strokePosVtxs);
        strokePosVtxs = nullptr;
    }
    if (strokeTexCoords) {
        free(strokeTexCoords);
        strokeTexCoords = nullptr;
    }
    if (strokeColorVtxs) {
        free(strokeColorVtxs);
        strokeColorVtxs = nullptr;
    }
}

bool GameIcon::checkRayIntersection(const glm::vec3 &rayOrigin, const glm::vec3 &rayDirFrac) {
    //! since we always face the camera we can just check the AABB intersection
    //! otherwise an OOB intersection would be required

    float currPosX   = getCenterX() * Application::instance()->getVideo()->getWidthScaleFactor() * 2.0f;
    float currPosY   = getCenterY() * Application::instance()->getVideo()->getHeightScaleFactor() * 2.0f;
    float currPosZ   = getDepth() * Application::instance()->getVideo()->getDepthScaleFactor() * 2.0f;
    float currScaleX = getScaleX() * (float) getWidth() * Application::instance()->getVideo()->getWidthScaleFactor();
    float currScaleY = getScaleY() * (float) getHeight() * Application::instance()->getVideo()->getHeightScaleFactor();
    float currScaleZ = getScaleZ() * (float) getWidth() * Application::instance()->getVideo()->getDepthScaleFactor();
    //! lb is the corner of AABB with minimal coordinates - left bottom, rt is maximal corner
    glm::vec3 lb(currPosX - currScaleX, currPosY - currScaleY, currPosZ - currScaleZ);
    glm::vec3 rt(currPosX + currScaleX, currPosY + currScaleY, currPosZ + currScaleZ);

    float t1 = (lb.x - rayOrigin.x) * rayDirFrac.x;
    float t2 = (rt.x - rayOrigin.x) * rayDirFrac.x;
    float t3 = (lb.y - rayOrigin.y) * rayDirFrac.y;
    float t4 = (rt.y - rayOrigin.y) * rayDirFrac.y;
    float t5 = (lb.z - rayOrigin.z) * rayDirFrac.z;
    float t6 = (rt.z - rayOrigin.z) * rayDirFrac.z;

    float tmin = std::max(std::max(std::min(t1, t2), std::min(t3, t4)), std::min(t5, t6));
    float tmax = std::min(std::min(std::max(t1, t2), std::max(t3, t4)), std::max(t5, t6));

    //! if tmax < 0, ray (line) is intersecting AABB, but whole AABB is behing us
    if (tmax < 0) {
        //t = tmax;
        return false;
    }

    //! if tmin > tmax, ray doesn't intersect AABB
    if (tmin > tmax) {
        //t = tmax;
        return false;
    }

    //t = tmin;
    return true;
}

namespace {
    //! Sizes in layout pixels (1280 x 720), like the Wii U Menu: a 148 px glass tile around a
    //! 126 px icon, the selected one grows by 1.2 and gets cyan corner brackets.
    //! A GameIcon of 128 px draws the default quad (+-1) 128 px wide; the icon model spans
    //! +-1.053, so it is scaled to 126 px.
    constexpr float cfIconScale     = 126.0f / 128.0f; // the flat icon below spans +-1
    constexpr float cfTileScale     = 176.0f / 128.0f; // tile.png: 176 px canvas
    constexpr float cfBracketsScale = 230.0f / 128.0f; // selectionBrackets.png, made for the grown tile
    constexpr float SELECTED_SCALE  = 1.24f;
    GuiImageData *tileData          = nullptr;
    GuiImageData *tileSelectedData  = nullptr;
    GuiImageData *bracketsData      = nullptr;
    GuiImageData *bandData          = nullptr;
    //! the GamePad's versions (tools/gen_menu_assets.py)
    GuiImageData *tileSmall = nullptr, *tileSelectedSmall = nullptr, *bandSmall = nullptr;

    //! The icon: flat, with the small rounded corners of the Wii U Menu (12 of 126 px) that
    //! fit the tile's inset. The original 3D model had much rounder corners (about 29 px).
    constexpr int CORNER_SEGMENTS = 10;
    constexpr int OUTLINE_POINTS  = 4 * (CORNER_SEGMENTS + 1);
    constexpr int ICON_VERTICES   = OUTLINE_POINTS * 3;
    float *iconPos                = nullptr;
    float *iconTex                = nullptr;

    void makeIconMesh() {
        constexpr float RADIUS = 12.0f / 63.0f;
        float outline[OUTLINE_POINTS][2];
        const float centers[4][2] = {{1.0f - RADIUS, 1.0f - RADIUS}, {-1.0f + RADIUS, 1.0f - RADIUS}, {-1.0f + RADIUS, -1.0f + RADIUS}, {1.0f - RADIUS, -1.0f + RADIUS}};
        int n                     = 0;
        for (int corner = 0; corner < 4; corner++) {
            for (int i = 0; i <= CORNER_SEGMENTS; i++) {
                float a       = (corner * 90.0f + 90.0f * i / CORNER_SEGMENTS) * 3.14159265f / 180.0f;
                outline[n][0] = centers[corner][0] + cosf(a) * RADIUS;
                outline[n][1] = centers[corner][1] + sinf(a) * RADIUS;
                n++;
            }
        }
        iconPos = (float *) memalign(GX2_VERTEX_BUFFER_ALIGNMENT, ICON_VERTICES * 3 * sizeof(float));
        iconTex = (float *) memalign(GX2_VERTEX_BUFFER_ALIGNMENT, ICON_VERTICES * 2 * sizeof(float));
        if (iconPos == nullptr || iconTex == nullptr) {
            return;
        }
        int v = 0;
        for (int i = 0; i < OUTLINE_POINTS; i++) {
            const float *points[3] = {nullptr, outline[i], outline[(i + 1) % OUTLINE_POINTS]};
            for (int k = 0; k < 3; k++) {
                float x = points[k] ? points[k][0] : 0.0f;
                float y = points[k] ? points[k][1] : 0.0f;
                //! like the default quad: (-1,-1) is the bottom left, texture v = 1
                iconPos[v * 3 + 0] = x;
                iconPos[v * 3 + 1] = y;
                iconPos[v * 3 + 2] = 0.0f;
                iconTex[v * 2 + 0] = (x + 1.0f) * 0.5f;
                iconTex[v * 2 + 1] = (1.0f - y) * 0.5f;
                v++;
            }
        }
        GX2Invalidate(GX2_INVALIDATE_MODE_CPU_ATTRIBUTE_BUFFER, iconPos, ICON_VERTICES * 3 * sizeof(float));
        GX2Invalidate(GX2_INVALIDATE_MODE_CPU_ATTRIBUTE_BUFFER, iconTex, ICON_VERTICES * 2 * sizeof(float));
    }

    void drawQuad(GuiImageData *data, const glm::mat4 &projectionMtx, const glm::mat4 &viewMtx, const glm::mat4 &view,
                  const glm::vec4 &color, const glm::vec4 &alphaFadeOut) {
        if (data == nullptr || data->getTexture() == nullptr) {
            return;
        }
        Shader3D::instance()->setShaders();
        Shader3D::instance()->setProjectionMtx(projectionMtx);
        Shader3D::instance()->setViewMtx(viewMtx);
        Shader3D::instance()->setTextureAndSampler(data->getTexture(), data->getSampler());
        Shader3D::instance()->setAlphaFadeOut(alphaFadeOut);
        Shader3D::instance()->setDistanceFadeOut(0.0f);
        Shader3D::instance()->setModelViewMtx(view);
        Shader3D::instance()->setColorIntensity(color);
        Shader3D::instance()->setAttributeBuffer(); // default quad
        Shader3D::instance()->draw(GX2_PRIMITIVE_MODE_QUADS, 4);
    }
} // namespace

void GameIcon::loadTheme() {
    //! render thread (GameIcons are created there); kept for the whole run
    if (tileData == nullptr) {
        tileData          = Resources::GetImageData("tile.png");
        tileSelectedData  = Resources::GetImageData("tileSelected.png");
        bracketsData      = Resources::GetImageData("selectionBrackets.png");
        bandData          = Resources::GetImageData("tileBand.png");
        tileSmall         = Resources::GetImageData("tile_drc.png");
        tileSelectedSmall = Resources::GetImageData("tileSelected_drc.png");
        bandSmall         = Resources::GetImageData("tileBand_drc.png");
        makeIconMesh();
    }
}

void GameIcon::draw(CVideo *pVideo, const glm::mat4 &projectionMtx, const glm::mat4 &viewMtx, const glm::mat4 &modelView) {
    if (imageData == nullptr) {
        return;
    }
    //! the selection grows and shrinks over a few frames
    float target = bSelected ? SELECTED_SCALE : 1.0f;
    selectScale += (target - selectScale) * 0.35f;
    if (fabsf(target - selectScale) < 0.002f) {
        selectScale = target;
    }

    float currPosX   = getCenterX() * pVideo->getWidthScaleFactor() * 2.0f;
    float currPosY   = getCenterY() * pVideo->getHeightScaleFactor() * 2.0f;
    float currPosZ   = getDepth() * pVideo->getDepthScaleFactor() * 2.0f;
    float currScaleX = getScaleX() * (float) getWidth() * pVideo->getWidthScaleFactor() * selectScale;
    float currScaleY = getScaleY() * (float) getHeight() * pVideo->getHeightScaleFactor() * selectScale;
    float currScaleZ = getScaleZ() * (float) getWidth() * pVideo->getDepthScaleFactor() * selectScale;

    glm::mat4 base     = glm::translate(modelView, glm::vec3(currPosX, currPosY, currPosZ));
    base               = glm::rotate(base, DegToRad(rotationX), glm::vec3(1.0f, 0.0f, 0.0f));
    glm::mat4 tileView = glm::scale(base, glm::vec3(currScaleX * cfTileScale, currScaleY * cfTileScale, 1.0f));
    glm::mat4 iconView = glm::scale(base, glm::vec3(currScaleX * cfIconScale, currScaleY * cfIconScale, currScaleZ * cfIconScale));

    colorIntensity[3] = getAlpha();
    //! the selected tile is cyan glass, not tinted by the folder
    glm::vec4 tint = (bSelected && !bTileOnly) ? glm::vec4(1.0f) : tileTint;
    glm::vec4 tileColor(tint.r, tint.g, tint.b, tint.a * getAlpha());

    const bool gamePad = pVideo->getPixelScale() < 1.0f;
    auto pick          = [gamePad](GuiImageData *big, GuiImageData *small) { return (gamePad && small != nullptr) ? small : big; };

    //! 1. the glass tile behind the icon, without depth writes so it never hides an icon
    GX2SetDepthOnlyControl(GX2_ENABLE, GX2_DISABLE, GX2_COMPARE_FUNC_LEQUAL);
    drawQuad((bSelected && !bTileOnly) ? pick(tileSelectedData, tileSelectedSmall) : pick(tileData, tileSmall), projectionMtx, viewMtx, tileView, tileColor, alphaFadeOutNorm);
    GX2SetDepthOnlyControl(GX2_ENABLE, GX2_ENABLE, GX2_COMPARE_FUNC_LEQUAL);

    //! 2. the icon
    if (!bTileOnly && iconPos != nullptr && iconTex != nullptr) {
        Shader3D::instance()->setShaders();
        Shader3D::instance()->setProjectionMtx(projectionMtx);
        Shader3D::instance()->setViewMtx(viewMtx);
        Shader3D::instance()->setTextureAndSampler(imageData->getTexture(), imageData->getSampler());
        Shader3D::instance()->setAlphaFadeOut(alphaFadeOutNorm);
        Shader3D::instance()->setDistanceFadeOut(distanceFadeout);
        Shader3D::instance()->setModelViewMtx(iconView);
        Shader3D::instance()->setColorIntensity(colorIntensity);
        Shader3D::instance()->setAttributeBuffer(ICON_VERTICES, iconPos, iconTex);
        Shader3D::instance()->draw(GX2_PRIMITIVE_MODE_TRIANGLES, ICON_VERTICES);
    }

    //! 3. selected: the cyan band at the bottom of the tile, over the icon ("Start" / "Open"
    //! is written on it by the grid), fading in while the tile grows
    if (selectScale > 1.01f && !bTileOnly) {
        float grown = (selectScale - 1.0f) / (SELECTED_SCALE - 1.0f);
        GX2SetDepthOnlyControl(GX2_DISABLE, GX2_DISABLE, GX2_COMPARE_FUNC_ALWAYS);
        drawQuad(pick(bandData, bandSmall), projectionMtx, viewMtx, tileView, glm::vec4(1.0f, 1.0f, 1.0f, getAlpha() * grown), alphaFadeOutNorm);
        GX2SetDepthOnlyControl(GX2_ENABLE, GX2_ENABLE, GX2_COMPARE_FUNC_LEQUAL);
    }
}
