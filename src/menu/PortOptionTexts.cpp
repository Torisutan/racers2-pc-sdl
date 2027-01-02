// PortOptionTexts.cpp -- include/PortOptionTexts.h
#include "PortOptionTexts.h"
#include "GameData.h"
#include <iterator>

enum eValueText { VALUE_AUTOMATIC, VALUE_LOW, VALUE_MIDDLE, VALUE_HIGH, VALUE_HIGHEST, VALUE_QUALITY, VALUE_BALANCED, VALUE_PERFORMANCE, VALUE_NO_LIMIT, VALUE_ON, VALUE_OFF, VALUES };

struct sPortTexts {
    const char16_t *pages[PORT_PAGES], *startNote, *options[PORT_OPTIONS], *values[VALUES];
};
static const sPortTexts Texts[] = {     // in the order of the languages, as in LocalisationFileExtensions
    { { u"Billede", u"Sk\u00e6rm", u"Spil" }, u"* fra n\u00e6ste start",
      { u"Grafikmotor", u"Kvalitet", u"Opskalering", u"FSR", u"HDR", u"Bev\u00e6gelsessl\u00f8ring", u"Dybdeskarphed", u"Ray tracing-spejling", u"Overfladedybde", u"Spor og spr\u00f8jt",
        u"Fuld sk\u00e6rm", u"Lodret synk", u"Billeder i sekundet", u"Mindre forsinkelse", u"Gendannet indhold", u"Kloge bosser", u"Alt \u00e5bent i multiplayer",
        u"Klodser pr. bil", u"Spring introen over" },
      { u"automatisk", u"lav", u"middel", u"h\u00f8j", u"h\u00f8jest", u"kvalitet", u"balanceret", u"ydelse", u"ingen gr\u00e6nse", u"til", u"fra" } }, // Danish
    { { u"Beeld", u"Scherm", u"Spel" }, u"* vanaf de volgende start",
      { u"Weergave", u"Kwaliteit", u"Opschalen", u"FSR", u"HDR", u"Bewegingsonscherpte", u"Scherptediepte", u"Raytracing-spiegeling", u"Oppervlaktediepte", u"Sporen en spetters",
        u"Volledig scherm", u"Verticale sync", u"Beelden per seconde", u"Minder vertraging", u"Herstelde inhoud", u"Slimme bazen", u"Alles open in multiplayer",
        u"Stenen per auto", u"Intro overslaan" },
      { u"automatisch", u"laag", u"gemiddeld", u"hoog", u"hoogst", u"kwaliteit", u"gebalanceerd", u"prestaties", u"geen limiet", u"aan", u"uit" } }, // Dutch
    { { u"Picture", u"Screen", u"Game" }, u"* from the next start",
      { u"Renderer", u"Quality", u"Upscaling", u"FSR", u"HDR", u"Motion blur", u"Depth of field", u"Ray traced reflections", u"Surface depth", u"Traces and splashes", u"Full screen",
        u"Vertical sync", u"Pictures per second", u"Less input lag", u"Restored content", u"Smart bosses", u"All open in multiplayer", u"Bricks per car", u"Skip intro" },
      { u"automatic", u"low", u"middle", u"high", u"highest", u"quality", u"balanced", u"performance", u"no limit", u"on", u"off" } }, // British
    { { u"Picture", u"Screen", u"Game" }, u"* from the next start",
      { u"Renderer", u"Quality", u"Upscaling", u"FSR", u"HDR", u"Motion blur", u"Depth of field", u"Ray traced reflections", u"Surface depth", u"Traces and splashes", u"Full screen",
        u"Vertical sync", u"Pictures per second", u"Less input lag", u"Restored content", u"Smart bosses", u"All open in multiplayer", u"Bricks per car", u"Skip intro" },
      { u"automatic", u"low", u"middle", u"high", u"highest", u"quality", u"balanced", u"performance", u"no limit", u"on", u"off" } }, // American
    { { u"Image", u"\u00c9cran", u"Jeu" }, u"* au prochain d\u00e9marrage",
      { u"Moteur", u"Qualit\u00e9", u"Mise \u00e0 l'\u00e9chelle", u"FSR", u"HDR", u"Flou de mouvement", u"Profondeur de champ",
        u"Reflets ray tracing", u"Relief des surfaces", u"Traces et \u00e9claboussures", u"Plein \u00e9cran", u"Synchro verticale", u"Images par seconde", u"Latence r\u00e9duite", u"Contenu restaur\u00e9", u"Boss malins",
        u"Tout ouvert en multijoueur", u"Briques par voiture", u"Passer l'intro" },
      { u"automatique", u"basse", u"moyenne", u"haute", u"maximale", u"qualit\u00e9", u"\u00e9quilibre", u"performance", u"sans limite", u"oui",
        u"non" } }, // French
    { { u"Bild", u"Bildschirm", u"Spiel" }, u"* ab dem n\u00e4chsten Start",
      { u"Renderer", u"Qualit\u00e4t", u"Hochskalierung", u"FSR", u"HDR", u"Bewegungsunsch\u00e4rfe", u"Tiefensch\u00e4rfe",
        u"Raytracing-Spiegelungen", u"Oberfl\u00e4chentiefe", u"Spuren und Spritzer", u"Vollbild", u"Vertikale Synchronisation", u"Bilder pro Sekunde", u"Weniger Verz\u00f6gerung", u"Restaurierte Inhalte", u"Kluge Bosse",
        u"Mehrspieler: alles offen", u"Steine pro Auto", u"Intro \u00fcberspringen" },
      { u"automatisch", u"niedrig", u"mittel", u"hoch", u"h\u00f6chste", u"Qualit\u00e4t", u"ausgewogen", u"Leistung", u"unbegrenzt", u"an",
        u"aus" } }, // German
    { { u"Immagine", u"Schermo", u"Gioco" }, u"* dal prossimo avvio",
      { u"Motore grafico", u"Qualit\u00e0", u"Upscaling", u"FSR", u"HDR", u"Sfocatura movimento", u"Profondit\u00e0 di campo",
        u"Riflessi ray tracing", u"Rilievo superfici", u"Tracce e schizzi", u"Schermo intero", u"Sincronia verticale", u"Immagini al secondo", u"Meno ritardo", u"Contenuti ripristinati", u"Boss astuti",
        u"Tutto aperto in multigiocatore", u"Mattoncini per auto", u"Salta l'intro" },
      { u"automatico", u"bassa", u"media", u"alta", u"massima", u"qualit\u00e0", u"bilanciato", u"prestazioni", u"senza limite", u"s\u00ec", u"no" } }, // Italian
    { { u"Imagen", u"Pantalla", u"Juego" }, u"* desde el pr\u00f3ximo inicio",
      { u"Motor gr\u00e1fico", u"Calidad", u"Reescalado", u"FSR", u"HDR", u"Desenfoque", u"Profundidad de campo", u"Reflejos ray tracing", u"Relieve de superficies", u"Huellas y salpicaduras",
        u"Pantalla completa", u"Sincron\u00eda vertical", u"Im\u00e1genes por segundo", u"Menos retardo", u"Contenido restaurado", u"Jefes listos",
        u"Todo abierto en multijugador", u"Ladrillos por coche", u"Saltar la intro" },
      { u"autom\u00e1tico", u"baja", u"media", u"alta", u"m\u00e1xima", u"calidad", u"equilibrado", u"rendimiento", u"sin l\u00edmite", u"s\u00ed",
        u"no" } }, // Spanish
    { { u"Bild", u"Sk\u00e4rm", u"Spel" }, u"* fr\u00e5n n\u00e4sta start",
      { u"Grafikmotor", u"Kvalitet", u"Uppskalning", u"FSR", u"HDR", u"R\u00f6relseosk\u00e4rpa", u"Sk\u00e4rpedjup", u"Ray tracing-speglingar", u"Ytdjup", u"Sp\u00e5r och st\u00e4nk",
        u"Helsk\u00e4rm", u"Vertikal synk", u"Bilder per sekund", u"Mindre f\u00f6rdr\u00f6jning", u"\u00c5terst\u00e4llt inneh\u00e5ll", u"Smarta bossar",
        u"Allt \u00f6ppet i flerspelarl\u00e4ge", u"Klossar per bil", u"Hoppa \u00f6ver introt" },
      { u"automatisk", u"l\u00e5g", u"medel", u"h\u00f6g", u"h\u00f6gsta", u"kvalitet", u"balanserad", u"prestanda", u"ingen gr\u00e4ns",
        u"p\u00e5", u"av" } }, // Swedish
};

