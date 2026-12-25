# Bugs of the original game

The code of these is byte-identical in the decomp, so the retail exe has them too.

## Fixed

- **The game hangs when a music file cannot be opened.** `cStreamingMusic` sets its "worker is busy" state in the
  constructor and only clears it when the file has opened. The next change of track then waits for ever in
  `ReleasePlaybackBuffer` (0x004f1bc0). It now waits only if there is a buffer. Music and commentary files are also opened
  for shared reading.

## Open

- **A crash while the dinosaur world loads, seen once** (`/demo 2`, about 8 s after the start, with a second copy running): access
  violation in a string function of the C library, caller unknown. It may be the port's, the decomp's or the original's.
  The game now writes `crash.txt` with the call stack.
- **A window that is not in front draws nothing.** `cPS2Renderer::BeginRendering` (0x004dd130) checks for the foreground
  window; the race goes on. To be solved with the OpenGL renderer.
- **All copies of the game share one named mutex** for the input (`ATDControlInterfacePollMutex`). To be solved with the
  SDL input.
