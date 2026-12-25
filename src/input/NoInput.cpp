// NoInput.cpp -- no keyboard, mouse or joysticks: for builds without DirectInput, until step 6 of docs/ROADMAP.md. Port only.
#include "InputManager.h"

cInputManager  g_theInputManager;
cInputManager *g_inputManager = &g_theInputManager;

int  cInputManager::Reset(int /*mode*/) { return 1; }
int  cInputManager::Initialise() { return 1; }
void cInputManager::ShutDown() {}
void cInputManager::Poll() {}
cInputDevice *cInputManager::GetDevice(int /*index*/, int /*kind*/) { return 0; }
