// MovieFile.cpp -- see MovieFile.h. Port only. The decoder is third_party/pl_mpeg.
#include "MovieFile.h"
#include "PlatformFile.h"
#include <stddef.h>       // pl_mpeg.h needs it

#define PL_MPEG_IMPLEMENTATION
#define PLM_NO_STDIO
#include <pl_mpeg.h>
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_NO_SIMD   // the same samples on every system
#include <minimp3.h>

struct cMovieFile::sSoundDecoder {
    mp3dec_t decoder;
    short    samples[MINIMP3_MAX_SAMPLES_PER_FRAME];
};

cMovieFile::cMovieFile()
    : m_file(0), m_splitter(0), m_pictureData(0), m_soundData(0), m_pictures(0), m_sound(0), m_width(0), m_height(0), m_frequency(0)
{
}

cMovieFile::~cMovieFile()
{
    Close();
}

void cMovieFile::Close()
{
    if (m_pictures)
        plm_video_destroy(m_pictures);
    if (m_pictureData)
        plm_buffer_destroy(m_pictureData);
    if (m_soundData)
        plm_buffer_destroy(m_soundData);
    if (m_splitter)
        plm_demux_destroy(m_splitter);
    if (m_file)
        PlatformCloseFile(m_file);
    free(m_sound);
    m_file = 0;
    m_splitter = 0;
    m_pictureData = m_soundData = 0;
    m_pictures = 0;
    m_sound = 0;
    m_width = m_height = m_frequency = 0;
}

void cMovieFile::LoadFile(plm_buffer_t *buffer, void *data)
{
    cMovieFile *self = (cMovieFile *)data;
    const int size = PlatformReadFile(self->m_file, self->m_block, sizeof(self->m_block));
    if (size > 0)
        plm_buffer_write(buffer, self->m_block, (size_t)size);
    else
        plm_buffer_signal_end(buffer);
}

// Puts the next packet where it belongs. False: there are no more.
bool cMovieFile::ReadPacket(int &type)
{
    const plm_packet_t *packet = plm_demux_decode(m_splitter);
    if (packet == 0) {
        plm_buffer_signal_end(m_pictureData);
        return false;
    }
    type = packet->type;
    if (type == PLM_DEMUX_PACKET_VIDEO_1)
        plm_buffer_write(m_pictureData, packet->data, packet->length);
    else if (type == PLM_DEMUX_PACKET_AUDIO_1)
        plm_buffer_write(m_soundData, packet->data, packet->length);
    return true;
}

void cMovieFile::LoadPictures(plm_buffer_t * /*buffer*/, void *data)
{
    int type = 0;
    while (type != PLM_DEMUX_PACKET_VIDEO_1 && ((cMovieFile *)data)->ReadPacket(type)) {
    }
}

// As much as the decoder wants to see to be sure where a frame begins: ten of the longest frames.
void cMovieFile::FillSound()
{
    int type;
    while (plm_buffer_get_remaining(m_soundData) < 16384 && ReadPacket(type)) {
    }
}

bool cMovieFile::Open(const char *path)
{
    Close();
    m_file = PlatformOpenFile(path, FILE_MODE_READ);
    if (m_file == 0)
        return false;
    plm_buffer_t *file = plm_buffer_create_with_capacity(2 * sizeof(m_block));
    plm_buffer_set_load_callback(file, LoadFile, this);
    m_splitter = plm_demux_create(file, 1);
    m_pictureData = plm_buffer_create_with_capacity(PLM_BUFFER_DEFAULT_SIZE);
    m_soundData = plm_buffer_create_with_capacity(PLM_BUFFER_DEFAULT_SIZE);
    plm_buffer_set_load_callback(m_pictureData, LoadPictures, this);
    if (!plm_demux_has_headers(m_splitter) || plm_demux_get_num_video_streams(m_splitter) == 0) {
        Close();
        return false;
    }
    m_pictures = plm_video_create_with_buffer(m_pictureData, 0);
    if (!plm_video_has_header(m_pictures)) {
        Close();
        return false;
    }
    m_width = plm_video_get_width(m_pictures);
    m_height = plm_video_get_height(m_pictures);

    if (plm_demux_get_num_audio_streams(m_splitter) > 0) {
        m_sound = (sSoundDecoder *)calloc(1, sizeof(sSoundDecoder));
        if (m_sound == 0) {
            Close();
            return false;
        }
        mp3dec_init(&m_sound->decoder);
        FillSound();
        mp3dec_frame_info_t info = {};
        const int size = (int)plm_buffer_get_remaining(m_soundData);
        if (mp3dec_decode_frame(&m_sound->decoder, m_soundData->bytes + m_soundData->bit_index / 8, size, 0, &info) == SOUND_FRAMES)
            m_frequency = info.hz;
        mp3dec_init(&m_sound->decoder);
    }
    return true;
}

