// Tests the forces of wheels and joysticks (src/platform/sdl/Force.cpp) from the game's cInputDevice to the device: makes a device with uinput and
// looks at what arrives there. "forcetest watch 30" only makes a wheel for 30 seconds, for the game, and prints what it gets. Linux only, and the user needs the right to write to /dev/uinput. Exit code 1: something failed, 77: not possible here.
#include <atomic>
#include <errno.h>
#include <fcntl.h>
#include <linux/uinput.h>
#include <map>
#include <mutex>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <thread>
#include <unistd.h>
#include <SDL3/SDL.h>
#include "InputDevice.h"
#include "InputManager.h"
#include "PlatformInput.h"

static int failed;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); failed = 1; } } while (0)

struct sReceived {
    ff_effect effect;
    int       starts;       // how often it was started
    bool      running;
};

// The device as the driver of a real one would see it
class cMadeUpDevice {
public:
    cMadeUpDevice(const char *name, unsigned short vendor, unsigned short product, const int *forces, int forceCount, bool print = false)
        : m_file(open("/dev/uinput", O_RDWR | O_NONBLOCK | O_CLOEXEC)), m_autocentre(-1), m_changes(0), m_print(print), m_end(false)
    {
        if (m_file < 0)
            return;
        ioctl(m_file, UI_SET_EVBIT, EV_KEY);
        ioctl(m_file, UI_SET_EVBIT, EV_ABS);
        ioctl(m_file, UI_SET_EVBIT, EV_FF);
        for (int button = BTN_TRIGGER; button < BTN_TRIGGER + 10; button++)
            ioctl(m_file, UI_SET_KEYBIT, button);
        for (int i = 0; i < forceCount; i++)
            ioctl(m_file, UI_SET_FFBIT, forces[i]);
        for (int axis : { ABS_X, ABS_Y, ABS_Z }) {
            uinput_abs_setup setup = {};
            setup.code = (__u16)axis;
            setup.absinfo.minimum = -32767;
            setup.absinfo.maximum = 32767;
            ioctl(m_file, UI_ABS_SETUP, &setup);
        }
        uinput_setup setup = {};
        setup.id.bustype = BUS_USB;
        setup.id.vendor = vendor;
        setup.id.product = product;
        setup.id.version = 1;
        setup.ff_effects_max = 16;
        snprintf(setup.name, sizeof(setup.name), "%s", name);
        if (ioctl(m_file, UI_DEV_SETUP, &setup) != 0 || ioctl(m_file, UI_DEV_CREATE) != 0) {
            close(m_file);
            m_file = -1;
            return;
        }
        m_thread = std::thread(&cMadeUpDevice::Run, this);
    }
    ~cMadeUpDevice()
    {
        if (m_file < 0)
            return;
        m_end = true;
        m_thread.join();
        ioctl(m_file, UI_DEV_DESTROY);
        close(m_file);
    }
    cMadeUpDevice(const cMadeUpDevice &) = delete;
    cMadeUpDevice &operator=(const cMadeUpDevice &) = delete;

    bool IsThere() const { return m_file >= 0; }
    int GetAutocentre() const { return m_autocentre; }
    int GetChanges() const { return m_changes; }
    size_t Count()
    {
        std::lock_guard<std::mutex> lock(m_lock);
        return m_effects.size();
    }

    // The effects by their type: a push that ends by itself is another one than one that does not.
    sReceived Get(int type, bool ends)
    {
        std::lock_guard<std::mutex> lock(m_lock);
        for (const auto &entry : m_effects)
            if (entry.second.effect.type == type && (entry.second.effect.replay.length != 0) == ends)
                return entry.second;
        return sReceived();
    }

private:
    void Run()
    {
        while (!m_end) {
            pollfd wait = { m_file, POLLIN, 0 };
            if (poll(&wait, 1, 20) <= 0)
                continue;
            input_event event;
            while (read(m_file, &event, sizeof(event)) == (ssize_t)sizeof(event))
                Handle(event);
        }
    }
    void Handle(const input_event &event)
    {
        if (event.type == EV_UINPUT && event.code == UI_FF_UPLOAD) {
            uinput_ff_upload upload = {};
            upload.request_id = (__u32)event.value;
            ioctl(m_file, UI_BEGIN_FF_UPLOAD, &upload);
            {
                std::lock_guard<std::mutex> lock(m_lock);
                m_effects[upload.effect.id].effect = upload.effect;
            }
            m_changes++;
            if (m_print)
                Print(upload.effect);
            upload.retval = 0;
            ioctl(m_file, UI_END_FF_UPLOAD, &upload);
        } else if (event.type == EV_UINPUT && event.code == UI_FF_ERASE) {
            uinput_ff_erase erase = {};
            erase.request_id = (__u32)event.value;
            ioctl(m_file, UI_BEGIN_FF_ERASE, &erase);
            {
                std::lock_guard<std::mutex> lock(m_lock);
                m_effects.erase((int)erase.effect_id);
            }
            erase.retval = 0;
            ioctl(m_file, UI_END_FF_ERASE, &erase);
        } else if (event.type == EV_FF && event.code == FF_AUTOCENTER) {
            m_autocentre = event.value;
        } else if (event.type == EV_FF && event.code != FF_GAIN) {
            std::lock_guard<std::mutex> lock(m_lock);
            sReceived &received = m_effects[event.code];
            received.running = event.value != 0;
            if (m_print)
                printf("%s effect %d\n", event.value != 0 ? "start" : "stop", event.code);
            if (event.value != 0)
                received.starts++;
        }
    }

