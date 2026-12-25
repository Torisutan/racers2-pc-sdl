# Contributing

`main` always builds and passes the tests. Nobody but the owner pushes to it; GitHub refuses it.

1. Create a branch for the one feature or fix: `feature/short-name` or `fix/short-name`. Without write access, fork the repository and
   create the branch there.
2. Finish the work on that branch. Unfinished work stays there; a draft pull request is fine if you want comments early.
3. When it is finished and tested, open a pull request (merge request) into `main` and fill in the template.
4. It needs an approving review before it is merged.

The [license](LICENSE) allows you to modify the code for this and says what you allow the project to do with your contribution.

## Rules for the code

- **No game data, no executables, no Microsoft SDK files** in the repository.
- **Portable:** Linux and 64-bit are the first milestone; macOS, aarch64, Wii (big-endian, no shaders) and PSP come last, but nothing
  may stand in their way. No new assembly, no pointers stored in ints, no structures read raw from files. Windows, SDL and graphics
  APIs belong behind the port's own small headers, not in game code.
- **Same results:** collision, physics and everything else that decides a race give the original's results bit for bit. That includes
  the order of additions.
- **Every difference from the retail game** gets a line in [docs/DIVERGENCES.md](docs/DIVERGENCES.md) in the same pull request. Bugs of the original
  go into [docs/BUGS.md](docs/BUGS.md), problems of the decompilation into [docs/DECOMP_BUGS.md](docs/DECOMP_BUGS.md).
- Source files keep the line endings they have.

The tests are described in the [README](README.md#tests).
