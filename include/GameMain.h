#ifndef LR2_GAMEMAIN_H
#define LR2_GAMEMAIN_H

#define APPLICATION_ID "Saracen II"       // the original's window class and mutex

int GameMain(int argc, char **argv);      // 0x004c3040, called by the platform's main
extern int gExitRequested;                // in the original at 0x0067a500: the main loop ends the game

#endif // LR2_GAMEMAIN_H
