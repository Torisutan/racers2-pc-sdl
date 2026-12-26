#ifndef LR2_KEYSCRIPT_H
#define LR2_KEYSCRIPT_H

// Key presses from a file, for a race ("/keys FILE") or the menus ("/menukeys FILE") that a test drives. They go through SDL
// like those of a real keyboard. Each belongs to a physics step and not to a time, and the controls are read once for each input frame,
// so two runs do the same.

int  KeyScript_Active();                    // 0 without these options
void KeyScript_Step(unsigned int step);     // before the step: sends its keys
void KeyScript_Picture();                   // before each picture: the keys of "/pausekeys FILE", in the menus during and after a race

#endif // LR2_KEYSCRIPT_H
