// Flame Trail.cpp — cEffectFlameTrails (car flame-trail particle effect). PS2 twin Flame Trail.cpp /
// cEffectFlameTrails. Backend base. Created by cEffectsManager::InitialiseObject (+0x88, new 0x4440).

#include "FloatBits.h"
#include "FloatToInt.h"   // FloatToInt (attested header inline)
#include <math.h>
#include "FlameTrail.h"
#include "GameLoopTimeController.h"
#include "SubFrame.h"
#include "MathsConstants.h"

// The constants of the effect, in the order of LR2.MAP (all unused there: the PS2 linker dropped them) and of the image.
const float cEffectFlameTrails::m_MaxSectionTime = 3.0f;                                               // 0x00532f14
const float cEffectFlameTrails::m_InitialFade = m_MaxSectionTime - m_MaxSectionTime * 0.05f;           // 0x00572688
const float cEffectFlameTrails::m_TerminalFade = m_MaxSectionTime * 0.3f;                              // 0x0057268c
const float cEffectFlameTrails::m_MaxSectionLength = 3.0f;                                             // 0x00532f18
const float cEffectFlameTrails::m_InvMaxSectionLength = 1.0f / m_MaxSectionLength;                     // 0x00572698
const float cEffectFlameTrails::m_MaxSectionLengthSQ = m_MaxSectionLength * m_MaxSectionLength;        // 0x00572694
const float cEffectFlameTrails::m_MaxLinkedLengthSQ = 25.0f;                                           // 0x00532f1c
const float cEffectFlameTrails::m_FrameRate = 0.1f;                                                    // 0x00532f20
const float cEffectFlameTrails::m_MaxSectionHeight = 0.75f;                                            // 0x00532f24
const float cEffectFlameTrails::m_Grow = 0.8f;                                                         // 0x00532f28
const float cEffectFlameTrails::m_Hold = 0.5f;                                                         // 0x00532f2c
const float cEffectFlameTrails::m_SegWidth = 0.4f;                                                     // 0x00532f30
const float sFlameTrail::TextureScalar = 0.25f;                                                        // 0x00532f34
const float sFlameTrail::IntensityScalar1 = 0.05f;                                                     // 0x00532f38
const float sFlameTrail::IntensityScalar2 = 0.2f;                                                      // 0x00532f3c

// OG 0x00475c90; PS2 __ct__18cEffectFlameTrailsFv 0x00359f20.
// Vector members give every point its implicit constructor; MSVC emits
// the array construction loop instead of a hand-written helper call.
cEffectFlameTrails::cEffectFlameTrails() : field4(0), primitive(0)
{
}

// cEffectFlameTrails::Render()  (OG 0x004761e0, vtable slot 2; PS2 cEffectFlameTrails::Render) -- when any trail
// record is live (field4 > 0), dispatch the trail batch through the renderer's context (cRenderer+0x7c) slot 0,
// with the last draw order but one, ((field1c-1) << field14) - 1.
void cEffectFlameTrails::Render()
{
    if (field4 > 0) {
        gpRenderer->AddSorted(RENDER_TYPE_4, 0, this,
                              ((gpRenderer->sortedCache->tableSize - 1) << gpRenderer->sortedCache->field14) - 1);
    }
}

// cEffectFlameTrails::Shutdown()  (OG 0x00475fe0, vtable slot 4; PS2 cEffectFlameTrails::Shutdown) -- release
// all render resources the paired Initialise (slot 0, 0x00475ce0) acquired: destroy + free the +0x4428 trail
// geometry primitive, unload the 8 flame textures high->low, then free the trail material. Uses the renderer
// singleton gpRenderer (0x00549dfc).
void cEffectFlameTrails::Shutdown()
{
    cRenderGroup *prim = primitive;
    if (prim) {
        delete prim;
        primitive = 0;
    }
    for (int i = 7; i >= 0; i--)
        gpRenderer->UnloadTexture(textures[i], 1);
    gpRenderer->UnloadMaterial(material);
}

// cAtomPhysics::PhysicsDeltaMS — the per-tick physics delta in ms (global @0x00579114).
#include "MobilePhysics.h"   // cAtomPhysics::PhysicsDeltaMS (0x00579114)

