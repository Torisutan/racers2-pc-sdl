# Two new renderers: how the work goes on

For whoever continues, person or program. Four files, read in this order, are all that is needed:

1. this one: rules, order, what a round is
2. [RASTER.md](RASTER.md): a modern renderer with rasterisation, `/renderer modern`
3. [PATHTRACING.md](PATHTRACING.md): a renderer that only follows rays, `/renderer pathtracing`
4. [METAL.md](METAL.md): the renderers for macOS

## A round

1. **Look.** `git status`, open pull requests of our own, "Now" below. Unfinished work comes first.
2. **Choose** the step in "Now", else the first open box in "Order". If it does not fit into one round, split it into boxes first.
3. **Do it**, on a branch of its own.
4. **Check** ("When a step is done"). If something fails: repair it or take it back, never weaken the check.
5. **Write down and trim** (next section), in the same pull request.
6. **Merge** when GitHub's builds are green. Release when a milestone is reached.

The same step failed three rounds in a row: write down what was tried, put it under "Later" and go on.

## These files keep themselves short

They say what the next round needs, not what happened; that is in git.

- A done step becomes one line under "Done" with its pull request. What it taught goes to "Known" only if somebody would otherwise do it wrong again.
- A decision that turned out wrong is replaced, not commented.
- Limits: this file 120 lines, the others 180 each. Over that, cut the oldest of "Done" and "Known" first.
- Numbers of speed and quality have one table in each file with the newest value and the one before.
- Every tenth round, or when a step begins that relies on it: look up the lines in "Sources" older than three months again, and change the plan if there is something better. Each has
  the date when it was read.

## Rules

- **The race stays the same bit for bit.** A renderer reads the game and never changes it. Every step compares the state hash with `/renderer none`.
- **As fast as possible.** Every step measures the time of a picture before and after, average and longest. The old renderers do not get slower, and an effect that costs much is
  made cheaper or becomes an option for fast cards. It is not left out for that.
- **Always look for more speed** (the owner, 2027-01-01). Whoever touches a part also looks for what makes it faster, in the old renderers, the race and the network code as well, and does it if a measurement
  shows that it helps. What does not fit into the round becomes a box in the plan, with its measured cost.
- **Network games stay stable.** The picture never holds up the race or the network, however long it takes.
- **The old renderers stay** as they are: OpenGL and Vulkan show the look of 2001 and run on small computers. Their pictures do not change through this work, except with a switch the owner asked for (`/bumps`).
- Neither new renderer becomes the default, and nothing new appears in the game's menus, without the owner's decision. They are chosen with `/renderer`.
- **Licences.** The repository is public. Code from outside only under MIT, BSD, Apache 2 or the like, noted in `third_party/LICENSES.txt`. NVIDIA's RTX SDKs (NRD, RTXDI, RTXPT, DLSS) are
  out: their licence forbids use that puts them under an open source licence (section 4e). Papers may be implemented, their sample code not copied unless its licence allows it.
- No game data, and no pictures made from it except those the owner asked for in the README. New textures, materials or trained weights must be our own work.
- New code follows the rest: strict compilers without silenced warnings, no type punning, `include/Platform*.h` for the system, comments that say why.
- A card that lacks something gets the next simpler way or a clear message, never a crash.

## When a step is done

- Builds with GCC, Clang and MSVC, 32 and 64 bit, with the strict settings
- Same race as "none" on all five tracks; `/checkvulkan` without a message; memory stable over ten races
- Pictures looked at by eye, not only compared: five worlds, split screen, menus, a bonus round
- A network race between a computer with this renderer and one with another: same state, no lost connection, also with an artificially slow picture
- Time per picture entered in the table, on the fast card and, for `modern`, on the slowest supported one
- A fault found is first repeated by a test
- The full check of all systems before each merge that touches shared code; for new files alone, the builds and the checks above

## Order

| | Milestone | Steps | Then |
|---|---|---|---|
| 1 | One scene for both | RASTER A | |
| 2 | Modern renderer, better than 2001 in every world | RASTER B, C | release |
| 3 | Reference path tracer: slow and right | PATHTRACING A, B | |
| 4 | Modern renderer complete, measured against the reference | RASTER D, E | release |
| 5 | Path tracing in real time | PATHTRACING C, D | release |
| 6 | Metal for macOS, classic, then modern; the owner wants it before 5 | METAL | release |
| 7 | The newest, where measurements say it helps | RASTER F, PATHTRACING E | release |

A release is a pre-release with a tag `vX.Y.Z-beta.N`. Before it is published, its own files race on Windows x64 and x86, Linux x64 and arm64 with the expected hash, and
`docs/RELEASE_NOTES.md` says what is new and what is not tested. A fault in a published release gets a new one; files are never exchanged.

## Now

- PATHTRACING C1c, then the rest of C, and D (METAL is done but for B4, which needs somebody with a newer Mac)

## Waiting for the owner

- Whether `/bumps` becomes the default in the OpenGL and Vulkan renderers, or gets a menu entry. It is off, so that they look as in 2001
- Later: which renderer starts by default on a fast graphics card, and whether the menu gets an entry for it
- Listing the game on the site of RecompLauncher; then the badge in the README needs the address of its page
- Looking at `/renderer modern /hdr` on a screen with HDR switched on: whether snow, lamps and the sun are too bright or too dark. Then whether it is on by itself there
- Trying it on a card of NVIDIA's RTX series or Intel Arc: there is none here

## Later

(nothing)
