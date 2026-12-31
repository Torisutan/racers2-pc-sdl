#ifndef LR2_CONTROLINTERFACE_H
#define LR2_CONTROLINTERFACE_H
#include "ControlData.h"
#include "LayoutCheck.h"
#include "MostRacers.h"

// Control Generic.cpp — cControlInterface, the polymorphic input/controller manager singleton
// (@0x0054a330). PS2 oracle: cControlInterface (Control Interface.cpp ctor + Control Generic.cpp
// methods). PC method cluster 0x004b7c50-0x004b9280.
//
// SPINE HEADER: previously defined 4x — the full owner model (ControlGeneric.h, layout + vtable +
// methods, defined out-of-line in ControlGeneric.cpp) and three thin views (GameControl.h
// ReassignController, InitEngine.cpp Initialise, TimeController.cpp Restart). Unified here. Field
// layout + the 4 leading vtable slots are the owner's (a golden-backed reconstruction); attested
// pointer params are modelled `void*` exactly as the owner's GetController golden does.
struct cController;
struct cControllerMapper;
struct cInputDevice;

// cPhysicsTimeInfo -- the 6-word record GetTime fills (PS2-attested type name). Field names [inferred] from
// GetTime's stores: raw clock sec/usec, elapsed sec/usec since the recorded start, total ticks, elapsed ticks.
// Both platforms zero all six words in order before every GetTime call (PC 0x004b8520, PS2 0x0021d8d0),
// i.e. an inline zeroing default ctor.
// Whole seconds and microseconds. Name [inferred]: GetTime 0x004b8460 copies the pair as one object.
struct sPhysicsTime {
    unsigned int m_sec;    // +0x00
    unsigned int m_usec;   // +0x04  compared unsigned at 0x004b8fd1
    sPhysicsTime() : m_sec(0), m_usec(0) {}
    // Borrows whole seconds from m_sec while m_usec is negative. [inferred], always inlined
    sPhysicsTime &operator-=(const sPhysicsTime &other)
    {
        m_usec -= other.m_usec;
        while (m_usec & 0x80000000) {
            m_usec += 1000000;
            m_sec--;
        }
        m_sec -= other.m_sec;
        return *this;
    }
    // Carries whole seconds over. [inferred], in place in SetPaused 0x004b8fc2
    sPhysicsTime &operator+=(const sPhysicsTime &other)
    {
        m_usec += other.m_usec;
        while (m_usec >= 1000000) {
            m_usec -= 1000000;
            m_sec++;
        }
        m_sec += other.m_sec;
        return *this;
    }
};
struct cPhysicsTimeInfo : sPhysicsTime {
    cPhysicsTimeInfo() : m_ticks(0), m_elapsedTicks(0) {}
    sPhysicsTime m_elapsed;    // +0x08
    int m_ticks;               // +0x10
    int m_elapsedTicks;        // +0x14
};

struct cControlInterface {
    // vtable pointer occupies +0x00
    // The +0x08/+0x0c/+0x64/+0x74..+0x94 fields carry this object's WALL-CLOCK TIMING state. Learned from
    // src/random/Random.cpp, which reached 0x0054a330 under its own name and modelled these offsets as a
    // timer (roles below); collapsing that alias in 2026-07-30 confirmed the two are one object -- its
    // three timing methods 0x4b8460/0x4b8520/0x4b8570 sit inside this class's 0x4b7c50-0x4b9280 cluster.
    // Those methods are still DEFINED there, against a local cRandSeedView, not here.
    // Port: the input thread uses these members and the controllers too, so everybody holds the lock for them (cControlLock). In
    // retail field4, field18, field64 and cController::state are volatile instead, and most functions take no lock.
    int             field4;      // +0x04  last captured or loaded sample cell; -1 before the first poll
    unsigned        field8;      // +0x08  timing: tick scale (ticks per second)
    unsigned        fieldC;      // +0x0c  timing: seed divisor (Seed() = ticks / this / +1)
    int             count;       // +0x10
    int             field14;     // +0x14
    int             field18;     // +0x18  current physics tick for the reader
    int             field1c;     // +0x1c  input delay in cells for network reads
    float           field20;     // +0x20  frame scale: PollInputDevice reads it and the next one as floats
    float           field24;     // +0x24  frame scale
    int             field28;     // +0x28  axis mode
    static const int CONTROLLERS = 12 + MORE_RACERS;    // port: one for each racer, 3 for the menus and 1 for the mouse
    cController    *controllers[CONTROLLERS]; // +0x2c..0x5b
    // +0x5c/+0x60 [inferred names]: PollInputDevices 0x004b85a0 (PS2 0x21d940) stores g_inputManager->GetDevice(0, 1)
    // and GetDevice(0, 2) here each poll; PollInputDevice reads them as the key-1 / key-2 devices. Not controllers.
    cInputDevice   *m_device1;   // +0x5c
    cInputDevice   *m_device2;   // +0x60
    int             field64;     // +0x64  timing: 1 = report the frozen snapshot instead of live elapsed
    int             field68;     // +0x68  (Pause Mode stores 0 / the mirror flag)
    // +0x6c..+0x83 [inferred name]: the GetTime snapshot SetPaused(1) takes (PC 0x004b8f40 passes this+0x6c to
    // GetTime); GetTime reports its elapsed fields while field64 == 1, SetPaused(0) moves the start by the pause.
    cPhysicsTimeInfo m_pausedTime;
    cPhysicsTimeInfo m_startTime;        // +0x84  recorded start; GetTime subtracts its time and its ticks [inferred]
    cPhysicsTimeInfo m_stopWatchStart;   // +0x9c [inferred]
    cPhysicsTimeInfo m_stopWatchTime;    // +0xb4 [inferred]
    int              m_menuTakesInputs = 0;     // port: the menu of a network race is open, so the players of this computer do nothing
    int              m_freshFrame = -1;         // port: the last step that ReadAgain was called for
    int              m_readUpTo = -1;           // port: the last cell that ReadNow has looked at

