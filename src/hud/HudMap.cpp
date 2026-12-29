// HUD Map.cpp — cMapMarker (in-race HUD mini-map marker). PS2 twin HUD Map.cpp. Backend base.
// See include/HudMap.h for the anchor + ICF-fold attribution note.

#include "HudMap.h"
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "RaceStartConstants.h"

// cMapMarker::GetObjectSize()  (OG 0x0042d260, 6B) — sizeof cMapMarker (vtable slot). PS2 twin
// cMapMarker::GetObjectSize @0x3378b0. `mov eax,imm; ret` is opt/backend-invariant.
// ICF/COMDAT-folded body: cFoyerHotSpot (Hotspots.cpp) folds onto this PC address (identical bytes);
// the linker kept THIS (HUD Map.cpp) copy — the fold body is adjacent to 0x0042d270, which loads the
// "cMapMarker" string @0x0053fb94. CORRECTED 2026-07-31: that neighbour is NOT "the cMapMarker
// positioning method" — it is cHUDManager::CalcMapParameters (body-confirmed against PS2
// CalcMapParameters__11cHUDManagerFv @0x336fd0), which sprintf-formats marker names to look the four
// map-corner objects up by name. The string reference is real; the label was not. cFoyerHotSpot recorded as alias.
// Now the header inline (LR2.MAP multidef): emitted here as the COMDAT of cMapMarker's vtable, which the
// inline cMapMarker ctor inside cRegisterMapMarker::MakeGameObj instantiates.

// cRegisterMapMarker (include/HudMap.h). Its load-time initializer (OG 0x0042d1c0, 0x1a; jmp thunk 0x0042d1b0)
// is the inlined ctor: push the class name (string @0x0053fb94), `mov ecx,<object>`, call the
// cClassRegistration base ctor 0x004bd200, then store this class's vtable (0x005306b4).
cRegisterMapMarker RegisterMapMarker;   // 0x0056bb08 (NAME ATTESTED: PS2 RegisterMapMarker, via pRegisterMapMarker)
cClassRegistration *pRegisterMapMarker = &RegisterMapMarker;   // 0x0053fb90

#include "Hud.h"          // cHUD + cHUDManager
#include "Point.h"        // sPoint
#include "Maths.h"        // Vector
#include "RaceControl.h"  // cRaceManager *g_raceMgr @0x00554474
#include "RaceData.h"   // sRaceData *gpRaceData @0x0053e3c0 (canonical, PS2-attested layout)
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "CheckPoint.h"    // cCheckPointSupervisor / cCheckPointObjectInfo -- the entity table
#include "GenMobile.h"     // cGeneralMobile -- its cMobilePhysics base (@+0x58) gives the position
#include "LegoRacer.h"     // cLegoRacer::m_ghostCar / cRacerGhostCar
#include <iterator>      // std::size

// Both are written out inline by the PS2 twin of cHUD::UpdateMap. Names [inferred].
static inline cCheckPointObjectInfo *ObjectInfo(cCheckPointSupervisor *supervisor, int index)
{
    if (index >= 0 && index < supervisor->m_numObjects)
        return &supervisor->m_objects[index];
    return 0;
}

static inline sHUDPosition *GetPosition(cHUDManager *manager, int type)
{
    return manager->hudPositions.GetHUDPosition(type);
}

// cHUD::UpdateMap()  (OG 0x0042d6e0, 0x260; PS2 UpdateMap__4cHUDFv @0x337430) -- reposition and recolour
// this HUD's mini-map blips, one per session racer.
//
// Two entirely separate passes depending on the game mode (@g_quitState.a). In mode 5 the blips track the
// RACERS themselves: each racer's world position (vtable slot 21) is mapped to screen space by
// cHUDManager::CalcMapPosition, offset by HUD-position record 0x3a, and coloured red for this HUD's own
// racer or white otherwise. In every other mode the blips track the race manager's ENTITY table instead
// (@g_raceMgr->+0x64, count +0x138, records +0x140 stride 0x44): a blip is hidden when its racer's +0x11c
// block reports state 2 with a zero head word, otherwise it is shown and -- if the index is within the
// entity table -- positioned from the entity's +0x58 transform sub-object (vtable slot 5), offset by HUD
// record 0x0e, and coloured blue for the tracked entity or white otherwise.
void cHUD::UpdateMap()
{
    if (gTheGameManager.m_gameMode != 5) {
        cCheckPointSupervisor *supervisor = gTheGameManager.m_raceMgr->m_checkPoints;
        for (int i = 0; i < gpRaceData->m_numRacers; i++) {
            cOverlay *overlay = m_overlays[GetMapPoint(i)];
            cRacerGhostCar *ghost = gpRaceData->m_racers[i]->m_ghostCar;
            if (ghost != 0 && ghost->m_mode == 2 && ghost->m_state == 0) {
                overlay->SetVisibility(0);
            } else {
                overlay->SetVisibility(1);
                cCheckPointObjectInfo *info = ObjectInfo(supervisor, i);
                if (info != 0) {
                    Vector position = *info->m_mobile->GetPosition();
                    sPoint pt;
                    manager->CalcMapPosition(position, pt);
                    sHUDPosition *offset = GetPosition(manager, 0xe);
                    pt.x += offset->x;
                    pt.y += offset->y;
                    overlay->SetPosition(pt);
                    if (info == trackedEntity)
                        overlay->SetColour(cBGRA(0xff, 0, 0, 0xff));
                    else
                        overlay->SetColour(cBGRA(0xff, 0xff, 0xff, 0xff));
                }
            }
        }
    } else {
        for (int i = 0; i < gpRaceData->m_numRacers; i++) {
            Vector position = *gpRaceData->m_racers[i]->GetPosition();
            sPoint pt;
            manager->CalcMapPosition(position, pt);
            sHUDPosition *offset = GetPosition(manager, 0x3a);
            pt.x += offset->x;
            pt.y += offset->y;
            m_overlays[GetMapPoint(i)]->SetPosition(pt);
            if (ownerRacer == (void *)gpRaceData->m_racers[i])
                m_overlays[GetMapPoint(i)]->SetColour(cBGRA(0, 0, 0xff, 0xff));
            else
                m_overlays[GetMapPoint(i)]->SetColour(cBGRA(0xff, 0xff, 0xff, 0xff));
        }
    }
}

