// Load World.cpp — the full PS2 "Load World.cpp" translation unit (LR2.MAP). One .obj on BOTH platforms:
// the PS2 map interleaves all four classes in one contiguous .text block (0x26a0d0-0x26b210), and the PC
// exe mirrors it (0x49a610-0x49b8c0 contiguous). This file owns:
//   * cLayerManager / cRegisterLayerManager + cLegoWorld  (world + layer-mask objects)      -- below
//   * cApplication / cLegoRacer2Application                (the engine application singleton) -- second half
// Unified 2026-07-19 from the former src/app/Application.cpp (a prior-session split of the same TU; the
// cApplication local definition is the registered spine deferred_owner). Backend base. See include/LoadWorld.h.

#include <windows.h>        // WM_* (WindowProcessor), CreateDirectory (SaveConfigFile), DialogBoxParam
#include "LoadWorld.h"
#include "MemorySystem.h"   // cMemorySystem::GetMemorySys()->FreeMemory (teardown)
#include "Object.h"         // eObjType (spine) + cObject base ctor (0x4a2e20) for the cLegoWorld ctor
#include "FileName.h"       // sFileName value type (128B name buffer) — the ctor's source-name copy
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "MathsConstants.h"
#include "Camera.h"          // g_screenSize, the display settings

char *g_savedGamesDir = "Saved Games";   // 0x00549788
char *g_configFileName = "LR2.cfg";   // 0x0054978c

extern void *operator new(unsigned int size);                  // engine op-new wrapper (OG 0x004a4190)
inline void *operator new(unsigned int, void *p) { return p; } // placement new
void operator delete(void *p);

#include <string.h>
#pragma intrinsic(memset)
#include "Application.h"

// ==================================================================================================
// ===== cApplication / cLegoRacer2Application  (same Load World.cpp TU; was src/app/Application.cpp) =
// ==================================================================================================
//
// Entry chain: WinMainCRTStartup (0x51a33b) -> WinMain (0x4c3040) -> cApplication::GetApp() drives the
// window + main frame loop.  GetApp() constructs a *cLegoRacer2Application* singleton at 0x578648
// (guard byte @0x578774) and returns it as a base cApplication*.
//
// TWO vtables, resolved 2026-07-10 by comparing the PS2 __vt slot BODIES (not just slot order):
//   * 0x00534994 = cLegoRacer2Application::__vt (the derived game app; PS2 __vt @0x39b8a0)
//   * 0x00534a2c = cApplication::__vt          (the engine base;       PS2 __vt @0x39ba00)
// The derived vtable inherits the base's 38-slot order and OVERRIDES: LoadConfigFile(0), SaveConfigFile(1),
// ~dtor(2), GetVersionNumber(3), GetAppName(11), DrawOverdrawMap(13), WindowProcessor(14),
// PerformPre/PostEngineInit(17/18),
// memGetHeapSize(19), memGetMaxMallocs(20), GetMaxcObjects(25), GetPhysicsFPS(28), GetInputPhysicsTicks(29),
// IsNTSCBuild(31), RenderingOptions(36), RenderInBackground(37), plus the PC-only GetMainIconHandle(15) and
// SetGraphicsSettings(33).  Everything else is
// inherited from cApplication (e.g. GetvizMaxIndices/Vertices, MessageIsNotASpecialCase, GetSecondsPerFrame).
//
// ALL 38 SLOTS ARE NOW ORACLE-ATTESTED (2026-08-12b) by joining the PS2 __vt (2-dword zero header + 38
// slots) to the PC tables slot-for-slot; the full map lives in docs/ai/phaseb-class-recon-loop.md.
// Consequences recorded there: slot 36 is RenderingOptions (which NAMES 0x0049a800's dialog), and the
// derived bodies for the pure-stub slots are ICF-folded onto SHARED hubs (0x004038d0 `ret`,
// 0x004038e0 `ret 8`, 0x00403910 `xor eax,eax; ret`, 0x00403920 / 0x00486a70 `mov eax,1; ret`) --
// those hubs are NOT this class's functions and must never be defined here as such.
//
// cApplication is the real polymorphic base from include/Application.h (unified 2026-12-11). The derived
// ctor's order -- four field stores, THEN the derived vptr, then LoadConfigFile() -- is just the inlined
// base ctor's member inits followed by the derived vptr install (the base vptr store is dead and dropped).
// GetApp's function-local static gets its atexit(dtor) registration from the virtual ~cApplication.
// cLegoRacer2Application -- the concrete PC game application (vtable 0x534994). Overrides the base getters
// with game-specific values (30 Hz physics, 25 MiB heap, "LEGO Racers 2", etc.). Overrides whose PC bodies
// are the shared ICF stub hubs are written inline (their slot target is the fold, not a row of this TU).
struct cLegoRacer2Application : cApplication {
    cLegoRacer2Application();                                 // FUN_0049a610 (PS2 inlined into GetApp)
    void         LoadConfigFile();                            // FUN_0049b5d0 slot 0 (ctor callee)
    void         SaveConfigFile();                            // FUN_0049b780 slot 1 -- write the config record
    float        GetVersionNumber() const;                    // FUN_0049adb0 slot 3
    const char  *GetAppName() const;                          // FUN_0049a7d0 slot 11
    int          DrawOverdrawMap() const;                     // FUN_0049a6a0 slot 13
    int          WindowProcessor(unsigned int, unsigned int, unsigned int, unsigned int) const;  // FUN_00493550 slot 14 -- PC-only
    int          GetMainIconHandle() const;                   // FUN_0049a7f0 slot 15 -- PC-only override
    void         PerformPreEngineInit() const {}              // slot 17 -> 0x00479030 (bare-ret fold)
    void         PerformPostEngineInit() const {}             // slot 18 -> 0x00479030 (bare-ret fold)
    unsigned int memGetHeapSize() const;                      // FUN_0049a7e0 slot 19 -- 25 MiB (PS2: 31)
    unsigned int memGetMaxMallocs() const;                    // FUN_0049a7b0 slot 20
    int          GetMaxcObjects() const;                      // FUN_0049a7c0 slot 25
    int          GetPhysicsFPS() const;                       // FUN_0049a690 slot 28 -- 30 Hz
    int          GetInputPhysicsTicks() const { return 1; }   // slot 29 -> 0x00403920 (mov eax,1 fold)
    int          IsNTSCBuild() const { return 1; }            // slot 31 -> 0x00486a70 (multi-class mov eax,1 hub)
    void         SetGraphicsSettings(const sAppGraphicsSettings &s, int apply);  // FUN_0049b5a0 slot 33 -- PC-only
    void         RenderingOptions();                          // FUN_0049a800 slot 36 -- the options dialog
    int          RenderInBackground() { return 0; }           // slot 37 -> 0x00403910 (xor eax,eax fold)
};
#include "NetworkControl.h"   // cNetworkControl (m_serverState/m_clientState/m_unk2a84, m_chat.m_keyboard = cKeyboardBuffer @+0xdc0; WriteChar 0x00494f40)
#include <string.h>   // strcat -> inlined by /O2 /Oi to the OG's scasb+rep-movs append form
#include "File.h"
#include "GameControl.h"   // cGameManager + gTheGameManager @0x005543f8 (object, not pointer)

