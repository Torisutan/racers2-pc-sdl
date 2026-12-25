// tu_004e2850.cpp -- the PC/DX8 RENDER-SETUP CACHE (OG 0x004e2160..0x004e6360 cluster).
//
// IDENTITY (03.12.2026, replaces the cUnk4e2850 placeholder):
//   * Sole driver: cPS2Renderer::CreateRenderSetup(cRenderGroup&) (PC 0x004e24f0, cRenderer vtable slot 32).
//     It does `lea edi,[ebp+0x25148]` and calls Lookup / BuildRenderSetup with ecx = edi, so the cache is a
//     SUB-OBJECT of the renderer at +0x25148. The renderer instance itself is gMDRenderer (0x0058b140, see
//     include/PS2Renderer.h).
//   * The PS2 twin cPS2Renderer::CreateRenderSetup (0x00227530) is an 8-byte STUB: the whole cache is
//     PC-only, so no type or method here has an oracle name. Every name below is [inferred] from behaviour.
//   * The cache KEY is the render group's cTextureBlends::m_mapTypes bit mask (cRenderGroup +0x14).
//   * The static tables are DX8 STATE-COMMAND lists: type 1 = texture-stage state {state, value, stage}
//     (1 COLOROP .. 6 ALPHAARG2, 0xb TEXCOORDINDEX, 0x12 MIPFILTER, 0x18 TEXTURETRANSFORMFLAGS), type 0 =
//     render state {state, value} (0x3c TEXTUREFACTOR = -1, 0x8d/0x91 ...). D3DTSS/D3DRS numbering is the
//     DX8 SDK's; the per-entry meaning is read off those numbers, not attested by any LR2 symbol.
//
// BuildRenderSetup (OG 0x004e2850, 0x25a7 bytes): per map-type mask {0,1,2,3,0x11,0x200,0x201,0x205,0x241}
// fill the static command tables once (behind once-flag bits), allocate a setup, attach the tables to its
// stages and commit it through gMDRenderer.DrawCommitGeometry (Submit), rolling back on rejection.
//
// Command tables are nontrivial local static arrays. MSVC emits their guard
// bits and empty cleanup registrations; no hand-written initialization guards.

#include "PS2Renderer.h"     // cPS2Renderer + gMDRenderer (0x0058b140)
#include "RenderGroup.h"     // cRenderGroup (the cache key lives in its cTextureBlends @+0x14)
#include "TextureBlends.h"   // cTextureBlend / cTextureBlends

#include "RenderSetupCache.h"
#include "FloatToInt.h"
#include "MathsConstants.h"

// Every Direct3D result in DrawCommitGeometry (0x004e61e3, 0x004e6227) goes through it. (OG 0x004e1950) [inferred]
HRESULT CheckResult(HRESULT hr)
{
    return hr;
}

// PC 0x004e6360. Cache hits for a reduced map set are reused by the original
// requested mask; called by CreateRenderSetup after a successful fallback.
void cRenderSetupCache::SetAlias(int original, int replacement)
{
    m_setupOf[original] = m_setupOf[replacement];
}

// FUN_004e2730 -- cTextureBlend::operator=: member-wise 8-byte copy (dst = this in ecx, src at [esp+4], RET 4).
// Caller 0x004e2667 (cPS2Renderer::CreateRenderSetup, via cTextureBlends::RemoveMapType's inlined shift).
cTextureBlend &cTextureBlend::operator=(const cTextureBlend &o)
{
    m_mapType = o.m_mapType;
    m_state = o.m_state;
    return *this;
}

// sRenderSetupStage::Apply(cTextureBlends&) [inferred]  (OG 0x004e2160, 0x30e bytes) -- send the stage's state commands
// to the device, then bind the textures it declares, the last one first. Returns m_2c.
int sRenderSetupStage::Apply(cTextureBlends &blends)
{
    for (sStateNode *node = m_cmds; node != 0; node = node->next) {
        if (node->cmd.type == 1) {
            gMDRenderer.SetTextureStageState(node->cmd.stage, node->cmd.GetState(), node->cmd.GetValue());
        } else if (node->cmd.type == 0) {
            gMDRenderer.SetRenderState(node->cmd.GetState(), node->cmd.GetValue());
        } else {
            switch (node->cmd.type) {   // a value that is only known now
            case 2: {
                gMDRenderer.PrepareStageFactorColour();
                gMDRenderer.SetRenderState(node->cmd.GetState(), gMDRenderer.GetStageFactorColour());
                break;
            }
            case 3: {
                gMDRenderer.PrepareStageFactorColour();
                gMDRenderer.SetRenderState(node->cmd.GetState(), gMDRenderer.GetInverseStageFactorColour());
                break;
            }
            case STATE_COMMAND_TYPE4: {
                int alpha = FloatToInt(gMDRenderer.GetMaterialAlpha() * 255.0f);
                gMDRenderer.SetRenderState(node->cmd.GetState(), (alpha << 24) | 0xffffff);
                break;
            }
            case STATE_COMMAND_TYPE5: {
                int alpha = FloatToInt(gMDRenderer.GetCustomAlpha() * gMDRenderer.GetMaterialAlpha() * 255.0f);
                gMDRenderer.SetRenderState(node->cmd.GetState(), (alpha << 24) | 0xffffff);
                break;
            }
            case STATE_COMMAND_TYPE6: {
                int alpha = FloatToInt((1.0f - gMDRenderer.GetCustomAlpha()) * gMDRenderer.GetMaterialAlpha() * 255.0f);
                gMDRenderer.SetRenderState(node->cmd.GetState(), (alpha << 24) | 0xffffff);
                break;
            }
            }
        }
    }
    for (int stage = m_maxDecl; stage >= 0; stage--) {
        if (m_decl[stage] != -1) {
            cTextureBlend *blend = blends.GetBlend(m_decl[stage]);
            int coordinates = (signed char)blend->m_state.m_b6;
            coordinates = ((coordinates & ~0xf) << 12) | (coordinates & 0xf);
            gMDRenderer.BindTextureHandle(stage, gMDRenderer.stageTexPool[blend->m_state.m_texture + 1]);
            gMDRenderer.SetTextureStageState(stage, D3DTSS_ADDRESSU, gMDRenderer.textureAddressModes[blend->m_state.m_b7 & 5]);
            gMDRenderer.SetTextureStageState(stage, D3DTSS_ADDRESSV, gMDRenderer.textureAddressModes[blend->m_state.m_b7 & 0xa]);
            gMDRenderer.SetTextureStageState(stage, D3DTSS_TEXCOORDINDEX, coordinates);
            gMDRenderer.ApplyTextureTransform(blend, stage);
        }
    }
    return m_2c;
}

// FUN_004e2490 -- force D3DTSS_MIPFILTER (0x12) to 1 (D3DTEXF_POINT) on every texture-stage command of a
// stage's list. __fastcall(stage in ecx, used once then ecx reused for the hoisted const 1); RET 0.
// [name kept: label-neutral placeholder; behaviour per the DX8 state numbers]
void __fastcall PassForceState12(sRenderSetupStage *stage)
{
    for (sStateNode *n = stage->m_cmds; n != 0; n = n->next)
        if (n->cmd.type == 1 && n->cmd.state == 0x12)
            n->cmd.value = 1;
}

// FUN_004e24c0 -- cRenderSetupCache::Lookup(mapTypes): the cached setup for a map-type mask, or 0 when the
// slot is -1. __thiscall, RET 4. (The old model had `this` and the argument swapped: CreateRenderSetup passes
// ecx = renderer+0x25148 and pushes the render group's mask.)
sRenderSetup *cRenderSetupCache::Lookup(int mapTypes)
{
    signed char slot = m_setupOf[mapTypes];
    if (slot != -1)
        return &m_setups[slot];
    return 0;
}

