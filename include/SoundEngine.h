#ifndef LR2_SOUNDENGINE_H
#define LR2_SOUNDENGINE_H

#include "PrintfFormat.h"
#include "LayoutCheck.h"

// Sound Engine.cpp, PC side: the concrete sound system and the player that streams one MS-ADPCM
// .wav file as background music. The player is PC-only; its names are [inferred].

// Port: only 32-bit Windows still has DirectSound here. Everywhere else the sounds go to SoundMixer.h.
#ifdef LR2_DIRECTX
#include <windows.h>
#else
#include "Music.h"
#include "Sound3D.h"
#include "SoundMixer.h"
#endif
#include <atomic>

#include "SoundEffect.h"      // cSoundEffect
#include "String24.h"         // cPS2SoundEffect's two name members
#include "SoundInterface.h"
#include "Maths.h"            // Vector
#include "String24.h"
#include "FileName.h"         // sFileName

// A vector of the sound code with its own length function, which only this side calls. Names [inferred]
struct sSoundVector : Vector {
    void Clear() { x = y = z = 0.0f; }
    float GetLength() const;                                                                 // 0x004af2b0
};

struct cObject;
#ifdef LR2_DIRECTX
struct IDirectSound8;
struct IDirectSoundBuffer;
struct IDirectSound3DBuffer;
typedef HWND               cSoundWindow;
typedef IDirectSoundBuffer cSoundBuffer;
#else
typedef void       *cSoundWindow;
typedef cSoundVoice cSoundBuffer;
#endif

#ifdef LR2_DIRECTX
// Head of the decoded-sample ring, allocated per file. Rewind clears the first three words.
struct sStreamingMusicRing {
    unsigned int m_unk00;
    int          m_readPosition;   // +0x04 [inferred] in m_samples; 0 = decode the next block first
    int          m_samplesRead;    // +0x08 [inferred]
    int          m_numSamples;     // +0x0c [inferred] in the decoded block
    unsigned char *m_block;        // +0x10 [inferred] the encoded block, at m_data
    short       *m_samples;        // +0x14 [inferred] the decoded samples, behind the block
    unsigned char m_data[1];       // +0x18 [inferred] both; OpenWaveFile allocates 0x1c + their size
};

// 0xb0 bytes. A worker thread refills the looping DirectSound buffer.
class cStreamingMusic {
public:
    cStreamingMusic(const char *path, int loop, IDirectSound8 *device);   // 0x004f13e0
    ~cStreamingMusic();                                                   // 0x004f1470

    int  OpenWaveFile(const char *path, int loop, IDirectSound8 *device); // 0x004f14e0
    int  CloseWaveFile();                                                 // 0x004f1800
    void ReleasePlaybackBuffer();                                         // 0x004f1bc0
    void CreatePlaybackBuffer(IDirectSound8 *device, int frequency, int channels);   // 0x004f1c00
    void SetVolume(float volume);                                         // 0x004f1d40
    int  DecodeBlock();                                                   // 0x004f1d70
    int  ReadSamples(short *dest, int count);                             // 0x004f1fa0
    int  Read(void *dest, unsigned int size);                             // 0x004f2070
    void Skip(int size);                                                  // 0x004f20c0
    int  Play(int from, int volume);                                      // 0x004f1860
    int  StopBuffer();                                                    // 0x004f18c0
    int  Rewind();                                                        // 0x004f1970
    int  FillBuffer(int mode);                                            // 0x004f19d0
    int  Stop();                                                          // 0x004f19b0
    int  Pause(int pause);                                                // 0x004f1900
    void ChangeFile(const char *path);                                    // 0x004f1d10

    static void WorkerThread(void *music);                                // 0x004f1320, 0x004f1340

