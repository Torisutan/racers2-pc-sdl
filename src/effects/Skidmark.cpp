// Skidmark.cpp — cEffectSkidmarks. PS2 twin Skidmark.cpp / cEffectSkidmarks. Backend base.

#include "Skidmark.h"
#include "GroundTraces.h"           // port
#include "Splashes.h"
#include "GameLoopTimeController.h"
#include "SubFrame.h"
#include "DebugHandling.h"   // Fatal
#include "Textures.h"   // cMaterial (props.m_blendMode @+0x48) -- RenderDirectly's cork-furrow pass
#include "MathsConstants.h"
#include "VertexBuffer.h"   // cVertexBuffer -- SetQuad / Reset write the trail vertices through it

// IsPower2(int)  (OG 0x0047a2b0, 0x20 bytes) -- strip the trailing zero bits; a power of two leaves at most
// bit 0. Zero counts as a power of two.
int IsPower2(int value)
{
    if (value == 0)
        return 1;
    while ((value & 1) == 0)
        value >>= 1;
    return (value & ~1) == 0;
}

// cEffectSkidmarks::Update()  (OG 0x0047a8d0, vtable slot 1; PS2 cEffectSkidmarks::Update) -- advance the tick
// counter and report success. PS2 body identical (field +0x30).
int cEffectSkidmarks::Update()
{
    frame++;
    return 1;
}

// cEffectSkidmarks::Render()  (OG 0x0047a8e0, 0x32 bytes) -- queue the marks as one batch, behind everything else that is
// sorted. The same statement as in cShootingStars::Render 0x00479a90.
void cEffectSkidmarks::Render()
{
    if (m_renderGroup->f0 > 0)
        gpRenderer->AddSorted(RENDER_TYPE_4, 0, this, (gpRenderer->sortedCache->tableSize - 1) << gpRenderer->sortedCache->field14);
}

// cEffectSkidmarks::RenderDirectly(void *)  (OG 0x0047a920, 0x6f bytes; vtable slot 3, and the header's
// vtable map at 0x00533100 already named it). FOURTEEN bytes of 0x90 leading filler (Render ends
// 0x0047a912); ends `c2 04 00` at +0x6c, so the CODE EXTENT is 0x6f. Ownership by CONTAINMENT: Render
// 0x0047a8e0 and GetTextureAspectRatio 0x0047a990 bracket it, both rows of this file.
//
// Draw the trail twice for the CORK-FURROW flavour only: open the pass (renderer slot 13), draw the group
// at +0x1c, and then -- if `type == 1` -- fetch that group's material by its `short` id at +4, force the
// material's blend field @+0x48 to 2, swap the group's `short` @+0x20 to the +0x28 value, draw again, and
// restore both (@+0x48 back to 6, @+0x20 back to the +0x24 value). The second pass is what gives cork
// furrows their doubled look; skid (0) and ice-cracks (2) fall straight through.
//
// **THE ctx ARGUMENT IS ACCEPTED AND NEVER READ** -- the fourth in-tree RenderDirectly to do that.
// **+0x1c, +0x24 and +0x28 SIT INSIDE `pad1c` AND ARE REACHED BY A BASE CAST**, exactly as Render() does
// for +0x1c: the spine struct is not reshaped for one function. **THE OG RE-READS [esi+0x1c] AT EVERY USE**
// (four times), so the source re-derives it each time rather than caching a local -- the member-re-read
// lever. `movsx` on the +4 id is what makes it a SIGNED short.
//

void cEffectSkidmarks::RenderDirectly(void * /*ctx*/)
{
    // port: the tracks being laid end where the wheels are in this picture
    const unsigned int step = cGameLoopTimeController::GetLoopTimeController().m_f4;
    for (int i = 0; i < quadCount; i++)
        m_ends[i].Move(m_renderGroup, m_ends[i].m_step + 1 == step ? gWorldSubFrame : 0.0f);

    gpRenderer->SetNoWorldMatrix();                   // slot 13 (+0x34)
    gpRenderer->ProcessAndRenderGeometry(*m_renderGroup);   // slot 19 (+0x4c)

    if (type == 1) {
        cMaterial *mat = gpRenderer->GetMaterial((int)(short)m_renderGroup->f4);
        mat->props.m_blendMode = 2;
        int on = m_texture2;
        m_renderGroup->m_textureBlends.m_blends[0].m_state.m_texture = (short)on;
        gpRenderer->ProcessAndRenderGeometry(*m_renderGroup);   // slot 19 (+0x4c)
        mat->props.m_blendMode = 6;
        int off = m_texture;
        m_renderGroup->m_textureBlends.m_blends[0].m_state.m_texture = (short)off;
    }
}

