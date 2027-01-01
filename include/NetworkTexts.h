// NetworkTexts.h -- what the texts of the game have no words for, in its nine languages
#ifndef LR2_NETWORKTEXTS_H
#define LR2_NETWORKTEXTS_H

#include "NetSession.h"
#include "NetworkControl.h"
#include <string>

// Why a game could not be joined, in the language of the game, or nullptr if there is no more to say than that it did not work.
const char16_t *GetNetworkText(eNetEnd why);

enum eNetworkNotice { NETWORK_NOTICE_NO_SERVER, NETWORK_NOTICE_SERVER_SILENT, NETWORK_NOTICE_HELD };
const char16_t *GetNetworkNotice(eNetworkNotice notice);

const char16_t *GetRaceMenuTitle();         // of the menu during a race, which is not paused
const char16_t *GetRaceOptionsTitle();
const char16_t *GetRefreshText();           // below the list of games
const char16_t *GetTrackText();             // in the lobby, as the next ones
enum eGarageText { GARAGE_TITLE, GARAGE_BUILD_RACER, GARAGE_BUILD_CAR };
const char16_t *GetGarageText(eGarageText text);
std::u16string GetRaceOptionText(eRaceOption option, int value, bool isShort = false);     // such as "Laps: 3"; short for the small panel in the lobby

#endif // LR2_NETWORKTEXTS_H
