// Control Generic.cpp — cController / cControlInterface (PC reconstruction). Byte-match target.
// PS2 oracle: Control Generic.cpp (LR2.MAP). Backend sp5/8966 /O2.
// See include/ControlGeneric.h for the PC cluster map + how the TU was located.

#include "FloatBits.h"
#include "ControlGeneric.h"
#include "Timing.h"
#include "MemorySystem.h"
#include "FileRecord.h"
#include "ControlData.h"
#include "NetworkControl.h"
#include "MathsConstants.h"
#include "InputDevice.h"   // cInputDevice

// cController(int deviceId)  (OG FUN_004b7b80, 0x004b7b80, 0x9c bytes; PS2 cController::cController(int))
// Init state, seed 14 default mappings {3,0,1,0,6,0}, then (for a real device) alloc the 64KB
// "Controller Data" capture buffer from the high heap.
cController::cController(int dev)
    : state(1), p4(0), p8(0), dataBuffer(0), mapCount(0), f168(0), mapMax(-1), deviceId(dev), isNull(dev == 0), f178(0), gamepad(-1), gamepadCount(0), steersToo(0), hasSteered(0), gamepadButtons()
{
    if (dev != 0)
        dataBuffer = (cControlData *)cMemorySystem::GetMemorySys()->GetMemoryHigh(0x10000, "Controller Data");
}

// GetMapping(unsigned int index)  (OG FUN_004b7e30, 0x004b7e30, 0xe bytes; PS2 cController::GetMapping)
// Return the address of mapping slot `index`. OG lowers &mappings[index] (mappings@0x18, 24B stride)
// to `this + (index*3+3)*8` == this + 0x18 + index*24.
cControllerMapper *cController::GetMapping(unsigned int index)
{
    return &mappings[index];
}

#include "ControlInterface.h"   // cControlInterface spine
#include "KeyScript.h"
// Device resolver singleton (pointer stored at 0x549e80); virtual slot 4 (vtable+0x10) resolves.
#include "InputManager.h"   // g_inputManager @0x00549e80 -- GetDevice (virtual slot 4)
#include "GameControl.h"

// GetRealDevice()  (OG FUN_004b7dd0, 0x004b7dd0, 0x5e bytes; PS2 cController::GetRealDevice 0x21cb10)
// Resolve mapping[0]'s device kind to a concrete device handle. f168 overrides; kind 1/2 read the
// device-info singleton, kind 3 delegates to the resolver's virtual, else 0.
cInputDevice *cController::GetRealDevice()
{
    const cControlLock lock(g_controlInterface);
    if (mapCount == 0) return 0;
    cControllerMapper *m = GetMapping(0);
    if (f168 != 0) return f168;
    if (gamepad >= 0 && steersToo) {        // port: it is the one that can shake
        if (cInputDevice *device = g_inputManager->GetDevice(gamepad, GAMEPAD))
            return device;
    }
    int kind = m->key;
    switch (kind) {
    case 1: return g_controlInterface->m_device1;
    case 2: return g_controlInterface->m_device2;
    case 3: return g_inputManager->GetDevice(m->b, 3);
    }
    return 0;
}

// ~cController()  (OG FUN_004b7c20, 0x004b7c20, 0x23 bytes; PS2 cController::~cController)
// Free the capture buffer (if any) via the memory system, then null it. Split GetMemorySys() so the
// object is evaluated before the dataBuffer arg is reloaded (matches the OG's post-call field reload).
cController::~cController()
{
    if (dataBuffer) {
        cMemorySystem *ms = cMemorySystem::GetMemorySys();
        ms->FreeMemory(dataBuffer);
    }
    dataBuffer = 0;
}

// cControlInterface::Shutdown()  (OG FUN_004b7d40, 0x004b7d40, 0x3d bytes; [inferred name])
// ShutdownThread (slot 1), then destroy + free every controller from the top down and null its slot.
// guard-on-(count-1) + counter-via-LEA reproduces `dec eax; js; lea p,[..+eax*4+0x2c]; lea n,[eax+1]`.
void cControlInterface::Shutdown()
{
    ShutdownThread();
    int i = count - 1;
    for (; i >= 0; i--) {
        delete controllers[i];   // ~cController + operator delete
        controllers[i] = 0;
    }
}


// cControlInterface::GetController(owner, mode, createFlag, deviceId)  (OG FUN_004b7f60, 0x004b7f60,
// 0xa3 bytes; PS2 0x21ccf0) - find the controller registered for (owner,mode); on miss, if createFlag
// and there's room (<12), allocate + construct one, tag it, and append.
cController *cControlInterface::GetController(void *owner, int mode, int createFlag, int deviceId)
{
    const cControlLock lock(this);
    int i = 0;
    if (count > 0) {
        cController **p = controllers;
        do {
            cController *c = *p;
            if (c->p4 == owner && c->p8 == mode) {
                return controllers[i];
            }
            ++i;
            ++p;
        } while (i < count);
    }
    if (createFlag == 0) {
        return 0;
    }
    if (i >= CONTROLLERS) {
        return controllers[0];
    }
    cController *nc = new cController(deviceId);
    controllers[count] = nc;
    controllers[count]->AssignObject(owner, mode, 0);
    cController *ret = controllers[count];
    ++count;
    return ret;
}