// ===== cLegoRacer2Application::LoadConfigFile ======================================================
// File subsystem — cFile / cFileCat (+ SetFlags) / sFileName / sDirectoryName from the spine header.
// Unified 2026-07-19 (was local thin cFile/cFileCat copies); cFile now carries the real ~cFile (0x4a22d0)
// this TU's config loader relies on for scope-exit teardown, so File.h is a drop-in for the local models.
// User-profile path builder, a global object @0x5543f8 whose BuildPath writes
// "<My Documents>\Games\LEGO Racers 2" into `out` and ignores `this`. FUN_0040a7d0.
// cFile is the spine type from File.h (above). FileExists is a free helper (not in File.h).
int FileExists(const char *name);            // FUN_004a2300 (DONE)

// File-scope char* globals: "Saved Games" sub-dir + the config file name. Dereferenced (compile to
// `mov edi,[imm32]`), unlike the inline separator literal `mov edi,imm32`.

// The 16-byte on-disk config record. Name and constructor [inferred].
struct sConfigRecord {
    int                  magic;   // 0xc0f1c0f1
    sAppGraphicsSettings settings;

    sConfigRecord() : settings(0x280, 0x1e0, 0x20) {}
};

#include <stdio.h>          // sprintf
#include <string.h>
#include "FMemcpy.h"
#include "InitCObject.h"    // cObjectControl, the control word of a world file record
#include "Renderer.h"       // gpRenderer -- the detail level
#pragma intrinsic(strcmp, memcpy)
#include "WindowsInfo.h"

// cApplication::~cApplication() [scalar deleting destructor]  (??_G, OG 0x0049a6b0, 0x20 bytes) --
// slot 2 of the base vtable 0x00534a2c. Anchored by the SELF-VERIFYING vtable test: the vtable this
// function installs contains six already-rowed cApplication:: methods (0x49a640, 0x49a650, 0x49a6d0,
// 0x49a6e0, 0x49a6f0, 0x49a700) and no cLegoRacer2Application ones, so 0x00534a2c is cApplication's.
//
// COMPILER-GENERATED since 2026-12-11: the inline empty virtual ~cApplication() in Application.h makes VC6
// emit ??_GcApplication@@UAEPAXI@Z here (vptr restore + conditional delete; no call to a separate dtor).
// cLegoRacer2Application's implicit ??_G is byte-identical and ICF-folds onto it (derived slot 2 ==
// 0x0049a6b0), and the atexit thunk 0x0049a7a0 is the same inlined dtor chain.

// --- cLegoRacer2Application::RenderingOptions (slot 36; PS2 cApplication::RenderingOptions 0x26b1e0) ----
// The PC override opens the rendering-options dialog (resource 0x66, procedure 0x0049a820 below). Slot 36 of
// the derived vtable 0x00534994 is this body (phaseb slot join); the base slot is the bare-ret hub.
// The check boxes of the rendering options dialog. Names [inferred].
enum {
    IDC_DITHERING = 1000,
    IDC_ANTIALIASING = 1001,
    IDC_WRITEONLYVBS = 1002,
    IDC_LARGEVBS = 1003,
    IDC_HARDWARETL = 1004,
    IDC_NVIDIA = 1005,
    IDC_VSYNC = 1006,
    IDC_TRIPLEBUFFER = 1007
};
static int CheckStates[2] = { BST_UNCHECKED, BST_CHECKED };   // 0x00549780

// cLegoRacer2Application::WindowProcessor(uint,uint,uint,uint) const  (OG FUN_00493550, slot 14, 0x51 bytes)
// -- the PC-only derived override of the base stub at 0x0049a6e0 (which just `return 1`). It exists to feed
// typed characters into the in-game keyboard buffer, so the name-entry / network chat fields receive text.
//
// ANCHORED by the PS2/PC vtable join (tick 2026-08-12b): derived slot 14. TWO independent confirmations
// beyond the slot itself: (1) `references_to 0x00493550` returns EXACTLY ONE referent, 0x005349cc, which is
// precisely 0x00534994 + 14*4 -- so this body belongs to cLegoRacer2Application alone and is not a shared
// fold; and (2) the OG ends `ret 0x10` = four stack args, matching the oracle signature
// WindowProcessor(unsigned int,unsigned int,unsigned int,unsigned int) const argument-for-argument.
//
// The two dead-looking range tests (`< 7` and `<= 8`) are VC6's binary-search lowering of a SWITCH over
// {WM_SETFOCUS, WM_KILLFOCUS, WM_CHAR}; both branch to the shared `mov eax,1` tail. Measured 2026-12-05:
// the focus cases must carry their own `return 1;` -- with a bare `break` VC6 folds them into the default
// and drops both range tests (20 insns vs OG 25). Written as the switch, byte-identical on sp5 and base.
// `this` is never touched -- correct for a const method that only reads a global.
int cLegoRacer2Application::WindowProcessor(unsigned int hWnd, unsigned int uMsg,
                                            unsigned int wParam, unsigned int lParam) const
{
    switch (uMsg) {
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        return 1;
    case WM_CHAR:
        if (gTheGameManager.m_networkControl != 0 &&
            (gTheGameManager.m_networkControl->m_serverState == 2 || gTheGameManager.m_networkControl->m_clientState == 4) &&
            gTheGameManager.m_networkControl->m_unk2a84 != 0) {
            gTheGameManager.m_networkControl->m_chat.m_keyboard.WriteChar((unsigned short)wParam);
            return 0;
        }
        break;
    }
    return 1;
}

