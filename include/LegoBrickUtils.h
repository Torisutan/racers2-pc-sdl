#ifndef LR2_LEGOBRICKUTILS_H
#define LR2_LEGOBRICKUTILS_H

// LegoBrick Utils.cpp -- the brick create/destroy helpers. PS2 twin carries them as STATIC members of
// cLegoBrickUtils (DestroyALegoBrick__15cLegoBrickUtilsP16cLegoBrickObject, PS2 0x002c1d80); on PC the
// static member is __cdecl with the brick on the stack.
struct cLegoBrickObject;

class cLegoBrickUtils {
public:
    static cLegoBrickObject *CreateALegoBrick();               // 0x00403fd0 (PS2 0x002c19e0)
    static void DestroyALegoBrick(cLegoBrickObject *brick);   // 0x004042a0
};

#endif