    // Slot names are PS2-attested via the derived cPS2ControlInterface::__vt (0x0039a6b8); the base's own
    // table (0x0039a6d8) is all pure. Lock returns the token Unlock takes back.
    // Port: it waits, 0 means that there is no input thread. In retail 0 also means that another thread has the lock.
    virtual int  InitialiseThread() = 0;                    // vtable slot 0
    virtual void ShutdownThread() = 0;                      // vtable slot 1 (called before freeing controllers)
    virtual unsigned int LockControlInterface() = 0;        // vtable slot 2 [return type inferred]
    virtual void UnlockControlInterface(unsigned int lock) = 0; // vtable slot 3
    virtual ~cControlInterface() = default;

    // PS2 __ct__17cControlInterfacev 0x00202530; inlined into the start-up code of ControlInterface on PC.
    cControlInterface()
        : field4(-1), field8(0), fieldC(0), count(0), field14(0), field18(0), field20(0.1f), field24(0.1f), field28(2),
          field64(0), field68(0)
    {
        for (int i = 0; i < CONTROLLERS; i++)
            controllers[i] = 0;
    }

    void Initialise(unsigned a, unsigned b);  // FUN_004b7c50 (PS2 0x21c980)
    int  Restart(int arg);                     // FUN_004b7c70 (PS2 0x21c9a0)
    cController *GetController(void *owner, int mode, int createFlag, int deviceId); // FUN_004b7f60
    // ReassignController — reroute a racer's controller object. PS2-attested (cObject*,cObject*,int,int);
    // modelled void* like GetController. Declared-only (Assign/Unassign in GameControl.cpp call it).
    void ReassignController(void *a, void *b, int c, int d);   // FUN_004b8010 (PS2 0x21ce00)
    // cControlInterface::AddNewMapping(cObject*,int,const cControllerMapper&) -- PC 0x004b8220 (0x22 bytes),
    // PS2 0x0021d0c0. Appends the mapping to the owner's controller (GetController(owner,mode,0,1)).
    void AddNewMapping(void *owner, int mode, const cControllerMapper &m);
    // 0x004b8040 (PS2 0x0021ce50 AssignControls(cObject*,int,int,int)); `useDefaults` seeds the bindings. Parameter
    // names [inferred].
    void AssignControls(void *owner, int mode, int deviceId, int useDefaults);
    // cControlInterface::PollInputDevice(cController*,unsigned int) -- PS2-attested (LR2.MAP L14002
    // + the mangled name at L1679). NOT variadic. Decodes one controller's mapping table into
    // f10/f11/f12.  PC 0x004b86f0 (0x80d), PS2 0x0021dc00.
    int  PollInputDevice(cController *ctl, unsigned int frame);
    int  PollInputDevices(int force);                      // 0x004b85a0, PAL 0x0021d940
    // PC-only replay files. The race manager passes mode 0 and a file name by reference.
    void SaveController(struct cObject *object, const struct sFileName &name);  // 0x004b90b0 (LR2.MAP name)
    void LoadController(struct cObject *object, const struct sFileName &name);  // 0x004b9190 (LR2.MAP name)
    int  ReplayAllowed();                      // FUN_004b9280 (PS2 0x21f210)
    // ATTESTED and UNIQUE in LR2.MAP: cControlInterface::ReadController(cObject*,cControlData&,int,int)
    // (Control Generic.cpp). Two TUs invented cBGCtrlRead / cCtrlIfaceRead views for it, each CASTING
    // g_controlInterface -- so both were views of this very class (alias collapse 2026-07-30).
    void ReadController(void *obj, void *data, int a, int b);   // 0x004b8250  [PS2-attested]
    void Shutdown();                           // FUN_004b7d40 [inferred name]
    void SetPaused(int paused);                // 0x004b8f40 (PS2 SetPaused__17cControlInterfacei 0x0021eeb0)

