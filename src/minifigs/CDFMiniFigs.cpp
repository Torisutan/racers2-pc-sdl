// CDFMiniFigs.cpp -- cRegisterMiniFig, the object-registry factory object for "cMiniFig".
//
// **OWNER IS ORACLE-ATTESTED, NOT INFERRED.** LR2.MAP carries all three symbols in `CDF MiniFigs.cpp`:
//   pRegisterMiniFig                    (object,global)
//   __vt__16cRegisterMiniFig            (object,global)   PS2 .vtables 0x0039F400, size 0x18
//   MakeGameObj__16cRegisterMiniFigFiPv (func,global)     PS2 .text 0x00321220, size 0x188
// That is a DIFFERENT translation unit from Minifigs.cpp (which owns cLegoMiniFig itself), so this is a
// separate file rather than an addition to src/minifigs/Minifigs.cpp -- one OG .obj, one src file.
//
// **PS2/PC DIFFERENCE, STATED BECAUSE IT LOOKS LIKE A CONTRADICTION:** the oracle lists
// `pRegisterMiniFig` in .sdata at 4 bytes -- a POINTER. On PC the registry object itself lives at
// 0x0056ccb0 and is constructed in place by the dynamic initializer below. Only the PC form is
// reconstructed here; the PS2 indirection is not modelled.

#include "ClassRegistration.h"   // cClassRegistration base + its ctor 0x004bd200 (declared-only)
#include "Minifigs.h"
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "CDFMiniFigs.h"
#include "GameControl.h"   // gTheGameManager.m_bodypartMgr
#include "Bodyparts.h"     // cBodypartManager::GetHeadID / GetTorsoID / GetLegsID

char *MiniFigCharacters[55] = {   // 0x00541f10
    "alexis sanister",
    "rocket racer",
    "postman",
    "fireman",
    "policeman",
    "doctor",
    "nurse",
    "fisherman",
    "workman1",
    "workman2",
    "workman3",
    "lighthouse keeper",
    "Jan",
    "Gillian",
    "Suzie",
    "Steve",
    "generic male1",
    "generic male2",
    "generic male3",
    "generic female1",
    "generic female2",
    "generic female3",
    "coastguard",
    "bb",
    "doc",
    "foreman",
    "eskimo1",
    "eskimo2",
    "ross",
    "crystal",
    "arctic doc",
    "cosmo",
    "sparky",
    "slyboots",
    "achu",
    "tribesman1",
    "tribesman2",
    "alexis sanister",
    "mike",
    "professor",
    "johnny thunder",
    "pippin",
    "altair",
    "antares",
    "cassiopeia",
    "rigel",
    "scientist",
    "vega",
    "beige racer",
    "green racer",
    "halloween",
    "lightor",
    "warrior",
    "xmas1",
    "xmas2"
};

// The level-file record a minifig is spawned from (PS2 MakeGameObj__16cRegisterMiniFigFiPv reads exactly these
// fields). [inferred] type and field names.
struct sInitMiniFig : sInitCObject {
    int        character;   // +0x34  index into MiniFigCharacters
    Vector     pos;         // +0x38  -> cLegoMiniFig::startPos
    Quaternion orient;      // +0x44  -> cLegoMiniFig::startOrient
};

// The default minifig descriptor: no racer, no chosen parts.
static sInitLegoMiniFig fig_init(0, 6, 0, 0, 0, NoName);   // 0x0056cc30

// cRegisterMiniFig's own vtable, 0x00531028. **IT IS EXACTLY FOUR SLOTS, AND THAT IS MEASURED, NOT
// ASSUMED:** the next dword (0x00531038) is 0x40490fdb = PI, a float constant, not a code pointer -- the
// cheap vtable-termination test. Slots read from .rdata:
//   +0x00  0x0040ec90
//   +0x04  0x0043c470   <- cRegisterMiniFig::MakeGameObj(int, void*), the oracle-named factory
//   +0x08  0x00403910   <- a known ICF fold hub
//   +0x0c  0x0040eca0
// PS2 gives this vtable size 0x18 against the PC's 0x10; the PC table is genuinely four entries.

struct cRegisterMiniFig : cClassRegistration {
    cRegisterMiniFig();
    void *MakeGameObj(int version, void *initData);   // 0x0043c470 (PS2 0x00321220)
};

// The dynamic initializer for the file-scope registry object  (OG 0x0043c590, 0x1a bytes; `ret` at
// 0x0043c5a9, then SIX `90` to the incremental-link trampoline at 0x0043c5b0).
//
// **EXACTLY the shape already byte-matched for cRegisterWeaponPickup (src/weapons/WeaponPickups.cpp
// 0x004899b0, ALSO 0x1a bytes) and cRegisterSplineSkeleton**: run the cClassRegistration base ctor
// 0x004bd200 with the registry name, then overwrite the base vtable with this class's own.
//
// The literal the OG pushes lives at 0x00542200 and reads "cMiniFig" -- READ FROM THE BYTES, not taken
// from the header. ("cFlare" sits immediately after it at 0x00542214, which is the very next initializer
// at 0x0043c5e0 -- a run of these registration objects share the pool.)
//
// `push <name>` comes BEFORE `mov ecx,<global>`: the argument is pushed first, the receiver loaded
// second. `mov ecx,0x0056ccb0` is a BARE IMMEDIATE INTO ecx, so the global is the OBJECT, not a pointer
// to it.
inline cRegisterMiniFig::cRegisterMiniFig()
    : cClassRegistration((char *)"cMiniFig")
{
}

cRegisterMiniFig theMiniFigRegistration;   // 0x0056ccb0
cClassRegistration *pRegisterMiniFig = &theMiniFigRegistration;   // 0x00541fec

// cRegisterMiniFig::MakeGameObj(int,void*)  (OG 0x0043c470, 0x105 bytes; PS2 0x00321220) -- fill the shared
// descriptor from the level record: its layer and name, the character's head/torso part ids, and -- for a
// character whose parts are all stock (flag 0) -- the face (= head) and legs too; otherwise mark the face
// -1/-2 by the flag. Build the figure and hand it its start position and orientation.
void *cRegisterMiniFig::MakeGameObj(int version, void *initData)
{
    sInitMiniFig *init = (sInitMiniFig *)initData;
    cBodypartManager *parts = gTheGameManager.m_bodypartMgr;
    char *character = MiniFigCharacters[init->character];
    int flag;
    unsigned char layer = init->control.m_layer;
    fig_init.control.m_layer = layer;
    fig_init.f4c = init->name;
    fig_init.head = parts->GetHeadID(character, flag);
    fig_init.torso = parts->GetTorsoID(character, flag);
    if (flag == 0) {
        fig_init.face = fig_init.head;
        fig_init.legs = parts->GetLegsID(character);
    } else {
        fig_init.face = (flag == 1) ? -1 : -2;
    }
    cLegoMiniFig *fig = new cLegoMiniFig(fig_init);
    fig->startPos = init->pos;
    fig->startOrient = init->orient;
    return fig;
}