// cEffectSkidmarks::IsInitialised()  (OG 0x0047a9b0; PS2 cEffectSkidmarks::IsInitialised const) -- initialised
// once the quad BUFFER has been allocated (field +0x4 != 0). PS2 body identical.
int cEffectSkidmarks::IsInitialised() const
{
    return m_tracks != 0;
}

// cEffectSkidmarks::GetNewQuadIndex()  (OG 0x0047a770; PS2 cEffectSkidmarks::GetNewQuadIndex) -- hand out the
// next ring-buffer quad slot: return the current cursor masked to the ring size, then advance the cursor. PS2
// body identical (cursor +0xc, mask +0x18).
unsigned int cEffectSkidmarks::GetNewQuadIndex()
{
    return indexMask & writeIndex++;
}

// cEffectSkidmarks::GetTextureAspectRatio()  (OG 0x0047a990; PS2 cEffectSkidmarks::GetTextureAspectRatio const)
// -- skid (0) and cork-furrow (1) trails use a 4:1 texture; ice-cracks (2) and anything else use 1:1.
// Statement shape from the PS2 twin 0x002fb4e0: case 2 is spelled out (1:1) before 0 and 1 (4:1). That explicit
// case is what makes VC6 emit the OG's sub/jz/dec cascade (the earlier {0,1}+default form gave a range check,
// recorded as a 52.6% 'switch-lowering floor'; it was source shape).
float cEffectSkidmarks::GetTextureAspectRatio() const
{
    switch (type) {
    case 2: return 1.0f;
    case 0: return 4.0f;
    case 1: return 4.0f;
    default: return 1.0f;
    }
}

// cEffectSkidmarks::Shutdown()  (OG 0x0047a6d0, 0x95 bytes; vtable slot 4; PS2 0x002faf50) — assert the effect
// is still live, tear down + free its render group (@+0x1c), unload the trail textures per trail-type (@+0x2c:
// type 1 uses two textures @+0x28/+0x24, types 0/2 just @+0x24), free the material (@+0x20), and delete the
// quad buffer (@+0x4). PS2 shape: `delete m_renderGroup` and one case per type, each unloading its own
// textures; VC6 tail-merges the identical case bodies into the OG layout (the old shared-tail goto was the floor).
void cEffectSkidmarks::Shutdown()
{
    if (!IsInitialised())
        Fatal("Skidmark Effect already shut down.");
    delete m_renderGroup;
    m_renderGroup = 0;
    switch (type) {
    case 0:
        gpRenderer->UnloadTexture(m_texture, 1);
        break;
    case 1:
        gpRenderer->UnloadTexture(m_texture2, 1);
        gpRenderer->UnloadTexture(m_texture, 1);
        break;
    case 2:
        gpRenderer->UnloadTexture(m_texture, 1);
        break;
    }
    gpRenderer->UnloadMaterial(m_material);
    delete[] m_ends;
    m_ends = 0;
    delete[] m_tracks;
    m_tracks = 0;
}

// cEffectSkidmarks::StartSkidmark(float, const Vector&, const Vector&, const cBGRA&)
// (OG 0x0047a780, 0x8f bytes; PS2 0x002fb050) — begin a new skidmark quad. Reuse the first free slot
// (the in-use word is @quad+0x44) if there is one; otherwise append at the end when the buffer still has
// room (@+0x14), bumping the live count. Returns the slot index, or -1 when the buffer is full.
// The PS2 DUPLICATES the whole 0x50-byte field-fill inline in both arms (which is why it is 468 bytes
// against this 143); the PC extracted it into 0x00479f30, a __thiscall on the SLOT taking the four
// arguments plus the owning effect. That helper has no PS2 name and stays declared-only.
int cEffectSkidmarks::StartSkidmark(float t, const Vector &a, const Vector &b, const cBGRA &c)
{
    int count = quadCount;
    int i = 0;
    if (count > 0) {
        cWheelTrack *q = m_tracks;
        do {
            if (q->m_inUse == 0) {
                m_tracks[i].Open(t, a, b, c, this);
                return i;
            }
            i++;
            q++;
        } while (i < count);
    }

    if (count >= quadCapacity)
        return -1;

    m_tracks[count].Open(t, a, b, c, this);
    quadCount = quadCount + 1;
    return count;
}

