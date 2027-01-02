// Tests parts of the game that the original does not have or does differently, so that retailtest cannot compare them. Needs no game
// data without arguments. Exit code 1: something failed.
#include <algorithm>
#include <atomic>
#include <math.h>
#include <memory>
#include <stdio.h>
#include <stdlib.h>
#include <initializer_list>
#include <string.h>
#include <string>
#include <vector>
#include "Application.h"
#include "PlaceText.h"
#include "CmdLine.h"
#include "Bodyparts.h"
#include "ControlGeneric.h"
#include "File.h"
#include "FileData.h"
#include "GameControl.h"
#include "ControlInterface.h"
#include "GameData.h"
#include "InputDevice.h"
#include "PlatformInput.h"
#include "RaceData.h"
#include "InputManager.h"
#include "MovieFile.h"
#include "MovieTextureRenderer.h"
#include "TGAReader.h"
#include "TextureImage.h"
#include "Music.h"
#include "MenuCtor.h"
#include "Localisation.h"
#include "NetInbox.h"
#include "PlatformNetwork.h"
#include "NetMessages.h"
#include "UniqueBlocks.h"
#include "GroundTraces.h"
#include "TraceMap.h"
#include "MaterialRules.h"
#include "RayTree.h"
#include "PictureAhead.h"
#include "ScreenPace.h"
#include "ScreenRays.h"
#include "SkyLight.h"
#include "SunShadows.h"
#include "MemorySystem.h"
#include "VulkanGraph.h"
#include "VulkanMemory.h"
#include "NetworkControl.h"
#include "NetworkManager.h"
#include "Overlay.h"
#include "PlatformFile.h"
#include "PlatformThread.h"
#include "PlatformTime.h"
#include "SecondaryControls.h"
#include "StoryControl.h"
#include "LegoRacer.h"
#include "SoundMixer.h"

static int failed;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); failed = 1; } } while (0)

// Devices that the test controls. The input thread reads them as well.
struct cTestDevice : cInputDevice {
    std::atomic<int>   button;      // the one that is held down, -1: none
    std::atomic<float> steering, upDown;