// cControlInterface::Restart(int arg)  (OG FUN_004b7c70, 0x004b7c70, 0xd0 bytes; PS2 0x21c9a0)
// Under the lock, reset the frame/timer accumulators, then re-arm
// every controller (device 0/1 by pause state), and on a full restart (arg==0) invalidate the
// last-used indices. 
// PAL 0x21c9a0 and PC 0x4b7c70 re-read the controller array after ResetBuffer.
// Do not retain a controller pointer across that call: it can invalidate the slot.
int cControlInterface::Restart(int arg)
{
    const cControlLock lock(this);
    field64 = 0;
    m_startTime.m_ticks = 0;
    m_startTime.m_sec = 0;
    m_startTime.m_usec = 0;
    field18 = 0;
    m_freshFrame = -1;
    for (int i = 0; i < count; ++i) {
        if (arg == 1 || controllers[i]->isNull == 1) {
            controllers[i]->deviceId = 0;
        } else {
            controllers[i]->deviceId = 1;
        }
        controllers[i]->ResetBuffer();
        controllers[i]->state = 1;
    }
    if (arg == 0) {
        field4 = -1;
        for (int i = 0; i < count; ++i) {
            controllers[i]->mapMax = -1;
        }
    }
    return 1;
}

// cController::ResetBuffer()  (PC 0x00479030, folded with the other empty functions). LR2.MAP has it without an address: on
// PS2 Restart 0x0021c9a0 expands it to nothing but reads the controller again.
void cController::ResetBuffer()
{
}

// sEdgeControlData::MergeControlData(const sEdgeControlData&)  (OG FUN_004b9370, 0x004b9370, 0x32 bytes;
// PS2 0x21f390) - OR the four control-state masks of `o` into this frame's masks.
void sEdgeControlData::MergeControlData(const sEdgeControlData &o)
{
    buttons |= o.buttons;
    buttonEdge |= o.buttonEdge;
    analog |= o.analog;
    analogEdge |= o.analogEdge;
}

// --- analog decode constants (float globals) ---
// g_half52f408 (0x0052f408, dead-zone high edge) -- PoolConstants.h

// sEdgeControlData::CalculateEdgeValues(raw)  (OG FUN_004b92b0, 0x004b92b0, 0xb8 bytes; PS2 0x21f260)
// Decode a raw input frame into masks and compute the rising edges vs the previous frame. buttons =
// big-endian 16-bit of raw[0..1]; analog X/Y are signed sticks scaled + dead-zoned into direction bits
// (1=left,2=right,4=up,8=down). Edge masks are (~prev & current).
// Statement order from the PS2 twin 0x21f260.
void sEdgeControlData::CalculateEdgeValues(cControlData &rawFrame)
{
    unsigned oldButtons = buttons;
    unsigned oldAnalog = analog;
    buttons = rawFrame.GetButtons();
    float x = rawFrame.GetAxis(0);
    float y = rawFrame.GetAxis(1);
    analog = 0;
    if (x < -0.5f)
        analog |= 1;
    else if (x > 0.5f)
        analog |= 2;
    if (y < -0.5f)
        analog |= 4;
    else if (y > 0.5f)
        analog |= 8;
    buttonEdge = ~oldButtons & buttons;
    analogEdge = ~oldAnalog & analog;
}

// cControlInterface::ReplayAllowed()  (OG FUN_004b9280, 0x004b9280, 0x21 bytes; PS2 0x21f210)
// Replay is allowed only while every registered controller is still live (state != 0). Note the OG
// scans all controllers with no early-out (a stuck 0 just latches the result).
int cControlInterface::ReplayAllowed()
{
    const cControlLock lock(this);
    int result = 1;
    for (int i = 0; i < count; i++) {
        if (controllers[i]->state == 0) {
            result = 0;
        }
    }
    return result;
}

// cControlInterface::Initialise(uint a, uint b)  (OG FUN_004b7c50, 0x004b7c50, 0x1c bytes; PS2 0x21c980)
// Store the two config words, clear field1c, then start the input thread (virtual slot 0).
void cControlInterface::Initialise(unsigned a, unsigned b)
{
    fieldC = b;
    field8 = a;
    field1c = 0;
    InitialiseThread();
}

// GetData(index)  (OG FUN_004b7e40, 0x004b7e40, 0x59 bytes; [inferred] - inlined on PS2)
// Return a pointer to the captured dword for `index` (14-bit wrap). Out of range (index past mapMax,
// unsigned) yields the shared static null datum instead.
char *cController::GetData(unsigned index)
{
    if (index > (unsigned)mapMax) {
        static cControlData nullData;
        return (char *)&nullData;
    }
    return (char *)&dataBuffer[index & 0x3fff];
}

// AssignObject(owner, mode, unused)  (OG 0x004b7d80, 0x11 bytes; LR2.MAP, unused on PS2)
// Stash the requesting object + mode on the controller (p4/p8). The 3rd arg is consumed (ret 0xc) but
// unused - GetController passes 0, the assign-controls path passes 1.
void cController::AssignObject(void *owner, int mode, int /*unused*/)
{
    p4 = owner;
    p8 = mode;
}