// ===== cLegoRacer2Application (derived) ============================================================

// cLegoRacer2Application::cLegoRacer2Application()  (OG FUN_0049a610, 0x2e bytes)
// Seed the default 640x480x32 display config, install the vtable, then load the config file.
cLegoRacer2Application::cLegoRacer2Application()
{
    LoadConfigFile();
}

// The menu/session state object the WM_CHAR path consults, already named in src/menu/Menu.cpp.
// g_menuStateObj: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

// cKeyboardBuffer as slot 14 uses it: a DIRECT (non-virtual) thiscall on the buffer embedded at
// g_menuStateObj+0xdc0. Reconstructed and byte-matched elsewhere as cKeyboardBuffer::WriteChar(unsigned
// short) in src/network/NetworkHelper.cpp (0x00494f40, DONE) -- per-TU view here, declared-only.
// ===== cApplication (base) =========================================================================

// cApplication::MessageIsNotASpecialCase(void*) const  (OG FUN_0049a640, slot 8) -- always true.
int cApplication::MessageIsNotASpecialCase(void *msg) const { return 1; }

// cApplication::GetvizMaxIndices() const  (OG FUN_0049a650, slot 23) -- viz index-buffer cap.
unsigned int cApplication::GetvizMaxIndices() const { return 0xffff; }

// cApplication::GetvizMaxVertices() const  (OG FUN_0049a660, slot 24) -- viz vertex-buffer cap.
unsigned int cApplication::GetvizMaxVertices() const { return 0x8000; }

// cApplication::GetSecondsPerFrame() const  (OG FUN_0049a670, slot 30) -- 1.0 / physics FPS.
// GetPhysicsFPS is called virtually (slot 28) on the live singleton -> the derived override (30 Hz), so
// 1/30 s.  The int result is bounced through a stack temp (the PUSH/POP ECX) for the FILD, then
// reverse-divided into 1.0 (FDIVR @0x52f2d0 == 1.0f).
float cApplication::GetSecondsPerFrame() const
{
    return 1.0f / (float)GetApp()->GetPhysicsFPS();
}

// cLegoRacer2Application::GetPhysicsFPS() const  (OG FUN_0049a690, slot 28) -- fixed physics rate (30 Hz).
int cLegoRacer2Application::GetPhysicsFPS() const { return 0x1e; }

// cLegoRacer2Application::DrawOverdrawMap() const  (OG FUN_0049a6a0, slot 13) -- returns the m_drawOverdrawMap flag.
int cLegoRacer2Application::DrawOverdrawMap() const { return m_drawOverdrawMap; }

// --- cApplication base defaults (shadowed by cLegoRacer2Application overrides) --------------------

// cApplication::GetAppName() const  (OG FUN_0049a6d0, slot 11) -- the engine's internal base app name.
const char *cApplication::GetAppName() const { return "NextGen Game"; }

// cApplication::WindowProcessor(uint,uint,uint,uint) const  (OG FUN_0049a6e0, slot 14) -- base stub.
int cApplication::WindowProcessor(unsigned int, unsigned int, unsigned int, unsigned int) const { return 1; }

// cApplication::memGetHeapSize() const  (OG FUN_0049a6f0, slot 19) -- base heap size.
unsigned int cApplication::memGetHeapSize() const { return 0x1c00000; }

// cApplication::memGetMaxMallocs() const  (OG FUN_0049a700, slot 20) -- base allocator handle cap.
unsigned int cApplication::memGetMaxMallocs() const { return 0x2000; }

// cApplication::GetMaxcObjects() const  (OG FUN_0049a710, slot 25) -- base object-list capacity.
int cApplication::GetMaxcObjects() const { return 0x400; }

// cApplication::GetPhysicsFPS() const  (OG FUN_0049a720, slot 28) -- base physics rate (60 Hz).
int cApplication::GetPhysicsFPS() const { return 0x3c; }

// cApplication::GetInputPhysicsTicks() const  (OG FUN_0049a730, slot 29) -- base input tick rate.
int cApplication::GetInputPhysicsTicks() const { return 2; }

void cApplication::SetGraphicsSettings(const sAppGraphicsSettings &s, int apply)
{
    m_graphicsSettings = s;
}

// cApplication::GetApp()  (OG FUN_0049a760, 0x33 bytes)
// The application singleton: first call constructs the global cLegoRacer2Application instance and registers
// its teardown.  MSVC lowers the function-static to a guard-byte check + ctor call + atexit(dtor thunk).
cApplication *cApplication::GetApp()
{
    static cLegoRacer2Application app;
    return &app;
}

// cLegoRacer2Application::memGetMaxMallocs() const  (OG FUN_0049a7b0, slot 20) -- allocator handle cap.
unsigned int cLegoRacer2Application::memGetMaxMallocs() const { return 0x6d60; }

// cLegoRacer2Application::GetMaxcObjects() const  (OG FUN_0049a7c0, slot 25) -- master object-list capacity.
int cLegoRacer2Application::GetMaxcObjects() const { return 0x5dc; }

// cLegoRacer2Application::GetAppName() const  (OG FUN_0049a7d0, 0x06 bytes) -- the window/app title.
const char *cLegoRacer2Application::GetAppName() const { return "LEGO Racers 2"; }

// cLegoRacer2Application::memGetHeapSize() const  (OG FUN_0049a7e0, slot 19) -- game heap size (25 MiB).
unsigned int cLegoRacer2Application::memGetHeapSize() const { return 0x1900000; }

