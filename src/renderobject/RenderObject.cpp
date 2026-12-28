// RenderObject.cpp — cRenderObject (PC reconstruction). PS2 oracle: Render Object.cpp.
// See include/RenderObject.h for layout/anchors. Backend: base.

#include "RenderObject.h"
#include "Models.h"
#include "Application.h"
#include "Renderer.h"
#include "MathsConstants.h"

float cRenderObject::DistanceScalar = 1.0f;   // 0x00549c7c

// cRenderObject::~cRenderObject()  (OG 0x004a9870, 0x07 bytes) — store the vtable (0x00530f98) @+0 and
// return; no cObject base dtor call (cRenderObject is a lightweight root). VC6 keeps the body
// out-of-line so the ??_G thunk emits a real masked-reloc CALL.
// 03.12.2026: a REAL virtual destructor -- the compiler emits the vptr store (??_7cRenderObject).
cRenderObject::~cRenderObject()
{
    // port: the renderer still knows the object drawn last, and a scene asks it before the next one is drawn. The original never looks.
    if (gpRenderer && gpRenderer->currentObject == this)
        gpRenderer->currentObject = 0;
}

unsigned cRenderObject::s_lastNumber = 0;

// cRenderObject::~cRenderObject() [scalar deleting destructor]  (OG 0x0043b8a0, 0x1e bytes) — MSVC
// ??_G thunk: run ~cRenderObject() (RealDtor 0x004a9870), then operator delete(this) iff the
// deleting flag (hidden 2nd arg, bit0) is set.
void *cRenderObject::ScalarDeletingDtor(char flags)
{
    this->cRenderObject::~cRenderObject();
    if (flags & 1) operator delete(this);
    return this;
}

// ---------------------------------------------------------------------------------------------------
// UNNAMED accessor (OG 0x004a9d20, 0x59 bytes) called by cRenderObject::Render 0x004a9bd0 -- return the
// object's instance data offset by 0x64, or a shared zeroed default when there is no instance data.
//
// NAME IS POSITIONAL, AND THE ORACLE WAS CHECKED FIRST (the 30a rule). LR2.MAP lists cRenderObject's
// methods for Render Object.cpp -- ~cRenderObject, Initialise, ShutDown, Render, RenderShadow,
// GetCentreOffset, SetPosition, SetOrientation, SetShadowable, SetForcedTexture, ChangeDetailLevel,
// SetFading, SetDistanceScalar -- and NONE of them is an accessor of this shape. The PS2 build appears to
// have inlined it. So there is no attested name to honour, which is also why a .cpp-LOCAL view is correct
// here rather than a RenderObject.h decl: 29z's "edit the header" rule applies when the OG symbol IS a
// named method of a header class, and this one is not.
//
// THE BODY IS THE MSVC FUNCTION-LOCAL-STATIC PATTERN, and it must be generated, not hand-written: the
// guard test, the zero-init and the atexit registration are all INLINE in this function (unlike the
// 19z/29g-29k cluster, where the scaffolding sat in separate file-scope functions I wrote out by hand).
// Getting VC6 to emit it requires a real function-local static whose type has a non-trivial ctor AND dtor.
//   * guard byte  0x0058a178, tested as `mov cl,[guard]; mov al,1; test al,cl; jnz` -- VC6's idiom
//   * the static  0x0058a180/84/88, three dwords zeroed => a 12-byte type, ctor zeroing three ints
//   * the dtor    registered via `push 0x004a9d80; call 0x00519f5e`. 0x00519f5e is already declared as
//     `atexit` in src/sound/SoundEngine.cpp, which corroborates the call; and 0x004a9d80 is a BARE `ret`,
//     so the destructor body is EMPTY -- hence `~sRODefault() {}`, declared so the type is non-trivial
//     (which is what forces the atexit at all) but with nothing in it.
//
// BYTE ACCOUNTING CLOSES: 1+2+6+2+2+2 +2+5+2+10+6+10+10+5+3 +6+1+2+2+3+1 +5+1 = 89 = 0x59, 23 insns.
// `ret` at 0x004a9d78 with `90` padding through 0x004a9d7f confirms the end.
//
// TWO EXITS, EACH WITH ITS OWN `ret` (tail-duplicated epilogue), and `pop esi` is scheduled BEFORE the
// null test rather than in a shared epilogue.
// 03.12.2026: NAMED -- it IS cRenderObject::GetCentreOffset() const (PS2 0x0020d4e0: same guard, same
// three-dword zero-init of the static Centre, same +0x64 into the bounding box; the paragraph above
// predates that pairing). The static's type is a Vector with a (bodiless) destructor, which is what makes
// VC6 register the 0x004a9d80 ret with atexit.
struct sROCentre : Vector {
    sROCentre() { x = 0; y = 0; z = 0; }
    ~sROCentre() {}
};