    struct cPlatformFile *m_file;              // +0x00
    struct cPlatformFile *m_extraFile;         // +0x04  closed with the file, never opened here
    unsigned int         m_filePosition;       // +0x08
    WAVEFORMATEX         m_format;             // +0x0c  the `fmt ` chunk
    unsigned short       m_samplesPerBlock;    // +0x1e  MS-ADPCM extension
    unsigned short       m_numCoefficients;    // +0x20
    short                m_coefficients[14];   // +0x22  seven pairs
    short                m_unk3e;              // +0x3e
    WAVEFORMATEX         m_bufferFormat;       // +0x40  16-bit PCM, set by CreatePlaybackBuffer
    sStreamingMusicRing *m_ring;               // +0x54
    unsigned int         m_factSampleCount;    // +0x58
    unsigned int         m_dataOffset;         // +0x5c
    int                  m_extraFormatSize;    // +0x60  compared signed (0x004f1674)
    void                *m_extraFormat;        // +0x64
    int                  m_dataSize;           // +0x68  divided signed (0x004f178a)
    IDirectSound8       *m_device;             // +0x6c
    IDirectSoundBuffer  *m_buffer;             // +0x70
    unsigned int         m_bufferSize;         // +0x74
    unsigned int         m_chunkSize;          // +0x78
    std::atomic<int>     m_pendingChunks;      // +0x7c
    HANDLE               m_workerEvent;        // +0x80  set by DirectSound
    struct cPlatformThread *m_workerThread;    // +0x84
    std::atomic<int>     m_workerQuit;         // +0x88  in the original the thread's number
    unsigned int         m_playCursor;         // +0x8c
    std::atomic<int>     m_workerState;        // +0x90  shared with the worker; 1 keeps the worker out of the buffer
    std::atomic<int>     m_playing;            // +0x94  read by the worker
    volatile int         m_wasPlaying;         // +0x98
    int                  m_loop;               // +0x9c
    int                  m_blockHeaderSize;    // +0xa0
    int                  m_samplesPerBlockTwice; // +0xa4  compared signed (0x004f1da0)
    int                  m_numBlocks;          // +0xa8
    int                  m_numSamples;         // +0xac  compared signed (0x004f1fc2)
};

LR2_CHECK(sizeof(cStreamingMusic) == 0xb0);
#endif // LR2_DIRECTX

struct sInitSoundEffect;

// The three pools below. The first class and its virtuals are PS2-attested; the names of the other two, of every
// non-virtual method and of the data members are [inferred].

// One loaded sound file, shared by the effects that play it.
struct cSoundSample {
    cSoundSample();                  // 0x004b0a20
    ~cSoundSample();                 // 0x004b0a80
    void Reset();                    // 0x004b0a40
    void Release();                  // 0x004b0a90
    void FreeData();                 // 0x004b0bd0
    int  Load(sFileName fileName);   // 0x004b0ad0

    int                 m_refCount;  // +0x00
    sFileName           m_fileName;  // +0x04
    int                 m_inUse;     // +0x84
    unsigned int        m_dataSize;  // +0x88
    char               *m_data;      // +0x8c
    cSoundBuffer *m_buffer;    // +0x90
    int                 m_frequency; // +0x94
};

struct cPS2SoundEffect : cSoundEffect {
    cPS2SoundEffect();               // 0x004b0340
    virtual ~cPS2SoundEffect();      // 0x004b04c0
    virtual void SetPriority(unsigned int priority);        // 0x004b05d0
    virtual void SetFlags(unsigned int flags);              // 0x004b05f0
    virtual void SetOffTimes(float a, float b);             // 0x004b0610
    virtual void SetOnTimes(float a, float b);              // 0x004b0630
    virtual void SetFadeTimes(float a, float b);            // 0x004b0650
    virtual void SetVol(float left, float right);           // 0x004b0670
    virtual void SetPitch(float pitch);                     // 0x004b0700
    virtual void SetPosition(float x, float y, float z);    // 0x004b0560
    virtual void SetVelocity(float x, float y, float z);    // 0x004b0580
    virtual void SetDirection(float x, float y, float z);   // 0x004b05a0
    virtual void SetObjectDistances(float a, float b);      // 0x004b05c0
    virtual int  GetSoundIndex();                           // 0x004b0550
    virtual void StartSound();                              // 0x004b0750
    virtual void StopSound();                               // 0x004b0780
    virtual void AllowReverb(int allow);                    // 0x004b0790
    void Reset();                    // 0x004b03b0
    void Release();                  // 0x004b04e0
    void ReleaseBuffer();            // 0x004b0500
    void WaitOffTime();              // [inferred], always inlined
    void WaitOnTime();               // [inferred], always inlined
    // [inferred] The lower, the sooner it plays: priority first, then distance.
    float GetRank() const { return (10.0f - (float)(m_flags & 0xf)) * 50.0f + m_distance; }