// The dialog procedure of RenderingOptions  (OG 0x0049a820, 0x572 bytes; PC only, name [inferred]) -- the settings are
// read from the registry when the dialog opens and written back on OK.
static BOOL CALLBACK RenderingOptionsProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    HKEY  key;
    DWORD disposition;
    DWORD size;
    DWORD value;

    switch (message) {
    case WM_INITDIALOG:
        RegCreateKeyEx(HKEY_LOCAL_MACHINE, "Software\\Attention To Detail\\Rendering Options", 0, "", 0,
                       KEY_ALL_ACCESS, 0, &key, &disposition);
        size = sizeof(value);
        if (RegQueryValueEx(key, "Dithering", 0, 0, (BYTE *)&value, &size) == ERROR_SUCCESS)
            g_screenSize->ditherEnable = value;
        if (RegQueryValueEx(key, "AntiAliasing", 0, 0, (BYTE *)&value, &size) == ERROR_SUCCESS)
            g_screenSize->antiAliasing = value;
        if (RegQueryValueEx(key, "WriteOnlyVBs", 0, 0, (BYTE *)&value, &size) == ERROR_SUCCESS)
            g_screenSize->writeOnlyVBs = value;
        if (RegQueryValueEx(key, "LargeVBs", 0, 0, (BYTE *)&value, &size) == ERROR_SUCCESS)
            g_screenSize->largeVertexStorage = value;
        if (RegQueryValueEx(key, "HardwareTransformAndLighting", 0, 0, (BYTE *)&value, &size) == ERROR_SUCCESS)
            g_screenSize->hardwareTransformAndLighting = value;
        if (RegQueryValueEx(key, "NVidia", 0, 0, (BYTE *)&value, &size) == ERROR_SUCCESS)
            g_screenSize->nVidia = value;
        if (RegQueryValueEx(key, "VSync", 0, 0, (BYTE *)&value, &size) == ERROR_SUCCESS)
            g_screenSize->vSync = value;
        if (RegQueryValueEx(key, "TripleBuffer", 0, 0, (BYTE *)&value, &size) == ERROR_SUCCESS)
            g_screenSize->tripleBuffer = value;
        SendDlgItemMessage(window, IDC_DITHERING, BM_SETCHECK, CheckStates[g_screenSize->ditherEnable], 0);
        SendDlgItemMessage(window, IDC_ANTIALIASING, BM_SETCHECK, CheckStates[g_screenSize->antiAliasing], 0);
        SendDlgItemMessage(window, IDC_WRITEONLYVBS, BM_SETCHECK, CheckStates[g_screenSize->writeOnlyVBs], 0);
        SendDlgItemMessage(window, IDC_LARGEVBS, BM_SETCHECK, CheckStates[g_screenSize->largeVertexStorage], 0);
        SendDlgItemMessage(window, IDC_HARDWARETL, BM_SETCHECK, CheckStates[g_screenSize->hardwareTransformAndLighting], 0);
        SendDlgItemMessage(window, IDC_NVIDIA, BM_SETCHECK, CheckStates[g_screenSize->nVidia], 0);
        SendDlgItemMessage(window, IDC_VSYNC, BM_SETCHECK, CheckStates[g_screenSize->vSync], 0);
        SendDlgItemMessage(window, IDC_TRIPLEBUFFER, BM_SETCHECK, CheckStates[g_screenSize->tripleBuffer], 0);
        RegCloseKey(key);
        break;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK) {
            RegCreateKeyEx(HKEY_LOCAL_MACHINE, "Software\\Attention To Detail\\Rendering Options", 0, "", 0,
                           KEY_ALL_ACCESS, 0, &key, &disposition);
            g_screenSize->ditherEnable = SendDlgItemMessage(window, IDC_DITHERING, BM_GETCHECK, 0, 0) == BST_CHECKED;
            g_screenSize->antiAliasing = SendDlgItemMessage(window, IDC_ANTIALIASING, BM_GETCHECK, 0, 0) == BST_CHECKED;
            g_screenSize->writeOnlyVBs = SendDlgItemMessage(window, IDC_WRITEONLYVBS, BM_GETCHECK, 0, 0) == BST_CHECKED;
            g_screenSize->largeVertexStorage = SendDlgItemMessage(window, IDC_LARGEVBS, BM_GETCHECK, 0, 0) == BST_CHECKED;
            g_screenSize->hardwareTransformAndLighting = SendDlgItemMessage(window, IDC_HARDWARETL, BM_GETCHECK, 0, 0) == BST_CHECKED;
            g_screenSize->nVidia = SendDlgItemMessage(window, IDC_NVIDIA, BM_GETCHECK, 0, 0) == BST_CHECKED;
            g_screenSize->vSync = SendDlgItemMessage(window, IDC_VSYNC, BM_GETCHECK, 0, 0) == BST_CHECKED;
            g_screenSize->tripleBuffer = SendDlgItemMessage(window, IDC_TRIPLEBUFFER, BM_GETCHECK, 0, 0) == BST_CHECKED;
            value = g_screenSize->ditherEnable;
            RegSetValueEx(key, "Dithering", 0, REG_DWORD, (BYTE *)&value, sizeof(value));
            value = g_screenSize->antiAliasing;
            RegSetValueEx(key, "AntiAliasing", 0, REG_DWORD, (BYTE *)&value, sizeof(value));
            value = g_screenSize->writeOnlyVBs;
            RegSetValueEx(key, "WriteOnlyVBs", 0, REG_DWORD, (BYTE *)&value, sizeof(value));
            value = g_screenSize->largeVertexStorage;
            RegSetValueEx(key, "LargeVBs", 0, REG_DWORD, (BYTE *)&value, sizeof(value));
            value = g_screenSize->hardwareTransformAndLighting;
            RegSetValueEx(key, "HardwareTransformAndLighting", 0, REG_DWORD, (BYTE *)&value, sizeof(value));
            value = g_screenSize->nVidia;
            RegSetValueEx(key, "NVidia", 0, REG_DWORD, (BYTE *)&value, sizeof(value));
            value = g_screenSize->vSync;
            RegSetValueEx(key, "VSync", 0, REG_DWORD, (BYTE *)&value, sizeof(value));
            value = g_screenSize->tripleBuffer;
            RegSetValueEx(key, "TripleBuffer", 0, REG_DWORD, (BYTE *)&value, sizeof(value));
            RegCloseKey(key);
            EndDialog(window, IDOK);
            return TRUE;
        }
        if (LOWORD(wParam) == IDCANCEL) {
            EndDialog(window, IDCANCEL);
            return TRUE;
        }
        break;

    default:
        return FALSE;
    }
    return TRUE;
}