// GetLastUsedData()  (OG FUN_004b7eb0, 0x004b7eb0, 0x5c bytes; [inferred] - inlined on PS2)
// Return the most-recently-used captured datum: no buffer -> the inline sample; mapMax unset (-1) ->
// this function's own static null datum; otherwise the datum at mapMax via GetData.
char *cController::GetLastUsedData()
{
    if (dataBuffer == 0) {
        return (char *)&sample;
    }
    static cControlData nullData;
    if (mapMax == -1) {
        return (char *)&nullData;
    }
    return GetData((unsigned)mapMax);
}

// cController::AddNewData(cControlData&, unsigned, unsigned)  (OG 0x004b7f20, 0x3e bytes; LR2.MAP
// AddNewData__11cControllerFR12cControlDataUiUi, Control Generic.cpp -- renamed 16.12.2026 from the invented
// SetDataRange). Store the sample into the captured-data buffer for every frame in [lo,hi] (wrapped to 14
// bits). If the range ran past the 0x3fff wrap boundary, invalidate the controller (state=0).
void cController::AddNewData(cControlData &data, unsigned lo, unsigned hi)
{
    for (; lo <= hi; ++lo) {
        dataBuffer[lo & 0x3fff] = data;
    }
    if (hi >= 0x4000) {
        state = 0;
    }
}

// AddNewMapping(const cControllerMapper& m)  (OG FUN_004b7da0, 0x004b7da0, 0x25 bytes; PS2 0x21cac0)
// Append a mapping to slot `mapCount` (6-dword copy), then bump the count. OG computes the dest as
// this + (mapCount+1)*0x18 (== &mappings[mapCount]) and copies via an explicit 6-iteration dword loop.
void cController::AddNewMapping(const cControllerMapper &m)
{
    mappings[mapCount] = m;   // 24B struct copy -> MSVC esi/edi rep-movsd; dst = &mappings[mapCount]
    ++mapCount;
}

// cControlInterface::ReassignController(void*, void*, int, int)  (OG FUN_004b8010, 0x004b8010, 0x29
// bytes; PS2 0x21ce00) -- reroute a racer's controller: fetch (or create) the controller for `a` and
// hand it the new owner/mode ids.
//
// THE SEVEN PUSHES ARE TWO INTERLEAVED ARGUMENT LISTS, not one seven-argument call. VC6 pushes
// AssignObject' three arguments FIRST (1, d, b), then GetController's four (1, 0, c, a), calls
// GetController, and only then does `mov ecx,eax` and calls AssignObject -- which consumes the three
// arguments that were already sitting on the stack. Both callees are byte-verified rows of this TU
// (GetController 0x004b7f60, AssignObject 0x004b7d80), and `this` is never reloaded, so GetController is
// invoked on the incoming `this`.
void cControlInterface::ReassignController(void *a, void *b, int c, int d)
{
    const cControlLock lock(this);
    GetController(a, c, 0, 1)->AssignObject(b, d, 1);
}

// cControlInterface::AssignControls(cObject*, int, int, int)  (OG 0x004b8040, 0x1d1 bytes; PS2 0x0021ce50) -- make the
// controller for this owner and slot and, on request, give it default bindings: two axes and twelve buttons of the
// joypad when that joypad is present, else fixed keys.
void cControlInterface::AssignControls(void *owner, int mode, int deviceId, int useDefaults)
{
    const cControlLock lock(this);
    GetController(owner, mode, 1, deviceId)->f168 = 0;
    if (useDefaults != 0) {
        cControllerMapper buttons[12];
        cControllerMapper axes[2];
        int i;
        if (g_inputManager->GetDevice(mode, 3) != 0) {
            for (i = 0; i < 2; i++) {
                axes[i].type = 0;
                axes[i].a = i & 1;
                axes[i].key = 3;
                axes[i].b = mode;
                axes[i].c = 0;
                axes[i].d = i & 1;
            }
            for (i = 0; i < 12; i++) {
                buttons[i].type = 3;
                buttons[i].a = i;
                buttons[i].key = 3;
                buttons[i].b = mode;
                buttons[i].c = 6;
                buttons[i].d = i;
            }
        } else {
            // DirectInput key codes: Z X and ; ' . 1 2 3
            unsigned char axisKeys[2] = { 0x2c, 0x2d };
            unsigned char buttonKeys[12] = { 0x27, 0x28, 0x34, 2, 3, 4 };
            for (i = 0; i < 2; i++) {
                axes[i].type = (i & 1) ? 2 : 1;
                axes[i].a = 0;
                axes[i].key = 1;
                axes[i].b = 0;
                axes[i].c = 6;
                axes[i].d = axisKeys[i];
            }
            for (i = 0; i < 12; i++) {
                buttons[i].type = 3;
                buttons[i].a = i;
                buttons[i].key = 1;
                buttons[i].b = 0;
                buttons[i].c = 6;
                buttons[i].d = buttonKeys[i];
            }
        }
        for (i = 0; i < 2; i++)
            AddNewMapping(owner, mode, axes[i]);
        for (i = 0; i < 12; i++)
            AddNewMapping(owner, mode, buttons[i]);
    }
}

// cControlInterface::AddNewMapping(cObject*, int, const cControllerMapper&)  (OG 0x004b8220, 0x22 bytes;
// PS2 0x0021d0c0). Find-or-(no create) the owner's controller, then append the mapping to it. The
// mapping ref is pushed FIRST (outer-call argument), the same interleave as ReassignController.
void cControlInterface::AddNewMapping(void *owner, int mode, const cControllerMapper &m)
{
    const cControlLock lock(this);
    GetController(owner, mode, 0, 1)->AddNewMapping(m);
}

