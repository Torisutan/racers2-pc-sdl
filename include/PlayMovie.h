#ifndef LR2_PLAYMOVIE_H
#define LR2_PLAYMOVIE_H

// cVideoInterface, shared by PlayMovie.cpp (owner) and GameControl.cpp (PlayBootVideos). Header file name [inferred] from
// the compiland (LR2.MAP: PS2 Play Movie.c).
#include "FileName.h"   // sFileName -- PlayVideo takes one by const reference (from the mangling)

// **MODELLING CHOICE, STATED PLAINLY.** On PS2 the static object is a *derived* cPS2VideoInterface.
// The PC build certainly has its own derived type, but LR2.MAP never names it, and guessing a
// plausible-looking counterpart would be exactly the invention the naming rule forbids. Because the
// vptr is a masked reloc and the ctor inlines to a single vptr store either way, a one-class spelling
// produces byte-identical code to a base+derived spelling. So cVideoInterface is modelled as the
// concrete type here. **THIS CLAIMS NOTHING ABOUT THE REAL HIERARCHY** -- if the PC derived name ever
// turns up in the oracle, splitting this into base + derived is a comment-level change.
class cVideoInterface {
public:
    // Declared-only: none of the three is called from PlayMovie.cpp, and a declared-only callee is enough
    // to match its caller (33c and many since). Their addresses are in the block comment of PlayMovie.cpp.
    virtual void PlayVideo(const sFileName &name, int notFirst);
    virtual void StopVideo();
    virtual int  IsVideoPlaying() const;
    virtual ~cVideoInterface() = default;

    // [inferred] An empty constructor: VC6 registers an atexit stub for a function-local static whose class has a
    // constructor. With no destructor the stub is a bare ret, as at 0x0049a3d0; a destructor would store the vtable there.
    cVideoInterface() {}

    static cVideoInterface *GetVideoPlayer();   // 0x0049a390
};

#endif // LR2_PLAYMOVIE_H
