// ================================================================================================
// Play Movie -- the PC video-playback interface.
//
// **THE ORACLE ATTESTS THE CLASS AND ITS METHODS, BUT ONLY THROUGH THE PS2 FILE.** LR2.MAP 704-710
// lists, under "PS2 Play Movie.c":
//
//     GetVideoPlayer__15cVideoInterfaceFv          -> cVideoInterface::GetVideoPlayer()   [static]
//     VideoInterface$1644 (object,local)           -> the function-local static object
//     init$1645 (object,local)                     -> its guard
//     __vt__18cPS2VideoInterface (object,global)   -> the PS2 concrete class's vtable
//     PlayVideo__18cPS2VideoInterfaceFRC9sFileNamei
//     StopVideo__18cPS2VideoInterfaceFv
//     IsVideoPlaying__18cPS2VideoInterfaceCFv
//
// Everything the map lists *below* that block is PS2 hardware -- sceGs*, fmvLib, GSStream -- so the
// PS2 file is platform-specific and the PC has its own counterpart. **THE PC FILE'S NAME AND THE PC
// CONCRETE CLASS'S NAME ARE BOTH UNATTESTED**, so neither is invented here (33y/34n): the file is
// named after the PS2 one minus the platform prefix, and the concrete type is modelled as
// cVideoInterface itself. See "modelling choice" below -- the codegen is identical either way.
//
// **THE VTABLE WAS READ FROM .rdata AND ITS SLOTS RESOLVED BY ADDRESS AGAINST status.json (33q).**
// The vptr stored by GetVideoPlayer is 0x0053496c, and that vtable is exactly THREE slots wide
// (float constants -- PI, 3.6f -- sit immediately on both sides of it):
//
//     slot 0  0x0049a3e0   the real body, in THIS .obj, immediately after the atexit thunk
//     slot 1  0x00479030   the image-wide 1-byte empty stub, ICF-folded across cMenuItem::ShutDown,
//                          cObject::DontUnlinkMe and assorted element dtors -- returns nothing
//     slot 2  0x00473140   a 3-byte `xor eax,eax / ret`, ICF-folded with DirectInput's curve builder
//                          -- returns 0
//
// Three slots, three attested methods. **SLOT 0 IS PINNED BY EVIDENCE:** src/gamecontrol/GameControl.cpp
// (cGameManager::PlayBootVideos, byte-matched) calls `[vtable+0]` with (const sFileName&, int), which
// is PlayVideo's mangled signature exactly. **SLOTS 1 AND 2 ARE INFERRED, NOT PROVEN:** only one of the
// two stubs returns a value, and of the two remaining methods only IsVideoPlaying has a return type,
// so IsVideoPlaying is slot 2 and StopVideo is slot 1. The inference is sound but it is an inference.
// That both are stubs on PC fits a synchronous player -- PlayVideo blocks until the movie ends, so
// there is never anything to stop and never a moment when it reports itself playing.
// ================================================================================================

#include "FileName.h"   // sFileName -- PlayVideo takes one by const reference (from the mangling)
#include "PlayMovie.h"
#include "MathsConstants.h"

// cVideoInterface::GetVideoPlayer()  (OG 0x0049a390, 0x33 bytes; PS2 GetVideoPlayer__15cVideoInterfaceFv)
//
// A textbook VC6 Meyers singleton, and the shape is a reusable tell: **a guard bit + a single vptr
// store + an atexit registration whose thunk is a bare `ret` + `mov eax,<object>` is a function-local
// static of a class with virtuals and an empty dtor.** The guard idiom (`mov al,1` / `test al,cl` /
// `mov dl,cl` / `or dl,al`) is VC6's own; it is not written in the source.
//
// The local is named after the oracle's `VideoInterface$1644`, whose `$NNNN` suffix is the PS2
// compiler's disambiguator for a function-local static -- so the source spelling is `VideoInterface`.
cVideoInterface *cVideoInterface::GetVideoPlayer()
{
    static cVideoInterface VideoInterface;
    return &VideoInterface;
}

// cVideoInterface::StopVideo()  (PC 0x00479030, folded; PS2 0x00365f60, 8 bytes)
void cVideoInterface::StopVideo()
{
}

// cVideoInterface::IsVideoPlaying() const  (PC 0x00473140, folded; PS2 0x00365cd0, 8 bytes) -- PlayVideo returns when the
// video is over.
int cVideoInterface::IsVideoPlaying() const
{
    return 0;
}

// ================================================================================================
// PlayVideo scaffolding. **THREE OF THE FIVE CALLEES WERE ALREADY IN THE TREE** -- grepping every
// absolute address before declaring anything is what made this a one-tick write.
#include "MemorySystem.h"   // cMemorySystem::GetMemorySys() 0x004a3ed0 + ReadAllMemory() 0x004a4530
#include "Renderer.h"       // the cRenderer spine and the attested singleton gpRenderer @0x00549dfc

#include "PS2Renderer.h" // gMDRenderer and the concrete PC texture-stage setup

#include "MovieTextureRenderer.h"   // PlayMovieFile 0x00499500

// cVideoInterface::PlayVideo(const sFileName &, int)  (OG 0x0049a3e0, 0x87 bytes; vtable 0x0053496c
// slot 0; PS2 PlayVideo__18cPS2VideoInterfaceFRC9sFileNamei)
//
// **`ret 8` INDEPENDENTLY CONFIRMS 35r's SLOT-0 PIN:** eight bytes of stack arguments with `this` in
// ecx is exactly (const sFileName&, int) under __thiscall, which is what the mangling says and what
// GameControl.cpp's byte-matched PlayBootVideos passes to `[vtable+0]`. Two independent lines of
// evidence, agreeing.
//
// **THE BODY NEVER TOUCHES `this`** -- it is a __thiscall that ignores its own object (35n). Everything
// it works on is a global.
//
// Shape: an identical four-iteration renderer cycle brackets the call on both sides, with a memory
// -system check and a flag at +0x20 in between. The flag is raised for exactly the duration of the
// movie, which reads like "the player is about to do something the memory system should not police",
// but that reading is not attested and is not in the names.
//
// **gpRenderer IS RE-READ FROM MEMORY AT EVERY ONE OF THE FOUR CALL SITES**, twice per loop iteration.
// Hoisting it into a local would be the natural C and would cost the match -- read where the OG
// re-reads (34e/34p/34u and on).
void cVideoInterface::PlayVideo(const sFileName &name, int notFirst)
{
    int i;

    for (i = 4; i != 0; i--) {
        gpRenderer->EraseBackSurface(7);
        gpRenderer->DisplayBackSurface();
    }

    gMDRenderer.PrepareMovieTexture(-1);

    cMemorySystem::GetMemorySys()->ReadAllMemory();
    cMemorySystem::GetMemorySys()->engineShutdown = 1;
    PlayMovieFile(name, notFirst);
    cMemorySystem::GetMemorySys()->engineShutdown = 0;

    for (i = 4; i != 0; i--) {
        gpRenderer->EraseBackSurface(7);
        gpRenderer->DisplayBackSurface();
    }
}