// ---------------------------------------------------------------------------------------------------
// MOVED HERE FROM src/random/Random.cpp AT t1264 -- the three WALL-CLOCK TIMING methods of the
// cControlInterface singleton @0x0054a330. LR2.MAP attests all three to Control Generic.cpp:
//
//   GetTime__17cControlInterfaceFR16cPhysicsTimeInfo          (func,global)  -> 0x004b8460
//   GetRealTimePhysicsFrame__17cControlInterfaceFRUiRUiRUi    (func,global)  -> 0x004b8520
//   GetRealTimeInputFrame__17cControlInterfaceFv              (func,global)  -> 0x004b8570
//
// and the ADDRESSES agree independently: all three sit inside this file's own rowed span
// 0x004b7b80..0x004b9370, with cControlInterface::PollInputDevices 0x004b85a0 immediately after them.
// include/ControlInterface.h has said so in prose since the 2026-07-30 alias collapse -- "its three
// timing methods 0x4b8460/0x4b8520/0x4b8570 sit inside this class's cluster ... still DEFINED there,
// against a local cRandSeedView, not here." The sixth tick in this run where the answer was already
// written beside the field that contradicted it.
//
// RENAMED 2026-12-05 onto the attested cControlInterface methods (was a cast-reached `cRandSeedView` with
// int* / three int* signatures); cPhysicsTimeInfo now lives in include/ControlInterface.h.

// cControlInterface::GetTime(cPhysicsTimeInfo&)  (OG 0x004b8460, 0xb3 bytes; thiscall, RET 4; PS2 0x0021d5f0) --
// read the clock singleton's raw sec/usec, compute the total tick count = usec*scale/1e6 + sec*scale
// (scale = field8), then EITHER (field64 == 1) report the frozen snapshot field74/78/80, OR compute the
// elapsed delta since the recorded start (m_startTime), normalising negative usec by borrowing whole
// seconds (+1e6).
void cControlInterface::GetTime(cPhysicsTimeInfo &info)
{
    const cControlLock lock(this);
    gpTimer()->GetTimeInMicroSeconds(&info.m_sec, &info.m_usec);
    info.m_ticks = (int)(info.m_sec * field8 + (unsigned)(info.m_usec * field8) / 1000000);
    if (field64 == 1) {
        info.m_elapsed = m_pausedTime.m_elapsed;
        info.m_elapsedTicks = m_pausedTime.m_elapsedTicks;
    } else {
        info.m_elapsed = info;
        info.m_elapsed -= m_startTime;
        info.m_elapsedTicks = info.m_ticks;
        info.m_elapsedTicks -= m_startTime.m_ticks;
    }
}

// cControlInterface::GetRealTimePhysicsFrame(uint&,uint&,uint&)  (OG 0x004b8520, 0x4b bytes; thiscall, RET 0xc;
// PS2 0x0021d720) -- read the clock into a fresh (zeroed) cPhysicsTimeInfo and hand back the elapsed
// seconds, microseconds and ticks.
void cControlInterface::GetRealTimePhysicsFrame(unsigned int &sec, unsigned int &usec, unsigned int &ticks)
{
    cPhysicsTimeInfo info;
    GetTime(info);
    sec = info.m_elapsed.m_sec;
    usec = info.m_elapsed.m_usec;
    ticks = (unsigned int)info.m_elapsedTicks;
}

// cControlInterface::GetRealTimeInputFrame()  (OG 0x004b8570, 0x2b bytes; PS2 0x0021d8d0) -- the current input
// frame: elapsed ticks / the input-frame divisor (fieldC) + 1 (unsigned divide). Random.cpp seeds its streams
// with it.
int cControlInterface::GetRealTimeInputFrame()
{
    if (KeyScript_Active())     // port: the frame of the physics step, whatever the time
        return (int)((unsigned int)field18 / fieldC);
    unsigned int sec, usec, ticks;
    GetRealTimePhysicsFrame(sec, usec, ticks);
    return (int)(ticks / fieldC + 1);
}

// cControlInterface::PollInputDevices(int)  (OG 0x004b85a0, 0x14e bytes; PS2 0x0021d940). Under the interface lock:
// when the real-time input frame has moved on (or nothing was captured yet) the frames since the last poll are new;
// on new frames or `force` refresh the two devices, poll the input system and decode every live controller, then
// append the new frames to each real controller's buffer. Returns whether there were new frames.
int cControlInterface::PollInputDevices(int force)
{
    const cControlLock lock(this);
    unsigned int frame = (unsigned int)GetRealTimeInputFrame();
    int newData = 0;
    unsigned int first = 0;
    unsigned int last = 0;
    int numFrames = 0;
    if (frame > (unsigned int)field4 || field4 == -1) {
        newData = 1;
        last = frame;
        if (field4 != -1)
            first = (unsigned int)(field4 + 1);
        numFrames = (int)(frame - first + 1);
    }
    field4 = (int)frame;
    int i;
    if (newData | force) {
        m_device1 = g_inputManager->GetDevice(0, 1);
        m_device2 = g_inputManager->GetDevice(0, 2);
        g_inputManager->Poll();
        for (i = 0; i < count; i++) {
            cController *c = controllers[i];
            if (c->f178 == 0) {
                c->sample.ClearData();
                PollInputDevice(c, (unsigned int)numFrames);
                if (m_menuTakesInputs != 0 && c->isNull == 0)       // port; isNull: a controller of the menus
                    c->sample.ClearData();
            }
        }
    }
    if (newData == 1) {
        for (i = 0; i < count; i++) {
            cController *c = controllers[i];
            if (c->deviceId == 1 && c->isNull == 0 && c->f178 == 0)
                c->AddNewData(c->sample, first, last);
        }
    }
    return newData;
}

