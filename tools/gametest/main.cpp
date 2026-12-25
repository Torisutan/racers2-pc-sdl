// Tests parts of the game that the original does not have or does differently, so that retailtest cannot compare them. Needs no game
// data without arguments. Exit code 1: something failed.
#include <atomic>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "ControlGeneric.h"
#include "File.h"
#include "FileData.h"
#include "InputDevice.h"
#include "InputManager.h"
#include "Music.h"
#include "PlatformFile.h"
#include "PlatformTime.h"
#include "SecondaryControls.h"
#include "SoundMixer.h"
#ifdef LR2_DIRECTX
#include "SoundEngine.h"
#endif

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

// Every sound file of the game, read as the game reads it. 32-bit Windows compares with the reader of the original.
static void TestGameSounds()
{
    cFileCat *files = cFileCat::GetFileCat();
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
#ifdef LR2_DIRECTX
        // The original takes the 8 bytes in front of the samples for samples and leaves out the last 8 (docs/BUGS.md).
        WAVEFORMATEX  *format;
        unsigned char *bytes;
        int            size, encoding;
        CHECK(DSParseWaveResource(data.data(), &format, &bytes, &size, &encoding));
        std::vector<unsigned char> original((size_t)size);
        DSCopyWaveData(original.data(), bytes, size, encoding);
        CHECK(samples->frequency == (int)format->nSamplesPerSec && samples->channels == format->nChannels);
        const int width = encoding / 8, extra = 8 / width;
        bool same = samples->frames == size / width;
        for (int j = extra; same && j < samples->frames; j++) {
            const size_t at = (size_t)(j * width);
            const int value = width == 2 ? (short)(original[at] | original[at + 1] << 8) : (original[at] - 128) * 256;
            same = samples->data[j - extra] == value;
        }
        if (!same) {
            printf("not as in the original: %s\n", name);
            failed = 1;
        }
#endif
        FreeSoundSamples(samples);
    }
    printf("%d sound files read\n", sounds);
    CHECK(sounds > 0);
}

// Every music file of the game. 32-bit Windows compares with the decoder of the original; the number at the end is the same everywhere.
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
#ifdef LR2_DIRECTX
            // The original's player without a sound card: its headers are filled in here as OpenWaveFile does it.
            cStreamingMusic original("no such file", 1, 0);
            cPlatformFile  *file = PlatformOpenFile(path, FILE_MODE_READ);
            std::vector<unsigned char> start(1024);
            const int read = PlatformReadFile(file, start.data(), 1024);
            int place = 12;
            while (place + 8 < read && memcmp(&start[(size_t)place], "data", 4) != 0) {
                const cFileReader chunk(&start[(size_t)place + 4], 4);
                const int size = cFileReader(chunk).Int();
                if (memcmp(&start[(size_t)place], "fmt ", 4) == 0)
                    memcpy(&original.m_format, &start[(size_t)place + 8], 0x32);
                place += 8 + size;
            }
            original.m_file = file;
            original.m_dataSize = cFileReader(&start[(size_t)place + 4], 4).Int();
            original.m_dataOffset = (unsigned int)place + 8;
            original.m_filePosition = 0;
            original.m_loop = 1;
            original.m_samplesPerBlockTwice = original.m_samplesPerBlock * 2;
            original.m_blockHeaderSize = original.m_format.nBlockAlign - original.m_samplesPerBlock;
            original.m_ring = (sStreamingMusicRing *)GlobalAlloc(GPTR, (SIZE_T)(original.m_format.nBlockAlign + original.m_samplesPerBlockTwice * 2) + sizeof(sStreamingMusicRing));
            original.Rewind();
            original.m_ring->m_block = original.m_ring->m_data;
            original.m_ring->m_samples = (short *)&original.m_ring->m_data[original.m_format.nBlockAlign];
            original.m_numBlocks = (original.m_dataSize + original.m_format.nBlockAlign - 1) / original.m_format.nBlockAlign;
            original.m_numSamples = (original.m_dataSize - original.m_numBlocks * original.m_blockHeaderSize) * 2;
            if (original.m_numSamples != music.Frames() * 2) {
                printf("%s: %d samples instead of %d\n", path, music.Frames() * 2, original.m_numSamples);
                failed = 1;
            }
            static short theirs[cMusicFile::MAX_FRAMES * 2];
#endif
            bool same = true;
            for (int left = music.Frames() + 5000; left > 0;) {         // beyond the end, where it starts again
                const int frames = music.ReadBlock(block);
                if (frames == 0) {
                    printf("ends too early: %s\n", path);
                    failed = 1;
                    break;
                }
                left -= frames;
                for (int i = 0; i < frames * 2; i++)
                    sum = (sum ^ (uint16_t)block[i]) * 16777619u;
#ifdef LR2_DIRECTX
                original.ReadSamples(theirs, frames * 2);
                same = same && memcmp(theirs, block, (size_t)frames * 4) == 0;
#endif
            }
            if (!same) {
                printf("not as in the original: %s\n", path);
                failed = 1;
            }
        }
    }
#ifdef LR2_DIRECTX
    printf("music compared with the original\n");
#endif
    printf("%d music files read, sum %08x\n", files, (unsigned int)sum);
    CHECK(files > 0);
}

// Without arguments no game data is needed. "/gamesounds" and "/gamemusic", started in the folder of the game, test its sound and music files.
int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "/gamesounds") == 0)
        TestGameSounds();
    else if (argc > 1 && strcmp(argv[1], "/gamemusic") == 0)
        TestGameMusic();
    else
        TestNewControllers();
    puts(failed ? "game: FAILED" : "game: ok");
    fflush(stdout);
    _Exit(failed);          // without the game's own shutdown
}