// FUN_004e5ea0 -- prepend `node` to the stage's command list. __thiscall.
void sRenderSetupStage::Push(sStateNode *node)
{
    node->next = m_cmds;
    m_cmds = node;
}

// FUN_004e5e70 -- sRenderSetupStage::AddStageState(node, stage, state, value): fill `node` as a texture-stage
// state command and prepend it (this = the stage, passed through untouched). RET 0x10.
void sRenderSetupStage::AddStageState(sStateNode *node, int stage, int state, int value)
{
    node->cmd.state = state;
    node->cmd.stage = stage;
    node->cmd.type = 1;
    node->cmd.value = value;
    Push(node);
}

// FUN_004e5f30 -- cRenderSetupCache::Submit(s, rg, flag): hand the built setup to the renderer; on rejection
// (0) roll the pools back to Alloc's snapshot, mark the mask's slot -1 and return 0; else 1. __thiscall.
int cRenderSetupCache::Submit(sRenderSetup *s, cRenderGroup *rg, int flag)
{
    if (gMDRenderer.DrawCommitGeometry(s, rg, flag) == 0) {
        m_numSetups = m_savedSetups;
        m_numNodes = m_savedNodes;
        m_setupOf[rg->m_textureBlends.m_mapTypes] = -1;
        return 0;
    }
    return 1;
}

// The result of a device call. [inferred name]  (OG 0x004e1950, 5 bytes) -- only passes it on in this build.
int CheckDeviceResult(HRESULT result)
{
    return result;
}

// cPS2Renderer::DrawCommitGeometry(sRenderSetup*, cRenderGroup*, int) [inferred]  (OG 0x004e5f90, 0x3cc bytes) -- can
// the device draw the group with this setup? Every pass is set up and handed to ValidateDevice, with buffers of one
// triangle. A pass that is refused gets another try without mip-map filtering; 0 if that fails too.
int cPS2Renderer::DrawCommitGeometry(sRenderSetup *setup, cRenderGroup *rg, int flag)
{
    if (flag == 1)
        return 1;

    cTextureBlends *blends = &rg->m_textureBlends;
    cPS2VertexBuffer *vertices = (cPS2VertexBuffer *)rg->fc;
    int accepted = 1;
    FlushRenderStates();

    D3DMATERIAL8 material;
    material.Ambient.r = material.Ambient.g = material.Ambient.b = 0.5f;
    material.Ambient.a = 0.5f;
    material.Diffuse.r = material.Diffuse.g = material.Diffuse.b = 1.0f;
    material.Diffuse.a = 0.5f;
    material.Emissive.r = material.Emissive.g = material.Emissive.b = 0.1f;
    material.Emissive.a = 0.5f;
    material.Specular.r = material.Specular.g = material.Specular.b = 0.2f;
    material.Specular.a = 0.5f;
    material.Power = 0.3f;
    GetDevice()->SetMaterial(&material);

    IDirect3DVertexBuffer8 *vertexBuffer;
    IDirect3DIndexBuffer8 *indexBuffer;
    GetDevice()->CreateVertexBuffer(3 * vertices->GetVertexSize(), D3DUSAGE_WRITEONLY, vertices->GetFVF(),
                                D3DPOOL_DEFAULT, &vertexBuffer);
    GetDevice()->CreateIndexBuffer(3 * sizeof(unsigned short), D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_DEFAULT,
                               &indexBuffer);
    SetStreamSource(vertexBuffer, vertices->GetVertexSize(), vertices->GetFVF());
    GetDevice()->SetIndices(indexBuffer, 0);

    // Textures that have no video copy yet get one for the test.
    IDirect3DBaseTexture8 *oldTextures[4];
    int i;
    for (i = 0; i < blends->m_count; i++) {
        short handle = blends->m_blends[i].m_state.m_texture;
        if (handle != -1) {
            cPS2Texture *texture = &resourcePool[stageTexPool[handle + 1]];
            oldTextures[i] = texture->m_d3dTextures[1];
            if (oldTextures[i] == 0) {
                CreateVideoTexture(texture);
                texture->UpdateVideoTexture();
            }
        }
    }

    int stage = 0;
    DWORD passes;
    while (renderSetupCache.ApplyStage(*blends, stage++) == 1) {
        if (CheckDeviceResult(GetDevice()->ValidateDevice(&passes))) {
            for (int j = 0; j < setup->m_numStages; j++)
                PassForceState12(&setup->m_stages[j]);
            if (CheckDeviceResult(GetDevice()->ValidateDevice(&passes))) {
                FlushRenderStates();
                accepted = 0;
                break;
            }
        }
    }

    for (i = blends->m_count - 1; i >= 0; i--) {
        if (blends->m_blends[i].m_state.m_texture != -1 && oldTextures[i] == 0)
            resourcePool[stageTexPool[blends->m_blends[i].m_state.m_texture + 1]].ReleaseVideoTexture();
    }

    indexBuffer->Release();
    vertexBuffer->Release();
    SetStreamSource(0, 0, D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1);
    GetDevice()->SetIndices(0, 0);
    return accepted;
}

// FUN_004e5eb0 -- cRenderSetupCache::AttachTable(s, stage, tbl, n): copy n table commands into fresh pool
// nodes and prepend each onto stage `stage` of s.
void cRenderSetupCache::AttachTable(sRenderSetup *s, int stage, sStateCmd *tbl, int n)
{
    sRenderSetupStage *st = &s->m_stages[stage];
    if (n > 0) {
        do {
            m_nodes[m_numNodes].cmd = *tbl;
            st->Push(&m_nodes[m_numNodes++]);
            tbl++;
            n--;
        } while (n != 0);
    }
}


// FUN_004e27c0 -- cRenderSetupCache::Alloc(mapTypes): claim the next setup, record its index for the mask,
// pre-fill its 4 stages ({8 x -1} decl row, m_cmds=0, m_maxDecl=0, m_2c=1) and m_numStages=0, snapshot the
// pool counters, bump the setup counter and return the setup.
sRenderSetup *cRenderSetupCache::Alloc(int mapTypes)
{
    m_setupOf[mapTypes] = (signed char)m_numSetups;
    int c = m_numSetups;
    sRenderSetup *s = &m_setups[c];
    s->m_numStages = 0;
    sRenderSetupStage *st = s->m_stages;
    int i = 4;
    do {
        st->m_cmds = 0;
        st->m_2c = 1;
        st->m_maxDecl = 0;
        memset(st->m_decl, 0xff, sizeof(st->m_decl));
        st++;
        i--;
    } while (i != 0);
    m_savedSetups = m_numSetups;
    m_savedNodes = m_numNodes;
    return &m_setups[m_numSetups++];
}

// FUN_004e2750 -- cTextureBlends::RemoveMapType(v): find the stage whose m_mapType==v, shift the rest down
// over it (reloading m_count each iter), decrement m_count, then clear bit (1<<v) of m_mapTypes.
// __thiscall this=eax(preserved; ecx holds v then cl for the shift), v=[esp+4], RET 4.
void cTextureBlends::RemoveMapType(unsigned v)
{
    short n = m_count;
    for (short i = 0; i < n; i++) {
        if (m_blends[i].m_mapType == (int)v) {
            while (i < m_count - 1) {
                m_blends[i].m_mapType = m_blends[i + 1].m_mapType;
                m_blends[i].m_state = m_blends[i + 1].m_state;
                i++;
            }
            m_count--;
            break;
        }
    }
    m_mapTypes &= ~(1u << v);
}