// cControlInterface::SetPaused(int)  (OG 0x004b8f40, 0xeb bytes; PS2 0x0021eeb0). Pausing snapshots the clock
// into m_pausedTime (GetTime then reports that frozen elapsed time); un-pausing moves the recorded start
// (m_startTime) forward by the paused span, borrowing/carrying microseconds like GetTime.
void cControlInterface::SetPaused(int paused)
{
    const cControlLock lock(this);
    if (field64 != paused) {
        if (paused == 1) {
            GetTime(m_pausedTime);
        } else {
            cPhysicsTimeInfo now;
            GetTime(now);
            now -= m_pausedTime;
            m_startTime += now;
            now.m_ticks -= m_pausedTime.m_ticks;
            m_startTime.m_ticks += now.m_ticks;
        }
        field64 = paused;
    }
}
// Port: a pause moves the start of the ticks by whole ones, so each may be wrong by one. In a network race there can be hundreds, whenever the inputs of
// the others are late, and then the own ones would be taken from longer and longer ago. They are counted from the time that passed again.
void cControlInterface::AlignInputFrames()
{
    const cControlLock lock(this);
    cPhysicsTimeInfo now;
    GetTime(now);
    const int elapsed = (int)(now.m_elapsed.m_sec * field8 + now.m_elapsed.m_usec * field8 / 1000000);
    m_startTime.m_ticks += now.m_elapsedTicks - elapsed;
}

void cControlInterface::SetMenuTakesInputs(int takes)
{
    const cControlLock lock(this);
    m_menuTakesInputs = takes;
}

// The absolute value by clearing the sign bit, as in Menu.cpp and MenuBox.cpp. [inferred]
static inline float FloatAbs(float value)
{
    int magnitude = FloatBits(value) & 0x7fffffff;
    return BitsToFloat(magnitude);
}
// [inferred] The ramps below stop at a limit.
static inline float FloatMin(float a, float b) { return a < b ? a : b; }
static inline float FloatMax(float a, float b) { return a > b ? a : b; }

// [inferred] Press or release a button (0..7 in byte 1, 8..15 in byte 0) by how far it is down: the same two pairs of byte
// operations at every button case of PollInputDevice.
static inline void SetButtonValue(cControlData &sample, int button, float value)
{
    if (button <= 7) {
        if (value < 0.5f)
            sample.m_buttons[1] = (unsigned char)(sample.m_buttons[1] & ~(1 << button));
        else
            sample.m_buttons[1] |= 1 << button;
    } else {
        if (value < 0.5f)
            sample.m_buttons[0] = (unsigned char)(sample.m_buttons[0] & ~(1 << (button - 8)));
        else
            sample.m_buttons[0] |= 1 << (button - 8);
    }
}

void cController::AddGamepadButton(int action, int button, int axis)
{
    if (gamepadCount < (int)(sizeof(gamepadButtons) / sizeof(gamepadButtons[0])))
        gamepadButtons[gamepadCount++] = { action, button, axis };
}

// Port only: adds what is pressed on the gamepad to the frame that the mappings have made. A key that steers comes first.
static void PollGamepad(cController *controller, bool isKeySteering)
{
    cInputDevice *device = g_inputManager->GetDevice(controller->gamepad, GAMEPAD);
    if (device != 0) {
        for (int i = 0; i < controller->gamepadCount; i++) {
            const cController::sGamepadButton &button = controller->gamepadButtons[i];
            const float value = button.axis == 0 ? device->GetButtonValue(button.button) : device->GetAxisValue(button.button) * (button.axis == 2 ? -1.0f : 1.0f);
            if (value >= 0.5f)
                SetButtonValue(controller->sample, button.action, 1.0f);
        }
    }
    if (controller->steersToo && !isKeySteering) {
        const float steering = device != 0 ? device->GetAxisValue(0) : 0.0f;
        if (steering != 0.0f || controller->hasSteered)     // the stick is back at once, not step by step as a key
            controller->sample.SetAxis(0, steering);
        controller->hasSteered = steering != 0.0f;
    }
}

