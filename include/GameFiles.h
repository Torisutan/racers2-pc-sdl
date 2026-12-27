// GameFiles.h -- are the data of the game where it looks for them? Port only: the original crashes without them.
#ifndef LR2_GAMEFILES_H
#define LR2_GAMEFILES_H

// Makes the folder of the program the current one if it has the game's files and the current one has none of them. A double click on Linux mostly starts
// a program in the home folder.
void LookForGameFiles();

// 0 = a file is missing or not complete, with the reason in SetStartError. Looks in the current folder, as the game does.
int CheckGameFiles();

#endif // LR2_GAMEFILES_H
