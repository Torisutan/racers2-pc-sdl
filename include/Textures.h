#ifndef LR2_TEXTURES_H
#define LR2_TEXTURES_H
#include "LayoutCheck.h"

#include "Lighting.h"
#include "Renderer.h"

// Textures.cpp — cTexture / cRenderer / cBaseTexture / cMultiFrameTexture / cMaterial /
// cMaterialProps (PC reconstruction). PS2 oracle: Textures.cpp (LR2.MAP); query with
//   python tools/ps2_query.py owner "Textures.cpp"
// PC cluster (Ghidra): 0x004bf920–0x004c14ff; class vtables cTexture 0x005358e4,
// cMultiFrameTexture 0x00536394. Anchored via the ".MIP" / DEFAULT_SKY_BOX_TGA strings and the
// two vtables' base-vs-override slot pairs (see docs/ai anchoring notes).
//
// NOTE (2026-07-08 render/textures de-dup): the cRenderer/cMaterial texture+material surface that
// was reconstructed a second time in src/render/PCRendering.cpp has been folded back here, its true
// home (one OG .obj = one src file). See docs/ai/kickoff-textures-render-dedup.md. Struct-views are
// TU-local (Rendering.cpp keeps its own cRenderer view for the DX8 device-state methods); this
// header carries only the Textures.cpp material/texture surface.

// The 0x4c-byte material-property block (19 dwords), copied by value in cMaterial::Allocate.
// +0x48 (w[18]) = the material's blend mode [name inferred]: cEffectSkidmarks::RenderDirectly forces it to 2 for the
// cork-furrow second pass and restores 6. Layout-neutral anonymous-union view (03.12.2026).
struct cMatPropBlock {
    cMatPropBlock() {}   // not initialised; the colours in the union have constructors
    union {
        int w[19];
        struct {
            // [inferred] Four RGBA groups. Begin/SetLightColour (PAL 2b4780/2b4c50)
            // clear the first two and illuminate the fourth, at +0x30.
            sColour m_colour0, m_colour10, m_colour20, m_lightColour;
            float m_unknown40;  // +0x40  a float: PS2 cGreenHudArrowThing::InitialiseObject 0x33e490 stores 10.0f (0x41200000)
            float m_unknown44;  // +0x44  a float: cWaterSheet::InitialiseObject 0x004f71f0 compares it with 0.01f
            int m_blendMode;    // +0x48
        };
    };
};

#include "Texture.h"   // cBaseTexture / cTexture / cPS2Texture (split out 04.12.2026 so Rendering.cpp can see them)

// Shared zero-initialised scratch buffer @0x00553888 (hundreds of xrefs across the image; a global
// temp string buffer). Exact identity unconfirmed -> address-tagged, not a guessed semantic name.
// cMultiFrameTexture — an animated (.IFL) texture: a frame table @+0x88 (i16) with count @+0x188 (i32);
// field4 @+4 (i16) = texture id, playback position @+0x18c, per-frame threshold table @+0x108 (i16).
struct cMultiFrameTexture : cBaseTexture {
    char           m_name[0x80];                       // +0x008  animation (.IFL) name
    short          m_frames[0x40];                     // +0x088  per-frame texture handles
    short          m_frameEnd[0x40];                   // +0x108  cumulative per-frame end times (ms)
    int            m_numFrames;                        // +0x188
    unsigned int   m_time;                             // +0x18c  playback position (ms)
    unsigned int   m_period;                           // +0x190  loop period (ms)
    cMultiFrameTexture() : cBaseTexture(1), m_numFrames(0), m_time(0), m_period(0) {}
    int IsAnimated();                                  // 0x00403920  override: return 1 (slot 4)
    void SetAnimationFrame(int frame);                 // 0x004c04a0  override of cBaseTexture's (int) stub
    void Update();                                     // 0x004c03c0
    void Remove();                                     // 0x004c0450
    int Initialise(const char *name);                  // 0x004c0070
    int Load();                                       // 0x004c00c0
};
LR2_CHECK(sizeof(cMultiFrameTexture) == 0x194);   // table stride