// sSkidQuad::SetQuad(cRenderGroup*)  (OG 0x00479bc0, 0xd2; PS2 0x2fa280) -- write this quad's four vertices
// (position, colour, texture coord 0) into the group's vertex buffer at ring slot m_index. A degenerate quad
// (the new right corner within 0.01 of the old left one) is skipped. Returns 0 when nothing was written.
int sSkidQuad::SetQuad(cRenderGroup *group)
{
    Vector gap(m_pos[3].x - m_pos[0].x, m_pos[3].y - m_pos[0].y, m_pos[3].z - m_pos[0].z);
    if (gap.GetLengthSquared() < 0.0001f)
        return 0;
    cVertexBuffer *buffer = group->fc;
    int first = m_index * 4;
    if (!buffer->Open(first, 4, 1, 0))
        return 0;
    buffer->SetVertex(first);
    for (int i = 0; i < 4; i++) {
        buffer->SetVector(m_pos[i]);
        buffer->SetColour(m_colour[i]);
        buffer->SetTextureCoord(0, m_uv[i]);
        buffer->SetNextVertex();
    }
    buffer->Close(1);
    return 1;
}
// cWheelTrack::CalculateDirections(const Vector&,const Vector&,Vector&,Vector&)  (OG 0x00479ca0, 0x1d5; PS2 0x002fa3f0) --
// the step from the last point to a, and half the track width across it (at right angles to b). The first step of a trail
// also gives the start edge its width. Returns 0 when there is no step.
int cWheelTrack::CalculateDirections(const Vector &a, const Vector &b, Vector &side, Vector &step)
{
    step = a;
    step -= m_dirA;
    side.CrossProduct(step, b);
    float lengthSquared = side.GetLengthSquared();   // [inferred] the same text as in 0x00443cd0
    float length = (float)sqrt(lengthSquared);
    if (length < 0.0001f)
        return 0;
    side /= length;
    side *= m_width * 0.5f;
    if (m_dirB.GetLengthSquared() < 0.00001f) {
        m_points[0] = m_dirA;
        m_points[1] = m_dirA;
        m_points[0] -= side;
        m_points[1] += side;
    }
    m_dirA = a;
    m_dirB = side;
    m_dirC = step;
    return 1;
}

// cWheelTrack::GenerateStrip(sSkidQuad&, const Vector&, const Vector&, const cBGRA&, cEffectSkidmarks*)
// (OG 0x0047a000, 0x1fd; PS2 0x2fa6e0) -- build the next quad of this trail: from the last edge (points and
// colour, texture V) to the new edge a -/+ side in colour c, its V advanced by the step length over the track
// width times the texture's aspect ratio. Every fourth frame the new edge becomes the track's last edge and a
// fresh ring index is taken; otherwise the quad keeps overwriting the current one. Returns 0 when
// CalculateDirections finds no step. Statement order is the PS2 twin's.
int cWheelTrack::GenerateStrip(sSkidQuad &quad, const Vector &a, const Vector &b, const cBGRA &c,
                               cEffectSkidmarks *owner)
{
    Vector side;
    Vector step;
    quad.m_index = m_quadIndex;
    if (!CalculateDirections(a, b, side, step))
        return 0;
    float length = step.GetLengthSquared();
    float v = m_texV + (SquareRoot(length) / m_width) * owner->GetTextureAspectRatio();
    quad.m_pos[0] = m_points[0];
    quad.m_pos[1] = m_points[1];
    quad.m_pos[2] = a;
    quad.m_pos[3] = a;
    quad.m_pos[2] -= side;
    quad.m_pos[3] += side;
    quad.m_colour[0] = m_colour;
    quad.m_colour[1] = m_colour;
    quad.m_colour[2] = c;
    quad.m_colour[3] = c;
    quad.m_uv[0] = cTextureUV(0.0f, m_texV);
    quad.m_uv[1] = cTextureUV(1.0f, m_texV);
    quad.m_uv[2] = cTextureUV(0.0f, v);
    quad.m_uv[3] = cTextureUV(1.0f, v);
    if ((owner->frame & 3) == 0) {
        m_points[1] = quad.m_pos[3];
        m_points[0] = quad.m_pos[2];
        m_colour = quad.m_colour[2];
        m_texV = v;
        m_quadIndex = (int)owner->GetNewQuadIndex();
    } else {
        quad.m_index = m_quadIndex;
    }
    return 1;
}

