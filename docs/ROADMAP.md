# Roadmap

| Step | State |
|---|---|
| 1. Build with a current compiler, 32-bit Windows | done |
| 2. First run | done: demo races run |
| 3. Tests against the original, state hash of whole races | done |
| 4. Platform layer: window, main loop, time, threads, files, settings behind own headers, SDL3 as the first implementation | done |
| 5. First milestone: 64-bit and Linux, first the game logic and the tests without a picture | next |
| 6. Input | |
| 7. Sound and video | |
| 8. OpenGL 3.3 renderer, shaders that also run on OpenGL ES 3 | |
| 9. Better picture: widescreen, high frame rates | |
| 10. Multiplayer: over the local network and the internet, through Steam as well if possible (see below) | |
| 11. More bug fixes and options | |
| 12. Vulkan | |
| 13. Other systems: macOS, aarch64, Wii, PSP | last |

## Multiplayer (step 10)

- DirectPlay is replaced by own network code behind a header of its own, like the rest of the platform layer.
- Local network: games are found by themselves, and joining by address works too.
- Internet: joining has to work without setting up the router. How players find each other and connect (a small server, a relay) is still open.
- Steam, if possible: invitations, lobbies and Valve's relay as a second way to connect, never needed for playing. To be settled first: the
  Steamworks SDK is not free software and needs an app ID; it must fit the licence of this project and stay out of the repository. It
  does not exist for all the systems of step 13.
- As in retail only the inputs are sent, so every build has to calculate the same bit for bit. Players on different systems can then
  race each other; the state hash finds a game that has drifted apart.
