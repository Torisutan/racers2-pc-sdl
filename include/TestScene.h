#ifndef LR2_TESTSCENE_H
#define LR2_TESTSCENE_H

// Small scenes whose light can be worked out with a formula, in place of the game's ("/answer N"). tools/answers.py knows the answers. Port only.
#include "Scene.h"

struct cBasicRenderer;

struct cTestScene {
    enum { NUM_MESHES = 4 };
    cTestScene() : m_isMade(0), m_camera(0) {}
    // What the camera sees that shows the ground is replaced, everything else is gone. 0 = nobody sees any, `scene` stays as it is
    int Show(int number, cBasicRenderer &renderer, cScene &scene);

private:
    int            m_isMade;
    const cCamera *m_camera;        // whose view it was last. Only to compare it
    struct sMesh { cMemoryVertexBuffer *points; cMemoryPrimitiveBuffer *order; } m_meshes[NUM_MESHES];
    int MakeMeshes(cBasicRenderer &renderer);
};

#endif // LR2_TESTSCENE_H
