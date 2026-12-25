// SoundOutput3D.cpp [inferred file name] -- DirectSound output with 3D buffers and a listener (PC only). Its .obj is 0x004ef910..0x004f04b9, between
// its own start-up code and that of the stereo output at 0x004f04c0.
#include "SoundEngine.h"
#include "DustPuffs.h"          // Fatal
#include <dsound.h>
#include <string.h>
#include "DebugHandling.h"      // MyPrintf
#include "MathsConstants.h"     // TWOPI: this compiland's copy is 0x006e47e4

// cSoundOutput3D::cSoundOutput3D(HWND)  (OG 0x004ef930)
cSoundOutput3D::cSoundOutput3D(HWND window)
{
    m_unk10 = 0;
    m_listener = 0;
    m_unk18 = 0;
    m_unk20 = 0;
    m_unk1c = 0;
    m_primaryBuffer = 0;
    m_status = 0;
    m_device = 0;
    Initialise(window);
}

// cSoundOutput3D::~cSoundOutput3D()  (OG 0x004ef990, deleting destructor 0x004ef970)
cSoundOutput3D::~cSoundOutput3D()
{
    Release();
}

// OG 0x004ef9d0
// Port: on a failure the destructor releases everything. Retail did so here as well, a second time (docs/BUGS.md).
void cSoundOutput3D::Initialise(HWND window)
{
    if (FAILED(DirectSoundCreate8(0, &m_device, 0)))
        return;
    if (m_device->SetCooperativeLevel(window, DSSCL_PRIORITY) != DS_OK)
        return;

    DSBUFFERDESC desc;
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DSBCAPS_PRIMARYBUFFER | DSBCAPS_CTRL3D;
    desc.dwBufferBytes = 0;
    desc.lpwfxFormat = 0;
    if (m_device->CreateSoundBuffer(&desc, &m_primaryBuffer, 0) != DS_OK)
        return;

    HRESULT result = m_primaryBuffer->QueryInterface(IID_IDirectSound3DListener, (void **)&m_listener);
    if (result != DS_OK) {
        ReportDirectSoundError(result, "DS3d listener creation");
        return;
    }
    m_listener->SetDopplerFactor(0.75f, DS3D_DEFERRED);
    m_status = 1;
}

// OG 0x004efab0
void cSoundOutput3D::Release()
{
    if (m_primaryBuffer) {
        if (m_unk18)
            m_unk18->Release();
        if (m_listener)
            m_listener->Release();
        if (m_unk20)
            m_unk20->Release();
        if (m_unk1c)
            m_unk1c->Release();
        m_primaryBuffer->Release();
        m_primaryBuffer = 0;
    }
    if (m_device) {
        m_device->Release();
        m_device = 0;
    }
}

// A static buffer with the samples of a .wav image. (OG 0x004efb20)
IDirectSoundBuffer *cSoundOutput3D::CreateBuffer(const void *wave, unsigned int /*flags*/)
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
    desc.dwFlags = DSBCAPS_LOCDEFER | DSBCAPS_CTRL3D | DSBCAPS_CTRLFREQUENCY | DSBCAPS_CTRLVOLUME;
    desc.dwBufferBytes = (unsigned int)size;
    desc.lpwfxFormat = header;
    desc.guid3DAlgorithm = DS3DALG_NO_VIRTUALIZATION;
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

// OG 0x004efd30
void cSoundOutput3D::ReleaseBuffer(IDirectSoundBuffer **buffer)
{
    if (*buffer) {
        Stop(*buffer);
        (*buffer)->Release();
        *buffer = 0;
    }
}

// Folded with the cSoundOutputBasic one (0x004f0e60)
IDirectSoundBuffer *cSoundOutput3D::DuplicateBuffer(IDirectSoundBuffer *buffer)
{
    if (buffer == 0)
        return 0;
    if (m_device->DuplicateSoundBuffer(buffer, &buffer) != DS_OK)
        return 0;
    m_device->Compact();
    return buffer;
}

// OG 0x004efd60
void cSoundOutput3D::ReleaseEffect(cPS2SoundEffect *effect)
{
    if (effect->m_buffer) {
        Stop(effect->m_buffer);
        if (effect->m_unkc8) {
            effect->m_unkc8->Release();
            effect->m_unkc8 = 0;
        }
        if (effect->m_buffer3D) {
            effect->m_buffer3D->Release();
            effect->m_buffer3D = 0;
        }
        effect->m_buffer->Release();
        effect->m_buffer = 0;
    }
}