// DialogBoxParam from <windows.h> (dllimport -> `call dword ptr [__imp__DialogBoxParamA]`, ff 15, as the OG).
void cLegoRacer2Application::RenderingOptions()
{
    DialogBoxParam(gWindowsInfo.instance, MAKEINTRESOURCE(0x66), NULL, RenderingOptionsProc, 0);
}

// cFile::UserFunc_GetFileSysMode()  (OG 0x0049ada0, 6 bytes; PS2 0x0026A280) -- the title's answer to
// the engine's "which file-system mode?" question. Anchored by THREE agreeing signals: (1) all four
// callers are file-system code (cFileCat::cFileCat, cCompressedArchive::cCompressedArchive,
// WriteErrorMessage, plus one unrowed site); (2) the oracle files it under Load World.cpp and the PC
// address sits inside the Load World cluster; (3) PS2 order 0x26a280 -> 0x26a2d0 matches PC order
// 0x0049ada0 -> 0x0049adc0 -- it is immediately before TimeBar_UserFunc_SetParams on BOTH platforms.
// Not a virtual: it appears in neither the base (0x00534a2c) nor the derived (0x00534994) app vtable.
int cFile::UserFunc_GetFileSysMode()
{
    return 3;
}

// cLegoRacer2Application::GetVersionNumber() const  (OG FUN_0049adb0, slot 3) -- version 0.901 as a float
// (const @0x534ac4 == 0x3f66a7f0; verified 0.901f packs to f0a7663f so the .rdata const pool byte-matches).
float cLegoRacer2Application::GetVersionNumber() const { return 0.901f; }

// cLegoRacer2Application::GetMainIconHandle() const  (OG FUN_0049a7f0, slot 15) -- main-window icon id.
// PC-only override (PS2 inherits cApplication::GetMainIconHandle).
int cLegoRacer2Application::GetMainIconHandle() const { return 0x65; }

// TimeBar_UserFunc_SetParams(float&,int&,sFileName&)  (OG 0x0049adc0, 0x43 bytes; PS2 0x0026A2D0) --
// the user-supplied parameter hook the time-bar system calls to fetch its display settings: a scale,
// a mode flag, and the font texture to draw with. __cdecl (plain function, not a method): the OG ends
// on a bare `c3` and the three out-params sit at [esp+4]/[esp+8]/[esp+0xc].
//
// The float store is `mov dword ptr [ecx],0x42855555` -- an INTEGER immediate move, not an x87 store,
// because the value is a compile-time constant. 0x42855555 is exactly 66.666664f.
void TimeBar_UserFunc_SetParams(float &scale, int &flag, sFileName &font)
{
    flag = 0;
    scale = 66.666664f;
    font = sFileName("game data\\fonts\\print_font.tga");
}

// cLegoWorld::cLegoWorld(sFileName&)  (OG 0x0049ae10, 0x6e bytes; PS2 __ct__10cLegoWorldFR9sFileName
// 0x26a340) — construct the world object: cObject base ctor with eObjType(1) (=> id 0x100), copy the
// 0x80-byte source-file name to +0x58, install the cWorld intermediate vtable, zero the layer bookkeeping
// (+0xdc/+0x32e0/+0x32e4/+0x32f0), default-construct the 10-entry layer-name String24 array (+0x32f4,
// stride 0x24 = sLayerInfo), then install the final cLegoWorld vtable. Correlated to PS2 (identical body).
// **BYTE-IDENTICAL 2026-08-14 (tick 21a) -- AND IT ALREADY WAS BEFORE THIS TICK TOUCHED ANYTHING.** The
// floor note here read: "REIMPLEMENTED reg-alloc FLOOR: 87.7% skeleton / 88.9% control-flow ... SOLE
// residual = the eObjType-by-value construction: the OG builds the eObjType temp IN-PLACE in the outgoing
// arg slot whereas VC6 gives it a named frame slot and copies it out -- a copy-elision the toolchain won't
// perform ... the register cascade drags reg-normalized to ~33%. Not source-controllable. No golden."
// **Every part of that is dead.** The declared-only eObjType copy ctor added in tick 20d makes MSVC build
// the temp in place, which is exactly the construction the note called impossible. Measured cold this tick:
// **37 vs 37 instructions, skeleton / reg-norm / control-flow all 100.0%, PASS.** The source was not
// changed; only the golden was blessed. A spine change nine ticks earlier had silently closed this and
// nobody re-measured.
cLegoWorld::cLegoWorld(sFileName &name)
    : cWorld(name), m_numRecords(0), m_layerManager(0), m_numObjects(0), m_numLayers(0)
{
}

// cLayerManager::GetLayerMask [declared-only] -- the body moved to src/loadworld/Layers.cpp at t1263
// (that file was LayerManagerCtor.cpp until the same edit renamed it). LR2.MAP attests
// `GetLayerMask__13cLayerManagerFRC8String24R10cLayerMask (func,global) found in Layers.cpp`, and a
// (func,global) symbol is out-of-line in exactly ONE compiland. This TU keeps only the CALLS, which
// resolve through the declaration in LoadWorld.h:17.

