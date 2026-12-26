#ifndef LR2_NETWORKPLAY_H
#define LR2_NETWORKPLAY_H

// For tests: a network game that needs nobody (docs/NETWORK.md, "Trying it without the menu"). It opens or joins a game, drives, and chooses what
// comes after the race. All of it goes through the functions of the lobby and through keys, like a player.

int  NetworkPlay_Active();      // 0 without these options
void NetworkPlay_Step();        // before each physics step, also in the menus

#endif // LR2_NETWORKPLAY_H
