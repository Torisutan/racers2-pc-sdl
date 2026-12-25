// Textures.cpp — cTexture / cRenderer / cBaseTexture / cMultiFrameTexture (PC reconstruction).
// PS2 oracle: Textures.cpp / class cTexture,cRenderer,cBaseTexture,cMultiFrameTexture (LR2.MAP).
// Reconstructed leaf-up; see include/Textures.h for layout/anchors. Backend: base (SP6) unless noted.

#include "FloatToInt.h"
#include "Textures.h"
#include "MobilePhysics.h"   // cAtomPhysics::PhysicsDeltaMS
#include "Models.h"          // cModelResources (SetDefaultEnvironmentMap)
#include "TGAReader.h"       // cTGABitmap::LoadFile / ReleaseBitmap (LoadMIPFile)
#include "FMemcpy.h"         // fmemcpy (owner-approved inline-asm copy)
#include "MathsConstants.h"
#include "File.h"            // cFile, FileExists
#include <string.h>
#include <stdlib.h>

// LR2.MAP: MIPExtention (.rodata, Textures.cpp), spelled as attested.
static const char MIPExtention[] = ".MIP";   // 0x005363c0

// strcmp / strcpy inlined as MSVC intrinsics (unrolled compare / strlen + rep movs, as the OG does).
#pragma intrinsic(strcmp, strcpy)

// cBaseTexture::ComputeHash(const char*)  (OG 0x004bffb0, 0x1f bytes)
// Name hash: sum of the (signed) name bytes, masked to a byte. Static (__cdecl, no `this`); the
// low byte is what gets packed into cBaseTexture's flags @+0x06 (bits 6..13).
int cBaseTexture::ComputeHash(const char *name)
{
    int hash = 0;
    while (*name != 0)
        hash += *name++;
    return hash & 0xff;
}

// cMaterialProps::SetAnimName(char*) [inferred]  (OG 0x004c04e0, 0x2b bytes)
// Copy the material name into the record's name field @+0x4c (inline strcpy).
void cMaterialProps::SetAnimName(char *name)
{
    strcpy(this->name, name);
}

// cTexture::LoadNormalMapFile(const char*, cTGABitmap&) [inferred]  (OG 0x004bf920, 0x134 bytes; PC only)
// Load "<name>_NM.MIP"; when it is missing, build "<name>_NM.TGA" from the source image and load that.
int cTexture::LoadNormalMapFile(const char *name, cTGABitmap &bitmap)
{
    char mipName[136];
    int len = strlen(name);
    fmemcpy(mipName, name, len + 1);
    char *extension = &mipName[len - 4];
    strcpy(extension, "_NM");
    strcat(extension, MIPExtention);
    if (!bitmap.LoadFile(mipName, 0)) {
        if (!bitmap.LoadFile(name, 0))
            return 0;
        strcpy(extension, "_NM.TGA");
        gpRenderer->CreateNormalMap(mipName, bitmap);
        bitmap.ReleaseBitmap();
        return LoadMIPFile(mipName, bitmap);
    }
    return 1;
}

// cTexture::LoadMIPFile(const char*, cTGABitmap&)  (OG 0x004bfa60, 0xe4 bytes; PS2 twin)
// PS2 shape: build "<name minus its 4-char extension>.MIP"; load it if present. Otherwise load the source
// TGA, have the renderer build the MIP file from it, drop the bitmap and load the fresh MIP file.
int cTexture::LoadMIPFile(const char *name, cTGABitmap &bitmap)
{
    char mipName[132];
    int len = strlen(name);
    fmemcpy(mipName, name, len + 1);
    strcpy(&mipName[len - 4], MIPExtention);
    if (!bitmap.LoadFile(mipName, 0)) {
        if (!bitmap.LoadFile(name, 0))
            return 0;
        gpRenderer->CreateMipMaps(name, MIPExtention, bitmap);
        bitmap.ReleaseBitmap();
        if (!bitmap.LoadFile(mipName, 0))
            return 0;
    }
    return 1;
}

