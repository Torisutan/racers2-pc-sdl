// SoundOutputBasic.cpp [inferred file name] -- the mono DirectSound output, used when stereo fails (PC only). Its .obj is 0x004f0a80..0x004f117e, between
// its own start-up code and that of Sound Engine External.cpp at 0x004f1180.
#include "SoundEngine.h"
#include "DustPuffs.h"          // Fatal
#include <dsound.h>
#include <string.h>
#include "MathsConstants.h"     // TWOPI: this compiland's copy is 0x006e47fc

// cSoundOutputBasic::cSoundOutputBasic(HWND)  (OG 0x004f0aa0)
cSoundOutputBasic::cSoundOutputBasic(HWND window)
{
    m_status = 0;
    m_primaryBuffer = 0;
    m_device = 0;
    Initialise(window);
}

// cSoundOutputBasic::~cSoundOutputBasic()  (OG 0x004f0af0, deleting destructor 0x004f0ad0)
cSoundOutputBasic::~cSoundOutputBasic()
{
    Release();
}

// The same in mono. (OG 0x004f0b10)
// Port: on a failure the destructor releases everything. Retail did so here as well, a second time (docs/BUGS.md).
void cSoundOutputBasic::Initialise(HWND window)
{
    if (DirectSoundCreate8(0, &m_device, 0) != DS_OK)
        return;
    if (m_device->SetCooperativeLevel(window, DSSCL_PRIORITY) != DS_OK)
        return;

    DSBUFFERDESC desc;
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DSBCAPS_PRIMARYBUFFER;
    desc.dwBufferBytes = 0;
    desc.lpwfxFormat = 0;
    if (m_device->CreateSoundBuffer(&desc, &m_primaryBuffer, 0) != DS_OK)
        return;

    WAVEFORMATEX format;
    memset(&format, 0, sizeof(format));
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = 1;
    format.nSamplesPerSec = 22100;
    format.wBitsPerSample = 16;
    format.nBlockAlign = (unsigned short)(format.nChannels * format.wBitsPerSample / 8);
    format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;
    format.cbSize = 0;
    if (m_primaryBuffer->SetFormat(&format) != DS_OK)
        return;
    unsigned long left = m_primaryBuffer->Release();
    m_primaryBuffer = 0;
    if (left != 0)
        return;
    m_status = 1;
}

// Folded with the cSoundOutputStereo one (0x004f0690)
void cSoundOutputBasic::Release()
{
    if (m_primaryBuffer) {
        m_primaryBuffer->Release();
        m_primaryBuffer = 0;
    }
    if (m_device) {
        m_device->Release();
        m_device = 0;
    }
}

// OG 0x004f0c50
IDirectSoundBuffer *cSoundOutputBasic::CreateBuffer(const void *wave, unsigned int /*flags*/)
{
    void *block1 = 0;
    DWORD size1 = 0;
    DWORD written1 = 0;
    void *block2 = 0;
    DWORD size2 = 0;
    DWORD written2 = 0;
    WAVEFORMATEX *header = 0;
    unsigned char *data = 0;
    int size = 0;
    int encoding = 0;

    if (m_device == 0)
        return 0;
    if (!DSParseWaveResource(wave, &header, &data, &size, &encoding) || header == 0 || data == 0 || size <= 0)
        return 0;

    IDirectSoundBuffer *buffer;
    DSBUFFERDESC desc;
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DSBCAPS_CTRLFREQUENCY | DSBCAPS_CTRLPAN | DSBCAPS_CTRLVOLUME;
    desc.dwBufferBytes = (unsigned int)size;
    desc.lpwfxFormat = header;
    if (m_device->CreateSoundBuffer(&desc, &buffer, 0) != DS_OK)
        return 0;
    if (buffer->Lock(0, (unsigned int)size, &block1, &size1, &block2, &size2, DSBLOCK_ENTIREBUFFER) != DS_OK) {
        buffer->Release();
        return 0;
    }
    if ((int)size1 > size)
        size1 = (DWORD)size;
    if (block1 && (int)size1 > 0) {
        DSCopyWaveData(block1, data, (int)size1, encoding);
        size -= (int)size1;
        data += size1;
        written1 = size1;
    }
    if ((int)size2 > size)
        size2 = (DWORD)size;
    if (block2 && (int)size2 > 0) {
        DSCopyWaveData(block2, data, (int)size2, encoding);
        size -= (int)size2;
        data += size2;
        written2 = size2;
    }
    if (buffer->Unlock(block1, written1, block2, written2) != DS_OK) {
        buffer->Release();
        return 0;
    }
    return buffer;
}

// OG 0x004f0e30
void cSoundOutputBasic::ReleaseBuffer(IDirectSoundBuffer **buffer)
{
    if (*buffer) {
        cSoundOutputBasic::Stop(*buffer);
        (*buffer)->Release();
        *buffer = 0;
    }
}

