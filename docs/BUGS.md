# Bugs of the original game

The code of these is byte-identical in the decomp, so the retail exe has them too.

## Fixed

- **The game hangs when a music file cannot be opened.** `cStreamingMusic` sets its "worker is busy" state in the
  constructor and only clears it when the file has opened. The next change of track then waits for ever in
  `ReleasePlaybackBuffer` (0x004f1bc0). It now waits only if there is a buffer. Music and commentary files are also opened
  for shared reading.

- **A skeleton gets a random orientation** when its forward direction is the same as its up direction:
  `cWalkerSkeleton::MoveWalkerSkeleton` (0x004525b0) then uses a quaternion that was never set. It now keeps its orientation.
- **A ray against a collision tree uses an unset size** in the axis that is not split (`ScAABBtreeRayIntersection.cpp`). Now it is
  the size of the whole box.
- **A window that is not in front draws nothing**, although the race goes on: `cPS2Renderer::BeginRendering` (0x004dd130) checks
  for the foreground window. Now only in full screen.
- **All copies of the game share one lock for the input**, the named mutex `ATDControlInterfacePollMutex` (0x004b94c0), so a
  second copy (`/multi`) holds up the first. Each copy now has its own.
- **If DirectSound refuses the window or the format, the device is released twice** and the game crashes: `Initialise` of all three
  outputs (0x004f0550, 0x004f0b10, 0x004ef9d0) releases it and keeps the pointer, then the destructor releases it again. Now only
  the destructor does.

## Open

- **A crash while the dinosaur world loads, seen once** (`/demo 2`, about 8 s after the start, with a second copy running): access
  violation in a string function of the C library, caller unknown. It may be the port's, the decomp's or the original's.
  The game now writes `crash.txt` with the call stack.
- **The player for race commentary cannot read its file**: nothing sets the buffer its reads go to (`gAsyncReads` 0x006e4810). Nothing
  starts it either (`cPS2SoundInterface::StreamingSFXInit` 0x004ee700), so it is not noticed.
