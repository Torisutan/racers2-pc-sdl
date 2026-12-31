#include "Object.h"
#include "Times.h"
#include "SubFrame.h"
#include "Waterfalls.h"
#include "PictureAhead.h"
#include "ObjectList.h"   // cObjectList spine; GetNumWorldCameras() @0x004ab1c0 / GetWorldCamera(int) @0x004ab220
#include "MobilePhysics.h"
#include "Camera.h"
#include "Overlay.h"
#include "Skybox.h"
#include "TimerBars.h"
#include "Application.h"
#include "VisualizationObjects.h"
#include "Renderer.h"
#include "RenderObject.h"
#include "TerrainOcclusion.h"
#include "MathsConstants.h"


// PC 0x004aa540 / PAL 0x00218910: depth range, sphere/box clipping and
// cached world visibility, then the instance's distance-fade fraction.
int cObject::IsVisible()
{
    float depth = gCurrentCamera->GetZOrder(&m_renderObject->m_position);
    m_renderObject->m_depth = depth;
    if (GetRadius() + depth <= 0.1f)
        return 0;
    depth -= m_occlRadius;
    if (depth >= cRenderObject::DistanceScalar * m_renderObject->m_fadeFar)
        return 0;
    if (!gCurrentCamera->IsSphereInside(&m_renderObject->m_position, m_occlRadius))
        return 0;
    cOcclusionDeterminer *occlusion = cOcclusionDeterminer::pOcclusionDeter;
    if (occlusion) {
        RelinkToOcclusion(occlusion);
        int table = m_occlusionLink.m_level;
        if (table >= 0 &&
            ((occlusion->m_resultTables[table].states[m_occlusionLink.m_index]
               >> m_occlusionLink.m_shift) & 3) == 2)
            return 0;
    }
    cBoundingBox *box = m_renderObject->m_bbox;
    if (box) {
        if (!gCurrentCamera->IsSphereInside(&box->m_centre, box->m_unk70))
            return 0;
        if (!box->m_unk60) {
            int outside = -1;
            for (Vector *corner = box->m_corners; corner != box->m_corners + 8; ++corner) {
                int planeMask;
                gCurrentCamera->m_cullingPlanes.IsPointInside(corner, planeMask);
                outside &= planeMask;
            }
            if (outside)
                return 0;
        }
    }
    if (depth <= cRenderObject::DistanceScalar * m_renderObject->m_fadeNear)
        m_renderObject->m_fadeAmount = 0.0f;
    else
        m_renderObject->m_fadeAmount = (depth - m_renderObject->m_fadeNear) * m_renderObject->m_fadeScale;
    return 1;
}

// ObjectRendering.cpp -- the cObjectList world-camera accessors.
//
// PS2 twin: Object Rendering.cpp (LR2.MAP), a DIFFERENT compiland from Object Control.cpp. That is
// why these live in their own file rather than being folded into ObjectControl.cpp, which owns the
// cObject/cLayerMask cluster: one OG .obj is one src/ file, and the oracle attributes
//   GetNumWorldCameras__11cObjectListFv   (PS2 0x00219A50, 0x80)  ->  PC 0x004ab1c0
//   GetWorldCamera__11cObjectListFi       (PS2 0x00219AD0, 0x8C)  ->  PC 0x004ab220
// to Object Rendering.cpp explicitly.
//
// The two file-scope globals are the same ones ObjectControl.cpp views; both functions IGNORE `this`
// entirely and read only these, which is what ObjectList.h already records.