// cTexture::Load()  (OG 0x004bfd70, 0x238 bytes; PS2 0x0020dff0)
// Read the image file (six faces for a cube map, a normal map for a bump map) and upload it.
int cTexture::Load()
{
    static char *pSuffixes[6] = { "_RT.TGA", "_LF.TGA", "_DN.TGA", "_UP.TGA", "_BK.TGA", "_FR.TGA" };   // 0x0054a50c
    m_delayedLoad = 0;
    if (m_name[0]) {
        int len = strlen(m_name);
        cTGABitmap bitmap;
        if (m_type == 9) {
            int i;
            for (i = len; i >= 0; i--)
                if (m_name[i] == '\\')
                    break;
            SetDefaultSkyBox(strcmp(&m_name[i + 1], "DEFAULT SKY BOX.TGA") == 0);
        }
        if (m_type == 9 && gpRenderer->AreCubeTexturesAvailable() == 1) {
            char mipName[132];
            fmemcpy(mipName, m_name, len + 1);
            for (int i = 0; i < 6; i++) {
                strcpy(&mipName[len - 4], pSuffixes[i]);
                if (LoadMIPFile(mipName, bitmap) != 1)
                    return 0;
                gpRenderer->UploadCubeTexture(field4, bitmap, mipName, i);
                bitmap.ReleaseBitmap();
            }
        } else if (m_type == 3) {
            if (LoadNormalMapFile(m_name, bitmap) == 1) {
                gpRenderer->UploadTexture(field4, bitmap, (eMapType)m_type, m_name);
                bitmap.ReleaseBitmap();
            } else
                return 0;
        } else {
            if (LoadMIPFile(m_name, bitmap) == 1) {
                gpRenderer->UploadTexture(field4, bitmap, (eMapType)m_type, m_name);
                bitmap.ReleaseBitmap();
            } else
                return 0;
        }
    }
    return 1;
}

// cRenderer::CreateTGATexture(const char*, eMapType, int, int, int, int)  (OG 0x004bfb50, 0x18e; PS2 0x0020dc80) -- the
// texture record for an image file: one that already holds it, when sharing is asked for, or else the first free one.
// Returns 0 when all records are taken or the image does not load.
cTexture *cRenderer::CreateTGATexture(const char *name, int type, int c, int inUse, int e, int load)
{
    int hash = cBaseTexture::ComputeHash(name);
    cTGABitmap bitmap;
    if (name[0] == 0)
        inUse = 0;
    if (inUse == 1) {
        if (m_textureHash[hash] && m_textureHash[hash]->IsTextureTheSame(name, hash, type))
            return m_textureHash[hash];
        for (int i = 0; i < 800; i++) {
            if (GetTexture(i)->IsTextureTheSame(name, hash, type))
                return GetTexture(i);
        }
    }
    for (int n = 0; n < 800; n++) {
        if (!GetTexture(n)->IsInUse()) {
            cTexture *texture = GetTexture(n);
            texture->m_inUse = 1;
            texture->m_delayedLoad = 1;
            texture->Initialise(name, (eMapType)type, inUse);
            texture->field4 = n;
            if (load && !texture->Load()) {
                texture->m_inUse = 0;
                return 0;
            }
            m_textureHash[hash] = texture;
            return texture;
        }
    }
    return 0;
}

// cTexture::Initialise(const char*, eMapType, int)  (OG 0x004bfce0, 0x8d bytes; PS2 twin)
// Fill a texture record: name, map type and name hash; not the default sky box until Load finds it is.
void cTexture::Initialise(const char *name, eMapType type, int inUse)
{
    SetTextureInUse(inUse);
    strcpy(m_name, name);
    SetDefaultSkyBox(0);
    m_type = type;
    m_i8e = 0;
    SetHash(cBaseTexture::ComputeHash(m_name));
}

// cTexture::IsAnimated()  (OG 0x00403910, 3B) — a plain texture is never animated (vtable slot 4).
int cTexture::IsAnimated()
{
    return 0;
}

// cMultiFrameTexture::IsAnimated()  (OG 0x00403920, 6B) — always animated (slot 4 override).
int cMultiFrameTexture::IsAnimated()
{
    return 1;
}

// cMultiFrameTexture::SetAnimationFrame(frame)  (OG 0x004c04a0, 0x3b bytes)
// Map the 16-bit `frame` phase onto the frame table: idx = (frameCount * (frame & 0xffff)) >> 16, then
// hand the manager (slot 71) this texture's id @+4 and the selected frame-table entry @+0x88.
//
// THE PARAMETER IS `int`, NOT `unsigned int` -- the oracle says so and the bytes agree:
//   * LR2.MAP has BOTH `cMultiFrameTexture::SetAnimationFrame(int)` (Textures.cpp, this function) and
//     `cBaseTexture::SetAnimationFrame(int)` (an 8B stub), i.e. this is an OVERRIDE of a base virtual;
//   * the OG shifts the product with `c1 ff 10` = `sar edi,0x10`, an ARITHMETIC shift. Were `frame`
//     unsigned, `frame & 0xffff` would be unsigned, the product unsigned, and `>>16` would emit `shr`.
// It was previously declared `unsigned int` with `(int)(frame & 0xffff)` -- a cast round-trip whose only
// purpose was to drag the expression back to signed so the `sar` came out. With `int` the cast is
// unnecessary and the bytes are unchanged.
//
void cMultiFrameTexture::SetAnimationFrame(int frame)
{
    int idx = (m_numFrames * (frame & 0xffff)) >> 16;
    gpRenderer->SetupTextureRedirection(field4, m_frames[idx]);
}