// OG 0x004f0e60
IDirectSoundBuffer *cSoundOutputBasic::DuplicateBuffer(IDirectSoundBuffer *buffer)
{
    if (buffer == 0)
        return 0;
    if (m_device->DuplicateSoundBuffer(buffer, &buffer) != DS_OK)
        return 0;
    m_device->Compact();
    return buffer;
}

// OG 0x004f0ea0
void cSoundOutputBasic::ReleaseEffect(cPS2SoundEffect *effect)
{
    if (effect->m_buffer) {
        Stop(effect->m_buffer);
        effect->m_buffer->Release();
        effect->m_buffer = 0;
    }
}

// Empty.
void cSoundOutputBasic::UpdateListener()
{
}

// Folded with the cSoundOutput3D one (0x004efdd0)
unsigned int cSoundOutputBasic::GetSampleRate(const void *wave, unsigned int /*unused*/)
{
    WAVEFORMATEX *header = 0;
    unsigned char *data = 0;
    int size = 0;
    if (DSParseWaveResource(wave, &header, &data, &size, 0) && header && data && size > 0)
        return header->nSamplesPerSec;
    return 0;
}

// OG 0x004f0ed0
int cSoundOutputBasic::Play(IDirectSoundBuffer *buffer, unsigned int loop)
{
    if (buffer == 0)
        return 0;
    if (cSoundOutputBasic::IsPlaying(buffer) == 0 && buffer->Play(0, 0, loop ? DSBPLAY_LOOPING : 0) != DS_OK)
        return 0;
    return 1;
}

// Folded with the cSoundOutput3D one (0x004efe40)
int cSoundOutputBasic::Stop(IDirectSoundBuffer *buffer)
{
    if (buffer == 0)
        return 0;
    if (cSoundOutputBasic::IsPlaying(buffer) && buffer->Stop() != DS_OK)
        return 0;
    return 1;
}

// OG 0x004f0f20
int cSoundOutputBasic::IsPlaying(IDirectSoundBuffer *buffer)
{
    DWORD status;
    if (buffer == 0)
        return 0;
    if (buffer->GetStatus(&status) != DS_OK)
        return 0;
    return (int)(status & DSBSTATUS_PLAYING);
}

// OG 0x004f0f50
int cSoundOutputBasic::SetFrequency(IDirectSoundBuffer *buffer, int frequency)
{
    int result = 1;
    DWORD current;
    if (buffer == 0)
        return 0;
    if (frequency < DSBFREQUENCY_MIN)
        frequency = DSBFREQUENCY_MIN;
    else if (frequency > DSBFREQUENCY_MAX)
        frequency = DSBFREQUENCY_MAX;
    if (buffer->GetFrequency(&current) != DS_OK || current != frequency) {
        if (buffer->SetFrequency((unsigned int)frequency) != DS_OK)
            result = 0;
    }
    return result;
}

// OG 0x004f0fb0
int cSoundOutputBasic::Rewind(IDirectSoundBuffer *buffer)
{
    if (buffer == 0)
        return 0;
    return buffer->SetCurrentPosition(0) == DS_OK;
}

// DirectSound takes an attenuation in hundredths of a decibel. [inferred], always inlined
inline void SetBufferVolume(IDirectSoundBuffer *buffer, float volume)
{
    long attenuation = (long)((VolumeToPower(volume) * 4.0f - 4.0f) * 1000.0f);
    buffer->SetVolume(attenuation);
}

// Fades the effect with the distance to the nearest listener: silent from 200 units on. (OG 0x004f0fd0)
static cPS2SoundInterface *basicSoundSystem;   // 0x006e4800
void cSoundOutputBasic::UpdateEffect(cPS2SoundEffect *effect)
{
    IDirectSoundBuffer *buffer = effect->m_buffer;
    if (buffer == 0)
        return;
    if (!basicSoundSystem)
        basicSoundSystem = (cPS2SoundInterface *)cSoundInterface::GetSoundSystem(1);
    if (effect->m_silent == 1) {
        buffer->SetVolume(-8000);
        return;
    }

    if (effect->m_flags & 0x80) {
        sSoundVector position;
        sSoundVector listenerPosition;
        GetEffectPosition(effect, &position);

        cSoundListener *listener = 0;
        basicSoundSystem->GetNearestListener(&position, &listener);
        if (listener)
            cSoundInterface::ObjectGetPositionVector(listener->m_object, &listenerPosition);
        position -= listenerPosition;
        float nearness = (200.0f - position.GetLength()) / 200.0f;
        if (nearness > 1.0f)
            nearness = 1.0f;
        else if (nearness < 0.0f)
            nearness = 0.0f;
        SetBufferVolume(buffer, basicSoundSystem->m_masterVolRight * effect->m_fadeLevel * effect->m_volRight * nearness);
    } else {
        SetBufferVolume(buffer, basicSoundSystem->m_masterVolRight * effect->m_volRight);
    }
}