    sSoundVector        m_velocity;  // +0x04
    sSoundVector        m_position;  // +0x10
    sSoundVector        m_direction; // +0x1c
    int                 m_index;     // +0x28
    int                 m_inUse;     // +0x2c
    int                 m_started;   // +0x30
    int                 m_stopped;   // +0x34
    int                 m_paused;    // +0x38
    int                 m_rewind;    // +0x3c  set by StartSound
    int                 m_silent;    // +0x40  until the first update that could hear it
    void               *m_owner;     // +0x44
    int                 m_hasOwner;  // +0x48  0 for the owner name NON C OBJECT
    String24            m_ownerName; // +0x4c
    String24            m_name;      // +0x64
    float               m_pitch;     // +0x7c  0..4
    float               m_volLeft;   // +0x80
    float               m_volRight;  // +0x84
    float               m_maxDistance;   // +0x88  150 at first
    float               m_minDistance;   // +0x8c  30 at first
    float               m_offTimeA;  // +0x90
    float               m_offTimeB;  // +0x94
    float               m_onTimeA;   // +0x98
    float               m_onTimeB;   // +0x9c
    float               m_fadeTimeA; // +0xa0
    float               m_fadeTimeB; // +0xa4
    float               m_duration;  // +0xa8  of the state below
    float               m_timer;     // +0xac
    int                 m_fadeState; // +0xb0  0 none, 1 out, 2 in
    float               m_fadeLevel; // +0xb4  0..1
    unsigned int        m_flags;     // +0xb8  low four bits = priority
    cSoundSample       *m_sample;    // +0xbc
    cSoundBuffer *m_buffer;    // +0xc0
#ifdef LR2_DIRECTX
    IDirectSound3DBuffer *m_buffer3D;    // +0xc4
    IUnknown           *m_unkc8;     // +0xc8  a second interface of the buffer
#else
    int                 m_placed;    // the output "3D" has set the two distances
    float               m_fullDistance, m_farDistance;
    sSoundPlace         m_place;     // used from the next UpdateListener on
#endif
    int                 m_frequency; // +0xcc
    cPS2SoundEffect    *m_nextActive;    // +0xd0
    float               m_distance;  // +0xd4  to the nearest listener
};

struct cSoundListener {
    cSoundListener();                // 0x004b0fa0
    ~cSoundListener();               // 0x004b1000
    void Reset();                    // 0x004b0fc0
    void Release();                  // 0x004b1010

    int      m_inUse;                // +0x00
    int      m_paused;               // +0x04
    int      m_index;                // +0x08
    String24 m_name;                 // +0x0c
    void    *m_object;               // +0x24  the game object that hears
    float    m_volLeft;              // +0x28
    float    m_volRight;             // +0x2c
    int      m_reverb;               // +0x30
};