// cObjectList::GetNumWorldCameras()  (OG 0x004ab1c0, 0x58; PS2 GetNumWorldCameras__11cObjectListFv 0x00219A50)
// -- count the live world cameras. RENAMED from the repo-local Count() at t231: the oracle attests
// GetNumWorldCameras__11cObjectListFv for this exact address, and the two cross-TU call sites
// (src/rain, src/reverb) that the earlier note cited as the reason to defer moved with it.
//
// The first type test goes through the list, the second through the camera taken from it: retail reads the type twice
// here, in GetWorldCamera and in RenderAllObjects (VC6 joins the two reads only when both go through the same expression).
// A type above the cameras ends the scan. Neither function touches `this`.
//
// cObjectList::GetWorldCamera(int)  (OG 0x004ab220, 0x60; PS2 GetWorldCamera__11cObjectListFi 0x00219AD0)
// -- return the index-th live world camera, or 0.
void *cObjectList::GetWorldCamera(int index)
{
    int n = 0;
    for (unsigned int i = 0; i < NumOfWorldObjects; i++) {
        if ((MainpObjectList[i]->m_objType >> 8) < 3)
            continue;
        cCamera *camera = (cCamera *)MainpObjectList[i];
        if ((camera->m_objType >> 8) != 3)
            return 0;
        if (!camera->m_State.active && camera->m_affectsWorld != 0) {
            if (n == index)
                return camera;
            n++;
        }
    }
    return 0;
}

int cObjectList::GetNumWorldCameras()
{
    int n = 0;
    for (unsigned int i = 0; i < NumOfWorldObjects; i++) {
        if ((MainpObjectList[i]->m_objType >> 8) < 3)
            continue;
        if ((MainpObjectList[i]->m_objType >> 8) != 3)
            break;
        cCamera *camera = (cCamera *)MainpObjectList[i];
        if (!camera->m_State.active && camera->m_affectsWorld != 0)
            n++;
    }
    return n;
}

// ---------------------------------------------------------------------------------------------------
// MOVED HERE FROM src/camera/Camera.cpp AT t1246, closing the OUT-OF-LINE stray class this file
// helped open at t1237. LR2.MAP puts cObject::Render in Object Rendering.cpp at PS2 .text
// 0x00218BE0, between cCullingPlanes::IsPointInside (0x00218B20) and
// cObjectList::MoveRenderObjectsToSubFrame (0x00218C30) -- and the PC holds this compiland's
// rows in the same order, with cObject::IsVisible 0x004aa540 below and
// MoveRenderObjectsToSubFrame 0x004aa7b0 above.
//
// Slot 12 is named Render (2026-12-11); it was the placeholder objSlot12 until then.

#include "Object.h"   // cObject + IsVisible() 0x004aa540 -- ObjectList.h only forward-declares it

// cObjectList::MoveRenderObjectsToSubFrame(float)  (OG 0x004aa7b0, 0x12d; PS2 0x00218c30) -- place every render object
// between its last two physics steps. An object that has just woken up is shown where it is now.
void cObjectList::MoveRenderObjectsToSubFrame(float subFrame)
{
    int whole = 0;
    if (subFrame == 0.0f)
        whole = 1;
    cObject **list = MainpPhysicalList;
    for (unsigned int i = NumPhysicalObjects; i > 0; i--, list++) {
        cObject *object = *list;
        cAtomPhysics *physics = object->m_physics;
        if (physics != 0 && !(object->m_State.sleepRender | object->m_State.editorSleepAll)) {
            Vector oldPos;
            Quaternion oldQuat;
            physics->GetOldPQ(oldPos, oldQuat);
            if (object->m_State.flag25) {
                object->m_State.SetFlag25(0);
                const float picture = gSubFrame;
                gSubFrame = 0.0f;               // port: nor what the object adds itself
                object->StoreSubFrameState(*physics->GetPosition(), *physics->GetQuaternion());
                gSubFrame = picture;
                physics->StoreOldPQ();
            } else if (const sExpectedPlace *const ahead = PictureAhead_Find(object)) {       // port
                Vector pos;
                pos.LinearInterpolation(ahead->lastPosition, ahead->position, subFrame);
                Quaternion quat;
                quat.LinearInterpolatation(ahead->lastFacing, ahead->facing, subFrame);
                object->StoreSubFrameState(pos, quat);
            } else if (whole) {
                object->StoreSubFrameState(*physics->GetPosition(), *physics->GetQuaternion());
            } else {
                Vector pos;
                pos.LinearInterpolation(oldPos, *physics->GetPosition(), subFrame);
                Quaternion quat;
                quat.LinearInterpolatation(oldQuat, *physics->GetQuaternion(), subFrame);
                object->StoreSubFrameState(pos, quat);
            }
        }
    }
}