    static void Print(const ff_effect &effect)
    {
        const bool resists = effect.type == FF_SPRING || effect.type == FF_FRICTION;
        printf("set effect %d: %s %.3f, %d ms\n", effect.id,
               effect.type == FF_SPRING ? "spring" : effect.type == FF_FRICTION ? "friction" : effect.type == FF_PERIODIC ? "vibration" : "push",
               (resists ? effect.u.condition[0].right_coeff : effect.type == FF_PERIODIC ? effect.u.periodic.magnitude : effect.u.constant.level) / 32767.0,
               effect.replay.length);
    }

    int                      m_file;
    std::atomic<int>         m_autocentre, m_changes;
    const bool               m_print;
    std::atomic<bool>        m_end;
    std::mutex               m_lock;
    std::map<int, sReceived> m_effects;
    std::thread              m_thread;
};

// Until `done` or for at most five seconds: starting and stopping arrives a little later.
template <class tDone> static bool WaitFor(tDone done)
{
    const Uint64 start = SDL_GetTicks();
    while (!done()) {
        if (SDL_GetTicks() - start > 5000)
            return false;
        SDL_PumpEvents();
        PlatformUpdateControllers();
        g_inputManager->Poll();
        SDL_Delay(2);
    }
    return true;
}

static bool IsAbout(int value, float part)
{
    const int wanted = (int)(part * 32767.0f);
    return value >= wanted - 2 && value <= wanted + 2;
}

static void TestForces(cMadeUpDevice &made, cInputDevice *device, bool wheel)
{
    auto Runs = [&](int type, bool ends) { return WaitFor([&] { return made.Get(type, ends).running; }); };
    auto Rests = [&](int type, bool ends) { return WaitFor([&] { return !made.Get(type, ends).running; }); };

    CHECK(made.Count() == 6);
    CHECK(WaitFor([&] { return made.GetAutocentre() == 0; }));
    device->ApplySpring(0.5f);          // not switched on yet
    g_inputManager->Poll();
    SDL_Delay(50);
    CHECK(!made.Get(FF_SPRING, false).running);
    g_inputManager->Reset(1);

    device->ApplySpring(0.5f);
    CHECK(Runs(FF_SPRING, false));
    ff_effect effect = made.Get(FF_SPRING, false).effect;
    CHECK(IsAbout(effect.u.condition[0].right_coeff, 0.5f) && IsAbout(effect.u.condition[0].left_coeff, 0.5f));
    CHECK(effect.u.condition[0].right_saturation == 0xffff && effect.u.condition[0].left_saturation == 0xffff);
    CHECK(effect.u.condition[0].deadband == 0 && effect.u.condition[0].center == 0);
    CHECK(IsAbout(effect.u.condition[1].right_coeff, wheel ? 0.0f : 0.5f));

    // The game repeats spring and friction all the time: only a change goes to the device, and it is not started again.
    const int changes = made.GetChanges();
    for (int i = 0; i < 20; i++) {
        device->ApplySpring(0.5f);
        g_inputManager->Poll();
    }
    CHECK(made.GetChanges() == changes);
    device->ApplySpring(1.0f);
    CHECK(WaitFor([&] { return IsAbout(made.Get(FF_SPRING, false).effect.u.condition[0].right_coeff, 1.0f); }));
    CHECK(made.GetChanges() == changes + 1 && made.Get(FF_SPRING, false).starts == 1);

    device->ApplyFriction(0.25f);
    CHECK(Runs(FF_FRICTION, false));
    CHECK(IsAbout(made.Get(FF_FRICTION, false).effect.u.condition[0].left_coeff, 0.25f));
    CHECK(made.Get(FF_SPRING, false).running);

    // To one side and to the other. 0x4000 is the left, 0xc000 the right.
    device->ApplyConstantForce(0, 0.4f);
    CHECK(Runs(FF_CONSTANT, false));
    effect = made.Get(FF_CONSTANT, false).effect;
    CHECK(effect.direction == 0x4000 && IsAbout(effect.u.constant.level, 0.4f) && effect.replay.length == 0);
    device->ApplyConstantForce(0, -0.4f);
    CHECK(WaitFor([&] { return made.Get(FF_CONSTANT, false).effect.u.constant.level < 0 || made.Get(FF_CONSTANT, false).effect.direction == 0xc000; }));
    effect = made.Get(FF_CONSTANT, false).effect;
    CHECK(effect.direction == (wheel ? 0x4000 : 0xc000) && IsAbout(effect.u.constant.level, wheel ? -0.4f : 0.4f));
    device->RemoveConstantForce();
    CHECK(Rests(FF_CONSTANT, false));

    // A jolt is started each time, also with the same strength.
    device->ApplyJolt(0.5f);
    CHECK(WaitFor([&] { return made.Get(FF_CONSTANT, true).starts == 1; }));
    effect = made.Get(FF_CONSTANT, true).effect;
    CHECK(effect.replay.length == 100 && effect.u.constant.envelope.attack_length == 0);
    CHECK(IsAbout(effect.u.constant.level, wheel ? 0.5f : 0.7071f));
    device->ApplyJolt(0.5f);
    CHECK(WaitFor([&] { return made.Get(FF_CONSTANT, true).starts == 2; }));

    device->ApplySinePeriodic(100.0f, 0.5f);
    CHECK(Runs(FF_PERIODIC, false));
    effect = made.Get(FF_PERIODIC, false).effect;
    CHECK(effect.u.periodic.waveform == FF_SINE && effect.u.periodic.period == 100 && IsAbout(effect.u.periodic.magnitude, 0.5f));
    device->RemoveSinePeriodic();
    CHECK(Rests(FF_PERIODIC, false));

    device->ApplyRumble(80.0f, 1.0f, 1.5f);
    CHECK(WaitFor([&] { return made.Get(FF_PERIODIC, true).starts == 1; }));
    effect = made.Get(FF_PERIODIC, true).effect;
    CHECK(effect.replay.length == 1500 && effect.u.periodic.period == 125 && IsAbout(effect.u.periodic.magnitude, 1.0f));
    CHECK(effect.u.periodic.envelope.attack_length == 300 && effect.u.periodic.envelope.fade_length == 500);

    // Off ends everything, and the wheel gets its own spring back at the end.
    g_inputManager->Reset(0);
    for (int type : { FF_SPRING, FF_FRICTION, FF_CONSTANT, FF_PERIODIC })
        for (bool ends : { false, true })
            CHECK(Rests(type, ends));
}