// The DirectSound side, PC-only: an abstract class (vtable 0x00536f8c, every slot but the first pure) with one class
// for each kind of output. All names [inferred].
struct cSoundOutput {
    virtual ~cSoundOutput() {}                                                   // slot  0  0x004ef9b0
    virtual void Initialise(cSoundWindow window) = 0;                                    // slot  1
    virtual void Release() = 0;                                                  // slot  2
    virtual cSoundBuffer *CreateBuffer(const void *wave, unsigned int flags) = 0;   // slot  3
    virtual void ReleaseBuffer(cSoundBuffer **buffer) = 0;                 // slot  4
    virtual cSoundBuffer *DuplicateBuffer(cSoundBuffer *buffer) = 0; // slot  5
    virtual void ReleaseEffect(cPS2SoundEffect *effect) = 0;                     // slot  6
    virtual void UpdateListener() = 0;                                           // slot  7
    virtual unsigned int GetSampleRate(const void *wave, unsigned int unused) = 0;   // slot  8
    virtual int  Play(cSoundBuffer *buffer, unsigned int loop) = 0;        // slot  9
    virtual int  Stop(cSoundBuffer *buffer) = 0;                           // slot 10
    virtual int  IsPlaying(cSoundBuffer *buffer) = 0;                      // slot 11
    virtual int  SetFrequency(cSoundBuffer *buffer, int frequency) = 0;    // slot 12
    virtual int  Rewind(cSoundBuffer *buffer) = 0;                         // slot 13
    virtual void UpdateEffect(cPS2SoundEffect *effect) = 0;                      // slot 14

#ifdef LR2_DIRECTX
    IDirectSound8      *m_device;          // +0x04
    cSoundBuffer *m_primaryBuffer;   // +0x08
#endif
    int                 m_status;          // +0x0c  set once the output works
};
extern cSoundOutput *gpSoundOutput;   // 0x00653124

// Finds the format and the samples of a .wav image. The DirectX SDK's dsutil.c has the same helper. [inferred]
// The same copy and clear loops as fmemcpy and fmemclear, as ordinary functions. [inferred]
#ifdef LR2_DIRECTX
void CopyBlock(void *dest, const void *source, int size);               // 0x00503390
void ClearBlock(void *dest, int size);                                  // 0x005033c0
int  DSParseWaveResource(const void *resource, WAVEFORMATEX **header, unsigned char **data, int *size, int *encoding);   // 0x00502fc0
// Copies samples; encoding 8 flips the sign bit of each byte, 16 swaps the bytes of each word. [inferred]
void DSCopyWaveData(void *dest, const unsigned char *source, int size, int encoding);   // 0x00502f40
void ReportDirectSoundError(HRESULT result, const char *format, ...) LR2_PRINTF(2, 3);              // 0x005032f0
#endif // LR2_DIRECTX
float VolumeToPower(float volume);                                               // 0x00503340 [inferred]

#ifdef LR2_DIRECTX
// 3D sound with a listener, vtable 0x00536f50.
struct cSoundOutput3D : cSoundOutput {
    cSoundOutput3D(HWND window);                                                 // 0x004ef930
    virtual ~cSoundOutput3D();                                                   // 0x004ef990, deleting 0x004ef970
    virtual void Initialise(HWND window);                                        // 0x004ef9d0
    virtual void Release();                                                      // 0x004efab0
    virtual IDirectSoundBuffer *CreateBuffer(const void *wave, unsigned int flags);   // 0x004efb20
    virtual void ReleaseBuffer(IDirectSoundBuffer **buffer);                     // 0x004efd30
    virtual IDirectSoundBuffer *DuplicateBuffer(IDirectSoundBuffer *buffer);     // 0x004f0e60
    virtual void ReleaseEffect(cPS2SoundEffect *effect);                         // 0x004efd60
    virtual void UpdateListener();                                               // 0x004f03b0
    virtual unsigned int GetSampleRate(const void *wave, unsigned int unused);   // 0x004efdd0
    virtual int  Play(IDirectSoundBuffer *buffer, unsigned int loop);            // 0x004f0ed0
    virtual int  Stop(IDirectSoundBuffer *buffer);                               // 0x004efe40
    virtual int  IsPlaying(IDirectSoundBuffer *buffer);                          // 0x004f0f20
    virtual int  SetFrequency(IDirectSoundBuffer *buffer, int frequency);        // 0x004efe80
    virtual int  Rewind(IDirectSoundBuffer *buffer);                             // 0x004f0fb0
    virtual void UpdateEffect(cPS2SoundEffect *effect);                          // 0x004efee0
    void Create3DBuffer(cPS2SoundEffect *effect);                                // 0x004f02f0

