#ifndef LR2_CONTROLLERMAPPER_H
#define LR2_CONTROLLERMAPPER_H

// cControllerMapper — a 0x18-byte input-mapping record (PS2 oracle: a parameter type of
// cControlInterface::AddNewMapping(cObject*,int,const cControllerMapper&) in Control Generic.cpp; 0
// methods = a plain value type). SPINE HEADER: was defined identically 2x (ControlGeneric.h,
// SecondaryControls.cpp). Unified here.
struct cControllerMapper {
    cControllerMapper() : type(3), a(0), key(1), b(0), c(6), d(0) {}   // [inferred], always inlined
    int type;   // +0x00
    int a;      // +0x04
    int key;    // +0x08
    int b;      // +0x0c
    int c;      // +0x10
    int d;      // +0x14
};

#endif // LR2_CONTROLLERMAPPER_H
