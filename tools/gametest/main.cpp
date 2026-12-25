// Tests parts of the game that the original does not have or does differently, so that retailtest cannot compare them. Needs no game
// data. Exit code 1: something failed.
#include <atomic>
#include <stdio.h>
#include <stdlib.h>
#include "ControlGeneric.h"
#include "InputDevice.h"
#include "InputManager.h"
#include "PlatformTime.h"
#include "SecondaryControls.h"

static int failed;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); failed = 1; } } while (0)

// Devices that the test controls. The input thread reads them as well.
struct cTestDevice : cInputDevice {
    std::atomic<int> button;        // the one that is held down, -1: none

    explicit cTestDevice(int kind) : button(-1) { type = kind; }
    int ReadState(int /*unused*/) override { return 1; }
    int IsButtonPressed(int which) override { return which == button; }
    float GetButtonValue(int which) override { return which == button ? 1.0f : 0.0f; }
    float GetAxisValue(int /*axis*/) override { return 0.0f; }
};
struct cTestInput : cInputManager {
    cTestDevice       keyboard, first, second;
    std::atomic<bool> plugged[2];

    cTestInput() : keyboard(1), first(3), second(3) { plugged[0] = plugged[1] = false; }
    int Reset(int /*mode*/) override { return 1; }
    int Initialise() override { return 1; }
    void ShutDown() override {}
    void Poll() override {}
    cInputDevice *GetDevice(int index, int kind) override
    {
        if (kind == 1 && index == 0)
            return &keyboard;
        if (kind == 3 && index >= 0 && index < 2 && plugged[index])
            return index == 0 ? &first : &second;
        return 0;
    }
};

// Reads until the menus see these buttons: the input thread may be reading just then. False after ten seconds.
static bool WaitForButtons(cSecondaryControls &controls, int controller, unsigned int buttons)
{
    unsigned int start = PlatformMilliseconds();
    do {
        controls.ReadSecondaryControllerData(~0u);
        if (controls.IsControllerActive(controller) && controls.GetEdgeControlData(controller)->buttons == buttons)
            return true;
        PlatformSleep(1);
    } while (PlatformMilliseconds() - start < 10000);
    return false;
}

// The menus also listen to controllers that were not there at the start.
static void TestNewControllers()
{
    static cTestInput input;
    g_inputManager = &input;
    g_controlInterface->Initialise(60, 1);
    cSecondaryControls controls;
    controls.Initialise();
    CHECK(!controls.IsControllerActive(0) && !controls.IsControllerActive(1) && controls.IsControllerActive(2));
    CHECK(g_controlInterface->count == 1);

    input.first.button = 0;
    input.keyboard.button = 28;                     // Enter
    CHECK(WaitForButtons(controls, 2, 1));
    CHECK(!controls.IsControllerActive(0));

    // The second place first, then the other one.
    input.second.button = 4;
    input.plugged[1] = true;
    CHECK(WaitForButtons(controls, 1, 2));          // back
    CHECK(!controls.IsControllerActive(0) && g_controlInterface->count == 2);
    input.plugged[0] = true;
    CHECK(WaitForButtons(controls, 0, 1));          // yes
    static const struct { int button; unsigned int menu; } buttons[] = {
        { 0, 0x01 }, { 4, 0x02 }, { 5, 0x04 }, { 2, 0x08 }, { 6, 0x10 }, { 7, 0x20 }, { 8, 0x40 }, { 1, 0x80 }, { 3, 0x100 }, { 9, 0 }
    };
    for (const auto &button : buttons) {
        input.first.button = button.button;
        CHECK(WaitForButtons(controls, 0, button.menu));
    }

    // Unplugged: no buttons. Plugged in again: works, and is not set up a second time.
    input.first.button = 0;
    CHECK(WaitForButtons(controls, 0, 1));
    input.plugged[0] = false;
    CHECK(WaitForButtons(controls, 0, 0));
    input.plugged[0] = true;
    CHECK(WaitForButtons(controls, 0, 1));
    CHECK(g_controlInterface->count == 3);
    for (int i = 0; i < 3; i++)
        CHECK(g_controlInterface->controllers[i]->mapCount == (i == 0 ? 12 : 11));
    CHECK(WaitForButtons(controls, 2, 1));          // the keyboard still works
    g_controlInterface->ShutdownThread();
}

int main()
{
    TestNewControllers();
    puts(failed ? "game: FAILED" : "game: ok");
    fflush(stdout);
    _Exit(failed);          // without the game's own shutdown
}
