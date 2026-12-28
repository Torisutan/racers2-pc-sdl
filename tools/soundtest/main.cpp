// Tests the mixer and the reader for sound files. Needs neither game data nor a sound card. Exit code 1: something failed.
#include <atomic>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <thread>
#include <vector>
#include "PlatformThread.h"
#include "Music.h"
#include "PlatformFile.h"
#include "PlatformTime.h"
#include "Sound3D.h"
#include "SoundMixer.h"

static int failed;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); failed = 1; } } while (0)

static cSoundSamples *Make(int frequency, int channels, const std::vector<int> &values)
{
    cSoundSamples *samples = CreateSoundSamples(frequency, channels, (int)values.size() / channels);
    for (size_t i = 0; i < values.size(); i++)
        samples->data[i] = (short)values[i];
    return samples;
}
static std::vector<int> Mix(cSoundMixer &mixer, int frames)
{
    std::vector<short> out((size_t)frames * 2, 77);
    mixer.Mix(out.data(), frames);
    return std::vector<int>(out.begin(), out.end());
}
typedef std::vector<int> Values;

static void TestPlaying()
{
    cSoundMixer mixer;
    CHECK(Mix(mixer, 2) == Values({ 0, 0, 0, 0 }));
    cSoundVoice *voice = mixer.CreateVoice(Make(44100, 1, { 100, -200, 300 }));
    CHECK(!voice->IsPlaying() && Mix(mixer, 1) == Values({ 0, 0 }));

    voice->Play(false);
    CHECK(voice->IsPlaying() && Mix(mixer, 2) == Values({ 100, 100, -200, -200 }) && voice->GetPosition() == 2);
    voice->Stop();
    CHECK(Mix(mixer, 1) == Values({ 0, 0 }) && voice->GetPosition() == 2);
    voice->Play(false);                                             // goes on
    CHECK(Mix(mixer, 2) == Values({ 300, 300, 0, 0 }) && !voice->IsPlaying() && voice->GetPosition() == 0);
    voice->SetPosition(1);
    voice->Play(true);
    CHECK(Mix(mixer, 4) == Values({ -200, -200, 300, 300, 100, 100, -200, -200 }) && voice->IsPlaying());
    voice->SetPosition(3);                                          // behind the end
    CHECK(voice->GetPosition() == 0);

    // Half and double speed, over the end of a loop as well.
    voice->SetFrequency(22050);
    CHECK(Mix(mixer, 7) == Values({ 100, 100, -50, -50, -200, -200, 50, 50, 300, 300, 200, 200, 100, 100 }));
    voice->SetPosition(0);
    voice->SetFrequency(88200);
    CHECK(Mix(mixer, 3) == Values({ 100, 100, 300, 300, -200, -200 }));

    // Sums, and what does not fit.
    voice->Stop();
    cSoundVoice *loud = mixer.CreateVoice(Make(44100, 2, { 30000, -30000, 30000, -30000 }));
    cSoundVoice *copy = mixer.CopyVoice(loud);
    CHECK(!copy->IsPlaying());
    loud->Play(true);
    CHECK(Mix(mixer, 1) == Values({ 30000, -30000 }));
    copy->Play(true);
    CHECK(Mix(mixer, 1) == Values({ 32766, -32766 }));               // too loud: both sides turned down by the same factor, 32767 / 60000
    mixer.ReleaseVoice(loud);                                       // the copy keeps the samples
    CHECK(Mix(mixer, 1) == Values({ 16384, -16384 }));               // stays down at first
    Values back = Mix(mixer, 11000);                                // a quarter of a second later it is as before
    int    steps = 0;
    for (size_t i = 2; i < back.size(); i += 2)
        steps += back[i] < back[i - 2] || back[i] > back[i - 2] + 2 || back[i + 1] != -back[i];
    CHECK(steps == 0 && back.back() == -30000);
    mixer.ReleaseVoice(copy);
    mixer.ReleaseVoice(0);
    CHECK(mixer.CreateVoice(0) == 0 && mixer.CopyVoice(0) == 0);
}

