// NetworkTexts.cpp -- include/NetworkTexts.h
#include "NetworkTexts.h"
#include "GameData.h"
#include <iterator>

struct sNetworkTexts {
    const char16_t *otherVersion, *otherData, *noServer, *serverSilent, *held;
};
static const sNetworkTexts Texts[] = {      // in the order of the languages, as in LocalisationFileExtensions
    { u"V\u00e6rten har en anden version af spillet", u"V\u00e6rten har andre spildata",
      u"Spil over internettet kr\u00e6ver en server. Skriv dens adresse i settings.ini ved \"Server\"",
      u"Serveren til internetspil svarer ikke. Dens adresse st\u00e5r i settings.ini",
      u"Ingen forbindelse. Computeren k\u00f8rer din bil s\u00e5 l\u00e6nge" }, // Danish
    { u"De host heeft een andere versie van het spel", u"De host heeft andere spelgegevens",
      u"Internetspellen hebben een server nodig. Zet het adres in settings.ini bij \"Server\"",
      u"De server voor internetspellen antwoordt niet. Het adres staat in settings.ini",
      u"Geen verbinding. De computer bestuurt zolang je auto" }, // Dutch
    { u"The host has a different version of the game", u"The host has different game data",
      u"Internet games need a server. Enter its address in settings.ini at \"Server\"",
      u"The server for internet games does not answer. Its address is in settings.ini",
      u"No connection. The computer drives your car for now" }, // British
    { u"The host has a different version of the game", u"The host has different game data",
      u"Internet games need a server. Enter its address in settings.ini at \"Server\"",
      u"The server for internet games does not answer. Its address is in settings.ini",
      u"No connection. The computer drives your car for now" }, // American
    { u"L'h\u00f4te a une autre version du jeu", u"L'h\u00f4te a d'autres donn\u00e9es de jeu",
      u"Le jeu par Internet exige un serveur. Inscrivez son adresse dans settings.ini, \u00e0 \"Server\"",
      u"Le serveur des parties par Internet ne r\u00e9pond pas. Son adresse est dans settings.ini",
      u"Connexion interrompue. L'ordinateur conduit ta voiture en attendant" }, // French
    { u"Der Host hat eine andere Version des Spiels", u"Der Host hat andere Spieldaten",
      u"Internetspiele brauchen einen Server. Trage seine Adresse in settings.ini bei \"Server\" ein",
      u"Der Server f\u00fcr Internetspiele antwortet nicht. Seine Adresse steht in settings.ini",
      u"Keine Verbindung. Der Computer f\u00e4hrt solange dein Auto" }, // German
    { u"L'host ha un'altra versione del gioco", u"L'host ha altri dati di gioco",
      u"Per giocare su Internet serve un server. Scrivi il suo indirizzo in settings.ini, a \"Server\"",
      u"Il server per il gioco su Internet non risponde. Il suo indirizzo \u00e8 in settings.ini",
      u"Connessione interrotta. Per ora il computer guida la tua auto" }, // Italian
    { u"El anfitri\u00f3n tiene otra versi\u00f3n del juego", u"El anfitri\u00f3n tiene otros datos de juego",
      u"Para jugar por Internet hace falta un servidor. Pon su direcci\u00f3n en settings.ini, en \"Server\"",
      u"El servidor para jugar por Internet no responde. Su direcci\u00f3n est\u00e1 en settings.ini",
      u"Sin conexi\u00f3n. Mientras tanto, el ordenador conduce tu coche" }, // Spanish
    { u"V\u00e4rden har en annan version av spelet", u"V\u00e4rden har andra speldata",
      u"Spel \u00f6ver internet kr\u00e4ver en server. Skriv dess adress i settings.ini vid \"Server\"",
      u"Servern f\u00f6r internetspel svarar inte. Dess adress st\u00e5r i settings.ini",
      u"Ingen anslutning. Datorn k\u00f6r din bil s\u00e5 l\u00e4nge" }, // Swedish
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
    return notice == NETWORK_NOTICE_NO_SERVER ? GetTexts().noServer : notice == NETWORK_NOTICE_HELD ? GetTexts().held : GetTexts().serverSilent;
}

