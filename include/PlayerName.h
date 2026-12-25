#ifndef LR2_PLAYERNAME_H
#define LR2_PLAYERNAME_H

// sPlayerName — a fixed player-name buffer. PS2 oracle: 3 ctors in Game Data.cpp (default = "--------"
// + null; char* widening copy; wide->wide copy). SIZE = 20 bytes: StoryControl.cpp indexes it with
// stride 0x14 and copies it wholesale via rep movsd 5 (= 20 bytes), and sStoryData places m_characters
// right after m_playerNames[2] at +0x30. (CarLockData modelled name[9]=18 bytes — under-sized; the real
// buffer is 20, the ctors just initialise 9 wide chars + null and leave the last slot.)
//
// SPINE HEADER: was defined 2x (StoryControl.h bare POD, CarLockData.cpp with ctors). Unified here. The
// ctors are declared-only (defined in the owner TU); adding them does not perturb StoryControl, which
// only copies/casts sPlayerName by offset (never value-constructs it).
struct sPlayerName {
    unsigned short name[10];                // 20 bytes (9 wide chars + null used; last slot padding)
    sPlayerName();                          // 0x0040aef0 (PS2 0x324fb0)
    sPlayerName(const char *s);             // 0x0040af10 (PS2 0x324ff0)
    sPlayerName(const unsigned short *s);   // 0x0040af30 (PS2 0x325020)
    int operator==(const sPlayerName &) const;                          // LR2.MAP, unused; return type [inferred]
};

#endif // LR2_PLAYERNAME_H
