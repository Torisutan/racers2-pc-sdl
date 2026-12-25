#ifndef LR2_FIREWORKS_H
#define LR2_FIREWORKS_H

// cFireWorkManager -- owner FireWorks.cpp (PS2 oracle FireWorks.cpp; methods __16cFireWorkManager). Held by
// cEffectsManager::firework (+0x80); created/initialised/destroyed by cEffectsManager, switched by
// cGameManager (SwitchFireWorks). Promoted from a .cpp-local definition, layout unchanged (0x14).
struct cFireWork;
struct Vector;

struct cFireWorkManager {
    cFireWork *m_fireworks[4];   // +0x00..+0x0c
    int        m_running;        // +0x10

    cFireWorkManager();          // FUN_00475a50
    ~cFireWorkManager();         // FUN_00475a90
    void Initialise();           // 0x00475ab0
    // **THE NEXT THREE WERE ROTATED UNTIL 38j** -- 0x00475ad0 was called Update, 0x00475afd Render and
    // 0x00475b20 Shutdown. PS2 address order (Mgr::Initialise, Mgr::Shutdown, Mgr::Update, Mgr::Render)
    // and the vtable now agree 4/4: each of these dispatches to the SAME-NAMED cFireWork virtual.
    void Shutdown();             // 0x00475ad0 -> cFireWork::Shutdown, vtable[4] (`ff 50 10`)
    int  Update();               // 0x00475afd -> cFireWork::Update,   vtable[1] (`ff 50 04`)
    void Render();               // 0x00475b20 -> cFireWork::Render,   vtable[2] (`ff 50 08`)
    void SwitchFireWorks(int enable);   // FUN_00475b80
    void MakeFireWork(const Vector &pos, float scale);   // 0x00475b40 (PS2 MakeFireWork__16cFireWorkManagerFRC6Vectorf)
};

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
struct cClassRegistration;
extern cClassRegistration *pRegisterFireWork;   // 0x005475d0  (FireWorks.cpp)

// Compiler-emitted vtable: address claim only (reloc_target_check); no code reads it.
extern int cRegisterFireWork_vt;      // 0x00532ed4 -- slots NOT read

#endif // LR2_FIREWORKS_H
