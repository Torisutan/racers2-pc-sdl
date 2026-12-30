// NetworkTexts.cpp -- include/NetworkTexts.h
#include "NetworkTexts.h"
#include "GameData.h"
#include <iterator>

struct sNetworkTexts {
    const char16_t *otherVersion, *otherData, *noServer, *serverSilent;
};
static const sNetworkTexts Texts[] = {      // in the order of the languages, as in LocalisationFileExtensions
    { u"V\u00e6rten har en anden version af spillet", u"V\u00e6rten har andre spildata",
      u"Spil over internettet kr\u00e6ver en server. Skriv dens adresse i settings.ini ved \"Server\"",
      u"Serveren til internetspil svarer ikke. Dens adresse st\u00e5r i settings.ini" }, // Danish
    { u"De host heeft een andere versie van het spel", u"De host heeft andere spelgegevens",
      u"Internetspellen hebben een server nodig. Zet het adres in settings.ini bij \"Server\"",
      u"De server voor internetspellen antwoordt niet. Het adres staat in settings.ini" }, // Dutch
    { u"The host has a different version of the game", u"The host has different game data",
      u"Internet games need a server. Enter its address in settings.ini at \"Server\"",
      u"The server for internet games does not answer. Its address is in settings.ini" }, // British
    { u"The host has a different version of the game", u"The host has different game data",
      u"Internet games need a server. Enter its address in settings.ini at \"Server\"",
      u"The server for internet games does not answer. Its address is in settings.ini" }, // American
    { u"L'h\u00f4te a une autre version du jeu", u"L'h\u00f4te a d'autres donn\u00e9es de jeu",
      u"Le jeu par Internet exige un serveur. Inscrivez son adresse dans settings.ini, \u00e0 \"Server\"",
      u"Le serveur des parties par Internet ne r\u00e9pond pas. Son adresse est dans settings.ini" }, // French
    { u"Der Host hat eine andere Version des Spiels", u"Der Host hat andere Spieldaten",
      u"Internetspiele brauchen einen Server. Trage seine Adresse in settings.ini bei \"Server\" ein",
      u"Der Server f\u00fcr Internetspiele antwortet nicht. Seine Adresse steht in settings.ini" }, // German
    { u"L'host ha un'altra versione del gioco", u"L'host ha altri dati di gioco",
      u"Per giocare su Internet serve un server. Scrivi il suo indirizzo in settings.ini, a \"Server\"",
      u"Il server per il gioco su Internet non risponde. Il suo indirizzo \u00e8 in settings.ini" }, // Italian
    { u"El anfitri\u00f3n tiene otra versi\u00f3n del juego", u"El anfitri\u00f3n tiene otros datos de juego",
      u"Para jugar por Internet hace falta un servidor. Pon su direcci\u00f3n en settings.ini, en \"Server\"",
      u"El servidor para jugar por Internet no responde. Su direcci\u00f3n est\u00e1 en settings.ini" }, // Spanish
    { u"V\u00e4rden har en annan version av spelet", u"V\u00e4rden har andra speldata",
      u"Spel \u00f6ver internet kr\u00e4ver en server. Skriv dess adress i settings.ini vid \"Server\"",
      u"Servern f\u00f6r internetspel svarar inte. Dess adress st\u00e5r i settings.ini" }, // Swedish
};

static const sNetworkTexts &GetTexts()
{
    const int language = gpGameData->m_language;
    return Texts[language >= 0 && language < (int)std::size(Texts) ? language : 2];
}

const char16_t *GetNetworkText(eNetEnd why)
{
    const sNetworkTexts &texts = GetTexts();
    return why == NET_END_OTHER_VERSION ? texts.otherVersion : why == NET_END_OTHER_DATA ? texts.otherData : nullptr;
}

const char16_t *GetNetworkNotice(eNetworkNotice notice)
{
    return notice == NETWORK_NOTICE_NO_SERVER ? GetTexts().noServer : GetTexts().serverSilent;
}
