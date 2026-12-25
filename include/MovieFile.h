#ifndef LR2_MOVIEFILE_H
#define LR2_MOVIEFILE_H

// Reads the movies of the game: MPEG-1 pictures with MPEG layer 2 sound. Port only; the original left this to DirectShow.
#include <stdint.h>

struct cPlatformFile;
struct plm_buffer_t;
struct plm_demux_t;
struct plm_video_t;

// One picture as it is stored: brightness for every pixel, the two colour differences for every 2 x 2 pixels. The rows are longer than
// the picture (multiples of 16 and 8 bytes).
struct sMoviePicture {
    double         time;                    // seconds since the start of the movie
    int            width, height;
    const uint8_t *y, *cb, *cr;             // valid until the next ReadPicture
    int            rowY, rowColour;         // bytes from one row to the next
};

class cMovieFile {
public:
    enum { SOUND_FRAMES = 1152 };

    cMovieFile();
    ~cMovieFile();
    cMovieFile(const cMovieFile &) = delete;
    cMovieFile &operator=(const cMovieFile &) = delete;

    bool Open(const char *path);            // false: not there or of another kind
    void Close();
    int  Width() const { return m_width; }
    int  Height() const { return m_height; }
    int  Frequency() const { return m_frequency; }          // 0 = without sound

    // Pictures and sound are read independently of each other; what is read of one keeps the other in memory up to there.
    bool ReadPicture(sMoviePicture &picture);               // false: that was the last one
    int  ReadSound(short *out);             // left and right after each other; returns SOUND_FRAMES, or 0 after the end

    // Four bytes for a pixel: blue, green, red, 255. `row` is the number of bytes from one row to the next.
    static void ToPixels(const sMoviePicture &picture, uint8_t *out, int row);

private:
    struct sSoundDecoder;
    static void LoadFile(plm_buffer_t *buffer, void *data);
    static void LoadPictures(plm_buffer_t *buffer, void *data);
    bool ReadPacket(int &type);
    void FillSound();

    cPlatformFile *m_file;
    plm_demux_t   *m_splitter;              // the file into packets of pictures and sound
    plm_buffer_t  *m_pictureData, *m_soundData;             // the packets that nobody has read yet
    plm_video_t   *m_pictures;
    sSoundDecoder *m_sound;
    int            m_width, m_height, m_frequency;
    uint8_t        m_block[65536];
};

#endif // LR2_MOVIEFILE_H