// cObject::CreateRenderObject(const sFileName&,const Vector*,const Quaternion*,int)  (OG 0x004aa410, 0x113; PS2 0x00218710)
void cObject::CreateRenderObject(const sFileName &file, const Vector *pos, const Quaternion *quat, int flags)
{
    m_renderObject = new cRenderObject(this, file, pos, quat, flags);
}

// cObject::Render()  (OG 0x004aa790, 0x1d = 13 insns, no padding -- pc_size CONFIRMED by byte
// accounting; vtable slot 12 = Render).
//
// **OWNED BY Camera.cpp PER THE ROW'S `owner` FIELD, NOT by a cObject TU.** A god-object method landing
// in another .obj, which is why CLAUDE.md says audit BY ADDRESS: screening by class name had pointed at
// src/motion/ObjectMotion.cpp, which would have been the wrong file.
//
// The BASE-CLASS ANCESTOR of cLegoBrickObject::Render (28l): same render object at +0x48, same
// cObject::IsVisible gate, same slot-1 dispatch -- just without the wireframe-fade work.
//
// SHAPES PINNED FROM --dump-og:
//  (1) +0x48 IS READ TWICE. The IsVisible call clobbers eax, so the OG reloads the pointer into ecx
//      (`mov eax,[esi+72]` then later `mov ecx,[esi+72]`). Never cached in a local.
//  (2) BOTH guards jump to the SAME `pop esi / ret`, so this is ONE short-circuit `&&` expression,
//      not two separate early returns with their own epilogues (contrast 28k/28l).
void cObject::Render()
{
    if (m_renderObject == 0)
        return;
    if (IsVisible())
        m_renderObject->Render();
    else
        gpRenderer->RenderUnseen(*m_renderObject);      // port
}

// ---------------------------------------------------------------------------------------------------
// MOVED HERE FROM src/ai/AISystem.cpp AT t1248. LR2.MAP attests
//   DeleteRenderObject__7cObjectFv (func,global) found in Object Rendering.cpp
// and a (func,global) symbol is out-of-line, so it exists in exactly ONE compiland. AISystem.cpp only
// CALLS it (cAIQuad::ShutDownObject 0x004b59f0); the definition never belonged there.
//
// WHY NO SWEEP CAUGHT THIS FOR ELEVEN TICKS: the row's `owner` read `cObject (AI System.cpp view)`,
// so the owner-keyed `audit_obj_split.py --by-owner` bucketed it to AI System.cpp -- the file it was
// already (wrongly) in -- and saw no stray at all. TWO FIELDS WERE WRONG AT ONCE, which is exactly
// what a single-field audit cannot see. `--by-name` (t1247) keys on LR2.MAP at both ends and found it.
//
// The `cObjectB` view in AISystem.h had ALREADY recorded the verdict in a comment ("DeleteRenderObject
// (0x004aa530) moved to the cObject spine -- it is attested as cObject::DeleteRenderObject") -- the
// name was fixed there and the FILE was not. A fact written where nothing joins on it is only stored.


// cObject::DeleteRenderObject()  (OG 0x004aa530, 0xe bytes) -- delete the owned render object @+0x48
// (if any) through its scalar-deleting dtor (vtable slot 0, flag 1).
void cObject::DeleteRenderObject()
{
    delete m_renderObject;   // virtual ~cRenderObject: null-checked ??_G call, flag 1
}

