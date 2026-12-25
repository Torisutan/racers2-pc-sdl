#ifndef LR2_LOADWORLD_H
#define LR2_LOADWORLD_H

// Load World.cpp — cLayerManager (world layer manager, a cObject-derived game object). PS2 oracle:
// Load World.cpp / cLayerManager (LR2.MAP). Opened 2026-07-15 (GetObjectSize leaf-harvest).
struct String24;   // 24-byte fixed name (full definition below)
struct sFileName;  // 128-byte source-file name buffer (FileName.h); the cLegoWorld ctor copies it in

// cLayerMask — collision-layer bitset (0x20 bytes). Real IsLayerOn/FlipLayer live in ObjectControl.cpp;
// declared-only here so calls emit relocs. IsLayerOn tests bit n; layer bits of a descriptor = field>>5.
#include "LayerMask.h"   // cLayerMask spine (0x20-byte collision-layer bitset; IsLayerOn/FlipLayer)

// cObject-derived: PS2 ctor passes eObjType 9 (see src/loadworld/Layers.cpp, which keeps the data layout
// TU-locally for now). The base gives the real vptr, so the cLegoWorld teardown is a genuine slot-7 vcall
// + `delete`.
#include "Object.h"
#include "String24.h"   // 24-byte fixed name buffer (cLayerManager::m_layerNames; spine value type)
// Names of the members [inferred]; the constructor 0x004e6540 copies both arrays.
struct sInitLayerManager : sInitCObject {
    char       _unk34[0x2f8 - 0x34];   // no code reads it
    cLayerMask layerMasks[10];         // +0x2f8
    String24   layerNames[10];         // +0x438
};

struct cLayerManager : cObject {
    cLayerManager(sInitLayerManager *init);   // 0x004e6540 (PS2 0x002ca260)
    virtual int GetObjectSize();   // 0x004e6600
    int  GetLayerMask(const String24 &name, cLayerMask &out);   // 0x004e6610 (returns 1 if found)

    // Own members after the 0x58-byte cObject base; sizeof 0x288 (GetObjectSize 0x004e6600). The ctor
    // copies both arrays out of sInitLayerManager (+0x2f8 / +0x438). Names [inferred] (no PS2 member symbols).
    cLayerMask m_layerMasks[10];   // +0x058 .. +0x197  (stride 0x20)
    String24   m_layerNames[10];   // +0x198 .. +0x287  (stride 0x18)
};

// cClassRegister — global object registry (singleton this = 0x0067a1cc). ObjectFactory spawns a game
// object from a world descriptor. Declared-only.
struct cClassRegister {
    cClassRegister() {}   // [inferred] empty, as the start-up code 0x004bd0c0 of g_classRegister shows
    // PARAMETER TYPES ARE THE ORACLE'S, not ours: LR2.MAP demangles
    // ObjectFactory__14cClassRegisterFRC8String24iPvi = (const String24&, int, void*, int), PS2
    // 0x00230ec0. The first parameter was written `void *name` until 2026-09-03 -- and a wrong
    // parameter type is a DIFFERENT MANGLED SYMBOL. Passing a reference emits the same address push
    // as the old pointer, so no caller's codegen moves. Return type stays unattested (the map
    // demangles parameters only) and is evidenced by the body: the vcall's result, or 0.
    void *ObjectFactory(const String24 &name, int type, void *data, int flag);   // 0x004bd1b0
    // 0x004bd150 -- ADDITIVE, non-virtual, layout-inert. NAME AND SIGNATURE ORACLE-ATTESTED:
    // GetClassRegistration__14cClassRegisterFRC8String24 (ClassRegister.cpp). Like `Register` below it
    // carries no address of its own because it sits in the map's ADDRESS-LESS symbol list; the PC
    // address is pinned by ObjectFactory's own first call. Returns the registration or null.
    struct cClassRegistration *GetClassRegistration(const String24 &name);   // 0x004bd150
    // 0x004bd0d0 -- sorted-insert a cClassRegistration into the table at 0x0067a1d0, keeping the count
    // at 0x0067a314. Every cRegisterX ctor reaches it through cClassRegistration's base ctor.
    //
    // NAME IS THE ORACLE'S, AND IT WAS VERY NEARLY INVENTED. This was first written as an address-name,
    // `Fn4bd0d0`, on the reasoning that LR2.MAP gives cClassRegister only ObjectFactory and so the PS2
    // build must have inlined the insert. **That reasoning was wrong, and a bank-script assertion caught
    // it**: asserting the method set of cClassRegister returned `Register`, `GetClassRegistration` and
    // `ObjectFactory`, not `ObjectFactory` alone. `Register__14cClassRegisterFP18cClassRegistration`
    // takes exactly this function's parameter type. It carries no address because it lives in the map's
    // ADDRESS-LESS symbol list -- the second entry class, which names PC functions the PS2 inlined -- so
    // grepping the addressed table alone finds nothing and looks like proof of absence.
    void Register(struct cClassRegistration *reg);