const Vector *cRenderObject::GetCentreOffset() const
{
    static sROCentre Centre;
    cBoundingBox *p = m_bbox;
    if (p != 0)
        return &p->m_centre;
    return &Centre;
}


// ---------------------------------------------------------------------------------------------------
// 0x004a9680 MOVED TO src/models/Models.cpp AT t1242 -- LR2.MAP owns it to Models.cpp as
// cModel::RenderShadowVolume(cRenderObject&) const (PS2 .text 0x0020CC80, between
// cModel::SetShadowable 0x0020CBF0 and cModelResources::Initialise 0x0020CD90, exactly the
// PC triple 0x004a9630 / 0x004a9680 / 0x004a9710). Its canonical declaration is in Models.h and the
// definition remains in that owning TU.
//
// THE OLD COMMENT RULED OUT cRenderObject::RenderShadow FOR THIS BODY AND WAS RIGHT TO --
// that is 0x004a9cb0, reconstructed below. But the two objections it raised are exactly what
// cModel::RenderShadowVolume PREDICTS: `ret 4` is the one `cRenderObject&` argument, and the
// FLOAT at receiver+8 is a cModel field, not cRenderObject's model pointer. Ruling out one
// name is not leaving a body unnamed.

// cRenderObject::ShutDown()  (OG 0x004a9b40, 0x8d bytes; PS2 cRenderObject::ShutDown) — free the owned resources:
// the instance data @+0xd0, clear the shadow flags (bit 2) and un-shadow the model, then release the model @+8 —
// either through the model tracker (shared model, bit0 clear) or a direct destroy + delete (owned model, bit0 set).
void cRenderObject::ShutDown()
{
    if (m_bbox != 0) {
        operator delete(m_bbox);
        m_bbox = 0;
    }
    if (m_shadowRegistered) {
        m_shadowable = 0;
        m_shadowRegistered = 0;
        m_model->SetShadowable(0, 0, 1);
    }
    if (m_ownsModel) {
        cModel *m = m_model;   // cached across the destructor call (edi)
        if (m != 0) {
            m->~cModel();
            operator delete(m);
            m_model = 0;
        }
    } else {
        cModel *m = m_model;
        if (m != 0) {
            gModelTracker.DeleteModel(m);
            m_model = 0;
        }
    }
}

// cRenderObject::Render()  (OG 0x004a9bd0, 0xd6; PS2 Render__13cRenderObjectFv 0x0020d340, slot 1) -- cache
// the projected size, ask for the lights again (mask -1) around the bounding-box centre or, without a box,
// around the object's position, draw the shadow volume when shadowable and big enough, then the model.
// Statement order and both SetupLights spellings are the PS2 twin's. The OG loads the model pointer once
// before the box test and uses it in both arms, hence the local; PS2 keeps the box in a register from before the
// test. The projected size goes through a local as in RenderShadow below.
void cRenderObject::Render()
{
    if (m_model != 0) {
        float depth = m_depth;
        float radius = m_model->m_radius;
        float d = gpRenderer->GetProjectedSize(radius, depth);
        m_shadowSignificance = d;
        m_activeLights.mask = 0xffffffff;
        const cBoundingBox *bbox = m_bbox;
        const cModel *model = m_model;
        if (bbox != 0) {
            float extent = bbox->m_unk70;
            int solidShadow = model->m_solidShadow;
            gpRenderer->SetupLights(GetCentreOffset(), extent, solidShadow, m_activeLights);
        } else {
            gpRenderer->SetupLights(&m_position, model->GetRadius(), model->m_solidShadow, m_activeLights);
        }
        if (m_shadowable == 1 && m_shadowSignificance > 0.026666667f)
            m_model->RenderShadowVolume(*this);
        m_model->Render(*this);
    }
}

