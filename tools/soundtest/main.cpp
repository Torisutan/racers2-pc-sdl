// Tests the mixer and the reader for sound files. Needs neither game data nor a sound card. Exit code 1: something failed.
#include <atomic>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <thread>
#include <vector>
#include "PlatformThread.h"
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
    CHECK(Mix(mixer, 1) == Values({ 32767, -32768 }));
    mixer.ReleaseVoice(loud);                                       // the copy keeps the samples
    CHECK(Mix(mixer, 1) == Values({ 30000, -30000 }));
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

int main()
{
    TestPlaying();
    TestVolume();
    TestPitch();
    TestFiles();
    TestThreads();
    puts(failed ? "sound: FAILED" : "sound: ok");
    return failed;
}