    // Sorted by name. STATIC: Register and GetClassRegistration never read `this`. Names attested: LR2.MAP
    // pClassRegs__14cClassRegister (.bss, 320 B = 80 pointers) and NumClasses__14cClassRegister.
    static struct cClassRegistration *pClassRegs[80];   // 0x0067a1d0, up to this .obj's TWOPI 0x0067a310
    static unsigned int NumClasses;                  // 0x0067a314
};
extern cClassRegister g_classRegister;   // 0x0067a1cc

// cRegisterLayerManager — object-registry factory for cLayerManager (PS2 cRegisterLayerManager, Layers.cpp).
#include "ClassRegistration.h"   // cClassRegistration base
struct cRegisterLayerManager : cClassRegistration {   // vtable 0x00536be0
    cRegisterLayerManager();                          // 0x004e64f0 registers "cLayerManager"
    void *MakeGameObj(int version, void *initData);   // 0x004e6510  new(0x288) + cLayerManager ctor
};

// --- cLegoWorld (Load World.cpp / cLegoWorld : cWorld : cObject, LR2.MAP). The main game-world object.
// Anchored 2026-07-16 via cObject ctor (FUN_004a2e20, eObjType 0x100) + the +0x32f4 String24 layer-mask
// array; PC cluster ~0x49axxx-0x49bxxx. cLegoWorld is a huge object (>0x3460 bytes); methods use
// (char*)this+off casts rather than a full field layout.
#include "String24.h"   // 24-byte fixed name buffer (spine value type; see LoadLayerMask rep-movsd)

// A layer-mask stack entry (stride 0x24): the layer name + bookkeeping. PS2 cLegoWorld ctor 0x26a340
// default-constructs the 10 names (+0x32f4, stride 0x24, end +0x345c) and nothing else of the entry.
struct sLayerInfo {
    String24 name;        // +0x00
    int      firstObject; // +0x18  m_numObjects when the layer was pushed (LoadLayerMask)
    int      count;       // +0x1c  #objects the layer appended (RemoveLayerMask unwinds this many)
    int      on;          // +0x20  requested state of layer bit 0xfd
};                        // 0x24

// One object record of a loaded world file (cLegoWorld::InitialiseObject, PS2 0x26a450): a fixed 0x24-byte
// header, then m_dataSize bytes of class init data starting at +0x24 (records are packed back to back at
// stride 0x24 + m_dataSize). The init data begins with the object's cObjectControl word, whose bits 5..12
// are its layer (the `>> 5` every layer walk does). Field names [inferred] from the PS2 body.
#include "InitCObject.h"   // sInitCObject
struct sWorldObjectRecord {
    int          m_00;          // +0x00  (not read by any reconstructed body)
    String24     m_className;   // +0x04  cClassRegister key (ObjectFactory arg 1)
    int          m_1c;          // +0x1c  (not read by any reconstructed body)
    int          m_dataSize;    // +0x20  size of the init data (ObjectFactory arg 2)
    // +0x24, +0x28 where pointers have 8 bytes: the start record of the class, which may hold pointers (WorldRecords.h). Its head
    // .ctl is the packed cObjectControl word (layer = bits 5..12). Never constructed here.
    alignas(void *) sInitCObject m_init;
};