static void TestVolume()
{
    cSoundMixer  mixer;
    cSoundVoice *voice = mixer.CreateVoice(Make(44100, 1, Values(10, 10000)));
    const struct { int volume, pan, left, right; } cases[] = {      // -2000 is a tenth, -602 half
        { 0, 0, 10000, 10000 }, { -2000, 0, 1000, 1000 }, { -602, 0, 5000, 5000 }, { -10000, 0, 0, 0 }, { -20000, 0, 0, 0 },
        { 500, 0, 10000, 10000 }, { 0, 2000, 1000, 10000 }, { 0, -2000, 10000, 1000 }, { -2000, 2000, 100, 1000 }, { 0, 10000, 0, 10000 }
    };
    for (const auto &c : cases) {
        voice->Stop();
        voice->SetVolume(c.volume);
        voice->SetPan(c.pan);
        voice->Play(true);
        Values out = Mix(mixer, 1);
        CHECK(abs(out[0] - c.left) <= 1 && abs(out[1] - c.right) <= 1);
    }
    // While it plays, a new volume comes in small steps and is there after 256 frames.
    voice->Stop();
    voice->SetPan(0);
    voice->SetVolume(0);
    voice->Play(true);
    CHECK(Mix(mixer, 1)[0] == 10000);
    voice->SetVolume(-10000);
    Values out = Mix(mixer, 300);
    for (size_t i = 2; i < 600; i += 2)
        CHECK(out[i] <= out[i - 2] && out[i - 2] - out[i] <= 41);
    CHECK(out[0] > 9900 && out[508] > 0 && out[512] == 0);
}

// The pitch over a longer time, with a step that is no even number, and the same result whatever the size of the pieces.
static void TestPitch()
{
    Values wave;
    for (int i = 0; i < 22050; i++)
        wave.push_back((int)lrint(20000.0 * sin(i * 6.283185307179586 * 441.0 / 22050.0)));
    cSoundMixer  mixer, other;
    cSoundVoice *voice = mixer.CreateVoice(Make(22050, 1, wave));
    cSoundVoice *same = other.CreateVoice(Make(22050, 1, wave));
    voice->SetFrequency(33333);
    same->SetFrequency(33333);
    voice->Play(true);
    same->Play(true);
    Values whole = Mix(mixer, 44100), pieces;
    while (pieces.size() < whole.size()) {
        Values piece = Mix(other, (int)((whole.size() - pieces.size()) / 2 < 333 ? (whole.size() - pieces.size()) / 2 : 333));
        pieces.insert(pieces.end(), piece.begin(), piece.end());
    }
    CHECK(whole == pieces);
    int crossings = 0;
    double worst = 0.0;
    for (size_t i = 2; i < whole.size(); i += 2) {
        crossings += whole[i - 2] < 0 && whole[i] >= 0;
        const double exact = 20000.0 * sin((double)i / 2.0 * 6.283185307179586 * 441.0 * 33333.0 / 22050.0 / 44100.0);
        worst = fmax(worst, fabs(whole[i] - exact));
    }
    CHECK(crossings >= 665 && crossings <= 667);                    // 441 * 33333 / 22050 = 666.66
    CHECK(worst < 50.0);
}

static Vector MakeVector(double x, double y, double z)
{
    Vector v;
    v.x = (float)x;
    v.y = (float)y;
    v.z = (float)z;
    return v;
}

