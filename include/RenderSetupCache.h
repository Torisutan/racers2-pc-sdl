#ifndef LR2_RENDERSETUPCACHE_H
#define LR2_RENDERSETUPCACHE_H
#include "LayoutCheck.h"

#include <d3d8.h>
#include <string.h>
#include "TextureBlends.h"

// PC-only DX8 cache. Names inferred; layouts from 0x4e24c0/4e27c0/4e5eb0.
struct cRenderGroup;

// [inferred] Special command kinds initialise only type/state; values are
// supplied while submitting the map combination (PC 0x4e2850).
enum eStateCommandType {
    STATE_COMMAND_TYPE4 = 4,
    STATE_COMMAND_TYPE5 = 5,
    STATE_COMMAND_TYPE6 = 6
};

// One DX8 state command as stored in the static tables (0x10 bytes). [names inferred]
struct sStateCmd {
    int type;    // +0x00 0 = render state, 1 = texture-stage state
    unsigned int state;   // +0x04 D3DRS_* / D3DTSS_*
    unsigned int value;   // +0x08
    unsigned int stage;   // +0x0c texture stage (type 1 only)
    // PC 0x4abea0 inlines the default constructor into sStateNode.
    sStateCmd() : type(7) {}
    // PC 0x4e4e60/80 return this in EAX. Their use in guarded local static
    // arrays, with compiler cleanup callbacks, establishes constructor roles.
    sStateCmd(unsigned int s, unsigned int v) : type(0), state(s), value(v) {}
    sStateCmd(unsigned int s, unsigned int v, unsigned int st) : type(1), state(s), value(v), stage(st) {}
    sStateCmd(eStateCommandType t, unsigned int s) : type(t), state(s) {}
    // PC 0x4e5eb0 inlines four ordered field copies (default assignment
    // instead emits a separate source-pointer move with this nontrivial type).
    sStateCmd &operator=(const sStateCmd &other) {
        type = other.type;
        state = other.state;
        value = other.value;
        stage = other.stage;
        return *this;
    }
    // [inferred] Inline reads: sRenderSetupStage::Apply 0x004e2160 loads the state before it works out the value.
    unsigned int GetState() const { return state; }
    unsigned int GetValue() const { return value; }
    ~sStateCmd() {} // Local-static array callbacks (e.g. 0x4e4fc0) are empty.
};

// A command copied into the cache's node pool and linked into a stage's list (0x14 bytes).
struct sStateNode {
    sStateCmd   cmd;     // +0x00
    sStateNode *next;    // +0x10
    sStateNode() {}      // PC 0x004abea0 [inferred type name]
};

// One stage of a setup (0x30 bytes): a declaration slot row, the command list and bookkeeping.
struct sRenderSetupStage {
    int         m_decl[8];   // +0x00 slot values, 0xffffffff = unused (Alloc pre-fills)
    sStateNode *m_cmds;      // +0x20 command list head (prepend order)
    int         m_24;        // +0x24 [role unknown]
    int         m_maxDecl;   // +0x28 highest m_decl index in use
    int         m_2c;        // +0x2c Alloc sets 1; some setups clear it on stage 1/2 [role unknown]
    sRenderSetupStage() {
        m_cmds = 0;
        m_2c = 1;
        m_maxDecl = 0;
        memset(m_decl, 0xff, sizeof(m_decl));
    }
    int  Apply(cTextureBlends &blends);                                  // 0x004e2160 [inferred]
    void Push(sStateNode *node);                                         // 0x004e5ea0
    void AddStageState(sStateNode *node, unsigned int stage, unsigned int state, unsigned int value); // 0x004e5e70
    // PC 0x4e2850 has both inline copies and calls to 0x4e4ea0.
    void SetDecl(int val, int idx) {
        m_decl[idx] = val;
        if (m_maxDecl < idx)
            m_maxDecl = idx;
    }
};

// One cached setup (0xc4 bytes): four stages and how many of them are used.
struct sRenderSetup {
    sRenderSetupStage m_stages[4];   // +0x00
    int               m_numStages;   // +0xc0 (ProcessAndRenderGeometry loops this many passes)
    // PC 0x004abeb0 [inferred type name]. Each stage has eight unused declarations and an empty command list; m_24 is
    // untouched.
    sRenderSetup() : m_numStages(0) {}
};

// PC-only map capabilities, filled by Initialise and read by map selection.
// [inferred names] 0x4e1c30 walks priorities at stride 8; 0x4e1dd0 checks
// colour/alpha operations at stride 0x1c.
struct sMapCapability {
    int available;
    unsigned int priority;
};

struct sMapTextureStage {
    D3DTEXTUREOP colourOp;
    DWORD colourArg1, colourArg2;
    D3DTEXTUREOP alphaOp;
    DWORD alphaArg1, alphaArg2;
    int flags;
};

// The cache, embedded in cPS2Renderer at +0x25148.
struct cRenderSetupCache {
    sRenderSetup m_setups[32];      // +0x0000
    sStateNode   m_nodes[256];      // +0x1880
    signed char  m_setupOf[0x800];  // +0x2c80 setup index per map-type mask, -1 = rejected
    int          m_numSetups;       // +0x3480
    int          m_numNodes;        // +0x3484
    int          m_savedSetups;     // +0x3488 snapshot taken by Alloc, restored by Submit on rejection
    int          m_savedNodes;      // +0x348c
    sMapCapability m_mapCapabilities[10]; // +0x3490
    sMapTextureStage m_mapStages[10];     // +0x34e0
    // +0x35f8 [role unknown]. A member of the cache: the renderer's constructor works out its address from the cache's own
    // (0x004abb49), and calls its constructor where it expands the one of the renderer's last member.
    cTextureBlends m_blends;

    cRenderSetupCache() : m_numSetups(0), m_numNodes(0) {}   // expanded at 0x004abafd
    int IsTextureOperationAvailable(D3DTEXTUREOP op); // PC 0x004e1c80 [inferred]
    void Initialise(); // PC 0x004e1960 [inferred]
    int AreMapOperationsAvailable(int mapType); // PC 0x004e1dd0 [inferred]
    unsigned int RemoveHighestPriorityMap(unsigned int mapTypes); // PC 0x004e1c30 [inferred]
    void SetAlias(unsigned int original, unsigned int replacement); // PC 0x004e6360 [inferred], reuse accepted setup slot
    int  ApplyStage(cTextureBlends &blends, int stage);                      // 0x004e1e20 [inferred]
    sRenderSetup *Lookup(unsigned int mapTypes);                                       // 0x004e24c0
    sRenderSetup *Alloc(unsigned int mapTypes);                                        // 0x004e27c0
    void AttachTable(sRenderSetup *s, int stage, sStateCmd *tbl, int n);      // 0x004e5eb0
    int  Submit(sRenderSetup *s, cRenderGroup *rg, int flag);                 // 0x004e5f30
    int  BuildRenderSetup(cRenderGroup *rg, int param_3);                     // 0x004e2850
    int  BuildFallbackRenderSetup(cRenderGroup *rg, int unused);             // 0x004e4fd0 [inferred]
};

LR2_CHECK(sizeof(cRenderSetupCache) == 0x3620);

#endif
