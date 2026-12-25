#ifndef LR2_BODYPARTS_H
#define LR2_BODYPARTS_H
#include "LayoutCheck.h"

// Minifig Bodyparts.cpp — cBodypartManager: lookup table of minifig body-part records (heads/torsos/
// legs/faces), each an array of fixed-stride records with a texture/model id at +0x80. PS2 oracle:
// Minifig Bodyparts.cpp (0x28c430-0x28dc48). PC cluster ~0x0044cd00-0x0044e420, getters at
// 0x0044d870-0x0044d967. Anchored via "Bodypart Manager" name + InitialiseObject (vtable 0x52f584 slot5).
//
// Part-array base pointers (this-relative; each points at an array of records):
//   +0x45c heads(stride 0x88)   +0x464 torso(default)   +0x46c legs
//   +0x474 face row-stride       +0x478 faces
//   +0x480/+0x490 head-name arrays (variant 1/2)   +0x488/+0x498 torso arrays (variant 1/2)
// record: +0x80 = flags/textureId ; +0x84 = model (heads). All strides 0x84 (torso/legs/face) or 0x88 (heads).

#include "Object.h"   // cObject base (sizeof 0x58)
#include "FileName.h" // sFileName

struct cModel;

// The two record types (03.12.2026 raw cleanup). Both start with the 0x80-byte part name -- GetHeadModelName
// returns the record address, i.e. the name -- and the Cache* bodies pass the record address straight to
// cRenderer::LoadTexture as the file name. Strides 0x84 / 0x88 are the index multipliers in every getter.
// Field names [inferred]; roles from the PS2 TrashAllTheThingsThatNeedTrashing (0x0028d9e0): it unloads
// the 0x84 records' +0x80 handle, and for a head record with flag bit 1 (value 2) it deletes the +0x84
// cModel, zeroes it and clears the bit.
struct sBodypartTexture {
    sFileName m_name;       // +0x00  (GetSmallerName takes it as a sFileName&)
    int   m_texture;        // +0x80  cRenderer texture handle (CacheX loads/unloads it)
};
struct sBodypartHead {
    sFileName m_name;       // +0x00
    unsigned m_flags;       // +0x80  bit 0 (1) = cache the model, bit 1 (2) = m_model loaded
    cModel *m_model;        // +0x84
};
LR2_CHECK(sizeof(sBodypartTexture) == 0x84);
LR2_CHECK(sizeof(sBodypartHead) == 0x88);

// cBodypartManager : cObject (rebased 15.12.2026, was flat `char _unk000[0x458]`). Evidence: PS2 vtable
// cBodypartManager::__vt 0x0039c130 = 2 header + 21 slots = cObject's 20 + GetObjectSize (slot 20), paired
// slot-for-slot with PC 0x0052f584 (tools/vtable_pair.py): own overrides at slots 0/4/5/6/7/20, the rest are
// cObject's bodies/ICF stubs. The PC slot-0 ??_G is the folded cObject one (0x004534e0).
struct sInitBodypartManager : sInitCObject {
    sInitBodypartManager(const sInitCObject &base, const sFileName &head, const sFileName &torso, const sFileName &leg,
                         const sFileName &face, const sFileName &alienHead, const sFileName &alienTorso,
                         const sFileName &ramaHead, const sFileName &ramaTorso)
        : sInitCObject(base), headFile(head), torsoFile(torso), legFile(leg), faceFile(face), alienHeadFile(alienHead), alienTorsoFile(alienTorso), ramaHeadFile(ramaHead), ramaTorsoFile(ramaTorso) {}
    sFileName headFile;   // +0x34
    sFileName torsoFile;   // +0xb4
    sFileName legFile;   // +0x134
    sFileName faceFile;   // +0x1b4
    sFileName alienHeadFile;   // +0x234
    sFileName alienTorsoFile;   // +0x2b4
    sFileName ramaHeadFile;   // +0x334
    sFileName ramaTorsoFile;   // +0x3b4
};

struct cBodypartManager : cObject {
public:
    cBodypartManager(sInitBodypartManager *init)
        : cObject(9, init, 0), m_headFile(init->headFile), m_torsoFile(init->torsoFile), m_legFile(init->legFile), m_faceFile(init->faceFile), m_alienHeadFile(init->alienHeadFile), m_alienTorsoFile(init->alienTorsoFile), m_ramaHeadFile(init->ramaHeadFile), m_ramaTorsoFile(init->ramaTorsoFile) {}
    // +0x058..+0x457 the eight text files InitialiseObject 0x0044cd00 opens, one part name on each line. Names [inferred]
    // from the memory tag each file is read under.
    sFileName         m_headFile;          // +0x058
    sFileName         m_torsoFile;         // +0x0d8
    sFileName         m_legFile;           // +0x158
    sFileName         m_faceFile;          // +0x1d8
    sFileName         m_alienHeadFile;     // +0x258
    sFileName         m_alienTorsoFile;    // +0x2d8
    sFileName         m_ramaHeadFile;      // +0x358
    sFileName         m_ramaTorsoFile;     // +0x3d8
    // Each array pointer FOLLOWS its count -- the PS2 teardown loops `count-1 .. count-9` over exactly these
    // pairs (+0x458/+0x45c, +0x460/+0x464, +0x468/+0x46c, +0x470/+0x478). [names inferred]
    int               m_numHeads;      // +0x458
    sBodypartHead    *m_heads;         // +0x45c
    int               m_numTorsos;     // +0x460
    sBodypartTexture *m_torsos;        // +0x464  default torso set (CacheTorso `which` != 1/2)
    int               m_numLegs;       // +0x468
    sBodypartTexture *m_legs;          // +0x46c
    int               m_numFaceRows;   // +0x470
    int               m_facesPerRow;   // +0x474  row stride of m_faces (index = row * this + col)
    sBodypartTexture *m_faces;         // +0x478
    int               m_numHeads1;     // +0x47c  (GetHeadID loops over it)
    sBodypartHead    *m_heads1;        // +0x480  variant-1 heads
    int               m_numTorsos1;    // +0x484  (GetTorsoID loops over it)
    sBodypartTexture *m_torsos1;       // +0x488  variant-1 torsos
    int               m_numHeads2;     // +0x48c
    sBodypartHead    *m_heads2;        // +0x490  variant-2 heads
    int               m_numTorsos2;    // +0x494
    sBodypartTexture *m_torsos2;       // +0x498  variant-2 torsos (object size 0x49c = GetObjectSize)