// cEffectFlameTrails::Reset()  (OG 0x00476040, 0x49; PS2 Reset__18cEffectFlameTrailsFv 0x35a340) — reset the
// trail run state: clear the run flag (+4) and counters (+0x4430/+0x443c), seed the step budget (+0x4438 =
// 0x80000), and set the per-tick advance (+0x4434) = round(PhysicsDeltaMS/80 * 65536).
void cEffectFlameTrails::Reset()
{
    field4 = 0;
    field4430 = 0;
    float v = 65536.0f * (cAtomPhysics::PhysicsDeltaMS / 80.0f);
    int i = FloatToInt(v);   // dev inline (include/FloatToInt.h): fld/fistp, round-to-nearest
    field4438 = 0x80000;
    field4434 = i;
    field443c = 0;
    for (sFlameTrailEnd &end : m_ends)      // port
        end.m_phys = 0;
}

// cEffectFlameTrails::Update()  (OG 0x00476090, 0x144; PS2 Update__18cEffectFlameTrailsFv 0x35a3d0) -- step the
// texture animation, burn every trail point's width down by the physics step and drop each trail that has
// burnt out: the last trail takes its slot, and links to either are patched first.
int cEffectFlameTrails::Update()
{
    float dt = cAtomPhysics::PhysicsDeltaTime;
    field4430 += field4434;
    if (field4430 >= field4438)
        field4430 -= field4438;
    int texture = textures[field4430 >> 16];
    primitive->m_textureBlends.m_blends[0].m_state.m_texture = (short)texture;

    sFlameTrail *tr = trails;
    for (int i = 0; i < field4; i++, tr++) {
        int alive = 0;
        for (int j = 0; j < tr->m_count; j++) {
            float &width = tr->m_points[j].m_width;
            width -= dt;
            if (HasSignBit(width))   // the sign bit: burnt out
                width = 0.0f;
            alive |= FloatBits(width);
        }
        if (alive == 0) {
            if (field4 > 1) {
                sFlameTrail *last = &trails[field4 - 1];
                for (int k = 0; k < field4; k++) {
                    if (&trails[k] != tr) {
                        if (trails[k].m_prev == tr)
                            trails[k].m_prev = 0;
                        else if (trails[k].m_prev == last)
                            trails[k].m_prev = tr;
                        if (trails[k].m_next == tr)
                            trails[k].m_next = 0;
                        else if (trails[k].m_next == last)
                            trails[k].m_next = tr;
                    }
                }
                *tr = *last;
            }
            i--;
            field4--;
            tr--;
        }
    }
    return 1;
}

#include "ActiveLights.h"   // cActiveLights (SetupLights' 4th argument)
#include "VertexBuffer.h"   // cVertexBuffer (the group's +0xc buffer: Open/SetVector/SetColour/...)
#include "TextureUV.h"      // cTextureUV
#include "BGRA.h"           // cBGRA::operator*= (inlined colour fade)

// MIN/MAX as macros [inferred names]: both builds evaluate the winning operand TWICE (PC re-runs the
// compare chain, PS2 re-runs the c.olt/c.ole ladder), which only a macro expansion produces.
#define MIN(a, b)   (((a) < (b)) ? (a) : (b))
#define MAX(a, b)   (((a) > (b)) ? (a) : (b))

// port
void cEffectFlameTrails::StoreEnd(const cAtomPhysics *phys, const Vector &position)
{
    const unsigned int step = cGameLoopTimeController::GetLoopTimeController().m_f4;
    sFlameTrailEnd *end = 0;
    for (sFlameTrailEnd &e : m_ends) {
        if (e.m_phys == phys) {
            end = &e;
            break;
        }
        if (e.m_phys == 0 || e.m_step + 1 < step)       // free, or its trail has ended
            end = &e;
    }
    if (end == 0)
        return;                     // such a trail is drawn as in retail
    if (end->m_phys != phys || end->m_step + 1 < step)
        end->m_before = position;
    else if (end->m_step != step)
        end->m_before = end->m_now;
    end->m_phys = phys;
    end->m_now = position;
    end->m_step = step;
}