static const sPortTexts &GetTexts()
{
    const int language = gpGameData->m_language;
    return Texts[language >= 0 && language < (int)std::size(Texts) ? language : 2];
}

const char16_t *GetPortTitle() { return u"Port"; }              // of the game to today's systems, the same everywhere
const char16_t *GetPortPageTitle(ePortPage page) { return GetTexts().pages[page]; }
const char16_t *GetPortStartNote() { return GetTexts().startNote; }

// For "1 Player" and "2 Player", as up to eight can play
const char16_t *GetPlayersText(bool several)
{
    static const char16_t *const Names[][2] = {     // in the order of the languages
        { u"Singleplayer", u"Multiplayer" },        // Danish
        { u"Singleplayer", u"Multiplayer" },        // Dutch
        { u"Singleplayer", u"Multiplayer" },        // English
        { u"Singleplayer", u"Multiplayer" },        // American
        { u"Solo", u"Multijoueur" },                // French
        { u"Einzelspieler", u"Mehrspieler" },       // German
        { u"Giocatore singolo", u"Multigiocatore" },        // Italian
        { u"Un jugador", u"Multijugador" },         // Spanish
        { u"Enspelarl\u00e4ge", u"Flerspelarl\u00e4ge" },   // Swedish
    };
    static_assert(std::size(Names) == std::size(Texts), "one line for each language");
    const int language = gpGameData->m_language;
    return Names[language >= 0 && language < (int)std::size(Names) ? language : 2][several];
}