// cObject engine grand-base (Object.h) and cWorld (World.h, World.cpp).
#include "Object.h"
#include "World.h"
#include "LoadingScreens.h"   // cLoadingScreensManager -- InitialiseGameObjects reports progress through it

// The loading-screens manager InitialiseGameObjects drives is gTheGameManager.m_loadingScreensMgr (+0xd4):
// the OG loads it with `mov edx,[0x005544cc]` (0x0049b3e7) = 0x005543f8 + 0xd4. The stand-alone
// g_loadingScreens extern ([address TODO]) was split-variable debt and is gone (16.12.2026). NOTE ALSO that 0x00502a10, which LoadingScreens.h attributes to SetLoadingProgress, has ~40
// callers including a RENDERER one (FUN_004e8720) that passes shorts, not a progress fraction -- so that
// address is very likely an ICF FOLD of two identical bodies. The attribution is right for THIS call site.

// cLegoWorld : cWorld : cObject (LR2.MAP, Load World.cpp). PC vtable 0x00534ac8 (confirmed sibling #4152).
// Members from the PS2 ctor 0x26a340 (zeroes +0xdc/+0x32e0/+0x32e4/+0x32f0, constructs the 10 layer names,
// end +0x345c), InitialiseObject 0x26a450 (+0xd8 record buffer, +0xdc count, +0xe0 record-pointer table,
// +0x32e0 = ObjectFactory'd layer manager, +0x32e8/+0x32ec = two GetMemory'd object arrays) and the
// layer methods. The record table runs +0xe0..+0x32e0 = 0xc80 pointers.
// Virtual overrides (slots 4/5/7 + dtor per the PC vtable) are NOT declared yet: the bodies below are still
// reached under their own non-virtual names. TODO with the cObject slot-naming pass.
struct cLegoWorld : cWorld {
    cLegoWorld(sFileName &name);                        // 0x0049ae10
    void LoadLayerMask(const String24 &name, int on);   // 0x0049b190  push a layer, spawn its objects
    void InitialiseGameObjects(float from, float to);   // 0x0049b340 (PS2 InitialiseGameObjects__10cLegoWorldFff)
    void RemoveLayerMask(const String24 &name);         // 0x0049b2e0  pop top layer, delete its objects
    void InitialiseObject();                            // 0x0049ae80 (PS2 0x0026a450) vtable slot 4
    virtual int ReInitialisable() { return 0; }   // slot 5, 0x00403910 (folded; PS2 0x0026b280)
    void ShutDownObject();                              // 0x0049b120  teardown (vtable slot 7)
    void ShutdownGameObjects();                         // 0x0049b4d0  per-layer: shut down each object on the layer

    sWorldObjectRecord *m_recordBuffer;         // +0xd8   the packed records (GetMemory; freed in ShutDownObject)
    int                 m_numRecords;           // +0xdc
    sWorldObjectRecord *m_records[0xc80];       // +0xe0   pointers into m_recordBuffer
    cLayerManager      *m_layerManager;         // +0x32e0
    int                 m_numObjects;           // +0x32e4
    cObject           **m_objects;              // +0x32e8 spawn order
    cObject           **m_initOrder;            // +0x32ec m_objects sorted by m_objType>>8 (InitialiseGameObjects)
    int                 m_numLayers;            // +0x32f0 layer-mask stack depth
    sLayerInfo          m_layers[10];           // +0x32f4 .. +0x345c
};
// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
extern cClassRegistration *pRegisterLayerManager;   // 0x0054af24  (Layers.cpp)

extern const char *g_savedGamesDir;    // 0x00549788
extern const char *g_configFileName;   // 0x0054978c


#endif