// cMultiFrameTexture::Update()  (OG 0x004c03c0, 0x81 bytes)
// Advance the .IFL animation. If there are frames: capture the current playback phase
// (position @+0x18c modulo the loop period @+0x190), advance the position by the rounded
// per-frame physics delta, then scan the cumulative per-frame thresholds @+0x108 for the first
// one strictly greater than the phase and bind that frame's texture (@+0x88) via the manager.
void cMultiFrameTexture::Update()
{
    if (m_numFrames > 0) {
        short phase = (short)(m_time % m_period);
        // FloatToInt (attested header inline): PS2 expands it to the +-0.49999 bias + cvt, PC to fld/fistp.
        m_time += FloatToInt(cAtomPhysics::PhysicsDeltaMS);
        int count = m_numFrames;
        for (int i = 0; i < count; i++) {
            if (phase < m_frameEnd[i]) {
                gpRenderer->SetupTextureRedirection(field4, m_frames[i]);
                return;
            }
        }
    }
}

// cTexture::Remove()  (OG 0x004c0050, 0x16 bytes)
// Release this texture's handle @+4 through the manager (virtual slot 57 / vtbl+0xe4). PS2
// cTexture::Remove@0x20e650 dispatches the same handle through the renderer's release path.
void cTexture::Remove()
{
    gpRenderer->RemoveTexture(field4);
}

// cMultiFrameTexture::Initialise(name)  (OG 0x004c0070, 0x50 bytes)
// Copy the animation name into the @+8 buffer, then load the (currently-staged) texture named by the
// shared scratch buffer and store its handle @+4. Returns 1. (PS2 cMultiFrameTexture::Initialise@0x20e670.)
int cMultiFrameTexture::Initialise(const char *name)
{
    strcpy(m_name, name);
    field4 = gpRenderer->LoadTexture("", 0, 0, 0, 0);
    return 1;
}

// cMultiFrameTexture::Load()  (OG 0x004c00c0, 0x2fe bytes; PS2 0x0020e6c0)
// Read the .IFL list: one "<file>.TGA <frames>" line per frame, ';' starts a comment. The frame counts become
// cumulative end times in milliseconds (the list is written for 30 frames per second).
int cMultiFrameTexture::Load()
{
    char number[10];
    cFile file(m_name, kFileRead, 0);
    cMemorySystem *memory = cMemorySystem::GetMemorySys();
    char *buffer = (char *)memory->GetMemory(file.Size(), "Temporary IFL file");
    char *end = buffer + file.Size();
    char *p = buffer;
    char fileName[128];
    char *filePart = fileName;
    m_delayedLoad = 0;
    m_time = 0;
    m_numFrames = 0;
    file.Read(buffer, file.Size(), 1);
    file.CloseFile();
    strcpy(fileName, m_name);
    for (int i = strlen(m_name) - 1; i > 0; i--) {
        if (fileName[i] == '\\') {
            filePart = &fileName[i + 1];
            break;
        }
    }
    while (p < end) {
        char *line = p;
        while (*p >= ' ' && p < end)
            p++;
        char *lineEnd = p;
        if (lineEnd > line && *line != ';') {
            *lineEnd = 0;
            strupr(line);
            char *extension = strstr(line, ".TGA");
            if (extension != 0) {
                extension[4] = 0;
                strcpy(filePart, line);
                m_frames[m_numFrames] = gpRenderer->LoadTexture(fileName, 0, -1, 1, 1);
                char *digit = number;
                for (p = extension + 5; p < lineEnd; p++) {
                    if (*p >= '0' && *p <= '9')
                        *digit++ = *p;
                    if (digit >= &number[9])
                        break;
                }
                *digit = 0;
                m_frameEnd[m_numFrames] = strlen(number) ? atoi(number) : 1;
                m_numFrames++;
            }
        }
        while (*p < ' ' && p < end)
            p++;
    }
    cMemorySystem::GetMemorySys()->FreeMemory(buffer);
    if (m_numFrames > 0) {
        float frameTime = cAtomPhysics::PhysicsDeltaMS * (cAtomPhysics::PhysicsFPS * (1.0f / 30.0f));
        gpRenderer->SetupTextureRedirection(field4, m_frames[0]);
        int i;
        for (i = 1; i < m_numFrames; i++)
            m_frameEnd[i] += m_frameEnd[i - 1];
        for (i = 0; i < m_numFrames; i++)
            m_frameEnd[i] = FloatToInt(m_frameEnd[i] * frameTime);
        m_period = m_frameEnd[m_numFrames - 1];
        return 1;
    }
    return 0;
}

// cMultiFrameTexture::Remove()  (OG 0x004c0450, 0x4c bytes)
// Release the animated texture: unload the base handle @+4, then unload every frame in the
// table @+0x88 (maptype 1). frameCount @+0x188 is re-read each iteration (aliased across the call).
void cMultiFrameTexture::Remove()
{
    gpRenderer->UnloadTexture(field4, 0);
    for (int i = 0; i < m_numFrames; i++)
        gpRenderer->UnloadTexture(m_frames[i], 1);
}

