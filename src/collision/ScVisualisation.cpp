// scVisualisation.cpp: LR2.MAP lists the file as wholly unused. The .obj 0x005052c0..0x005052de holds only start-up code and is
// taken for this file because the engine .objs stand in the order in which earlier ones first need them: this one comes
// between libvorbis (needed by the commentary stream) and scOBBox (needed by scInterface Implementation, whose unused
// ciCollisionSystem::VisualiseInternal is the one function of that stretch that has anything to visualise).
#include "MathsConstants.h"     // TWOPI: this compiland's copy is 0x006fc5ac
