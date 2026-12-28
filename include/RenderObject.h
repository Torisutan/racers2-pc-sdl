#ifndef LR2_RENDEROBJECT_H
#define LR2_RENDEROBJECT_H
#include "LayoutCheck.h"

// Render Object.cpp — cRenderObject, a shared renderable-instance helper (0xe4 bytes, vtable
// 0x00530f98). Created by many owners (e.g. cGoldenBrick::InitialiseObject, terrain generic),
// which is why its ctor lives in Terrain Generic.cpp in the PS2 map. PS2 oracle: Render Object.cpp
// (~cRenderObject 0x0020cf70). The RealDtor 0x004a9870 just stores the vtable and returns (no
// cObject base dtor call — cRenderObject is a lightweight root, not a cObject-derived game object).

#include "Maths.h"   // Vector / Quaternion by value (position, orientation, bbox)
#include "ActiveLights.h"
#include "TextureBlends.h" // cTextureBlend forced override at +0xac
#include "FileName.h"      // sFileName m_modelName @+0x0c (discovery TerrainGeneric.md)

struct cObject;
struct cModel;


struct cRenderObject {
    // DATA HEAD (named 27.11.2026, cObject spine run). PS2 ctor
    // __ct__13cRenderObjectFP7cObjectRC9sFileNamePC6VectorPC10Quaternioni 0x003076a0 stores the owner
    // (ctor param 1) at its +0x00 and zeroes the model at +0x04, vptr LAST; the PC keeps the vptr first, so
    // both shift by +4. +0x08 = cModel* is PC-attested by ShutDown 0x004a9b40 (SetShadowable/free on it) and
    // by every `obj->+0x48->+0x08` cModel chain (cLegoMiniFig::Pick*). Size stays 0xe4 (only the head is
    // named; nothing embeds or allocates a cRenderObject by value in this tree).
    // 03.12.2026: the vptr is now the COMPILER's (virtual ~cRenderObject below emits ??_7 = 0x00530f98).
    // Fields past the head read off PS2 cRenderObject::Initialise 0x0020cfc0 (every PS2 offset + 4):
    // orientation +0x8c / position +0x9c feed the bounding-box transform, the flag byte +0xb4 (bit0 = model
    // owned, bit1 = shadowable, bit2 = shadow registered, bit3 = sphere clipped), the fade band
    // +0xc4/+0xc8/+0xcc (8192.0f = disabled), and `new cBoundingBox` (0x74) into +0xd0.
    virtual ~cRenderObject();   // slot 0  (0x004a9870: vptr store + ret; no base)
    // PS2 __ct__13cRenderObjectFP7cObjectRC9sFileNamePC6VectorPC10Quaterniont (0x003076a0) is LR2.MAP multidef =
    // a header inline; its PC COMDAT copy 0x004c8e90 is in TerrainGeneric.obj, where cTerrain2::InitialiseObject 0x004c84c0
    // calls it from the nested cRenderTerrain ctor. cObject::CreateRenderObject 0x004aa410 expands it. Member order from
    // the PS2 stores: owner, no model, name, orientation, position, no material/texture override, flags (owned model,
    // sphere clip), no fade, the default fade band, no box, lights to be recalculated.
    cRenderObject(struct cObject *owner, const sFileName &name, const Vector *pos, const Quaternion *rot, int ownsModel)
        : m_owner(owner), m_model(0), m_modelName(name), m_orientation(*rot), m_position(*pos),
          m_forcedMaterial(-1), m_ownsModel((unsigned int)ownsModel & 1), m_shadowable(0), m_shadowRegistered(0), m_sphereClip(1),
          m_forcedOverride(0), m_flag5(0), m_number(NextNumber() & 0x3ffffffu), m_fadeAmount(0.0f), m_fadeScale(1.0f / (DefaultFadeBack - DefaultFadeFront)),
          m_fadeNear(DefaultFadeFront), m_fadeFar(DefaultFadeBack), m_bbox(0), m_activeLights(0xffffffff) {}
    // [inferred] The same for a render object whose place and model come later: cGoldenBrick::InitialiseObject 0x0043b550
    // expands it and builds the name in place (0x0043b5aa). Every store lies before the vtable's, so all are initialisers;
    // the flags start with bit 3 (sphere clipped) set and bits 0-2, 4 and 5 clear.
    cRenderObject(struct cObject *owner, const char *name, int ownsModel = 0)
        : m_owner(owner), m_model(0), m_modelName(name), m_orientation(Vector(0.0f, 0.0f, 0.0f), 1.0f),
          m_position(0.0f, 0.0f, 0.0f), m_forcedMaterial(-1), m_ownsModel((unsigned int)ownsModel & 1), m_shadowable(0),
          m_shadowRegistered(0), m_sphereClip(1), m_forcedOverride(0), m_flag5(0), m_number(NextNumber() & 0x3ffffffu), m_fadeAmount(0.0f),
          m_fadeScale(1.0f / (DefaultFadeBack - DefaultFadeFront)), m_fadeNear(DefaultFadeFront),
          m_fadeFar(DefaultFadeBack), m_bbox(0) {}
    // Default fade distances (LR2.MAP Render Object.cpp; were g_fadeNear549c74 / g_fadeFar549c78).
    static float DefaultFadeFront;   // 0x00549c74 (= 150.0f)
    static float DefaultFadeBack;    // 0x00549c78 (= 200.0f)
    static unsigned NextNumber()    // the port
    {
        s_lastNumber = s_lastNumber % 0x3ffffffu + 1;
        return s_lastNumber;
    }
    virtual void Render();      // slot 1  0x004a9bd0 (PS2 Render__13cRenderObjectFv 0x0020d340; vtable 0x00530f9c)
    cObject *m_owner;    // +0x04  owning game object (ctor param 1)
    cModel  *m_model;    // +0x08  the rendered model instance
    sFileName m_modelName;          // +0x0c  0x80 B, built by the ctor from its name arg [name inferred]
    Quaternion m_orientation;      // +0x8c
    Vector     m_position;         // +0x9c
    int      m_forcedMaterial;     // +0xa8, -1 disables the material override
    cTextureBlend m_forcedTexture; // +0xac, map type -1 disables the texture override
    // +0xb4 flag word. Bitfields in the original: the PS2 ctor 0x003076a0 inserts bits 0..5 one at a time
    // (lw/and/or/sw each), the PC ctor 0x004c8e90 merges them (and ~0x37; xor ownsModel&1; or 8). The rest
    // of the tree masks m_flags directly, so both views share the word. Bit names [inferred] from the uses.
    unsigned int m_ownsModel : 1;         // bit 0  ShutDown frees the model
    unsigned int m_shadowable : 1;        // bit 1
    unsigned int m_shadowRegistered : 1;  // bit 2
    unsigned int m_sphereClip : 1;        // bit 3  set by the ctor
    unsigned int m_forcedOverride : 1;    // bit 4  SetForcedMaterial / SetForcedTexture
    unsigned int m_flag5 : 1;              // bit 5  cleared by the ctor [role unknown]
    unsigned int m_number : 26;            // the port, in bits the original leaves free: never 0, and unlike the address no other object has had it. For renderers that remember the picture before
    float    m_depth;              // +0xb8  depth source without a bbox (cModel::Render) [inferred]
    float    m_shadowSignificance; // +0xbc  cached by RenderShadow
    float    m_fadeAmount;         // +0xc0, cObject::IsVisible computes the fade fraction
    float    m_fadeScale;          // +0xc4  1 / (far - near), 0 = no fade
    float    m_fadeNear;           // +0xc8
    float    m_fadeFar;            // +0xcc
    struct cBoundingBox *m_bbox;   // +0xd0  world-space box; centre @ +0x64
    cActiveLights m_activeLights;  // +0xd4, RenderDirectly / SetupLights
    static unsigned s_lastNumber;  // the port

