// TestScene.cpp -- small scenes with known answers (TestScene.h). Port only.
#include "TestScene.h"
#include "BasicRenderer.h"
#include <algorithm>
#include <math.h>
#include <vector>

// The camera is at 0, 0, 0 and looks along z, y is up. tools/answers.py has the same numbers.
enum { BALL, FLOOR, BOX, NIGHT };
static const int AROUND = 192, UP = 96;             // so many parts has the ball

struct sTestPoint { Vector place, normal; };

static void MakeShape(int mesh, std::vector<sTestPoint> &points, std::vector<unsigned short> &order)
{
    if (mesh == BALL) {                             // around 0, 0, 0 with radius 1
        for (int i = 0; i <= UP; i++)
            for (int j = 0; j <= AROUND; j++) {
                const float up = 3.14159265f * (float)i / (float)UP, around = 6.28318531f * (float)j / (float)AROUND;
                const Vector place(sinf(up) * cosf(around), cosf(up), sinf(up) * sinf(around));
                points.push_back({ place, place });
            }
        for (int i = 0; i < UP; i++)
            for (int j = 0; j < AROUND; j++) {
                const int first = i * (AROUND + 1) + j, below = first + AROUND + 1;
                for (const int number : { first, first + 1, below, below, first + 1, below + 1 })
                    order.push_back((unsigned short)number);
            }
        return;
    }
    const float size = mesh == FLOOR ? 40.0f : mesh == BOX ? 5.0f : 0.01f;
    for (int side = 0; side < (mesh == BOX ? 6 : 1); side++) {
        // Side 0 lies below and faces up. The others are turned from it.
        const int axis = (side / 2 + 1) % 3;
        const float sign = side % 2 ? 1.0f : -1.0f, away = mesh == FLOOR ? 2.0f : size;
        const size_t first = points.size();
        for (int corner = 0; corner < 4; corner++) {
            float place[3] = {}, normal[3] = {};
            place[axis] = sign * away;
            normal[axis] = -sign;
            place[(axis + 1) % 3] = corner & 1 ? size : -size;
            place[(axis + 2) % 3] = corner & 2 ? size : -size;
            points.push_back({ Vector(place[0], place[1], place[2]), Vector(normal[0], normal[1], normal[2]) });
        }
        for (const int number : { 0, 1, 2, 2, 1, 3 })
            order.push_back((unsigned short)((int)first + number));
    }
}

int cTestScene::MakeMeshes(cBasicRenderer &renderer)
{
    for (int mesh = 0; mesh < NUM_MESHES; mesh++) {
        std::vector<sTestPoint> points;
        std::vector<unsigned short> order;
        MakeShape(mesh, points, order);
        const bool isNight = mesh == NIGHT;
        cVertexBuffer *const vertices = renderer.CreateVertexBuffer(isNight ? 5 : 3, (int)points.size(), 0, 0);         // 1 places, 2 normals, 4 colours
        cPrimitiveBuffer *const indices = renderer.CreatePrimitiveBuffer(PRIMITIVE_TYPE_0, (int)order.size());
        if (vertices == 0 || indices == 0)
            return 0;
        m_meshes[mesh] = { static_cast<cMemoryVertexBuffer *>(vertices), static_cast<cMemoryPrimitiveBuffer *>(indices) };
        vertices->Open(0, (int)points.size(), 1, 0);
        for (int i = 0; i < (int)points.size(); i++) {
            vertices->SetVector(i, points[(size_t)i].place);
            if (isNight) {
                cBGRA black;                    // starts with random numbers, also after `= {}`
                black.b = black.g = black.r = black.a = 0;
                vertices->SetColour(i, black);
            } else
                vertices->SetNormal(i, points[(size_t)i].normal);
        }
        vertices->Close(1);
        indices->Open(0, (int)order.size(), 1);
        indices->AddIndices(order.data(), (int)order.size());
        indices->Close(1, 1);
    }
    return 1;
}