// Moves `end`, the last point of the trail, back to where the picture is, if this trail is the one still growing. Returns by how much the
// row of trails that `trail` is a part of gets shorter.
float cEffectFlameTrails::GetSubFrameEnd(const sFlameTrail &trail, sFlameTrailPoint &end) const
{
    const sFlameTrail *last = &trail;
    while (last->m_next != 0)
        last = last->m_next;
    if (gWorldSubFrame == 0.0f || last->m_count < 2)
        return 0.0f;
    const sFlameTrailPoint &point = last->m_points[last->m_count - 1];
    for (const sFlameTrailEnd &e : m_ends) {
        if (e.m_phys != last->m_phys || e.m_step + 1 != cGameLoopTimeController::GetLoopTimeController().m_f4)
            continue;
        Vector gap = e.m_now;
        gap -= point.m_position;
        if (last->m_state != 1 || gap.GetLengthSquared() > 0.0001f)
            return 0.0f;                    // nothing was added with this step
        Vector back = e.m_before;
        back -= e.m_now;
        const float distance = back.GetLength();
        if (distance < 0.001f)
            return 0.0f;
        float shorter = distance * gWorldSubFrame;     // below 0: longer
        if (shorter > point.m_length)       // very fast cars lay several points at once
            shorter = point.m_length;
        if (last == &trail) {
            back *= shorter / distance;
            end.m_position += back;
            end.m_length -= shorter;
        }
        return shorter;
    }
    return 0.0f;
}

// cEffectFlameTrails::RenderDirectly(void*)  (OG 0x00476220, 0x491; PS2 RenderDirectly__18cEffectFlameTrailsFPv
// 0x0035a650) -- draw every live trail as a triangle strip of three vertices per point.
//
// When a trail was added since the last draw (+0x443c == 1) the remaining-length value (f210) is rebuilt
// for every trail chain: walk from each chain's newest trail back through m_prev, summing 0.2 * segment
// length from the last point down. Then, for each trail with at least two points, open the render group's
// vertex buffer for count*3 vertices and emit per point: the centre (top UV), centre+side lifted by the
// trail height, centre-side (bottom UV). The colour fades over the point's last m_TerminalFade of life
// and with the trail's run-in (f20c, grows 0.05/len) and run-out (f210, shrinks 0.2/len); the height
// follows the same two values clamped below at 0.5, scaled by m_mode * 0.75. Close the buffer, store the
// counts in the group, draw it.
void cEffectFlameTrails::RenderDirectly(void *)
{
    cVertexBuffer *vb = primitive->fc;
    cActiveLights lights;
    int i;
    Vector v;

    cTextureUV uvTop(0.0f, 0.0f);
    cTextureUV uvBottom(0.0f, 0.9f);

    if (field443c == 1) {
        field443c = 0;
        sFlameTrail *trail;
        for (i = 0, trail = trails; i < field4; i++, trail++) {
            if (trail->m_next == 0) {
                float length = 0.0f;
                for (sFlameTrail *t = trail; t; t = t->m_prev) {
                    for (int j = t->m_count - 1; j > 0; j--)
                        length += sFlameTrail::IntensityScalar2 * t->m_points[j].m_length;
                    t->f210 = length;
                }
            }
        }
    }

    lights.mask = 0;
    {
        Vector centre(0.0f, 0.0f, 0.0f);
        gpRenderer->SetupLights(&centre, 0.0f, 0, lights);
    }
    gpRenderer->SetNoWorldMatrix();

    sFlameTrail *trail = trails;
    for (i = 0; i < field4; i++, trail++) {
        if (trail->m_count >= 2 && vb->Open(0, trail->m_count * 3, 1, 1) == 1) {
            uvTop.u = uvBottom.u = trail->f208;
            float runIn = trail->f20c;
            // port: the last point between two steps; the fire dies down towards the end of the whole row of trails
            sFlameTrailPoint end = trail->m_points[trail->m_count - 1];
            const float shorter = GetSubFrameEnd(*trail, end);
            float runOut = trail->f210 - sFlameTrail::IntensityScalar2 * shorter;
            float scale = m_MaxSectionHeight * trail->m_mode;
            vb->SetVertex(0);

            const sFlameTrailPoint *pt = trail->m_points;
            for (int j = trail->m_count - 1; j >= 0; j--) {
                float fade = (pt->m_width < m_TerminalFade) ? (1.0f / m_TerminalFade) * pt->m_width : 1.0f;
                fade *= MIN(MIN(runIn, runOut), 1.0f);
                float height = scale * MIN(MIN(runIn, MAX(runOut, 0.5f)), 1.0f);
                cBGRA colour(0xffffffff);
                colour *= fade;
                const Vector &pos = pt->m_position;
                Vector side = pt->m_side;

                vb->SetVector(pos);
                vb->SetColour(colour);
                vb->SetTextureCoord(0, uvTop);
                vb->SetNextVertex();

                v.x = pos.x + side.x;
                v.y = pos.y + height;
                v.z = pos.z + side.z;
                vb->SetVector(v);
                vb->SetColour(colour);
                vb->SetTextureCoord(0, uvBottom);
                vb->SetNextVertex();

                v.x = pos.x - side.x;
                v.z = pos.z - side.z;
                vb->SetVector(v);
                vb->SetColour(colour);
                vb->SetTextureCoord(0, uvBottom);
                vb->SetNextVertex();

                if (j > 0) {                // port: retail also adds the length behind the last point, and does not use it
                    pt = j == 1 ? &end : pt + 1;
                    uvTop.u += sFlameTrail::TextureScalar * pt->m_length;
                    uvBottom.u = uvTop.u;
                    runIn += sFlameTrail::IntensityScalar1 * pt->m_length;
                    runOut -= sFlameTrail::IntensityScalar2 * pt->m_length;
                }
            }

            vb->Close(1);
            primitive->f2 = (unsigned short)(trail->m_count * 3);
            primitive->f0 = (unsigned short)((trail->m_count - 1) * 4);
            gpRenderer->ProcessAndRenderGeometry(*primitive);
        }
    }
}

