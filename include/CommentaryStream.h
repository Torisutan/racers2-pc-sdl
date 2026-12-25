#ifndef LR2_COMMENTARYSTREAM_H
#define LR2_COMMENTARYSTREAM_H
#include "LayoutCheck.h"

// The player that streams the race commentary (Ogg Vorbis) into a looping DirectSound buffer. PC-only; the class,
// the members and the file are named after the warning cPS2SoundInterface prints ("SSFX Commentary", 0x004ee70c),
// everything [inferred].
#include <windows.h>
#include <vorbis/codec.h>

struct IDirectSound8;
struct IDirectSoundBuffer;

// 0x42f8 bytes (operator new at 0x004ee74b).
class cCommentaryStream {
public:
    cCommentaryStream(const char *path, IDirectSound8 *device, int frequency, int channels);   // 0x004f2110
    ~cCommentaryStream();                                                 // 0x004f2250

    void Update();                                                        // 0x004f2270
    void Play(int offset, int size);                                      // 0x004f2450
    void Stop();                                                          // 0x004f24e0
    void SetVolume(float volume);                                         // 0x004f2560
    int  IsDecoding();                                                    // 0x004f2590
    void OpenDecoder();                                                   // 0x004f2740
    void CloseDecoder();                                                  // 0x004f2990
    int  Decode(char *samples, int size);                                 // 0x004f29f0, bytes decoded, -1 at the end
    void ReleasePlaybackBuffer();                                         // 0x004f2ea0
    void CreatePlaybackBuffer(IDirectSound8 *device, int frequency, int channels);   // 0x004f2ec0

    int                  m_decoderOpen;        // +0x00  set once the Vorbis headers are read
    int                  m_playing;            // +0x04
    int                  m_startOffset;        // +0x08  first byte of the clip in the file
    int                  m_clipSize;           // +0x0c
    IDirectSoundBuffer  *m_buffer;             // +0x10
    int                  m_decoding;           // +0x14  1 until the clip has been decoded to its end
    HANDLE               m_file;               // +0x18
    int                  m_filePosition;       // +0x1c
    int                  m_finished;           // +0x20
    int                  m_unk24;              // +0x24
    char                 m_samples[0x2000];    // +0x28  decoded samples on their way to the buffer
    ogg_sync_state       m_syncState;          // +0x2028
    ogg_stream_state     m_streamState;        // +0x2048
    ogg_page             m_page;               // +0x21b0
    ogg_packet           m_packet;             // +0x21c0
    vorbis_info          m_info;               // +0x21e0
    vorbis_comment       m_comment;            // +0x2200
    vorbis_dsp_state     m_dspState;           // +0x2210
    vorbis_block         m_block;              // +0x2280
    char                *m_readBuffer;         // +0x22f0  where libogg wants the next bytes of the file
    ogg_int16_t          m_convBuffer[4096];   // +0x22f4  samples converted to 16 bits
    int                  m_convSize;           // +0x42f4  how many of them per channel
};
LR2_CHECK(sizeof(cCommentaryStream) == 0x42f8);

// One overlapped read of the commentary file. [inferred]
struct sAsyncRead {
    int        m_active;         // +0x00
    int        m_overlapped;     // +0x04  0 = the read was finished when it started
    HANDLE     m_file;           // +0x08
    DWORD      m_size;           // +0x0c
    DWORD      m_bytesRead;      // +0x10
    void      *m_buffer;         // +0x14  where the read goes
    void      *m_dest;           // +0x18  where the caller wants it
    OVERLAPPED m_overlap;        // +0x1c
};
const int MAX_ASYNC_READS = 32;
extern sAsyncRead gAsyncReads[MAX_ASYNC_READS];                           // 0x006e4810

int  StartAsyncRead(HANDLE file, int offset, void *dest, DWORD size);     // 0x004f25a0, -1 when it fails
int  WaitForAsyncRead(int index, DWORD *bytesRead);                       // 0x004f2610
int  GetNumAsyncReads();                                                  // 0x004f2690
int  FindFinishedAsyncRead(int *index);                                   // 0x004f26b0
sAsyncRead *GetAsyncRead(int index);                                      // 0x004f2730

#endif // LR2_COMMENTARYSTREAM_H