struct sRaceOptionTexts {
    const char16_t *title, *options[RACE_OPTIONS], *strengths[NET_STRENGTHS], *on, *off;
};
static const sRaceOptionTexts OptionTexts[] = {     // in the same order
    { u"L\u00f8bsindstillinger", { u"Computerk\u00f8rere", u"Styrke", u"Indhentning", u"Omgange" }, { u"let", u"middel", u"sv\u00e6r" }, u"til", u"fra" }, // Danish
    { u"Race-opties", { u"Computerrijders", u"Sterkte", u"Inhaalhulp", u"Ronden" }, { u"makkelijk", u"gemiddeld", u"moeilijk" }, u"aan", u"uit" }, // Dutch
    { u"Race options", { u"Computer drivers", u"Strength", u"Catch-up", u"Laps" }, { u"easy", u"medium", u"hard" }, u"on", u"off" }, // British
    { u"Race options", { u"Computer drivers", u"Strength", u"Catch-up", u"Laps" }, { u"easy", u"medium", u"hard" }, u"on", u"off" }, // American
    { u"Options", { u"Pilotes ordinateur", u"Niveau", u"Rattrapage", u"Tours" }, { u"facile", u"moyen", u"difficile" }, u"oui", u"non" }, // French
    { u"Rennoptionen", { u"Computerfahrer", u"St\u00e4rke", u"Aufholhilfe", u"Runden" }, { u"leicht", u"mittel", u"schwer" }, u"an", u"aus" }, // German
    { u"Opzioni gara", { u"Piloti computer", u"Livello", u"Recupero", u"Giri" }, { u"facile", u"medio", u"difficile" }, u"s\u00ec", u"no" }, // Italian
    { u"Opciones", { u"Pilotos del ordenador", u"Nivel", u"Alcance", u"Vueltas" }, { u"f\u00e1cil", u"medio", u"dif\u00edcil" }, u"s\u00ed", u"no" }, // Spanish
    { u"Loppinst\u00e4llningar", { u"Datorf\u00f6rare", u"Styrka", u"Upph\u00e4mtning", u"Varv" }, { u"l\u00e4tt", u"medel", u"sv\u00e5r" }, u"p\u00e5", u"av" }, // Swedish
};

static const sRaceOptionTexts &GetOptionTexts()
{
    const int language = gpGameData->m_language;
    return OptionTexts[language >= 0 && language < (int)std::size(OptionTexts) ? language : 2];
}

const char16_t *GetRaceOptionsTitle()
{
    return GetOptionTexts().title;
}

std::u16string GetRaceOptionText(eRaceOption option, int value, bool isShort)
{
    const sRaceOptionTexts &texts = GetOptionTexts();
    std::u16string text = option == RACE_OPTION_COMPUTERS && isShort ? u"CPU" : texts.options[option];
    text += u": ";
    if (option == RACE_OPTION_STRENGTH)
        return text + texts.strengths[value];
    if (option == RACE_OPTION_CATCH_UP)
        return text + (value ? texts.on : texts.off);
    for (const char digit : std::to_string(value))
        text += (char16_t)digit;
    return text;
}

const char16_t *GetRefreshText()
{
    static const char16_t *const Words[] = { u"Opdater", u"Vernieuwen", u"Refresh", u"Refresh", u"Actualiser", u"Aktualisieren", u"Aggiorna", u"Actualizar", u"Uppdatera" };     // in the same order
    const int language = gpGameData->m_language;
    return Words[language >= 0 && language < (int)std::size(Words) ? language : 2];
}

const char16_t *GetTrackText()
{
    static const char16_t *const Words[] = { u"Bane", u"Circuit", u"Track", u"Track", u"Circuit", u"Strecke", u"Pista", u"Circuito", u"Bana" };     // in the same order
    const int language = gpGameData->m_language;
    return Words[language >= 0 && language < (int)std::size(Words) ? language : 2];
}

const char16_t *GetGarageText(eGarageText text)
{
    static const char16_t *const Words[][3] = {     // in the same order
        { u"Garage", u"Byg k\u00f8rer", u"Byg bil" }, { u"Garage", u"Bouw coureur", u"Bouw auto" }, { u"Garage", u"Build racer", u"Build car" },
        { u"Garage", u"Build racer", u"Build car" }, { u"Garage", u"Cr\u00e9er pilote", u"Cr\u00e9er voiture" }, { u"Garage", u"Fahrer bauen", u"Auto bauen" },
        { u"Garage", u"Crea pilota", u"Crea auto" }, { u"Garaje", u"Crear piloto", u"Crear coche" }, { u"Garage", u"Bygg f\u00f6rare", u"Bygg bil" } };
    const int language = gpGameData->m_language;
    return Words[language >= 0 && language < (int)std::size(Words) ? language : 2][text];
}

const char16_t *GetRaceMenuTitle()
{
    static const char16_t *const Titles[] = { u"Menu", u"Menu", u"Menu", u"Menu", u"Menu", u"Men\u00fc", u"Menu", u"Men\u00fa", u"Meny" };     // in the same order
    const int language = gpGameData->m_language;
    return Titles[language >= 0 && language < (int)std::size(Titles) ? language : 2];
}