// cEffectFlameTrails::DropTrail(Vector&, Vector&, cAtomPhysics*, int)  (OG 0x004766c0, 0xfc bytes;
// PS2 DropTrail__18cEffectFlameTrailsFR6VectorR6VectorP12cAtomPhysicsi @0x35acf0) -- the per-frame
// entry point: find this emitter's live trail and either extend it, cap it, or start a new one.
//
// Search the live records for one whose owner is this cAtomPhysics. If there is none, start a fresh
// trail. If there is one, measure from its LAST point: past 25.0 units the trail is closed (mode 2) and
// a new one started from scratch; at the 16-point cap it is closed and a new one started CONTINUING it;
// otherwise the point is appended in place.
//
// SHAPES PINNED FROM THE LISTING:
//  (1) +0x443c IS SET FIRST, before anything else in the body.
//  (2) THE MATCH TEST IS A `&&`: `cmp [edx+0x200],1` / `jnz <increment>` then `cmp [edx+0x214],ebx` /
//      `jz <found>` -- both failures fall through to the SAME increment, which is the 41x signature.
//  (3) THE 25.0f COMPARE IS THE CinematicOperator/ExplosionScreenFlash REGISTER-SQUARING RUN, COPIED
//      VERBATIM: `fld st(0)` / `fmul st,st(1)` / `fld st(2)` / `fmul st,st(3)` / `faddp` / `fld st(3)`
//      / `fmul st,st(4)` / `faddp`. Summation order dz, dy, dx. There is NO sqrt -- the squared length
//      is compared directly, so the threshold is 25.0f (0x00532f1c = 0x41c80000), i.e. 5 units.
//  (4) `test ah,0x41` after the `fcomp` is C0|C3, so `jnz` means NOT GREATER -- the FALL-THROUGH arm is
//      the "too far, close it and start over" one.
//  (5) THE POSITION IS COPIED BY VALUE into three stack slots by INTEGER moves (28c/28e), with the
//      16-bit count load SCHEDULED between the second and third -- scheduling, not source order.
//  (6) The point array is stride 0x20 from the record base and the count is a WORD at +0x204, so the
//      last point is `tr + cnt * 0x20 - 0x20`; the OG spells that `shl eax,5` + `[eax+edx-0x20]`.
//  (7) THE POINTER ADVANCE BELONGS IN THE for-HEADER, NOT AT THE END OF THE BODY. Written as a
//      trailing `tr += 0x220;` the whole function was 98.8%% with exactly one instruction misplaced
//      (`add edx,544` emitted BEFORE `inc eax` instead of after). `for (i = 0; i < n; i++, tr += 0x220)`
//      puts the counter first and took it to 100%%. The comma operator's order is the emitted order.
void cEffectFlameTrails::DropTrail(Vector &pos, Vector &dir, cAtomPhysics *phys, int half)
{
    field443c = 1;
    StoreEnd(phys, pos);            // port
    sFlameTrail *tr = trails;
    int n = field4;
    for (int i = 0; i < n; i++, tr++) {
        if (tr->m_state == 1 && tr->m_phys == phys) {
            Vector p = pos;
            short cnt = tr->m_count;
            sFlameTrailPoint *last = &tr->m_points[cnt - 1];
            float dx = p.x - last->m_position.x;
            float dy = p.y - last->m_position.y;
            float dz = p.z - last->m_position.z;
            if (dz * dz + dy * dy + dx * dx > m_MaxLinkedLengthSQ) {
                tr->m_state = 2;
                break;
            }
            if (cnt == 0x10) {
                tr->m_state = 2;
                StartANewTrail(pos, dir, phys, half, tr);
                return;
            }
            ExtendTrail(pos, dir, half, tr);
            return;
        }
    }
    StartANewTrail(pos, dir, phys, half, 0);
}