// cRenderer::GetMaterial(int)  (OG 0x004c06d0, 0x18 bytes)
// Index the material array at this+0x88 (0x5c-byte stride).
cMaterial *cRenderer::GetMaterial(int index)
{
    cMaterial *base = materials;
    return base + index;
}

// cTexture::IsTextureTheSame(const char*, unsigned int, eMapType)  (OG 0x004bffd0, 0x7c bytes)
// True when this in-use texture matches all of: the packed name-hash (flags@+6 bits 6..13), the name
// string @+8, and the map type @+0x8c. Flags@+6 bit0 = in-use; @+0x90 bit0 = a second in-use guard.
int cTexture::IsTextureTheSame(const char *name, unsigned int hash, int type)
{
    unsigned short flags = flags6;
    if ((flags & 1) && (m_texFlagsLo & 1) &&
        (unsigned int)((flags & 0x3fc0) >> 6) == hash) {
        if (strcmp(m_name, name) == 0 &&
            m_type == type)
            return 1;
    }
    return 0;
}

// cRenderer::GetMaterial(unsigned char*)  (OG 0x004c06f0, 0x7b bytes)
// Linear search of the material array (base@+0x88, 0x5c stride) for an in-use slot (flag @+0x58)
// whose name @+0x4c matches; return the material pointer, or 0 after slot 0x7c.
// BYTE-IDENTICAL since 02.12.2026: walking a typed cMaterial* (instead of a char* biased to +0x4c)
// closes the loop-rotation residual described below, which is kept as history.
// (was) FUNCTIONAL FLOOR (85.2% skeleton, behaviorally exact): the whole body matches; only the outer
// loop-exit rotates — the OG emits `cmp i,0x7d; jl top` (fall-through to `return 0`), our base build
// emits `jge exit; jmp top` (a 2-insn tail). Invariant across 4 source shapes (do-while </!=, goto,
// while(true)+if). pack/pack5 DO reach 100% here, but the TU backend is base (cMaterialProps::SetAnimName
// proves it — pack emits the wrong strcpy form), so this is a base loop-rotation residual.
cMaterial *cRenderer::GetMaterial(unsigned char *name)
{
    int i = 0;
    cMaterial *rec = materials;
    do {
        if (rec->inUse != 0) {
            if (strcmp(rec->name, (const char *)name) == 0)
                return materials + i;
        }
        i++;
        rec++;
    } while (i < 0x7d);
    return 0;
}

// ============================================================================================
// cRenderer texture-bind + cMaterial surface — folded back from src/render/PCRendering.cpp on
// 2026-07-08 (render/textures de-dup; see docs/ai/kickoff-textures-render-dedup.md). These are
// Textures.cpp .obj functions; the render TU had reconstructed them as a naming-session byproduct.
// ============================================================================================

// cRenderer::GetTextureBind(cBaseTexture*)  (OG 0x004c0b30) — linear-scan the bind handle array for
// a live (maptype!=0) record whose texture ptr matches. Twin of PS2 GetTextureBind__9cRendererFP12cBaseTexture
// @SLES 0x20f3a0.
// LOOP ROTATION -- BACKEND-CLASS, NOT A FLOOR, AND IT IS BLESSED. `base` rotates the found/exit tail
// blocks (jge+jmp with the found tail first) against the OG's `jl` with the found tail last -> 78.4%;
// `pack`/`pack5` reproduce the OG's rotation exactly. The row is banked DONE with backend=pack and a
// golden (cRenderer.GetTextureBind.match), verified 100% here again 2026-08-29.
// [This note previously read "SOURCE-SHAPE FLOOR (not blessed)", which contradicted its own status.json
//  row. Corrected -- and worth keeping visible, because the two-key overload below was matched first try
//  by trusting the pack/pack5 half of this note. Tried on base and abandoned: &binds[i] vs binds+i,
//  i++/p++ order swap, ++i-in-condition -- base stays 74-78%.]
sTextureBind *cRenderer::GetTextureBind(void *tex)
{
    int i = 0;
    if (bindCount > 0) {
        sTextureBind *p = binds;
        do {
            if (p->tex == tex && p->maptype != 0)
                return &binds[i];
            i++;
            p++;
        } while (i < bindCount);
    }
    return 0;
}