// OG 0x004efdd0
unsigned int cSoundOutput3D::GetSampleRate(const void *wave, unsigned int /*unused*/)
{
    WAVEFORMATEX *header = 0;
    unsigned char *data = 0;
    int size = 0;
    if (DSParseWaveResource(wave, &header, &data, &size, 0) && header && data && size > 0)
        return header->nSamplesPerSec;
    return 0;
}

// Folded with the cSoundOutputBasic one (0x004f0ed0)
int cSoundOutput3D::Play(IDirectSoundBuffer *buffer, unsigned int loop)
{
    if (buffer == 0)
        return 0;
    if (cSoundOutput3D::IsPlaying(buffer) == 0 && buffer->Play(0, 0, loop ? DSBPLAY_LOOPING : 0) != DS_OK)
        return 0;
    return 1;
}

// OG 0x004efe40
int cSoundOutput3D::Stop(IDirectSoundBuffer *buffer)
{
    if (buffer == 0)
        return 0;
    if (cSoundOutput3D::IsPlaying(buffer) && buffer->Stop() != DS_OK)
        return 0;
    return 1;
}

// Folded with the cSoundOutputBasic one (0x004f0f20)
int cSoundOutput3D::IsPlaying(IDirectSoundBuffer *buffer)
{
    DWORD status;
    if (buffer == 0)
        return 0;
    if (buffer->GetStatus(&status) != DS_OK)
        return 0;
    return (int)(status & DSBSTATUS_PLAYING);
}

// OG 0x004efe80
int cSoundOutput3D::SetFrequency(IDirectSoundBuffer *buffer, int frequency)
{
    int result = 1;
    if (buffer == 0)
        return 0;
    if (frequency < DSBFREQUENCY_MIN)
        frequency = DSBFREQUENCY_MIN;
    else if (frequency > DSBFREQUENCY_MAX)
        frequency = DSBFREQUENCY_MAX;
    if (buffer->SetFrequency((unsigned int)frequency) != DS_OK) {
        Fatal("DXS_SetBufferFrequency:IDirectSoundBuffer_SetFrequency, frequency=%d", frequency);
        result = 0;
    }
    return result;
}

// Folded with the cSoundOutputBasic one (0x004f0fb0)
int cSoundOutput3D::Rewind(IDirectSoundBuffer *buffer)
{
    if (buffer == 0)
        return 0;
    return buffer->SetCurrentPosition(0) == DS_OK;
}