// cLegoWorld::InitialiseObject()  (OG 0x0049ae80, 0x293 bytes; PS2 0x0026a450) -- load the world file in one go, keep
// the object records this machine wants (no "cAIQuad", no detail objects at detail level 0 and 1) and create the
// layer manager from its own record. The objects themselves are spawned later, layer by layer (LoadLayerMask).
void cLegoWorld::InitialiseObject()
{
    if (!m_State.flag23) {
        int listSize = cApplication::GetApp()->GetMaxcObjects() * sizeof(cObject *);
        m_objects = (cObject **)cMemorySystem::GetMemorySys()->GetMemoryHigh(listSize, "cObject Pointer List");
        m_initOrder = (cObject **)cMemorySystem::GetMemorySys()->GetMemoryHigh(listSize, "cObject Pointer sorted List");
    }
    cObject::InitialiseObject();

    void *layerData = 0;
    cFile file(m_fileName.name, (FileAccessType)0, 0);
    int fileSize = file.Size();
    static char LoadingMessage[256];   // 0x0057865c
    sprintf(LoadingMessage, "Loading world %s", m_fileName.name);
    char *buffer = (char *)cMemorySystem::GetMemorySys()->GetMemory(fileSize, LoadingMessage);
    file.Read(buffer, fileSize, 1);

    // First pass: flag24 marks the records to leave out. The file starts with two ints. Nothing reads the two sizes;
    // retail computes them all the same.
    char *data = buffer + 8;
    int   keptSize = 0;
    int   skippedSize = 0;
    char *end = buffer + fileSize;
    while (data < end) {
        sWorldObjectHeader *header = (sWorldObjectHeader *)data;
        data += sizeof(sWorldObjectHeader);
        int size = *(int *)data;
        data += sizeof(int);
        cObjectControl *control = (cObjectControl *)data;
        data += size;
        int skip = 0;
        if (strcmp(header->m_className.d, "cAIQuad") == 0)
            skip = 1;
        else if (control->flags26_27 != 0 && gpRenderer->m_detailLevel <= 1)
            skip = 1;
        if (skip == 1) {
            control->flag24 = 1;
        } else {
            control->flag24 = 0;
            keptSize += size + 0x24;
        }
    }

    // Second pass: copy the others, packed, and remember where each one starts.
    m_recordBuffer = (sWorldObjectRecord *)cMemorySystem::GetMemorySys()->GetMemoryHigh(fileSize, LoadingMessage);
    char               *dest = (char *)m_recordBuffer;
    sWorldObjectRecord *layerRecord;
    int                 layerSize;
    data = buffer + 8;
    while (data < end) {
        sWorldObjectHeader *header = (sWorldObjectHeader *)data;
        data += sizeof(sWorldObjectHeader);
        int size = *(int *)data;
        data += sizeof(int);
        sInitCObject *init = (sInitCObject *)data;
        data += size;
        if (((cObjectControl *)init)->flag24) {
            skippedSize += size + 0x24;
        } else {
            int recordSize = size + 0x24;
            fmemcpy(dest, header, recordSize);
            m_records[m_numRecords] = (sWorldObjectRecord *)dest;
            if (strcmp(init->name.d, "ceLayerManager") == 0) {
                layerData = dest + 0x24;
                layerRecord = (sWorldObjectRecord *)dest;
                layerSize = size;
            }
            dest += recordSize;
            m_numRecords++;
        }
    }
    cMemorySystem::GetMemorySys()->FreeMemory(buffer);

    m_layerManager = (cLayerManager *)g_classRegister.ObjectFactory(layerRecord->m_className, layerSize, layerData, 1);
    m_layerManager->InitialiseObject();
}

// cLegoWorld::ShutDownObject()  (OG 0x0049b120, 0x64 bytes; vtable slot 7) — world teardown. If a
// cLayerManager was created (+0x32e0): run its ShutDownObject (slot 7) then delete it (slot 0). Then free
// the object-name/handle buffer @+0xd8, run the cObject base teardown, and free the two layer-mask object
// arrays @+0x32ec and @+0x32e8. Correlated to PS2 ShutDownObject__10cLegoWorld @0x26a8f0 (identical body).
void cLegoWorld::ShutDownObject()
{
    if (m_layerManager != 0) {
        m_layerManager->ShutDownObject();          // its ShutDownObject (vtable slot 7)
        delete m_layerManager;
    }
    cMemorySystem *ms = cMemorySystem::GetMemorySys();
    ms->FreeMemory(m_recordBuffer);
    cObject::ShutDownObject();
    ms = cMemorySystem::GetMemorySys();
    ms->FreeMemory(m_initOrder);
    ms = cMemorySystem::GetMemorySys();
    ms->FreeMemory(m_objects);
}

// cLegoWorld::LoadLayerMask(const String24&, int)  (OG 0x0049b190, 0x147 bytes) — push a new layer onto the
// mask stack: record the layer name + the current objCount (f18) + the requested on/off (f20) into the top
// stack entry, resolve the named layer mask (cLayerManager::GetLayerMask), force bit 0xfd to the requested
// state, then walk the world's object descriptors (+0xe0, count +0xdc): for each whose layer bit (desc+0x24
// >>5) is enabled in the mask, spawn it via the class registry and append to objArr (+0x32e8/objCount +0x32e4)
// unless the factory returned the sentinel 1. Finally store how many objects this layer added (count = objCount
// - f18) and bump the stack depth. Correlated to PS2 LoadLayerMask__10cLegoWorld @0x26a9f0 (identical body).
// REIMPLEMENTED reg-alloc FLOOR: 84.0% skeleton / 100% control-flow, 94/94 insns, INVARIANT across all 5
// backends (base/sp5/pack/pack5/rtm). Behaviorally exact. Residual = whole-function register coloring
// (objArr<->objCount ecx/edx swap in the append/compare) + instruction-selection in the ObjectFactory arg
// eval (OG `lea ecx,[desc+4]; mov eax,[desc+0x20]` vs MSVC `mov ecx,[desc+0x20]; add eax,4`) — no source
// shape steers it. Same floor class as the twin cObject::GetcObject (ObjectControl.cpp, documented 88.9%).
void cLegoWorld::LoadLayerMask(const String24 &name, int on)
{
    m_layers[m_numLayers].name = name;
    m_layers[m_numLayers].firstObject = m_numObjects;
    m_layers[m_numLayers].on = on;

    cLayerMask mask;
    m_layerManager->GetLayerMask(name, mask);
    if (mask.IsLayerOn(0xfd) != on)
        mask.FlipLayer(0xfd);

    for (int i = 0; i < m_numRecords; i++) {
        sInitCObject *init = &m_records[i]->m_init;
        unsigned char layer = init->control.m_layer;
        if (mask.IsLayerOn(layer)) {
            const String24 &cls = m_records[i]->m_className;
            m_objects[m_numObjects] = (cObject *)g_classRegister.ObjectFactory(
                cls, m_records[i]->m_dataSize, init, 1);
            if (m_objects[m_numObjects] != (cObject *)1)
                m_numObjects++;
        }
    }

    m_layers[m_numLayers].count = m_numObjects - m_layers[m_numLayers].firstObject;
    m_numLayers++;
}

