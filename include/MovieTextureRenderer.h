#ifndef LR2_MOVIETEXTURERENDERER_H
#define LR2_MOVIETEXTURERENDERER_H

// MovieTextureRenderer.h -- functions of this compiland. Names [inferred].
#include "FileName.h"

// Port: the buttons of the controllers that end a movie: yes (0) and Start (8), as SDL numbers them in Input.cpp.
class cMovieButtons {
public:
    cMovieButtons() : m_down(true) {}
    bool Pressed();         // since the last call. What is held down at the first call has to be released first

private:
    bool m_down;
};

// Port: Enter and the space bar count only at the start. A movie of the story begins with Enter, and a key held down repeats.
enum eMovieSkip { CANNOT_SKIP, SKIP_WITH_ESCAPE, SKIP_WITH_MORE_KEYS };

int PlayMovieFile(const sFileName &name, int canSkip);   // 0x00499500

#endif // LR2_MOVIETEXTURERENDERER_H