// Measured with DirectSound on Windows 11: a tone in a buffer with the settings of the game (cSoundOutput3D::CreateBuffer), its own
// output recorded. The listener is at 0 and looks along z. Decibels against the same tone in an ordinary buffer.
static void TestSpace()
{
    static const struct { double x, y, z, min, max, left, right; } places[] = {
        { 0, 0, 0, 10, 150, -7.8, -7.8 }, { 0, 0, 10, 10, 150, -7.8, -7.8 }, { 0, 0, 13, 10, 150, -10.1, -10.1 }, { 0, 0, 20, 10, 150, -13.8, -13.8 },
        { 0, 0, 80, 10, 150, -25.9, -25.9 }, { 0, 0, 150, 10, 150, -31.3, -31.3 }, { 0, 0, 400, 10, 150, -31.3, -31.3 },
        { 0, 0, 100, 40, 20, -7.8, -7.8 }, { 0, 0, -5, 10, 150, -7.8, -7.8 }, { 0, 5, 0, 10, 150, -7.8, -7.8 },
        { 1.29, 0, 4.83, 10, 150, -8.4, -7.3 }, { 2.5, 0, 4.33, 10, 150, -9.2, -6.8 }, { 4.33, 0, 2.5, 10, 150, -11.6, -5.8 },
        { 4.98, 0, 0.436, 10, 150, -18.6, -5.0 }, { 5, 0, 0, 10, 150, -100, -4.9 }, { -5, 0, 0, 10, 150, -4.9, -100 }, { 3, 0, -3, 10, 150, -10.1, -6.3 },
        { 30, 0, 30, 10, 150, -22.7, -18.9 }, { 40, 0, 0, 10, 150, -100, -16.9 }, { 3, 4, 3, 10, 150, -10.1, -6.3 }, { 3, 20, 3, 10, 150, -16.3, -12.5 },
        { 0.1, 0, 0, 10, 150, -8.0, -7.6 }, { 0.5, 0, 0, 10, 150, -8.8, -7.0 }, { 1, 0, 0, 10, 150, -10.0, -6.3 }, { 1.5, 0, 0, 10, 150, -11.8, -5.8 },
        { 2, 0, 0, 10, 150, -14.8, -5.3 }, { 3, 0, 0, 10, 150, -100, -4.9 }, { 1, 0, 1, 10, 150, -9.0, -6.9 }, { 0.5, 5, 0, 10, 150, -8.8, -7.0 },
        { 2, 0, 0, 1, 150, -20.8, -11.3 }
    };
    sSoundListener3D listener;
    listener.position = listener.velocity = MakeVector(0, 0, 0);
    listener.front = MakeVector(0, 0, 1);
    listener.up = MakeVector(0, 1, 0);
    sSoundPlace sound;
    sound.velocity = MakeVector(0, 0, 0);
    for (const auto &c : places) {
        sound.position = MakeVector(c.x, c.y, c.z);
        const sHeardSound heard = HearSound(sound, listener, (float)c.min, (float)c.max);
        const double left = heard.volume - (heard.pan > 0 ? heard.pan : 0), right = heard.volume + (heard.pan < 0 ? heard.pan : 0);
        const bool good = (c.left < -99 ? left <= -9999 : fabs(left / 100 - c.left) < 0.151) && (c.right < -99 ? right <= -9999 : fabs(right / 100 - c.right) < 0.151);
        if (!good)
            printf("at %g %g %g: %.2f %.2f instead of %g %g dB\n", c.x, c.y, c.z, left / 100, right / 100, c.left, c.right);
        CHECK(good && heard.pitch == 65536);
    }

    static const struct { double sound, listener, side, pitch; } speeds[] = {
        { 30, 0, 0, 0.9411 }, { -100, 0, 0, 1.2634 }, { 100, 0, 0, 0.8274 }, { -300, 0, 0, 2.0 }, { 300, 0, 0, 0.6667 }, { -2000, 0, 0, 2.0 },
        { 0, 30, 0, 1.0667 }, { 0, 100, 0, 1.2634 }, { 0, -100, 0, 0.8274 }, { 0, -600, 0, 0.6667 }, { 100, 100, 0, 1.0 }, { 0, 0, 100, 1.0 }
    };
    sound.position = MakeVector(0, 0, 5);
    for (const auto &c : speeds) {
        sound.velocity = MakeVector(c.side, 0, c.sound);
        listener.velocity = MakeVector(0, 0, c.listener);
        CHECK(fabs(HearSound(sound, listener, 10.0f, 150.0f).pitch / 65536.0 - c.pitch) < 0.0015);
    }

    // The same for a listener somewhere else who looks to the side: the sound is on the left.
    listener.position = MakeVector(100, 7, -50);
    listener.front = MakeVector(1, 0, 0);
    sound.position = MakeVector(100, 7, -45);
    CHECK(HearSound(sound, listener, 10.0f, 150.0f).pan < -9000 && HearSound(sound, listener, 10.0f, 150.0f).volume == -480);

    // In the mixer
    cSoundMixer  mixer;
    cSoundVoice *voice = mixer.CreateVoice(Make(44100, 1, Values(10, 10000)));
    voice->SetVolume(-2000);
    voice->SetSpace(-602, 2000, 65536 * 2);
    voice->Play(true);
    const Values out = Mix(mixer, 1);
    CHECK(abs(out[0] - 50) <= 1 && abs(out[1] - 500) <= 1 && voice->GetPosition() == 2);
}

