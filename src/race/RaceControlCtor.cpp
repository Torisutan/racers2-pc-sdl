// Race Control.cpp, PC 0x0040b9c0 and PAL 0x002ab310.
#include "RaceControl.h"

cRaceManager::cRaceManager(sInitRaceManager *init)
    : cObject(9, init, 0)
    , m_state(10)
    , m_elapsedTime(0.0f)
    , m_restartArg(0)
    , m_checkPoints(0)
    , m_startOfRace(0)
{
}
