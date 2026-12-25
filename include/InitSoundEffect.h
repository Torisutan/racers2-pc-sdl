#ifndef LR2_INITSOUNDEFFECT_H
#define LR2_INITSOUNDEFFECT_H
#include "LayoutCheck.h"
#include "FileName.h"

// sInitSoundEffect: LR2.MAP / PAL constructor 0x002f2210 (Rain.cpp, multidef).
// PC LoadStartSounds 0x40f7e0 inlines this constructor for its two local statics.
// Member names are [inferred]; suffixes document the measured offsets. The
// full argument order/types follow the mangled PAL signature, not a local view.
struct sInitSoundEffect {
    String24 m_objName, m_name;
    sFileName m_file;
    String24 m_group;
    float m_volumeC8, m_volumeCC, m_pitchD0;
    int m_flagsD4, m_flagsD8, m_flagsDC, m_priorityE0;
    float m_minDistanceE4, m_maxDistanceE8;
    int m_flagsEC, m_flagsF0, m_flagsF4, m_flagsF8;
    float m_valueFC, m_value100, m_value104, m_value108, m_value10C, m_value110;
    int m_flags114;

    sInitSoundEffect(const String24 &name, const sFileName &file, const String24 &owner,
        int flagsD8 = 0, int flagsD4 = 0, int flagsEC = 0, int flagsF0 = 0,
        int flagsDC = 1, int priority = 5, float minDistance = 30.0f,
        float maxDistance = 150.0f, float volume = 1.0f, float volumeRate = 1.0f,
        float pitch = 1.0f, int flagsF4 = 0, const String24 *group = 0,
        int flagsF8 = 0, float valueFC = 0.0f, float value100 = 0.0f,
        float value104 = 0.0f, float value108 = 0.0f, float value10C = 0.0f,
        float value110 = 0.0f, int flags114 = 0)
        : m_objName(owner), m_name(name), m_file(file)
    {
        m_volumeC8 = volume; m_volumeCC = volumeRate; m_pitchD0 = pitch;
        m_flagsD4 = flagsD4; m_flagsD8 = flagsD8; m_flagsDC = flagsDC;
        m_priorityE0 = priority; m_minDistanceE4 = minDistance; m_maxDistanceE8 = maxDistance;
        m_flagsEC = flagsEC; m_flagsF0 = flagsF0; m_flagsF4 = flagsF4; m_flagsF8 = flagsF8;
        m_valueFC = valueFC; m_value100 = value100; m_value104 = value104;
        m_value108 = value108; m_value10C = value10C; m_value110 = value110;
        m_flags114 = flags114;
        m_group = group ? *group : String24("Empty");
    }
    // No destructor: VC6 registers an atexit stub (a bare `ret`, PC 0x0043e970) for every function-local
    // static that has a constructor. The file-scope objects (FlyInit 0x0048ce60...) register none.
};
LR2_CHECK(sizeof(sInitSoundEffect) == 0x118);
#endif