static Values Read(const std::vector<unsigned char> &file, int &frequency, int &channels)
{
    cSoundSamples *samples = ReadSoundFile(file.data(), file.size());
    frequency = channels = 0;
    if (samples == 0)
        return Values();
    frequency = samples->frequency;
    channels = samples->channels;
    Values values(samples->data, samples->data + samples->frames * samples->channels);
    FreeSoundSamples(samples);
    return values;
}

static void TestFiles()
{
    const std::vector<unsigned char> aiff16 = { 'F', 'O', 'R', 'M', 0, 0, 0, 58, 'A', 'I', 'F', 'F', 'N', 'A', 'M', 'E', 0, 0, 0, 2, 'x', 'y',
        'C', 'O', 'M', 'M', 0, 0, 0, 18, 0, 1, 0, 0, 0, 3, 0, 16, 0x40, 0x0d, 0xac, 0x44, 0, 0, 0, 0, 0, 0,
        'S', 'S', 'N', 'D', 0, 0, 0, 14, 0, 0, 0, 0, 0, 0, 0, 0, 0x01, 0x02, 0xff, 0xfe, 0x80, 0x00 };
    std::vector<unsigned char> aiff8 = aiff16;
    aiff8[37] = 8;
    const std::vector<unsigned char> wave16 = { 'R', 'I', 'F', 'F', 44, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 2, 0,
        0x11, 0x2b, 0, 0, 0x44, 0xac, 0, 0, 4, 0, 16, 0, 'o', 'd', 'd', ' ', 1, 0, 0, 0, 9, 0,
        'd', 'a', 't', 'a', 8, 0, 0, 0, 1, 0, 2, 1, 0xff, 0xff, 0, 0x80 };
    std::vector<unsigned char> wave8 = wave16;
    wave8[34] = 8;
    int frequency, channels;
    CHECK(Read(aiff16, frequency, channels) == Values({ 0x102, -2, -32768 }) && frequency == 22050 && channels == 1);
    CHECK(Read(aiff8, frequency, channels) == Values({ 256, 512, -256, -512, -32768, 0 }));
    CHECK(Read(wave16, frequency, channels) == Values({ 1, 0x102, -1, -32768 }) && frequency == 11025 && channels == 2);
    CHECK(Read(wave8, frequency, channels) == Values({ -32512, -32768, -32256, -32512, 32512, 32512, -32768, 0 }));

    // Cut off anywhere, or with any byte damaged: nothing or something, but no reading outside (the sanitizers look at that).
    for (const std::vector<unsigned char> *file : { &aiff16, &wave16 }) {
        for (size_t size = 0; size < file->size(); size++)
            CHECK(Read(std::vector<unsigned char>(file->begin(), file->begin() + (ptrdiff_t)size), frequency, channels).empty());
        for (size_t place = 0; place < file->size(); place++) {
            for (int value : { 0, 1, 0x7f, 0x80, 0xff }) {
                std::vector<unsigned char> damaged = *file;
                damaged[place] = (unsigned char)value;
                Read(damaged, frequency, channels);
            }
        }
    }
    CHECK(CreateSoundSamples(0, 1, 1) == 0 && CreateSoundSamples(1, 3, 1) == 0 && CreateSoundSamples(1, 1, 0) == 0);
}