// cRenderer::GetTextureBind(int, int)  (OG 0x004c0ae0, 0x4f; PS2 0x5c) — the TWO-KEY overload of the scan
// above: find the live bind whose texture's short id (@tex+4, SIGNED) equals `idx` AND whose maptype
// (@bind+6, ZERO-extended, so read unsigned) equals `maptype`; return &binds[i], else 0.
//
// NAME IS ORACLE-ATTESTED AND THE OVERLOAD PAIR IS COMPLETE: LR2.MAP's Textures.cpp carries BOTH
// cRenderer::GetTextureBind(int,int) (PS2 0x5c, this one) and cRenderer::GetTextureBind(cBaseTexture*)
// (PS2 0x54, the 0x004c0b30 sibling above). `ret 8` = two stack args, and ecx is used as `this`
// (`[ecx+0x90]` = bindCount, `[ecx+0x8c]` = binds), so it is __thiscall.
//
// SIZE 0x4f RE-DERIVED: `c2 08 00` at 0x004c0b2c, then no padding — GetTextureBind(cBaseTexture*) starts
// immediately at 0x004c0b30.
//
// (Declared on cRenderer in include/Renderer.h since 10.12.2026; the cRendererBindScan view is retired.)
// FORMERLY: **RECEIVER IS A TU-LOCAL VIEW, DELIBERATELY.** cRenderer is declared in include/Renderer.h, which reaches
// 104 TUs across 73 directories (measured closure) — far too wide to gate for one added overload. The view
// below carries only the two fields this scan touches, at their attested offsets, so the emitted code is
// identical; promoting the overload onto cRenderer is a recorded deferral.
sTextureBind *cRenderer::GetTextureBind(int idx, int maptype)
{
    int i = 0;
    if (bindCount > 0) {
        sTextureBind *p = binds;
        do {
            if (p->tex->field4 == idx && (unsigned short)p->maptype == maptype)
                return &binds[i];
            i++;
            p++;
        } while (i < bindCount);
    }
    return 0;
}

// cRenderer::AddTexture(cBaseTexture*, maptype)  (OG 0x004c0a60) — return -1 for a null texture;
// otherwise reuse the existing bind handle or append a new one (tex, refcount 0, maptype), registering
// the texture with the device and tracking it for release if IsAnimated() reports so; then bump the
// handle refcount and return the texture's short id. Twin of PS2 AddTexture (bind-record insert
// inlined into the caller on PS2).
int cRenderer::AddTexture(cBaseTexture *tex, unsigned short maptype)
{
    if (tex == 0)
        return -1;
    sTextureBind *b = GetTextureBind(tex);
    if (b == 0) {
        b = &binds[bindCount];
        bindCount++;
        b->tex = tex;
        b->refcount = 0;
        b->maptype = maptype;
        if (tex->IsAnimated() != 0) {
            releaseList[releaseCount] = b;
            releaseCount++;
        }
    }
    b->refcount++;
    return (short)tex->field4;
}

static inline void ConvertColour(sColour &out, const cRGBA &in)
{
    out.r = in.r * (1.0f / 255.0f);
    out.g = in.g * (1.0f / 255.0f);
    out.b = in.b * (1.0f / 255.0f);
    out.a = in.a * (1.0f / 255.0f);
}

static inline int IsBlack(const sColour &colour)
{
    return colour.r == 0.0f && colour.g == 0.0f && colour.b == 0.0f && colour.a == 0.0f;
}

static inline void ScaleColour(sColour &colour, float scale)
{
    colour.r *= scale;
    colour.g *= scale;
    colour.b *= scale;
}

// cMaterialProps::Convert(cShadeProps)  (OG 0x004c11e0, 0x30c bytes; PS2 0x002102a0)
// Turn the model file's shade record into material properties; colours keep the top four bits of a channel.
void cMaterialProps::Convert(cShadeProps shade)
{
    shade.f04.r &= 0xf0;
    shade.f04.g &= 0xf0;
    shade.f04.b &= 0xf0;
    shade.f08.r &= 0xf0;
    shade.f08.g &= 0xf0;
    shade.f08.b &= 0xf0;
    shade.f08.a &= 0xf0;
    shade.f0c.r &= 0xf0;
    shade.f0c.g &= 0xf0;
    shade.f0c.b &= 0xf0;
    shade.f0c.a &= 0xf0;
    props.m_colour0.r = shade.f04.r * (1.0f / 255.0f);
    props.m_colour0.g = shade.f04.g * (1.0f / 255.0f);
    props.m_colour0.b = shade.f04.b * (1.0f / 255.0f);
    ConvertColour(props.m_colour10, shade.f08);
    ConvertColour(props.m_colour20, shade.f0c);
    props.m_unknown40 = shade.f14;
    props.m_unknown44 = shade.f18;
    props.m_blendMode = shade.f00;
    props.m_colour0.a = props.m_colour10.a = props.m_colour20.a = 0.0f;
    if (IsBlack(props.m_colour10)) {
        props.m_lightColour.r = shade.f10;
        props.m_lightColour.g = shade.f10;
        props.m_lightColour.b = shade.f10;
        props.m_lightColour.a = shade.f10;
    } else {
        props.m_lightColour = props.m_colour10;
        props.m_lightColour.r *= shade.f10;
        props.m_lightColour.g *= shade.f10;
        props.m_lightColour.b *= shade.f10;
        props.m_lightColour.a *= shade.f10;
    }
    props.m_colour0.a = 0.0f;
    props.m_colour20.a = 0.0f;
    ScaleColour(props.m_colour0, 3.0f);
    ScaleColour(props.m_colour20, 0.75f);
    props.m_unknown40 = shade.f14 * 192.0f;
    if (IsBlack(props.m_colour20))
        props.m_unknown40 = 0.0f;
    if (shade.f18 == 0.0f && shade.f00 == 1)
        props.m_blendMode = 0;
    name[0] = 0;
    animator = 0;
}

