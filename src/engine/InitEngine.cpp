// InitEngine.cpp -- InitialiseEngine(), the top-level graphics/engine bring-up.
// PS2 twin: Init Engine.cpp -> InitialiseEngine() @ PS2 0x00202230 (LR2.MAP, own .obj).
// PC OG: FUN_004f6310 (0x44 bytes). Called from WinMain (0x4c3040) after the main window is
// created; returns success/fail. Chain (confirmed against the PS2 body):
//   1. cRenderer::InitialiseGeneric(gpRenderer)                        [FUN_004be0a0, thiscall]
//   2. g_inputManager->Initialise()  -- input-manager Initialise         [virtual slot 1]
//   3. cControlInterface::Initialise(g_controlInterface,
//          cAtomPhysics::PhysicsFPS, GetApp()->GetInputPhysicsTicks())  [FUN_004b7c50, thiscall]
// GetInputPhysicsTicks is cApplication vtable slot 29 (PC byte 0x74 / PS2 header-relative 0x7c);
// on PC it is the shared `return 1` stub @0x403920. Backend base.

// cRenderer::InitialiseGeneric  (FUN_004be0a0) -- non-virtual, __thiscall(this).
#include "Renderer.h"   // cRenderer spine (InitialiseGeneric)
#include "MathsConstants.h"

// The render device (D3D8 wrapper); only its Initialise slot (vtable[1]) is needed here.
#include "InputManager.h"   // g_inputManager @0x00549e80 (cInputManager: Reset/Initialise/GetDevice virtuals)
                            // local view (cInputManager slot 0 = Reset(int), slot 1 = Initialise)

#include "Application.h"   // cApplication spine vtable view (GetInputPhysicsTicks slot 29) + GetApp()

// cControlInterface::Initialise  (FUN_004b7c50) -- non-virtual, __thiscall(this, uint, uint).
#include "ControlInterface.h"   // cControlInterface spine (this TU calls Initialise)
#include "GameControl.h"
#include "MobilePhysics.h"
#include "MemorySystem.h"       // cMemorySystem::SetEngineShutDown
#include "ObjectList.h"         // ShutDownAllObjects
#include "SoundInterface.h"     // ShutdownSoundSystem
#include "InitEngine.h"
#include "RenderBackends.h"      // SelectNextRenderer



// InitialiseEngine()  (OG FUN_004f6310) -- bring up renderer, render device, then the control
// interface (fed the physics FPS and the app's input-physics tick rate). Returns 1 on success.
int InitialiseEngine()
{
    while (gpRenderer->InitialiseGeneric() == 0)
        if (!SelectNextRenderer())      // port
            return 0;
    if (g_inputManager->Initialise() == 0)
        return 0;
    g_controlInterface->Initialise((unsigned int)cAtomPhysics::PhysicsFPS, (unsigned int)cApplication::GetApp()->GetInputPhysicsTicks());
    return 1;
}

// ShutDownEngine()  (OG 0x004f6360, 0x37 bytes) -- the opposite, called by WinMain (0x004c302a) at the end.
void ShutDownEngine()
{
    cMemorySystem::GetMemorySys()->SetEngineShutDown();
    ShutDownAllObjects();
    ShutdownSoundSystem();
    g_controlInterface->Shutdown();
    g_inputManager->ShutDown();
    gpRenderer->ShutdownGeneric();
}