// cLegoWorld::RemoveLayerMask(const String24&)  (OG 0x0049b2e0, 0x60 bytes) — pop the top layer-mask
// off the stack (--layerCount@+0x32f0) and tear down the objects that layer added to the world's object
// array (objArr@+0x32e8, objCount@+0x32e4), unwinding `count` (layer[idx].count@+0x3310+idx*0x24) of
// them via each object's vtable slot 0 (scalar-deleting dtor). The String24& arg is unused (PS2 body
// ignores it) but keeps the __thiscall RET 4. Correlated to PS2 RemoveLayerMask__10cLegoWorld @0x26abd0.
void cLegoWorld::RemoveLayerMask(const String24 &name)
{
    int idx = --m_numLayers;
    int n = m_layers[idx].count;
    for (int i = 0; i < n; i++) {
        delete m_objects[--m_numObjects];
        m_objects[m_numObjects] = 0;
    }
}

// cLegoWorld::InitialiseGameObjects(float, float)  (OG 0x0049b340, 0x188; PS2
// InitialiseGameObjects__10cLegoWorldFff @0x26ac90) -- run every world object's InitialiseObject while
// driving the loading bar from `from` to `to`.
//
// Three phases. First the spawn-order array (@+0x32e8) is copied into the working array (@+0x32ec). That
// copy is then INSERTION-SORTED by each object's priority key -- `*(int *)(obj+4) >> 8`, i.e. the field's
// top 24 bits -- so objects initialise in dependency order rather than spawn order. Finally the layer-mask
// stack is walked: for each layer, resolve its mask, force bit 0xfd to the layer's stored on/off state, and
// initialise every object whose own layer bit (obj+8 >> 5) is on in that mask, advancing the progress bar by
// one step per object actually initialised.
void cLegoWorld::InitialiseGameObjects(float from, float to)
{
    cObject **dst = m_initOrder;
    cObject **src = m_objects;
    int n;
    for (n = m_numObjects; n > 0; n--)
        *dst++ = *src++;

    for (int i = 0; i < m_numObjects; i++) {
        cObject **p = &m_initOrder[i];
        cObject *obj = *p;
        int key = obj->m_objType >> 8;
        int j = i;
        while (j > 0 && key < ((*(p - 1))->m_objType >> 8)) {
            j--;
            *p = *(p - 1);
            p--;
        }
        *p = obj;
    }

    // The step is written back into the `to` parameter (the OG reuses that slot as scratch).
    to = to - from;
    if (m_numObjects != 0)
        to = to / (float)m_numObjects;

    float progress = from;
    cLoadingScreensManager *loading = gTheGameManager.m_loadingScreensMgr;
    sLayerInfo *layer = m_layers;
    for (int l = m_numLayers; l > 0; l--) {
        cLayerMask mask;
        m_layerManager->GetLayerMask(layer->name, mask);
        if (mask.IsLayerOn(0xfd) != layer->on)
            mask.FlipLayer(0xfd);

        cObject **q = m_initOrder;
        for (int k = m_numObjects; k > 0; k--) {
            cObject *obj = *q;
            if (mask.IsLayerOn(obj->m_State.layer)) {
                obj->InitialiseObject();                  // InitialiseObject (vtable slot 4)
                progress = progress + to;
                loading->SetLoadingProgress(progress);
                loading->Update(0);
            }
            q++;
        }
        layer++;
    }
}

// cLegoWorld::ShutdownGameObjects()  (OG 0x0049b4d0, 0xc3 bytes) — walk the layer-mask stack from the top
// down; for each layer, resolve its mask (cLayerManager::GetLayerMask), force bit 0xfd to the layer's stored
// on/off (f20), then walk the world object array (@+0x32ec, count @+0x32e4) backward and, for every object
// whose own layer bit (obj+8 >> 5) is on in the mask, call the object's ShutDownObject (vtable slot 7).
// Correlated to PS2 ShutdownGameObjects__10cLegoWorld @0x26aeb0 (PC iterates the +0x32ec array / obj-layer @+8).
void cLegoWorld::ShutdownGameObjects()
{
    int l = m_numLayers;
    sLayerInfo *layer = &m_layers[l - 1];
    for (; l > 0; l--) {
        cLayerMask mask;
        m_layerManager->GetLayerMask(layer->name, mask);
        if (mask.IsLayerOn(0xfd) != layer->on)
            mask.FlipLayer(0xfd);

        int n = m_numObjects;
        cObject **p = &m_initOrder[n - 1];
        for (; n > 0; n--) {
            cObject *obj = *p;
            if (mask.IsLayerOn(obj->m_State.layer))
                obj->ShutDownObject();          // ShutDownObject (vtable slot 7)
            p--;
        }
        layer--;
    }
}

// cLegoRacer2Application::SetGraphicsSettings(const sAppGraphicsSettings&, int)  (OG FUN_0049b5a0, slot 33)
// PC-only override: copy the 12-byte display triple into m_graphicsSettings (this+4), then if `apply`
// re-run the config (virtual slot 1 = SaveConfigFile).
void cLegoRacer2Application::SetGraphicsSettings(const sAppGraphicsSettings &s, int apply)
{
    m_graphicsSettings = s;
    if (apply)
        SaveConfigFile();
}

