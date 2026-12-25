// SoundFile.cpp -- reads AIFF and WAVE files for SoundMixer.h. Port only; in the original it is part of SoundHelpers.cpp.
#include "FileData.h"
#include "SoundMixer.h"

// What a file says about its samples, and where they are.
struct sSoundLayout {
    int                  frequency, channels, bits;
    const unsigned char *samples;
    size_t               size;          // bytes
};

static uint32_t BigUnsigned(cFileReader &file)
{
    const unsigned char *p = file.Take(4);
    return p ? (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3] : 0;
}
static int BigWord(cFileReader &file)
{
    const unsigned char *p = file.Take(2);
    return p ? p[0] << 8 | p[1] : 0;
}
static bool IsNext(cFileReader &file, const char *name)
{
    const unsigned char *p = file.Take(4);
    return p && memcmp(p, name, 4) == 0;
}

static bool FindAiffSamples(cFileReader file, sSoundLayout &layout)
{
    if (!IsNext(file, "FORM"))
        return false;
    file.Skip(4);
    if (!IsNext(file, "AIFF"))
        return false;
    while (file.size - file.pos >= 8 && (layout.bits == 0 || layout.samples == 0)) {
        const unsigned char *name = file.Take(4);
        const uint32_t size = BigUnsigned(file);
        cFileReader chunk(file.Take(size), size);
        if (file.failed)
            return false;
        if (memcmp(name, "COMM", 4) == 0 && layout.bits == 0) {
            layout.channels = BigWord(chunk);
            chunk.Skip(4);                      // number of frames
            layout.bits = BigWord(chunk);
            // The frequency is a floating point number of 80 bits. 16 bits of it are enough here, up to 65535.
            const int shift = 0x400e - BigWord(chunk);
            const int digits = BigWord(chunk);
            if (chunk.failed || shift < 0 || shift > 15)
                return false;
            layout.frequency = digits >> shift;
        } else if (memcmp(name, "SSND", 4) == 0 && layout.samples == 0) {
            const uint32_t start = BigUnsigned(chunk);
            chunk.Skip(4);                      // block size
            chunk.Skip(start);
            if (chunk.failed)
                return false;
            layout.size = chunk.size - chunk.pos;
            layout.samples = chunk.data + chunk.pos;
        }
    }
    return true;
}

static bool FindWaveSamples(cFileReader file, sSoundLayout &layout)
{
    if (!IsNext(file, "RIFF"))
        return false;
    file.Skip(4);
    if (!IsNext(file, "WAVE"))
        return false;
    while (file.size - file.pos >= 8 && (layout.bits == 0 || layout.samples == 0)) {
        const unsigned char *name = file.Take(4);
        const uint32_t size = file.Unsigned();
        cFileReader chunk(file.Take(size), size);
        if (file.failed)
            return false;
        if (memcmp(name, "fmt ", 4) == 0 && layout.bits == 0) {
            const int packing = chunk.Word();
            layout.channels = chunk.Word();
            layout.frequency = chunk.Int();
            chunk.Skip(6);                      // bytes in a second and in a frame
            layout.bits = chunk.Word();
            if (chunk.failed || packing != 1)   // 1: not packed
                return false;
        } else if (memcmp(name, "data", 4) == 0 && layout.samples == 0) {
            layout.size = chunk.size;
            layout.samples = chunk.data;
        }
        if (size % 2 != 0 && file.pos < file.size)
            file.Skip(1);                       // chunks begin at even places
    }
    return true;
}

cSoundSamples *ReadSoundFile(const void *data, size_t size)
{
    cFileReader  file(data, size);
    sSoundLayout layout = { 0, 0, 0, 0, 0 };
    const bool aiff = FindAiffSamples(file, layout);
    if (!aiff) {
        layout = sSoundLayout();
        if (!FindWaveSamples(file, layout))
            return 0;
    }
    if (layout.samples == 0 || (layout.bits != 8 && layout.bits != 16) || layout.channels < 1)
        return 0;
    const size_t values = layout.size / (size_t)(layout.bits / 8);
    const size_t frames = values / (size_t)layout.channels;
    cSoundSamples *sound = frames <= INT32_MAX ? CreateSoundSamples(layout.frequency, layout.channels, (int)frames) : 0;
    if (sound == 0)
        return 0;
    cFileReader samples(layout.samples, layout.size);
    for (size_t i = 0; i < frames * (size_t)layout.channels; i++) {
        if (layout.bits == 16)
            sound->data[i] = aiff ? (short)(int16_t)BigWord(samples) : (short)samples.Short();
        else                                    // AIFF: with a sign, WAVE: 128 is the middle
            sound->data[i] = (short)((aiff ? samples.SignedByte() : samples.Byte() - 128) * 256);
    }
    return sound;
}
