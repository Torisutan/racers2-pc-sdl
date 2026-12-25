// Thruster Mobile.cpp — cThrusterMobile object-registry factory. PS2 twin Thruster Mobile.cpp. Backend base.

#include "ThrusterMobile.h"
#include "Waterfalls.h"      // cSteamPoint, sInitSteamPoint
#include "FlareFX.h"         // cEffectFlares
#include "EffectsManager.h"
#include "GameControl.h"     // gTheGameManager
#include "MathsConstants.h"

// cThrusterMobile::ShutDownObject()  (OG 0x004520d0, 0x40; slot 7) -- run the base teardown, then stop (slot 7)
// and scalar-delete (slot 0) the two thruster effect sub-objects (@+0x188 then @+0x184).
void cThrusterMobile::ShutDownObject()
{
    // Port: retail leaves its flares on, and they are drawn at the place of an object that is deleted already.
    if (gTheGameManager.m_effectsMgr != 0)
        gTheGameManager.m_effectsMgr->flares->StopFlaresOf(this);
    cGeneralMobile::ShutDownObject();   // PC 0x004bcef0 / PS2 0x00303760
    m_thrusterB->ShutDownObject();            // ShutDownObject (cObject vtable slot 7)
    delete m_thrusterB;
    m_thrusterA->ShutDownObject();
    delete m_thrusterA;
}
#include <new>

// cThrusterMobile::cThrusterMobile(sInitThrusterMobile&)  (OG 0x00451cd0, 0x68; PS2
// __ct__15cThrusterMobileFP19sInitThrusterMobile) -- build the mobile base and copy the effect settings.
cThrusterMobile::cThrusterMobile(sInitThrusterMobile &init)
    : cGeneralMobile(9, &init),
      m_markersPlaced(0),
      m_thrusterFlareColour(init.thrusterFlareColour),
      m_steamColour(init.steamColour),
      m_flareColour(init.flareColour),
      m_flareKind(init.flareKind)
{
}

// cRegisterThrusterMobile::MakeGameObj(int, void*)  (OG 0x4522f0, 0x25 bytes) — allocate a cThrusterMobile (0x19c) and construct it from
// the init data; null on allocation failure. Correlated to PS2 cRegisterThrusterMobile::MakeGameObj by unique object size 0x19c.
void *cRegisterThrusterMobile::MakeGameObj(int /*version*/, void *initData)
{
    return new cThrusterMobile(*(sInitThrusterMobile *)initData);
}

// cThrusterMobile::~cThrusterMobile()  (OG 0x00451d60, 0x12 bytes) -- install cThrusterMobile's own two
// vtables (primary 0x00531db0 @+0, MI secondary 0x00531d60 @+0x58) then TAIL-CALL the cGeneralMobile base
// dtor. VC6 keeps it out-of-line, as with every other member of the RealDtor vein.
//
// FOUND BY DISPROVING A WORKLIST ROW: this address was proposed as cThrusterMobile::InitialiseObject with
// size 870. It is 18 bytes. The 870 is the distance from here to the next KNOWN symbol
// (ShutDownObject 0x004520d0) -- the worklist merged this dtor with the undisassembled function at
// 0x00451d80, which is the real InitialiseObject.
// **FULLY COMPILER-GENERATED as of 2026-08-06.** Both vptr stores and the tail-jmp used to be written by
// hand; cThrusterMobile is a real `: cGeneralMobile`, so MSVC emits all of it from the class shape and
// derives ??_G (0x00451d40) and the adjustor{88} thunk (0x00452350) from this one definition.
// VC6 keeps it out-of-line so ??_G emits a real masked-reloc CALL.
cThrusterMobile::~cThrusterMobile()
{
}

// cThrusterMobile::UpdateObject(float) (PS2 0x00355970; folded onto 0x004047a0)
int cThrusterMobile::UpdateObject(float /*dt*/)
{
    return 0;
}

#include <string.h>
#include "Renderer.h"
#include "RenderObject.h"
#include "Models.h"          // cModel / cDetailLevel
#include "RenderGroup.h"
#include "VertexBuffer.h"
#include "Textures.h"        // cTexture / cMaterial
#include "FileName.h"

