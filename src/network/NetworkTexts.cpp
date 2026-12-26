// NetworkTexts.cpp -- include/NetworkTexts.h
#include "NetworkTexts.h"
#include "GameData.h"
#include <iterator>

struct sNetworkTexts {
    const char16_t *otherVersion, *otherData;
};
static const sNetworkTexts Texts[] = {      // in the order of the languages, as in LocalisationFileExtensions
    { u"V\u00e6rten har en anden version af spillet", u"V\u00e6rten har andre spildata" }, // Danish
    { u"De host heeft een andere versie van het spel", u"De host heeft andere spelgegevens" }, // Dutch
    { u"The host has a different version of the game", u"The host has different game data" }, // British
    { u"The host has a different version of the game", u"The host has different game data" }, // American
    { u"L'h\u00f4te a une autre version du jeu", u"L'h\u00f4te a d'autres donn\u00e9es de jeu" }, // French
    { u"Der Host hat eine andere Version des Spiels", u"Der Host hat andere Spieldaten" }, // German
    { u"L'host ha un'altra versione del gioco", u"L'host ha altri dati di gioco" }, // Italian
    { u"El anfitri\u00f3n tiene otra versi\u00f3n del juego", u"El anfitri\u00f3n tiene otros datos de juego" }, // Spanish
    { u"V\u00e4rden har en annan version av spelet", u"V\u00e4rden har andra speldata" }, // Swedish
};

const char16_t *GetNetworkText(eNetEnd why)
{
    const int language = gpGameData->m_language;
    const sNetworkTexts &texts = Texts[language >= 0 && language < (int)std::size(Texts) ? language : 2];
    return why == NET_END_OTHER_VERSION ? texts.otherVersion : why == NET_END_OTHER_DATA ? texts.otherData : nullptr;
}