    int                            m_unk10;           // +0x10
    struct IDirectSound3DListener *m_listener;        // +0x14
    IUnknown                      *m_unk18;           // +0x18
    IUnknown                      *m_unk1c;           // +0x1c
    IUnknown                      *m_unk20;           // +0x20
};

// Plain stereo, vtable 0x00536fcc.
struct cSoundOutputStereo : cSoundOutput {
    cSoundOutputStereo(HWND window);                                             // 0x004f04e0
    virtual ~cSoundOutputStereo();                                               // 0x004f0530, deleting 0x004f0510
    virtual void Initialise(HWND window);                                        // 0x004f0550
    virtual void Release();                                                      // 0x004f0690
    virtual IDirectSoundBuffer *CreateBuffer(const void *wave, unsigned int flags);   // 0x004f0c50 (folded)
    virtual void ReleaseBuffer(IDirectSoundBuffer **buffer);                     // 0x004efd30 (folded)
    virtual IDirectSoundBuffer *DuplicateBuffer(IDirectSoundBuffer *buffer);     // 0x004f0e60
    virtual void ReleaseEffect(cPS2SoundEffect *effect);                         // 0x004f06c0
    virtual void UpdateListener();                                               // 0x004038d0 (folded, empty)
    virtual unsigned int GetSampleRate(const void *wave, unsigned int unused);   // 0x004efdd0 (folded)
    virtual int  Play(IDirectSoundBuffer *buffer, unsigned int loop);            // 0x004f0ed0
    virtual int  Stop(IDirectSoundBuffer *buffer);                               // 0x004f06f0
    virtual int  IsPlaying(IDirectSoundBuffer *buffer);                          // 0x004f0f20
    virtual int  SetFrequency(IDirectSoundBuffer *buffer, int frequency);        // 0x004f0f50
    virtual int  Rewind(IDirectSoundBuffer *buffer);                             // 0x004f0fb0
    virtual void UpdateEffect(cPS2SoundEffect *effect);                          // 0x004f0730
};

// The simplest output, used when stereo fails; vtable 0x0053700c.
struct cSoundOutputBasic : cSoundOutput {
    cSoundOutputBasic(HWND window);                                              // 0x004f0aa0
    virtual ~cSoundOutputBasic();                                                // 0x004f0af0, deleting 0x004f0ad0
    virtual void Initialise(HWND window);                                        // 0x004f0b10
    virtual void Release();                                                      // 0x004f0690 (folded)
    virtual IDirectSoundBuffer *CreateBuffer(const void *wave, unsigned int flags);   // 0x004f0c50
    virtual void ReleaseBuffer(IDirectSoundBuffer **buffer);                     // 0x004f0e30
    virtual IDirectSoundBuffer *DuplicateBuffer(IDirectSoundBuffer *buffer);     // 0x004f0e60
    virtual void ReleaseEffect(cPS2SoundEffect *effect);                         // 0x004f0ea0
    virtual void UpdateListener();                                               // 0x004038d0 (folded, empty)
    virtual unsigned int GetSampleRate(const void *wave, unsigned int unused);   // 0x004efdd0 (folded)
    virtual int  Play(IDirectSoundBuffer *buffer, unsigned int loop);            // 0x004f0ed0
    virtual int  Stop(IDirectSoundBuffer *buffer);                               // 0x004efe40 (folded)
    virtual int  IsPlaying(IDirectSoundBuffer *buffer);                          // 0x004f0f20
    virtual int  SetFrequency(IDirectSoundBuffer *buffer, int frequency);        // 0x004f0f50
    virtual int  Rewind(IDirectSoundBuffer *buffer);                             // 0x004f0fb0
    virtual void UpdateEffect(cPS2SoundEffect *effect);                          // 0x004f0fd0
};
#else