// cEffectFlameTrails::StartANewTrail(Vector&, Vector&, cAtomPhysics*, int, sFlameTrail*)
// (OG 0x004767c0, 0x2c8 bytes; PS2 @0x35adf0) -- body-confirmed against the twin.
//
// Claim the next free trail slot (32 max) and seed it. A trail is an array of points at stride 0x20
// (position, length, ..., width) with its point COUNT at +0x204 and its mode at +0x206.
//
// When `prev` is null this is a fresh trail: one point at `pos`, zero length. When `prev` is given the new
// trail CONTINUES it -- the previous trail's last point is copied in as point 0 and the new position
// becomes point 1, so the two join seamlessly. The continuation also inherits the previous trail's texture
// UV and advances it by 0.25/0.05 per point along that trail, wrapping the U with fmod(u, 1.0).
//
// A continuation is CAPPED at 3.0 units: a longer gap is clamped back along the direction and the
// remainder handed to DropTrail, which starts yet another trail -- that is how a fast-moving emitter still
// produces evenly-spaced segments instead of one long stretched quad.
void cEffectFlameTrails::StartANewTrail(Vector &pos, Vector &dir, cAtomPhysics *phys, int half,
                                        sFlameTrail *prev)
{
    if (field4 == 0x20)
        return;

    sFlameTrail *tr = &trails[field4++];
    sFlameTrailPoint *pt = tr->m_points;
    tr->m_state = 1;
    tr->m_mode = (half != 1) + 1;
    tr->m_phys = phys;
    tr->f208 = 0.0f;
    tr->f20c = 0.0f;
    tr->f210 = 0.0f;
    tr->m_prev = prev;
    tr->m_next = 0;
    if (prev != 0) {
        pt = &tr->m_points[1];
        tr->f208 = prev->f208;
        tr->f20c = prev->f20c;
        prev->m_next = tr;
        for (int i = 1; i < prev->m_count; i++) {
            tr->f208 += sFlameTrail::TextureScalar * prev->m_points[i].m_length;
            tr->f20c += sFlameTrail::IntensityScalar1 * prev->m_points[i].m_length;
        }
        tr->f208 = (float)fmod(tr->f208, 1.0);
    }

    pt->m_position = pos;
    pt->m_width = m_MaxSectionTime;
    if (half != 0)
        pt->m_width *= 0.5f;

    if (prev != 0) {
        tr->m_count = 2;
        sFlameTrailPoint *last = &prev->m_points[prev->m_count - 1];
        tr->m_points[0] = *last;
        Vector d = pos;
        d -= last->m_position;
        if (IsFlameVertical(d) == 1) {
            field4--;
            return;
        }
        float length = d.GetLength();
        if (length > m_MaxSectionLength) {
            d *= m_MaxSectionLength / length;
            d += last->m_position;
            pt->m_position = d;
            pt->m_length = m_MaxSectionLength;
            UpdateFlamePoint(dir, tr);
            DropTrail(pos, dir, phys, half);
            return;
        }
        pt->m_length = length;
        UpdateFlamePoint(dir, tr);
        return;
    }
    tr->m_count = 1;
    pt->m_length = 0.0f;
}