    // 0x004a9d20 (PS2 GetCentreOffset__13cRenderObjectCFv 0x0020d4e0, body-confirmed): the bbox centre,
    // or a function-local zeroed `Centre` when there is no box.
    const Vector *GetCentreOffset() const;

    void  ShutDown();                                // 0x004a9b40  free the owned model/instance data
    void  Initialise();                               // 0x004a9880  bring the render instance online
    void  SetFading(int fade);                        // 0x004aa360
    static float DistanceScalar;                     // 0x00549c7c, LR2.MAP global
    // ATTESTED: LR2.MAP has cRenderObject::SetShadowable(int,char*,int) (Render Object.cpp); the OTHER
    // SetShadowable, cModel::SetShadowable, is 0x004a9630 (status.json). FIVE TUs each invented a
    // *RenderObj view for this one function -- five mangled names (alias collapse 2026-07-30).
    void  SetShadowable(int a, const char *b, int c);  // 0x004aa260  [PS2-attested cRenderObject]
    // [inferred] Both calls in PAL cLegoCar::UpdateObject inline this material override.
    void UpdateForcedMaterialFlag();                 // 0x0043ff70 [inferred]
    void SetForcedMaterial(int material)
    {
        m_forcedMaterial = material;
        UpdateForcedMaterialFlag();
    }
    void  SetForcedTexture(const cTextureBlend &texture);   // 0x004aa2a0 (PS2 0x0020d8e0)
    static void ChangeDetailLevel(int level);         // 0x004aa300 (PS2 0x0020d980)
    void  SetPosition(const Vector &pos);             // 0x004a9d90  (render-obj pos @+0x9c..+0xa4)
    void  SetOrientation(const Quaternion &rot);      // 0x004a9ff0  (render-obj quat @+0x8c..+0x98)
    // 0x004a9cb0. **NAME ORACLE-ATTESTED 2026-08-13**: the PS2 twin of cGeneralMobileFadable::Render calls
    // it as `RenderShadow__13cRenderObjectFv`. It had no row and no view anywhere in the tree.
    // Declared-only and non-virtual, so it adds no data member and no vtable slot.
    void  RenderShadow();                             // 0x004a9cb0 (PS2 RenderShadow__13cRenderObjectFv)
    void *ScalarDeletingDtor(char flags);             // 0x0043b8a0  ??_G scalar deleting dtor
    // Attested by LR2.MAP; no PC body of its own is identified (empty or folded, or not located). Return types [inferred].
    void SetDistanceScalar(float a, float b);      // PS2 0x0020da60
    void SetModelName(char *);                                          // LR2.MAP, unused; return type [inferred]
};
LR2_CHECK(sizeof(cRenderObject) == 0xe4);