// cThrusterMobile::GetEffectPosition(Vector&, char*)  (OG 0x00452110, 0x1d9 bytes; PS2 0x00355980) -- find the
// marker in the model whose texture carries `name`, give back its middle, and make the marker itself invisible.
int cThrusterMobile::GetEffectPosition(Vector &position, const char *name)
{
    position = Vector(0.0f, 0.0f, 0.0f);
    cModel *model = m_renderObject->m_model;
    int count = model->m_detailLevels->groupCount;
    for (int i = 0; i < count; i++) {
        cRenderGroup *group = &model->m_detailLevels->groups[i];
        cTextureBlend *blend = group->m_textureBlends.GetBlend(0);
        int texture = blend ? blend->m_state.m_texture : -1;
        sFileName file(gpRenderer->GetTexture(texture)->m_name);
        String24 small;
        file.GetSmallerName(small);
        if (strcmp(name, small.d) == 0) {
            cVertexBuffer *buffer = group->fc;
            int vertices = buffer->GetNumVertices();
            buffer->Open(0, vertices, 0, 0);
            buffer->SetVertex(0);
            for (int j = 0; j < vertices; j++) {
                position += *buffer->GetVector();
                buffer->SetNextVertex();
            }
            buffer->Close(0);
            gpRenderer->GetMaterial((short)group->f4)->props.m_unknown44 = 2.0f;
            position *= 1.0f / (float)vertices;
            return 1;
        }
    }
    return 0;
}

// cThrusterMobile::InitialiseObject()  (OG 0x00451d80, 0x346 bytes; slot 4; PS2 0x00355510) -- unless the render
// sleeps for good, build the two steam jets; then the base initialisation, and once per object the flares and the jets
// at the markers of the model.
void cThrusterMobile::InitialiseObject()
{
    if (!m_State.flag23) {
        sInitSteamPoint init;
        init.m_density = 1.0f;
        init.m_spreadRate = -0.45f;
        init.m_life = 0.5f;
        init.m_emitSpeed = 0.15f;
        init.m_rise = 0.25f;
        init.m_size = 0.5f;
        init.m_spread = 0.75f;
        init.m_opacity = 1.0f;
        init.m_colour = m_steamColour;
        init.m_f70 = 0.5f;
        init.m_ori = Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f);
        // Retail leaves the member unset and finds the return address 0x0049b46e there, so its jets always sleep (docs/BUGS.md).
        init.m_sleeping = 1;
        m_thrusterA = new cSteamPoint(&init);
        m_thrusterA->InitialiseObject();
        m_thrusterB = new cSteamPoint(&init);
        m_thrusterB->InitialiseObject();
    }
    cGeneralMobile::InitialiseObject();
    m_State.SetFlags13_20(1);
    if (m_markersPlaced == 0) {
        m_markersPlaced = 1;
        sInitFlare flare;
        Vector position;
        const cRGBA &colour = m_thrusterFlareColour;
        flare.parent = this;
        flare.col[2] = colour.r;
        flare.col[1] = colour.g;
        flare.col[0] = colour.b;
        flare.col[3] = colour.a;
        flare.size = 1.25f;
        GetEffectPosition(position, "THRUSTERPOS01");
        flare.pos = position;
        gTheGameManager.m_effectsMgr->flares->StartFlare(flare);
        m_thrusterA->AttachToObject(this, position);
        GetEffectPosition(position, "THRUSTERPOS02");
        flare.pos = position;
        gTheGameManager.m_effectsMgr->flares->StartFlare(flare);
        m_thrusterB->AttachToObject(this, position);
        if (GetEffectPosition(position, "FLAREPOS01") != 0) {
            flare.pos = position;
            flare.size = 6.0f;
            flare.col[2] = m_flareColour.r;
            flare.col[1] = m_flareColour.g;
            flare.col[0] = m_flareColour.b;
            flare.col[3] = m_flareColour.a;
            flare.type = m_flareKind;
            gTheGameManager.m_effectsMgr->flares->StartFlare(flare);
        }
    }
}

// cRegisterThrusterMobile::cRegisterThrusterMobile()  (OG 0x00452330, 0x1a bytes) -- the 0x1a registration
// idiom. DECODED OPERANDS carry the identity (4 of 5 insns are masked relocs, so the score validates
// codegen only): string 0x00543548 reads "cThrusterMobile"; receiver 0x0056f6e0 is also the store
// destination; call 0x004bd200 is the shared base ctor; stored vtable 0x00531e00 is the registry's.
// ATTRIBUTION: sandwiched between rowed src/thruster functions, corroborated by the oracle -- the PS2
// owner of every cThrusterMobile symbol is "Thruster Mobile.cpp", this TU.

inline cRegisterThrusterMobile::cRegisterThrusterMobile()
    : cClassRegistration("cThrusterMobile")
{
}

static cRegisterThrusterMobile theThrusterMobileRegistration;      // 0x0056f6e0
cClassRegistration *pRegisterThrusterMobile = &theThrusterMobileRegistration;   // 0x00543518