// cWheelTrack::Close()  (OG 0x0047a200, 0xa1 bytes) -- free the slot again.
void cWheelTrack::Close()
{
    m_width = 0;
    m_points[0] = Vector(0.0f, 0.0f, 0.0f);
    m_points[1] = Vector(0.0f, 0.0f, 0.0f);
    m_dirA = Vector(0.0f, 0.0f, 0.0f);
    m_dirB = Vector(0.0f, 0.0f, 0.0f);
    m_dirC = Vector(0.0f, 0.0f, 0.0f);
    m_colour = cBGRA(0, 0, 0, 0);
    m_inUse = 0;
    m_quadIndex = 0;
}
// cEffectSkidmarks::GetRealNumQuads() const  (OG 0x0047a810, 0xd) -- quads written so far. LR2.MAP lists it as unused.
int cEffectSkidmarks::GetRealNumQuads() const
{
    int n = (int)writeIndex;
    if (n > m_ringQuads)
        n = m_ringQuads;
    return n;
}

// cEffectSkidmarks::AddSkidmark(int, const Vector&, const Vector&, const cBGRA&)
// (OG 0x0047a820, 0x77 bytes; PS2 AddSkidmark__16cEffectSkidmarksFiRC6VectorRC6VectorRC5cBGRA) --
// extend an EXISTING trail rather than starting one. Bails out entirely below detail level 6 or on a
// negative handle; otherwise builds the next quad of trail `handle` (its cWheelTrack) into a stack sSkidQuad, SetQuads it, and on success
// stamps two 16-bit counts derived from the clamped ring cursor into the object at +0x1c.
// **SIGNATURE NOW ORACLE-ATTESTED** -- Skidmark.h had it marked [SIGNATURE FROM THE CALL SITE ONLY].
// The +0x1c pointer is RE-READ for each of the two stores, so it is not cached in a local.
void cEffectSkidmarks::AddSkidmark(int handle, const Vector &a, const Vector &b, const cBGRA &c)
{
    if (gpRenderer->m_detailLevel > 5 && handle >= 0) {
        sSkidQuad quad;
        m_ends[handle].Move(m_renderGroup, 0.0f);       // port: the piece may be finished and never written again
        if (m_tracks[handle].GenerateStrip(quad, a, b, c, this) != 0
            && quad.SetQuad(m_renderGroup) != 0) {
            m_ends[handle].Store(quad, m_renderGroup);                 // port
            int n = GetRealNumQuads();
            m_renderGroup->f0 = (unsigned short)(n + n);
            m_renderGroup->f2 = (unsigned short)(n * 4);
        }
    }
}

// cEffectSkidmarks::Reset()  (OG 0x0047a330, 0xb8 bytes; PS2 Reset__16cEffectSkidmarksFv 0x002FAA70,
// 0x12c) -- clear the live-quad count and the ring cursor, then ask the device behind the render group
// for a write of (0, count*4, 1, 0); on a 1 answer, open it, replay count*4 VERTICES (field +0x10 is a
// QUAD count -- BOTH platforms multiply it by four) as SetVector/SetColour/SetTextureCoord(0, ..) of zeroed
// temporaries followed by SetNextVertex, and close. The device is the group's cVertexBuffer (21.12.2026: the
// slots the old placeholder view read off the bytes -- 1/2/19/20/30/34/36 -- are exactly its Open/Close/
// SetVertex/SetNextVertex/SetVector/SetColour/SetTextureCoord, as in sSkidQuad::SetQuad). PS2 body is the same shape; its vcall displacements are PC + 8
// for slots 1/2/19/20 but PC + 4 for 30/34/36, i.e. the two vtables differ by one slot in that range
// (the documented PC/PS2 vtable-length caveat -- mapped by ADDRESS, not by length).
// The loop counter is UNUSED in the body, which is why VC6 counts DOWN in a register
// (`cmp edi,ebx / jle` guard, `dec edi / jnz` tail) while the PS2 counts up -- same `for`.
// The +0x10 and +0x1c slots sit inside pad10/pad1c and are reached by a base cast, exactly as
// Render()/RenderDirectly() do; the spine struct is not reshaped for one function.
void cEffectSkidmarks::Reset()
{
    cRenderGroup *rg = m_renderGroup;
    int quads = m_ringQuads;
    quadCount = 0;
    writeIndex = 0;
    gGroundTraces.Reset();                      // port
    gSplashes.Reset();
    cVertexBuffer *buffer = rg->fc;
    int verts = quads * 4;
    for (int i = 0; i < quadCapacity; i++)      // port
        m_ends[i] = sTrackEnd();

    if (buffer->Open(0, verts, 1, 0) == 1) {
        buffer->SetVertex(0);
        for (int i = 0; i < verts; i++) {
            buffer->SetVector(Vector(0.0f, 0.0f, 0.0f));
            buffer->SetColour(cBGRA(0, 0, 0, 0));
            buffer->SetTextureCoord(0, cTextureUV(0.0f, 0.0f));
            buffer->SetNextVertex();
        }
        buffer->Close(1);
    }
}

