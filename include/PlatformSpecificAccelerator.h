#ifndef LR2_PLATFORMSPECIFICACCELERATOR_H
#define LR2_PLATFORMSPECIFICACCELERATOR_H

// Platform Specific Accelerator.cpp -- the per-platform rendering accelerator singleton.
// PS2 symbols: GetPlatformSpecificAccelerator__Fv 0x0031aa60, __dt__28cPlatformSpecificAcceleratorFv,
// SkeletalPreRender__28cPlatformSpecificAcceleratorFP11cRenderSkin (out-of-line copy of an inline),
// and the PS2 subclass cPS2PlatformSpecificAccelerator (__dt__ + SkeletalPreRender).
// PC vtables: base 0x005370a4 = { ??_G 0x004f5da0, SkeletalPreRender 0x00403900 (shared `xor eax,eax;
// ret 4` stub) }; subclass 0x0053709c = { 0x004f5da0 (its ??_G folds onto the base one), 0x004f5dd0 }.

struct cRenderSkin;

struct cPlatformSpecificAccelerator {
    virtual ~cPlatformSpecificAccelerator() {}                       // ??_G 0x004f5da0
    virtual int SkeletalPreRender(cRenderSkin * /*skin*/) { return 0; }   // 0x00403900 (ICF stub)
};

// The PC subclass (the PS2 one is cPS2PlatformSpecificAccelerator). Class name [inferred].
struct cPCPlatformSpecificAccelerator : cPlatformSpecificAccelerator {
    int SkeletalPreRender(cRenderSkin *skin);   // 0x004f5dd0
};

cPlatformSpecificAccelerator *GetPlatformSpecificAccelerator();   // 0x004f5d60 (PS2 0x0031aa60)

#endif // LR2_PLATFORMSPECIFICACCELERATOR_H