// cRenderer::SetDelayedTextureLoading(flag)  (OG 0x004c14f0) — store the flag; when turning delayed
// loading OFF, flush every bound texture that has a pending delayed load (byte6 bit1) via its vtable
// slot 1. Twin of PS2 SetDelayedTextureLoading @SLES 0x210920. bindCount/binds are re-read each
// iteration (the vcall may alias them).
void cRenderer::SetDelayedTextureLoading(int flag)
{
    delayedFlag = flag;
    if (flag == 0) {
        for (int i = 0; i < bindCount; i++) {
            cBaseTexture *tex = binds[i].tex;
            if ((tex->byte6 & 2) == 2)
                tex->Load();
        }
    }
}

// cRenderer::SetDefaultEnvironmentMap(const cModelResources&, int)  (OG 0x004c1540, 0xee; PS2 twin)
// PS2 shape: for each cube face suffix (pSuffixes, a function-local static), scan the model's textures for
// a name whose 4 chars before the 3-char extension match it; keep the first hit. A missing face clears
// the "env map present" flag and gives up; all six found stores the argument and sets the flag.
void cRenderer::SetDefaultEnvironmentMap(const cModelResources &res, int flag)
{
    static char *pSuffixes[6] = { "_FR.", "_BK.", "_UP.", "_DN.", "_LF.", "_RT." };   // 0x0054a524
    for (int i = 0; i < 6; i++) {
        int j = 0;
        while (j < res.m_numTextures) {
            cTexture *tex = GetTexture(res.GetTexture(j));
            if (tex != 0) {
                char *name = tex->m_name;
                int len = strlen(name);
                name += len;
                if (len > 7) {
                    int k;
                    for (k = 0; k < 4; k++)
                        if (name[k - 7] != pSuffixes[i][k])
                            break;
                    if (k == 4) {
                        m_envMapTextures[i] = res.GetTexture(j);
                        break;
                    }
                }
            }
            j++;
        }
        if (j == res.m_numTextures) {
            field_4dc = 0;
            return;
        }
    }
    m_envMapFlag = flag;
    field_4dc = 1;
}

// cRenderer::LoadTexture(const char*, eMapType, int, int, int)  (OG 0x004c0b70, 0x348 bytes; PS2 0x0020f400)
// Load (or share) a texture by file name; the extension selects a still image, an .IFL list or an .AVI movie.
int cRenderer::LoadTexture(const char *name, int mapType, int c, int d, int e)
{
    char fileName[140];
    int len = strlen(name);
    int load = delayedFlag != 1;
    fmemcpy(fileName, name, len + 1);
    strupr(fileName);
    char *extension = &fileName[len - 4];
    if (extension < fileName)
        extension = fileName;
    if (*extension != 0 && strcmp(extension, ".TGA") != 0) {
        if (strcmp(extension, ".IFL") == 0)
            return AddTexture(CreateMultiFrameTexture(fileName, load), e);
        if (strcmp(extension, ".AVI") == 0)
            return AddTexture(CreateAVIVideoFile(fileName, load), e);
        return -1;
    } else if (DoesMapTypeUseAlphaChannel(mapType) == 1) {
        if (c != -1) {
            cTexture *tex = GetTexture(c);
            tex->m_i8e = mapType;
            return AddTexture(tex, e);
        }
        return -1;
    } else {
        if (UseHighResolutionTextures() == 1) {
            int i;
            for (i = strlen(fileName); i >= 0; i--)
                if (fileName[i] == '\\')
                    break;
            i++;
            strcpy(&fileName[i], "HighRes\\");
            strcpy(&fileName[i + 8], &name[i]);
            int highResLen = strlen(fileName);
            strcpy(&fileName[highResLen - 4], MIPExtention);
            if (!FileExists(fileName))
                fmemcpy(fileName, name, len + 1);
            else
                strcpy(&fileName[highResLen - 4], ".tga");
            strupr(fileName);
        }
        return AddTexture(CreateTGATexture(fileName, mapType, c, d, e, load), e);
    }
}

// cRenderer::LoadTexture(int)  (OG 0x004c0ec0, 0x1c; PS2 LoadTexture__9cRendererFi 0x0020faf0) -- take another reference
// to a texture that is already loaded. Nothing is returned on either platform.
void cRenderer::LoadTexture(int idx)
{
    if (idx != -1) {
        sTextureBind *b = GetTextureBind(idx, 1);
        if (b)
            b->refcount++;
    }
}