// cControlInterface::PollInputDevice(cController *, unsigned int)  (OG 0x004b86f0, 0x80d bytes and three jump tables;
// PS2 0x0021dc00) -- build the controller's frame from its mappings. A mapping names a device (key), what to read there
// (c is the way of reading, d the axis or button) and the target: type 0 an axis, 1 and 2 one direction of an axis, 3 and 4
// button number a. A digital input moves its axis by a step per frame up to the end, and with nothing pressed the axis goes
// back the way field28 says. Returns 0 for a network player's controller.
int cControlInterface::PollInputDevice(cController *controller, unsigned int frames)
{
    cControlData last = *(cControlData *)controller->GetLastUsedData();
    float step = (float)(int)frames * field20;
    float returnStep = (float)(int)frames * field24;
    if (controller->f178 != 0)
        return 0;

    int moved[2];   // 1: a mapping drives this axis, 2: it was pressed
    float values[2];
    unsigned int axis;
    for (axis = 0; axis < 2; axis++) {
        moved[axis] = 0;
        values[axis] = last.GetAxis((int)axis);
    }
    int immediate = controller->isNull || g_controlInterface->field64;

    for (unsigned int i = 0; i < (unsigned int)controller->mapCount; i++) {
        cControllerMapper *mapping = controller->GetMapping(i);
        cInputDevice *device;
        if (controller->f168 != 0) {
            device = controller->f168;
        } else {
            switch (mapping->key) {
            case 3:
                device = g_inputManager->GetDevice(mapping->b, 3);
                break;
            case 2:
                device = m_device2;
                break;
            case 1:
                device = m_device1;
                break;
            default:
                continue;
            }
        }
        if (device == 0)
            continue;

        switch (mapping->c) {
        case 3: {
            float value = device->GetAxisValue(mapping->d);
            switch (mapping->type) {
            case 3:
            case 4:
                SetButtonValue(controller->sample, mapping->a, value * 0.5f + 1.0f);
                break;
            case 0:
                controller->sample.SetAxis(mapping->a, value);
                break;
            }
            break;
        }
        case 4: {
            float value = device->GetAxisValue(mapping->d);
            if (value < 0.0f) {
                switch (mapping->type) {
                case 3:
                case 4:
                    SetButtonValue(controller->sample, mapping->a, value * -1.0f);
                    break;
                case 0:
                    controller->sample.SetAxis(mapping->a, value);
                    break;
                }
            } else if (mapping->type == 3 || mapping->type == 4) {
                SetButtonValue(controller->sample, mapping->a, 0.0f);      // port: retail leaves it pressed when the stick is back exactly in the middle
            }
            break;
        }
        case 5: {
            float value = device->GetAxisValue(mapping->d);
            if (value >= 0.0f) {
                switch (mapping->type) {
                case 3:
                case 4:
                    SetButtonValue(controller->sample, mapping->a, value);
                    break;
                case 0:
                    controller->sample.SetAxis(mapping->a, value);
                    break;
                }
            }
            break;
        }
        case 0: {
            float value = device->GetAxisValue(mapping->d);
            switch (mapping->type) {
            case 4:
                SetButtonValue(controller->sample, mapping->a, FloatAbs(value));
                break;
            case 3:
                SetButtonValue(controller->sample, mapping->a, FloatAbs(value) >= 0.5f ? 1.0f : 0.0f);
                break;
            case 0:
                moved[mapping->a] |= 1;
                if (value >= 0.5f) {
                    moved[mapping->a] |= 2;
                    if (immediate)
                        values[mapping->a] = 1.0f;
                    else
                        values[mapping->a] = FloatMin(step + values[mapping->a], 1.0f);
                } else if (value <= -0.5f) {
                    moved[mapping->a] |= 2;
                    if (immediate)
                        values[mapping->a] = -1.0f;
                    else
                        values[mapping->a] = FloatMax(values[mapping->a] - step, -1.0f);
                }
                break;
            }
            break;
        }
        case 1: {
            float value = device->GetAxisValue(mapping->d);
            switch (mapping->type) {
            case 3:
            case 4:
                if (value <= -0.5f)
                    SetButtonValue(controller->sample, mapping->a, -value);
                break;
            case 0:
                moved[mapping->a] |= 1;
                if (value <= -0.5f) {
                    moved[mapping->a] |= 2;
                    if (immediate)
                        values[mapping->a] = -1.0f;
                    else
                        values[mapping->a] = FloatMax(values[mapping->a] - step, -1.0f);
                }
                break;
            }
            break;
        }
        case 2: {
            float value = device->GetAxisValue(mapping->d);
            switch (mapping->type) {
            case 3:
            case 4:
                if (value >= 0.5f)
                    SetButtonValue(controller->sample, mapping->a, value);
                break;
            case 0:
                moved[mapping->a] |= 1;
                if (value >= 0.5f) {
                    moved[mapping->a] |= 2;
                    if (immediate)
                        values[mapping->a] = 1.0f;
                    else
                        values[mapping->a] = FloatMin(step + values[mapping->a], 1.0f);
                }
                break;
            }
            break;
        }
        case 6: {
            float value = device->GetButtonValue(mapping->d);
            switch (mapping->type) {
            case 1:
                moved[mapping->a] |= 1;
                if (value >= 0.5f) {
                    moved[mapping->a] |= 2;
                    if (immediate)
                        values[mapping->a] = -1.0f;
                    else
                        values[mapping->a] = FloatMax(values[mapping->a] - step, -1.0f);
                }
                break;
            case 2:
                moved[mapping->a] |= 1;
                if (value >= 0.5f) {
                    moved[mapping->a] |= 2;
                    if (immediate)
                        values[mapping->a] = 1.0f;
                    else
                        values[mapping->a] = FloatMin(step + values[mapping->a], 1.0f);
                }
                break;
            case 3:
            case 4:
                SetButtonValue(controller->sample, mapping->a, value);
                break;
            }
            break;
        }
        case 7: {
            float value = device->GetButtonValue(mapping->d);
            switch (mapping->type) {
            case 1:
                controller->sample.SetAxis(mapping->a, value * -1.0f);
                break;
            case 2:
                controller->sample.SetAxis(mapping->a, value);
                break;
            case 3:
            case 4:
                SetButtonValue(controller->sample, mapping->a, value);
                break;
            }
            break;
        }
        }
    }

    for (axis = 0; axis < 2; axis++) {
        if (moved[axis] == 1) {
            if (immediate) {
                values[axis] = 0.0f;
            } else {
                switch (field28) {
                case 2:
                    values[axis] *= 0.5f;
                    break;
                case 1:
                    if (values[axis] < 0.0f)
                        values[axis] = FloatMin(returnStep + values[axis], 0.0f);
                    else if (values[axis] > 0.0f)
                        values[axis] = FloatMax(values[axis] - returnStep, 0.0f);
                    break;
                }
            }
        }
        if (moved[axis] != 0)
            controller->sample.SetAxis((int)axis, values[axis]);
    }
    if (controller->gamepadCount != 0)
        PollGamepad(controller, (moved[0] & 2) != 0);
    if (controller->deviceId != 0) {
        int lastFrame = field4;
        controller->mapMax = lastFrame;
    }
    return 1;
}