// cRenderObject::RenderShadow()  (OG 0x004a9cb0, 0x68; PS2 RenderShadow__13cRenderObjectFv) -- ask the
// renderer for the projected size, cache the answer at +0xbc, and run the frustum cull only when the object
// is shadowable AND the answer clears the threshold. Slot 22 is MAP-named cPS2Renderer::GetProjectedSize
// (float,float) at 0x002267c0; the PC caller consumes its float return.
//
// THIS IS THE FUNCTION 0x004a9680's OWN COMMENT (above) RULED *OUT* AS RenderShadow, AND IT CONFIRMS THAT
// REASONING FROM THE OTHER SIDE. That analysis rejected 0x004a9680 because the oracle demangles
// RenderShadow() with NO arguments while that body is `ret 4`, and because its `this` has a FLOAT at +8
// rather than cRenderObject's model pointer. This body is thiscall with no arguments, as the oracle names.
// Its renderer call reads cModel::m_radius and cRenderObject::m_depth, then the shadow-volume call passes
// the current cRenderObject by reference to cModel::RenderShadowVolume.
//
// SHAPES PINNED FROM THE BYTES:
//  (1) `fst`, NOT `fstp` -- the returned float is stored to +0xbc while STAYING live in st(0) for the
//      later `fcomp`. The arm that skips the comparison pops it with a bare `fstp st(0)` (offset 97).
//      A float local assigned then compared is what produces this (the 30l `fst` evidence rule).
//  (2) THE FLAG LOAD IS HOISTED ABOVE THE FLOAT STORE: `mov eax,[esi+0xb4]` precedes `fst` (29g, 30o).
//  (3) `fcomp` + `test ah,0x41` + `jnz` tests C0|C3, so the guarded call runs when d > threshold.
void cRenderObject::RenderShadow()
{
    if (m_model != 0) {
        float depth = m_depth;
        float radius = m_model->m_radius;
        float d = gpRenderer->GetProjectedSize(radius, depth);
        m_shadowSignificance = d;
        if (m_shadowable && d > 0.026666667f)
            m_model->RenderShadowVolume(*this);
    }
}

// cRenderObject::SetShadowable(int, const char*, int)  (OG 0x004aa260, 0x38) -- record the shadowable flag
// in bit 1 of the state word @+0xb4, then forward all three arguments to the model's own SetShadowable
// (cModel::SetShadowable 0x004a9630) when a model is attached. Straight-line, no float.
//
// SHAPES PINNED FROM THE BYTES:
//  (1) `a` IS READ BEFORE THE FIRST push (`mov eax,[esp+4]` precedes `push esi`) and stays in eax until it
//      is pushed last as the leftmost argument.
//  (2) THE MODEL IS LOADED ONCE into ecx and tested there (`mov ecx,[ecx+8]` / `test ecx,ecx` / `jz`), so
//      the receiver is a NAMED LOCAL -- the same shape ShutDown above already uses for this pointer.
//  (3) The mask is `((a & 1) << 1) | (state & ~2)`, with the SHIFTED ARGUMENT as the left `or` operand.
void cRenderObject::SetShadowable(int a, const char *b, int c)
{
    m_shadowable = (unsigned int)a & 1;
    cModel *m = m_model;
    if (m != 0)
        m->SetShadowable(a, b, c);
}

// The distance-fade band, as two separate named globals (distinct addresses -- never aliased even though
// both are plain floats). Their declarations live in RenderObject.h; the pooled 1.0f is in PoolConstants.h.
float cRenderObject::DefaultFadeFront = 150.0f;   // 0x00549c74  (= 150.0f; LR2.MAP)
float cRenderObject::DefaultFadeBack = 200.0f;    // 0x00549c78  (= 200.0f; LR2.MAP)

