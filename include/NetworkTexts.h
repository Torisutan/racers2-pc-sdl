// NetworkTexts.h -- what the texts of the game have no words for, in its nine languages
#ifndef LR2_NETWORKTEXTS_H
#define LR2_NETWORKTEXTS_H

#include "NetSession.h"

// Why a game could not be joined, in the language of the game, or nullptr if there is no more to say than that it did not work.
const char16_t *GetNetworkText(eNetEnd why);

enum eNetworkNotice { NETWORK_NOTICE_NO_SERVER, NETWORK_NOTICE_SERVER_SILENT };
const char16_t *GetNetworkNotice(eNetworkNotice notice);

#endif // LR2_NETWORKTEXTS_H