int cTestScene::Show(int number, cBasicRenderer &renderer, cScene &scene)
{
    const auto ground = std::find_if(scene.m_items.begin(), scene.m_items.end(), [](const sSceneItem &item) { return item.kind == SCENE_TERRAIN; });
    if (ground == scene.m_items.end() || (!m_isMade && !MakeMeshes(renderer)))
        return 0;
    m_isMade = 1;
    sSceneCamera camera = scene.m_cameras[(size_t)ground->camera];
    if (camera.camera != m_camera) {        // the renderer knows by the ground whose view shows the world, so it has to see it once
        m_camera = camera.camera;
        return 0;
    }
    scene.Clear();
    const float NEAR_END = 0.1f, FAR_END = 1000.0f;
    camera.view = { { { 1.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 1.0f } } };
    camera.projection = { { { 1.5f, 0.0f, 0.0f, 0.0f }, { 0.0f, 2.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, FAR_END / (FAR_END - NEAR_END), 1.0f },
                            { 0.0f, 0.0f, -NEAR_END * FAR_END / (FAR_END - NEAR_END), 0.0f } } };       // for 4 : 3
    sSceneLights none = {};
    const int lights = scene.AddLights(none);
    scene.AddCamera(camera);

    // `glow`, `colour`: as numbers for the screen, like all colours of the game. `power`: of its shine, 0 = matt
    const auto add = [&](int mesh, const Vector &place, float glow, float colour, float power) {
        sMatrix4 world = camera.view;
        world.m[3][0] = place.x;
        world.m[3][1] = place.y;
        world.m[3][2] = place.z;
        sSceneItem item = {};
        item.kind = SCENE_MODEL;
        item.layer = mesh == NIGHT ? SCENE_SKY : SCENE_WORLD;
        item.number = (int)scene.m_models.size();
        item.world = scene.AddWorld(world);
        item.state.depthTest = item.state.depthWrite = item.state.colourWrite = 1;
        for (sSceneTexture &texture : item.textures)
            texture.number = -1;
        sSceneModel model = {};
        model.object = model.number = (unsigned)scene.m_models.size() + 1;
        model.item = (int)scene.m_items.size();
        model.worldBefore = model.pointsBefore = model.lines = model.bumps = -1;
        const sMesh &from = m_meshes[mesh];
        model.points = scene.AddVertices(*from.points, renderer.GetNumber(*from.points));
        model.order = scene.AddIndices(*from.order, renderer.GetNumber(*from.order));
        model.count = from.order->GetNumIndices();
        model.material.glow = { glow, glow, glow, 0.0f };
        model.material.diffuse = { colour, colour, colour, 1.0f };
        const float shine = power > 0.0f ? 0.66f : 0.0f;
        model.material.specular = { shine, shine, shine, power };
        model.materialAlpha = 1.0f;
        model.lights = mesh == NIGHT ? -1 : lights;
        scene.m_items.push_back(item);
        scene.m_models.push_back(model);
    };
    const auto shine = [&](eLightType type, const Vector &from, float strength) {
        sLightSettings light = {};
        light.type = type;
        light.ambient = light.specular = sColour(0.0f, 0.0f, 0.0f, 0.0f);
        light.diffuse = sColour(strength, strength, strength, 1.0f);
        light.position = from;
        light.direction = Vector(-from.x, -from.y, -from.z);
        light.range = 100.0f;
        light.attenuation = 1.0f;
        scene.AddLight((int)scene.m_allLights.size(), light);
    };
    const Vector lamp(0.0f, 1.0f, 8.0f), middle(0.0f, 0.0f, 0.0f);
    const float LAMP = 0.869f;              // about as bright as a ball of radius 1 that glows with 1
    const float power = number == 6 || number == 7 ? 48.0f : 0.0f;
    add(NIGHT, middle, 0.0f, 0.0f, 0.0f);   // no light from the sky, but there is one
    switch (number) {
    case 1:                                 // the sun on a matt ball
        add(BALL, Vector(0.0f, 0.0f, 5.0f), 0.0f, 1.0f, 0.0f);
        shine(LIGHT_DIRECTIONAL, Vector(-1.0f, 1.0f, -1.0f), 1.0f);
        break;
    case 2:                                 // a closed box that glows: from wall to wall without end
        add(BOX, middle, 0.3f, 0.7354f, 0.0f);
        break;
    case 3:                                 // the same, white: nearly all light goes on for long
        add(BOX, middle, 0.1f, 0.95f, 0.0f);
        break;
    case 4:                                 // a lamp over a matt floor
    case 6:                                 // over plastic
        add(FLOOR, middle, 0.0f, 0.7354f, power);
        shine(LIGHT_POINT, lamp, LAMP);
        break;
    default:                                // 5, 7: the same, but the lamp is a ball that glows, found by chance
        add(FLOOR, middle, 0.0f, 0.7354f, power);
        add(BALL, lamp, 1.0f, 0.0f, 0.0f);
        break;
    }
    return 1;
}
