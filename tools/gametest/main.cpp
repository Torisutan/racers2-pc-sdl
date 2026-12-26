// Tests parts of the game that the original does not have or does differently, so that retailtest cannot compare them. Needs no game
// data without arguments. Exit code 1: something failed.
#include <atomic>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <initializer_list>
#include <string.h>
#include <vector>
#include "ControlGeneric.h"
#include "File.h"
#include "FileData.h"
#include "InputDevice.h"
#include "InputManager.h"
#include "MovieFile.h"
#include "MovieTextureRenderer.h"
#include "TGAReader.h"
#include "TextureImage.h"
#include "Music.h"
#include "Overlay.h"
#include "PlatformFile.h"
#include "PlatformThread.h"
#include "PlatformTime.h"
#include "SecondaryControls.h"
#include "SoundMixer.h"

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
static void AddToSum(uint32_t &sum, int value) { sum = (sum ^ (uint16_t)value) * 16777619u; }

// Every sound file of the game, read as the game reads it.
static void TestGameSounds()
{
    uint32_t sum = 2166136261u;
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
int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "/gamesounds") == 0)
        TestGameSounds();
    else if (argc > 1 && strcmp(argv[1], "/gamemusic") == 0)
        TestGameMusic();
    else if (argc > 1 && strcmp(argv[1], "/gamemovies") == 0)
        TestGameMovies();
    else {
        TestOverlayCorners();
        TestTextureImages();
        TestMovieButtons();
        TestNewControllers();
    }
    puts(failed ? "game: FAILED" : "game: ok");
    fflush(stdout);
    _Exit(failed);          // without the game's own shutdown
}