// PC 0x004aa730; outlined culling body in the IsVisible compiland.
int cCullingPlanes::IsSphereInside(const Vector *pos, float radius)
{
    const float *nrm = &m_normal[0].x;
    const float *pnt = &m_point[0].x;
    const char *end = (const char *)m_normalEnd;
    float negR = -radius;
    while ((const char *)nrm < end) {
        float d = (pos->x - pnt[0]) * nrm[0];
        d = d + (pos->y - pnt[1]) * nrm[1];
        d = d + (pos->z - pnt[2]) * nrm[2];
        if (d <= negR)          // `test ah,0x41` + `jnz` TAKEN => bail on `<=`
            return 0;
        nrm += 3;
        pnt += 3;
    }
    return 1;
}

// cObjectList::RenderAllObjects(float)  (OG 0x004aa8e0, 0x8d8 bytes; PS2 0x00218e40) -- the frame: put the render objects
// in place, draw the world and the first overlays through every active camera, then the overlays on top.
// The type of a camera is tested as in GetNumWorldCameras.
void cObjectList::RenderAllObjects(float subFrame)
{
    if (cObject::ObjectsNeedOccluding != 0) {
        cOcclusionDeterminer *occlusion = cOcclusionDeterminer::pOcclusionDeter;
        if (occlusion != 0) {
            for (unsigned int i = 0; i < NumOfWorldObjects; i++)
                MainpObjectList[i]->LinkToOcclusion(occlusion);
        }
        cObject::ObjectsNeedOccluding = 0;
    }

    sTimeBarHandle *timeBar = TimeBar_Start(String24("Begin Rendering"));
    int rendering = gpRenderer->BeginRendering();
    TimeBar_Stop(timeBar);

    sTimeBarHandle *renderBar = TimeBar_Start(String24("Rendering Time"));
    MoveRenderObjectsToSubFrame(subFrame);
    cWaterFall::MoveModelsToSubFrame();         // port
    if (rendering == 1) {
        unsigned int i;
        unsigned int firstCamera = 0xffffffffu;
        for (i = 0; i < NumOfWorldObjects; i++) {
            if ((MainpObjectList[i]->m_objType >> 8) < 3)
                continue;
            if ((MainpObjectList[i]->m_objType >> 8) != 3)
                break;
            cCamera *camera = (cCamera *)MainpObjectList[i];
            if (camera->m_active == 0 || camera->m_State.active)
                continue;
            if (firstCamera == 0xffffffffu)
                firstCamera = i;
            camera->Use();
            if (camera->m_affectsWorld != 0) {
                // A camera into the world. The sky boxes go along with it.
                gpRenderer->ClearCaches();
                for (int j = 0; j < (int)NumOfWorldObjects; j++) {
                    int type = MainpObjectList[j]->m_objType >> 8;
                    if (type > 2)
                        break;
                    if (type == 2)
                        ((cSkyBox *)MainpObjectList[j])->SetPosition(camera->m_eyePos);
                }

                // The first sky box fills the depth buffer where the renderer can do without clearing it.
                int index = 0;
                int numObjects = (int)NumOfWorldObjects;
                if (gpRenderer->SkyBoxClearsZBuffer()) {
                    cObject *object = 0;
                    for (; index < numObjects; index++) {
                        object = MainpObjectList[index];
                        if (!(object->m_State.sleepRender | object->m_State.editorSleepAll) && object->m_renderObject != 0)
                            break;
                    }
                    gpRenderer->SetZBufferWriteOnly();
                    gpRenderer->SetStencilBuffer(1);
                    gpRenderer->SetStencilTestOp(STENCIL_TEST_ALWAYS);
                    gpRenderer->SetStencilWriteOp(2, 1, 0);
                    if (object != 0)
                        object->Render();
                    gpRenderer->RenderCache(1);
                    gpRenderer->SetStencilBuffer(0);
                    gpRenderer->SetZBuffer(1);
                    index++;
                }
                if (cApplication::GetApp()->DrawOverdrawMap()) {
                    gpRenderer->SetStencilBuffer(1);
                    gpRenderer->SetStencilTestOp(STENCIL_TEST_ALWAYS);
                    gpRenderer->SetStencilWriteOp(2, 6, 0);
                    gpRenderer->SetStencilWriteOp(1, 6, 0);
                }
                cObject **next = &MainpObjectList[index];
                cObject **end = &MainpObjectList[numObjects];
                {
                    cTimed timed("Objects");
                    do {
                        if (!((*next)->m_State.sleepRender | (*next)->m_State.editorSleepAll))
                            (*next)->Render();
                        next++;
                    } while (next != end);
                }
                cTimed timed("Collected models");
                gpRenderer->RenderCache(1);
                gpRenderer->SyncDraw();
                gpRenderer->RenderCache(2);
                gpRenderer->SyncDraw();
                gpRenderer->RenderCache(0);
            } else if (cApplication::GetApp()->DrawOverdrawMap()) {
                gpRenderer->SetStencilBuffer(1);
                gpRenderer->SetStencilTestOp(STENCIL_TEST_ALWAYS);
                gpRenderer->SetStencilWriteOp(2, 6, 0);
                gpRenderer->SetStencilWriteOp(1, 6, 0);
            }
            gpRenderer->FilterScreen();
            if (camera->m_viewer != -1) {
                cTimed timed("Overlays");
                gOverlayManager.RenderOverlay(0);
            }

            if (cApplication::GetApp()->DrawOverdrawMap()) {
                // How often each pixel was drawn: a scale down the left edge, then one colour per count.
                sOverlayProps props;
                cTextureBlends blends;
                blends.Clear();
                blends.AddBlend(0, -1, 0, 0);
                props.texture = cTextureRect(-1, cTextureUV(0.0f, 0.0f), cTextureUV(1.0f, 1.0f));
                props.i44 = 0;
                props.colour = cBGRA(0xffffffff);
                gpRenderer->SetZBuffer(0);
                int level;
                for (level = 0; level < 32; level++) {
                    props.corner[0] = sPoint(0.0f, (float)level * (1.0f / 32.0f));
                    props.corner[1] = sPoint(1.0f / 32.0f / 1.33f, (float)(level + 1) * (1.0f / 32.0f));
                    gpRenderer->SetStencilWriteOp(2, 2, level);
                    gpRenderer->SetStencilWriteOp(1, 2, level);
                    gpRenderer->SetStencilWriteOp(0, 2, level);
                    gpRenderer->RenderOverlay(props, blends);
                }
                gpRenderer->SetStencilWriteOp(2, 0, level);
                gpRenderer->SetStencilWriteOp(1, 0, level);
                gpRenderer->SetStencilWriteOp(0, 0, level);
                props.corner[0] = sPoint(0.0f, 0.0f);
                props.corner[1] = sPoint(1.0f, 1.0f);
                gpRenderer->SetRenderPipeline((eRenderPipeline)11);
                for (level = 0; level < 32; level++) {
                    props.colour = gpRenderer->ConvertHSVToBGR((level + 18) * 8 % 360, 0x3ff, 0x3ff);
                    gpRenderer->RenderOverlay(props, blends);
                    gpRenderer->SetRenderPipeline((eRenderPipeline)12);
                }
                gpRenderer->SetRenderPipeline((eRenderPipeline)13);
                gpRenderer->SetZBuffer(1);
            }
        }
        for (i = firstCamera; i < NumOfWorldObjects; i++) {
            if ((MainpObjectList[i]->m_objType >> 8) != 3)
                break;
            cCamera *camera = (cCamera *)MainpObjectList[i];
            if (camera->m_active != 0 && !camera->m_State.active) {
                camera->Use();
                if (camera->m_viewer != -1) {
                    cTimed timed("Overlays");
                    gOverlayManager.RenderOverlay(1);
                }
            }
        }
    }
    TimeBar_Stop(renderBar);

    timeBar = TimeBar_Start(String24("Finish Rendering"));
    if (rendering == 1)
        gpRenderer->FinishRendering();
    {
        cTimed timed("Showing it");
        gpRenderer->DisplayBackSurface();
    }
    if (gpRenderer->SkyBoxClearsZBuffer() == 0)
        gpRenderer->EraseBackSurface(7);
    TimeBar_Stop(timeBar);
    vizReset();
}