static const int ALL_FORCES[] = { FF_CONSTANT, FF_PERIODIC, FF_SINE, FF_SPRING, FF_FRICTION, FF_GAIN, FF_AUTOCENTER };

// 0 = the device does not turn up
static int TestDevice(const char *name, unsigned short vendor, unsigned short product, bool wheel)
{
    cMadeUpDevice made(name, vendor, product, ALL_FORCES, (int)SDL_arraysize(ALL_FORCES));
    if (!made.IsThere()) {
        printf("no device: /dev/uinput: %s\n", strerror(errno));
        return 0;
    }
    CHECK(g_inputManager->Initialise());
    cInputDevice *device = nullptr;
    const bool found = WaitFor([&] { return (device = g_inputManager->GetDevice(0, 3)) != nullptr; });
    CHECK(found);
    if (found) {
        CHECK(device->IsAForceFeedbackDevice() && g_inputManager->GetDevice(1, 3) == nullptr);
        if (device->IsAForceFeedbackDevice())
            TestForces(made, device, wheel);
    }
    g_inputManager->ShutDown();
    SDL_Delay(100);
    CHECK(made.GetAutocentre() == 0xffff && made.Count() == 0);
    return 1;
}

// One that only vibrates keeps its motors.
static void TestGamepad()
{
    static const int forces[] = { FF_RUMBLE, FF_PERIODIC, FF_SINE, FF_GAIN };
    cMadeUpDevice made("Made-up pad", 0x1209, 0x0003, forces, (int)SDL_arraysize(forces));
    CHECK(made.IsThere() && g_inputManager->Initialise());
    CHECK(WaitFor([&] { return g_inputManager->GetDevice(0, 3) != nullptr; }));
    cInputDevice *device = g_inputManager->GetDevice(0, 3);
    if (device) {
        CHECK(device->IsAForceFeedbackDevice());
        g_inputManager->Reset(1);
        device->ApplySpring(1.0f);
        device->ApplyConstantForce(0, 1.0f);
        CHECK(WaitFor([&] { return made.Get(FF_RUMBLE, true).running; }));
        CHECK(made.Get(FF_SPRING, false).effect.type == 0);
    }
    g_inputManager->ShutDown();
}

static int Watch(int seconds)
{
    cMadeUpDevice made("Made-up wheel", 0x046d, 0xc24f, ALL_FORCES, (int)SDL_arraysize(ALL_FORCES), true);
    if (!made.IsThere())
        return 77;
    SDL_Delay((Uint32)seconds * 1000);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 3 && strcmp(argv[1], "watch") == 0)
        return Watch(atoi(argv[2]));
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (!TestDevice("Made-up wheel", 0x046d, 0xc24f, true)) {       // the numbers of a wheel that SDL knows as one
        puts("forces: skipped");
        return 77;
    }
    TestDevice("Made-up joystick", 0x1209, 0x0002, false);
    TestGamepad();
    SDL_Quit();
    puts(failed ? "forces: FAILED" : "forces: ok");
    return failed;
}
