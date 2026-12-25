// SoundHelpers.cpp -- small functions of the PC sound engine: headers of AIFF and WAVE data, DirectSound error texts,
// volumes. File name [inferred]. An .obj of its own (0x00502cf0..0x005033e3) between Visualization Objects Internal.cpp
// and libvorbis. No PS2 counterpart; all names [inferred].
#include "SoundEngine.h"
#include "MathsConstants.h"
#include "DebugHandling.h"   // MyPrintf
#include "FMemcpy.h"
#include "FMemclear.h"
#include <dsound.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

// The first chunk of an AIFF file after its header; all numbers have the high byte first.
struct sAiffCommonChunk {
    short         channels;           // +0x00
    unsigned char numFrames[4];       // +0x02
    short         bitsPerSample;      // +0x06
    unsigned char exponent[2];        // +0x08  of the sample rate, an 80 bit float
    unsigned short mantissa;          // +0x0a  its upper 16 bits
};

int SwapLong(int value);
int SwapShort(short value);

int ParseWave(const void *resource, WAVEFORMATEX **header, unsigned char **data, int *size, int *encoding);

// 0x00502d10. Finds the format and the samples of an AIFF image. Only mono is taken.
int ParseAiff(const void *resource, WAVEFORMATEX **header, unsigned char **data, int *size, int *encoding)
{
    static WAVEFORMATEX format;   // 0x006fc190
    sAiffCommonChunk *common = 0;
    unsigned char *samples = 0;
    int samplesSize = 0;

    if (header != 0)
        *header = 0;
    if (data != 0)
        *data = 0;
    if (size != 0)
        *size = 0;
    if (encoding != 0)
        *encoding = 0;

    unsigned char *file = (unsigned char *)resource;
    unsigned char *p = file + 12;
    if (memcmp(file, "FORM", 4) != 0 || memcmp(file + 8, "AIFF", 4) != 0)
        return 0;
    int remaining = SwapLong(((int *)file)[1]) - 4;
    if (remaining < 0)
        return 0;

    while (1) {
        remaining -= 8;
        if (remaining < 0)
            break;
        unsigned char *chunk = p;
        int chunkSize = SwapLong(((int *)p)[1]);
        p += 8;
        unsigned char *chunkData = p;
        if (chunkSize < 0 || chunkSize > remaining)
            break;
        remaining -= chunkSize;
        p += chunkSize;
        if (memcmp(chunk, "COMM", 4) == 0 && (unsigned int)chunkSize >= 18 && common == 0)
            common = (sAiffCommonChunk *)chunkData;
        if (memcmp(chunk, "SSND", 4) == 0 && samples == 0) {
            samples = chunkData;
            samplesSize = chunkSize - 8;
        }
    }
    if (common == 0 || samples == 0 || samplesSize <= 0)
        return 0;

    int rate = (unsigned int)(SwapShort(common->mantissa) << common->exponent[1]) >> 14;
    int bits = SwapShort(common->bitsPerSample);
    int channels = SwapShort(common->channels);
    if (channels != 1 || (bits != 8 && bits != 16))
        return 0;

    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = channels;
    format.nSamplesPerSec = rate;
    format.nAvgBytesPerSec = bits * rate / 8;
    format.nBlockAlign = bits / 8;
    format.wBitsPerSample = bits;
    format.cbSize = 0;
    if (header != 0)
        *header = &format;
    if (data != 0)
        *data = samples;
    if (size != 0)
        *size = samplesSize;
    if (encoding != 0)
        *encoding = bits;
    return 1;
}

// 0x00502f00. The four bytes in the opposite order.
int SwapLong(int value)
{
    int result;
    unsigned char *from = (unsigned char *)&value;
    unsigned char *to = (unsigned char *)&result;

    to[0] = from[3];
    to[1] = from[2];
    to[2] = from[1];
    to[3] = from[0];
    return result;
}

// 0x00502f20
int SwapShort(short value)
{
    int result = 0;
    unsigned char *from = (unsigned char *)&value;
    unsigned char *to = (unsigned char *)&result;

    to[0] = from[1];
    to[1] = from[0];
    return result;
}

// 0x00502f40. AIFF samples of 8 bits are signed, those of 16 bits have the high byte first.
void DSCopyWaveData(void *dest, const unsigned char *source, int size, int encoding)
{
    unsigned char *out = (unsigned char *)dest;
    int i;

    switch (encoding) {
    case 8:
        for (i = 0; i < size; i++)
            out[i] = source[i] ^ 0x80;
        break;
    case 16:
        for (i = 0; i < size; i++)
            out[i] = source[i ^ 1];
        break;
    default:
        memcpy(dest, source, size);
        break;
    }
}

// 0x00502fc0. A sound image is a .wav or an AIFF file.
int DSParseWaveResource(const void *resource, WAVEFORMATEX **header, unsigned char **data, int *size, int *encoding)
{
    if (header != 0)
        *header = 0;
    if (data != 0)
        *data = 0;
    if (size != 0)
        *size = 0;
    if (encoding != 0)
        *encoding = 0;

    if (memcmp(resource, "RIFF", 4) == 0)
        return ParseWave(resource, header, data, size, encoding);
    if (memcmp(resource, "FORM", 4) == 0)
        return ParseAiff(resource, header, data, size, encoding);
    return 0;
}