// [inferred] RemoveType is cTextureBlends::RemoveMapType written out: retail calls the method for the two
// detail-level masks but has it expanded in the fallback loop. The two Keep helpers drop every map type not in a mask.
static inline void RemoveType(cTextureBlends &blends, int mapType)
{
    for (short i = 0; i < blends.m_count; i++) {
        if (blends.m_blends[i].m_mapType == mapType) {
            while (i < blends.m_count - 1) {
                blends.m_blends[i] = blends.m_blends[i + 1];
                i++;
            }
            blends.m_count--;
            break;
        }
    }
    blends.m_mapTypes &= ~(1 << mapType);
}

static inline void KeepMapTypes(cTextureBlends &blends, unsigned int mapTypes)
{
    for (short i = 0; i < blends.m_count; i++) {
        if ((mapTypes & (1 << blends.m_blends[i].m_mapType)) == 0)
            blends.RemoveMapType(blends.m_blends[i].m_mapType);
    }
    blends.m_mapTypes &= mapTypes;
}

static inline void KeepAvailable(cTextureBlends &blends, unsigned int mapTypes)
{
    for (short i = 0; i < blends.m_count; i++) {
        if ((mapTypes & (1 << blends.m_blends[i].m_mapType)) == 0)
            RemoveType(blends, blends.m_blends[i].m_mapType);
    }
    blends.m_mapTypes &= mapTypes;
}

// cPS2Renderer::CreateRenderSetup -- PC 0x004e24f0, cRenderer slot 32.
// The PS2 twin at 0x00227530 is an 8-byte stub. PC callers first clear each
// blend modifier, then retry cache construction after removing unsupported
// maps; successful reduced setups alias the originally requested mask.
void cPS2Renderer::CreateRenderSetup(cRenderGroup &group)
{
    unsigned int originalMapTypes = group.m_textureBlends.m_mapTypes;
    for (int i = 0; i < group.m_textureBlends.m_count; i++)
        SetTextureCoordModifier(&group.m_textureBlends.m_blends[i], TEXTURE_MODIFIER_NONE);

    cRenderSetupCache &cache = renderSetupCache;
    unsigned int mapTypes = group.m_textureBlends.m_mapTypes;
    if (cache.Lookup(mapTypes) != 0)
        return;
    if (m_detailLevel < 2) {
        KeepMapTypes(group.m_textureBlends, group.m_textureBlends.m_mapTypes & ~0x200);
        KeepMapTypes(group.m_textureBlends, group.m_textureBlends.m_mapTypes & ~2);
    }
    unsigned int previous;
    do {
        if (cache.BuildRenderSetup(&group, field_c7ec4) == 1) {
            cache.SetAlias(originalMapTypes, group.m_textureBlends.m_mapTypes);
            return;
        }
        if (cache.BuildFallbackRenderSetup(&group, field_c7ec4) == 1) {
            cache.SetAlias(originalMapTypes, group.m_textureBlends.m_mapTypes);
            return;
        }
        previous = group.m_textureBlends.m_mapTypes;
        KeepAvailable(group.m_textureBlends, cache.RemoveHighestPriorityMap(previous));
        mapTypes = group.m_textureBlends.m_mapTypes;
        if (cache.Lookup(mapTypes) != 0) {
            cache.SetAlias(originalMapTypes, group.m_textureBlends.m_mapTypes);
            return;
        }
    } while (group.m_textureBlends.m_mapTypes != previous);
}

