// The streamed commentary and the sound of movies (PC only, file name [inferred]): the StreamingSFX and MediaStream
// slots 33..41 of cPS2SoundInterface's vtable 0x005359f4. Its .obj is 0x004ee6e0..0x004eec02, between its own start-up
// code and that of the CD music at 0x004eec10.
#include "SoundEngine.h"
#include <dsound.h>
#include <string.h>
#include "CommentaryStream.h"
#include "DebugHandling.h"
#include "MathsConstants.h"

static bool gMediaFilling = false;   // 0x006e47d8 [inferred] the first buffer full is still being collected

// OG 0x004ee700
void cPS2SoundInterface::StreamingSFXInit(char *name, int, int)
{
    if (m_commentaryOpen == 1) {
        MyPrintf("SSFX Commentary already running");
        return;
    }
    m_firstQueued = 0;
    m_numQueued = 0;
    m_commentary = 0;
    ClearCommentaryQueue();
    m_commentary = new cCommentaryStream(name, gpSoundOutput->m_device, 22050, 1);
    if (m_commentary != 0)
        m_commentaryOpen = 1;
}

// OG 0x004ee7a0
void cPS2SoundInterface::StreamingSFXShutDown()
{
    StreamingSFXStop(1);
    delete m_commentary;
    m_commentary = 0;
}

// OG 0x004ee7e0
void cPS2SoundInterface::StreamingSFXVol(float vol)
{
    if (m_commentaryOpen != 0)
        m_commentary->SetVolume(vol);
}

// OG 0x004ee800
void cPS2SoundInterface::StreamingSFXPlay(int offset, int size)
{
    if (m_commentaryOpen != 0)
        QueueCommentary(offset, size);
}

// Stops the clip, and either forgets the queue or goes on with it. (OG 0x004ee820)
void cPS2SoundInterface::StreamingSFXStop(int all)
{
    if (m_commentaryOpen != 0) {
        if (all != 0) {
            m_commentary->Stop();
            m_firstQueued = 0;
            m_numQueued = 0;
            ClearCommentaryQueue();
        } else {
            m_commentary->Stop();
            PlayNextCommentary();
        }
    }
}

// Adds a clip to the queue and starts it when nothing plays; 0 when the queue is full. (OG 0x004ee880)
int cPS2SoundInterface::QueueCommentary(int offset, int size)
{
    if (m_numQueued >= 8)
        return 0;
    int slot = m_firstQueued + m_numQueued;
    if (slot > 7)
        slot -= 8;
    m_queuedSizes[slot] = size;
    m_queuedOffsets[slot] = offset;
    m_queuedUsed[slot] = 1;
    m_numQueued++;
    if (m_commentary->IsDecoding() == 0 && m_commentary->m_decoderOpen == 0)
        PlayNextCommentary();
    return 1;
}

// Starts the first clip of the queue unless one is playing. (OG 0x004ee900)
int cPS2SoundInterface::PlayNextCommentary()
{
    if (m_numQueued == 0)
        return 0;
    if (m_commentary->IsDecoding() != 0)
        return 0;
    m_numQueued--;
    m_commentary->Play(m_queuedOffsets[m_firstQueued], m_queuedSizes[m_firstQueued]);
    m_queuedSizes[m_firstQueued] = 0;
    m_queuedOffsets[m_firstQueued] = 0;
    m_queuedUsed[m_firstQueued] = 0;
    m_firstQueued++;
    if (m_firstQueued > 7)
        m_firstQueued -= 8;
    return 1;
}

// Makes the buffer for a movie's sound and clears it. (OG 0x004ee9b0)
void cPS2SoundInterface::MediaStreamInit(void *format)
{
    m_mediaBufferSize = 88200;
    m_mediaPosition = 0;
    m_mediaPlaying = 0;
    m_unk24c18 = 1;
    gMediaFilling = true;

    DSBUFFERDESC desc;
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DSBCAPS_GETCURRENTPOSITION2 | DSBCAPS_CTRLPOSITIONNOTIFY | DSBCAPS_CTRLVOLUME;
    desc.dwBufferBytes = (unsigned int)m_mediaBufferSize;
    desc.lpwfxFormat = (WAVEFORMATEX *)format;
    if (gpSoundOutput->m_device->CreateSoundBuffer(&desc, &m_mediaBuffer, 0) == 0) {
        void *data = 0;
        DWORD size = 0;
        CheckSoundResult(m_mediaBuffer->Lock(0, 0, &data, &size, 0, 0, DSBLOCK_ENTIREBUFFER));
        ClearBlock(data, (int)size);
        CheckSoundResult(m_mediaBuffer->Unlock(data, size, 0, 0));
        gpSoundOutput->m_device->Compact();
    }
}

// OG 0x004eeaa0
void cPS2SoundInterface::MediaStreamShutdown()
{
    m_mediaBuffer->Stop();
    m_mediaBuffer->Release();
    m_mediaPlaying = 0;
    m_mediaPosition = 0;
}

// Collects the samples; the first time the buffer is full it starts to play. (OG 0x004eead0)
void cPS2SoundInterface::MediaStreamSample(unsigned char *samples, int size, int)
{
    if (gMediaFilling) {
        if (m_mediaPosition + size >= 88200) {
            void *data1;
            void *data2;
            DWORD size1;
            DWORD size2;
            gMediaFilling = false;
            m_mediaBuffer->Lock(0, (unsigned int)m_mediaPosition, &data1, &size1, &data2, &size2, DSBLOCK_ENTIREBUFFER);
            CopyBlock(data1, m_mediaSamples, (int)size1);
            if (size2 > 0)
                CopyBlock(data2, m_mediaSamples + size1, (int)size2);
            m_mediaBuffer->Unlock(data1, size1, data2, size2);
            m_mediaBuffer->Play(0, 0, DSBPLAY_LOOPING);
            m_mediaPlaying = 1;
            return;
        }
        CopyBlock(m_mediaSamples + m_mediaPosition, samples, size);
    } else {
        if (m_mediaPosition + size >= 44100)
            m_mediaPosition = 0;
        CopyBlock(m_mediaSamples + m_mediaPosition, samples, size);
    }
    m_mediaPosition += size;
}