// cEffectSkidmarks::CloseSkidmark(int&)  (OG 0x0047a8a0; PS2 0x002fb330) -- end a trail and drop the
// caller's handle.
void cEffectSkidmarks::CloseSkidmark(int &handle)
{
    if (handle >= 0) {
        m_tracks[handle].Close();
        handle = -1;
    }
}

// PC 0x0047a2d0, PS2 0x002fa9b0.
cEffectSkidmarks::cEffectSkidmarks(int trailType, int maxQuads, int growth)
{
    type = trailType;
    frame = 0;
    quadCapacity = growth;
    quadCount = 0;
    writeIndex = 0;
    m_ringQuads = maxQuads;
    indexMask = (unsigned int)(maxQuads - 1);
    m_tracks = 0;
    m_ends = 0;
    m_renderGroup = 0;
    if (!IsPower2(maxQuads))
        Fatal("MaxQuads in Skidmark should be power of 2.");
}

// cWheelTrack::cWheelTrack()  (OG 0x00479e80, 0xa6 bytes; PS2 0x002fa650) -- zero every field, in member
// order (the PS2 runs the empty Vector array ctor first, then the body).
cWheelTrack::cWheelTrack()
{
    m_width = 0;
    m_points[0] = Vector(0.0f, 0.0f, 0.0f);
    m_points[1] = Vector(0.0f, 0.0f, 0.0f);
    m_colour = cBGRA(0, 0, 0, 0);
    m_dirA = Vector(0.0f, 0.0f, 0.0f);
    m_dirB = Vector(0.0f, 0.0f, 0.0f);
    m_dirC = Vector(0.0f, 0.0f, 0.0f);
    m_inUse = 0;
    m_quadIndex = 0;
    m_texV = 0;
}

// cWheelTrack::Open(float, const Vector &, const Vector &, const cBGRA &, cEffectSkidmarks *)  (OG 0x00479f30, 0xd0 bytes)
// -- start a trail at one point; the first step gives it its width. b is not used.
void cWheelTrack::Open(float t, const Vector &a, const Vector &/*b*/, const cBGRA &c, cEffectSkidmarks *owner)
{
    m_width = t;
    m_points[0] = a;
    m_points[1] = a;
    m_colour = c;
    m_dirA = a;
    m_dirB = Vector(0.0f, 0.0f, 0.0f);
    m_dirC = Vector(0.0f, 0.0f, 0.0f);
    m_inUse = 1;
    m_quadIndex = (int)owner->GetNewQuadIndex();
}

#include "PrimitiveBuffer.h"

// [inferred] The two small helpers: VC6 builds the texture blends with the array helper here, which its inline budget gives
// only if two more calls than the written-out form are expanded. The PS2 build shows just their effect.
static inline void SetFlag0(cRenderGroup *group) { group->m_flags.m_flag0 = 1; }
static inline unsigned short *GetIndices(cPrimitiveBuffer *buffer) { return buffer->indexBase; }

