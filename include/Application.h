#ifndef LR2_APPLICATION_H
#define LR2_APPLICATION_H

#include "PrintfFormat.h"

// cApplication -- the engine's application base (Load World.cpp TU; PS2 __vt__12cApplication @0x39ba00,
// PC base vtable 0x00534a2c). The game derives cLegoRacer2Application (PC vtable 0x00534994, defined in
// src/loadworld/LoadWorld.cpp) and GetApp() returns that singleton as a cApplication*.
//
// ONE real polymorphic class (unified 2026-12-11; was a placeholder-virtual spine + a non-virtual copy in
// LoadWorld.cpp + seven per-TU vtable views). All 38 slots are PS2-attested by the slot-for-slot join of
// the PS2 __vt (2-dword header + 38 slots) with both PC tables (docs/ai/phaseb-class-recon-loop.md
// "The full attested map"); signatures are the LR2.MAP manglings, return types from the PC bodies/callers.
// Slots whose PC bodies are the shared ICF stub hubs (0x004038d0 ret / 0x004038e0 ret 8 / 0x00403910
// xor eax,eax / 0x00403920 mov eax,1 / 0x00403930 ret 4) are written as the inline defaults they are;
// the out-of-line base bodies live in LoadWorld.cpp.
//
// `struct`, not `class`: the existing PC rows were labelled with the U (struct) mangling and nothing
// attests the keyword -- a mismatch would make GetApp two different symbols.

struct cModel;

// Display config triple (width/height/bpp) held at cApplication+0x04. The 3-arg ctor is INLINE (field
// init): SaveConfigFile's guarded function-local static inlines it into three constant stores (OG).
struct sAppGraphicsSettings {
    int width; int height; int bpp;
    sAppGraphicsSettings(int w, int h, int b) : width(w), height(h), bpp(b) {}
};

struct cApplication {
    // Inline: the PC derived ctor 0x0049a610 shows these four stores BEFORE the derived vptr store,
    // i.e. the base ctor's member inits inlined ahead of the derived part.
    cApplication() : m_graphicsSettings(0x280, 0x1e0, 0x20), m_drawOverdrawMap(0) {}

    // The slots keep their order, also those only the original's main loop used (5 to 9, 15, 16): in tools/retailtest the
    // original's code calls them.
    virtual void LoadConfigFile() {}                                  // slot 0
    virtual void SaveConfigFile() {}                                  // slot 1
    virtual ~cApplication() {}                                        // slot 2  (??_G 0x0049a6b0)
    virtual float GetVersionNumber() const;                           // slot 3
    virtual void LR2_PRINTF(2, 3) DisplayStatus(const char * /*fmt*/, ...) const {}               // slot 4  (__cdecl: variadic)
    virtual int  IsEditor() const { return 0; }                       // slot 5
    virtual int  ForceMainLoop() const { return 0; }                  // slot 6
    virtual int  DoNotProcessAppMainLoop() const { return 0; }        // slot 7
    virtual int  MessageIsNotASpecialCase(void *msg) const;           // slot 8
    virtual int  DoNotWaitForWindowsMessages() const { return 1; }    // slot 9
    virtual void EndAppMainLoop() const {}                            // slot 10
    virtual const char *GetAppName() const;                           // slot 11
    virtual int  DrawLines() const { return 0; }                      // slot 12
    virtual int  DrawOverdrawMap() const { return 0; }                // slot 13
    virtual void CharacterTyped(unsigned int /*character*/) const {}      // slot 14, the original's WindowProcessor
    virtual int  GetMainIconHandle() const { return 0; }              // slot 15
    virtual int  GetMainKeyboardAccelerators() const { return 0; }   // slot 16
    virtual void PerformPreEngineInit() const {}                      // slot 17
    virtual void PerformPostEngineInit() const {}                     // slot 18
    virtual unsigned int memGetHeapSize() const;                      // slot 19
    virtual unsigned int memGetMaxMallocs() const;                    // slot 20
    virtual int  memFatalOnFragment() const { return 1; }             // slot 21
    virtual void eMemUsedWillChange() const {}                        // slot 22
    virtual unsigned int GetvizMaxIndices() const;                    // slot 23
    virtual unsigned int GetvizMaxVertices() const;                   // slot 24
    virtual int  GetMaxcObjects() const;                              // slot 25
    virtual int  AllowListRealloc() const { return 0; }               // slot 26
    virtual int  VisualiseCollisionShells() const { return 0; }       // slot 27
    virtual int  GetPhysicsFPS() const;                               // slot 28
    virtual int  GetInputPhysicsTicks() const;                        // slot 29
    virtual float GetSecondsPerFrame() const;                         // slot 30
    virtual int  IsNTSCBuild() const { return 0; }                    // slot 31
    // PC body 0x0040ec90 = `lea eax,[ecx+4]; ret` (ICF-shared) -> the address of the display triple.
    virtual const sAppGraphicsSettings &GetGraphicsSettings() const { return m_graphicsSettings; }  // slot 32
    virtual void SetGraphicsSettings(const sAppGraphicsSettings &s, int apply);  // slot 33
    virtual void DisplayStringToWindow(const char * /*s*/) {}                    // slot 34
    virtual void RegenerateCollisionData(const char * /*name*/, cModel * /*model*/) {}     // slot 35
    virtual void RenderingOptions() {}                                // slot 36
    virtual int  RenderInBackground() { return 1; }                   // slot 37

    static cApplication *GetApp();                                    // 0x0049a760

    sAppGraphicsSettings m_graphicsSettings;   // +0x04 [inferred] (Get/SetGraphicsSettings target)
    int m_drawOverdrawMap;                     // +0x10 [inferred] (returned by the derived DrawOverdrawMap)
};

#endif // LR2_APPLICATION_H