// cEffectFlameTrails::ExtendTrail(Vector&, Vector&, int, sFlameTrail*)  (OG 0x00476a90, 0x2ae bytes; PS2 0x0035b190) --
// move the trail's newest point along while it is within a segment's length of the one before; past that, add another
// point. A step longer than a segment is cut to one segment and the rest goes back to DropTrail.
void cEffectFlameTrails::ExtendTrail(Vector &pos, Vector &dir, int half, sFlameTrail *tr)
{
    Vector d;
    float length;
    sFlameTrailPoint *pt;
    if (tr->m_count > 1) {
        pt = &tr->m_points[tr->m_count - 2];
        d = pos;
        d -= pt->m_position;
        length = d.GetLength();
        if (length > 0.01f && length < m_MaxSectionLength) {
            pt++;
            if (IsFlameVertical(d))
                return;
            pt->m_position = pos;
            pt->m_length = length;
            pt->m_width = m_MaxSectionTime;
            if (half != 0)
                pt->m_width *= 0.5f;
            UpdateFlamePoint(dir, tr);
            return;
        }
    }

    pt = &tr->m_points[tr->m_count];
    d = pos;
    d -= pt[-1].m_position;
    if (IsFlameVertical(d) == 1)
        return;
    pt->m_position = pos;
    pt->m_width = m_MaxSectionTime;
    if (half != 0)
        pt->m_width *= 0.5f;
    length = d.GetLength();
    if (length >= 0.01f) {
        tr->m_count++;
        if (length > m_MaxSectionLength) {
            d *= m_MaxSectionLength / length;
            d += pt[-1].m_position;
            pt->m_position = d;
            pt->m_length = m_MaxSectionLength;
            UpdateFlamePoint(dir, tr);
            DropTrail(pos, dir, tr->m_phys, half);
            return;
        }
        pt->m_length = length;
        UpdateFlamePoint(dir, tr);
    }
}

// cEffectFlameTrails::IsFlameVertical(Vector)  (OG 0x00476d40, 0x86 bytes / 39 insns; PS2
// IsFlameVertical__18cEffectFlameTrailsF6Vector @0x35b510, 0xF4 -- ratio 0.549) -- does this trail step
// point VERTICALLY?  True iff the delta is long enough AND its NORMALISED y is past 0.75:
//   len2 = d.y*d.y + d.z*d.z + d.x*d.x   (SUMMATION ORDER y, z, x -- 0x00476d40..0x00476d5a, NOT x first);
//   false when len2 is NOT > 1e-4f (0x0052fb5c), i.e. a step shorter than 0.01 units;
//   else normalise by 1/sqrt(len2) and answer |d.y| > 0.75f (0x0052f498).
// THE VECTOR ARRIVES BY VALUE (three pushed dwords; the `ret 0xC` cleans them) AND THE BODY HAS NO FRAME
// OF ITS OWN -- no push, no `sub esp` -- so the three ARGUMENT SLOTS are its only store: the normalisation
// happens IN PLACE at [ESP+4]/[ESP+8]/[ESP+0xc] (0x00476d77/7d/87) and the caller cannot observe it because
// the ret pops the block. Mutate the parameter; do not force MSVC to copy it.
// THE FIRST COMPARE IS `fcom` (NON-popping) BECAUSE len2 MUST SURVIVE ON THE FP STACK FOR THE `fsqrt`; the
// not-greater arm pays for that with the out-of-line `fstp st0` at 0x00476dbf. `test ah,0x41` is C0|C3, so
// `jnz` = NOT GREATER and the FALL-THROUGH is the normalise path. The second compare is `fcomp` (pop), so
// its arm needs no fixup and both false exits share `xor eax,eax / ret 0xC` at 0x00476dc1.
// The absolute value is an integer sign-bit clear through the d.x slot (fabs() would emit the x87 `fabs`), i.e. an
// inlined by-value helper as in Car.cpp and ScOBBox.cpp.
// The test is the dot product with the up vector: PS2 0x0035b5c8 multiplies y by 1 and x, z by 0 before the abs. That
// is what keeps the three normalised components stored on the PC.
static inline float FlameFAbs(float x)   // [inferred]
{
    int i = FloatBits(x) & 0x7fffffff;
    return BitsToFloat(i);
}

int cEffectFlameTrails::IsFlameVertical(Vector d)
{
    float len2 = d.GetLengthSquared();
    if (len2 > 0.0001f) {
        d *= 1.0f / sqrtf(len2);
        Vector up(0.0f, 1.0f, 0.0f);
        float dot = d.Dot(up);
        if (FlameFAbs(dot) > 0.75f)
            return 1;
    }
    return 0;
}
// The cross product of a and b, z first: same shape as CarAI.h's. Name [inferred].
static inline void CrossProduct(Vector &out, const Vector &a, const Vector &b)
{
    float left = a.x * b.y;
    float right = a.y * b.x;
    out.z = left - right;
    left = a.z * b.x;
    right = a.x * b.z;
    out.y = left - right;
    left = a.y * b.z;
    right = a.z * b.y;
    out.x = left - right;
}