// The outputs "basic" (the same on both sides), "stereo" and "3D" on the mixer. Port only.
struct cSoundOutputMixer : cSoundOutput {
    explicit cSoundOutputMixer(cSoundInterface::SoundQuality quality);
    ~cSoundOutputMixer() override;
    void Initialise(cSoundWindow window) override;
    void Release() override;
    cSoundBuffer *CreateBuffer(const void *file, unsigned int size) override;
    void ReleaseBuffer(cSoundBuffer **buffer) override;
    cSoundBuffer *DuplicateBuffer(cSoundBuffer *buffer) override;
    void ReleaseEffect(cPS2SoundEffect *effect) override;
    void UpdateListener() override;
    unsigned int GetSampleRate(const void *file, unsigned int size) override;
    int  Play(cSoundBuffer *buffer, unsigned int loop) override;
    int  Stop(cSoundBuffer *buffer) override;
    int  IsPlaying(cSoundBuffer *buffer) override;
    int  SetFrequency(cSoundBuffer *buffer, int frequency) override;
    int  Rewind(cSoundBuffer *buffer) override;
    void UpdateEffect(cPS2SoundEffect *effect) override;

    static void FillOutput(void *data, short *out, int frames);
    void Record(int step);              // for "/soundfile FILE": writes what is heard until this step of the race

    void UpdateEffect3D(cPS2SoundEffect *effect);

    cSoundInterface::SoundQuality m_quality;
    cSoundMixer                   m_mixer;
    std::atomic<bool>             m_audible;
};

extern cMusicPlayer gMusicPlayer;      // MixerMusic.cpp
#endif // LR2_DIRECTX

// The concrete class the PAL MAP calls cPS2SoundInterface; 0x2a624 bytes on the PC. Only the music
// members are modelled so far.
struct cPS2SoundInterface : cSoundInterface {
    cPS2SoundInterface(int reverbType);        // 0x004af380
    virtual ~cPS2SoundInterface();             // 0x004af430, deleting destructor 0x004af410
    virtual void Suspend();                                                  // 0x004b1020
    virtual int  IsSuspended();                                              // 0x004b13d0
    virtual void Restore();                                                  // 0x004b1150
    virtual void GetQuality(SoundQuality &q);                                // 0x004af6c0
    virtual void SetQuality(SoundQuality q);                                 // 0x004af6d0
    // The PC class leaves these six empty; the linker folded them.
    virtual void CreateSoundSample() {}
    virtual void MasterStopSounds(float /*fade*/, int /*mode*/) {}
    virtual void UpLoadAllSounds() {}
    virtual void SetCacheSizes(unsigned int /*a*/, unsigned int /*b*/, unsigned int /*c*/) {}
    virtual void FlushCache(unsigned int /*mode*/) {}
    virtual void SetFileRootPath(const char * /*path*/) {}
    virtual void UpdateSoundSystem(int frames);                              // 0x004af810
    virtual void MasterSetVolume(float left, float right);                   // 0x004af710
    virtual void MasterGetVolume(float &left, float &right);                 // 0x004af790
    virtual void MasterSetReverb(float a, float b);                          // 0x004af7b0
    virtual void MasterPauseSounds(int pause);                               // 0x004af7e0
    virtual void SfxAddSound(sInitSoundEffect *init, void *owner, unsigned int flags);   // 0x004aff40
    virtual void SfxRemoveSound(cSoundEffect *sound);                        // 0x004b01e0
    virtual void SfxRemoveAllFromObj(void *obj);                             // 0x004b01f0
    virtual cSoundEffect *SfxGetSound(void *owner, String24 *name);          // 0x004b0220
    virtual int  GetSoundStatus(int which);                                  // 0x004b0290
    virtual void CdSetStreamingMusic(const sFileName &file, int loop);       // 0x004ef360
    virtual void CdPlayTrack(int track);                                     // 0x004eec50
    virtual void CdStopTrack();                                              // 0x004eed90
    virtual void CdPauseTrack(int pause);                                    // 0x004ef2a0
    virtual void CdSetVol(float left, float right);                          // 0x004eedf0
    virtual void CdGetVol(float &left, float &right);                        // 0x004ef060
    virtual void ListenerAdd(const String24 *name, void *listener);          // 0x004b0c20
    virtual void ListenerRemove(void *listener);                             // 0x004b0c60
    virtual void ListenerPause(void *listener, int pause);                   // 0x004b0ca0
    virtual void ListenerReverb(void *listener, int reverb);                 // 0x004b0cc0
    virtual void ListenerVol(void *listener, float left, float right);       // 0x004b0ce0