// cRenderObject::SetFading(int)  (OG 0x004aa360, 0x57) -- arm or disable distance fading. Fade mode 1 loads
// the real band (near 150, far 200) and precomputes the reciprocal of its width at +0xc4; anything else
// pushes the band out to 8192 and zeroes the scalar, which disables fading without a branch at draw time.
//
// SHAPES PINNED FROM THE BYTES:
//  (1) EACH GLOBAL IS READ TWICE. The OG stores far/near with integer moves (`mov eax,[0x549c78]` ->
//      +0xcc) and then re-loads BOTH with x87 (`fld`/`fsub`) for the reciprocal. So the divide is written
//      out in terms of the globals, not of the fields just stored.
//  (2) THE DISABLED ARM SHARES ONE CONSTANT. `mov eax,0x46000000` is loaded once and stored to both +0xc8
//      and +0xcc, so both fields get the same 8192.0f literal.
//  (3) TWO EXITS, each with its own `ret 4`.
// The store ORDER differs between the arms and is load-bearing: far/near/scale in the enabled arm,
// scale/near/far in the disabled one.
void cRenderObject::SetFading(int fade)
{
    if (fade == 1) {
        m_fadeFar = DefaultFadeBack;
        m_fadeNear = DefaultFadeFront;
        m_fadeScale = 1.0f / (DefaultFadeBack - DefaultFadeFront);
    } else {
        m_fadeScale = 0.0f;
        m_fadeNear = 8192.0f;
        m_fadeFar = 8192.0f;
    }
}

// 0x004aa3c0 -- LR2.MAP names the PS2 sibling cRenderObject::SetDistanceScalar(float,float) at 0x0020da60.
// The PC caller invokes this as a two-float free entry (no `this`); the named global spelling is inferred.
void SetDistanceScalar(float scalar, float reference)
{
    if (scalar < reference) {
        float scale = reference / scalar;
        cRenderObject::DistanceScalar = scale * scale;
    } else {
        cRenderObject::DistanceScalar = 1.0f;
    }
}

// PC 0x004aa2a0, PAL 0x0020d8e0.
void cRenderObject::SetForcedTexture(const cTextureBlend &texture)
{
    cTextureBlend &forced = m_forcedTexture;
    forced.m_mapType = texture.m_mapType;
    forced.m_state = texture.m_state;
    gpRenderer->SetTextureCoordModifier(&forced, TEXTURE_MODIFIER_NONE);
    UpdateForcedMaterialFlag();
}

// PC 0x004aa300, PAL 0x0020d980. Higher detail draws further before objects fade out.
void cRenderObject::ChangeDetailLevel(int level)
{
    if (level < 8)
        cRenderObject::DefaultFadeFront = (float)(level * 14 + 38);
    else
        cRenderObject::DefaultFadeFront = (float)(level * 300 - 2250);
    cRenderObject::DefaultFadeBack = cRenderObject::DefaultFadeFront + 50.0f;
}

// cRenderObject::SetPosition(const Vector &)  (OG 0x004a9d90, 0x25c; PS2 0x0020d530) -- set the place and move the world-space box with it.
void cRenderObject::SetPosition(const Vector &pos)
{
    m_position = pos;
    if (m_bbox != 0)
        m_bbox->Transform(*m_model->m_boundingBox, m_position, m_orientation);
}

// cRenderObject::SetOrientation(const Quaternion &)  (OG 0x004a9ff0, 0x268; PS2 0x0020d6e0) -- set the turn and move the world-space box with it.
void cRenderObject::SetOrientation(const Quaternion &rot)
{
    m_orientation = rot;
    if (m_bbox != 0)
        m_bbox->Transform(*m_model->m_boundingBox, m_position, m_orientation);
}

// cRenderObject::Initialise()  (OG 0x004a9880, 0x2bc; PS2 0x0020cfc0) -- load the named model once, cast its shadow, keep
// it from fading when it asks for that (and always in the editor), and set the world-space box up.
void cRenderObject::Initialise()
{
    if (m_model != 0 || m_modelName.name[0] == 0)
        return;

    cModel *model = cModel::Read(m_modelName.name, 1, (int)m_ownsModel, 0);
    m_model = model;
    if (model->m_shadowInfo != 0) {
        m_shadowable = 1;
        m_shadowRegistered = 1;
        model->SetShadowable(1, 0, 1);
    }
    if (model->m_referenceCount == 0 || cApplication::GetApp()->IsEditor()) {
        m_fadeScale = 0.0f;
        m_fadeNear = 8192.0f;
        m_fadeFar = 8192.0f;
    }
    if (model->m_boundingBox != 0) {
        m_bbox = new cBoundingBox;
        m_bbox->Transform(*model->m_boundingBox, m_position, m_orientation);
    }
}
