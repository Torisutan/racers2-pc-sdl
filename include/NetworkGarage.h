// NetworkGarage.h -- port: what is built and chosen for races over the network is kept apart from the saved game
#ifndef LR2_NETWORKGARAGE_H
#define LR2_NETWORKGARAGE_H

// gpGameData holds one of the two garages, with the figures and the last choices. The one for the network begins as a copy of the other and has a
// file of its own beside the saved game.
void NetworkGarage_Use(bool isForNetwork);
bool NetworkGarage_IsUsed();
void NetworkGarage_Save();      // if it is in use and something has changed

// As long as it lives gpGameData has what belongs into the saved game.
class cSavedGameGarage {
public:
    cSavedGameGarage();
    ~cSavedGameGarage();
    cSavedGameGarage(const cSavedGameGarage &) = delete;
    cSavedGameGarage &operator=(const cSavedGameGarage &) = delete;
private:
    bool m_wasForNetwork;
};

#endif // LR2_NETWORKGARAGE_H