    void Initialise();                         // 0x004af4e0 [inferred]
    void CreateOutput();                       // port: was twice in Initialise and Restore
    void UpdateEffects();                      // 0x004af980 [inferred]
    void StopFinishedEffects();                // 0x004af860 [inferred]
    void UpdateActiveEffects();                // 0x004af8d0 [inferred]
    int  PlayNextCommentary();                 // 0x004ee900 [inferred]
    int  QueueCommentary(int offset, int size);   // 0x004ee880 [inferred]
    void ClearCommentaryQueue()                // [inferred] inlined in StreamingSFXInit and StreamingSFXStop
    {
        for (int i = 0; i < 8; i++) {
            m_queuedSizes[i] = 0;
            m_queuedOffsets[i] = 0;
            m_queuedUsed[i] = 0;
        }
    }
#ifdef LR2_DIRECTX
    int  CheckSoundResult(HRESULT hr);         // 0x004ef630 [inferred]
#endif
    virtual void StreamingSFXInit(char *name, int a, int b);                 // 0x004ee700
    virtual void StreamingSFXVol(float vol);                                 // 0x004ee7e0
    virtual void StreamingSFXPlay(int offset, int size);                     // 0x004ee800
    virtual void StreamingSFXStop(int all);                                  // 0x004ee820
    virtual void StreamingSFXShutDown();                                     // 0x004ee7a0
    virtual void MediaStreamInit(void *format);                              // 0x004ee9b0
    virtual void MediaStreamShutdown();                                      // 0x004eeaa0
    virtual void MediaStreamSample(unsigned char *samples, int size, int b); // 0x004eead0
    void ResetEffects();                       // 0x004b02d0 [inferred]
    cPS2SoundEffect *GetFreeEffect();          // 0x004b0320 [inferred]
    void ResetSamples();                       // 0x004b07c0 [inferred]
    cSoundSample *FindSample(const char *name);   // 0x004b0800 [inferred]
    cSoundSample *GetFreeSample();             // 0x004b0870 [inferred]
    cSoundSample *LoadSample(sFileName *fileName);                       // 0x004b08a0 [inferred]
    void MakeSampleName(sFileName *result, const sFileName *fileName);   // 0x004b09b0 [inferred]
    void ResetListeners();                     // 0x004b0d80 [inferred]
    cSoundListener *GetFreeListener();         // 0x004b0da0 [inferred]
    cSoundListener *FindListener(void *object);   // 0x004b0dc0 [inferred]
    void GetNearestListenerPosition(const Vector *position, Vector *result);      // 0x004b0df0 [inferred]
    void GetNearestListener(const Vector *position, cSoundListener **result);     // 0x004b0ed0 [inferred]
    void ReleaseEffects();                     // 0x004b0300 [inferred]
    void ReleaseSamples();                     // 0x004b07e0 [inferred]
    void StopMusic();                          // 0x004eec30 [inferred]
    int  HasListeners();                       // 0x004b0f90 [inferred]
    void StopStreamingMusic();                 // 0x004ef520 [inferred]
    void ReleaseStreamingMusic();              // 0x004ef5c0 [inferred]
    void PlayStreamingMusic(int track);        // 0x004ef3b0 [inferred]
    void PauseStreamingMusic(int pause);       // 0x004ef550 [inferred] does nothing
    void SetStreamingMusicVolume(float left, float right);     // 0x004ef560 [inferred]
    void GetStreamingMusicVolume(float &left, float &right);   // 0x004ef5a0 [inferred]