    bool ReadAgain(unsigned int frame);        // port
    // Port, for a network race. The inputs of this controller now, with every button pressed since the last call. Also from another thread.
    cControlData ReadNow(const cController *controller);
    void FollowTime(unsigned int frame, unsigned int at);      // this step was to begin at this time, PlatformMilliseconds
    void SetMenuTakesInputs(int takes);        // port

    // The wall-clock timing trio, all PS2-attested (Control Generic.cpp; LR2.MAP):
    //   GetTime__17cControlInterfaceFR16cPhysicsTimeInfo        -> 0x004b8460
    //   GetRealTimePhysicsFrame__17cControlInterfaceFRUiRUiRUi  -> 0x004b8520
    //   GetRealTimeInputFrame__17cControlInterfaceFv            -> 0x004b8570 (Random.cpp seeds its streams with it)
    void GetTime(struct cPhysicsTimeInfo &info);
    void GetRealTimePhysicsFrame(unsigned int &sec, unsigned int &usec, unsigned int &ticks);
    int  GetRealTimeInputFrame();
    void StartRetry();                                       // 0x004b9030 (LR2.MAP name): notes the time in +0x9c
    void GetRetryTime(unsigned int &sec, unsigned int &usec);    // 0x004b9040 (LR2.MAP name): time since then
    int  GetInputDelay() { return field1c; }   // [inferred]
    unsigned int GetStepFrame() const { return (unsigned int)field18 / fieldC; }   // port: of the physics step, whatever the clock says
    void ChangeMapping(struct cObject *, int, int, const cControllerMapper &);  // LR2.MAP, unused; return type [inferred]
    void GetCompletelyRealTimePhysicsFrame(unsigned int &, unsigned int &, unsigned int &);  // LR2.MAP, unused; return type [inferred]
    void SetDigitalCharacteristics(int /*eAxisCentringType*/, float, float);  // LR2.MAP, unused; return type [inferred]
};

// Port: holds the lock of the control interface as long as it lives. May be nested. Not to be held during calls to the network.
class cControlLock {
public:
    explicit cControlLock(cControlInterface *controls) : m_controls(controls), m_lock(controls->LockControlInterface()) {}
    ~cControlLock() { m_controls->UnlockControlInterface(m_lock); }
    cControlLock(const cControlLock &) = delete;
    cControlLock &operator=(const cControlLock &) = delete;

private:
    cControlInterface *m_controls;
    unsigned int       m_lock;
};

// The control interface of this machine (PS2 vtable 0x0039a6b8). On PC a timer thread polls the input devices behind a lock.
struct cPS2ControlInterface : public cControlInterface {
    virtual int  InitialiseThread();                        // 0x004b9500
    virtual void ShutdownThread();                          // 0x004b9560
    virtual unsigned int LockControlInterface();            // 0x004b94c0
    virtual void UnlockControlInterface(unsigned int lock); // 0x004b94e0

    struct cPlatformTimer *m_pollEvent;    // +0xcc [inferred] the timer that polls
    int          fieldD0_D4[2];  // +0xd0  not touched by any known body
    struct cPlatformLock *m_pollMutex;    // +0xd8 [inferred] held while polling
    int          fieldDC;        // +0xdc  not touched by any known body
};
LR2_CHECK(sizeof(cPS2ControlInterface) == 0xe0 + MORE_RACERS * 4 + 3 * sizeof(int));   // the next object is 0x00679e28; port: and m_menuTakesInputs, m_freshFrame, m_readUpTo

extern cPS2ControlInterface ControlInterface;   // 0x00679d48 [inferred name]

// The singleton pointer (LR2.MAP: gpControlInterface, owner Control Interface.cpp; confirmed sibling). Declared
// ONCE here (rule 9). TODO: the source still spells it g_controlInterface -- the attested name is gpControlInterface.
extern cControlInterface *g_controlInterface;   // 0x0054a330



#endif // LR2_CONTROLINTERFACE_H
