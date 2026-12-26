// PlaceText.h -- the words for a place that the texts of the game do not go up to: they end with "You came 8th".
#ifndef LR2_PLACETEXT_H
#define LR2_PLACETEXT_H

#include <cstddef>

// Makes the text for `place` out of the one for the 8th place, which is in any of the nine languages of the game. Cuts it off if it does not fit.
void MakePlaceText(const unsigned short *eighth, int place, unsigned short *text, size_t size);

#endif // LR2_PLACETEXT_H