// cRenderer::UnloadTexture(int, int)  (OG 0x004c0ee0, 0x16b; PS2 UnloadTexture__9cRendererFii)
// PS2 shape: drop one reference of the (idx, maptype) bind. At zero a loaded texture leaves the animated
// list, the default environment map (which is then no longer complete) and the name-hash table, and is
// removed; then the bind is swap-removed with the last one, whose animated-list entry follows it.
void cRenderer::UnloadTexture(int idx, int maptype)
{
    if (idx == -1)
        return;
    sTextureBind *bind = GetTextureBind(idx, maptype);
    if (bind == 0)
        return;
    if (--bind->refcount != 0)
        return;
    cBaseTexture *tex = bind->tex;
    if (tex->IsInUse()) {
        if (tex->IsAnimated()) {
            for (int i = 0; i < releaseCount; i++) {
                if (releaseList[i] == bind) {
                    releaseCount--;
                    releaseList[i] = releaseList[releaseCount];
                    break;
                }
            }
        }
        if (field_4dc == 1) {
            for (int i = 0; i < 6; i++) {
                if (m_envMapTextures[i] == tex->field4) {
                    field_4dc = 0;
                    break;
                }
            }
        }
        if (m_textureHash[tex->m_hash] == tex)
            m_textureHash[tex->m_hash] = 0;
        tex->Remove();
        bind = GetTextureBind(idx, maptype);
        bind->tex->m_inUse = 0;
    }
    sTextureBind *last = &binds[bindCount - 1];
    if (bind < last) {
        *bind = *last;
        if (last->tex->IsAnimated()) {
            for (int i = 0; i < releaseCount; i++) {
                if (releaseList[i] == last) {
                    releaseList[i] = bind;
                    break;
                }
            }
        }
    }
    bindCount--;
}

// PC 0x4c0510; LR2.MAP Allocate(const cMaterialProps&,int).
// PC and PAL LoadMaterial copy four RGBA groups, then the three scalar words.
// Copying the artificial 19-word union as a whole hid these real colour members.
void cMaterial::Allocate(const cMaterialProps &src, int mt)
{
    inUse = 1;
    refcount = 0;
    props.m_colour0 = src.props.m_colour0;
    props.m_colour10 = src.props.m_colour10;
    props.m_colour20 = src.props.m_colour20;
    props.m_lightColour = src.props.m_lightColour;
    props.m_unknown40 = src.props.m_unknown40;
    props.m_unknown44 = src.props.m_unknown44;
    props.m_blendMode = src.props.m_blendMode;
    strcpy(name, src.name);
    animator = 0;
    maptype = mt;
}

// cRenderer::LoadMaterial(const cMaterialProps&, int)  (OG 0x004c0770, 0x194 bytes; PS2 0x0020ed60)
// Share an equal material, else fill the first free record and attach its registered animator.
int cRenderer::LoadMaterial(cMaterialProps *props, int flag)
{
    if (flag == 1) {
        for (int i = 0; i < 0x7d; i++) {
            if (materials[i].IsMaterialTheSame(*props)) {
                materials[i].AddReference();
                return i;
            }
        }
    }
    for (int i = 0; i < 0x7d; i++) {
        if (!materials[i].inUse) {
            materials[i].Allocate(*props, flag);
            materials[i].AddReference();
            if (props->name[0]) {
                resourceList[resourceCount] = &materials[i];
                resourceCount++;
                for (int j = 0; j < animatorCount; j++) {
                    if (strcmp((const char *)animators[j].name, materials[i].name) == 0) {
                        materials[i].SetUpdateCallback(animators[j].animator);
                        materials[i].Animate(2);
                        break;
                    }
                }
            }
            return i;
        }
    }
    return 0;
}

// [inferred helper name] PAL LoadMaterial 0x20ed60 returns the first unequal
// property-word pointer, or null after the complete walk. PC 0x4c05e0 retains
// this pointer-result check before comparing the animation names.
static inline const int *FindUnequalMaterialWord(const int *p, const int *q, const int *end)
{
    for (; p != end; ++p, ++q)
        if (*p != *q)
            return p;
    return 0;
}

// PC 0x4c05e0; signature attested in LR2.MAP, body inlined in PAL LoadMaterial.
int cMaterial::IsMaterialTheSame(const cMaterialProps &other)
{
    if (inUse == 0 || maptype == 0)
        return 0;
    if (FindUnequalMaterialWord(props.w, other.props.w, props.w + 19) != 0)
        return 0;
    return strcmp(name, other.name) == 0;
}

// cMaterial::SetUpdateCallback(int)  (OG 0x004c0670) — bind a callback if named and currently unbound.
int cMaterial::SetUpdateCallback(cMaterialAnimator fn)
{
    if (name[0] == '\0') return 0;
    if (animator != 0) return 0;
    animator = fn;
    return 1;
}