bool cMovieFile::ReadPicture(sMoviePicture &picture)
{
    const plm_frame_t *frame = m_pictures ? plm_video_decode(m_pictures) : 0;
    if (frame == 0)
        return false;
    picture.time = frame->time;
    picture.width = (int)frame->width;
    picture.height = (int)frame->height;
    picture.y = frame->y.data;
    picture.cb = frame->cb.data;
    picture.cr = frame->cr.data;
    picture.rowY = (int)frame->y.width;
    picture.rowColour = (int)frame->cb.width;
    return true;
}

int cMovieFile::ReadSound(short *out)
{
    if (m_frequency == 0)
        return 0;
    for (;;) {
        FillSound();
        const uint8_t *data = m_soundData->bytes + m_soundData->bit_index / 8;
        int size = (int)plm_buffer_get_remaining(m_soundData);
        // The decoder looks for the beginning of the next frame. After the last one there may be other bytes: it gets that frame alone.
        if (size < 16384 && size > HDR_SIZE && hdr_compare(m_sound->decoder.header, data)) {
            const int frame = hdr_frame_bytes(data, 0) + hdr_padding(data);
            if (frame <= size && (size < frame + HDR_SIZE || !hdr_compare(data, data + frame)))
                size = frame;
        }
        mp3dec_frame_info_t info = {};
        const int frames = mp3dec_decode_frame(&m_sound->decoder, data, size, m_sound->samples, &info);
        if (info.frame_bytes <= 0)
            return 0;
        plm_buffer_skip(m_soundData, (size_t)info.frame_bytes * 8);
        if (frames != SOUND_FRAMES)         // damaged: go on with what comes after it
            continue;
        for (int i = 0; i < SOUND_FRAMES; i++) {
            out[i * 2] = m_sound->samples[i * info.channels];
            out[i * 2 + 1] = m_sound->samples[i * info.channels + info.channels - 1];
        }
        return SOUND_FRAMES;
    }
}

static uint8_t Byte(int value) { return (uint8_t)(value < 0 ? 0 : value > 255 ? 255 : value); }

// The colours of television (ITU-R BT.601) in whole numbers of 1/65536.
void cMovieFile::ToPixels(const sMoviePicture &picture, uint8_t *out, int row)
{
    for (int y = 0; y < picture.height; y++) {
        const uint8_t *light = picture.y + y * picture.rowY;
        const uint8_t *blue = picture.cb + y / 2 * picture.rowColour, *red = picture.cr + y / 2 * picture.rowColour;
        uint8_t *pixel = out + y * row;
        for (int x = 0; x < picture.width; x++, pixel += 4) {
            const int grey = (light[x] - 16) * 76309 + 32768;
            const int cb = blue[x / 2] - 128, cr = red[x / 2] - 128;
            pixel[0] = Byte((grey + cb * 132201) / 65536);
            pixel[1] = Byte((grey - cb * 25675 - cr * 53279) / 65536);
            pixel[2] = Byte((grey + cr * 104597) / 65536);
            pixel[3] = 255;
        }
    }
}
