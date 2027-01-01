// PortOptionTexts.h -- the words of the pages behind "Port", in the nine languages of the game
#ifndef LR2_PORTOPTIONTEXTS_H
#define LR2_PORTOPTIONTEXTS_H

#include "PortOptions.h"
#include <string>

enum ePortPage { PORT_PAGE_PICTURE, PORT_PAGE_SCREEN, PORT_PAGE_GAME, PORT_PAGES };

const char16_t *GetPortTitle();
const char16_t *GetPlayersText(bool several);     // the two kinds of game in the main menu
const char16_t *GetPortPageTitle(ePortPage page);
const char16_t *GetPortStartNote();             // what the star behind a line means
std::u16string GetPortOptionText(ePortOption option, int value);        // such as "Quality: high"

#endif // LR2_PORTOPTIONTEXTS_H
