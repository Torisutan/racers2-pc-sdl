#ifndef LR2_STRING24_H
#define LR2_STRING24_H

// String24 — the engine's fixed 24-byte name buffer (LR2.MAP `8String24`). PS2 oracle (Misc.cpp owns
// the ctors, Object Control.cpp owns operator==):
//   String24::String24()                    PS2 0x00219d60 / PC FUN_004a2170 (zeros 24 = mov ecx,6)
//   String24::String24(const char*)         PS2 0x00219d10 / PC FUN_004a2130 (zeros 24, then strcpy)
//   String24::operator ==(const String24&)  PS2 0x00216eb0  (declared below; PC addr TBD, unused so far)
// SPINE HEADER: previously defined 4x (LoadWorld.h, NPCText.cpp, AppMainLoop.cpp, ObjectControl.cpp),
// disagreeing on member name (b/d/buf/s) and on whether the ctors were modelled. Unified here.
//
// DISTINCT FROM sFileName: String24 is 24 bytes; sFileName/sDirectoryName are 128 (File.h). The two
// were conflated because the memset size lives in the skeleton-masked `mov ecx,#` immediate — proven
// apart 2026-07-18 (PS2 String24 ctor @0x219d60 zeros 24; sFileName ctor @0x200fe0 zeros 0x80).
//
// The PC ctors physically sit in the File Support Generic.cpp .obj (addresses adjacent to the sFileName
// cluster at 0x4a2130/2170) and are reconstructed in src/file/FileSupportGeneric.cpp. Adding the ctors does NOT
// perturb POD users: the implicit copy-assign stays trivial (a 24-byte char-array copy → rep-movsd),
// and no consumer value-constructs an embedder.
struct String24 {
    char d[0x18];               // 24-byte fixed name buffer (6 dwords)
    String24();                 // FUN_004a2170
    String24(const char *s);    // FUN_004a2130

    // String24::operator ==(const String24&) — PS2 0x00216eb0 (Object Control.cpp owns the out-of-line
    // copy). On PC every use site INLINES it, so it is defined here rather than declared: the first
    // reconstructed user, cSplineSkeleton::InitialiseObject (0x004d6350), byte-matches with this body
    // inlined twice. Compare up to 24 chars, stopping at the first NUL; the OG loads the RIGHT-hand
    // operand's char first (`cmp dl,cl` with cl = *this), which is why the `o.d[i] != d[i]` order matters.
    int operator==(const String24 &o) const
    {
        for (int i = 0; i < 0x18; i++) {
            if (o.d[i] != d[i])
                return 0;
            if (d[i] == 0)
                return 1;
        }
        return 1;
    }
};

#endif // LR2_STRING24_H