    char             _unmodelled04[0x08 - 0x04];
    int              m_suspended;              // +0x00008 [inferred]
    SoundQuality     m_quality;                // +0x0000c
    int              m_noOutput;               // +0x00010 [inferred] no sound output could be made
    float            m_frameTime;              // +0x00014 [inferred]
    int              m_unk18;                  // +0x00018
    int              m_maxActive;              // +0x0001c [inferred]
    cPS2SoundEffect *m_firstActive;            // +0x00020 [inferred]
    float            m_masterVolLeft;          // +0x00024
    float            m_masterVolRight;         // +0x00028
    float            m_reverbRoom;             // +0x0002c [inferred] -2000..2000
    float            m_reverbDecay;            // +0x00030 [inferred]
    int              m_reverbChanged;          // +0x00034 [inferred]
    int              m_paused;                 // +0x00038
    cPS2SoundEffect  m_effects[0x200];         // +0x0003c
    cSoundSample     m_samples[0x100];         // +0x1b03c
    char             _unmodelled2483c[0x2484c - 0x2483c];
#ifdef LR2_DIRECTX
    MCI_OPEN_PARMS   m_cd;                     // +0x2484c [inferred] the CD player, its device ID at +0x24850
    int              m_cdTrack;                // +0x24860 [inferred]
    int              m_cdPlaying;              // +0x24864 [inferred]
#endif
    int              m_musicStarted;           // +0x24868
    int              m_useStreamingMusic;      // +0x2486c
    int              m_musicCreated;           // +0x24870
    char             m_musicPath[0x80];        // +0x24874 [inferred] folder and start of the file name
#ifdef LR2_DIRECTX
    WCHAR            m_musicFile[0x80];        // +0x248f4 [inferred]
    cStreamingMusic *m_music;                  // +0x249f4
#endif
    float            m_musicVolume;            // +0x249f8 [inferred]
    cSoundListener   m_listeners[8];           // +0x249fc
    int              m_numListeners;           // +0x24b9c
    int              m_commentaryOpen;         // +0x24ba0 [inferred]
#ifdef LR2_DIRECTX
    class cCommentaryStream *m_commentary;     // +0x24ba4 [inferred]
#endif
    int              m_firstQueued;            // +0x24ba8 [inferred] the queue of commentary clips
    int              m_numQueued;              // +0x24bac [inferred]
    int              m_queuedSizes[8];         // +0x24bb0 [inferred]
    int              m_queuedOffsets[8];       // +0x24bd0 [inferred]
    int              m_queuedUsed[8];          // +0x24bf0 [inferred]
#ifdef LR2_DIRECTX
    IDirectSoundBuffer *m_mediaBuffer;         // +0x24c10 [inferred] the sound of a movie
    int              m_mediaPlaying;           // +0x24c14 [inferred]
    int              m_unk24c18;               // +0x24c18
    int              m_mediaBufferSize;        // +0x24c1c [inferred]
    int              m_mediaPosition;          // +0x24c20 [inferred]
    BYTE             m_mediaSamples[0x5a00];   // +0x24c24 [inferred]
#endif
};

LR2_CHECK(sizeof(cPS2SoundInterface) == 0x2a624);

// Where a sound comes from: its own position unless a body carries it. [inferred], always inlined
inline void GetEffectPosition(cPS2SoundEffect *effect, Vector *position)
{
    if (effect->m_hasOwner == 0)
        *position = effect->m_position;
    else if (cSoundInterface::ObjectHasPhysics(effect->m_owner))
        cSoundInterface::ObjectGetPositionVector(effect->m_owner, position);
    else
        *position = effect->m_position;
}

// The lazily-built sound system singleton [inferred names].
void *GetSoundWindow();           // 0x004ee6d0 [inferred]
extern void *g_soundInit;         // 0x00653128  what GetSoundWindow returned
extern cSoundInterface *g_soundSystem;   // 0x0065312c  (the singleton; 0 until first init)

#endif // LR2_SOUNDENGINE_H