// cEffectSkidmarks::Initialise()  (OG 0x0047a3f0, 0x2d1; PS2 0x002faba0, slot 0) -- the wheel tracks, the material and
// texture of this kind of trail, and the render group with two triangles for every quad of the ring.
void cEffectSkidmarks::Initialise()
{
    if (IsInitialised())
        Fatal("Skidmark Effects already initialised.");
    m_tracks = new cWheelTrack[(size_t)quadCapacity];
    m_ends = new sTrackEnd[(size_t)quadCapacity];
    writeIndex = 0;
    quadCount = 0;

    cShadeProps shade;
    shade.f04 = cRGBA(0, 0, 0, 0);
    shade.f08 = cRGBA(0, 0, 0, 0);
    shade.f0c = cRGBA(0, 0, 0, 0);
    shade.f10 = 0.0f;
    shade.f18 = 1.0f;
    shade.f00 = 6;
    shade.f14 = 0.0f;
    m_material = gpRenderer->LoadMaterial(shade, 0);
    switch (type) {
    case 0:
        m_texture = gpRenderer->LoadTexture("Game Data\\Common\\Effects\\Common\\Textures\\Roadmarks\\Skidmark1.tga", 0, -1, 1, 1);
        break;
    case 1:
        m_texture = gpRenderer->LoadTexture("Game Data\\Common\\Textures\\CorkScrew_Furrow_01.tga", 0, -1, 1, 1);
        m_texture2 = gpRenderer->LoadTexture("Game Data\\Common\\Textures\\CorkScrew_Furrow_02.tga", 0, -1, 1, 1);
        break;
    case 2:
        m_texture = gpRenderer->LoadTexture("Game Data\\Common\\Textures\\Ice_Cracks\\IceCracks.tga", 0, -1, 1, 1);
        break;
    }

    m_renderGroup = new cRenderGroup;
    int numVertices = m_ringQuads * 4;
    int numIndices = m_ringQuads * 6;
    m_renderGroup->SetVertexBuffer(gpRenderer->CreateVertexBuffer(13, numVertices, 1, 1));
    m_renderGroup->SetPrimitiveBuffer(gpRenderer->CreatePrimitiveBuffer(PRIMITIVE_TYPE_0, numIndices));
    m_renderGroup->SetMaterial(m_material);
    m_renderGroup->SetFlag6(1);
    SetFlag0(m_renderGroup);
    m_renderGroup->m_textureBlends.Clear();
    m_renderGroup->m_textureBlends.AddBlend(0, m_texture, 0, 3);

    short corners[6] = { 0, 1, 2, 2, 1, 3 };
    cPrimitiveBuffer *buffer = m_renderGroup->GetPrimitiveBuffer();
    if (buffer->Open(0, 0, 1) == 1) {
        unsigned short *index = GetIndices(buffer);
        for (int quad = 0; quad < m_ringQuads; quad++) {
            for (int i = 0; i < 6; i++) {
                *index++ = (unsigned short)(quad * 4 + corners[i]);
            }
        }
        buffer->Close(1, 1);
    }
    Reset();
    gpRenderer->FinaliseRenderGroup(*m_renderGroup);
}

// port
sTrackEnd::sTrackEnd() : m_quad(), m_before(), m_vBefore(0.0f), m_step(0), m_back(0.0f)
{
    m_quad.m_index = -1;
}

// Remembers the piece that was just written to the vertex buffer. If it is the one of the step before, it has only become longer;
// otherwise it is new and began where the last one ended.
void sTrackEnd::Store(const sSkidQuad &quad, cRenderGroup *group)
{
    const unsigned int step = cGameLoopTimeController::GetLoopTimeController().m_f4;
    const bool longer = m_quad.m_index == quad.m_index;
    if (m_quad.m_index >= 0 && m_step == step) {        // two wheels lay the same track: it jumps between them, as in retail
        for (int i = 0; i < 2; i++)
            m_before[i] = quad.m_pos[2 + i];
        m_vBefore = quad.m_uv[2].v;
    } else if (longer) {
        for (int i = 0; i < 2; i++)
            m_before[i] = m_quad.m_pos[2 + i];
        m_vBefore = m_quad.m_uv[2].v;
    } else {
        Move(group, 0.0f);              // the last one stays as it was laid
        for (int i = 0; i < 2; i++)
            m_before[i] = quad.m_pos[i];
        m_vBefore = quad.m_uv[0].v;
    }
    m_quad = quad;
    m_step = step;
    m_back = 0.0f;
}

void sTrackEnd::Move(cRenderGroup *group, float back)
{
    if (m_quad.m_index < 0 || m_back == back)
        return;
    sSkidQuad moved = m_quad;
    for (int i = 0; i < 2; i++) {
        Vector way = m_before[i];
        way -= m_quad.m_pos[2 + i];
        moved.m_pos[2 + i].AddScaled(back, way);
        moved.m_uv[2 + i].v += back * (m_vBefore - m_quad.m_uv[2 + i].v);
    }
    if (moved.SetQuad(group) != 0)
        m_back = back;
}