// PC 0x004e2850 -- see the file header. The bits of the static guards give the source case order
// 1, 2, 0x200, 0x11, 3, 0x201, 0x241, 0x205.
int cRenderSetupCache::BuildRenderSetup(cRenderGroup *rg, int flag)
{
    sRenderSetup *s;

    switch ((int)rg->GetMapTypes()) {
    case 0: {
        s = Alloc(0);
        s->m_numStages = 1;
        sStateNode *node = &m_nodes[m_numNodes++];
        s->m_stages[0].AddStageState(node, 0, D3DTSS_COLOROP, D3DTOP_DISABLE);
        return 1;
    }
    case 1: {
        // [inferred table name] PC 0x0067ca78
        static sStateCmd map01Commands[] = {
            sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 0),
            sStateCmd(D3DTSS_COLORARG1, D3DTA_TEXTURE, 0),
            sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 0),
            sStateCmd(D3DTSS_ALPHAOP, D3DTOP_MODULATE, 0),
            sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TEXTURE, 0),
            sStateCmd(D3DTSS_ALPHAARG2, D3DTA_DIFFUSE, 0),
            sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 0),
            sStateCmd(D3DTSS_COLOROP, D3DTOP_DISABLE, 1),
            sStateCmd(D3DTSS_ALPHAOP, D3DTOP_DISABLE, 1)
        };

        s = Alloc(rg->GetMapTypes());
        s->m_numStages = 1;
        AttachTable(s, 0, map01Commands, 9);
        s->m_stages[0].SetDecl(0, 0);
        return Submit(s, rg, 1);
    }
    case 2: {
        // [inferred table name] PC 0x0067cd10
        static sStateCmd map02Commands[] = {
            sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 0),
            sStateCmd(D3DTSS_COLORARG1, D3DTA_TEXTURE, 0),
            sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 0),
            sStateCmd(D3DTSS_ALPHAOP, D3DTOP_MODULATE, 0),
            sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TEXTURE, 0),
            sStateCmd(D3DTSS_ALPHAARG2, D3DTA_DIFFUSE, 0),
            sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 0),
            sStateCmd(D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2, 0),
            sStateCmd(D3DTSS_COLOROP, D3DTOP_DISABLE, 1),
            sStateCmd(D3DTSS_ALPHAOP, D3DTOP_DISABLE, 1)
        };
        // [inferred table name] PC 0x0067ca50
        static sStateCmd map02Reset[] = {
            sStateCmd(D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE, 0)
        };

        s = Alloc(rg->GetMapTypes());
        s->m_numStages = 2;
        AttachTable(s, 0, map02Commands, 10);
        AttachTable(s, 1, map02Reset, 1);
        s->m_stages[0].SetDecl(1, 0);
        s->m_stages[1].m_2c = 0;
        return Submit(s, rg, 1);
    }
    case 0x200: {
        // [inferred table name] PC 0x0067c040
        static sStateCmd map200Commands[] = {
            sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 0),
            sStateCmd(D3DTSS_COLORARG1, D3DTA_TEXTURE, 0),
            sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 0),
            sStateCmd(D3DTSS_ALPHAOP, D3DTOP_MODULATE, 0),
            sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TEXTURE, 0),
            sStateCmd(D3DTSS_ALPHAARG2, D3DTA_DIFFUSE, 0),
            sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 0),
            sStateCmd(D3DTSS_COLOROP, D3DTOP_DISABLE, 1),
            sStateCmd(D3DTSS_ALPHAOP, D3DTOP_DISABLE, 1)
        };
        // [inferred table name] PC 0x0067cd00
        static sStateCmd map200Reset[] = {
            sStateCmd(D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE, 0)
        };

        s = Alloc(rg->GetMapTypes());
        s->m_numStages = 2;
        AttachTable(s, 0, map200Commands, 9);
        AttachTable(s, 1, map200Reset, 1);
        s->m_stages[0].SetDecl(9, 0);
        s->m_stages[1].m_2c = 0;
        sStateNode *node;
        if (gMDRenderer.AreCubeTexturesAvailable() == 0) {
            node = &m_nodes[m_numNodes++];
            s->m_stages[0].AddStageState(node, 0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
        } else {
            node = &m_nodes[m_numNodes++];
            s->m_stages[0].AddStageState(node, 0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT3);
        }
        return Submit(s, rg, 1);
    }
    case 0x11: {
        if (flag == 1) {
            // [inferred table name] PC 0x0067c120
            static sStateCmd map11Commands[] = {
                sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 0),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_TEXTURE, 0),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 0),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_MODULATE, 0),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TEXTURE, 0),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_DIFFUSE, 0),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 0),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_ADD, 1),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_DIFFUSE, 1),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 1),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_ADD, 1),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_DIFFUSE, 1),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_DIFFUSE, 1),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 1),
                sStateCmd(D3DTSS_TEXCOORDINDEX, 2, 2),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 2),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_TEXTURE, 2),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_TEXTURE, 2),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_MODULATE, 2),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TEXTURE, 2),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_TEXTURE, 2),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 2),
                sStateCmd(D3DTSS_TEXCOORDINDEX, 3, 3),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_SELECTARG1, 3),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_DIFFUSE, 3),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 3),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_SELECTARG1, 3),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_DIFFUSE, 3),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_DIFFUSE, 3),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 3),
                sStateCmd(D3DTSS_TEXCOORDINDEX, 4, 4),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 4),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_CURRENT, 4),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 4),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_MODULATE, 4),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_CURRENT, 4),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_DIFFUSE, 4),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 4),
                sStateCmd(D3DTSS_TEXCOORDINDEX, 5, 5),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_ADD, 5),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_TFACTOR | D3DTA_COMPLEMENT, 5),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_TFACTOR, 5),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_ADD, 5),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TFACTOR | D3DTA_COMPLEMENT, 5),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_TFACTOR, 5),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 5),
                sStateCmd(D3DTSS_TEXCOORDINDEX, 6, 6),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 6),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_TFACTOR, 6),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_TFACTOR, 6),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_MODULATE, 6),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TFACTOR, 6),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_TFACTOR, 6),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 6),
                sStateCmd(D3DTSS_TEXCOORDINDEX, 7, 7),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_SELECTARG1, 7),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_TFACTOR, 7),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_TFACTOR, 7),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_SELECTARG1, 7),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TFACTOR, 7),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_TFACTOR, 7),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 7),
                sStateCmd(D3DRS_TEXTUREFACTOR, 0xffffffff)
            };

            s = Alloc(rg->GetMapTypes());
            s->m_numStages = 1;
            AttachTable(s, 0, map11Commands, 63);
            s->m_stages[0].SetDecl(0, 0);
            s->m_stages[0].SetDecl(4, 1);
            return 1;
        }
        break;
    }
    case 3: {
        if (flag == 1) {
            // [inferred table name] PC 0x0067c610
            static sStateCmd map03Commands[] = {
                sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 0),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_TEXTURE, 0),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 0),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_MODULATE, 0),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TEXTURE, 0),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_DIFFUSE, 0),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 0),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_ADD, 1),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_DIFFUSE, 1),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 1),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_ADD, 1),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_DIFFUSE, 1),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_DIFFUSE, 1),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 1),
                sStateCmd(D3DTSS_TEXCOORDINDEX, 2, 2),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 2),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_TEXTURE, 2),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_TEXTURE, 2),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_MODULATE, 2),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TEXTURE, 2),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_TEXTURE, 2),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 2),
                sStateCmd(D3DTSS_TEXCOORDINDEX, 3, 3),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_SELECTARG1, 3),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_DIFFUSE, 3),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 3),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_SELECTARG1, 3),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_DIFFUSE, 3),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_DIFFUSE, 3),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 3),
                sStateCmd(D3DTSS_TEXCOORDINDEX, 4, 4),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 4),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_CURRENT, 4),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 4),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_MODULATE, 4),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_CURRENT, 4),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_DIFFUSE, 4),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 4),
                sStateCmd(D3DTSS_TEXCOORDINDEX, 5, 5),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_ADD, 5),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_TFACTOR | D3DTA_COMPLEMENT, 5),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_TFACTOR, 5),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_ADD, 5),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TFACTOR | D3DTA_COMPLEMENT, 5),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_TFACTOR, 5),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 5),
                sStateCmd(D3DTSS_TEXCOORDINDEX, 6, 6),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 6),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_TFACTOR, 6),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_TFACTOR, 6),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_MODULATE, 6),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TFACTOR, 6),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_TFACTOR, 6),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 6),
                sStateCmd(D3DTSS_TEXCOORDINDEX, 7, 7),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_SELECTARG1, 7),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_TFACTOR, 7),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_TFACTOR, 7),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_SELECTARG1, 7),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TFACTOR, 7),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_TFACTOR, 7),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 7),
                sStateCmd(D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2, 1),
                sStateCmd(D3DRS_TEXTUREFACTOR, 0xffffffff)
            };
            // [inferred table name] PC 0x0067ca68
            static sStateCmd map03Reset[] = {
                sStateCmd(D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE, 1)
            };

            s = Alloc(rg->GetMapTypes());
            s->m_numStages = 2;
            AttachTable(s, 0, map03Commands, 64);
            AttachTable(s, 1, map03Reset, 1);
            s->m_stages[0].SetDecl(0, 0);
            s->m_stages[0].SetDecl(1, 1);
            s->m_stages[1].m_2c = 0;
            return 1;
        }
        break;
    }
    case 0x201: {
        if (flag == 1) {
            // [inferred table name] PC 0x0067d668
            static sStateCmd map201Commands[] = {
                sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 0),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_TEXTURE, 0),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 0),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_MODULATE, 0),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TEXTURE, 0),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_DIFFUSE, 0),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 0),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_ADD, 1),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_DIFFUSE, 1),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 1),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_ADD, 1),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_DIFFUSE, 1),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_DIFFUSE, 1),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 1),
                sStateCmd(D3DTSS_TEXCOORDINDEX, 2, 2),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 2),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_TEXTURE, 2),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_TEXTURE, 2),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_MODULATE, 2),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TEXTURE, 2),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_TEXTURE, 2),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 2),
                sStateCmd(D3DTSS_TEXCOORDINDEX, 3, 3),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_SELECTARG1, 3),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_DIFFUSE, 3),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 3),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_SELECTARG1, 3),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_DIFFUSE, 3),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_DIFFUSE, 3),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 3),
                sStateCmd(D3DTSS_TEXCOORDINDEX, 4, 4),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 4),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_CURRENT, 4),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 4),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_MODULATE, 4),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_CURRENT, 4),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_DIFFUSE, 4),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 4),
                sStateCmd(D3DTSS_TEXCOORDINDEX, 5, 5),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_ADD, 5),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_TFACTOR | D3DTA_COMPLEMENT, 5),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_TFACTOR, 5),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_ADD, 5),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TFACTOR | D3DTA_COMPLEMENT, 5),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_TFACTOR, 5),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 5),
                sStateCmd(D3DTSS_TEXCOORDINDEX, 6, 6),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 6),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_TFACTOR, 6),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_TFACTOR, 6),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_MODULATE, 6),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TFACTOR, 6),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_TFACTOR, 6),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 6),
                sStateCmd(D3DTSS_TEXCOORDINDEX, 7, 7),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_SELECTARG1, 7),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_TFACTOR, 7),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_TFACTOR, 7),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_SELECTARG1, 7),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TFACTOR, 7),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_TFACTOR, 7),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 7),
                sStateCmd(D3DRS_TEXTUREFACTOR, 0xffffffff)
            };
            // [inferred table name] PC 0x0067c600
            static sStateCmd map201Reset[] = {
                sStateCmd(D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE, 1)
            };

            s = Alloc(rg->GetMapTypes());
            s->m_numStages = 2;
            AttachTable(s, 0, map201Commands, 63);
            AttachTable(s, 1, map201Reset, 1);
            s->m_stages[0].SetDecl(0, 0);
            s->m_stages[0].SetDecl(9, 1);
            s->m_stages[1].m_2c = 0;
            sStateNode *node;
            if (gMDRenderer.AreCubeTexturesAvailable() == 0) {
                node = &m_nodes[m_numNodes++];
                s->m_stages[0].AddStageState(node, 1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
            } else {
                node = &m_nodes[m_numNodes++];
                s->m_stages[0].AddStageState(node, 1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT3);
            }
            return 1;
        }
        break;
    }
    case 0x241: {
        if (gMDRenderer.IsMultiTextureAvailable() == 1) {
            // [inferred table name] PC 0x0067bd78
            static sStateCmd map241Commands[] = {
                sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 0),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_TEXTURE, 0),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 0),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_SELECTARG2, 0),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_DIFFUSE, 0),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 0),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_BLENDCURRENTALPHA, 1),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_TEXTURE, 1),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_CURRENT, 1),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_SELECTARG2, 1),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_TFACTOR, 1),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 1),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_DISABLE, 2),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_DISABLE, 2),
                sStateCmd(D3DRS_ALPHATESTENABLE, FALSE),
                sStateCmd(D3DRS_COLORVERTEX, TRUE),
                sStateCmd(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_COLOR1),
                sStateCmd(STATE_COMMAND_TYPE4, D3DRS_TEXTUREFACTOR)
            };
            // [inferred table name] PC 0x0067c560
            static sStateCmd map241Reset[] = {
                sStateCmd(D3DRS_COLORVERTEX, FALSE),
                sStateCmd(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_MATERIAL),
                sStateCmd(D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE, 1)
            };

            s = Alloc(rg->GetMapTypes());
            s->m_numStages = 2;
            AttachTable(s, 0, map241Commands, 18);
            AttachTable(s, 1, map241Reset, 3);
            s->m_stages[0].SetDecl(0, 0);
            s->m_stages[0].SetDecl(9, 1);
            s->m_stages[1].m_2c = 0;
            sStateNode *node;
            if (gMDRenderer.AreCubeTexturesAvailable() == 0) {
                node = &m_nodes[m_numNodes++];
                s->m_stages[0].AddStageState(node, 1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
            } else {
                node = &m_nodes[m_numNodes++];
                s->m_stages[0].AddStageState(node, 1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT3);
            }
            if (Submit(s, rg, 0) == 1)
                return 1;
        }
        // [inferred table name] PC 0x0067da98
        static sStateCmd map241Fallback[] = {
            sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 0),
            sStateCmd(D3DTSS_COLORARG1, D3DTA_TEXTURE, 0),
            sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 0),
            sStateCmd(D3DTSS_ALPHAOP, D3DTOP_SELECTARG2, 0),
            sStateCmd(D3DTSS_ALPHAARG2, D3DTA_TFACTOR, 0),
            sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 0),
            sStateCmd(D3DTSS_COLOROP, D3DTOP_DISABLE, 1),
            sStateCmd(D3DTSS_ALPHAOP, D3DTOP_DISABLE, 1),
            sStateCmd(D3DRS_ALPHATESTENABLE, FALSE),
            sStateCmd(D3DRS_COLORVERTEX, TRUE),
            sStateCmd(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_COLOR1),
            sStateCmd(STATE_COMMAND_TYPE5, D3DRS_TEXTUREFACTOR)
        };
        // [inferred table name] PC 0x0067c0d0
        static sStateCmd map241Blend[] = {
            sStateCmd(D3DTSS_COLOROP, D3DTOP_SELECTARG1, 0),
            sStateCmd(D3DRS_ALPHABLENDENABLE, TRUE),
            sStateCmd(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA),
            sStateCmd(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA),
            sStateCmd(STATE_COMMAND_TYPE6, D3DRS_TEXTUREFACTOR)
        };
        // [inferred table name] PC 0x0067d228
        static sStateCmd map241FallbackReset[] = {
            sStateCmd(D3DRS_COLORVERTEX, FALSE),
            sStateCmd(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_MATERIAL),
            sStateCmd(D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE, 0)
        };

        s = Alloc(rg->GetMapTypes());
        s->m_numStages = 3;
        AttachTable(s, 0, map241Fallback, 12);
        AttachTable(s, 1, map241Blend, 5);
        AttachTable(s, 2, map241FallbackReset, 3);
        s->m_stages[0].SetDecl(0, 0);
        s->m_stages[1].SetDecl(9, 0);
        s->m_stages[2].m_2c = 0;
        sStateNode *node;
        if (gMDRenderer.AreCubeTexturesAvailable() == 0) {
            node = &m_nodes[m_numNodes++];
            s->m_stages[1].AddStageState(node, 0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
        } else {
            node = &m_nodes[m_numNodes++];
            s->m_stages[1].AddStageState(node, 0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT3);
        }
        return Submit(s, rg, 1);
    }
    case 0x205: {
        if (flag == 1) {
            // [inferred table name] PC 0x0067cf38
            static sStateCmd map205Commands[] = {
                sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 0),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_TEXTURE, 0),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 0),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_MODULATE, 0),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TEXTURE, 0),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_DIFFUSE, 0),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 0),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_ADD, 1),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_TFACTOR | D3DTA_COMPLEMENT, 1),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_TFACTOR, 1),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_ADD, 1),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TFACTOR | D3DTA_COMPLEMENT, 1),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_TFACTOR, 1),
                sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 1),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 2),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_TEXTURE, 2),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_TEXTURE, 2),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_MODULATE, 2),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TFACTOR, 2),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_TFACTOR, 2),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_SELECTARG1, 3),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_TEXTURE | D3DTA_ALPHAREPLICATE, 3),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_SELECTARG1, 3),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TFACTOR, 3),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 4),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_CURRENT, 4),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 4),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_MODULATE, 4),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_CURRENT, 4),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_DIFFUSE, 4),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_ADD, 5),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_DIFFUSE, 5),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 5),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_ADD, 5),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TFACTOR, 5),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_TFACTOR, 5),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 6),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_TFACTOR, 6),
                sStateCmd(D3DTSS_COLORARG2, D3DTA_TFACTOR, 6),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_MODULATE, 6),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TFACTOR, 6),
                sStateCmd(D3DTSS_ALPHAARG2, D3DTA_TFACTOR, 6),
                sStateCmd(D3DTSS_COLOROP, D3DTOP_SELECTARG1, 7),
                sStateCmd(D3DTSS_COLORARG1, D3DTA_TFACTOR, 7),
                sStateCmd(D3DTSS_ALPHAOP, D3DTOP_SELECTARG1, 7),
                sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TFACTOR, 7),
                sStateCmd(D3DRS_TEXTUREFACTOR, 0xffffffff)
            };
            // [inferred table name] PC 0x0067db58
            static sStateCmd map205Reset[] = {
                sStateCmd(D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE, 1)
            };

            s = Alloc(rg->GetMapTypes());
            s->m_numStages = 2;
            AttachTable(s, 0, map205Commands, 47);
            AttachTable(s, 1, map205Reset, 1);
            s->m_stages[0].SetDecl(0, 0);
            s->m_stages[0].SetDecl(9, 1);
            s->m_stages[1].m_2c = 0;
            sStateNode *node;
            if (gMDRenderer.AreCubeTexturesAvailable() == 0) {
                node = &m_nodes[m_numNodes++];
                s->m_stages[0].AddStageState(node, 1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
            } else {
                node = &m_nodes[m_numNodes++];
                s->m_stages[0].AddStageState(node, 1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT3);
            }
            return 1;
        }
        break;
    }
    }
    return 0;
}