// 0x00503050. Finds the format and the samples of a .wav image: the reader of the DirectX SDK's dsutil.c with the arguments of
// 0x00502fc0.
int ParseWave(const void *resource, WAVEFORMATEX **header, unsigned char **data, int *size, int *encoding)
{
    if (header) *header = 0;
    if (data) *data = 0;
    if (size) *size = 0;
    if (encoding) *encoding = 0;

    const DWORD *p = (const DWORD *)resource;
    DWORD riff = *p++;
    DWORD length = *p++;
    DWORD type = *p++;
    if (riff != mmioFOURCC('R', 'I', 'F', 'F'))
        return 0;
    if (type != mmioFOURCC('W', 'A', 'V', 'E'))
        return 0;
    if (length == 0)
        length = 0x20;
    const DWORD *end = (const DWORD *)((const BYTE *)p + length - 4);
    while (p < end) {
        type = MAKELONG(((WORD *)p)[0], ((WORD *)p)[1]);
        p++;
        length = MAKELONG(((WORD *)p)[0], ((WORD *)p)[1]);
        p++;
        switch (type) {
        case mmioFOURCC('f', 'm', 't', ' '):
            if (header && !*header) {
                if (length < sizeof(WAVEFORMAT))
                    return 0;
                *header = (WAVEFORMATEX *)p;
                if ((!data || *data) && (!size || *size))
                    return 1;
            }
            break;
        case mmioFOURCC('d', 'a', 't', 'a'):
            if ((data && !*data) || (size && !*size)) {
                if (data) *data = (unsigned char *)p;
                if (size) *size = length;
                if (!header || *header)
                    return 1;
            }
            break;
        }
        p = (const DWORD *)((const BYTE *)p + ((length + 1) & ~1));
    }
    return 0;
}

// 0x00503180. The texts are those of the DirectX help.
const char *GetDirectSoundErrorText(HRESULT result)
{
    switch (result) {
    case DS_OK:
        return "The request completed successfully.";
    case DS_NO_VIRTUALIZATION:
        return "The function completed successfully, but we had to substitute the 3D algorithm";
    case DSERR_ACCESSDENIED:
        return "Access is denied";
    case DSERR_ALLOCATED:
        return "The request failed because resources, such as a priority level, were already in use by another caller.";
    case DSERR_ALREADYINITIALIZED:
        return "The object is already initialized.";
    case DSERR_BADFORMAT:
        return "The specified wave format is not supported.";
    case DSERR_BUFFERLOST:
        return "The buffer memory has been lost and must be restored.";
    case DSERR_CONTROLUNAVAIL:
        return "The control (volume, pan, and so forth) requested by the caller is not available.";
    case DSERR_GENERIC:
        return "An undetermined error occurred inside the DirectSound subsystem.";
    case DSERR_INVALIDCALL:
        return "This function is not valid for the current state of this object.";
    case DSERR_INVALIDPARAM:
        return "An invalid parameter was passed to the returning function.";
    case DSERR_NOAGGREGATION:
        return "The object does not support aggregation.";
    case DSERR_NODRIVER:
        return "No sound driver is available for use.";
    case DSERR_NOINTERFACE:
        return "The requested COM interface is not available.";
    case DSERR_OTHERAPPHASPRIO:
        return "Another application has a higher priority level, preventing this call from succeeding";
    case DSERR_OUTOFMEMORY:
        return "The DirectSound subsystem could not allocate sufficient memory to complete the caller's request.";
    case DSERR_PRIOLEVELNEEDED:
        return "The caller does not have the priority level required for the function to succeed.";
    case DSERR_UNINITIALIZED:
        return "The IDirectSound::Initialize method has not been called or has not been called successfully before other methods were called.";
    case DSERR_UNSUPPORTED:
        return "The function called is not supported at this time.";
    default:
        return "Unknown DirectSound error";
    }
}

// 0x005032f0
void ReportDirectSoundError(HRESULT result, const char *format, ...)
{
    char text[512];
    va_list arguments;

    va_start(arguments, format);
    vsprintf(text, format, arguments);
    va_end(arguments);
    MyPrintf("%s:0x%08x:%s", text, result, GetDirectSoundErrorText(result));
}

// 0x00503340. Loudness is felt on a logarithmic scale: 0.1 is silent, 1 is full.
float VolumeToPower(float volume)
{
    if (volume <= 0.1f)
        return 0.0f;
    if (volume >= 0.95f)
        return 1.0f;
    return (float)log10(volume * 10.0f);
}

// 0x00503390
void CopyBlock(void *dest, const void *source, int size)
{
    fmemcpy(dest, source, size);
}

// 0x005033c0
void ClearBlock(void *dest, int size)
{
    fmemclear(dest, size);
}
