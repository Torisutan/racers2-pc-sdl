#ifndef LR2_MODERNSCENE_H
#define LR2_MODERNSCENE_H

// What the modern renderers find out about a scene before they draw it, the same for every way to reach the graphics card: where it shows a world, the
// light of its sky, what its surfaces are made of, its shadows and its weather. Port only.
#include "MaterialRules.h"
#include "SceneObjects.h"
#include "ShaderRenderer.h"
#include "SkyLight.h"
#include "SunShadows.h"

float ToLight(float seen);              // a light of the game as a part of what is white, linear

struct cModernScene : cShaderRenderer {
protected:
    enum { MAX_VIEWS = 4 };

    explicit cModernScene(int followsRays);      // the path tracer
    virtual cSceneObjects &Objects() = 0;
    virtual void MakeIcePattern() = 0;          // for sWorldViews::ice, when a texture needs it
    virtual int  HasLampShadows() const = 0;
    virtual int  NeedsTerrainTextures() const = 0;      // for rays: cSceneObjects::SetTerrainTextures

    // In this order, after m_views and m_sun have been emptied for the picture:
    void FindMatrices(const cScene &scene);     // m_toPicture
    void FindSurfaces(const cScene &scene);
    void FindViews(const cScene &scene);
    void PlaceSunShadows(const cScene &scene);
    void FindWeather();                         // the rain in m_worldViews
    sSkyLight FindSky(const cScene &scene);

    sMatrix4 GetToPicture(const sSceneCamera &camera);
    int  GetLamp() const;               // one that throws shadows in this picture, in cScene::m_allLights. -1 = none
    void FindLava();
    int  IsRaining() const;             // is there rain in this level?
    void ForgetSurface(const cCardTexture &texture);            // it is made anew
    void KeepSmall(const cCardTexture &texture, int side, int level, const unsigned char *pixels);      // what is sent, for the light of the sky

    const int      m_followsRays;
    int            m_width, m_height;   // of the picture
    cSystemVector<sMatrix4> m_toPicture, m_fromPixels;        // for each camera of the scene
    cMaterialRules m_rules;
    cSystemVector<sSurface> m_surfaces; // for each texture,
    cSystemVector<char> m_knownSurfaces;        // and if its name has been looked up
    cSystemVector<cRect> m_views;       // where the picture shows a world, one for each player
    cSystemVector<sLightSettings> m_lava;       // lamps in its place
    unsigned       m_lavaNumber;        // cMemoryVertexBuffer::s_waters that they belong to
    float          m_sunWay[3], m_sunLight[3];  // to the sun, and its light
    unsigned       m_rainBegan;         // gStepNumber then
    sWorldViews    m_worldViews;        // for each of its rays
    sSkyLight      m_skyLight;          // the last one, for "/checkvulkan"
    int            m_shadowSize;        // pixels of the image with the tiles, each way
    cSunShadows    m_sun;               // of this picture
    cSystemVector<sCameraShadows> m_cameraShadows;     // for each camera of the scene
    unsigned       m_sentTerrain;       // m_wholeRevision that the graphics card has
    const cCamera *m_worldCamera;       // that last showed ground. Only to compare it

private:
    void PlaceLampShadows(const cScene &scene, const sSceneCamera &camera, sCameraShadows &shadows);

    struct sSmall { unsigned version; unsigned char pixels[cSkyLight::SMALL * cSkyLight::SMALL * 4]; };
    cSystemVector<sSmall> m_small;      // each texture in this size. version: 0 = not known, else another number each time
    unsigned       m_smallVersion;
    // What the light of the sky depends on. It is only worked out again if any of it is different.
    struct sSkyPart {
        cMemoryVertexBuffer    *points;
        cMemoryPrimitiveBuffer *order;
        unsigned pointsRevision, orderRevision, pictureVersion;
        int      texture, count, coordinates;
        float    world[3][3];
    };
    static bool IsSamePart(const sSkyPart &a, const sSkyPart &b);
    cSystemVector<sSkyPart> m_skyParts, m_skyKnown;
};

#endif // LR2_MODERNSCENE_H