// The game changes voices while the sound thread mixes.
static std::atomic<bool> sFinished;
static void MixerThread(void *data)
{
    short out[512];
    for (int i = 0; i < 3000; i++) {
        ((cSoundMixer *)data)->Mix(out, 256);
        std::this_thread::yield();          // a sound card leaves time in between, too
    }
    sFinished = true;
}
static void TestThreads()
{
    cSoundMixer      mixer;
    cSoundVoice     *first = mixer.CreateVoice(Make(22050, 1, Values(1000, 5)));
    cPlatformThread *thread = PlatformStartThread(MixerThread, &mixer, "Mixer", PRIORITY_NORMAL);
    CHECK(thread != 0);
    for (int i = 0; !sFinished; i++) {
        cSoundVoice *voice = mixer.CopyVoice(first);
        voice->SetVolume(-(i % 3000));
        voice->SetFrequency(1000 + i % 90000);
        voice->SetPan(i % 100);
        voice->Play(i % 2 != 0);
        voice->IsPlaying();
        voice->SetPosition(i % 1000);
        mixer.ReleaseVoice(voice);
    }
    PlatformJoinThread(thread);
}

// A wave that is too loud, in pieces of any length: the same result, and its shape stays.
static void TestTurningDown()
{
    Values wave;
    for (int i = 0; i < 100; i++)
        wave.push_back((i < 50 ? i * 4 - 100 : 296 - i * 4) * 300);
    Values results[2];
    for (int run = 0; run < 2; run++) {
        cSoundMixer  mixer;
        cSoundVoice *first = mixer.CreateVoice(Make(44100, 1, wave));
        cSoundVoice *second = mixer.CopyVoice(first);
        first->Play(true);
        second->Play(true);
        for (int i = 1; results[run].size() < 40000; i++) {
            const Values piece = Mix(mixer, run ? i % 700 + 1 : 500);
            results[run].insert(results[run].end(), piece.begin(), piece.end());
        }
    }
    results[0].resize(40000);
    results[1].resize(40000);
    CHECK(results[0] == results[1]);
    int flat = 0;
    for (size_t i = 400; i + 2 < 40000; i += 2)             // the straight lines stay slopes; cut off, every wave would have flat parts
        flat += results[0][i] == results[0][i + 2];
    CHECK(flat <= 400);                                     // one pair at each of the 400 tops, as in the wave itself
}

// Music files, made here: Microsoft ADPCM.
static const char *const MusicPath = "soundtest.tmp";
static std::vector<unsigned char> MakeMusic(int channels, int blockSize, const std::vector<unsigned char> &data)
{
    const unsigned int size = (unsigned int)data.size();
    std::vector<unsigned char> file = { 'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'o', 'd', 'd', ' ', 1, 0, 0, 0, 9, 0,
        'f', 'm', 't', ' ', 18, 0, 0, 0, 2, 0, (unsigned char)channels, 0, 0x22, 0x56, 0, 0, 0, 0, 0, 0,
        (unsigned char)(blockSize & 255), (unsigned char)(blockSize >> 8), 4, 0, 0, 0,
        'd', 'a', 't', 'a', (unsigned char)(size & 255), (unsigned char)(size >> 8), (unsigned char)(size >> 16), 0 };
    file.insert(file.end(), data.begin(), data.end());
    return file;
}
static void WriteMusic(const std::vector<unsigned char> &bytes)
{
    cPlatformFile *file = PlatformOpenFile(MusicPath, FILE_MODE_WRITE);
    CHECK(file != 0 && PlatformWriteFile(file, bytes.data(), (int)bytes.size()) == (int)bytes.size());
    PlatformCloseFile(file);
}
static Values ReadBlock(cMusicFile &music)
{
    static short out[cMusicFile::MAX_FRAMES * 2];
    const int frames = music.ReadBlock(out);
    CHECK(frames >= 0 && frames <= cMusicFile::MAX_FRAMES);
    return Values(out, out + frames * 2);
}