// cBoundingBox (0x74; PS2 Initialise: 8 corner Vectors, an int = 1 @+0x60, the centre @+0x64 computed as
// the mid-point of corners 1 and 6, a float @+0x70; then CalculateCircular__12cBoundingBoxFv).
struct cBoundingBox {
    Vector m_corners[8];   // +0x00
    int    m_unk60;        // +0x60  (= 1)
    Vector m_centre;       // +0x64
    float  m_unk70;        // +0x70
    cBoundingBox() : m_unk60(1), m_unk70(0.0f) {} // PC/PAL cModel::operator= inlines this
    // [inferred name] The box of a model, turned and moved into the world: one text in cRenderObject::Initialise 0x004a9880,
    // SetPosition 0x004a9d90 and SetOrientation 0x004a9ff0 on both platforms.
    void Transform(const cBoundingBox &source, const Vector &position, const Quaternion &orientation);
    void CalculateCircular(); // PC 0x004a8ed0, PAL Models.cpp 0x0020be90
};
LR2_CHECK(sizeof(cBoundingBox) == 0x74);

// A header inline: LR2.MAP lists it as multidef (Models.cpp, Render Object.cpp), and the PC cRenderObject::SetPosition
// 0x004a9d90 and SetOrientation 0x004a9ff0 expand it.
// PC 0x004a8ed0, PAL 0x0020be90: classify the horizontal proportions of all
// eight corners. Both versions retain all six bounds, although only X/Z enter
// the final ratio test. The integer-limit constants round identically to float.
inline void cBoundingBox::CalculateCircular()
{
    m_unk60 = 1;
    Vector low(2147483647.0f, 2147483647.0f, 2147483647.0f);
    Vector high(-2147483647.0f, -2147483647.0f, -2147483647.0f);
    for (int i = 0; i < 8; ++i) {
        low.Min(m_corners[i]);
        high.Max(m_corners[i]);
    }
    float width = high.x - low.x;
    float depth = high.z - low.z;
    if (width < depth) {
        if (depth > 0.0f && width / depth > 0.5f)
            m_unk60 = 0;
    } else {
        if (width > 0.0f && depth / width > 0.5f)
            m_unk60 = 0;
    }
}

inline void cBoundingBox::Transform(const cBoundingBox &source, const Vector &position, const Quaternion &orientation)
{
    Vector *corner = m_corners;
    const Vector *from = source.m_corners;
    Matrix rotation;
    rotation = orientation;
    for (int i = 0; i < 8; i++) {
        *corner = *from;
        *corner *= rotation;
        *corner += position;
        corner++;
        from++;
    }
    m_centre = m_corners[6];
    m_centre -= m_corners[1];
    m_centre *= 0.5f;
    m_centre += m_corners[1];
    float radius = source.m_unk70;
    m_unk70 = radius;
    CalculateCircular();
}

#endif // LR2_RENDEROBJECT_H