// cEffectFlameTrails::UpdateFlamePoint(Vector&, sFlameTrail*)  (OG 0x00476dd0, 0x134; PS2 0x0035b610) -- set the
// newest point's sideways offset: across the last segment and level with the ground, 0.4 long. The second point also
// gives its offset to the first, which had no segment of its own. `dir` is unused in both binaries.
void cEffectFlameTrails::UpdateFlamePoint(Vector &/*dir*/, sFlameTrail *tr)
{
    sFlameTrailPoint *pt = &tr->m_points[tr->m_count - 1];
    Vector d = pt->m_position;
    d -= pt[-1].m_position;
    if (pt->m_length > 0.01f) {
        float inv = 1.0f / pt->m_length;
        d *= inv;
        CrossProduct(pt->m_side, d, Vector(0.0f, 1.0f, 0.0f));
        pt->m_side.y = 0.0f;
        pt->m_side *= pt->m_side.GetLength() * m_SegWidth;
        if (tr->m_count == 2) {
            sFlameTrailPoint *prev = pt - 1;
            prev->m_side = pt->m_side;
        }
    } else {
        pt->m_side = Vector(0.0f, 0.0f, 0.0f);
    }
}

#include "Textures.h"          // cMaterialProps
#include "Lighting.h"          // sColour
#include "PrimitiveBuffer.h"

// cEffectFlameTrails::Initialise()  (OG 0x00475ce0, 0x2f8; PS2 0x00359f90, slot 0) -- the additive material, the eight flame
// textures and the render group: sixteen rows of three vertices, four triangles between neighbouring rows.
void cEffectFlameTrails::Initialise()
{
    cMaterialProps props;
    char name[] = "game data\\common\\textures\\rageflame_01.tga";
    props.props.m_colour0     = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    props.props.m_colour10    = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    props.props.m_colour20    = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    props.props.m_lightColour = sColour(1.0f, 1.0f, 1.0f, 1.0f);
    props.props.m_unknown40   = 0.0f;
    props.props.m_unknown44   = 0.0f;
    props.props.m_blendMode   = 4;
    material = gpRenderer->LoadMaterial(&props, 0);
    for (int i = 0; i < 8; i++) {
        name[37] = (char)(i + '1');
        textures[i] = gpRenderer->LoadTexture(name, 0, -1, 1, 1);
    }

    primitive = new cRenderGroup;
    primitive->SetNumVertices(16 * 3);
    primitive->SetNumPrimitives(15 * 4);
    primitive->SetMaterial(material);
    primitive->SetFlag5(1);
    primitive->SetFlag6(1);
    primitive->m_textureBlends.Clear();
    primitive->m_textureBlends.AddBlend(0, textures[0], 0, 3);
    primitive->SetVertexBuffer(gpRenderer->CreateVertexBuffer(13, 16 * 3, 1, 1));
    primitive->SetPrimitiveBuffer(gpRenderer->CreatePrimitiveBuffer(PRIMITIVE_TYPE_0, 15 * 4 * 3));

    if (primitive->GetPrimitiveBuffer()->Open(0, 0, 1) == 1) {
        int vertex = 0;
        unsigned short *index = primitive->GetPrimitiveBuffer()->indexBase;
        for (int row = 0; row < 15; row++) {
            *index++ = (unsigned short)vertex;
            *index++ = (unsigned short)(vertex + 2);
            *index++ = (unsigned short)(vertex + 5);
            *index++ = (unsigned short)vertex;
            *index++ = (unsigned short)(vertex + 5);
            *index++ = (unsigned short)(vertex + 3);
            *index++ = (unsigned short)vertex;
            *index++ = (unsigned short)(vertex + 1);
            *index++ = (unsigned short)(vertex + 4);
            *index++ = (unsigned short)vertex;
            *index++ = (unsigned short)(vertex + 4);
            *index++ = (unsigned short)(vertex + 3);
            vertex += 3;
        }
        primitive->GetPrimitiveBuffer()->Close(1, 1);
    }
    gpRenderer->FinaliseRenderGroup(*primitive);
    Reset();
}
