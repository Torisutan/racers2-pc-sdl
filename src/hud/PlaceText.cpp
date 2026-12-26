// PlaceText.cpp -- see PlaceText.h. Port only.
#include "PlaceText.h"
#include <cstdio>
#include <iterator>

// Swedish has words instead of the number, from the 8th on.
static const char16_t *const SwedishPlaces[] = {
    u"\u00e5ttonde", u"nionde", u"tionde", u"elfte", u"tolfte", u"trettonde", u"fjortonde", u"femtonde", u"sextonde"
};

// How long `word` is if `text` begins with it, otherwise 0
static size_t BeginsWith(const unsigned short *text, const char16_t *word)
{
    size_t length = 0;
    for (; word[length] != 0; length++)
        if (text[length] != word[length])
            return 0;
    return length;
}

void MakePlaceText(const unsigned short *eighth, int place, unsigned short *text, size_t size)
{
    char16_t number[12];
    char digits[12];
    snprintf(digits, sizeof(digits), "%d", place);
    for (size_t i = 0; i < std::size(digits); i++)
        number[i] = (unsigned char)digits[i];

    size_t end = 0;
    bool isDone = false;
    while (*eighth != 0 && end + 1 < size) {
        const char16_t *replacement = nullptr;
        size_t length = 1;
        if (!isDone) {
            const size_t word = BeginsWith(eighth, SwedishPlaces[0]);
            if (*eighth == '8') {
                replacement = number;
            } else if (word != 0) {
                length = word;
                replacement = place >= 8 && place - 8 < (int)std::size(SwedishPlaces) ? SwedishPlaces[place - 8] : number;
            }
        }
        if (replacement != nullptr) {
            for (; *replacement != 0 && end + 1 < size; replacement++)
                text[end++] = *replacement;
            isDone = true;
        } else {
            text[end++] = *eighth;
        }
        eighth += length;
    }
    if (size != 0)
        text[end] = 0;
}