static void TestMusicFile()
{
    // Calculated by hand. The second block of the mono file is shorter than the others.
    const std::vector<unsigned char> mono = { 1, 16, 0, 100, 0, 50, 0, 0x1f, 0x78, 0, 16, 0, 1, 0, 2, 0, 0x10 };
    const std::vector<unsigned char> stereo = { 0, 2, 100, 0, 0xff, 0x7f, 0xe8, 3, 0xfb, 0xff, 0, 0, 7, 0, 0x2c, 0xf7 };
    cMusicFile music;
    CHECK(!music.IsOpen() && music.ReadBlock(0) == 0);
    WriteMusic(MakeMusic(1, 9, mono));
    CHECK(music.Open(MusicPath) && music.Frequency() == 22050 && music.Frames() == 10);
    for (int i = 0; i < 3; i++) {               // again and again
        CHECK(ReadBlock(music) == Values({ 50, 50, 100, 100, 166, 166, 216, 216, 378, 378, 236, 236 }));
        CHECK(ReadBlock(music) == Values({ 2, 2, 1, 1, 17, 17, 17, 17 }));
    }
    music.Close();
    const std::vector<unsigned char> good = MakeMusic(2, 16, stereo);
    WriteMusic(good);
    CHECK(music.Open(MusicPath) && music.Frames() == 4);
    CHECK(ReadBlock(music) == Values({ 0, 7, 1000, -5, 1200, -32768, 1111, 32767 }));

    // Cut off anywhere, or with any byte damaged: nothing or something, but no reading outside (the sanitizers look at that).
    const size_t start = good.size() - stereo.size();
    for (size_t size = 0; size <= good.size(); size++) {
        music.Close();
        WriteMusic(std::vector<unsigned char>(good.begin(), good.begin() + (ptrdiff_t)size));
        CHECK(music.Open(MusicPath) == (size >= start + 14));
    }
    for (size_t place = 0; place < good.size(); place++) {
        for (int value : { 0, 1, 0x7f, 0x80, 0xff }) {
            std::vector<unsigned char> damaged = good;
            damaged[place] = (unsigned char)value;
            music.Close();
            WriteMusic(damaged);
            if (music.Open(MusicPath)) {
                ReadBlock(music);
                ReadBlock(music);
            }
        }
    }
    std::vector<unsigned char> loud(1024, 0x88);            // the step grows as fast as it can
    loud[0] = 6;
    music.Close();
    WriteMusic(MakeMusic(1, 1024, loud));
    CHECK(music.Open(MusicPath) && ReadBlock(music).back() == -32768);
    CHECK(!music.Open("no such file") && !music.IsOpen());
}