// cMaterialProps — a material's properties record: the 0x4c-byte prop block, the name @+0x4c
// (confirmed by cRenderer::GetMaterial/operator== strcmp'ing +0x4c), then one more dword at +0x54.
// sizeof == 0x58, ATTESTED twice by frames and bounded by a member write (packet
// docs/evidence/textures/evidence-cmaterialprops-size-2026-10-18-matsz1.md):
//   (a) 0x004be050 cRenderer::LoadMaterial(const cShadeProps&,int): `sub esp,0x58` whose SOLE frame
//       local is `lea ecx,[esp+0x28]` (== the reservation start E-0x58), used BOTH as Convert's `this`
//       (0x004be07a call 0x004c11e0) and as the &props argument (0x004be088 call 0x004c0770);
//   (b) 0x004ec2c3 `sub esp,0x78` tiles EXACTLY as 0x58 props + 0x1c cShadeProps + 0x04 temp, ZERO slack,
//       with props at [ebp-0x78];
//   (c) bound: in cMaterialProps::Convert ECX is pinned (push ecx 0x004c11e0 / pop ecx 0x004c14e8, no
//       other writer), and the highest member ref is `mov [ECX+0x54],EDX` at 0x004c14e4 -> size >= 0x58;
//       (b) closes the bound to exactly 0x58. PS2 agrees: `sw zero,0x54(a0)` at 0x00210910.
// DO NOT grow past 0x58: [this+0x58]/+0x59/+0x5a (0x004c051b/0x004c051f/0x004c05d3) are cMaterial's
// inUse/maptype/refcount, NOT props.
// DELETED CITATION (do not restore): the old justification here was `push 0x58` at 0x004a8625. That
// operand is a cFile::Read(void*,int,int) byte COUNT -- callee 0x004a2290, `ret 0xc` at 0x004a22ac proves
// three stack args -- so it attests a .MDL record length, not a sizeof.
// SetAnimName is a PC name-setter; the exact PS2 symbol is unconfirmed (the map lists only
// cMaterialProps::SetAnimName, an 8B stub), so the method name is [inferred].
// LR2.MAP names this 0x1c-byte input record. PC cRenderer::LoadMaterial's frame lays it out as seven
// dwords; the meanings remain unattributed, so these field names are neutral.
// The three middle words are colours: cTerrain2::CreateMip4Accels 0x004c9fa0 fills each from a byte-wise
// temporary (0 / 0x70707070 / 0), and no reader takes them as ints.
#include "BGRA.h"
// Channel order from cMaterialProps::Convert 0x004c11e0: byte 0 becomes sColour::r (0x004c1258..0x004c128b).
struct cShadeProps {
    int   f00;
    cRGBA f04, f08, f0c;
    float f10, f14, f18;
    cShadeProps() : f00(0) {}   // sInitTerrain2 and cModel::ReadModel 0x004a8140 clear the word where they make one
};

struct cMaterialProps {
    cMatPropBlock props;                               // +0x00  (0x4c)
    char          name[8];                             // +0x4c
    cMaterialAnimator animator;                        // +0x54  (0 = none); only a cMaterial's is ever used
    // PC 0x479100 / PAL 0x36cc50 inline this before the base InitialiseObject call. Copy 0x004be320, which the
    // constructor of cMaterial calls (0x004be0e9).
    cMaterialProps() { props.m_blendMode = 0; animator = 0; name[0] = 0; }
    void Convert(cShadeProps props);                     // PC 0x004c11e0; LR2.MAP: Convert(cShadeProps)
    // [inferred] Begin/SetLightColour use the material's fourth RGBA group; so do Rain, the weapons and sInitWaterCourse 0x00500290.
    void SetLightColour(const sColour &colour) {
        props.m_lightColour = colour;
    }
    void SetAnimName(char *name);                          // 0x004c04e0  strcpy name -> this+0x4c [inferred]
};

// cMaterial — a renderer material record; 0x5c-byte stride in cRenderer's material array (the
// GetMaterial index scale). props@+0x00 (0x4c), name@+0x4c, animator fn-ptr@+0x54 (0 = none),
// in-use@+0x58, maptype@+0x59, refcount(short)@+0x5a.
// Derived from the properties: `new cMaterial[125]` (0x004be0e6) calls their constructor and then clears the two members.
struct cMaterial : cMaterialProps {
    unsigned char inUse;                               // +0x58
    unsigned char maptype;                             // +0x59
    short         refcount;                            // +0x5a  -> sizeof 0x5c

    cMaterial() : inUse(0), refcount(0) {}

    // [inferred] ProcessAndRenderGeometry 0x004dd620 loads the member before the 1.0f it is subtracted from.
    float GetTransparency() const { return props.m_unknown44; }
    void GetDeviceMaterial(struct _D3DMATERIAL8 *material);  // 0x004fb7f0 [inferred]
    void AddReference() { refcount++; }                    // [inferred]
    void Animate(int mode) { if (animator) animator(this, mode); } // [inferred]
    void Allocate(const cMaterialProps &src, int maptype); // 0x004c0510
    int  IsMaterialTheSame(const cMaterialProps &other);   // 0x004c05e0
    int  SetUpdateCallback(cMaterialAnimator fn);         // 0x004c0670
    int  RemoveUpdateCallback(cMaterialAnimator fn);      // 0x004c06a0
};

// One lightweight texture-bind handle in cRenderer::binds[] (8-byte record).
struct sTextureBind {
    cBaseTexture *tex;                                 // +0x00
    short         refcount;                            // +0x04
    short         maptype;                             // +0x06
    sTextureBind() : tex(0), refcount(0) {}            // expanded in InitialiseGeneric 0x004be0a0
};

// cRenderer — the render device / resource owner (Textures.cpp view: material array + texture-bind
// bookkeeping only; the DX8 device-state view lives in src/render). Material array base @+0x88
// (stride 0x5c); bind handles @+0x8c (stride 8); release-tracking list @+0x98; delayed-load flag @+0xb0.
#include "Renderer.h"   // cRenderer god-object spine (this TU owns the texture/material-manager slice)

#endif // LR2_TEXTURES_H