// Port: after a wait the clock can be ahead of the steps. What is sent for a step is then the newest that is known, with every button that was pressed
// since. Before it is sent only: everybody has to use the same.
void cControlInterface::TakeNewestData(cController &controller, unsigned int frame)
{
    const unsigned int MOST = 8, newest = (unsigned int)field4;
    if (newest <= frame || newest > frame + MOST)
        return;
    cControlData data = controller.dataBuffer[newest & 0x3fff];
    for (unsigned int i = frame; i < newest; i++) {
        for (int j = 0; j < 2; j++)
            data.m_buttons[j] |= controller.dataBuffer[i & 0x3fff].m_buttons[j];
    }
    controller.dataBuffer[frame & 0x3fff] = data;
}

// Port: the inputs of a step were stored when the time of the step before had come, so they are up to one step old. Now that the step begins, they are read
// again. What was pressed shortly in the meantime counts too. false: the clock is further ahead, or it was done already.
bool cControlInterface::ReadAgain(unsigned int frame)
{
    const int newest = field4, wanted = (int)frame;
    if (m_freshFrame == wanted || newest < wanted || newest > wanted + 1)
        return false;
    m_freshFrame = wanted;
    m_device1 = g_inputManager->GetDevice(0, 1);
    m_device2 = g_inputManager->GetDevice(0, 2);
    g_inputManager->Poll();
    for (int i = 0; i < count; i++) {
        cController &controller = *controllers[i];
        if (controller.deviceId != 1 || controller.isNull != 0 || controller.f178 != 0)
            continue;
        const int last = controller.mapMax;
        if (last < wanted)
            continue;                       // it was only made after that
        controller.mapMax = wanted - 1;     // a key turns the wheel further from there
        controller.sample.ClearData();
        PollInputDevice(&controller, 1);
        if (m_menuTakesInputs != 0)
            controller.sample.ClearData();
        controller.mapMax = last;
        cControlData &stored = controller.dataBuffer[frame & 0x3fff];
        for (int j = 0; j < 2; j++)
            controller.sample.m_buttons[j] |= stored.m_buttons[j];
        stored = controller.sample;
    }
    return true;
}

// 0x004b8250, PAL 0x0021d140. The local replay path reads a captured cell
// directly. It does not poll a new device sample once the file has been loaded.
void cControlInterface::ReadController(void *obj, void *data, int mode, int force)
{
    static cControlData neutral;
    unsigned int frame = (unsigned int)field18 / fieldC;
    cController *controller = GetController(obj, mode, 0, 1);
    cControlData &out = *(cControlData *)data;
    out = neutral;
    if (gpNetworkManager->AreWeBroadcastingControlData())
        gpNetworkManager->BeginStep(frame);     // port: may change field1c
    if (controller != 0) {
        if (controller->f178 != 0 && frame >= (unsigned int)field1c &&      // port: retail does not wait for step 0
            gpNetworkManager->AreWeBroadcastingControlData() &&
            !gpNetworkManager->IsFrameAvailable(controller, frame - (unsigned int)field1c)) {
            gpNetworkManager->StopForData(controller, frame - (unsigned int)field1c);
        }
        const bool broadcast = gpNetworkManager->AreWeBroadcastingControlData() && controller->f178 == 0;
        cControlData ownData;
        bool send = false;
        {
            const cControlLock lock(this);
            if (field64 == 1 || controller->isNull == 1 || force == 1) {
                PollInputDevices(1);
                out = controller->sample;
            } else {
                if (controller->f178 == 0) {
                    while (frame > (unsigned int)field4 || field4 == -1) {
                        if (controller->deviceId != 1)
                            return;
                        PollInputDevices(0);
                    }
                }
                unsigned int wanted = frame;
                if (controller->deviceId == 1) {
                    send = broadcast;
                    // port. What was sent stays: everybody has to use the same.
                    if (controller->f178 == 0 && !(send && gpNetworkManager->HasSentInputs(frame)) && !ReadAgain(frame) && send && !KeyScript_Active() &&
                        m_freshFrame != (int)frame)
                        TakeNewestData(*controller, frame);
                    if (send)
                        ownData = *(const cControlData *)controller->GetData(frame);
                    wanted = frame - (unsigned int)field1c;
                }
                const bool isEmpty = controller->f178 != 0 && gpNetworkManager->AreWeBroadcastingControlData()
                    && gpNetworkManager->IsFrameEmpty(controller, wanted);      // port: the buffer still has what was there before
                if (isEmpty)
                    ;
                else if (controller->deviceId != 1 || frame >= (unsigned int)field1c)
                    out = *(const cControlData *)controller->GetData(wanted);
            }
        }
        if (controller->deviceId == 1 && frame >= (unsigned int)field1c && gpNetworkManager->AreWeBroadcastingControlData())
            gpNetworkManager->UsedInputs(controller, frame, frame - (unsigned int)field1c);
        if (send)       // port: after the lock is released; retail sends before it reads the delayed frame
            gpNetworkManager->BroadcastControlData(controller, ownData, frame);
    }
    if (field68 == 1) {
        float steer = (float)out.m_axis[0] * (1.0f / 127.0f) * -1.0f;
        if (steer < -1.0f)
            steer = -1.0f;
        if (steer > 1.0f)
            steer = 1.0f;
        out.m_axis[0] = (signed char)(int)(steer * 127.0f);
    }
}