// The position within the nearest listener's range, and the owner's velocity; an effect without its own place goes
// where the first listener is. (OG 0x004efee0)
static cPS2SoundInterface *effectSoundSystem;   // 0x006e47e8
void cSoundOutput3D::UpdateEffect(cPS2SoundEffect *effect)
{
    IDirectSoundBuffer *buffer = effect->m_buffer;
    if (buffer == 0)
        return;
    if (!effectSoundSystem)
        effectSoundSystem = (cPS2SoundInterface *)cSoundInterface::GetSoundSystem(1);
    if (effect->m_buffer3D == 0)
        Create3DBuffer(effect);

    IDirectSound3DBuffer *buffer3D = effect->m_buffer3D;
    cSoundListener *listener = 0;
    if (effect->m_flags & 0x80) {
        if (buffer3D == 0)
            return;
        sSoundVector position;
        GetEffectPosition(effect, &position);
        effectSoundSystem->GetNearestListener(&position, &listener);
        if (listener) {
            sSoundVector listenerPosition;
            if (listener->m_index == 0) {
                buffer3D->SetPosition(position.x, position.y, position.z, DS3D_DEFERRED);
                cSoundInterface::ObjectGetPositionVector(listener->m_object, &listenerPosition);
                position -= listenerPosition;
                float farness = (position.GetLength() - effect->m_maxDistance) / 50.0f;
                if (farness > 1.0f)
                    farness = 1.0f;
                else if (farness < 0.0f)
                    farness = 0.0f;
                effect->m_fadeLevel *= 1.0f - farness;
            } else {
                // DirectSound knows only the first listener: move the sound by the distance between the two.
                sSoundVector otherPosition;
                cSoundInterface::ObjectGetPositionVector(effectSoundSystem->m_listeners[0].m_object, &listenerPosition);
                cSoundInterface::ObjectGetPositionVector(listener->m_object, &otherPosition);
                position -= otherPosition;
                position += listenerPosition;
                buffer3D->SetPosition(position.x, position.y, position.z, DS3D_DEFERRED);
                position -= listenerPosition;
                float distance = position.GetLength();
                float range = effect->m_minDistance + effect->m_maxDistance;
                float nearness = (range - distance) / range;
                if (nearness > 1.0f)
                    nearness = 1.0f;
                else if (nearness < 0.0f)
                    nearness = 0.0f;
                effect->m_fadeLevel *= nearness;
            }

            if (effect->m_hasOwner == 0) {
                position = effect->m_velocity;
                buffer3D->SetVelocity(position.x, position.y, position.z, DS3D_DEFERRED);
            } else if (cSoundInterface::ObjectHasPhysics(effect->m_owner)) {
                if (effect->m_flags & 0x40) {
                    cSoundInterface::ObjectGetVelocityVector(effect->m_owner, &position);
                    buffer3D->SetVelocity(position.x, position.y, position.z, DS3D_DEFERRED);
                } else {
                    listener = &effectSoundSystem->m_listeners[0];
                    if (listener && listener->m_inUse) {
                        cSoundInterface::ObjectGetVelocityVector(listener->m_object, &position);
                        buffer3D->SetVelocity(position.x, position.y, position.z, DS3D_DEFERRED);
                    }
                }
            }
        }
    } else {
        if (buffer3D == 0)
            return;
        listener = &effectSoundSystem->m_listeners[0];
        if (listener && listener->m_inUse) {
            sSoundVector place;
            cSoundInterface::ObjectGetPositionVector(listener->m_object, &place);
            buffer3D->SetPosition(place.x, place.y, place.z, DS3D_DEFERRED);
            cSoundInterface::ObjectGetVelocityVector(listener->m_object, &place);
            buffer3D->SetVelocity(place.x, place.y, place.z, DS3D_DEFERRED);
        }
    }

    float volume = effectSoundSystem->m_masterVolRight * effect->m_fadeLevel * effect->m_volRight;
    float power = VolumeToPower(volume);
    buffer->SetVolume((long)((power * 10.0f - 10.0f) * 1000.0f));
}

// OG 0x004f02f0
void cSoundOutput3D::Create3DBuffer(cPS2SoundEffect *effect)
{
    if (effect->m_owner && effect->m_buffer->QueryInterface(IID_IDirectSound3DBuffer, (void **)&effect->m_buffer3D) == DS_OK) {
        if (effect->m_minDistance > effect->m_maxDistance || effect->m_maxDistance < 0.0f || effect->m_minDistance < 0.0f)
            MyPrintf("Sound Distance weirdness: min %f \tmax %f OBJECT %s", effect->m_minDistance, effect->m_maxDistance, effect->m_ownerName.d);
        effect->m_buffer3D->SetMinDistance(effect->m_minDistance, DS3D_DEFERRED);
        effect->m_buffer3D->SetMaxDistance(effect->m_maxDistance, DS3D_DEFERRED);
    }
}

// cSoundOutput3D::UpdateListener()  (OG 0x004f03b0) -- move the DirectSound listener to the first listener's object.
static cPS2SoundInterface *listenerSoundSystem;   // 0x006e47ec
void cSoundOutput3D::UpdateListener()
{
    if (!listenerSoundSystem)
        listenerSoundSystem = (cPS2SoundInterface *)cSoundInterface::GetSoundSystem(1);
    if (!listenerSoundSystem->HasListeners())
        return;

    cSoundListener *listener = &listenerSoundSystem->m_listeners[0];
    Vector front;
    Vector up;
    Vector right;
    cSoundInterface::ObjectGetPositionVector(listener->m_object, &front);
    if (!m_listener)
        return;
    m_listener->SetPosition(front.x, front.y, front.z, DS3D_DEFERRED);
    cSoundInterface::ObjectGetVelocityVector(listener->m_object, &front);
    m_listener->SetVelocity(front.x, front.y, front.z, DS3D_DEFERRED);
    cSoundInterface::ObjectGetOrientMat(listener->m_object, &right, &up, &front);
    m_listener->SetOrientation(front.x, front.y, front.z, up.x, up.y, up.z, DS3D_DEFERRED);

    HRESULT result = m_listener->CommitDeferredSettings();
    if (result != DS_OK) {
        ReportDirectSoundError(result, "DS3D Get3dbufint failed");
        Fatal("commit deferred failed");
    }
}
