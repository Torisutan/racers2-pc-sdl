#ifndef LR2_KEYSCRIPT_H
#define LR2_KEYSCRIPT_H

// Key presses from a file ("/keys FILE"), for a race that a test drives. They go through SDL like those of a real keyboard. Each belongs
// to a physics step and not to a time, and the controls are read once for each input frame, so two runs drive the same race.

int  KeyScript_Active();                    // 0 without "/keys"
void KeyScript_Step(unsigned int step);     // before the step: sends its keys, if a race runs

#endif // LR2_KEYSCRIPT_H