// cControlInterface::StartRetry()  (OG 0x004b9030, 0x0d bytes)
void cControlInterface::StartRetry()
{
    GetTime(m_stopWatchStart);
}

// cControlInterface::GetRetryTime(unsigned int &, unsigned int &)  (OG 0x004b9040, 0x6c bytes) -- the time since
// StartRetry, borrowing whole seconds like GetTime.
void cControlInterface::GetRetryTime(unsigned int &sec, unsigned int &usec)
{
    gpTimer()->GetTimeInMicroSeconds(&m_stopWatchTime.m_sec, &m_stopWatchTime.m_usec);
    m_stopWatchTime -= m_stopWatchStart;
    sec = m_stopWatchTime.m_sec;
    usec = m_stopWatchTime.m_usec;
}

// The head of a file with recorded input. For every controller the number 1 and its samples follow, or the number 0. A sample is
// four single bytes.
struct sControlFileHead {
    enum { FILE_SIZE = 16, SIGNATURE = 0x12344321 };
    unsigned int signature;
    int          version;
    int          controllerCount;
    int          frameCount;
};
static_assert(sizeof(cControlData) == 4 && offsetof(cControlData, m_axis) == 2, "the samples are written as they are");

static void WriteFileInt(cFile &file, int value)
{
    unsigned char image[4];
    cFileWriter(image).Int(value);
    file.Write(image, sizeof(image));
}

// PC 0x004b90b0, LR2.MAP name. The PAL Control Generic.cpp cluster goes
// from SetPaused straight to ReplayAllowed, and its race finish has no save call.
void cControlInterface::SaveController(cObject *, const sFileName &name)
{
    const cControlLock lock(this);
    int opened;
    cFile file(name.name, kFileWrite, &opened);
    if (opened != 0) {
        sControlFileHead header;
        header.signature = sControlFileHead::SIGNATURE;
        header.version = 1;
        if (field4 == -1) {
            header.controllerCount = 0;
            header.frameCount = 0;
        } else {
            header.controllerCount = count;
            header.frameCount = field4 + 1;
        }
        unsigned char image[sControlFileHead::FILE_SIZE];
        cFileWriter   writer(image);
        writer.Int(header.signature);
        writer.Int(header.version);
        writer.Int(header.controllerCount);
        writer.Int(header.frameCount);
        file.Write(image, sizeof(image));
        for (int i = 0; i < count; ++i) {
            if (controllers[i]->state == 1 && controllers[i]->dataBuffer != 0) {
                WriteFileInt(file, 1);
                file.Write(controllers[i]->dataBuffer, 0x10000);
            } else {
                WriteFileInt(file, 0);
            }
        }
    }
}

// PC 0x004b9190. PAL's race phase 0 goes directly from replay-checker setup
// to the story/restart logic. Only the PC race manager reads ControlData.dat.
void cControlInterface::LoadController(cObject *, const sFileName &name)
{
    const cControlLock lock(this);
    int opened;
    cFile file(name.name, kFileRead, &opened);
    if (opened != 0) {
        cFileRecord<sControlFileHead::FILE_SIZE> record(file);
        sControlFileHead header;
        header.signature = record.Unsigned();
        header.version = record.Int();
        header.controllerCount = record.Int();
        header.frameCount = record.Int();
        if (header.signature == sControlFileHead::SIGNATURE && header.version == 1 &&
            header.controllerCount == count) {
            Restart(0);
            for (int i = 0; i < count; ++i) {
                if (ReadFileInt(file) == 1) {
                    controllers[i]->deviceId = 0;
                    file.Read(controllers[i]->dataBuffer, 0x10000, 1);
                }
            }
        }
        if (header.frameCount == 0) {
            field4 = -1;
            return;
        }
        field4 = header.frameCount - 1;
    }
}