#include <stdio.h>    // sprintf
#include <math.h>     // sqrt
#include "Terrain2.h" // cTerrain2::GetPmin / GetPmax


// cHUDManager::CalcMapParameters()  (OG 0x0042d270, 0x371; PS2 CalcMapParameters__11cHUDManagerFv 0x00336fd0)
// -- derive the mini-map transform. The level places up to four cMapMarker objects named "cMapMarker1",
// "cMapMarker2", ...; the ones belonging to this track are filed by their 1-based corner number. Corners
// 1..3 span the map: 1 is the origin, 1->2 one edge and 2->3 the other (the terrain's bounding box stands in
// when a marker is missing). From the two edge lengths and the 1->3 diagonal come the rotation terms
// CalcMapPosition applies; the HUD map box (layout record 0x42, or 0x0f in game mode 5) is then shrunk to
// the edges' aspect, the split-screen layouts squashing or stretching it, and the scales follow.
void cHUDManager::CalcMapParameters()
{
    cMapMarker *corners[4] = { 0, 0, 0, 0 };
    int i = 0;
    int found;

    do {
        char name[24] = "cMapMarker";
        snprintf(name, std::size(name), "cMapMarker%d", i + 1);
        cMapMarker *marker = (cMapMarker *)cObject::GetcObject(String24(name), 0, 0);
        if (marker && marker->m_track == gpRaceData->m_track)
            corners[marker->m_corner - 1] = marker;
        i++;
        if (i >= 20)
            break;
        found = 1;
        for (int j = 0; j < 4; j++) {
            if (!corners[j]) {
                found = 0;
                break;
            }
        }
    } while (!found);

    Vector c1, c2, c3;
    c1.x = 0.0f; c1.z = 0.0f;
    c2.x = 1.0f; c2.z = 1.0f;
    c3.x = 2.0f; c3.z = 2.0f;
    cTerrain2 *terrain = (cTerrain2 *)gpRaceData->m_terrain;
    if (terrain) {
        c1 = terrain->GetPmin();
        c3 = terrain->GetPmax();
        c2.x = c1.x;
        c2.z = c3.z;
    }
    if (corners[0])
        c1 = corners[0]->m_position;
    if (corners[1])
        c2 = corners[1]->m_position;
    if (corners[2])
        c3 = corners[2]->m_position;

    // flatten onto the map plane
    c1.y = 0.0f;
    c2.y = 0.0f;
    c3.y = 0.0f;
    m_mapOrigin.x = c1.x;
    m_mapOrigin.y = c1.z;

    // The lengths of the map's two edges.
    Vector edge = c3;
    edge -= c2;
    float width = edge.GetLength();
    Vector edge2 = c1;
    edge2 -= c2;
    float height = edge2.GetLength();

    float dx = c3.x - c1.x;
    float dz = c3.z - c1.z;
    float invDiag = 1.0f / (dx * dx + dz * dz);
    m_mapRotA = (dx * width - dz * height) * invDiag;
    m_mapRotB = (dz * width + dx * height) * invDiag;

    float aspect = height / width;
    // One lookup + copy per branch, as the PS2 twin has it; VC6 merges the tails into one call.
    if (gTheGameManager.m_gameMode != 5) {
        sHUDPosition *box = hudPositions.GetHUDPosition(0x0f);
        MapSize.x = box->x;
        MapSize.y = box->y;
    } else {
        sHUDPosition *box = hudPositions.GetHUDPosition(0x42);
        MapSize.x = box->x;
        MapSize.y = box->y;
    }

    float boxAspect = MapSize.y / MapSize.x;
    float squash = 0.75f;
    if (gpRaceData->m_viewportLayout == 1)
        squash *= 0.5f;
    else if (gpRaceData->m_viewportLayout == 2)
        squash *= 2.0f;
    if (squash * boxAspect < aspect)
        MapSize.x = squash * MapSize.y / aspect;
    else
        MapSize.y = aspect * MapSize.x / squash;

    m_mapScaleX = MapSize.x / width;
    m_mapScaleY = MapSize.y / height;
}


// cHUDManager::CalcMapPosition(Vector&,sPoint&)  (OG 0x0042d5f0, 0xeb bytes; PS2 0x00337320) -- world (x,z)
// relative to map corner 1, rotated by the CalcMapParameters transform, scaled to the map, clamped to
// [0, size] per axis, then made relative to the map centre.
void cHUDManager::CalcMapPosition(Vector &world, sPoint &out)
{
    sPoint d(world.x, world.z);
    d -= m_mapOrigin;
    out.x = m_mapRotB * d.y + m_mapRotA * d.x;
    out.y = d.x * m_mapRotB - d.y * m_mapRotA;
    out.x *= m_mapScaleX;
    out.y *= m_mapScaleY;
    if (out.x < 0.0f)
        out.x = 0.0f;
    else if (out.x > MapSize.x)
        out.x = MapSize.x;
    if (out.y < 0.0f)
        out.y = 0.0f;
    else if (out.y > MapSize.y)
        out.y = MapSize.y;
    out.x -= MapSize.x * 0.5f;
    out.y -= MapSize.y * 0.5f;
}