// The mixer runs at twice the frequency of the music, so every second frame is one of the file.
static void TestMusicPlayer()
{
    std::vector<unsigned char> data(100 * 300 - 77);
    unsigned int random = 1;
    for (size_t i = 0; i < data.size(); i++) {
        random = random * 1103515245u + 12345u;
        data[i] = (unsigned char)(random >> 16);
        if (i % 300 < 14)
            data[i] = (unsigned char)(i % 300 < 2 ? data[i] % 7 : i % 300 % 2 == 0 ? data[i] : 0);     // quiet beginnings of the blocks
    }
    WriteMusic(MakeMusic(2, 300, data));
    static cMusicPlayer player;
    cSoundMixer         mixer;
    mixer.SetMusic(&player);
    CHECK(!player.Play("no such file") && Mix(mixer, 100) == Values(200, 0));

    CHECK(player.Play(MusicPath));
    cMusicFile file;
    CHECK(file.Open(MusicPath));
    Values expected, whole;
    while (expected.size() < 200000) {                      // several times around
        Values block = ReadBlock(file);
        expected.insert(expected.end(), block.begin(), block.end());
    }
    for (int i = 0; whole.size() < 300000; i++) {
        player.Fill();                                      // beside the thread, so that nothing depends on its speed
        Values piece = Mix(mixer, 1 + i * 37 % 700);
        whole.insert(whole.end(), piece.begin(), piece.end());
        if (i == 50) {
            player.Pause(true);
            CHECK(Mix(mixer, 300) == Values(600, 0));
            player.Pause(false);
        }
    }
    int wrong = 0;
    for (size_t i = 0; i + 3 < whole.size(); i += 4) {
        wrong += whole[i] != expected[i / 2] || whole[i + 1] != expected[i / 2 + 1];
        wrong += whole[i + 2] != expected[i / 2] + (expected[i / 2 + 2] - expected[i / 2]) / 2;
    }
    CHECK(wrong == 0 && player.Missed() == 0);

    // The thread alone. While it is late there is silence and nothing gets lost.
    CHECK(player.Play(MusicPath));
    whole.clear();
    const unsigned int begin = PlatformMilliseconds();
    size_t at = 0;
    while (at < 40000 && PlatformMilliseconds() - begin < 10000) {
        const int missed = player.Missed();
        Values piece = Mix(mixer, 256);
        const size_t good = piece.size() - (size_t)(player.Missed() - missed) * 2;
        whole.insert(whole.end(), piece.begin(), piece.begin() + (ptrdiff_t)good);
        at += good;
        if (good == 0)
            PlatformSleep(1);
    }
    wrong = at < 40000;
    for (size_t i = 0; i + 3 < whole.size(); i += 4)
        wrong += whole[i] != expected[i / 2] || whole[i + 1] != expected[i / 2 + 1];
    CHECK(wrong == 0);

    // Another file after the end of the first one, then that one again and again. The first is longer than the player's room, so the
    // thread cannot be past its end before it hears of the second.
    static const char NextPath[] = "soundtest.next";
    file.Close();                                           // Windows does not rename open files
    player.Stop();
    CHECK(rename(MusicPath, NextPath) == 0);
    WriteMusic(MakeMusic(2, 300, std::vector<unsigned char>(data.begin() + 600, data.begin() + 1500)));
    Values both;
    CHECK(file.Open(NextPath));
    while (!file.IsAtEnd()) {
        Values block = ReadBlock(file);
        both.insert(both.end(), block.begin(), block.end());
    }
    CHECK(both.size() > 16384 * 2 && both.size() < 90000);
    CHECK(file.Open(MusicPath));
    while (both.size() < 100000) {
        Values block = ReadBlock(file);
        both.insert(both.end(), block.begin(), block.end());
    }
    file.Close();
    CHECK(player.Play(NextPath));
    player.SetNext(MusicPath);
    whole.clear();
    while (whole.size() < 200000) {
        player.Fill();
        Values piece = Mix(mixer, 500);
        whole.insert(whole.end(), piece.begin(), piece.end());
    }
    wrong = 0;
    for (size_t i = 0; i + 3 < whole.size(); i += 4)
        wrong += whole[i] != both[i / 2] || whole[i + 1] != both[i / 2 + 1];
    CHECK(wrong == 0);
    player.Stop();
    remove(MusicPath);
    CHECK(rename(NextPath, MusicPath) == 0);

    player.SetVolume(-2000);                                // a tenth, reached in small steps
    player.Fill();
    Mix(mixer, 2000);
    player.Stop();
    CHECK(Mix(mixer, 100) == Values(200, 0));
    for (int i = 0; i < 200; i++) {                         // a change of music while the thread works
        CHECK(player.Play(MusicPath));
        Mix(mixer, 64);
        if (i % 3 == 0)
            player.Stop();
        if (i % 50 == 0)
            player.Shutdown();
    }
    CHECK(player.Play(MusicPath));
    player.Fill();
    const int quiet = Mix(mixer, 1)[0];
    CHECK(abs(quiet - expected[0] / 10) <= 1);
    player.Shutdown();
    mixer.SetMusic(0);
    remove(MusicPath);
}

int main()
{
    TestPlaying();
    TestVolume();
    TestPitch();
    TestSpace();
    TestFiles();
    TestThreads();
    TestTurningDown();
    TestMusicFile();
    TestMusicPlayer();
    puts(failed ? "sound: FAILED" : "sound: ok");
    return failed;
}