    virtual ~cBodypartManager();                // slot  0 (PS2 0x0028dbd0; PC folded into cObject's ??_G 0x004534e0)
    virtual void InitialiseObject();            // slot  4  0x0044cd00 (PS2 0x0028c430)
    virtual int  ReInitialisable() { return 0; }             // slot  5  0x00403910 ICF stub `xor eax,eax; ret` (PS2 0x0028dc30)
    virtual int  UpdateObject(float dt);        // slot  6  0x004047a0 ICF fold (PS2 0x0028cd00)
    virtual void ShutDownObject();              // slot  7  0x004ba270 ICF fold (PS2 0x0028ccf0)
    virtual int  GetObjectSize() { return 0x49c; }   // slot 20  0x00407f30 (PS2 0x0028dc40)
    sFileName *GetHeadModelName(int a, int variant); // 0x0044d870  returns the head record = its name
    int GetTorsoTextureID(int a, int variant);  // 0x0044d8c0
    int GetLegTextureID(int i);                  // 0x0044d920
    int GetFaceTextureID(int a, int b);          // 0x0044d940
    void CacheAllHeadsThatNeedIt();                           // 0x0044d970; PS2 inlines it
    void ClearHeadCache();                           // 0x0044d9e0; PS2 inlines it
    cModel *GetHeadModel(int i);                 // 0x0044da70  (PS2 deletes it as a cModel)
    void CacheFace(int set, int slot, int expr); // 0x0044e190 [DONE base] (called cross-TU by cGameManager)
    // Attested siblings (ps2_query cBodypartManager, owner Minifig Bodyparts.cpp) that a per-TU view in
    // Minifigs.h used to carry as `cBodypartManager`:
    void CacheLegs(int a, int b);                // 0x0044dfe0 (PS2 0x0028d500)
    void CacheTorso(int a, int b, int c);        // 0x0044e060 (PS2 0x0028d590)
    // Part-ID LOOKUPS by character name. Signatures oracle-attested exactly (LR2.MAP: FPcRi, FPcRi, FPc) and the
    // ARITIES are byte-verified off each callee's own `ret` tail: `c2 08 00` at 0x0044dce9 and 0x0044deb4 (2 stack
    // args), `c2 04 00` at 0x0044df6b (1 stack arg). Return types inferred `int` as above -- LR2.MAP never attests
    // returns. The `int &` is an OUT-parameter the callee stores the resolved part id into.
    int GetHeadID(const char *name, int &out);         // 0x0044db00 (PS2 0x0028d010)
    int GetTorsoID(const char *name, int &out);        // 0x0044dcf0 (PS2 0x0028d380)
    int GetLegsID(const char *name);                   // 0x0044dec0 (PS2 0x0028d4b0)
    void GetCharacterInfo(const char *name, struct sCharacterInfo &info);   // 0x0044df70 (PS2 0x0028d400)
    void CacheAllTheThingsThatNeedCaching();     // 0x0044e210 (PS2 0x0028d7b0)
    void TrashAllTheThingsThatNeedTrashing();    // 0x0044e290 (PS2 0x0028d9e0)
};

// The 0x00554494 singleton. Three names described it before convergence: a `cPartManager *` view whose
// GetTorsoPart/GetLegsPart/GetHeadPart collided ADDRESS-FOR-ADDRESS with GetTorsoTextureID/
// GetLegTextureID/GetFaceTextureID above (same functions, invented names -- dropped, not merged); a
// `cMiniFigBodypartCache *` cache view; and a correctly-typed `cBodypartManager *` DAT_ marker.
// LR2.MAP attests parameters only, never return types, so the `int` returns above are inferred -- the
// Pick* callers use the value as an opaque part handle.
void GetSmallerName(char *out, sFileName &file);   // 0x0044daa0 (PS2 GetSmallerName__FPcR9sFileName 0x0028ce70)

LR2_CHECK((unsigned)&((cBodypartManager *)0)->m_faces == 0x478);
LR2_CHECK(sizeof(cBodypartManager) == 0x49c);
// gBodypartMgr: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

#endif // LR2_BODYPARTS_H