    explicit cTestDevice(int kind) : button(-1), steering(0.0f), upDown(0.0f) { type = kind; }
    int ReadState(int /*unused*/) override { return 1; }
    int IsButtonPressed(int which) override { return which == button; }
    float GetButtonValue(int which) override { return which == button ? 1.0f : 0.0f; }
    float GetAxisValue(int axis) override { return axis == 0 ? steering.load() : axis == 1 ? upDown.load() : 0.0f; }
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
        if ((kind == 3 || kind == GAMEPAD) && index >= 0 && index < 2 && plugged[index])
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
    input.second.button = 1;
    input.plugged[1] = true;
    CHECK(WaitForButtons(controls, 1, 2));          // back
    CHECK(!controls.IsControllerActive(0) && g_controlInterface->count == 2);
    input.plugged[0] = true;
    CHECK(WaitForButtons(controls, 0, 1));          // yes
    static const struct { int button; unsigned int menu; } buttons[] = {
        { 0, 0x01 }, { 1, 0x02 }, { 5, 0x04 }, { 10, 0x08 }, { 6, 0x10 }, { 7, 0x20 }, { 8, 0x40 }, { 4, 0x80 }, { 3, 0x100 }, { 9, 0 }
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

// The inputs of a step are those of the moment when it is calculated, not those of the step before.
static void TestReadAgain()
{
    static cTestInput input;
    cInputManager *const manager = g_inputManager;
    g_inputManager = &input;
    cControlInterface &controls = *g_controlInterface;
    const int count = controls.count, newest = controls.field4;
    cController *const first = controls.controllers[0];
    cController controller(1);
    cControllerMapper button, left;
    button.type = 3, button.a = 2, button.key = 1, button.b = 0, button.c = 6, button.d = 28;
    left.type = 1, left.a = 0, left.key = 1, left.b = 0, left.c = 6, left.d = 28;
    controller.AddNewMapping(button);
    controller.AddNewMapping(left);
    controls.controllers[0] = &controller;
    controls.count = 1;
    cControlData nothing, other;
    nothing.ClearData();
    other.ClearData();
    other.m_buttons[1] = 1 << 5;                    // pressed shortly
    controller.AddNewData(nothing, 0, 9);
    controller.AddNewData(other, 10, 10);
    controller.AddNewData(nothing, 11, 11);
    controller.mapMax = controls.field4 = 11;
    controls.m_freshFrame = 9;
    input.keyboard.button = 28;
    CHECK(controls.ReadAgain(10));
    CHECK(controller.dataBuffer[10].m_buttons[1] == ((1 << 5) | (1 << 2)) && controller.dataBuffer[10].m_axis[0] < 0);
    CHECK(controller.dataBuffer[11].m_buttons[1] == 0 && controller.dataBuffer[9].m_buttons[1] == 0 && controller.mapMax == 11 && controls.field4 == 11);
    const int turned = controller.dataBuffer[10].m_axis[0];
    CHECK(!controls.ReadAgain(10));                 // once for each step
    CHECK(controls.ReadAgain(11));                  // it goes on turning, by the same amount
    CHECK(abs(controller.dataBuffer[11].m_axis[0] - 2 * turned) <= 1);
    CHECK(!controls.ReadAgain(12));                 // the time of step 12 has not been stored yet
    controls.m_freshFrame = -1;
    CHECK(!controls.ReadAgain(5));                  // the clock is far ahead
    controller.f178 = 1;                            // somebody else's
    controller.dataBuffer[11] = nothing;
    CHECK(controls.ReadAgain(11) && controller.dataBuffer[11].m_buttons[1] == 0);

    // For the network: what is down now, and every button since the last time.
    controller.f178 = 0;
    controls.field18 = 0;
    controller.AddNewData(nothing, 0, 11);
    controller.dataBuffer[9] = other;
    controls.m_readUpTo = 8;
    input.keyboard.button = 28;
    const int cell = controls.field4;
    controls.SetPaused(1);                          // the clock stands still
    cControlData read = controls.ReadNow(&controller);
    CHECK((read.m_buttons[1] & 1 << 2) != 0 && controls.m_readUpTo == controls.field4 && (cell != controls.field4 || read.m_buttons[1] == ((1 << 5) | (1 << 2))));
    input.keyboard.button = -1;
    read = controls.ReadNow(&controller);
    CHECK((read.m_buttons[1] & 1 << 2) == 0 && (read.m_buttons[1] & 1 << 5) == 0);
    CHECK(controls.ReadNow(&controller + 1).m_buttons[1] == 0 && controls.ReadNow(nullptr).m_buttons[1] == 0);      // not one of ours
    controls.SetPaused(0);

    controls.controllers[0] = first;
    controls.count = count;
    controls.field4 = newest;
    controls.m_freshFrame = controls.m_readUpTo = -1;
    g_inputManager = manager;
}

// The clock of a race goes to where the network wants it: at once if it is far off, else little by little.
static void TestFollowTime()
{
    cControlInterface &controls = *g_controlInterface;
    const cPhysicsTimeInfo start = controls.m_startTime;
    const auto Ahead = [&](unsigned int step, unsigned int at) {        // milliseconds
        cPhysicsTimeInfo now;
        controls.GetTime(now);
        return (int)(now.m_elapsed.m_sec * 1000 + now.m_elapsed.m_usec / 1000 - step * controls.fieldC * 1000 / controls.field8) - (int)(PlatformMilliseconds() - at);
    };
    cPhysicsTimeInfo now;
    controls.GetTime(now);
    const unsigned int step = (now.m_elapsed.m_sec + 1) * controls.field8 / controls.fieldC, at = PlatformMilliseconds();
    controls.FollowTime(step, at - 500);
    CHECK(abs(Ahead(step, at - 500)) <= 3);
    controls.FollowTime(step, at - 540);
    CHECK(abs(Ahead(step, at - 540) + 35) <= 3);
    for (int i = 0; i < 60; i++)
        controls.FollowTime(step, at - 540);
    CHECK(abs(Ahead(step, at - 540)) <= 3);
    controls.m_startTime = start;
}

// A gamepad drives without a choice in the menu, beside the keyboard: the layout of the PlayStation 2, and the triggers.
static void TestGamepadLayout()
{
    static cTestInput input;
    cInputManager *const manager = g_inputManager;
    g_inputManager = &input;
    const int racers = gpRaceData->m_numRacers;
    gpRaceData->m_numRacers = 2;
    for (int i = 0; i < 2; i++) {
        gpRaceData->m_players[i].m_control = 1;
        gTheGameManager.SetDefaultControllerMappings(&gpGameData->m_mappings[i], DEVICE_TYPE_KEYBOARD, i);
    }
    cController controllers[2] = { cController(0), cController(0) };
    auto pressed = [&](int player) {
        g_controlInterface->PollInputDevice(&controllers[player], 1);
        return controllers[player].sample.GetButtons();
    };
    auto map = [&] {
        for (int i = 0; i < 2; i++)
            gpGameData->m_mappings[i].MapController(&controllers[i]);
    };
    map();
    static const struct { int button; unsigned int action; } buttons[] = {
        { 0, 1u << 0 }, { PLATFORM_RIGHT_TRIGGER, 1u << 0 }, { 3, 1u << 1 }, { 4, 1u << 2 }, { PLATFORM_LEFT_TRIGGER, 1u << 2 }, { 6, 1u << 3 }, { 7, 1u << 4 },
        { 1, 1u << 5 }, { 2, 1u << 6 }, { 8, 1u << 9 }, { 9, 0 }, { -1, 0 }
    };
    for (const auto &button : buttons) {
        input.first.button = button.button;
        CHECK(pressed(0) == 0);                             // not there yet
        input.plugged[0] = true;
        CHECK(pressed(0) == button.action && pressed(1) == 0);
        input.plugged[0] = false;
    }
    CHECK(gpGameData->m_mappings[0].GetGamepad() == 0 && gpGameData->m_mappings[1].GetGamepad() == 1);

    // The second player has the second one, and the stick steers at once and by degrees.
    input.plugged[0] = input.plugged[1] = true;
    input.second.button = PLATFORM_RIGHT_TRIGGER;
    CHECK(pressed(0) == 0 && pressed(1) == 1);
    input.first.steering = 0.5f;
    pressed(0);
    CHECK(controllers[0].sample.m_axis[0] == 63);
    input.first.steering = 0.0f;
    pressed(0);
    CHECK(controllers[0].sample.m_axis[0] == 0);

    // The first player has chosen the second gamepad, so the other one gets the first. If nobody else drives, the choice of the second player does not count.
    gpGameData->m_mappings[0].m_device = DEVICE_TYPE_JOYPAD;
    gpGameData->m_mappings[0].m_player = 1;
    CHECK(gpGameData->m_mappings[0].GetGamepad() == 1 && gpGameData->m_mappings[1].GetGamepad() == 0);
    map();
    input.first.button = 3;
    CHECK(pressed(0) == 1 && pressed(1) == 2);
    // Next target, with the stick up, ends when the stick is back in the middle.
    input.second.button = -1;
    input.second.upDown = -1.0f;
    CHECK(pressed(0) == 1u << 7);
    input.second.upDown = 0.0f;
    CHECK(pressed(0) == 0);
    input.second.button = PLATFORM_RIGHT_TRIGGER;
    // A trigger that does something else only does that.
    gpGameData->m_mappings[0].m_altAction[3].button = PLATFORM_RIGHT_TRIGGER;
    map();
    CHECK(pressed(0) == 1u << 3);
    gTheGameManager.SetDefaultControllerMappings(&gpGameData->m_mappings[0], DEVICE_TYPE_KEYBOARD, 0);
    gpGameData->m_mappings[1].m_device = DEVICE_TYPE_JOYPAD;
    gpGameData->m_mappings[1].m_player = 0;
    CHECK(gpGameData->m_mappings[0].GetGamepad() == 1);
    gpRaceData->m_numRacers = 1;
    CHECK(gpGameData->m_mappings[0].GetGamepad() == 0);

    gpRaceData->m_numRacers = racers;
    for (int i = 0; i < 2; i++)
        gTheGameManager.SetDefaultControllerMappings(&gpGameData->m_mappings[i], DEVICE_TYPE_KEYBOARD, i);
    g_inputManager = manager;
}

// Where overlays are drawn: whole, cut to the clip window together with their texture, turned by a quarter, and not at all.
static void TestOverlayCorners()
{
    sOverlayProps props;
    sPoint corner[4];
    cTextureUV uv[4];
    const sPoint origin(100.0f, 0.0f), size(400.0f, 200.0f);
    props.corner[0] = sPoint(0.25f, 0.25f);
    props.corner[1] = sPoint(0.75f, 0.75f);
    props.texture.m_uv[0] = cTextureUV(0.0f, 1.0f);
    props.texture.m_uv[1] = cTextureUV(1.0f, 0.0f);
    CHECK(GetOverlayCorners(props, origin, size, corner, uv) == 1);
    CHECK(corner[0] == sPoint(200.0f, 50.0f) && corner[1] == sPoint(400.0f, 50.0f));
    CHECK(corner[2] == sPoint(200.0f, 150.0f) && corner[3] == sPoint(400.0f, 150.0f));
    CHECK(uv[1].u == 1.0f && uv[1].v == 1.0f && uv[2].u == 0.0f && uv[2].v == 0.0f);

    props.clip[0] = sPoint(0.5f, 0.0f);
    CHECK(GetOverlayCorners(props, origin, size, corner, uv) == 1);
    CHECK(corner[0] == sPoint(300.0f, 50.0f) && corner[3] == sPoint(400.0f, 150.0f));
    CHECK(uv[0].u == 0.5f && uv[0].v == 1.0f && uv[3].u == 1.0f && uv[3].v == 0.0f);
    CHECK(props.corner[0].x == 0.25f);              // the overlay itself stays as it is
    props.angle = 1.0f;                             // what is turned is not cut but left out, as in the original
    CHECK(GetOverlayCorners(props, origin, size, corner, uv) == 0);

    props.clip[0] = sPoint(0.0f, 0.0f);
    props.angle = 1.5707964f;
    CHECK(GetOverlayCorners(props, sPoint(0.0f, 0.0f), size, corner, uv) == 1);
    for (int i = 0; i < 4; i++) {
        const float x = corner[i].x - 200.0f, y = corner[i].y - 100.0f;
        CHECK(fabsf(fabsf(x) - 50.0f) < 0.01f && fabsf(fabsf(y) - 100.0f) < 0.01f);
    }
}

// The colours of all kinds of images, by hand, and their smaller pictures.
static void TestTextureImages()
{
    unsigned char out[8 * 8 * 4];
    unsigned char colours[] = { 10, 20, 30, 40, 50, 60, 70, 80 };       // two of them
    cBitmap bitmap;
    bitmap.m_width = 2;
    bitmap.m_height = 1;
    auto is = [&](int bits, int type, void *data, std::initializer_list<int> wanted) {
        bitmap.SetBitsPerPixel(bits);
        bitmap.SetType(type);
        bitmap.SetData(data);
        ReadTextureImage(bitmap, 2, 1, out);
        int i = 0;
        for (int value : wanted)
            if (out[i++] != value)
                return false;
        return i == 8;
    };
    CHECK(is(32, 1, colours, { 30, 20, 10, 40, 70, 60, 50, 80 }));
    CHECK(is(32, 0, colours, { 10, 20, 30, 40, 50, 60, 70, 80 }));
    CHECK(is(24, 1, colours, { 30, 20, 10, 255, 60, 50, 40, 255 }));
    unsigned short words[] = { 1 | 2 << 5 | 31 << 10, 0x8000 | 31 };
    CHECK(is(16, 1, words, { 248, 16, 8, 255, 0, 0, 248, 0 }));
    unsigned char indices[] = { 1, 0 };
    bitmap.SetPalette(colours);
    CHECK(is(8, 2, indices, { 70, 60, 50, 80, 30, 20, 10, 40 }));

    unsigned char sizes[8 * 8 + 4 * 4 + 2 * 2];       // three pictures; each index names its picture and place
    unsigned char palette[256 * 4];
    for (int i = 0; i < 1024; i++)
        palette[i] = (unsigned char)(i / 4);
    for (int i = 0; i < (int)sizeof(sizes); i++)
        sizes[i] = (unsigned char)i;
    bitmap.m_width = bitmap.m_height = 8;
    bitmap.SetPalette(palette);
    bitmap.SetData(sizes);
    bitmap.SetMipMaps(3);
    CHECK(TextureLevels(bitmap) == 2);                // 2 x 2 is too small
    ReadTextureImage(bitmap, 8, 8, out);
    CHECK(out[0] == 0 && out[63 * 4] == 63);
    ReadTextureImage(bitmap, 4, 4, out);
    CHECK(out[0] == 64 && out[15 * 4] == 79);
    ReadTextureImage(bitmap, 4, 2, out);              // no picture has this shape: every second row of the 4 x 4
    CHECK(out[0] == 64 && out[4 * 4] == 72 && out[7 * 4] == 75);
}

// A button of any controller ends a movie, once for each time it is pressed.
static void TestMovieButtons()
{
    static cTestInput input;
    cInputManager *before = g_inputManager;
    g_inputManager = &input;
    cMovieButtons buttons;
    CHECK(!buttons.Pressed());                      // no controller
    input.plugged[1] = true;
    CHECK(!buttons.Pressed());
    for (int button : { 0, 8 }) {
        input.second.button = button;
        CHECK(buttons.Pressed() && !buttons.Pressed());
        input.second.button = -1;
        CHECK(!buttons.Pressed());
    }
    input.second.button = 4;                        // back
    CHECK(!buttons.Pressed());
    input.keyboard.button = 0;
    CHECK(!buttons.Pressed());
    input.second.button = 0;                        // held down since before the movie
    cMovieButtons next;
    CHECK(!next.Pressed() && !next.Pressed());
    input.second.button = -1;
    CHECK(!next.Pressed());
    input.second.button = 0;
    CHECK(next.Pressed());
    g_inputManager = before;
}

// The samples as one number. 32-bit Windows compared every sample with the readers of the original until these went with DirectSound (the
// commit "The mixer on 32-bit Windows"); the numbers below come from the files that were the same then.
typedef std::vector<unsigned char> Bytes;

// The same bytes on every system, and back to the same message.
static void CheckMessage(const void *message, int size, const Bytes &expected)
{
    unsigned char sent[NET_LONGEST_MESSAGE], come[NET_LONGEST_MESSAGE + 1];
    const int length = WriteNetMessage(message, size, sent, (int)sizeof(sent));
    CHECK(length == (int)expected.size() && memcmp(sent, expected.data(), expected.size()) == 0);
    memset(come, 0xee, sizeof(come));
    CHECK(ReadNetMessage(sent, length, come, size) == size && memcmp(come, message, (size_t)size) == 0 && come[size] == 0xee);
    CHECK(ReadNetMessage(sent, length - 1, come, size) == 0 && ReadNetMessage(sent, length, come, size - 1) == 0);
    CHECK(WriteNetMessage(message, size, sent, length - 1) == 0 && WriteNetMessage(message, size - 1, sent, (int)sizeof(sent)) == 0);
}

static void AddNumber(Bytes &bytes, unsigned int value, int size)
{
    for (int shift = 8 * (size - 1); shift >= 0; shift -= 8)
        bytes.push_back((unsigned char)(value >> shift));
}

static void TestNetMessages()
{
    const int loaded[2] = { NET_MESSAGE_LOADED, -2 };
    CheckMessage(loaded, sizeof(loaded), { 5, 0xff, 0xff, 0xff, 0xfe });
    const int small[] = { NET_MESSAGE_ALL_FINISHED, NET_MESSAGE_PREPARE_RACE, NET_MESSAGE_SYNC_PULSE, NET_MESSAGE_GAME_OVER, NET_MESSAGE_NEXT_RACE,
                          NET_MESSAGE_SAME_RACE, NET_MESSAGE_SEND_AGAIN };
    const unsigned char smallSent[] = { 6, 7, 9, 11, 12, 13, 14 };
    for (int i = 0; i < 7; i++) {
        const int message[2] = { small[i], 0x12345678 };
        CheckMessage(message, sizeof(message), { smallSent[i], 0x12, 0x34, 0x56, 0x78 });
    }

    sPacket_ChatMessage chat;
    Bytes expected = { 1 };
    chat.type = NET_MESSAGE_CHAT;
    for (int i = 0; i < 0x18; i++)
        AddNumber(expected, chat.text[i] = (unsigned short)(0x4100 + i), 2);
    CheckMessage(&chat, sizeof(chat), expected);

    sPacket_NameData name;
    expected = { 4 };
    name.type = NET_MESSAGE_NAME;
    for (int i = 0; i < 10; i++)
        AddNumber(expected, name.name.name[i] = (unsigned short)(0x2000 + i), 2);
    name.direct = 1;
    AddNumber(expected, 1, 4);
    CheckMessage(&name, sizeof(name), expected);

    sPacket_MinifigData minifig;
    minifig.type = NET_MESSAGE_MINIFIG;
    minifig.minifig = sCharacterInfo(1, -1, 0x102, 4);
    minifig.direct = 0;
    CheckMessage(&minifig, sizeof(minifig), { 3, 0, 0, 0, 1, 0xff, 0xff, 0xff, 0xff, 0, 0, 1, 2, 0, 0, 0, 4, 0, 0, 0, 0 });

    sPacket_CarData car;
    expected = { 2 };
    car.type = NET_MESSAGE_CAR;
    AddNumber(expected, (unsigned int)(car.car.m_lead = 36), 4);
    AddNumber(expected, (unsigned int)(car.car.m_f04 = 2), 4);
    AddNumber(expected, (unsigned int)(car.car.m_f08 = 3), 4);
    car.car.m_boundsMin = Vector(-1.0f, 0.5f, 2.0f);
    car.car.m_boundsMax = Vector(1.0f, 1.0f, 1.0f);
    for (unsigned int bits : { 0xbf800000u, 0x3f000000u, 0x40000000u, 0x3f800000u, 0x3f800000u, 0x3f800000u })
        AddNumber(expected, bits, 4);
    for (int i = 0; i < 36; i++) {
        car.car.m_bricks[i].pos = Vector(1.0f, -2.0f, 0.0f);
        for (unsigned int bits : { 0x3f800000u, 0xc0000000u, 0u })
            AddNumber(expected, bits, 4);
        AddNumber(expected, (unsigned int)(car.car.m_bricks[i].uniqueId = i * 1000), 4);
        AddNumber(expected, (unsigned int)(car.car.m_bricks[i].rotation = i & 3), 4);
    }
    car.direct = 1;
    AddNumber(expected, 1, 4);
    CheckMessage(&car, sizeof(car), expected);

    sPacket_RaceStarting start = {};
    start.m_type = NET_MESSAGE_START_RACE;
    start.m_gameMode = 2;
    start.m_ids[7] = 0x01020304;
    start.m_entryC[9] = 5;
    start.m_inputDelay = 6;     // nobody uses it, but it is on its way
    start.m_time = 0xfffffffeu;
    start.m_catchUp = 7;
    start.m_numComputers = 3;
    start.m_strength = 2;
    expected = { 8 };
    for (int i = 1; i < 50; i++)
        AddNumber(expected, i == 1 ? 2u : i == 13 ? 0x01020304u : i == 44 ? 5u : i == 45 ? 6u : i == 46 ? 0xfffffffeu : i == 47 ? 7u : i == 48 ? 3u : i == 49 ? 2u : 0u, 4);
    CheckMessage(&start, sizeof(start), expected);

    start.m_type = NET_MESSAGE_RACE_INFO;
    expected[0] = 15;
    CheckMessage(&start, sizeof(start), expected);

    const int answer[2] = { NET_MESSAGE_PING_RESPONSE, 0x01020304 };
    CheckMessage(answer, sizeof(answer), { 16, 1, 2, 3, 4 });

    // What no version of the game sends.
    unsigned char bytes[16] = {};
    const int unknown[2] = { 0x7f, 0 };
    CHECK(WriteNetMessage(unknown, sizeof(unknown), bytes, sizeof(bytes)) == 0 && WriteNetMessage(unknown, 3, bytes, sizeof(bytes)) == 0);
    for (int type : { 0, 10, 17, 127, 130, 131, 132, 133, 255 }) {
        unsigned char come[16];
        bytes[0] = (unsigned char)type;
        CHECK(ReadNetMessage(bytes, 5, come, sizeof(come)) == 0 && ReadNetMessage(bytes, 0, come, sizeof(come)) == 0);
    }
}

// Computers in a network game, all in this program, with real packets.
struct cNetComputer {
    struct sTaken {
        int   sender;
        Bytes message;
    };
    cNetworkManager     network;
    std::vector<sTaken> taken;
    static unsigned int sDataSum;

    cNetComputer()
    {
        network.Initialise(Take, REACH_THIS_COMPUTER, [] { return sDataSum; });
    }
    void Update()
    {
        sUpdating = this;
        network.Update();
    }
    std::vector<int> List() const
    {
        int ids[8], count;
        network.GetActiveGameIDs(ids, count);
        return std::vector<int>(ids, ids + count);
    }

    static thread_local cNetComputer *sUpdating;

private:
    static void Take(void *message, int size, int sender)
    {
        const unsigned char *bytes = (const unsigned char *)message;
        sUpdating->taken.push_back({ sender, Bytes(bytes, bytes + size) });
    }
};
thread_local cNetComputer *cNetComputer::sUpdating;
unsigned int cNetComputer::sDataSum = 5;

// Updates all of them until it is as wanted. Real packets need a moment; a busy computer may take longer, so the limit is far away.
template <class tDone> static bool UpdateUntil(std::initializer_list<cNetComputer *> computers, tDone isDone)
{
    for (int i = 0; i < 5000; i++) {
        for (cNetComputer *computer : computers)
            computer->Update();
        if (isDone())
            return true;
        PlatformSleep(1);
    }
    return false;
}

static int FindGame(cNetComputer &computer, const char *name)
{
    cNetworkSessionDescription list[16];
    int count = 16;
    computer.network.GetSessions(list, count);
    for (int i = 0; i < count; i++) {
        if (strcmp(list[i].name, name) == 0)
            return i;
    }
    return -1;
}

static int Transmit(cNetComputer &computer, int number, int type, int dest)
{
    const int message[2] = { NET_MESSAGE_SEND_AGAIN, number };
    unsigned char bytes[sizeof(message)];
    unsigned int tracker;
    memcpy(bytes, message, sizeof(message));
    return computer.network.TransmitMessage(bytes, sizeof(bytes), type, dest, tracker);
}

// Whether they are good cannot be seen, but a buffer that is only filled in part can.
static void TestRandomBytes()
{
    const int SIZE = 1000;
    unsigned char bytes[SIZE + 1] = {}, seen[SIZE] = {};
    for (int round = 0; round < 8; round++) {
        PlatformRandomBytes(bytes, SIZE);
        for (int i = 0; i < SIZE; i++)
            seen[i] |= bytes[i];
    }
    int empty = 0;
    for (unsigned char byte : seen)
        empty += byte == 0;
    CHECK(empty == 0 && bytes[SIZE] == 0);
    PlatformRandomBytes(bytes, 0);
    CHECK(PlatformRandomNumber() != PlatformRandomNumber() || PlatformRandomNumber() != PlatformRandomNumber());
}

// A packet counts from when it came, not from when the game looks for it.
static void TestNetInbox()
{
    cPlatformSocket *const socket = PlatformOpenSocket(0, REACH_THIS_COMPUTER);
    CHECK(socket != 0);
    if (socket == 0)
        return;
    const sPlatformAddress here = PlatformThisComputer(PlatformSocketPort(socket));
    cNetInbox inbox;
    inbox.Start(socket);
    sPlatformAddress from;
    unsigned char packet[PLATFORM_PACKET_SIZE];
    unsigned int cameAt = 0;
    CHECK(inbox.Take(from, packet, cameAt) == -1);
    // On an overloaded computer the thread that receives may get its turn too late, so there are several tries.
    bool isInTime = false;
    for (int round = 0; round < 10 && !isInTime; round++) {
        for (unsigned char i = 0; i < 20; i++)
            CHECK(PlatformSendPacket(socket, here, &i, 1));
        PlatformSleepUntil(PlatformTicks() + PlatformTicksPerSecond() / 2);
        const unsigned int lookedAt = PlatformMilliseconds();
        isInTime = true;
        for (unsigned char i = 0; i < 20; i++) {
            int size = -1;
            for (int tries = 0; tries < 100 && (size = inbox.Take(from, packet, cameAt)) < 0; tries++)
                inbox.Wait(100);
            CHECK(size == 1 && packet[0] == i && from == here);
            isInTime = isInTime && (int)(lookedAt - cameAt) > 100;
        }
    }
    CHECK(isInTime);
    CHECK(inbox.Take(from, packet, cameAt) == -1);
    CHECK(PlatformSendPacket(socket, here, "abc", 3));
    int size = -1;
    for (int i = 0; i < 100 && size < 0; i++) {
        inbox.Wait(100);
        size = inbox.Take(from, packet, cameAt);
    }
    CHECK(size == 3 && memcmp(packet, "abc", 3) == 0);
    inbox.Wait(1);                      // nothing comes
    inbox.Stop();
    CHECK(inbox.Take(from, packet, cameAt) == -1);
    inbox.Start(socket);                // again, as for the next game
    inbox.Stop();
    PlatformCloseSocket(socket);
}

static void TestNetworkManager()
{
    cNetworkManager off;
    int ids[8], count = 7;
    unsigned int tracker;
    const unsigned char nothing[8] = {};
    off.GetActiveGameIDs(ids, count);
    CHECK(count == 0 && off.Update() == 0 && off.CreateSession(nothing) == 0 && off.EnumerateSessions() == 0 && off.ConnectToSession(0) == 0);
    CHECK(off.TransmitMessage(nothing, 8, 0xb, 0, tracker) == TRANSMIT_FAILED && off.GetConnectionStatus() == 0);
    off.CloseClient();

    // Other tests on this computer may have games open: ours has a name of its own.
    char name[24];
    snprintf(name, sizeof(name), "Test %08x", PlatformRandomNumber());
    // Before the computers, which use them to the end, as in the game.
    std::vector<cController> hostControllers(3, cController(0)), clientControllers(3, cController(0)), otherControllers(3, cController(0));
    cNetComputer host, client, other;
    bool isOpen = false;
    for (int i = 0; i < 6000 && !isOpen; i++) {        // other tests may have all four ports
        isOpen = host.network.CreateSession((const unsigned char *)name) != 0;
        if (!isOpen)
            PlatformSleep(10);
    }
    CHECK(isOpen && host.network.GetConnectionStatus() == 2 && !host.network.IsServerReady());
    CHECK(UpdateUntil({ &host }, [&] { return host.List() == std::vector<int>({ 1 }); }));
    CHECK(host.network.GetLocalPlayerGameID() == 1 && host.network.GetHostPlayerGameID() == 1);

    // Found only once it is ready.
    CHECK(client.network.EnumerateSessions() && other.network.EnumerateSessions());
    for (int i = 0; i < 50; i++) {
        UpdateUntil({ &host, &client, &other }, [] { return true; });
        PlatformSleep(1);
    }
    CHECK(FindGame(client, name) == -1);
    host.network.ServerIsReady(1);
    CHECK(UpdateUntil({ &host, &client, &other }, [&] { return FindGame(client, name) != -1 && FindGame(other, name) != -1; }));
    CHECK(client.network.GetConnectionStatus() == 0 && client.network.ConnectToSession(99) == 0);

    // Only at one address: with the usual ports, with a port, and where nobody is.
    {
        cNetComputer seeker;
        const auto isFoundAt = [&](const char *address) {
            seeker.network.SearchOnlyAt(address);
            CHECK(seeker.network.EnumerateSessions());
            CHECK(FindGame(seeker, name) == -1);
            return UpdateUntil({ &host, &seeker }, [&] { return FindGame(seeker, name) != -1; });
        };
        CHECK(isFoundAt("127.0.0.1") && isFoundAt("localhost") && isFoundAt(""));
        cPlatformSocket *const own = PlatformOpenSocket(0, REACH_THIS_COMPUTER);
        if (own != nullptr && PlatformSendPacket(own, { { 0, 0, 0, 1 }, 0, PlatformSocketPort(own) }, "", 0))     // this computer has IPv6
            CHECK(isFoundAt("::1") && isFoundAt("[::1]"));
        PlatformCloseSocket(own);
        int ports = 0;
        for (int port = 2302; port < 2306; port++) {
            char address[24];
            snprintf(address, sizeof(address), "127.0.0.1:%d", port);
            seeker.network.SearchOnlyAt(address);
            CHECK(seeker.network.EnumerateSessions());
            for (int i = 0; i < 100 && FindGame(seeker, name) == -1; i++) {
                UpdateUntil({ &host, &seeker }, [] { return true; });
                PlatformSleep(1);
            }
            ports += FindGame(seeker, name) != -1;
        }
        CHECK(ports == 1);
    }
    CHECK(client.network.EnumerateSessions() && UpdateUntil({ &host, &client }, [&] { return FindGame(client, name) != -1; }));
    CHECK(client.network.ConnectToSession(FindGame(client, name)) && client.network.GetConnectionStatus() == 1);
    CHECK(UpdateUntil({ &host, &client }, [&] { return client.List().size() == 2 && host.List().size() == 2; }));
    CHECK(other.network.ConnectToSession(FindGame(other, name)));
    CHECK(UpdateUntil({ &host, &client, &other }, [&] { return client.List().size() == 3 && other.List().size() == 3 && host.List().size() == 3; }));
    CHECK(client.network.GetConnectionStatus() == 2 && client.network.GetLocalPlayerGameID() == 2 && client.network.GetHostPlayerGameID() == 1);
    CHECK(other.network.GetLocalPlayerGameID() == 3 && other.network.GetHostPlayerGameID() == 1);

    // Somebody with other race data finds the game, but gets no place in it and hears why.
    {
        cNetComputer stranger;
        cNetComputer::sDataSum = 6;
        CHECK(stranger.network.EnumerateSessions());
        cNetComputer::sDataSum = 5;
        CHECK(UpdateUntil({ &host, &stranger }, [&] { return FindGame(stranger, name) != -1; }) && stranger.network.GetEnd() == NET_END_NONE);
        CHECK(stranger.network.ConnectToSession(FindGame(stranger, name)));
        CHECK(UpdateUntil({ &host, &stranger }, [&] { return stranger.network.GetConnectionStatus() == 0; }) && stranger.network.GetEnd() == NET_END_OTHER_DATA);
        CHECK(host.List().size() == 3);
    }

    // All ways of naming who gets a message. The second digit of a message is the first one who sent it.
    CHECK(Transmit(host, 10, 0xb, 0) == TRANSMIT_SENT && Transmit(client, 20, 0x4b, 0) == TRANSMIT_SENT && Transmit(client, 21, 0x13, 0) == TRANSMIT_SENT);
    CHECK(Transmit(host, 11, 0x13, 0) == TRANSMIT_SENT && Transmit(client, 22, 3, 3) == TRANSMIT_SENT && Transmit(client, 23, 3, 2) == TRANSMIT_SENT);
    CHECK(Transmit(host, 12, 3, 9) == TRANSMIT_FAILED && Transmit(host, 13, 3, 0) == TRANSMIT_FAILED);
    CHECK(host.network.TransmitMessage(nothing, 8, 0xb, 0, tracker) == TRANSMIT_FAILED);
    CHECK(UpdateUntil({ &host, &client, &other }, [&] { return host.taken.size() >= 4 && client.taken.size() >= 2 && other.taken.size() >= 3; }));
    const auto Got = [](const cNetComputer &computer, int number) {
        const int message[2] = { NET_MESSAGE_SEND_AGAIN, number };
        int times = 0;
        for (const cNetComputer::sTaken &taken : computer.taken)
            times += taken.message.size() == sizeof(message) && memcmp(taken.message.data(), message, sizeof(message)) == 0 && taken.sender == number / 10;
        return times == 1;
    };
    CHECK(host.taken.size() == 4 && Got(host, 10) && Got(host, 11) && Got(host, 20) && Got(host, 21));
    CHECK(client.taken.size() == 2 && Got(client, 10) && Got(client, 23));
    CHECK(other.taken.size() == 3 && Got(other, 10) && Got(other, 20) && Got(other, 22));

    // Inputs only count in a race, and the game does not get them.
    host.taken.clear();
    const unsigned char forged[] = { 132, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1 };
    CHECK(client.network.TransmitMessage(forged, sizeof(forged), 3, 1, tracker) == TRANSMIT_FAILED);

    // More than a connection takes at once. Nothing gets lost, and nothing overtakes.
    host.taken.clear();
    for (int i = 0; i < 1000; i++)
        CHECK(Transmit(client, 1000 + i, i % 2 == 0 ? 3 : 0x4b, 1) == TRANSMIT_SENT);
    CHECK(UpdateUntil({ &host, &client, &other }, [&] { return host.taken.size() == 1000; }));
    for (int i = 0; i < (int)host.taken.size(); i++) {
        int message[2];
        memcpy(message, host.taken[(size_t)i].message.data(), sizeof(message));
        CHECK(message[1] == 1000 + i);
    }

    // While a level loads the connection goes on, but the messages wait until it is there.
    host.taken.clear();
    CHECK(Transmit(client, 77, 3, 1) == TRANSMIT_SENT);
    for (int i = 0; i < 50; i++) {
        client.network.Update();
        host.network.KeepAlive();
        PlatformSleep(1);
    }
    CHECK(host.taken.empty() && UpdateUntil({ &host, &client, &other }, [&] { return host.taken.size() == 1; }));

    // One leaves, then the host.
    client.network.CloseClient();
    CHECK(client.List().empty() && client.network.GetConnectionStatus() == 0);
    const unsigned int leftAt = PlatformMilliseconds();
    const bool isSeen = UpdateUntil({ &host, &other }, [&] { return host.List().size() == 2 && other.List().size() == 2; });
    CHECK(isSeen);
    if (!isSeen)
        printf("After %u ms the host knows %d players, the other guest %d\n", PlatformMilliseconds() - leftAt, (int)host.List().size(), (int)other.List().size());
    CHECK(host.List() == std::vector<int>({ 1, 3 }));
    host.network.CloseServer();
    CHECK(UpdateUntil({ &other }, [&] { return other.network.GetConnectionStatus() == 0 && other.List().empty(); }));
    CHECK(other.network.GetHostPlayerGameID() == 1);        // cNetworkControl recognises the host by it afterwards
}

// During a race: one leaves, then the host. Each computer only looks after itself here, and waits for the steps in between.
static void TestLeavingARace()
{
    char name[24];
    snprintf(name, sizeof(name), "Race %08x", PlatformRandomNumber());
    // Before the computers, which use them to the end, as in the game.
    std::vector<cController> controllers[3] = { std::vector<cController>(3, cController(0)), std::vector<cController>(3, cController(0)), std::vector<cController>(3, cController(0)) };
    cNetComputer host, leaver, other;
    cNetComputer *const computers[3] = { &host, &leaver, &other };
    bool isOpen = false;
    for (int i = 0; i < 6000 && !isOpen; i++) {        // other tests may have all four ports
        isOpen = host.network.CreateSession((const unsigned char *)name) != 0;
        if (!isOpen)
            PlatformSleep(10);
    }
    CHECK(isOpen);
    host.network.ServerIsReady(1);
    for (int i = 1; i < 3; i++) {
        cNetComputer &computer = *computers[i];
        CHECK(computer.network.EnumerateSessions() && UpdateUntil({ &host, &computer }, [&] { return FindGame(computer, name) != -1; }));
        CHECK(computer.network.ConnectToSession(FindGame(computer, name)));
        CHECK(UpdateUntil({ &host, &leaver, &other }, [&] {        // those who were there before, too
            return std::all_of(computers, computers + i + 1, [&](cNetComputer *one) { return one->List().size() == (size_t)i + 1; });
        }));
    }

    const auto Wait = [&](size_t i, unsigned int step) {
        cNetComputer::sUpdating = computers[i];
        computers[i]->network.ReadStep(&controllers[i][i], step);
        return !computers[i]->network.HasLeft((int)i + 1, step);
    };
    const int ids[4] = { 3, 1, 2, 9 };                      // in the order of the race; the last one has gone before it
    for (size_t i = 0; i < 3; i++) {
        for (size_t player = 0; player < 3; player++) {
            computers[i]->network.RegisterController((int)player + 1, &controllers[i][player]);
            CHECK(controllers[i][player].f178 == (player != i));
        }
        CHECK(!computers[i]->network.IsRacing(&controllers[i][i]));
    }
    for (unsigned int race = 7; race < 9; race++) {         // steps of the race before do not count in the next one
        for (cNetComputer *computer : computers)
            computer->network.BeginControlData(race, ids, 4);
        for (const size_t i : { (size_t)1, (size_t)2, (size_t)0 }) {
            computers[i]->network.SetBroadcastingControlData(1);
            CHECK(computers[i]->network.IsRacing(&controllers[i][0]));
        }
        for (unsigned int step = 0; step < 40; step++) {
            for (size_t i = 0; i < 3; i++) {
                CHECK(Wait(i, step) && computers[i]->network.HasLeft(9, step));
                for (int id = 1; id <= 3; id++)
                    CHECK(!computers[i]->network.HasLeft(id, step));
            }
        }
        CHECK(!host.network.HasLeft(9, 5000));              // that step is not there yet
        if (race == 7) {
            for (cNetComputer *computer : computers)
                computer->network.SetBroadcastingControlData(0);
        }
    }

    // The same step is the first one without a player for all.
    leaver.network.CloseClient();
    CHECK(controllers[1][0].f178 == 0 && leaver.List().empty());
    unsigned int first[3] = {};
    for (unsigned int step = 40; step < 100; step++) {
        for (const size_t i : { (size_t)0, (size_t)2 }) {
            CHECK(Wait(i, step));
            if (first[i] == 0 && computers[i]->network.HasLeft(2, step))
                first[i] = step;
            CHECK((first[i] != 0) == computers[i]->network.HasLeft(2, step) && !computers[i]->network.HasLeft(1, step) && !computers[i]->network.HasLeft(3, step));
        }
    }
    CHECK(first[0] != 0 && first[0] == first[2]);
    CHECK(UpdateUntil({ &host, &other }, [&] { return host.List() == std::vector<int>({ 1, 3 }) && other.List().size() == 2; }));

    // The program is to end while it waits: it stops at once, and does not wait for anything else.
    static int timesAsked;
    timesAsked = 0;
    host.network.SetHeldCallback([] { return ++timesAsked < 3 ? 1 : 0; });
    Wait(0, 5000);
    CHECK(timesAsked == 3);
    Wait(0, 5001);
    CHECK(timesAsked == 3);
    host.network.SetHeldCallback(nullptr);

    // Without the host the race goes on alone, and at once.
    host.network.CloseServer();
    CHECK(UpdateUntil({ &other }, [&] { return other.network.GetConnectionStatus() == 0 && other.List() == std::vector<int>({ 3 }); }));
    for (unsigned int step = 100; step < 5000; step++)
        CHECK(Wait(2, step));
    CHECK(other.network.HasLeft(1, 4999) && other.network.HasLeft(2, 4999) && other.network.GetLocalPlayerGameID() == 3);
    CHECK(controllers[2][0].f178 == 1);
    other.network.SetBroadcastingControlData(0);
    CHECK(controllers[2][0].f178 == 0 && controllers[2][1].f178 == 0 && other.List() == std::vector<int>({ 3 }) && !other.network.IsRacing(&controllers[2][2]));
}

static sBrickCreationWrapper MakeCar(int number)
{
    sBrickCreationWrapper car = {};
    car.m_lead = number + 1;
    car.m_f04 = 0x13;
    car.m_f08 = number;
    car.m_boundsMin = Vector(-1.0f, 0.0f, -2.0f);
    car.m_boundsMax = Vector(1.0f, 1.0f, (float)number);
    for (int i = 0; i < 36; i++) {
        car.m_bricks[i].pos = Vector((float)number, (float)i, 0.5f);
        car.m_bricks[i].uniqueId = number * 10 + i;
        car.m_bricks[i].rotation = i & 3;
    }
    return car;
}

// As the others get it: what is in the unused bricks is not sent.
static sBrickCreationWrapper MakeSentCar(int number)
{
    sBrickCreationWrapper car = MakeCar(number);
    for (int i = car.m_lead; i < 36; i++) {
        car.m_bricks[i].pos = Vector(0.0f, 0.0f, 0.0f);
        car.m_bricks[i].uniqueId = car.m_bricks[i].rotation = 0;
    }
    return car;
}

// The values that a message from outside may have, at their edges.
static void TestNetValues()
{
    const auto Car = [](void (*change)(sBrickCreationWrapper &)) {
        sBrickCreationWrapper car = MakeCar(3);
        change(car);
        return IsNetCarUsable(car);
    };
    CHECK(Car([](sBrickCreationWrapper &) {}));
    CHECK(Car([](sBrickCreationWrapper &car) { car.m_lead = 36; }) && !Car([](sBrickCreationWrapper &car) { car.m_lead = 37; }));
    CHECK(Car([](sBrickCreationWrapper &car) { car.m_lead = 1; }) && !Car([](sBrickCreationWrapper &car) { car.m_lead = 0; }));
    CHECK(!Car([](sBrickCreationWrapper &car) { car.m_lead = -1; }));
    CHECK(Car([](sBrickCreationWrapper &car) { car.m_f08 = 40; }) && !Car([](sBrickCreationWrapper &car) { car.m_f08 = 41; }));
    CHECK(!Car([](sBrickCreationWrapper &car) { car.m_f08 = -1; }) && Car([](sBrickCreationWrapper &car) { car.m_f04 = 2; car.m_f08 = -1; }));
    CHECK(Car([](sBrickCreationWrapper &car) { car.m_bricks[3].uniqueId = 0x1ff; }) && !Car([](sBrickCreationWrapper &car) { car.m_bricks[3].uniqueId = 0x200; }));
    CHECK(!Car([](sBrickCreationWrapper &car) { car.m_bricks[0].uniqueId = -1; }) && Car([](sBrickCreationWrapper &car) { car.m_bricks[4].uniqueId = -1; }));
    CHECK(!Car([](sBrickCreationWrapper &car) { car.m_bricks[1].rotation = 4; }) && !Car([](sBrickCreationWrapper &car) { car.m_bricks[1].rotation = -1; }));
    CHECK(!Car([](sBrickCreationWrapper &car) { car.m_bricks[1].pos.y = NAN; }) && !Car([](sBrickCreationWrapper &car) { car.m_bricks[1].pos.z = -INFINITY; }));
    CHECK(!Car([](sBrickCreationWrapper &car) { car.m_boundsMin.x = NAN; }) && !Car([](sBrickCreationWrapper &car) { car.m_boundsMax.z = 2000.0f; }));

    CHECK(IsNetMinifigUsable(sCharacterInfo(4, 5, 6, 7), 5, 6, 7, 8) && IsNetMinifigUsable(sCharacterInfo(0, 0, 0, 0), 5, 6, 7, 8));
    CHECK(!IsNetMinifigUsable(sCharacterInfo(5, 0, 0, 0), 5, 6, 7, 8) && !IsNetMinifigUsable(sCharacterInfo(0, 6, 0, 0), 5, 6, 7, 8));
    CHECK(!IsNetMinifigUsable(sCharacterInfo(0, 0, 7, 0), 5, 6, 7, 8) && !IsNetMinifigUsable(sCharacterInfo(0, 0, 0, 8), 5, 6, 7, 8));
    CHECK(!IsNetMinifigUsable(sCharacterInfo(-1, 0, 0, 0), 5, 6, 7, 8) && !IsNetMinifigUsable(sCharacterInfo(0, -1, 0, 0), 5, 6, 7, 8));

    const auto Race = [](int mode, int world, int track, int laps, int entries, int lastLaps) {
        sPacket_RaceStarting race = {};
        race.m_gameMode = mode;
        race.m_raceSetting27f4 = world;
        race.m_raceSetting27f8 = track;
        race.m_laps = laps;
        race.m_numEntries = entries;
        for (int i = 0; i < 10; i++) {
            race.m_entryA[i] = 4;
            race.m_entryB[i] = 5;
            race.m_entryC[i] = i == 9 ? lastLaps : 1;
        }
        return IsNetRaceUsable(race);
    };
    CHECK(Race(0, 0, 1, 1, 0, 0) && Race(3, 4, 5, 99, 77, 0) && Race(2, 1, 1, 3, 10, 5) && Race(2, 1, 1, 3, 9, 0));
    CHECK(!Race(1, 0, 1, 1, 0, 0) && !Race(4, 0, 1, 1, 0, 0) && !Race(0, 5, 1, 1, 0, 0) && !Race(0, -1, 1, 1, 0, 0));
    CHECK(!Race(0, 0, 0, 1, 0, 0) && !Race(0, 0, 6, 1, 0, 0) && !Race(0, 0, 1, 0, 0, 0) && !Race(0, 0, 1, 100, 0, 0));
    CHECK(!Race(2, 1, 1, 3, 10, 0) && !Race(2, 1, 1, 3, 11, 5) && !Race(2, 1, 1, 3, 0, 5));

    const auto Start = [](void (*change)(sPacket_RaceStarting &)) {
        sPacket_RaceStarting start = {};
        start.m_raceSetting27f8 = start.m_laps = start.m_catchUp = 1;
        start.m_numPlayers = 8;
        for (int i = 0; i < 8; i++)
            start.m_ids[i] = 7 - i;
        change(start);
        return IsNetStartUsable(start);
    };
    CHECK(Start([](sPacket_RaceStarting &) {}) && Start([](sPacket_RaceStarting &start) { start.m_catchUp = 0; }));
    CHECK(!Start([](sPacket_RaceStarting &start) { start.m_numPlayers = 9; }) && !Start([](sPacket_RaceStarting &start) { start.m_numPlayers = 0; }));
    CHECK(!Start([](sPacket_RaceStarting &start) { start.m_ids[7] = 7; }) && Start([](sPacket_RaceStarting &start) { start.m_ids[7] = 7; start.m_numPlayers = 7; }));
    CHECK(Start([](sPacket_RaceStarting &start) { start.m_strength = NET_STRENGTH_HARD; }) && !Start([](sPacket_RaceStarting &start) { start.m_strength = NET_STRENGTHS; })
          && !Start([](sPacket_RaceStarting &start) { start.m_strength = -1; }));
    CHECK(!Start([](sPacket_RaceStarting &start) { start.m_catchUp = 2; }) && !Start([](sPacket_RaceStarting &start) { start.m_laps = 0; }));

    CHECK(!Start([](sPacket_RaceStarting &start) { start.m_numComputers = MOST_RACERS - start.m_numPlayers + 1; })
          && !Start([](sPacket_RaceStarting &start) { start.m_numComputers = -1; }));
    CHECK(Start([](sPacket_RaceStarting &start) { start.m_numPlayers = 2; start.m_numComputers = MOST_RACERS - 2; }));
    CHECK(!Start([](sPacket_RaceStarting &start) { start.m_numPlayers = 2; start.m_numComputers = 6; start.m_gameMode = 3; }));

    const std::unique_ptr<sUniqueBlockData[]> blocks(new sUniqueBlockData[40]);
    const auto Known = [&](int count, int chassis, int other) {
        const sBrickCreationWrapper car = MakeCar(3);
        for (size_t i = 0; i < 40; i++)
            blocks[i].type = 1;
        for (int i = 0; i < car.m_lead; i++)
            blocks[(size_t)car.m_bricks[i].uniqueId].type = i == car.m_lead - 1 ? chassis : other;
        return HasNetCarKnownBlocks(car, blocks.get(), count);
    };
    CHECK(Known(34, 0, 5) && !Known(34, 1, 5) && !Known(34, 0, 0) && !Known(33, 0, 5));      // the last brick has block 33

    unsigned short text[6] = { 'A', '~', 0x20ac, 0xff, 10, 'B' };
    CleanNetText(text, 6);
    unsigned short shortText[5] = { 'A', 0, '~', 'B', 'C' };
    CleanNetText(shortText, 5);
    CHECK(shortText[0] == 'A' && shortText[1] == 0 && shortText[2] == 0 && shortText[3] == 0 && shortText[4] == 0);
    CHECK(text[0] == 'A' && text[1] == '?' && text[2] == '?' && text[3] == 0xff && text[4] == '?' && text[5] == 0);

    // A name for the list of games: whatever its length, it stays inside.
    unsigned short shown[6] = { 1, 1, 1, 1, 1, 1 };
    CleanNetName("~a\nbcdef", shown, 5);
    CHECK(shown[0] == '?' && shown[1] == 'a' && shown[2] == '?' && shown[3] == 'b' && shown[4] == 0 && shown[5] == 1);
    CleanNetName("x", shown, 5);
    CHECK(shown[0] == 'x' && shown[1] == 0 && shown[2] == '?');

    cPacketTracker *tracker = new cPacketTracker();
    for (int i = 0; i < 200; i++)
        CHECK(tracker->GetTracker() != nullptr);
    delete tracker;
}

// A computer in the lobby. The game keeps its network, its race and its names in single places, so each one puts its own there first.
struct cLobbyComputer {
    cNetworkManager network;
    cNetworkControl control;
    sPlayerName     name;
    int             number;
    static int      messages;       // that have come, at all computers
    bool            hasStarted = false, hasClosedMenu = false, hasBadCar = false;
    sRaceData       race;           // as it was then

    cLobbyComputer(const char *letters, int seed)
        : control(MakeInit()), name(letters), number(seed)
    {
        network.Initialise(Take, REACH_THIS_COMPUTER, [] { return 9u; });
        control.m_initialised = 7;
        control.ClearNetPlayerData();
    }
    ~cLobbyComputer() { network.Shutdown(); }
    static void Take(void *message, int size, int sender)
    {
        messages++;
        MessageHandlerPassthrough(message, size, sender);
    }
    static sInitNetworkControl *MakeInit()
    {
        static sInitNetworkControl init(sInitCObject(cObjectControl(1), String24("Lobby test"), String24("")));
        return &init;
    }
    void Use()
    {
        gpNetworkManager = &network;
        gTheGameManager.m_networkControl = &control;
        if (gTheGameManager.m_menuMgr != 0) {       // in the lobby
            gTheGameManager.m_menuMgr->m_depth = 1;
            gTheGameManager.m_menuMgr->m_stack[0].type = 0x17;
            gTheGameManager.m_menuMgr->m_stack[0].isRoot = 1;
            gTheGameManager.m_menuMgr->m_stack[0].item = 0;
            gTheGameManager.m_menuMgr->m_nextMenu = 0x17;
            gTheGameManager.m_menuMgr->m_pendingAction = 0;
        }
        gpGameData->m_names[0] = name;
        gpRaceData->m_players[0].m_carData = MakeCar(number);
        if (hasBadCar)
            gpRaceData->m_players[0].m_carData.m_lead = 37;
        gpRaceData->m_players[0].m_character = sCharacterInfo(number, number + 1, number + 2, number + 3);
        gpRaceData->m_mode = 0;
        gpRaceData->m_storyActive = 1;
        gpRaceData->m_catchUp = 0;
        gpGameData->m_iA4 = number == 1;        // only the host has this option on
        gpRaceData->m_gameMode = 2;
        gpRaceData->m_world = 1;
        gpRaceData->m_track = 2;
        gpRaceData->m_numLeagueRaces = 3;
        for (int i = 0; i < 3; i++) {
            gpRaceData->m_leagueKind[i] = i;
            gpRaceData->m_leagueTrack[i] = i + 1;
            gpRaceData->m_leagueLaps[i] = i + 2;
        }
    }
    void Update()
    {
        Use();
        network.Update();
        if (!hasStarted && (control.m_serverState == 5 || control.m_clientState == 7)) {
            hasStarted = true;
            hasClosedMenu = gTheGameManager.m_menuMgr->m_depth == 1 && gTheGameManager.m_menuMgr->m_nextMenu == -1 && gTheGameManager.m_menuMgr->m_pendingAction == 1;
            race = *gpRaceData;
        }
        control.m_tracker.UpdateTrackers();
        if (control.m_netMode == 1)
            control.ProcessServer(0.25f);
        else
            control.ProcessClient(0.25f);
    }
    void Join(const char *game)
    {
        Use();
        for (int i = 0; i < control.m_numServers; i++) {
            if (strcmp(control.m_serverList[i].name, game) == 0) {
                network.CancelSessionEnumeration();
                CHECK(network.ConnectToSession(i));
                control.m_clientState = 2;
                return;
            }
        }
        CHECK(false);
    }
    bool Sees(const char *game) const
    {
        for (int i = 0; i < control.m_numServers; i++) {
            if (strcmp(control.m_serverList[i].name, game) == 0)
                return true;
        }
        return false;
    }
    bool Knows(const cLobbyComputer &other)
    {
        const int idx = control.FindPlayer(other.network.GetLocalPlayerGameID());
        if (idx == -1)
            return false;
        const sNetPlayer &player = control.m_players[idx];
        const sBrickCreationWrapper car = &other == this ? MakeCar(other.number) : MakeSentCar(other.number);
        const sCharacterInfo &figure = player.m_character;
        // The names with the 0 at their end.
        return player.m_dataFlags == 7 && player.m_deathTime == 0xffffffffu && memcmp(player.m_name.name, other.name.name, 4 * sizeof(other.name.name[0])) == 0
            && memcmp(&player.m_carData, &car, sizeof(car)) == 0 && figure.head == other.number && figure.face == other.number + 1
            && figure.torso == other.number + 2 && figure.legs == other.number + 3;
    }
    bool HasLine(int fromEnd, const char *line)
    {
        const unsigned short *text = control.m_chat.GetChatLine(9 - fromEnd);
        while (*line != 0 && *text == (unsigned char)*line) {
            text++;
            line++;
        }
        return *line == 0 && *text == 0;
    }
    void Say(const char *text)
    {
        Use();
        for (; *text != 0; text++)
            control.m_chat.m_keyboard.WriteChar((unsigned char)*text);
        control.m_chat.m_keyboard.WriteChar(0x20ac);        // no font has it
        control.m_chat.m_keyboard.WriteChar(13);
    }
    template <typename tPacket> void Send(const tPacket &packet)
    {
        unsigned int tracker;
        unsigned char bytes[sizeof(tPacket)];
        memcpy(bytes, &packet, sizeof(packet));
        CHECK(network.TransmitMessage(bytes, sizeof(bytes), 0x4b, 0, tracker) == TRANSMIT_SENT);
    }
};

int cLobbyComputer::messages;

template <typename tDone> static bool UpdateLobby(const std::vector<cLobbyComputer *> &computers, tDone IsDone)
{
    for (int i = 0; i < 5000; i++) {
        for (cLobbyComputer *computer : computers)
            computer->Update();
        if (IsDone())
            return true;
        PlatformSleep(1);
    }
    return false;
}

// The host starts without somebody who holds up all others. `all` are not in a game; the first one hosts.
static void TestLatePlayers(const std::string &game, const std::vector<cLobbyComputer *> &all)
{
    cLobbyComputer &host = *all[0], &second = *all[1], &third = *all[2], &fourth = *all[3];
    host.Use();
    host.control.m_netMode = 1;
    bool isOpen = false;
    for (int i = 0; i < 6000 && !isOpen; i++) {
        isOpen = host.control.StartServer() != 0;
        if (!isOpen)
            PlatformSleep(10);
    }
    CHECK(isOpen);
    for (cLobbyComputer *computer : { &second, &third, &fourth }) {
        computer->Use();
        computer->control.m_netMode = 2;
        computer->control.StartClient();
    }
    CHECK(UpdateLobby(all, [&] { return host.control.m_serverState == 2 && second.Sees(game.c_str()) && third.Sees(game.c_str()) && fourth.Sees(game.c_str()); }));
    // The car of the fourth is not allowed, and it stays so however often the others ask.
    fourth.hasBadCar = true;
    for (cLobbyComputer *computer : { &second, &third, &fourth })
        computer->Join(game.c_str());
    CHECK(UpdateLobby(all, [&] {
        bool areThere = true;
        for (cLobbyComputer *computer : { &host, &second, &third }) {
            for (cLobbyComputer *other : { &host, &second, &third })
                areThere = areThere && computer->Knows(*other);
            const int idx = computer->control.FindPlayer(fourth.network.GetLocalPlayerGameID());
            areThere = areThere && idx != -1 && computer->control.m_players[idx].m_dataFlags == (NET_PART_NAME | NET_PART_MINIFIG);
        }
        return areThere && fourth.Knows(host) && fourth.control.m_clientState == 4;
    }));

    // A guest takes another car and figure, the host another track, and all others get them.
    for (const int change : { 1, -1 }) {
        third.number += change;
        third.Use();
        third.control.ShareMyself();
        CHECK(UpdateLobby(all, [&] { return host.Knows(third) && second.Knows(third) && fourth.Knows(third); }) && third.Knows(third));
    }
    host.Use();
    gpRaceData->m_leagueTrack[0] = 4;
    host.control.ShareRace();
    CHECK(UpdateLobby(all, [&] { return second.control.m_entryB[0] == 4 && third.control.m_entryB[0] == 4; }));
    host.Use();
    host.control.ShareRace();
    CHECK(UpdateLobby(all, [&] { return second.control.m_entryB[0] == 1 && third.control.m_entryB[0] == 1; }));
    second.Use();
    second.control.m_clientState = 5;           // the host has started, so it is too late
    CHECK(!second.control.CanChangeChoices());
    second.control.m_clientState = 4;
    CHECK(second.control.CanChangeChoices() && host.control.CanChangeChoices());

    const auto Prepare = [&] {
        for (cLobbyComputer *computer : all) {
            computer->Use();
            computer->hasStarted = false;
            computer->network.SetBroadcastingControlData(0);
        }
        host.control.m_serverState = 2;
        for (cLobbyComputer *computer : { &second, &third, &fourth })
            computer->control.m_clientState = 4;
        host.Use();
        host.control.ServerStartingPreRace();
    };
    // Far fewer steps than the host waits, however long each of them takes.
    const auto StaysAt = [&](const std::vector<cLobbyComputer *> &there, int state) {
        for (int i = 0; i < 50; i++) {
            UpdateLobby(there, [] { return true; });
            PlatformSleep(1);
        }
        return host.control.m_serverState == state;
    };
    const auto DoNotWaitLonger = [&] {
        host.Use();
        host.control.DismissLatePlayers(10000);
    };

    Prepare();
    CHECK(UpdateLobby(all, [&] { return host.control.m_serverState == 3 && second.control.m_clientState == 5 && third.control.m_clientState == 5; }));
    CHECK(StaysAt(all, 3) && host.control.m_numPlayers == 4);
    DoNotWaitLonger();
    CHECK(UpdateLobby({ &host, &second, &third }, [&] { return host.hasStarted && second.hasStarted && third.hasStarted; }));
    CHECK(host.race.m_numRacers == 3 && second.race.m_numRacers == 3 && third.race.m_numRacers == 3);

    // All data are there, but the third never says that it is ready.
    Prepare();
    CHECK(UpdateLobby({ &host, &second }, [&] { return host.control.m_serverState == 4 && host.control.CountReady() == 2; }));
    CHECK(StaysAt({ &host, &second }, 4) && host.control.m_numPlayers == 3);
    DoNotWaitLonger();
    CHECK(UpdateLobby({ &host, &second }, [&] { return host.hasStarted && second.hasStarted; }));
    CHECK(host.race.m_numRacers == 2 && second.race.m_numRacers == 2);

    // Nobody is left: no race, but the lobby, where others can join.
    Prepare();
    CHECK(UpdateLobby({ &host }, [&] { return host.control.m_serverState == 4; }) && !host.network.IsServerReady());
    DoNotWaitLonger();
    CHECK(UpdateLobby({ &host }, [&] { return host.control.m_serverState == 2; }));
    CHECK(StaysAt({ &host }, 2) && host.network.IsServerReady() && !host.hasStarted && host.control.m_numPlayers == 1);
    // A guest that had become the host looks for games again, and the list goes on.
    host.Use();
    host.control.StopServer();
    CHECK(host.control.m_netMode == 1);
    host.control.StartClient();
    host.control.m_timer = -1.0f;
    host.Update();
    CHECK(host.control.m_netMode == 2 && host.control.m_timer > 0.0f);
    host.control.RefreshServerList();
    CHECK(host.control.m_clientState == 1 && host.control.m_numServers == 0);
    for (cLobbyComputer *computer : all) {
        computer->Use();
        if (computer == &host)
            computer->control.StopServer();
        else
            computer->control.StopClient();
    }
}

// The race as every computer has it before it loads: the same but for who drives here.
static void TestStart(const std::string &game, const std::vector<cLobbyComputer *> &all)
{
    cLobbyComputer &host = *all[0], &late = *all[3];
    g_controlInterface->fieldC = 2;
    g_controlInterface->field8 = 30;
    sInitMenuManager menuInit(sInitCObject(cObjectControl(1), String24("Menu test"), String24("")));
    const std::unique_ptr<cMenuManager> menus(new cMenuManager(&menuInit));
    cTextString texts[14];
    for (int i = 0; i < 14; i++)
        menus->m_text[i] = &texts[i];
    cMenuManager *const oldMenus = gTheGameManager.m_menuMgr;
    gTheGameManager.m_menuMgr = menus.get();
    cLocalisationStringsManager strings;        // without any, so all are this one; there is no font to measure a longer one
    strings.defaultStr[0] = 0;
    cLocalisationStringsManager *const oldStrings = gOverlayManager.locMgr;
    gOverlayManager.locMgr = &strings;

    // The last one has only just come and has not sent anything yet.
    late.Join(game.c_str());
    CHECK(UpdateLobby(all, [&] { return host.control.m_numPlayers == 4 && late.control.m_clientState == 3; }));
    host.Use();
    host.control.ServerStartingPreRace();
    host.control.TimeAnswers(300);
    CHECK(UpdateLobby(all, [&] { return all[0]->hasStarted && all[1]->hasStarted && all[2]->hasStarted && all[3]->hasStarted; }));

    for (const sNetPlayer &player : host.control.m_players)
        CHECK(player.m_id == -1 || player.m_timerArmed == 0);
    CHECK(host.control.m_players[host.control.FindPlayer(host.network.GetLocalPlayerGameID())].m_timer == 0.0f);
    CHECK(host.control.m_frameCounter != 0);

    for (cLobbyComputer *computer : all) {
        const sRaceData &race = computer->race;
        CHECK(computer->hasClosedMenu && computer->control.m_frameCounter == host.control.m_frameCounter);
        CHECK(race.m_mode == 2 && race.m_storyActive == 0 && race.m_gameMode == 2 && race.m_catchUp == 1 && race.m_numRacers == 4);
        CHECK(race.m_world == 0 && race.m_track == 1 && race.m_numLaps == 2 && race.m_numLeagueRaces == 3 && race.m_leagueRace == 0);
        CHECK(race.m_leagueKind[2] == 2 && race.m_leagueTrack[2] == 3 && race.m_leagueLaps[2] == 4);
        int found = 0;
        for (int i = 0; i < 4; i++) {
            const sRacePlayerRecord &racer = race.m_players[i];
            CHECK(racer.m_unk04 == host.race.m_players[i].m_unk04 && racer.m_racerKind == 1 && racer.m_unk18 == 0);
            for (const cLobbyComputer *driver : all) {
                if (driver->network.GetLocalPlayerGameID() != racer.m_unk04)
                    continue;
                found++;
                const sBrickCreationWrapper car = driver == computer ? MakeCar(driver->number) : MakeSentCar(driver->number);
                CHECK(racer.m_control == (driver == computer ? 1 : 3) && memcmp(&racer.m_carData, &car, sizeof(car)) == 0);
                CHECK(racer.m_character.head == driver->number && racer.m_character.legs == driver->number + 3);
            }
        }
        CHECK(found == 4);
    }

    // Loaded: the random numbers of all begin the same. Then the host counts who is ready.
    for (cLobbyComputer *computer : all) {
        computer->Use();
        computer->control.LoadingComplete();
        CHECK(cRandomWrapper::GetRandomWrapper()->m_netSeed[0] == (unsigned int)host.control.m_frameCounter);
        CHECK(computer == &host ? host.control.m_serverState == 6 : computer->control.m_clientState == 8);
    }
    CHECK(UpdateLobby(all, [&] {
        int loaded = 0;
        for (const sNetPlayer &player : host.control.m_players)
            loaded += player.m_finished;
        return loaded == 4;
    }));

    // All begin the race, and the host hears when all have finished it.
    CHECK(UpdateLobby(all, [&] { return host.control.m_serverState == 7 && all[1]->control.m_clientState == 9 && all[2]->control.m_clientState == 9 && late.control.m_clientState == 9; }));
    for (cLobbyComputer *computer : all) {
        computer->Use();
        for (const sNetPlayer &player : computer->control.m_players)
            CHECK(player.m_finished == 0);
        // Nobody has the number 99. Retail writes into the record before the first one then, which is part of the chat.
        unsigned char *before = (unsigned char *)&computer->control.m_players[0].m_finished - sizeof(sNetPlayer);
        unsigned char kept[sizeof(int)];
        const unsigned char mark[sizeof(int)] = { 9, 8, 7, 6 };
        memcpy(kept, before, sizeof(kept));
        memcpy(before, mark, sizeof(mark));
        computer->control.NetworkRacerFinished(99);
        CHECK(memcmp(before, mark, sizeof(mark)) == 0);
        memcpy(before, kept, sizeof(kept));
        for (int i = 0; i < 3; i++)
            computer->control.NetworkRacerFinished(host.race.m_players[i].m_unk04);
    }
    UpdateLobby(all, [] { return true; });
    host.Use();
    CHECK(host.control.CanEndRace() == 0);
    for (cLobbyComputer *computer : all) {
        computer->Use();
        computer->control.NetworkRacerFinished(host.race.m_players[3].m_unk04);
        CHECK(computer == &host ? host.control.m_serverState == 8 : computer->control.m_clientState == 10);
    }
    CHECK(UpdateLobby(all, [&] {
        int finished = 0;
        for (const sNetPlayer &player : host.control.m_players)
            finished += player.m_finished;
        return finished == 3;
    }));
    host.Use();
    CHECK(host.control.CanEndRace() == 1 && host.control.m_serverState == 9 && late.control.m_clientState == 11);

    // A start that does not fit the players, or not from the host.
    cNetworkControl &control = late.control;
    late.Use();
    sPacket_RaceStarting start = {};
    start.m_type = NET_MESSAGE_START_RACE;
    start.m_raceSetting27f8 = start.m_laps = 1;
    start.m_numPlayers = 4;
    for (int i = 0; i < 4; i++)
        start.m_ids[i] = host.race.m_players[i].m_unk04;
    const auto Allowed = [&](int place, int id, int players) {
        sPacket_RaceStarting changed = start;
        changed.m_ids[place] = id;
        changed.m_numPlayers = players;
        return control.ReceiveStart(&changed);
    };
    int own = 0;
    while (start.m_ids[own] != late.network.GetLocalPlayerGameID())
        own++;
    CHECK(Allowed(0, start.m_ids[0], 4) && !Allowed(0, 99, 4) && !Allowed(0, -1, 4) && !Allowed(0, start.m_ids[1], 4));
    CHECK(!Allowed(own, start.m_ids[3], 3));        // all but us
    sNetPlayer &record = control.m_players[control.FindPlayer(start.m_ids[own == 0 ? 1 : 0])];
    record.m_dataFlags = 5;
    CHECK(!Allowed(0, start.m_ids[0], 4));
    record.m_dataFlags = 7;
    control.m_clientState = 6;
    all[1]->Send(start);
    for (int i = 0; i < 30; i++) {
        UpdateLobby(all, [] { return true; });
        PlatformSleep(1);
    }
    CHECK(control.m_clientState == 6);

    // A single slow answer does not slow down the race.
    host.Use();
    host.control.m_players[host.control.FindPlayer(late.network.GetLocalPlayerGameID())].m_timer = 10.0f;
    host.control.m_serverState = 4;
    host.control.m_timer = 0.0f;
    host.hasStarted = false;
    host.control.ServerStartingRace();
    CHECK(UpdateLobby(all, [&] { return host.hasStarted; }));

    // With computer drivers up to the number of cars that the host wants, but not in a battle.
    const auto Computers = [&](const char *option, int mode) {
        char program[] = "gametest", cars[] = "/racers", number[8];
        snprintf(number, sizeof(number), "%s", option);
        char *arguments[] = { program, cars, number };
        CmdLine_Set(3, arguments);
        const int oldMode = host.control.m_gameMode;
        host.control.m_gameMode = mode;
        const int count = host.control.CountComputers(4);
        host.control.m_gameMode = oldMode;
        CmdLine_Set(1, arguments);
        return count;
    };
    CHECK(Computers("6", 0) == 2 && Computers("8", 2) == 4 && Computers("99", 0) == MOST_RACERS - 4 && Computers("3", 0) == 0 && Computers("0", 0) == 0);
    CHECK(Computers("8", 3) == 0 && host.control.CountComputers(4) == 0);
    late.Use();
    late.control.m_clientState = 6;
    start.m_numComputers = 3;
    CHECK(control.ReceiveStart(&start));
    control.StartTheRace();
    CHECK(gpRaceData->m_numRacers == 7);
    for (int i = 0; i < 7; i++) {
        const sRacePlayerRecord &racer = gpRaceData->m_players[i];
        CHECK(racer.m_unk04 == (i < 4 ? start.m_ids[i] : -1) && racer.m_racerKind == 1);
        CHECK(racer.m_control == (i >= 4 ? 2 : i == own ? 1 : 3));
    }
    start.m_numComputers = MOST_RACERS - 3;
    CHECK(!control.ReceiveStart(&start));

    // Nobody new finds the game any more.
    const std::unique_ptr<cLobbyComputer> stranger(new cLobbyComputer("EEL", 5));
    stranger->Use();
    stranger->control.m_netMode = 2;
    stranger->control.StartClient();
    const std::vector<cLobbyComputer *> both = { &host, stranger.get() };
    for (int i = 0; i < 300; i++) {
        UpdateLobby(both, [] { return true; });
        PlatformSleep(1);
    }
    CHECK(!stranger->Sees(game.c_str()));

    // One leaves while the level loads: the host does not wait, and all others hear from which step on the computer drives.
    host.control.m_serverState = 6;
    host.control.m_timer = 5.0f;
    for (sNetPlayer &player : host.control.m_players)
        player.m_finished = player.m_id != -1 && player.m_id != all[1]->network.GetLocalPlayerGameID();
    const int leaver = all[1]->network.GetLocalPlayerGameID();
    all[2]->control.m_clientState = late.control.m_clientState = 8;
    late.control.m_players[late.control.FindPlayer(leaver)].m_finished = 1;
    all[1]->Use();
    all[1]->control.StopClient();
    CHECK(UpdateLobby({ &host, all[2], &late }, [&] { return host.control.m_serverState == 7 && all[2]->control.m_clientState == 9 && late.control.m_clientState == 9; }));
    const int step = (int)g_controlInterface->fieldC;
    for (cLobbyComputer *computer : { &late, all[2], &host }) {
        computer->network.BeginControlData(5, start.m_ids, 4);      // the last one had a start of its own above
        computer->network.SetBroadcastingControlData(1);
    }
    for (cLobbyComputer *computer : { &host, all[2], &late }) {
        const sNetPlayer &gone = computer->control.m_players[computer->control.FindPlayer(leaver)];
        CHECK(gone.m_finished == 0 && computer->control.m_numPlayers == 3);
        computer->Use();
        computer->network.KeepInStep(0);
        const auto HasLeft = [&](int now) {
            g_controlInterface->field18 = now * step;
            return computer->control.HasLeftTheRace(gone);
        };
        CHECK(!HasLeft(0) && HasLeft(1));           // the step before the first one is not looked at
        CHECK(!computer->control.HasLeftTheRace(computer->control.m_players[computer->control.FindPlayer(late.network.GetLocalPlayerGameID())]));
        sNetPlayer done = gone;
        done.m_deathTime = 0;
        CHECK(!computer->control.HasLeftTheRace(done));
        g_controlInterface->field18 = 0;
    }

    // Without the host nobody says when to begin.
    late.control.m_clientState = 8;
    host.Use();
    host.control.StopServer();
    CHECK(UpdateLobby({ &late }, [&] { return late.control.m_clientState == 9; }));

    char letters[4] = {};
    for (int i = 0; i < 3; i++)
        letters[i] = (char)host.name.name[i];
    std::vector<std::unique_ptr<cLobbyComputer>> fresh;
    std::vector<cLobbyComputer *> computers;
    for (int i = 1; i <= 4; i++) {
        fresh.emplace_back(new cLobbyComputer(i == 1 ? letters : "FOX", i));
        computers.push_back(fresh.back().get());
    }
    TestLatePlayers(game, computers);

    gOverlayManager.locMgr = oldStrings;
    gTheGameManager.m_menuMgr = oldMenus;
}

static void TestLobby()
{
    cNetworkManager *const oldManager = gpNetworkManager;
    cNetworkControl *const oldControl = gTheGameManager.m_networkControl;
    cBodypartManager *const oldParts = gTheGameManager.m_bodypartMgr;
    const sFileName none("");
    sInitBodypartManager partsInit(sInitCObject(cObjectControl(1), String24("Parts test"), String24("")), none, none, none, none, none, none, none, none);
    const std::unique_ptr<cBodypartManager> parts(new cBodypartManager(&partsInit));
    parts->m_numHeads = parts->m_numFaceRows = parts->m_numTorsos = parts->m_numLegs = 10;
    gTheGameManager.m_bodypartMgr = parts.get();

    // The game is named after the first letters of its host. Other tests on this computer may have some open.
    const unsigned int random = PlatformRandomNumber();
    char hostName[4], game[24];
    for (int i = 0; i < 3; i++)
        hostName[i] = (char)('A' + (random >> (8 * i)) % 26);
    hostName[3] = 0;
    snprintf(game, sizeof(game), "%s's Game", hostName);
    const std::unique_ptr<cLobbyComputer> host(new cLobbyComputer(hostName, 1)), second(new cLobbyComputer("BOB", 2)), third(new cLobbyComputer("CAT", 3)),
        fourth(new cLobbyComputer("DOG", 4));

    host->Use();
    host->control.m_netMode = 1;
    bool isOpen = false;
    for (int i = 0; i < 6000 && !isOpen; i++) {        // other tests may have all four ports
        isOpen = host->control.StartServer() != 0;
        if (!isOpen)
            PlatformSleep(10);
    }
    CHECK(isOpen);
    for (cLobbyComputer *computer : { second.get(), third.get(), fourth.get() }) {
        computer->Use();
        computer->control.m_netMode = 2;
        computer->control.StartClient();
    }
    const std::vector<cLobbyComputer *> all = { host.get(), second.get(), third.get(), fourth.get() };
    CHECK(UpdateLobby(all, [&] { return second->Sees(game) && third->Sees(game) && fourth->Sees(game); }));
    CHECK(host->control.m_serverState == 2 && host->Knows(*host));

    // One after the other: who comes later has to hear of those who are there.
    second->Join(game);
    CHECK(UpdateLobby(all, [&] { return host->Knows(*second) && second->Knows(*host) && second->Knows(*second) && second->control.m_clientState == 4; }));
    third->Join(game);
    CHECK(UpdateLobby(all, [&] { return host->Knows(*third) && second->Knows(*third) && third->Knows(*host) && third->Knows(*second) && third->Knows(*third); }));
    CHECK(host->control.m_numPlayers == 3 && third->control.m_numPlayers == 3 && host->Knows(*second));
    for (const cLobbyComputer *computer : { second.get(), third.get() }) {
        const cNetworkControl &control = computer->control;
        CHECK(control.m_gameMode == 2 && control.m_raceSetting27f4 == 1 && control.m_raceSetting27f8 == 2 && control.m_laps == 2 && control.m_numEntries == 3);
        CHECK(control.m_entryA[2] == 2 && control.m_entryB[2] == 3 && control.m_entryC[2] == 4 && control.m_entryC[3] == 0);
    }

    // Each answer is the last word.
    const auto Wait = [&] {
        for (int i = 0; i < 100; i++)
            UpdateLobby(all, [] { return true; });
        PlatformSleep(20);
        for (int i = 0; i < 10; i++)
            UpdateLobby(all, [] { return true; });
    };
    Wait();
    const int messages = cLobbyComputer::messages;
    Wait();
    CHECK(messages > 0 && cLobbyComputer::messages == messages);

    // Chat, also in the name of somebody else.
    second->Say("hi~ all");
    CHECK(UpdateLobby(all, [&] { return host->HasLine(0, "BOB: hi? all?") && third->HasLine(0, "BOB: hi? all?"); }));
    CHECK(second->HasLine(0, "BOB: hi? all?"));
    sPacket_ChatMessage chat = {};
    chat.type = NET_MESSAGE_CHAT;
    for (int i = 0; i < 0x18; i++)
        chat.text[i] = i < 3 ? 'X' : 'y';
    third->Send(chat);
    CHECK(UpdateLobby(all, [&] { return host->HasLine(0, "CATyyyyyyyyyyyyyyyyyyyy") && second->HasLine(0, "CATyyyyyyyyyyyyyyyyyyyy"); }));
    chat.text[2] = 0;
    third->Send(chat);

    // What is not allowed changes nothing, and neither does a race from a player.
    sPacket_CarData car = { NET_MESSAGE_CAR, MakeCar(5), 1 };
    car.car.m_lead = 37;
    third->Send(car);
    const sPacket_MinifigData figure = { NET_MESSAGE_MINIFIG, sCharacterInfo(10, 0, 0, 0), 1 };
    third->Send(figure);
    sPacket_RaceStarting race = {};
    race.m_type = NET_MESSAGE_RACE_INFO;
    race.m_raceSetting27f8 = race.m_laps = 1;
    third->Send(race);
    third->Say("end");
    CHECK(UpdateLobby(all, [&] { return host->HasLine(0, "CAT: end?") && second->HasLine(0, "CAT: end?"); }));
    CHECK(host->HasLine(1, "CATyyyyyyyyyyyyyyyyyyyy") && host->Knows(*third) && second->Knows(*third));
    CHECK(host->HasLine(2, "BOB: hi? all?"));
    CHECK(second->control.m_gameMode == 2 && host->control.m_gameMode == 2);
    race.m_raceSetting27f8 = 6;
    host->Send(race);
    host->Say("end");
    CHECK(UpdateLobby(all, [&] { return third->HasLine(1, "CAT: end?") && second->HasLine(1, "CAT: end?"); }));
    CHECK(third->control.m_gameMode == 2 && third->control.m_raceSetting27f8 == 2);

    // Somebody whose record is not there yet, and a car that comes during the race.
    host->Use();
    const int thirdPlace = host->control.FindPlayer(third->network.GetLocalPlayerGameID());
    host->control.m_players[thirdPlace].m_id = -1;
    car.car = MakeCar(5);
    third->Send(car);
    third->Update();        // sends it
    PlatformSleep(20);
    CHECK(UpdateLobby({ host.get() }, [&] { return host->control.m_players[thirdPlace].m_dataFlags == NET_PART_CAR; }));
    CHECK(host->control.m_players[thirdPlace].m_carData.m_lead == 6);
    host->control.m_serverState = 8;
    car.car = MakeSentCar(3);
    third->Send(car);
    Wait();
    CHECK(host->control.m_players[thirdPlace].m_carData.m_lead == 6);
    host->control.m_serverState = 2;
    third->Send(car);
    CHECK(UpdateLobby(all, [&] { return host->control.m_players[thirdPlace].m_carData.m_lead == 4; }));
    host->control.m_players[thirdPlace].m_dataFlags = 7;
    host->Use();
    host->control.RequestName((unsigned int)third->network.GetLocalPlayerGameID());
    host->control.RequestMinifig((unsigned int)third->network.GetLocalPlayerGameID());
    CHECK(UpdateLobby(all, [&] { return host->Knows(*third); }));

    // A part that has got lost is asked for.
    for (int part : { 1, 2, 4 }) {
        host->Use();
        sNetPlayer &record = host->control.m_players[host->control.FindPlayer(third->network.GetLocalPlayerGameID())];
        record.m_dataFlags &= ~part;
        const auto Ask = [&] {
            host->Use();
            host->control.m_timer = 0.0f;
            return host->control.CheckDataIsPresent(0.1f);
        };
        CHECK(Ask() == 0 && !host->Knows(*third));
        CHECK(UpdateLobby(all, [&] { return Ask() == 1 && host->Knows(*third); }));
        host->Use();
        host->control.m_timer = 0.0f;
        CHECK(host->control.CheckDataIsPresent(0.1f) == 1);
    }
    // However fast the game runs, the answers to its questions do not fill the connection. The host would give up the player.
    third->Use();
    third->control.m_players[third->control.FindPlayer(host->network.GetLocalPlayerGameID())].m_dataFlags = 0;
    for (int i = 0; i < 1000; i++) {
        third->Use();
        third->control.m_timer = 0.0f;
        CHECK(third->control.CheckDataIsPresent(0.1f) == 0);
        third->network.Update();
    }
    CHECK(UpdateLobby(all, [&] {
        third->Use();
        third->control.m_timer = 0.0f;
        return third->control.CheckDataIsPresent(0.1f) == 1 && third->Knows(*host);
    }));

    // The place of one who leaves is for the next one, who has to count as alive.
    second->Use();
    second->control.StopClient();
    CHECK(UpdateLobby({ host.get(), third.get(), fourth.get() }, [&] { return host->control.m_players[1].m_id == -1 && third->control.FindPlayer(2) == -1; }));
    // The list of the lobby has no gap where somebody has left, and nobody is missing behind it.
    const sPlayerName *const listed = host->control.GetPlayerName(1);
    CHECK(listed != 0 && listed->name[0] == 'C' && host->control.GetPlayerName(0) != 0 && host->control.GetPlayerName(2) == 0);
    fourth->Join(game);
    CHECK(UpdateLobby({ host.get(), third.get(), fourth.get() }, [&] {
        return host->Knows(*fourth) && third->Knows(*fourth) && fourth->Knows(*host) && fourth->Knows(*third) && fourth->Knows(*fourth);
    }));
    CHECK(host->control.m_players[1].m_id == fourth->network.GetLocalPlayerGameID() && host->Knows(*third) && host->Knows(*host));

    // The escape key gives up a line that is being typed, and nobody hears of it.
    fourth->Use();
    fourth->control.m_unk2a84 = 1;
    CHECK(fourth->control.ChatIsOpen());
    for (const unsigned short letter : std::vector<unsigned short>({ 'n', 'o', 27 }))
        fourth->control.m_chat.m_keyboard.WriteChar(letter);
    fourth->control.m_chat.Update();
    int typing;
    CHECK(!fourth->control.ChatIsOpen() && fourth->control.m_chat.GetEditLine(typing)[0] == 0);
    fourth->Say("yes");
    CHECK(UpdateLobby({ host.get(), third.get(), fourth.get() }, [&] { return third->HasLine(0, "DOG: yes?"); }) && !third->HasLine(1, "DOG: no"));

    second->Use();
    second->control.StartClient();
    CHECK(UpdateLobby(all, [&] { return second->Sees(game); }));
    TestStart(game, { host.get(), third.get(), fourth.get(), second.get() });

    gpNetworkManager = oldManager;
    gTheGameManager.m_networkControl = oldControl;
    gTheGameManager.m_bodypartMgr = oldParts;
}

static void AddToSum(uint32_t &sum, int value) { sum = (sum ^ (uint16_t)value) * 16777619u; }

// Every sound file of the game, read as the game reads it.
static void TestGameSounds()
{
    uint32_t sum = 2166136261u;
    cFileCat *files = cFileCat::GetFileCat();
    files->Initialise(0);
    int sounds = 0;
    for (int i = 0; i < files->field24; i++) {
        const char *name = files->field20[i].name.path;
        const size_t length = strlen(name);
        if (length < 4 || strcmp(name + length - 4, ".AIF") != 0)
            continue;
        int opened = 0;
        cFile file(name, kFileRead, &opened);
        std::vector<char> data(opened ? (size_t)file.Size() : 0);
        cSoundSamples *samples = !data.empty() && file.Read(data.data(), (int)data.size(), 1) ? ReadSoundFile(data.data(), data.size()) : 0;
        if (samples == 0) {
            printf("cannot be read: %s\n", name);
            failed = 1;
            continue;
        }
        sounds++;
        AddToSum(sum, samples->frequency);
        AddToSum(sum, samples->channels);
        for (int j = 0; j < samples->frames * samples->channels; j++)
            AddToSum(sum, samples->data[j]);
        FreeSoundSamples(samples);
    }
    printf("%d sound files read, sum %08x\n", sounds, (unsigned int)sum);
    CHECK(sounds == 325 && sum == 0x9ab6958au);
}

// Every music file of the game.
static void TestGameMusic()
{
    int      files = 0;
    uint32_t sum = 2166136261u;
    static short block[cMusicFile::MAX_FRAMES * 2];
    for (const char *name : { "menu", "bonus", "sandybay", "arctic", "dino", "mars", "xalax" }) {
        for (int track = 1; track <= 5; track++) {
            char path[80];
            snprintf(path, sizeof(path), "game data\\music\\%s.%d", name, track);
            if (!PlatformPathExists(path))
                continue;
            cMusicFile music;
            if (!music.Open(path)) {
                printf("cannot be read: %s\n", path);
                failed = 1;
                continue;
            }
            files++;
            for (int left = music.Frames() + 5000; left > 0;) {         // beyond the end, where it starts again
                const int frames = music.ReadBlock(block);
                if (frames == 0) {
                    printf("ends too early: %s\n", path);
                    failed = 1;
                    break;
                }
                left -= frames;
                for (int i = 0; i < frames * 2; i++)
                    AddToSum(sum, block[i]);
            }
        }
    }
    printf("%d music files read, sum %08x\n", files, (unsigned int)sum);
    CHECK(files == 27 && sum == 0xb08bcdc3u);
}

// Every movie of the game. The numbers of pictures and sounds are those that ffmpeg finds.
struct sMovieTest {
    const char *name;
    int         pictures, sounds, frequency;
    uint32_t    picturesSum, soundsSum;
};

struct sMovieReader {
    const sMovieTest *expected;
    sMovieTest        found;
};

// Runs in a thread of its own, where "new" is forbidden: it belongs to the game's memory system.
static void ReadMovie(void *data)
{
    const sMovieTest &expected = *((sMovieReader *)data)->expected;
    sMovieTest &found = ((sMovieReader *)data)->found;
    cMovieFile movie;
    char path[80];
    snprintf(path, sizeof(path), "game data\\Movies\\%s.mpg", expected.name);
    found = { expected.name, 0, 0, 0, 2166136261u, 2166136261u };
    if (!movie.Open(path))
        return;
    found.frequency = movie.Frequency();
    sMoviePicture picture;
    const size_t size = (size_t)(movie.Width() * movie.Height() * 4);
    uint8_t *pixels = (uint8_t *)malloc(size);
    if (pixels == 0)
        return;
    short sound[cMovieFile::SOUND_FRAMES * 2];
    while (movie.ReadPicture(picture) && picture.width == movie.Width() && picture.height == movie.Height()) {
        found.pictures++;
        cMovieFile::ToPixels(picture, pixels, picture.width * 4);
        for (size_t i = 0; i < size; i++)
            AddToSum(found.picturesSum, pixels[i]);
        // The sound up to here, as when it is played.
        while ((double)(found.sounds * cMovieFile::SOUND_FRAMES) < picture.time * found.frequency && movie.ReadSound(sound)) {
            found.sounds++;
            for (short value : sound)
                AddToSum(found.soundsSum, value);
        }
    }
    while (movie.ReadSound(sound)) {
        found.sounds++;
        for (short value : sound)
            AddToSum(found.soundsSum, value);
    }
    free(pixels);
}

static void TestGameMovies()
{
    static const sMovieTest movies[] = {
        { "ATD splash", 100, 152, 44100, 0x01f8affau, 0xd92a7dc5u },
        { "LEGO splash", 490, 815, 48000, 0x1b69ca0bu, 0xd3bbcd5cu },
        { "LR2 splash", 2563, 3270, 44100, 0xcbc7b57eu, 0xe5c00655u },
        { "ARCTIC", 1504, 1919, 44100, 0x44ec629eu, 0x6f6d0adbu },
        { "DINO", 1553, 2377, 44100, 0xb5d5b36bu, 0x3a991784u },
        { "MARS", 1475, 2258, 44100, 0x0e972e5eu, 0x8d344d9fu },
        { "XALAX", 590, 902, 44100, 0x50fad4abu, 0xa2c3c35fu }
    };
    const size_t count = sizeof(movies) / sizeof(movies[0]);
    sMovieReader readers[count];
    cPlatformThread *threads[count];
    for (size_t i = 0; i < count; i++) {
        readers[i].expected = &movies[i];
        threads[i] = PlatformStartThread(ReadMovie, &readers[i], movies[i].name, PRIORITY_NORMAL);
    }
    for (cPlatformThread *thread : threads)
        PlatformJoinThread(thread);
    for (size_t i = 0; i < count; i++) {
        const sMovieTest &a = movies[i], &b = readers[i].found;
        const bool same = a.pictures == b.pictures && a.sounds == b.sounds && a.frequency == b.frequency && a.picturesSum == b.picturesSum && a.soundsSum == b.soundsSum;
        printf("movie %s: %d pictures, sum %08x, %d x 1152 sounds at %d Hz, sum %08x%s\n", b.name, b.pictures, (unsigned int)b.picturesSum,
               b.sounds, b.frequency, (unsigned int)b.soundsSum, same ? "" : ": NOT AS EXPECTED");
        CHECK(same);
    }
}

// Without arguments no game data is needed. "/gamesounds", "/gamemusic" and "/gamemovies", started in the folder of the game, test its files.
// The texts for the places that the game has none for, out of its text for the 8th place in some of its languages
static void TestPlaceTexts()
{
    const auto IsMade = [](const char16_t *eighth, int place, const char16_t *expected, size_t size = 64) {
        unsigned short from[64] = {}, text[65];
        for (size_t i = 0; eighth[i] != 0; i++)
            from[i] = eighth[i];
        std::fill(std::begin(text), std::end(text), (unsigned short)0x5555);
        MakePlaceText(from, place, text, size);
        size_t i = 0;
        for (; expected[i] != 0; i++)
            if (text[i] != expected[i])
                return false;
        return text[i] == 0 && text[size] == 0x5555;
    };
    CHECK(IsMade(u"You came 8th", 9, u"You came 9th") && IsMade(u"You came 8th", 16, u"You came 16th"));
    CHECK(IsMade(u"8. Platz", 11, u"11. Platz") && IsMade(u"Du blev nr. 8", 10, u"Du blev nr. 10"));
    CHECK(IsMade(u"Du kom p\u00e5 \u00e5ttonde plats", 9, u"Du kom p\u00e5 nionde plats"));
    CHECK(IsMade(u"Du kom p\u00e5 \u00e5ttonde plats", 16, u"Du kom p\u00e5 sextonde plats"));
    CHECK(IsMade(u"Du kom p\u00e5 \u00e5ttonde plats", 17, u"Du kom p\u00e5 17 plats"));
    CHECK(IsMade(u"no number", 12, u"no number") && IsMade(u"", 12, u""));
    CHECK(IsMade(u"You came 8th", 12, u"You came 1", 11) && IsMade(u"You came 8th", 12, u"", 1));
}

// ---- memory for Vulkan, without a graphics card: these take the place of its functions

static int sVulkanBuffers, sVulkanPieces, sMostPieces;
static VkDeviceSize sVulkanLeft, sVulkanAsked;
static uint64_t sVulkanNumber;
alignas(16) static unsigned char sVulkanData[8 << 20];

// Vulkan's own names are pointers in 64-bit programs and numbers in 32-bit ones.
template <class cName> static cName MakeVulkanName()
{
    static_assert(sizeof(cName) == sizeof(uint64_t), "as wide as a number");
    cName name;
    sVulkanNumber++;
    memcpy(&name, &sVulkanNumber, sizeof(name));
    return name;
}

static VKAPI_ATTR VkResult VKAPI_CALL PretendCreateBuffer(VkDevice, const VkBufferCreateInfo *info, const VkAllocationCallbacks *, VkBuffer *buffer)
{
    sVulkanBuffers++;
    sVulkanAsked = info->size;
    *buffer = MakeVulkanName<VkBuffer>();
    return VK_SUCCESS;
}
static VKAPI_ATTR void VKAPI_CALL PretendDestroyBuffer(VkDevice, VkBuffer buffer, const VkAllocationCallbacks *)
{
    if (buffer != VK_NULL_HANDLE)
        sVulkanBuffers--;
}
static VKAPI_ATTR void VKAPI_CALL PretendGetNeeds(VkDevice, VkBuffer, VkMemoryRequirements *needs)
{
    needs->size = sVulkanAsked;         // of the buffer made last
    needs->alignment = 16;
    needs->memoryTypeBits = 7;
}
static VKAPI_ATTR VkResult VKAPI_CALL PretendAllocate(VkDevice, const VkMemoryAllocateInfo *info, const VkAllocationCallbacks *, VkDeviceMemory *memory)
{
    if (info->allocationSize > sVulkanLeft)
        return VK_ERROR_OUT_OF_DEVICE_MEMORY;
    if (++sVulkanPieces > sMostPieces)
        sMostPieces = sVulkanPieces;
    *memory = MakeVulkanName<VkDeviceMemory>();
    return VK_SUCCESS;
}
static VKAPI_ATTR void VKAPI_CALL PretendFree(VkDevice, VkDeviceMemory memory, const VkAllocationCallbacks *)
{
    if (memory != VK_NULL_HANDLE)
        sVulkanPieces--;
}
static VKAPI_ATTR VkResult VKAPI_CALL PretendBind(VkDevice, VkBuffer, VkDeviceMemory, VkDeviceSize) { return VK_SUCCESS; }
static VKAPI_ATTR VkResult VKAPI_CALL PretendMap(VkDevice, VkDeviceMemory, VkDeviceSize, VkDeviceSize, VkMemoryMapFlags, void **data)
{
    *data = sVulkanData;
    return VK_SUCCESS;
}

static void TestVulkanMemory()
{
    vk.CreateBuffer = PretendCreateBuffer;
    vk.DestroyBuffer = PretendDestroyBuffer;
    vk.GetBufferMemoryRequirements = PretendGetNeeds;
    vk.AllocateMemory = PretendAllocate;
    vk.FreeMemory = PretendFree;
    vk.BindBufferMemory = PretendBind;
    vk.MapMemory = PretendMap;
    sVulkanLeft = 1 << 30;
    cVulkanDevice device;
    device.m_memory.memoryTypeCount = 2;
    device.m_memory.memoryTypes[0].propertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    device.m_memory.memoryTypes[1].propertyFlags = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;

    // Taking and giving back at random: no two pieces overlap, and in the end everything is given back.
    for (const VkBufferUsageFlags usage : { (VkBufferUsageFlags)0, (VkBufferUsageFlags)VK_BUFFER_USAGE_VERTEX_BUFFER_BIT }) {
        const VkDeviceSize BLOCK = 1 << 20;
        cVulkanMemory memory(device, BLOCK, usage);
        std::vector<sVulkanPart> parts;
        uint32_t random = 12345;
        const auto Random = [&random](uint32_t below) {
            random = random * 1103515245u + 12345u;
            return (random >> 16) % below;
        };
        bool good = true;
        VkDeviceSize taken = 0;
        sMostPieces = 0;
        for (int i = 0; i < 20000; i++) {
            if (parts.size() < 40 || (parts.size() < 400 && Random(2))) {
                VkMemoryRequirements needs = {};
                needs.size = i % 1000 == 7 ? BLOCK + Random(5000) : 1 + Random(1u << (4 + Random(13)));
                needs.alignment = (VkDeviceSize)1 << Random(13);
                needs.memoryTypeBits = 1;
                sVulkanPart part;
                good = good && memory.Take(needs, part) && part.block >= 0 && part.size == needs.size && part.offset % needs.alignment == 0;
                for (const sVulkanPart &other : parts)
                    good = good && (other.block != part.block || part.offset >= other.offset + other.size || other.offset >= part.offset + part.size);
                taken += part.size;
                parts.push_back(part);
            } else {
                const size_t which = Random((uint32_t)parts.size());
                taken -= parts[which].size;
                memory.Free(parts[which]);
                good = good && parts[which].block == -1;
                parts[which] = parts.back();
                parts.pop_back();
            }
        }
        CHECK(good && taken > 0);
        CHECK(sMostPieces < 40);        // for 400 textures
        for (sVulkanPart &part : parts)
            memory.Free(part);
        CHECK(sVulkanPieces == 0 && sVulkanBuffers == 0);
        memory.Stop();
    }

    // No memory left: a smaller block will do, and a failure leaves nothing behind.
    {
        cVulkanMemory memory(device, 1 << 20, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
        sVulkanPart part, none;
        sVulkanLeft = 5000;
        CHECK(memory.TakeForBuffer(1000, part) && part.offset == 0 && part.size == 1008);
        sVulkanLeft = 0;
        CHECK(!memory.TakeForBuffer(1000, none) && none.block == -1 && sVulkanPieces == 1 && sVulkanBuffers == 1);
        sVulkanLeft = 1 << 30;
        memory.Stop();
        CHECK(sVulkanPieces == 0 && sVulkanBuffers == 0);
    }

    // Points go straight into memory that both can reach, and only then; textures never.
    {
        device.m_memory.memoryTypeCount = 3;
        device.m_memory.memoryTypes[2].propertyFlags = device.m_memory.memoryTypes[0].propertyFlags | device.m_memory.memoryTypes[1].propertyFlags;
        cVulkanMemory points(device, 1 << 20, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT), textures(device, 1 << 20, 0);
        cVulkanSender sender(device);
        sVulkanPart first, second, texture;
        VkMemoryRequirements needs = {};
        needs.size = 100;
        needs.alignment = 1;
        needs.memoryTypeBits = 7;
        static const unsigned char sent[4] = { 1, 2, 3, 4 };
        CHECK(points.TakeForBuffer(20, first) && points.TakeForBuffer(4, second) && textures.Take(needs, texture));
        CHECK(points.GetData(first) == sVulkanData && points.GetData(second) == sVulkanData + 32 && textures.GetData(texture) == 0);
        sender.SendBuffer(points, second, sent, sizeof(sent));
        CHECK(memcmp(sVulkanData + 32, sent, sizeof(sent)) == 0);
        points.Stop();
        textures.Stop();
        device.m_memory.memoryTypeCount = 2;
        CHECK(points.TakeForBuffer(20, first) && points.GetData(first) == 0);
        points.Stop();
        CHECK(sVulkanPieces == 0 && sVulkanBuffers == 0);
    }

    // What changes with every picture: the same places again in the next but one.
    {
        cVulkanStream stream(device);
        cVulkanStream::sPlace first, second, large, again;
        stream.Begin(0);
        CHECK(stream.Take(100, 4, first) == sVulkanData + first.offset && first.offset == 0);
        CHECK(stream.Take(100, 64, second) && second.buffer == first.buffer && second.offset == 128);
        CHECK(stream.Take(3 << 20, 4, large) && large.buffer != first.buffer && large.offset == 0);
        stream.Begin(1);
        CHECK(stream.Take(100, 4, again) && again.buffer != first.buffer && again.buffer != large.buffer);
        stream.Begin(0);
        CHECK(stream.Take(100, 4, again) && again.buffer == first.buffer && again.offset == 0);
        CHECK(stream.Take(3 << 20, 4, again) && again.buffer == large.buffer && sVulkanBuffers == 3);
        stream.Stop();
        CHECK(sVulkanPieces == 0 && sVulkanBuffers == 0);
    }
}

// A name that is too long is cut, one that fits is not.
static void TestPlayerNames()
{
    struct { sPlayerName name; unsigned short after; } text = { sPlayerName("123456789"), 77 };
    CHECK(text.name.name[8] == '9' && text.name.name[9] == 0);
    const unsigned short letters[] = { 'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 0 };
    text.name = sPlayerName(letters);
    CHECK(text.name.name[0] == 'a' && text.name.name[8] == 'i' && text.name.name[9] == 0 && text.after == 77);
    text.name = sPlayerName("");
    CHECK(text.name.name[0] == 0);
    text.name = sPlayerName("ab");
    CHECK(text.name.name[1] == 'b' && text.name.name[2] == 0);
    CHECK(text.name == sPlayerName("ab") && !(text.name == sPlayerName("a")) && !(text.name == sPlayerName("abc")) && !(text.name == sPlayerName("ac")));
}

// Somebody with a result, but without a car.
struct cResultRacer : cLegoRacer {
    cResultRacer(sInitLegoRacer *init) : cLegoRacer(init) {}
    void SetPosition(const Vector &, int) override {}
    void SetOrientation(const Quaternion &, int) override {}
    void RepairRacer() override {}
    void HitThePits(float) override {}
    void TurboBoost(float) override {}
    void SetDefaultMode() override {}
    void StopPlayerMoving(int) override {}
    void KillPlayerMotion() override {}
    void SetIgnorePlayerInputs(int) override {}
    void HitRacerWithWeapon(int, float, void *) override {}
};

// Sam Sanister and the Rocket Racer give their cars to whoever beats them, the others none. An older saved game has it made up for.
static void TestBossCars()
{
    const sRaceData oldRace = *gpRaceData;
    const cCarLockData oldLock = gpGameData->m_runtimeCarLock;
    cStoryManager *const oldStory = gTheGameManager.m_storyMgr;
    sInitLegoRacer init(sInitCObject(cObjectControl(1), String24("Boss test"), String24("")), sRacePlayerRecord());
    static cResultRacer racer(&init);
    for (int world = 1; world < 5; world++) {
        for (int result = 1; result < 3; result++) {
            std::unique_ptr<cStoryManager> story(new cStoryManager);
            gTheGameManager.m_storyMgr = story.get();
            gpGameData->m_runtimeCarLock = cCarLockData();
            gpRaceData->m_world = world;
            gpRaceData->m_track = 5;
            story->m_current.m_scriptSel = 0;
            story->m_current.m_bossDefeated = 0;
            racer.m_raceResult = result;
            story->InformRaceResult(&racer);
            const int bugatti = world == 2 && result == 1, rocket = world == 4 && result == 1;
            CHECK(gpGameData->m_runtimeCarLock.IsCarUnlocked(15) == bugatti && gpGameData->m_runtimeCarLock.IsCarUnlocked(37) == rocket);
            CHECK(story->m_current.m_carLock.IsCarUnlocked(15) == bugatti && story->m_current.m_carLock.IsCarUnlocked(37) == rocket);
            CHECK(story->m_current.m_bossDefeated == rocket);

            story->m_current.m_field0 = 1;
            story->m_current.m_magic = 0xb00bface;
            story->m_current.m_carLock = cCarLockData();        // as the original saved it
            gpGameData->m_runtimeCarLock = cCarLockData();
            CHECK(story->SetLoadedStoryData(&story->m_current) == 1);
            CHECK(gpGameData->m_runtimeCarLock.IsCarUnlocked(37) == rocket && story->m_loaded.m_carLock.IsCarUnlocked(37) == rocket);
        }
    }
    gTheGameManager.m_storyMgr = oldStory;
    gpGameData->m_runtimeCarLock = oldLock;
    *gpRaceData = oldRace;
}

// Everything for the user goes into the folder that was chosen, however long its path is, also when the game's folder is another one.
static void TestDataFolder()
{
    char program[] = "racers2", data[] = "--data", folder[] = "gametest.tmp/123456789 123456789 123456789 123456789 123456789 123456789/123456789 123456789 123456789 123456789/Demo";
    char *arguments[] = { program, data, folder };
    CmdLine_Set(3, arguments);
    CHECK(CmdLine_GetDataFolder() == folder && !CmdLine_HasArg("demo") && CmdLine_GetGameFolder() == 0);
    CmdLine_Set(1, arguments);
    CHECK(CmdLine_GetDataFolder() == 0);
    CHECK(PlatformSetDataFolder(folder));

    sDirectoryName path;
    cGameManager::GetLR2DirectoryPath(path, 1);
    CHECK(strcmp(path.path, DATA_FOLDER) == 0);
    int value = 0;
    char server[8] = "none";
    char settings[256];
    snprintf(settings, sizeof(settings), "%s/settings.ini", folder);
    remove(settings);                           // of the last run
    cGameManager::CreateSettings();
    CHECK(cGameManager::ReadSetting("Rendering", "GraphicsDetail", &value) && value == 10 && cGameManager::ReadSetting("Game", "CarBricks", &value) && value == 36);
    CHECK(!cGameManager::ReadSetting("Game", "Language", &value) && !cGameManager::ReadSettingText("Network", "Server", server, sizeof(server)));
    CHECK(cGameManager::WriteSetting("Game", "Language", 4) && cGameManager::WriteSetting("Rendering", "FrameRate", 60));
    cGameManager::CreateSettings();             // one that is there stays as it is
    CHECK(cGameManager::ReadSetting("Game", "Language", &value) && value == 4 && cGameManager::ReadSetting("Rendering", "FrameRate", &value) && value == 60);
    CHECK(cGameManager::WriteSetting("Test", "Number", 47) && cGameManager::ReadSetting("Test", "Number", &value) && value == 47);
    gTheGameManager.SetUpPhotoDirectory();
    const unsigned char pixels[4 * 2 * 2] = {};
    SavePhoto(pixels, 8, 2, 2);
    const sAppGraphicsSettings old = cApplication::GetApp()->GetGraphicsSettings();
    cApplication::GetApp()->SetGraphicsSettings(sAppGraphicsSettings(1234, 567, 32), 1);
    cApplication::GetApp()->SetGraphicsSettings(old, 0);
    cApplication::GetApp()->LoadConfigFile();
    CHECK(cApplication::GetApp()->GetGraphicsSettings().width == 1234 && cApplication::GetApp()->GetGraphicsSettings().height == 567);
    cApplication::GetApp()->SetGraphicsSettings(old, 0);
    for (const char *name : { "/settings.ini", "/Photos/Photo000.bmp", "/Saved Games" }) {
        char inside[256];
        snprintf(inside, sizeof(inside), "%s%s", folder, name);
        CHECK(PlatformPathExists(inside));
    }
}

// The folder of the game keeps its spelling, and nothing in it counts as an option.
static void TestGameFolder()
{
    char program[] = "racers2", option[] = "--game", folder[] = "/home/Me/windowed/Demo 3", joined[] = "--game=C:\\My Games\\/Multi", other[] = "--gamepad",
         steps[] = "/Steps", number[] = "12";
    char *apart[] = { program, option, folder, steps, number }, *together[] = { program, steps, number, joined }, *last[] = { program, steps, number, option },
         *without[] = { program, other, steps, number };
    char text[8];
    CmdLine_Set(5, apart);
    CHECK(CmdLine_GetGameFolder() == folder && !CmdLine_HasArg("/windowed") && !CmdLine_HasArg("demo") && CmdLine_GetArgInt("/steps") == 12);
    CmdLine_Set(4, together);
    CHECK(strcmp(CmdLine_GetGameFolder(), "C:\\My Games\\/Multi") == 0 && !CmdLine_HasArg("/multi") && CmdLine_GetArgInt("/steps") == 12);
    CHECK(CmdLine_GetArgValue("/steps", text, sizeof(text)) && strcmp(text, "12") == 0);
    CmdLine_Set(4, last);
    CHECK(CmdLine_GetGameFolder() && CmdLine_GetGameFolder()[0] == 0 && CmdLine_GetArgInt("/steps") == 12);
    CmdLine_Set(4, without);
    CHECK(CmdLine_GetGameFolder() == 0 && CmdLine_HasArg("--gamepad") && CmdLine_GetArgInt("/steps") == 12);
    CmdLine_Set(1, without);
    CHECK(CmdLine_GetGameFolder() == 0 && !CmdLine_HasArg("/steps"));
}

// ---- memory that is freed while a movie plays

static void TestMemoryInMovies()
{
    cMemorySystem &memory = *cMemorySystem::GetMemorySys();
    const unsigned free = memory.freeSpace;
    void *const before = memory.GetMemoryHigh(1000, "test");
    memory.engineShutdown = 1;
    void *const inside = memory.GetMemoryHigh(1000, "test");
    memory.FreeMemory(before);
    memory.engineShutdown = 0;
    memory.FreeMemory(inside);
    CHECK(before && inside && memory.freeSpace == free);
}

// ---- what surfaces are made of

static void TestMaterialRules()
{
    cMaterialRules rules;
    rules.AddText("# a remark\n*TYRE*  roughness 0.9\r\n\n  *.TGA Glow 2 # and more\nT?RE.TGA metal 0.5 nonsense 3 glow\n\"MY TYRE.TGA\" roughness 7 metal -1 glow x");
    sSurface found = rules.Find("GAME DATA\\COMMON\\Tyre.tga");
    CHECK(found.roughness == 0.9f && found.metal == 0.5f && found.glow == 2.0f);
    found = rules.Find("my tyre.tga");
    CHECK(found.roughness == 1.0f && found.metal == 0.0f && found.glow == 2.0f);
    found = rules.Find("TYRE\\BRICK.BMP");                // the folder does not count
    CHECK(found.roughness == -1.0f && found.metal == 0.0f && found.glow == 0.0f);
    found = rules.Find("");
    CHECK(found.roughness == -1.0f && found.glow == 0.0f && !found.isShadow);
    CHECK(rules.Find("Game Data\\Effects\\Shadow\\Spot.tga").isShadow && !rules.Find("GAME DATA\\SHADOW.TGA").isShadow);
    rules.AddText("*\\NORTH\\*\\GROUND5.TGA clear 0.5\nNORTH*5.TGA clear 1");       // with a folder in the rule it does
    CHECK(rules.Find("GAME DATA\\North\\one\\Ground5.tga").clear == 0.5f && rules.Find("GAME DATA\\SOUTH\\ONE\\GROUND5.TGA").clear == 0.0f);
    cMaterialRules own;                 // the volcano of Xalax: rock, the lava in it, and lava
    own.AddBuiltIn();
    CHECK(own.Find("CC_VOLCANO\\CC_1SCRUB_LAVA.TGA").glow == 0.0f && own.Find("CC_VOLCANO\\CC_1VOLCANO_TOP.TGA").glow == 0.0f);
    CHECK(own.Find("CC_VOLCANO\\CC_2SCRUB_LAVA8.TGA").glow == 1.0f && own.Find("CC_VOLCANO\\CC_2VOLCANO_TOP8.TGA").glow == 1.0f);
    CHECK(own.Find("CC_VOLCANO\\LAVA.TGA").glow == 1.0f && own.Find("CAR2_HINGESCREEN1.TGA").glow == 0.0f && own.Find("NEWSCREEN.TGA").glow == 0.3f);
    CHECK(own.Find("SMOKE\\SMOKE001.TGA").mist == 1.0f && own.Find("SNOWFLAKES\\SNOWFLAKE2.TGA").mist == 1.0f);          // light falls on it
    CHECK(own.Find("SMOKE\\STAR.TGA").mist == 0.0f && own.Find("FLARES\\LIGHT_FLARE.TGA").mist == 0.0f && own.Find("SKIDMARK1.TGA").roughness == 0.35f);
    CHECK(own.Find("EFFECTS\\RAIN SCALE.TGA").mist == 1.0f && own.Find("ROAD2B.TGA").wet == 1.0f && own.Find("ROCK.TGA").wet == 0.0f);
    found = own.Find("BRICKS\\BRICKTILE_RED.TGA");         // bricks, and where the picture has its lines
    CHECK(found.shape == SHAPE_BRICK && found.columns == 1.0f && found.rows == 2.0f && found.start == 0.75f);
    found = own.Find("BRICKTILE_1_RED.TGA");
    CHECK(found.shape == SHAPE_BRICK && found.columns == 0.0f && found.rows == 1.0f && found.start == 0.0f);
    CHECK(own.Find("BRICKTILE_1EDGE_RED.TGA").columns == 1.0f && own.Find("BRICKTILE_BIG_RED.TGA").rows == 4.0f && own.Find("BRICKTILE_BLACK_WHITE.TGA").shape == SHAPE_NONE);
    CHECK(own.Find("PIN_GREY.TGA").shape == SHAPE_STUD && own.Find("CC_LIGHTBLUE_PIN.TGA").shape == SHAPE_STUD && own.Find("PIN_HOLE_MID_GREY.TGA").shape == SHAPE_NONE);
    CHECK(own.Find("TRANS_REDPIN.TGA").shape == SHAPE_NONE && own.Find("TEMPLE_STONE_02.TGA").shape == SHAPE_FLAT && own.Find("ROCK.TGA").shape == SHAPE_NONE);
    cMaterialRules shapes;
    shapes.AddText("A shape brick 3 2 0.5 metal 1\nB shape brick\nC shape brick 2 999\nD shape ball metal 1\nE shape stud\nE shape none\nF shape");
    found = shapes.Find("a");
    CHECK(found.columns == 3.0f && found.rows == 2.0f && found.start == 0.5f && found.metal == 1.0f);
    CHECK(shapes.Find("b").shape == SHAPE_BRICK && shapes.Find("b").rows == 1.0f && shapes.Find("c").columns == 2.0f && shapes.Find("c").rows == 1.0f);
    CHECK(shapes.Find("d").shape == SHAPE_NONE && shapes.Find("d").metal == 1.0f && shapes.Find("e").shape == SHAPE_NONE && shapes.Find("f").shape == SHAPE_NONE);
    CHECK(own.Find("LAVA.TGA").liquid == LIQUID_LAVA && own.Find("POWERSTORE_WATER.TGA").liquid == LIQUID_SLIME && own.Find("LAKEBED.TGA").liquid == LIQUID_NONE);
    for (const char *name : { "SANDY_PORTAL.TGA", "PORTAL3.TGA", "BOSS_TRACK.TGA", "TRACK_02.TGA", "TRACK4.TGA", "TRACK05.TGA", "LOADING_XALAX1.TGA" })
        CHECK(own.Find(name).liquid == LIQUID_PORTAL);
    CHECK(own.Find("TRACKS_GREY.TGA").liquid == LIQUID_NONE);
    cMaterialRules liquids;
    liquids.AddText("A liquid water glow 1\nB liquid portal\nB liquid none\nC liquid milk metal 1\nD liquid");
    CHECK(liquids.Find("a").liquid == LIQUID_WATER && liquids.Find("a").glow == 1.0f && liquids.Find("b").liquid == LIQUID_NONE && liquids.Find("c").liquid == LIQUID_NONE);
    liquids.AddText("E shallow 0.1 0.2 0.3 foam 0.5 deep 1 2 sight 0");
    found = liquids.Find("e");
    CHECK(found.shallow[0] == 0.1f && found.shallow[1] == 0.2f && found.shallow[2] == 0.3f && found.foam == 0.5f && found.deep[0] == 1.0f && found.deep[1] == 0.0f);
    CHECK(found.sight == PLAIN_SURFACE.sight && liquids.Find("a").deep[2] == PLAIN_SURFACE.deep[2] && own.Find("POWERSTORE_WATER.TGA").shallow[1] == 1.0f);
    CHECK(liquids.Find("c").metal == 1.0f && liquids.Find("d").liquid == LIQUID_NONE);
    const struct { const char *name; int ground; } grounds[] = { { "GAME DATA\\EDITOR GEN\\TERRAIN\\SANDY ISLAND\\TEXTURE1.TGA", GROUND_GRASS },
        { "GAME DATA\\EDITOR GEN\\TERRAIN\\SANDY ISLAND\\TEXTURE10.TGA", GROUND_HARD }, { "X\\TERRAIN\\ARCTIC\\ROBS LOVE CHILD\\TEXTURE1.TGA", GROUND_SNOW },
        { "X\\TERRAIN\\ARCTIC\\ROBS LOVE CHILD\\TEXTURE5.TGA", GROUND_HARD }, { "X\\TERRAIN\\CAR_CRAZE\\TRACK03\\TEXTURE2.TGA", GROUND_CRYSTAL }, { "TEXTURE1.TGA", GROUND_HARD } };
    for (const auto &one : grounds)
        CHECK(own.Find(one.name).ground == one.ground);
    liquids.AddText("F ground mud\nG ground snow\nG ground hard\nH ground cheese");
    CHECK(liquids.Find("f").ground == GROUND_MUD && liquids.Find("g").ground == GROUND_HARD && liquids.Find("h").ground == GROUND_HARD);
    cMaterialRules stars;
    stars.AddText("*A*B*C metal 1");
    CHECK(stars.Find("xaxbxbxc").metal == 1.0f && stars.Find("abcd").metal == 0.0f && stars.Find("acb").metal == 0.0f && stars.Find("ABC").metal == 1.0f);
    CHECK(GetRoughness(0.0f) == 1.0f && GetRoughness(38.4f) > GetRoughness(136.0f) && GetRoughness(1.0f) <= 0.6f && GetRoughness(1e9f) > 0.1f);
}

// ---- ruts

static void TestGroundTraces()
{
    cGroundTraces traces;
    const int a = 0, b = 0;
    traces.Roll(&a, Vector(0.0f, 0.0f, 0.0f), 0.3f, 0.0f);
    traces.Roll(&a, Vector(3.0f, 0.0f, 0.0f), 0.3f, 0.0f);
    traces.Lift(&a);
    CHECK(traces.GetEnd() == 0);                                    // nobody wants them
    traces.SetWanted(true);
    for (int i = 0; i <= 20; i++) {                                 // straight on, two wheels at once
        traces.Roll(&a, Vector((float)i, 0.0f, 0.0f), 0.3f, 0.0f);
        traces.Roll(&b, Vector((float)i, 0.0f, 2.0f), 0.3f, 0.0f);
    }
    std::vector<sTrace> open;
    traces.GetOpen(open);
    CHECK(traces.GetEnd() == 6 && open.size() == 2 && open[0].to.x == 20.0f && open[0].isJoined);
    traces.Lift(&a);
    traces.Lift(&b);
    traces.GetOpen(open);
    CHECK(traces.GetEnd() == 8 && open.empty());
    float length = 0.0f;
    for (unsigned i = traces.GetBegin(); i < traces.GetEnd(); i++)
        length += traces.Get(i).to.x - traces.Get(i).from.x;
    CHECK(length == 40.0f && !traces.Get(0).isJoined && !traces.Get(1).isJoined);

    const unsigned race = traces.GetRace();
    traces.Reset();
    CHECK(traces.GetEnd() == 0 && traces.GetRace() != race);
    for (int i = 0; i < 1000; i++)                                  // standing leaves nothing
        traces.Roll(&a, Vector(0.0001f * (float)i, 0.0f, 0.0f), 0.3f, 0.0f);
    traces.Lift(&a);
    CHECK(traces.GetEnd() == 0);
    for (int i = 0; i <= 100; i++) {                                // a bend stays one
        const float turn = (float)i * 0.03f;
        traces.Roll(&a, Vector(20.0f * sinf(turn), 0.0f, 20.0f * cosf(turn)), 0.3f, 0.0f);
    }
    traces.Lift(&a);
    CHECK(traces.GetEnd() > 15 && traces.GetEnd() < 60);
    for (unsigned i = 0; i < traces.GetEnd(); i++) {
        const sTrace &piece = traces.Get(i);
        const float x = (piece.from.x + piece.to.x) * 0.5f, z = (piece.from.z + piece.to.z) * 0.5f;
        CHECK(sqrtf(x * x + z * z) > 19.9f);
        CHECK(i == 0 || (piece.isJoined && piece.from.x == traces.Get(i - 1).to.x && piece.from.z == traces.Get(i - 1).to.z));
    }
    traces.Reset();
    traces.Roll(&a, Vector(0.0f, 0.0f, 0.0f), 0.3f, 0.0f);       // more slip, and a car that is put elsewhere
    traces.Roll(&a, Vector(1.0f, 0.0f, 0.0f), 0.3f, 0.0f);
    traces.Roll(&a, Vector(2.0f, 0.0f, 0.0f), 0.3f, 0.0f);
    traces.Roll(&a, Vector(3.0f, 0.0f, 0.0f), 0.3f, 9.0f);
    traces.Roll(&a, Vector(50.0f, 0.0f, 0.0f), 0.3f, 0.0f);
    traces.Roll(&a, Vector(51.0f, 0.0f, 0.0f), 0.3f, 0.0f);
    traces.Lift(&a);
    CHECK(traces.GetEnd() == 3 && traces.Get(0).slip == 0.0f && traces.Get(1).slip == 9.0f);
    CHECK(traces.Get(2).from.x == 50.0f && !traces.Get(2).isJoined);
    traces.Reset();
    for (int i = 0; i < cGroundTraces::MAX_PIECES + 5; i++) {       // the oldest go
        traces.Roll(&a, Vector(0.0f, 0.0f, (float)i * 20.0f), 0.3f, 0.0f);
        traces.Roll(&a, Vector(1.0f, 0.0f, (float)i * 20.0f), 0.3f, 0.0f);
    }
    traces.Lift(&a);
    CHECK(traces.GetEnd() - traces.GetBegin() == cGroundTraces::MAX_PIECES && traces.Get(traces.GetBegin()).from.z == 100.0f);
    traces.SetWanted(false);
    CHECK(traces.GetEnd() == 0);
}

static int LookAt(const cTraceMap &map, float x, float z, int channel = 3)
{
    const int u = (int)floorf(x / cTraceMap::TEXEL) & (cTraceMap::SIZE - 1), v = (int)floorf(z / cTraceMap::TEXEL) & (cTraceMap::SIZE - 1);
    return map.GetPixels()[((size_t)v * cTraceMap::SIZE + (size_t)u) * 4 + (size_t)channel];
}

static void TestTraceMap()
{
    cGroundTraces traces;
    traces.SetWanted(true);
    const int a = 0;
    static cTraceMap map, late;
    for (int i = 0; i <= 200; i++) {                    // one wheel goes 200 units, the map with it
        traces.Roll(&a, Vector((float)i - 100.0f, 0.0f, 5.0f), 0.6f, 4.0f);
        map.Follow(traces, (float)i - 100.0f, 0.0f);
    }
    CHECK(LookAt(map, 90.0f, 5.0f) > 235 && LookAt(map, 99.5f, 5.0f) > 235 && LookAt(map, 90.0f, 5.0f, 0) == 64);
    CHECK(abs(LookAt(map, 90.0f, 5.3f) - 128) < 20 && LookAt(map, 90.0f, 5.7f) == 0 && LookAt(map, 90.0f, 4.3f) == 0);
    map.ForgetChanges();
    map.Follow(traces, 100.0f, 0.0f);
    int changed = 0;
    for (int row = 0; row < cTraceMap::BLOCKS; row++)
        for (int column = 0; column < cTraceMap::BLOCKS; column++)
            changed += map.HasChanged(column, row);
    CHECK(changed == 0);                                // nothing new, nothing to send
    for (int i = 100; i >= -90; i--)                    // back to where the traces began: they are still there
        map.Follow(traces, (float)i, 0.0f);
    late.Follow(traces, -90.0f, 0.0f);                  // and the same as if it had been there at once
    CHECK(LookAt(map, -95.0f, 5.0f) > 235 && LookAt(map, -105.0f, 5.0f) == 0);
    int others = 0;
    for (size_t i = 0; i < (size_t)cTraceMap::SIZE * cTraceMap::SIZE; i++)
        others += abs(map.GetPixels()[i * 4 + 3] - late.GetPixels()[i * 4 + 3]) > 1;
    CHECK(others == 0);
    traces.Reset();
    map.Follow(traces, -90.0f, 0.0f);
    CHECK(LookAt(map, -95.0f, 5.0f) == 0);
}

// ---- what the sun sees

static void ToTile(const sShadowTile &tile, const float (&place)[3], float (&there)[3])
{
    for (int i = 0; i < 3; i++)
        there[i] = tile.toTile[0][i] * place[0] + tile.toTile[1][i] * place[1] + tile.toTile[2][i] * place[2] + tile.toTile[3][i];
}

static void TestSunShadows()
{
    sMatrix4 view = { { { 1.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f, 0.0f }, { -100.0f, -20.0f, 50.0f, 1.0f } } };
    const Vector light(0.6f, -0.8f, 0.0f);
    cSunShadows shadows;
    shadows.Begin(2048, 1);
    CHECK(shadows.Add(view, light) == 0 && shadows.m_tiles.size() == cSunShadows::TILES && shadows.Add(view, light) == -1);
    const float inFront[3] = { 100.0f, 20.0f, -45.0f };           // the camera is at 100, 20, -50 and looks along z
    const float above[3] = { 70.0f, 60.0f, -45.0f };              // towards the sun from there
    for (const sShadowTile &tile : shadows.m_tiles) {
        float a[3], b[3];
        ToTile(tile, inFront, a);
        ToTile(tile, above, b);
        CHECK(fabsf(a[0]) < 1.0f && fabsf(a[1]) < 1.0f && a[2] > 0.0f && a[2] < 1.0f);
        CHECK(fabsf(a[0] - b[0]) < 0.001f && fabsf(a[1] - b[1]) < 0.001f && fabsf((a[2] - b[2]) * tile.depth - 50.0f) < 0.01f);
        CHECK(tile.corner[0] + tile.size <= 2048.0f && tile.corner[1] + tile.size <= 2048.0f);
        CHECK(cSunShadows::Reaches(tile, above, 0.1f));
        const float behind[3] = { 3100.0f, -3980.0f, -45.0f }, beside[3] = { 100.0f, 20.0f, 5000.0f };
        CHECK(!cSunShadows::Reaches(tile, behind, 1.0f) && !cSunShadows::Reaches(tile, beside, 1.0f) && cSunShadows::Reaches(tile, beside, 5045.0f));
    }
    // When the camera moves, the pixels of a tile stay where they are in the world.
    const sShadowTile before = shadows.m_tiles[0];
    view.m[3][0] = -100.37f;
    view.m[3][2] = 50.21f;
    shadows.Begin(2048, 1);
    shadows.Add(view, light);
    for (int i = 0; i < 2; i++) {
        const float pixels = (shadows.m_tiles[0].toTile[3][i] - before.toTile[3][i]) * before.size * 0.5f;
        CHECK(fabsf(pixels - floorf(pixels + 0.5f)) < 0.01f);
    }
    shadows.Begin(2048, 2);
    for (int i = 0; i < 4; i++)
        CHECK(shadows.Add(view, light) == i * cSunShadows::TILES);
    CHECK(shadows.Add(view, light) == -1 && shadows.m_tiles[15].corner[0] == 1536.0f && shadows.m_tiles[15].corner[1] == 1536.0f);
    // A lamp 40 above the place in front of the camera
    view.m[3][0] = -100.0f;
    view.m[3][2] = 50.0f;
    sLightSettings lamp = {};
    lamp.type = LIGHT_POINT;
    lamp.position = Vector(100.0f, 60.0f, -38.0f);
    lamp.ambient = lamp.specular = sColour(0.0f, 0.0f, 0.0f, 0.0f);
    lamp.diffuse = sColour(0.0f, 80.0f, 0.0f, 1.0f);
    lamp.range = 100.0f;
    lamp.attenuation = 1.0f;
    CHECK(fabsf(cSunShadows::GetStrength(view, lamp) - 2.0f * 0.9744f * 0.9744f) < 0.001f);
    const int number = shadows.AddLamp(view, lamp);
    CHECK(number == 16);
    const sShadowTile byLamp = shadows.m_tiles[(size_t)number];
    CHECK(byLamp.corner[0] == 0.0f && byLamp.corner[1] == 2048.0f && byLamp.corner[1] + byLamp.size == (float)cSunShadows::GetHeight(2048));
    const float under[3] = { 100.0f, 20.0f, -38.0f }, halfway[3] = { 100.0f, 40.0f, -38.0f }, over[3] = { 100.0f, 80.0f, -38.0f }, away[3] = { 300.0f, 20.0f, -38.0f };
    float a[3], b[3];
    ToTile(byLamp, under, a);
    ToTile(byLamp, halfway, b);
    CHECK(fabsf(a[0]) < 0.001f && fabsf(a[1]) < 0.001f && fabsf(a[2] / 40.0f - 38.0f / 40.0f / 0.98f) < 0.001f && b[2] / 20.0f < a[2] / 40.0f);
    CHECK(fabsf(under[1] * byLamp.away[1] + under[0] * byLamp.away[0] + under[2] * byLamp.away[2] + byLamp.away[3] - 40.0f) < 0.001f);
    CHECK(cSunShadows::Reaches(byLamp, halfway, 0.1f) && !cSunShadows::Reaches(byLamp, over, 1.0f) && cSunShadows::Reaches(byLamp, over, 25.0f));
    CHECK(!cSunShadows::Reaches(byLamp, away, 1.0f) && cSunShadows::Reaches(byLamp, away, 200.0f));
    for (int i = 1; i <= cSunShadows::LAMPS; i++)
        CHECK((shadows.AddLamp(view, lamp) >= 0) == (i < cSunShadows::LAMPS));
    lamp.range = 30.0f;
    CHECK(cSunShadows::GetStrength(view, lamp) == 0.0f);
    shadows.Begin(2048, 1);
    CHECK(shadows.Add(view, Vector(0.0f, 0.0f, 0.0f)) == -1 && shadows.Add(view, Vector(0.0f, -1.0f, 0.0f)) == 0);

    const float places[2][4] = { { 1.0f, 2.0f, 3.0f, 99.0f }, { 3.0f, 2.0f, 3.0f, -99.0f } };
    float middle[3];
    unsigned char bytes[sizeof(places)];
    memcpy(bytes, places, sizeof(places));
    CHECK(FindBall(bytes, sizeof(places[0]), 2, middle) == 1.0f && middle[0] == 2.0f && middle[1] == 2.0f && middle[2] == 3.0f);
    CHECK(FindBall(bytes, sizeof(places[0]), 0, middle) < 0.0f);
}

// A box around the world with one colour on each side
static sSkyLight LightOfBox(const unsigned char (&sides)[6])
{
    cSkyLight sky;
    for (int side = 0; side < 6; side++) {
        unsigned char pixels[cSkyLight::SMALL * cSkyLight::SMALL * 4];
        memset(pixels, sides[side], sizeof(pixels));
        const int axis = side / 2, u = (axis + 1) % 3, v = (axis + 2) % 3;
        static const float corners[6][2] = { { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 0.0f, 1.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 1.0f } };
        for (int half = 0; half < 2; half++) {
            float places[3][3], uv[3][2];
            for (int i = 0; i < 3; i++) {
                const float (&corner)[2] = corners[half * 3 + i];
                uv[i][0] = corner[0];
                uv[i][1] = corner[1];
                places[i][axis] = side & 1 ? -5.0f : 5.0f;
                places[i][u] = corner[0] * 10.0f - 5.0f;
                places[i][v] = corner[1] * 10.0f - 5.0f;
            }
            sky.AddTriangle(places, uv, pixels);
        }
    }
    return sky.Finish();
}

static void TestSkyLight()
{
    // The same all around: from above comes more than from the ground, from the sides the average.
    const sSkyLight even = LightOfBox({ 200, 200, 200, 200, 200, 200 });
    for (int colour = 0; colour < 3; colour++) {
        CHECK(fabsf(even.way[0][colour] - 1.0f) < 0.001f && fabsf(even.way[1][colour]) < 0.01f && fabsf(even.way[3][colour]) < 0.01f);
        CHECK(fabsf(even.way[2][colour] - 0.65f / 1.35f) < 0.02f);
    }
    // Brighter where x is large, and what is below the horizon does not count.
    const sSkyLight bright = LightOfBox({ 255, 60, 128, 0, 128, 128 }), below = LightOfBox({ 255, 60, 128, 255, 128, 128 });
    CHECK(bright.way[1][0] > 0.3f && fabsf(bright.way[3][0]) < 0.01f && fabsf(bright.way[0][0] - 1.0f) < 0.001f);
    CHECK(memcmp(&bright, &below, sizeof(bright)) == 0);
    CHECK(fabsf(even.horizon[0] - 0.5776f) < 0.001f && even.haze > 0.0f && cSkyLight::Nothing().haze == 0.0f);
    const sSkyLight night = LightOfBox({ 0, 0, 0, 0, 0, 0 }), nothing = cSkyLight().Finish();
    CHECK(night.way[0][0] == 1.0f && night.way[2][0] == 0.0f && nothing.way[0][0] == 1.0f && nothing.way[2][0] == 0.0f);
}

// From the world to the picture and back again
// How far away a ray meets a triangle, 1e9 = it does not. As in follow.glsl
static float MeetTriangle(const sRayTriangle &t, const float (&from)[3], const float (&way)[3])
{
    const auto Cross = [](const float *a, const float *b, float (&to)[3]) {
        for (int i = 0; i < 3; i++)
            to[i] = a[(i + 1) % 3] * b[(i + 2) % 3] - a[(i + 2) % 3] * b[(i + 1) % 3];
    };
    const auto Dot = [](const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    float across[3], other[3];
    Cross(way, t.third, across);
    const float size = Dot(t.second, across), to[3] = { from[0] - t.start[0], from[1] - t.start[1], from[2] - t.start[2] };
    if (size == 0.0f)
        return 1.0e9f;
    Cross(to, t.second, other);
    const float u = Dot(to, across) / size, v = Dot(way, other) / size, distance = Dot(t.third, other) / size;
    return u >= 0.0f && v >= 0.0f && u + v <= 1.0f && distance > 0.0f ? distance : 1.0e9f;
}

static float FollowTree(const cRayTree &tree, const float (&from)[3], const float (&way)[3], size_t &most, size_t &visited)
{
    std::vector<uint32_t> waiting(1, 0);
    float best = 1.0e9f;
    while (!waiting.empty()) {
        most = std::max(most, waiting.size());
        const uint32_t number = waiting.back();
        waiting.pop_back();
        if (number >= RAY_LEAF) {
            const uint32_t first = number & RAY_FIRST;
            for (uint32_t i = first; i <= first + (number - RAY_LEAF) / RAY_COUNT; i++)
                best = std::min(best, MeetTriangle(tree.m_triangles[i], from, way));
            continue;
        }
        visited++;
        const sRayNode &node = tree.m_nodes[number];
        float nearest[2];
        bool meets[2];
        for (int side = 0; side < 2; side++) {
            float in = 0.0f, out = best;
            for (int i = 0; i < 3; i++) {
                const float a = (node.low[side][i] - from[i]) / way[i], b = (node.high[side][i] - from[i]) / way[i];
                in = std::max(in, std::min(a, b));
                out = std::min(out, std::max(a, b) * 1.000001f);
            }
            nearest[side] = in;
            meets[side] = in <= out && node.low[side][0] <= node.high[side][0];
        }
        const int far = meets[0] && meets[1] && nearest[0] > nearest[1] ? 0 : 1;        // the nearer one comes first
        if (meets[far])
            waiting.push_back(node.child[far]);
        if (meets[1 - far])
            waiting.push_back(node.child[1 - far]);
    }
    return best;
}

static void TestRayTree()
{
    uint32_t state = 1;
    const auto Random = [&state]() {                // 0 to 1
        state = state * 1664525u + 1013904223u;
        return (float)(state >> 8) / 16777216.0f;
    };
    enum { NOTHING, ONE, LEAF, TWO_LEAVES, CLOUD, GROUND, ONE_PLACE, LINE, NUM_SHAPES };
    static const size_t counts[NUM_SHAPES] = { 0, 1, 4, 5, 3000, 20000, 1000, 3000 };
    for (int shape = 0; shape < NUM_SHAPES; shape++) {
        std::vector<float> places;                  // five numbers for each point, as in a game's mesh
        std::vector<uint32_t> corners;
        const auto Put = [&](float x, float y, float z) { places.insert(places.end(), { x, y, z, -1.0e9f, 1.0e9f }); };
        if (shape == GROUND) {
            for (int i = 0; i < 101 * 101; i++)
                Put((float)(i % 101) - 50.0f, Random() * 2.0f - 10.0f, (float)(i / 101) - 50.0f);
            for (uint32_t i = 0; i < 100 * 100; i++) {
                const uint32_t a = i / 100 * 101 + i % 100;
                corners.insert(corners.end(), { a, a + 1, a + 101, a + 1, a + 102, a + 101 });
            }
        } else {
            for (size_t i = 0; i < counts[shape]; i++) {
                const float x = shape == ONE_PLACE ? 3.0f : shape == LINE ? powf(1.01f, (float)i * 0.3f) : Random() * 100.0f - 50.0f, y = shape <= CLOUD ? Random() * 100.0f - 50.0f : 0.0f;
                Put(x, y, shape >= ONE_PLACE ? 0.0f : Random() * 100.0f - 50.0f);
                Put(x + Random() * 5.0f, y + Random() * 5.0f, Random());
                Put(x - Random() * 5.0f, y + Random() * 5.0f, Random());
                if (shape == ONE_PLACE)
                    for (size_t k = 0; k < 15; k++)
                        places[places.size() - 15 + k] = places[k];
                const uint32_t first = (uint32_t)i * 3;
                corners.insert(corners.end(), { first, first + 1, first + 2 });
            }
        }
        const float *const data = places.empty() ? 0 : places.data();
        const size_t step = 5, count = corners.size() / 3;
        cRayTree tree;
        tree.Build(data, step, corners.data(), count, shape == GROUND || shape == TWO_LEAVES ? 4 : 1);
        for (int moved = 0; moved < 2; moved++) {
            if (moved) {
                for (size_t i = 0; i < places.size(); i++)
                    if (i % 5 < 3)
                        places[i] = places[i] * 1.5f + sinf((float)i);
                tree.Adapt(data, step, corners.data());
            }
            std::vector<int> found(count);
            for (const sRayTriangle &triangle : tree.m_triangles)
                found[triangle.number]++;
            int wrong = tree.m_triangles.size() != count || std::count(found.begin(), found.end(), 1) != (ptrdiff_t)count, hits = 0;
            size_t most = 0, visited = 0;
            const int numRays = shape == GROUND ? 300 : 1000;
            for (int i = 0; i < numRays; i++) {
                const float from[3] = { Random() * 100.0f - 50.0f, Random() * 100.0f - 50.0f, Random() * 100.0f - 50.0f };
                float way[3] = { Random() * 2.0f - 1.0f, Random() * 2.0f - 1.0f, Random() * 2.0f - 1.0f };
                if (count > 0 && i % 2 == 0) {      // to a triangle, or few would meet anything
                    const sRayTriangle &t = tree.m_triangles[(size_t)(Random() * (float)count) % count];
                    for (int k = 0; k < 3; k++)
                        way[k] = t.start[k] + (t.second[k] + t.third[k]) * 0.3f - from[k];
                }
                float best = 1.0e9f;
                for (const sRayTriangle &triangle : tree.m_triangles)
                    best = std::min(best, MeetTriangle(triangle, from, way));
                const float met = FollowTree(tree, from, way, most, visited);
                wrong += met < best || met > best;
                hits += best < 1.0e9f;
            }
            if (wrong || most > cRayTree::DEEPEST || (count > 0 && hits < numRays / 3)) {
                printf("game: tree for rays, shape %d, moved %d: %d wrong, %d hits, %d deep, %d wait\n", shape, moved, wrong, hits, tree.m_depth, (int)most);
                failed = 1;
            }
        }
    }
}

static void TestScreenRays()
{
    // Looks along z from 3 4 5, turned about y by 30 degrees; near 1, far 4000
    const float s = 0.5f, c = 0.8660254f, eye[3] = { 3.0f, 4.0f, 5.0f }, farthest = 4000.0f / 3999.0f;
    const float turn[3][3] = { { c, 0.0f, s }, { 0.0f, 1.0f, 0.0f }, { -s, 0.0f, c } };
    sMatrix4 toPicture = {};
    for (int i = 0; i < 4; i++) {
        float view[3];
        for (int j = 0; j < 3; j++)
            view[j] = i < 3 ? turn[i][j] : -(eye[0] * turn[0][j] + eye[1] * turn[1][j] + eye[2] * turn[2][j]);
        toPicture.m[i][0] = view[0] * 1.5f;
        toPicture.m[i][1] = view[1] * -2.0f;
        toPicture.m[i][2] = view[2] * farthest - (i == 3 ? farthest : 0.0f);
        toPicture.m[i][3] = view[2];
    }
    sScreenRays rays;
    CHECK(FindScreenRays(toPicture, rays));
    static const float places[3][3] = { { 5.0f, 4.0f, 9.0f }, { -20.0f, 10.0f, 60.0f }, { 300.0f, -50.0f, 900.0f } };
    for (const float (&place)[3] : places) {
        float seen[4];
        for (int j = 0; j < 4; j++)
            seen[j] = place[0] * toPicture.m[0][j] + place[1] * toPicture.m[1][j] + place[2] * toPicture.m[2][j] + toPicture.m[3][j];
        const float x = seen[0] / seen[3], y = seen[1] / seen[3], nearness = rays.nearness[0] * (seen[2] / seen[3]) + rays.nearness[1];
        for (int j = 0; j < 3; j++)
            CHECK(fabsf((rays.middle[j] + x * rays.right[j] + y * rays.down[j]) / nearness - (place[j] - eye[j])) < 0.002f * seen[3]);
    }
    // The camera goes on by 1, 0.5, 2: where was what is seen now?
    sMatrix4 before = toPicture;
    for (int j = 0; j < 4; j++)
        before.m[3][j] += 1.0f * toPicture.m[0][j] + 0.5f * toPicture.m[1][j] + 2.0f * toPicture.m[2][j];
    sScreenMovement movement;
    CHECK(FindScreenMovement(toPicture, before, movement));
    for (const float (&place)[3] : places) {
        float now[4], then[4], found[4];
        for (int j = 0; j < 4; j++) {
            now[j] = place[0] * toPicture.m[0][j] + place[1] * toPicture.m[1][j] + place[2] * toPicture.m[2][j] + toPicture.m[3][j];
            then[j] = place[0] * before.m[0][j] + place[1] * before.m[1][j] + place[2] * before.m[2][j] + before.m[3][j];
        }
        for (int j = 0; j < 4; j++)
            found[j] = now[0] / now[3] * movement.toBefore[0][j] + now[1] / now[3] * movement.toBefore[1][j] +
                       (now[2] - now[3]) / now[3] * movement.toBefore[2][j] + movement.toBefore[3][j];
        CHECK(fabsf(found[0] / found[3] - then[0] / then[3]) < 0.0005f && fabsf(found[1] / found[3] - then[1] / then[3]) < 0.0005f);
        // Endlessly far away it stays, as the camera has not turned.
        float sky[3];
        for (int j = 0; j < 3; j++)
            sky[j] = 0.3f * movement.sky[0][j] - 0.4f * movement.sky[1][j] + movement.sky[2][j];
        CHECK(fabsf(sky[0] / sky[2] - 0.3f) < 0.0001f && fabsf(sky[1] / sky[2] + 0.4f) < 0.0001f);
    }
    // Fewer pixels: neighbours stay neighbours, and nothing is lost at the border.
    const cRect left = GetDrawnArea(cRect(0, 0, 427, 301), 1.0f / 1.7f), right = GetDrawnArea(cRect(427, 0, 854, 301), 1.0f / 1.7f), all = GetDrawnArea(cRect(0, 0, 1281, 301), 1.0f / 1.7f);
    CHECK(left.x == 0 && left.x + left.w == right.x && right.x + right.w == all.w && all.w == 754 && left.h == all.h && right.h == 177);
    CHECK(GetDrawnArea(cRect(3, 5, 641, 479), 1.0f).w == 641 && GetDrawnArea(cRect(0, 0, 1920, 1080), 0.5f).h == 540);
    float place[2];
    FindPixelPlace(0, place);
    CHECK(place[0] == 0.0f && place[1] == -1.0f / 6.0f);
    FindPixelPlace(7, place);
    CHECK(place[0] == -0.4375f && place[1] == 7.0f / 18.0f);
    for (int i = 0; i < 4; i++)             // without a vanishing point
        toPicture.m[i][3] = i == 3 ? 1.0f : 0.0f;
    CHECK(!FindScreenRays(toPicture, rays));
    CHECK(!FindScreenRays(sMatrix4{}, rays));
}

// ---- pictures ahead of the last step

static void TestExpectedPlace()
{
    const Quaternion level(Vector(0.0f, 0.0f, 0.0f), 1.0f);
    sExpectedPlace place = {};
    const auto step = [&](float before, float now, bool isNew) { FindExpectedPlace(place, Vector(before, 0.0f, 0.0f), Vector(now, 0.0f, 0.0f), level, level, isNew); };
    step(3.0f, 4.0f, true);
    CHECK(place.lastPosition.x == 4.0f && place.position.x == 4.0f);
    step(4.0f, 5.0f, false);
    CHECK(place.lastPosition.x == 4.0f && place.position.x == 6.0f);
    step(5.0f, 6.25f, false);
    CHECK(place.lastPosition.x == 6.0f && place.position.x == 7.5f);       // from the last one on, without a jump
    step(6.25f, 6.25f, false);
    CHECK(place.lastPosition.x == 7.5f && place.position.x == 6.25f);      // a wall
    step(6.25f, 6.0f, false);
    CHECK(place.lastPosition.x == 6.25f && place.position.x == 5.75f);
    step(6.0f, 500.0f, false);
    CHECK(place.position.x == 500.0f);                                      // put somewhere else
    step(500.0f, 500.0f, false);
    step(500.0f, 500.0f, false);
    CHECK(place.lastPosition.x == 500.0f && place.position.x == 500.0f);
    // It turns evenly, and the same rotation may come with the other sign.
    const auto turned = [](float angle, float sign) { return Quaternion(Vector(0.0f, sinf(angle) * sign, 0.0f), cosf(angle) * sign); };
    const Vector here(0.0f, 0.0f, 0.0f);
    FindExpectedPlace(place, here, here, turned(0.0f, 1.0f), turned(0.05f, 1.0f), true);
    FindExpectedPlace(place, here, here, turned(0.05f, 1.0f), turned(0.1f, -1.0f), false);
    CHECK(fabsf(fabsf(place.facing.y) - sinf(0.15f)) < 0.001f && fabsf(fabsf(place.facing.w) - cosf(0.15f)) < 0.001f);
    FindExpectedPlace(place, here, here, turned(0.1f, 1.0f), turned(1.0f, 1.0f), false);
    CHECK(place.facing.y == turned(1.0f, 1.0f).y);                          // too far
}

// ---- when to read the keys

static void TestScreenPace()
{
    // A screen that takes a picture every 16 ms, `work` long after its keys, and only those that are there 1.5 ms before.
    struct sScreen {
        cScreenPace pace;
        int         late = 0;
        float       delay = 0.0f;

        void Run(int pictures, float work)
        {
            late = 0;
            for (int i = 0; i < pictures; i++) {
                if (pace.MostWaiting()) {
                    pace.Count(16.0f, 0.0f);
                    delay = 32.0f;
                    continue;
                }
                const float pause = pace.GetPause(), interval = pause + work + 1.5f <= 16.0f ? 16.0f : 16.0f * ceilf((pause + work + 1.5f) / 16.0f);
                late += interval > 16.0f;
                delay = interval - pause;
                pace.Count(interval, work);
            }
        }
    } screen;
    screen.pace.Start(16.0f);
    CHECK(screen.pace.GetPause() == 0.0f && screen.pace.MostWaiting() == 0);
    screen.Run(2000, 2.0f);
    CHECK(screen.late == 0 && screen.delay > 3.5f && screen.delay < 6.0f);
    screen.Run(1, 9.0f);                        // suddenly more to do: one late picture at most, then the keys are read earlier
    CHECK(screen.late <= 1);
    screen.Run(100, 9.0f);
    CHECK(screen.late == 0 && screen.delay < 14.0f);
    screen.Run(1, 200.0f);                      // loading
    screen.Run(4000, 9.0f);
    CHECK(screen.late <= 1 && screen.delay < 14.0f && screen.pace.MostWaiting() == 0);
    screen.Run(20, 20.0f);                      // it cannot be done in time: one waits
    CHECK(screen.pace.MostWaiting() == 1);
    int numLate = 0;                            // every second one a little too late is enough, too
    cScreenPace slow;
    slow.Start(16.0f);
    for (int i = 0; i < 20; i++) {
        numLate += slow.MostWaiting() == 0 && i % 2;
        slow.Count(i % 2 ? 32.0f : 16.0f, 15.0f);
    }
    CHECK(slow.MostWaiting() == 1 && numLate == 3);
    screen.Run(20000, 20.0f);                   // and it is tried again seldom
    CHECK(screen.late < 40);
    screen.Run(8000, 5.0f);
    CHECK(screen.pace.MostWaiting() == 0 && screen.delay < 10.0f);

    // A system that takes a picture at the one time and shows it at the next. From picture `direct` on the screen takes them itself.
    struct sSystem {
        cScreenPace pace;
        int         late = 0, waiting = 0;
        float       delay = 0.0f;

        void Run(int pictures, float work, int direct)
        {
            late = 0;
            for (int i = 0; i < pictures; i++) {
                const int   extra = i < direct;
                waiting = pace.MostWaiting();
                if (pace.IsQueuing()) {
                    pace.Count(0.0f, 0.0f);
                    continue;
                }
                const float pause = pace.GetPause();
                const float taken = 16.0f * ceilf((pause + work + 1.5f) / 16.0f);       // after the time from which the pause counts
                delay = taken + 16.0f * (float)std::max(extra, waiting) - pause;
                const float interval = taken + 16.0f * (float)std::max(extra - waiting, 0);
                late += interval > 16.0f;
                if (waiting == 0 && pace.CountHeld(taken + 16.0f * (float)extra - pause - work))
                    continue;
                pace.Count(interval, work);
            }
        }
    } system;
    system.pace.Start(16.0f);
    system.Run(2000, 4.0f, 2000);
    CHECK(system.late <= 6 && system.waiting == 1 && system.delay < 16.0f + 8.5f);
    system.Run(20000, 9.0f, 20000);             // tried seldom
    CHECK(system.late <= 7 && system.delay < 16.0f + 14.0f);
    system.Run(12000, 4.0f, 0);                 // now full screen: found at the next try
    CHECK(system.late <= 1 && system.waiting == 0 && system.delay < 9.0f);
    system.Run(30, 20.0f, 0);
    CHECK(system.pace.IsQueuing());

    screen.pace.Start(0.0f);                    // nobody knows the screen
    screen.Run(100, 2.0f);
    CHECK(screen.pace.GetPause() == 0.0f && screen.pace.MostWaiting() == 0);
}

// ---- which images of a picture share memory

static void TestGraphMemory()
{
    // Each only until the next has it: two places are enough. One that is always there gets its own.
    std::vector<sGraphPlace> chain;
    for (int i = 0; i < 6; i++)
        chain.push_back({ 1000, 256, i, i + 1, 0 });
    CHECK(PlaceInMemory(chain) == 2024 && chain[0].offset == chain[2].offset && chain[1].offset == chain[5].offset);
    chain.push_back({ 100, 1, 0, 6, 0 });
    CHECK(PlaceInMemory(chain) == 2124);
    std::vector<sGraphPlace> none;
    CHECK(PlaceInMemory(none) == 0);

    unsigned random = 1;
    const auto Next = [&random](unsigned below) {
        random = random * 1103515245u + 12345u;
        return (random >> 16) % below;
    };
    int wrong = 0;
    for (int turn = 0; turn < 2000; turn++) {
        std::vector<sGraphPlace> places(1 + Next(12));
        uint64_t apart = 0, end = 0;
        for (sGraphPlace &place : places) {
            const int first = (int)Next(10);
            place = { 1 + Next(5000), (uint64_t)1 << Next(9), first, first + (int)Next(5), 0 };
            apart += place.size + place.alignment;
        }
        const uint64_t all = PlaceInMemory(places);
        for (size_t i = 0; i < places.size(); i++) {
            const sGraphPlace &a = places[i];
            end = a.offset + a.size > end ? a.offset + a.size : end;
            wrong += a.offset % a.alignment != 0;
            for (size_t j = 0; j < i; j++) {
                const sGraphPlace &b = places[j];
                wrong += a.first <= b.last && b.first <= a.last && a.offset < b.offset + b.size && b.offset < a.offset + a.size;
            }
        }
        wrong += all != end || all > apart;
    }
    CHECK(wrong == 0);
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "/gamesounds") == 0)
        TestGameSounds();
    else if (argc > 1 && strcmp(argv[1], "/gamemusic") == 0)
        TestGameMusic();
    else if (argc > 1 && strcmp(argv[1], "/gamemovies") == 0)
        TestGameMovies();
    else {
        remove("gametest.tmp/settings.ini");
        CHECK(PlatformSetDataFolder("gametest.tmp"));       // neither reads nor changes the settings of whoever runs this
        g_controlInterface->field8 = 60;        // steps in a second, and how many for each input, as in the game
        g_controlInterface->fieldC = 2;
        TestNetMessages();
        TestRandomBytes();
        TestNetInbox();
        TestNetworkManager();
        TestLeavingARace();
        TestNetValues();
        TestLobby();
        TestOverlayCorners();
        TestTextureImages();
        TestMovieButtons();
        TestNewControllers();
        TestReadAgain();
        TestFollowTime();
        TestGamepadLayout();
        TestPlaceTexts();
        TestVulkanMemory();
        TestExpectedPlace();
        TestScreenPace();
        TestGraphMemory();
        TestMaterialRules();
        TestGroundTraces();
        TestTraceMap();
        TestSunShadows();
        TestSkyLight();
        TestScreenRays();
        TestRayTree();
        TestMemoryInMovies();
        TestGameFolder();
        TestDataFolder();
        TestPlayerNames();
        TestBossCars();
    }
    puts(failed ? "game: FAILED" : "game: ok");
    fflush(stdout);
    _Exit(failed);          // without the game's own shutdown
}
