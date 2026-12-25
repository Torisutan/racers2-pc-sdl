#ifndef LR2_NVRSYSTEM_H
#define LR2_NVRSYSTEM_H

// cNVRInterface -- the platform memory-card ("non-volatile RAM") interface. PS2 compiland `NVR system.cpp`
// (LR2.MAP); header named after it per rule 9. PC .obj 0x004c1cb0..0x004c1d7a.
// Evidence: docs/ai/discovery/Secondaries.md s6.
//   - GetNVRSystem 0x004c1d30 = PS2 0x00359e10 (static): returns the function-local static NVRInterface
//     (PC 0x0067a3e0, PS2 `NVRInterface$2128`, sib #39880) -- MSVC local-static guard.
//   - base vtable PC 0x005364c0 = PS2 cNVRInterface::__vt 0x003a06f0 (sib #39879); slot order = PS2.
//   - the PC concrete class (vptr 0x0053648c, ctor 0x004c1cd0) is an empty stand-in: every method does nothing.
//     It carries the name of its PS2 twin, like cPS2Renderer and cPS2SoundInterface [inferred].
// Parameter types of slots 0..3 are the PS2 manglings. Slots 4..12 have the PS2 names; their parameters are only
// counted (`ret n` of the PC bodies), so types and return types there are [inferred].
struct cNVRInterface {
    struct sResource;                                   // PS2 cNVRInterface::sResource (layout not needed yet)

    static cNVRInterface *GetNVRSystem();               // 0x004c1d30 (PS2 0x00359e10)

    virtual ~cNVRInterface() {}                         // slot 0
    virtual void OnBootCheck(sResource *r) = 0;         // slot 1
    virtual sResource *CreateResource(signed char *a, signed char *b, signed char *c,
                                      int d, int e, signed char *f) = 0;   // slot 2
    virtual void DestroyResource(sResource *r) = 0;     // slot 3
    virtual int  GetNVRStatusInfo(int a, int b, int c, int d) = 0;   // slot 4
    virtual void InterrorgateNVRDevice(int a, int b) = 0;            // slot 5
    virtual void OpenNVRFile(int a) = 0;                             // slot 6
    virtual void SeekNVRFile(int a, int b, int c) = 0;               // slot 7
    virtual void ReadNVRFile(int a, int b, int c) = 0;               // slot 8
    virtual void WriteNVRFile(int a, int b, int c) = 0;              // slot 9
    virtual void FormatNVRDevice(int a) = 0;                         // slot 10
    virtual void CloseNVRFile(int a) = 0;                            // slot 11
    virtual void ResourceSync() = 0;                                 // slot 12
};

// The one-line bodies are shared with other files' stubs except where an address of this file is given.
struct cPS2NVRInterface : cNVRInterface {
    cPS2NVRInterface();                                 // 0x004c1cd0
    void OnBootCheck(sResource *r);
    sResource *CreateResource(signed char *a, signed char *b, signed char *c, int d, int e, signed char *f);   // 0x004c1d00
    void DestroyResource(sResource *r);
    int  GetNVRStatusInfo(int a, int b, int c, int d);  // 0x004c1d10
    void InterrorgateNVRDevice(int a, int b);
    void OpenNVRFile(int a);
    void SeekNVRFile(int a, int b, int c);              // 0x004c1d20 (kept here by the linker for all `ret 0xc` stubs)
    void ReadNVRFile(int a, int b, int c);
    void WriteNVRFile(int a, int b, int c);
    void FormatNVRDevice(int a);
    void CloseNVRFile(int a);
    void ResourceSync();
};

#endif // LR2_NVRSYSTEM_H