// 0x004e1e20. [inferred] Program one stage of the setup cached for a blend combination; 0 = no such stage.
int cRenderSetupCache::ApplyStage(cTextureBlends &blends, int stage)
{
    sRenderSetup *setup = Lookup(blends.m_mapTypes);
    if (setup == 0)
        return 0;
    if (stage >= setup->m_numStages)
        return 0;
    return setup->m_stages[stage].Apply(blends);
}

// 0x004e1e60. [inferred] Movie setup; PC-only DX8 operation, no PAL twin.
void cPS2Renderer::PrepareMovieTexture(int mode)
{
    PrepareDefaultTexture();
    BindTextureHandle(0, stageTexPool[mode + 1]);
    SetTextureStageState(0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
    SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
    SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
}

// 0x004e1fa0. [inferred] DX8 default texture modulation, PC-only.
void cPS2Renderer::PrepareDefaultTexture()
{
    BindTextureHandle(0, stageTexPool[0]);
    SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
    SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    SetTextureStageState(0, D3DTSS_MIPFILTER, D3DTEXF_POINT);
    SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
}

// 0x004e1f20. PAL 0x002245e0; PC map 3 also depends on the device setup mode.
int cPS2Renderer::DoesMapTypeUseAlphaChannel(int mapType)
{
    switch (mapType) {
    case 2: return 1;
    case 3: return IsDotProduct3Available() != 1;
    default: return 0;
    }
}

// 0x004e1f50. PAL 0x00227500 is constant; the PC backend excludes maps 1/9.
int cPS2Renderer::DoesMapTypeHaveCoordSet(int mapType)
{
    switch (mapType) {
    case 1: case 9: return 0;
    case 3: return IsDotProduct3Available() != 1;
    default: return 1;
    }
}

// 0x004e1f80. PAL 0x00227510 is constant; only PC map 3 modifies vertices.
int cPS2Renderer::DoesMapTypeModifyVertices(int mapType)
{
    switch (mapType) {
    case 1: case 9: return 0;
    case 3: return 1;
    default: return 0;
    }
}

// PC 0x004e1960. PC-only DX8 map setup; no PAL twin. Names inferred.
// `stage` [inferred: its name, and one pointer used again for every record]. That the records were not reached through `this`
// shows in retail: VC6 tells at most 31 members reached through one pointer apart and keeps a call's pushes behind the stores
// it cannot tell apart. This function stores to more than 31 members, yet retail has the pushes in front of the stores in all
// seven blocks that end in a call of AreMapOperationsAvailable.
void cRenderSetupCache::Initialise()
{
    int i;
    sMapTextureStage *stage;
    for (i = 0; i < 0x800; ++i)
        m_setupOf[i] = -1;
    for (i = 0; i < 10; ++i) {
        m_mapCapabilities[i].available = 0;
        m_mapCapabilities[i].priority = 1;
    }
    m_mapCapabilities[0].priority = 1;
    m_mapCapabilities[5].priority = 2;
    m_mapCapabilities[7].priority = 3;
    m_mapCapabilities[6].priority = 7;
    m_mapCapabilities[4].priority = 5;
    m_mapCapabilities[1].priority = 6;
    m_mapCapabilities[9].priority = 4;
    m_mapCapabilities[2].priority = 8;
    m_mapCapabilities[3].priority = 9;
    m_mapCapabilities[0].available = 1;
    stage = &m_mapStages[0];
    stage->colourOp = D3DTOP_MODULATE;
    stage->colourArg1 = D3DTA_TEXTURE;
    stage->colourArg2 = D3DTA_DIFFUSE;
    stage->alphaOp = D3DTOP_MODULATE;
    stage->alphaArg1 = D3DTA_TEXTURE;
    stage->alphaArg2 = D3DTA_DIFFUSE;
    stage->flags = 0;
    if (!(gMDRenderer.pCurObject->caps.DevCaps & D3DDEVCAPS_SEPARATETEXTUREMEMORIES)) {
        stage = &m_mapStages[4];
        stage->alphaOp = D3DTOP_SELECTARG2;
        stage->colourOp = D3DTOP_ADD;
        stage->colourArg1 = D3DTA_TEXTURE;
        stage->colourArg2 = D3DTA_CURRENT;
        stage->alphaArg1 = D3DTA_TEXTURE;
        stage->alphaArg2 = D3DTA_CURRENT;
        stage->flags = 0;
        if (AreMapOperationsAvailable(4))
            m_mapCapabilities[4].available = 1;
        stage = &m_mapStages[8];
        stage->colourOp = D3DTOP_SUBTRACT;
        stage->colourArg1 = D3DTA_TEXTURE | D3DTA_COMPLEMENT;
        stage->colourArg2 = D3DTA_CURRENT | D3DTA_COMPLEMENT;
        stage->alphaOp = D3DTOP_SELECTARG2;
        stage->alphaArg1 = D3DTA_TEXTURE;
        stage->alphaArg2 = D3DTA_CURRENT;
        stage->flags = 0;
        if (AreMapOperationsAvailable(8))
            m_mapCapabilities[8].available = 1;
        stage = &m_mapStages[1];
        stage->colourOp = D3DTOP_ADDSMOOTH;
        stage->colourArg1 = D3DTA_TEXTURE;
        stage->colourArg2 = D3DTA_CURRENT;
        stage->alphaOp = D3DTOP_SELECTARG2;
        stage->alphaArg1 = D3DTA_TEXTURE;
        stage->alphaArg2 = D3DTA_CURRENT;
        stage->flags = 2;
        if (!AreMapOperationsAvailable(1))
            stage->colourOp = D3DTOP_ADD;
        if (AreMapOperationsAvailable(1))
            m_mapCapabilities[1].available = 1;
        stage = &m_mapStages[2];
        stage->colourOp = D3DTOP_MODULATEALPHA_ADDCOLOR;
        stage->colourArg1 = D3DTA_TEXTURE;
        stage->colourArg2 = D3DTA_CURRENT;
        stage->alphaOp = D3DTOP_SELECTARG2;
        stage->alphaArg1 = D3DTA_TEXTURE;
        stage->alphaArg2 = D3DTA_CURRENT;
        stage->flags = 0;
        if (AreMapOperationsAvailable(2))
            m_mapCapabilities[2].available = 1;
        stage = &m_mapStages[5];
        stage->colourOp = D3DTOP_MODULATE;
        stage->colourArg1 = D3DTA_TEXTURE;
        stage->colourArg2 = D3DTA_CURRENT;
        stage->alphaOp = D3DTOP_SELECTARG2;
        stage->alphaArg1 = D3DTA_TEXTURE;
        stage->alphaArg2 = D3DTA_CURRENT;
        stage->flags = 0;
        if (AreMapOperationsAvailable(5))
            m_mapCapabilities[5].available = 1;
        stage = &m_mapStages[6];
        stage->colourOp = D3DTOP_BLENDTEXTUREALPHA;
        stage->colourArg1 = D3DTA_TEXTURE;
        stage->colourArg2 = D3DTA_CURRENT;
        stage->alphaOp = D3DTOP_SELECTARG1;
        stage->alphaArg1 = D3DTA_TEXTURE;
        stage->alphaArg2 = D3DTA_CURRENT;
        stage->flags = 0;
        if (AreMapOperationsAvailable(6))
            m_mapCapabilities[6].available = 1;
        stage = &m_mapStages[7];
        stage->colourOp = D3DTOP_BLENDFACTORALPHA;
        stage->colourArg1 = D3DTA_TEXTURE;
        stage->colourArg2 = D3DTA_CURRENT;
        stage->alphaOp = D3DTOP_SELECTARG2;
        stage->alphaArg1 = D3DTA_TEXTURE;
        stage->alphaArg2 = D3DTA_CURRENT;
        stage->flags = 0;
        if (AreMapOperationsAvailable(7))
            m_mapCapabilities[7].available = 1;
    }
}

// 0x004e1c80. [inferred] PC-only D3D texture-operation capability query.
int cRenderSetupCache::IsTextureOperationAvailable(D3DTEXTUREOP op)
{
    DWORD mask = 0;
    switch (op) {
    case D3DTOP_DISABLE: mask = D3DTEXOPCAPS_DISABLE; break;
    case D3DTOP_SELECTARG1: mask = D3DTEXOPCAPS_SELECTARG1; break;
    case D3DTOP_SELECTARG2: mask = D3DTEXOPCAPS_SELECTARG2; break;
    case D3DTOP_MODULATE: mask = D3DTEXOPCAPS_MODULATE; break;
    case D3DTOP_MODULATE2X: mask = D3DTEXOPCAPS_MODULATE2X; break;
    case D3DTOP_MODULATE4X: mask = D3DTEXOPCAPS_MODULATE4X; break;
    case D3DTOP_ADD: mask = D3DTEXOPCAPS_ADD; break;
    case D3DTOP_ADDSIGNED: mask = D3DTEXOPCAPS_ADDSIGNED; break;
    case D3DTOP_ADDSIGNED2X: mask = D3DTEXOPCAPS_ADDSIGNED2X; break;
    case D3DTOP_SUBTRACT: mask = D3DTEXOPCAPS_SUBTRACT; break;
    case D3DTOP_ADDSMOOTH: mask = D3DTEXOPCAPS_ADDSMOOTH; break;
    case D3DTOP_BLENDDIFFUSEALPHA: mask = D3DTEXOPCAPS_BLENDDIFFUSEALPHA; break;
    case D3DTOP_BLENDTEXTUREALPHA: mask = D3DTEXOPCAPS_BLENDTEXTUREALPHA; break;
    case D3DTOP_BLENDFACTORALPHA: mask = D3DTEXOPCAPS_BLENDFACTORALPHA; break;
    case D3DTOP_BLENDTEXTUREALPHAPM: mask = D3DTEXOPCAPS_BLENDTEXTUREALPHAPM; break;
    case D3DTOP_BLENDCURRENTALPHA: mask = D3DTEXOPCAPS_BLENDCURRENTALPHA; break;
    case D3DTOP_PREMODULATE: mask = D3DTEXOPCAPS_PREMODULATE; break;
    case D3DTOP_MODULATEALPHA_ADDCOLOR: mask = D3DTEXOPCAPS_MODULATEALPHA_ADDCOLOR; break;
    case D3DTOP_MODULATECOLOR_ADDALPHA: mask = D3DTEXOPCAPS_MODULATECOLOR_ADDALPHA; break;
    case D3DTOP_MODULATEINVALPHA_ADDCOLOR: mask = D3DTEXOPCAPS_MODULATEINVALPHA_ADDCOLOR; break;
    case D3DTOP_MODULATEINVCOLOR_ADDALPHA: mask = D3DTEXOPCAPS_MODULATEINVCOLOR_ADDALPHA; break;
    case D3DTOP_BUMPENVMAP: mask = D3DTEXOPCAPS_BUMPENVMAP; break;
    case D3DTOP_BUMPENVMAPLUMINANCE: mask = D3DTEXOPCAPS_BUMPENVMAPLUMINANCE; break;
    case D3DTOP_DOTPRODUCT3: mask = D3DTEXOPCAPS_DOTPRODUCT3; break;
    }
    return (gMDRenderer.pCurObject->caps.TextureOpCaps & mask) != 0;
}

// 0x004e6380. [inferred] Query DOTPRODUCT3 through the embedded setup cache.
int cPS2Renderer::IsDotProduct3Available()
{
    return renderSetupCache.IsTextureOperationAvailable(D3DTOP_DOTPRODUCT3);
}

// PC 0x004e1dd0; PC-only DX8 map setup, names inferred.
int cRenderSetupCache::AreMapOperationsAvailable(int mapType)
{
    if (IsTextureOperationAvailable(m_mapStages[mapType].colourOp) &&
        IsTextureOperationAvailable(m_mapStages[mapType].alphaOp))
        return 1;
    return 0;
}

// PC 0x004e1c30; discard the enabled map with the highest priority value.
// The PC compares unsigned priorities and chooses the later map on ties.
unsigned int cRenderSetupCache::RemoveHighestPriorityMap(unsigned int mapTypes)
{
    unsigned int selected = 0;
    unsigned int priority = 0;
    for (unsigned int i = 0; i < 10; ++i) {
        if (priority <= m_mapCapabilities[i].priority && (mapTypes & (1 << i))) {
            priority = m_mapCapabilities[i].priority;
            selected = i;
        }
    }
    return mapTypes & ~(1 << selected);
}

// PC 0x004e4fd0 -- fallback multipass setups. [inferred name]
// PC-only; PS2 CreateRenderSetup is a stub. Local static guard ordering gives
// the source case order 0x11, 0x101, 0x21, 0x201, 0x205, 3.
int cRenderSetupCache::BuildFallbackRenderSetup(cRenderGroup *rg, int unused)
{
    switch ((int)rg->GetMapTypes()) {
    case 0x11: {
        // [inferred table name] PC 0x0067cc70
        static sStateCmd map11[] = {
            sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 0),
            sStateCmd(D3DTSS_COLORARG1, D3DTA_TEXTURE, 0),
            sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 0),
            sStateCmd(D3DTSS_ALPHAOP, D3DTOP_MODULATE, 0),
            sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TEXTURE, 0),
            sStateCmd(D3DTSS_ALPHAARG2, D3DTA_DIFFUSE, 0),
            sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 0),
            sStateCmd(D3DTSS_COLOROP, D3DTOP_DISABLE, 1),
            sStateCmd(D3DTSS_ALPHAOP, D3DTOP_DISABLE, 1)
        };
        // [inferred table name] PC 0x0067da58
        static sStateCmd map11Blend[] = {
            sStateCmd(D3DRS_ALPHABLENDENABLE, TRUE),
            sStateCmd(D3DRS_ALPHATESTENABLE, FALSE),
            sStateCmd(D3DRS_SRCBLEND, D3DBLEND_ONE),
            sStateCmd(D3DRS_DESTBLEND, D3DBLEND_ONE)
        };

        sRenderSetup *s = Alloc(rg->GetMapTypes());
        s->m_numStages = 2;
        AttachTable(s, 0, map11, 9);
        AttachTable(s, 1, map11Blend, 4);
        s->m_stages[0].SetDecl(0, 0);
        s->m_stages[1].SetDecl(4, 0);
        return Submit(s, rg, 1);
    }
    case 0x101: {
        // [inferred table name] PC 0x0067cdb0
        static sStateCmd map101[] = {
            sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 0),
            sStateCmd(D3DTSS_COLORARG1, D3DTA_TEXTURE, 0),
            sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 0),
            sStateCmd(D3DTSS_ALPHAOP, D3DTOP_SELECTARG1, 0),
            sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TEXTURE, 0),
            sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 0),
            sStateCmd(D3DTSS_COLOROP, D3DTOP_DISABLE, 1),
            sStateCmd(D3DTSS_ALPHAOP, D3DTOP_DISABLE, 1)
        };
        // [inferred table name] PC 0x0067cee8
        static sStateCmd map101Blend[] = {
            sStateCmd(D3DTSS_COLOROP, D3DTOP_SELECTARG1, 0),
            sStateCmd(D3DRS_ALPHABLENDENABLE, TRUE),
            sStateCmd(D3DRS_ALPHATESTENABLE, FALSE),
            sStateCmd(D3DRS_SRCBLEND, D3DBLEND_ZERO),
            sStateCmd(D3DRS_DESTBLEND, D3DBLEND_INVSRCCOLOR)
        };

        sRenderSetup *s = Alloc(rg->GetMapTypes());
        s->m_numStages = 2;
        AttachTable(s, 0, map101, 8);
        AttachTable(s, 1, map101Blend, 5);
        s->m_stages[0].SetDecl(0, 0);
        s->m_stages[1].SetDecl(8, 0);
        return Submit(s, rg, 0);
    }
    case 0x21: {
        // [inferred table name] PC 0x0067d5f8
        static sStateCmd map21[] = {
            sStateCmd(D3DTSS_COLOROP, D3DTOP_SELECTARG1, 0),
            sStateCmd(D3DTSS_COLORARG1, D3DTA_TEXTURE, 0),
            sStateCmd(D3DTSS_ALPHAOP, D3DTOP_SELECTARG1, 0),
            sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TEXTURE, 0),
            sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 0),
            sStateCmd(D3DTSS_COLOROP, D3DTOP_DISABLE, 1),
            sStateCmd(D3DTSS_ALPHAOP, D3DTOP_DISABLE, 1)
        };
        // [inferred table name] PC 0x0067c590
        static sStateCmd map21Blend[] = {
            sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 0),
            sStateCmd(D3DTSS_COLORARG1, D3DTA_TEXTURE, 0),
            sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 0),
            sStateCmd(D3DRS_ALPHABLENDENABLE, TRUE),
            sStateCmd(D3DRS_ALPHATESTENABLE, FALSE),
            sStateCmd(D3DRS_SRCBLEND, D3DBLEND_ZERO),
            sStateCmd(D3DRS_DESTBLEND, D3DBLEND_SRCCOLOR)
        };

        sRenderSetup *s = Alloc(rg->GetMapTypes());
        s->m_numStages = 2;
        AttachTable(s, 0, map21, 7);
        AttachTable(s, 1, map21Blend, 7);
        s->m_stages[0].SetDecl(0, 0);
        s->m_stages[1].SetDecl(5, 0);
        return Submit(s, rg, 0);
    }
    case 0x201: {
        // [inferred table name] PC 0x0067d358
        static sStateCmd map201[] = {
            sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 0),
            sStateCmd(D3DTSS_COLORARG1, D3DTA_TEXTURE, 0),
            sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 0),
            sStateCmd(D3DTSS_ALPHAOP, D3DTOP_MODULATE, 0),
            sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TEXTURE, 0),
            sStateCmd(D3DTSS_ALPHAARG2, D3DTA_DIFFUSE, 0),
            sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 0),
            sStateCmd(D3DTSS_COLOROP, D3DTOP_DISABLE, 1),
            sStateCmd(D3DTSS_ALPHAOP, D3DTOP_DISABLE, 1)
        };
        // [inferred table name] PC 0x0067ca10
        static sStateCmd map201Blend[] = {
            sStateCmd(D3DRS_ALPHABLENDENABLE, TRUE),
            sStateCmd(D3DRS_ALPHATESTENABLE, FALSE),
            sStateCmd(D3DRS_SRCBLEND, D3DBLEND_ONE),
            sStateCmd(D3DRS_DESTBLEND, D3DBLEND_ONE)
        };
        // [inferred table name] PC 0x0067cc58
        static sStateCmd map201Reset[] = {
            sStateCmd(D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE, 0)
        };

        sRenderSetup *s = Alloc(rg->GetMapTypes());
        s->m_numStages = 3;
        AttachTable(s, 0, map201, 9);
        AttachTable(s, 1, map201Blend, 4);
        AttachTable(s, 2, map201Reset, 1);
        s->m_stages[0].SetDecl(0, 0);
        s->m_stages[1].SetDecl(9, 0);
        s->m_stages[2].m_2c = 0;
        if (gMDRenderer.AreCubeTexturesAvailable() == 0)
            s->m_stages[1].AddStageState(&m_nodes[m_numNodes++], 0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
        else
            s->m_stages[1].AddStageState(&m_nodes[m_numNodes++], 0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT3);
        return Submit(s, rg, 1);
    }
    case 0x205: {
        if (gMDRenderer.IsMultiTextureAvailable() == 1) {
        // [inferred table name] PC 0x0067d4b0
        static sStateCmd map205[] = {
            sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 0),
            sStateCmd(D3DTSS_COLORARG1, D3DTA_TEXTURE, 0),
            sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 0),
            sStateCmd(D3DTSS_ALPHAOP, D3DTOP_SELECTARG1, 0),
            sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TEXTURE, 0),
            sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 0),
            sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATEALPHA_ADDCOLOR, 1),
            sStateCmd(D3DTSS_COLORARG1, D3DTA_TEXTURE, 1),
            sStateCmd(D3DTSS_COLORARG2, D3DTA_CURRENT, 1),
            sStateCmd(D3DTSS_ALPHAOP, D3DTOP_SELECTARG2, 1),
            sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TEXTURE, 1),
            sStateCmd(D3DTSS_ALPHAARG2, D3DTA_CURRENT, 1),
            sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 1),
            sStateCmd(D3DTSS_COLOROP, D3DTOP_DISABLE, 2),
            sStateCmd(D3DTSS_ALPHAOP, D3DTOP_DISABLE, 2)
        };
        // [inferred table name] PC 0x0067d2e8
        static sStateCmd map205Reset[] = {
            sStateCmd(D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE, 1)
        };

            sRenderSetup *s = Alloc(rg->GetMapTypes());
            s->m_numStages = 2;
            AttachTable(s, 0, map205, 15);
            AttachTable(s, 1, map205Reset, 1);
            s->m_stages[0].SetDecl(0, 0);
            s->m_stages[0].SetDecl(9, 1);
            s->m_stages[1].m_2c = 0;
            if (gMDRenderer.AreCubeTexturesAvailable() == 0)
                s->m_stages[0].AddStageState(&m_nodes[m_numNodes++], 1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
            else
                s->m_stages[0].AddStageState(&m_nodes[m_numNodes++], 1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT3);
            return Submit(s, rg, 0);
        }
        // Single-texture devices use the same three-pass setup as map mask 3.
    }
    case 3: {
        // [inferred table name] PC 0x0067d258
        static sStateCmd map03[] = {
            sStateCmd(D3DTSS_COLOROP, D3DTOP_MODULATE, 0),
            sStateCmd(D3DTSS_COLORARG1, D3DTA_TEXTURE, 0),
            sStateCmd(D3DTSS_COLORARG2, D3DTA_DIFFUSE, 0),
            sStateCmd(D3DTSS_ALPHAOP, D3DTOP_MODULATE, 0),
            sStateCmd(D3DTSS_ALPHAARG1, D3DTA_TEXTURE, 0),
            sStateCmd(D3DTSS_ALPHAARG2, D3DTA_DIFFUSE, 0),
            sStateCmd(D3DTSS_MIPFILTER, D3DTEXF_LINEAR, 0),
            sStateCmd(D3DTSS_COLOROP, D3DTOP_DISABLE, 1),
            sStateCmd(D3DTSS_ALPHAOP, D3DTOP_DISABLE, 1)
        };
        // [inferred table name] PC 0x0067d2f8
        static sStateCmd map03Blend[] = {
            sStateCmd(D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2, 0),
            sStateCmd(D3DRS_ALPHABLENDENABLE, TRUE),
            sStateCmd(D3DRS_ALPHATESTENABLE, FALSE),
            sStateCmd(D3DRS_SRCBLEND, D3DBLEND_ONE),
            sStateCmd(D3DRS_DESTBLEND, D3DBLEND_ONE)
        };
        // [inferred table name] PC 0x0067dd00
        static sStateCmd map03Reset[] = {
            sStateCmd(D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE, 0)
        };

        sRenderSetup *s = Alloc(rg->GetMapTypes());
        s->m_numStages = 3;
        AttachTable(s, 0, map03, 9);
        AttachTable(s, 1, map03Blend, 5);
        AttachTable(s, 2, map03Reset, 1);
        s->m_stages[0].SetDecl(0, 0);
        s->m_stages[1].SetDecl(1, 0);
        s->m_stages[2].m_2c = 0;
        return Submit(s, rg, 1);
    }
    case 9:
        return 0;
    default:
        return 0;
    }
}