static std::u16string GetValueText(ePortOption option, int value)
{
    static const char16_t *const Renderers[] = { u"", u"Modern", u"Vulkan", u"OpenGL", u"Metal" };         // as in ePortRenderer
    const sPortTexts &texts = GetTexts();
    switch (option) {
    case OPTION_RENDERER:
        return value == PORT_RENDERER_AUTOMATIC ? texts.values[VALUE_AUTOMATIC] : Renderers[value];
    case OPTION_QUALITY:
        return texts.values[VALUE_AUTOMATIC + value];
    case OPTION_SURFACE_DEPTH:
    case OPTION_TRACES:
        return texts.values[value == BY_QUALITY_AUTOMATIC ? VALUE_AUTOMATIC : value == BY_QUALITY_ON ? VALUE_ON : VALUE_OFF];
    case OPTION_UPSCALING:
        return texts.values[value == 0 ? VALUE_OFF : VALUE_QUALITY + value - 1];
    case OPTION_FRAME_RATE:
    case OPTION_CAR_BRICKS: {
        if (option == OPTION_FRAME_RATE && value == 0)
            return texts.values[VALUE_NO_LIMIT];
        std::u16string number;
        for (const char digit : std::to_string(value))
            number += (char16_t)digit;
        return number;
    }
    default:
        return texts.values[value ? VALUE_ON : VALUE_OFF];
    }
}

std::u16string GetPortOptionText(ePortOption option, int value)
{
    std::u16string text = GetTexts().options[option];
    text += u": ";
    text += GetValueText(option, value);
    if (PortOption_WaitsForStart(option))
        text += u" *";
    return text;
}