// cMaterial::RemoveUpdateCallback(int)  (OG 0x004c06a0) — unbind iff named and the callback matches.
int cMaterial::RemoveUpdateCallback(cMaterialAnimator fn)
{
    if (name[0] == '\0') return 0;
    if (animator != fn) return 0;
    animator = 0;
    return 1;
}



// PC 0x004c09a0; PAL 0x0020f1f0. Find an existing animated texture,
// otherwise claim a free record and optionally load it. PAL sets the two
// individual flag fields; PC merges these assignments into one byte OR.
cMultiFrameTexture *cRenderer::CreateMultiFrameTexture(const char *name, int flush)
{
    cMultiFrameTexture *table = multiFrameTextures;
    for (int i = 0; i < 32; ++i)
        if (table[i].IsInUse() && strcmp(name, table[i].m_name) == 0)
            return table + i;
    for (int j = 0; j < 32; ++j) {
        if (!table[j].IsInUse()) {
            table[j].m_inUse = 1;
            table[j].m_delayedLoad = 1;
            table[j].Initialise(name);
            if (flush)
                table[j].Load();
            return table + j;
        }
    }
    return 0;
}

// cRenderer::UpdateResources()  (OG 0x004c0910, 0x8c bytes; PS2 0x0020f0e0) — pump the renderer's two
// resource lists after a device change: first reset every entry of the release list (each entry POINTS AT
// a pointer to the object, so it is dereferenced twice before the vtable slot-2 call), then run every
// resource's optional hook @+0x54 twice over — mode 3 for the whole list, then mode 1 for the whole list
// (two separate passes, not one pass calling both). Body-confirmed vs PS2 0x20f0e0, whose list fields sit
// at +0x94/+0x98 and +0x9c/+0xa0 against the PC's +0x98/+0x9c and +0xa0/+0xa4 (the expected shift).
void cRenderer::UpdateResources()
{
    int i;

    for (i = 0; i < releaseCount; i++)
        releaseList[i]->tex->Update();

    for (i = 0; i < resourceCount; i++) {
        cMaterial *r = resourceList[i];
        if (r->animator != 0)
            r->animator(r, 3);
    }

    for (i = 0; i < resourceCount; i++) {
        cMaterial *r = resourceList[i];
        if (r->animator != 0)
            r->animator(r, 1);
    }
}

// PC 0x004c1050; PAL 0x0020fe70. Release the material and swap-remove its
// animator entry on the last reference. The PAL loop is an indexed for-loop.
void cRenderer::UnloadMaterial(int mat)
{
    if (mat != -1) {
        cMaterial *m = materials + mat;
        if (m->inUse != 0 && --m->refcount == 0) {
            if (m->name[0] != 0) {
                for (int i = 0; i < resourceCount; ++i) {
                    if (resourceList[i] == m) {
                        --resourceCount;
                        resourceList[i] = resourceList[resourceCount];
                        break;
                    }
                }
            }
            m->inUse = 0;
        }
    }
}

// cRenderer::RegisterMaterialAnimator(unsigned char*, int (*)(cMaterial*, int))  (OG 0x004c10d0, 0x80 bytes;
// PS2 0x0020ff40) — append the callback and name to the animator table, then attach it to the
// matching material when one is already loaded.
void cRenderer::RegisterMaterialAnimator(unsigned char *name, cMaterialAnimator fn)
{
    animators[animatorCount].animator = fn;
    strcpy((char *)animators[animatorCount].name, (const char *)name);
    ++animatorCount;
    cMaterial *m = GetMaterial(name);
    if (m != 0)
        m->SetUpdateCallback(fn);
}

// cRenderer::UnregisterMaterialAnimator(int (*)(cMaterial*, int))  (OG 0x004c1150, 0x86 bytes;
// PS2 0x00210070) — drop a registered material animator: scan the animator table @+0xa8 (count @+0xac,
// stride 0xc) for the callback; if it is not there, return. Otherwise look up the material that entry
// names (GetMaterial on the entry's name field @+4) and, if it exists, clear its animator slot; then
// shrink the table by one and, unless the removed entry was already last, move the last entry down into
// the hole (a whole-struct 3-dword copy). Body-confirmed vs PS2 0x210070 — note the PS2 INLINES both the
// material lookup (a strcmp scan over 0x7c materials) and the slot clear, where the PC calls out to
// GetMaterial 0x004c06f0 and 0x004c06a0; the PC's extracted helpers are why the bodies differ up top.
void cRenderer::UnregisterMaterialAnimator(cMaterialAnimator fn)
{
    for (int i = 0; i < animatorCount; ++i) {
        if (animators[i].animator == fn) {
            cMaterial *m = GetMaterial(animators[i].name);
            if (m != 0)
                m->RemoveUpdateCallback(fn);
            --animatorCount;
            if (i < animatorCount)
                animators[i] = animators[animatorCount];
            return;
        }
    }
}
