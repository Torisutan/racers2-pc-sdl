// MoviePlayer.cpp -- plays the game's movies (MovieFile.h). The original did this with a DirectShow graph and Microsoft's DirectShow
// base classes. As there, the function returns when the movie is over, and Escape ends it if `canSkip` allows that; here a button of a
// controller does as well.
#include "MovieTextureRenderer.h"
#include <atomic>
#include <string.h>
#include "CmdLine.h"
#include "GameMain.h"
#include "InputDevice.h"
#include "InputManager.h"
#include "MovieFile.h"
#include "PlatformSound.h"
#include "PlatformTime.h"
#include "PlatformWindow.h"
#include "Renderer.h"
#include "Screenshot.h"
#include "StateHash.h"

// The sound between the main thread, which decodes it in advance, and the thread of the sound card. Each side changes only its own number.
class cMovieSound {
public:
    cMovieSound() : m_written(0), m_read(0), m_missed(0), m_ended(false) {}

    void Fill(cMovieFile &movie)
    {
        short block[cMovieFile::SOUND_FRAMES * 2];
        while (!m_ended && m_written - m_read <= ROOM - cMovieFile::SOUND_FRAMES) {
            if (movie.ReadSound(block) == 0) {
                m_ended = true;
                break;
            }
            for (unsigned int i = 0; i < cMovieFile::SOUND_FRAMES; i++) {
                const unsigned int place = (m_written + i) % ROOM * 2;
                m_ring[place] = block[i * 2];
                m_ring[place + 1] = block[i * 2 + 1];
            }
            m_written += cMovieFile::SOUND_FRAMES;
        }
    }

    static void Play(void *data, short *out, int frames)
    {
        cMovieSound *self = (cMovieSound *)data;
        const bool ended = self->m_ended;           // before m_written, which does not change any more then
        const unsigned int read = self->m_read, ready = self->m_written - read;
        const unsigned int wanted = (unsigned int)frames, count = ready < wanted ? ready : wanted;
        for (unsigned int i = 0; i < count; i++) {
            const unsigned int place = (read + i) % ROOM * 2;
            *out++ = self->m_ring[place];
            *out++ = self->m_ring[place + 1];
        }
        self->m_read = read + count;
        memset(out, 0, (wanted - count) * 2 * sizeof(short));
        if (!ended)
            self->m_missed += wanted - count;
    }

    unsigned int Length() const { return m_written; }       // in frames, of the whole movie once it has ended
    unsigned int Missed() const { return m_missed; }        // frames of silence, because Fill was not called in time

private:
    enum { ROOM = 32768 };              // frames, three quarters of a second; a power of 2
    std::atomic<unsigned int> m_written, m_read, m_missed;
    std::atomic<bool>         m_ended;
    short                     m_ring[ROOM * 2];
};

bool cMovieButtons::Pressed()
{
    bool down = false;
    for (int i = 0; i < 2; i++) {
        cInputDevice *controller = g_inputManager->GetDevice(i, 3);
        if (controller && (controller->IsButtonPressed(0) || controller->IsButtonPressed(8)))
            down = true;
    }
    const bool pressed = down && !m_down;
    m_down = down;
    return pressed;
}

// False: the movie is to end.
static bool HandleEvents(int canSkip)
{
    unsigned int character;
    for (;;) {
        switch (PlatformNextEvent(character)) {
        case EVENT_NONE:
            return true;
        case EVENT_QUIT:
            gExitRequested = 1;
            return false;
        case EVENT_CHARACTER:
            if ((character == 27 && canSkip != CANNOT_SKIP) || ((character == 13 || character == ' ') && canSkip == SKIP_WITH_MORE_KEYS))
                return false;
            break;
        case EVENT_PHOTO:
            SaveScreenshot();
            break;
        }
    }
}

struct sMoviePlayback {
    cMovieFile  movie;
    cMovieSound sound;

    void Play(int canSkip);

private:
    // Milliseconds since the start. The time during which there was no sound does not count, so that the picture waits for it.
    int Time() const
    {
        const int missed = m_playing ? (int)((unsigned long long)sound.Missed() * 1000 / (unsigned int)movie.Frequency()) : 0;
        return (int)(PlatformMilliseconds() - m_start) - missed;
    }

    unsigned int m_start;
    bool         m_playing;             // there is a sound card
};

void sMoviePlayback::Play(int canSkip)
{
    enum { TOO_LATE = 60, MOST_LEFT_OUT = 5 };
    if (!HandleEvents(CANNOT_SKIP))           // a key that was pressed before the movie does not end it
        return;
    m_playing = false;
    if (movie.Frequency()) {
        sound.Fill(movie);
        m_playing = PlatformStartSound(cMovieSound::Play, &sound, movie.Frequency(), 2) != 0;
    }
    m_start = PlatformMilliseconds();

    sMoviePicture picture;
    bool more = movie.ReadPicture(picture);
    int  number = 0, leftOut = 0;
    cMovieButtons buttons;
    while (HandleEvents(canSkip) && !(buttons.Pressed() && canSkip != CANNOT_SKIP)) {
        if (m_playing)
            sound.Fill(movie);
        const int due = more ? (int)(picture.time * 1000.0) : m_playing ? (int)((unsigned long long)sound.Length() * 1000 / (unsigned int)movie.Frequency()) : 0;
        const int wait = due - Time();
        if (wait > 0) {
            PlatformSleep(wait < 10 ? (unsigned int)wait : 10);
            continue;
        }
        if (!more)
            break;
        // On a slow computer pictures are left out, but not all of them.
        number++;
        const int wanted = StateHash_MoviePicture(number);
        if (wanted || wait > -TOO_LATE || leftOut >= MOST_LEFT_OUT) {
            leftOut = 0;
            gpRenderer->ShowMoviePicture(picture);
        } else {
            leftOut++;
        }
        more = movie.ReadPicture(picture);
    }
    if (m_playing)
        PlatformStopSound();
}

int PlayMovieFile(const sFileName &name, int canSkip)
{
    if (gExitRequested || CmdLine_HasArg("/nomovies") || CmdLine_HasArg("/demo"))
        return 1;
    sMoviePlayback *playback = new sMoviePlayback;
    if (playback->movie.Open(name.name) && gpRenderer->BeginMovie(playback->movie.Width(), playback->movie.Height())) {
        playback->Play(canSkip);
        gpRenderer->EndMovie();
    }
    delete playback;
    return 1;
}