// cLegoRacer2Application::LoadConfigFile()  (OG FUN_0049b5d0, slot 0, 0x1a9 bytes, FPO/no frame).
// Seed 640x480x16 defaults, build "<profile>\Games\LEGO Racers 2\<sep>Saved Games<sep><cfg>", and if that
// file is exactly 16 bytes with the magic 0xc0f1c0f1, override width/height/bpp from it. EBX = this+4.
void cLegoRacer2Application::LoadConfigFile()
{
    m_graphicsSettings = sAppGraphicsSettings(0x280, 0x1e0, 0x10);

    cFileCat::GetFileCat()->SetFlags(1, 1);

    sDirectoryName dir;
    gTheGameManager.GetLR2DirectoryPath(dir, 0);
    strcat(dir.path, "\\");
    strcat(dir.path, g_savedGamesDir);
    strcat(dir.path, "\\");
    strcat(dir.path, g_configFileName);

    if (FileExists(dir.path)) {
        cFile f(dir.path, kFileRead, 0);
        if (f.Size() == sizeof(sConfigRecord)) {
            sConfigRecord rec;
            f.Read(&rec, sizeof(rec), 1);
            f.CloseFile();
            if (rec.magic == (int)0xc0f1c0f1)
                m_graphicsSettings = rec.settings;
        }
    }

    cFileCat::GetFileCat()->SetFlags(1, 0);
}

// ===== cLegoRacer2Application::SaveConfigFile =======================================================

// CreateDirectory (<windows.h>, dllimport -> CALL dword ptr [__imp__CreateDirectoryA] @0x0052f134) -- the
// save path must exist before the file is opened for writing (unlike LoadConfigFile, which only reads).

// The on-disk config header magic: a file-scope int laid out immediately before the display triple so a
// single 16-byte Write emits {magic, width, height, bpp}. 0x00578760.

// cLegoRacer2Application::SaveConfigFile()  (OG FUN_0049b780, slot 1, 0x1b0 bytes, FPO frame 0x98).
// Twin of LoadConfigFile: mount the catalog, rebuild "<profile>\Games\LEGO Racers 2\<sep>Saved Games",
// create that directory, append "<sep><cfg>", stamp the magic + live display triple into the 16-byte
// record, and write it out.  EBX = this+4 (the display triple), same base-pointer idiom as LoadConfigFile.
void cLegoRacer2Application::SaveConfigFile()
{
    cFileCat::GetFileCat()->SetFlags(1, 1);

    sDirectoryName dir;
    gTheGameManager.GetLR2DirectoryPath(dir, 0);
    strcat(dir.path, "\\");
    strcat(dir.path, g_savedGamesDir);
    CreateDirectory(dir.path, NULL);
    strcat(dir.path, "\\");
    strcat(dir.path, g_configFileName);

    // First-call default (640x480x32); a guarded function-local static of class type -> the ctor call +
    // atexit(dtor thunk) the OG emits.  Its fields are then overwritten with the live display settings.
    static sConfigRecord record;   // 0x00578760
    record.magic = (int)0xc0f1c0f1;
    // Memberwise copy of the live display triple @this+4 -> OG advances the this-base (add ebx,4) and
    // copies [ebx]/[ebx+4]/[ebx+8]; a field-by-field read folds the +4 into each disp instead.
    record.settings = m_graphicsSettings;

    cFile f(dir.path, kFileWrite, 0);
    f.Write(&record, sizeof(record));
    f.CloseFile();

    cFileCat::GetFileCat()->SetFlags(1, 0);
}

// cApplication::SetGraphicsSettings(const sAppGraphicsSettings&, int)  (OG FUN_0049a740, slot 33) --
// base: copy the 12-byte display triple into m_graphicsSettings (this+4); the apply flag is ignored
// (the derived override adds the SaveConfigFile call).
// cApplication::GetVersionNumber() const  (OG 0x004ba130, 7 bytes; base-vtable slot 3) -- the engine
// base's default version, 0.0; cLegoRacer2Application overrides it with 0.901 at 0x0049adb0.
//
// ANCHORED 17k BY VTABLE SLOT. `references_to` on the shared ??_G 0x0049a6b0 gives both tables; the
// oracle-attested assignment (LoadWorld.cpp:204) is 0x00534994 = cLegoRacer2Application::__vt and
// 0x00534a2c = cApplication::__vt, and slot 3 of the BASE table is 0x004ba130.
//
// **tu_gaps reported this as 12 bytes -- that is the PS2 size. The PC body is SEVEN bytes**
// (`d9 05 f0f25200` fld [0x0052f2f0] + `c3`), then `90` padding to the next function at 0x004ba140.
// 0x0052f2f0 is the already-resolved 0.0f constant, so the return value is read from the listing, not
// guessed.
//
// *** ICF FOLD-ALIAS -- DELIBERATELY NOT GIVEN ITS OWN status.json ROW. *** This body compiles
// BYTE-IDENTICAL to the OG (measured 17k: 2 insns, 100.0/100.0/100.0, PASS), but 0x004ba130 is ALREADY
// owned by src/camera/Camera.cpp as cCamera::GetRequiredQuatInterpolant (DONE, golden
// src/camera/goldens/GetRequiredQuatInterpolant.match). `--bless` correctly refused under the
// double-reconstruction guard: one OG .obj = one src file. A bare `fld <0.0f>; ret` is a fold magnet, so
// the linker collapsed cApplication's version default onto a camera helper. The definition is kept here
// because it is the correct source for this TU and it verifies; the ADDRESS stays registered once,
// under Camera.cpp.
float cApplication::GetVersionNumber() const
{
    return 0.0f;
}

// cRegisterLayerManager::MakeGameObj(int, void*)  (OG 0x004e6510, 0x25 bytes) — allocate a cLayerManager (0x288
// = its GetObjectSize) and construct from init data; null on alloc fail. Correlated to PS2 by unique size 0x288.
void *cRegisterLayerManager::MakeGameObj(int version, void *initData)
{
    return new cLayerManager((sInitLayerManager *)initData);
}

// The path separator is ONE pooled 2-byte entry at 0x0053f9d0 in the image (nine measured
// references; see src/file/FileSupportGeneric.cpp). so
// the text is defined once instead of minting a TU-private copy here.

// cWorld / cLegoWorld are real classes now (include/World.h, include/LoadWorld.h): the ctor's two vptr
// stores, the cObject base ctor and the String24 layer-name construction are all compiler-emitted.

// cLayerManager::GetObjectSize()  (OG 0x004e6600, 6B) — sizeof cLayerManager (vtable slot). PS2 twin
// cLayerManager::GetObjectSize @0x26b200. `mov eax,imm; ret` is opt/backend-invariant.
int cLayerManager::GetObjectSize() { return 0x288; }
