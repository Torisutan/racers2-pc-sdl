// PortOptions.h -- what the port adds and the player can choose in the menu under "Port". Not in the original.
//
// Each option is a number in settings.ini. A switch of the command line comes before it, without being written there.
#ifndef LR2_PORTOPTIONS_H
#define LR2_PORTOPTIONS_H

enum ePortOption {
    OPTION_RENDERER,            // ePortRenderer
    OPTION_QUALITY,             // of the modern renderer: 0 = as fits the graphics card, 1 low to 4 highest
    OPTION_UPSCALING,           // 0 = every pixel, 1 quality, 2 balanced, 3 performance
    OPTION_FSR,
    OPTION_HDR,
    OPTION_MOTION_BLUR,
    OPTION_DEPTH_OF_FIELD,
    OPTION_RAY_REFLECTIONS,
    OPTION_SURFACE_DEPTH,       // eByQuality
    OPTION_TRACES,              // of wheels in the ground, and splashes. eByQuality
    OPTION_FULL_SCREEN,
    OPTION_VSYNC,
    OPTION_FRAME_RATE,          // pictures per second at most, 0 = no limit
    OPTION_LESS_LAG,            // pictures ahead of the last step: PictureAhead.h
    OPTION_RESTORED,
    OPTION_SMART_BOSSES,
    OPTION_UNLOCK_MULTIPLAYER,
    OPTION_CAR_BRICKS,
    OPTION_SKIP_INTRO,          // the three movies at the start
    PORT_OPTIONS
};

enum ePortRenderer { PORT_RENDERER_AUTOMATIC, PORT_RENDERER_MODERN, PORT_RENDERER_VULKAN, PORT_RENDERER_OPENGL, PORT_RENDERER_METAL };

enum eByQuality { BY_QUALITY_AUTOMATIC, BY_QUALITY_ON, BY_QUALITY_OFF };        // automatic: from the quality "high" on

int  PortOption_Get(ePortOption option);        // what counts now
int  PortOption_GetChosen(ePortOption option);  // what the menu shows. Not the same for those that wait for the next start
void PortOption_GetRange(ePortOption option, int &least, int &most);
bool PortOption_WaitsForStart(ePortOption option);
bool PortOption_IsOpen(ePortOption option);     // can it be changed, with this renderer and this graphics card?
void PortOption_Change(ePortOption option, int step);   // 1 or -1; goes into settings.ini
void PortOptions_Use();                         // the page is left: the renderer takes what has changed

#endif // LR2_PORTOPTIONS_H
