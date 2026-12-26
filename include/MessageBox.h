#ifndef LR2_MESSAGEBOX_H
#define LR2_MESSAGEBOX_H

// Message Box.cpp -- cMessageBox, the front-end modal message/prompt widget. PS2 oracle:
// Message Box.cpp / cMessageBox (LR2.MAP). Fresh TU opened 2026-09-02. Backend base.
//
// HOW THIS TU WAS FOUND, because the method transfers: 0x004239f0 sat in the ledger as an UNNAMED
// 0xc-byte ctor whose row said the class "is NOT pinned, and I am not guessing it". That row had
// tried proximity (refuted -- the compilands interleave there), the caller's TU (a caller's TU is not
// the callee's TU), and the follow-up call (an ICF fold hub, one bare `ret`), then narrowed to three
// Menu Items.cpp candidates -- cDial, cYesNo, cSlider -- and stopped, unable to discriminate.
//
// THE ORACLE'S CALL TREE DECIDES IT, AND REFUTES ALL THREE. LR2.MAP nests callees under callers by
// indentation. The sole PC caller of 0x004239f0 is cSecondaryManager::InitialiseObject 0x004270a0,
// whose oracle twin InitialiseObject__17cSecondaryManagerFv lists its children explicitly -- and not
// one of them is a Menu Items.cpp ctor. The no-argument ctors it does call are, in order:
// cCharacterBuilderManager, cCarBuilderManager, cSecondaryBackGroundManager, cMenuBoxManager,
// cCircularThing, cMessageBox. Disassembling the PC caller gives that same sequence in that same
// order, and every entry but one is already rowed at the matching call site:
//     0x0042736e cCharacterBuilderManager::cCharacterBuilderManager   <- tree #1
//     0x0042738d cCarBuilderManager::cCarBuilderManager               <- tree #2
//     0x004273a9 cSecondaryBackGroundManager::cSecondaryBackGroundManager  <- tree #3
//     0x004273ba cSecondaryBackGroundManager::Initialise              <- tree #4
//     0x004273e0 cMenuBoxManager::Initialise                          <- tree #6
//     0x004273f8 cCircularThing::cCircularThing                       <- tree #8
//     0x00427409 cCircularThing::Initialise                           <- tree #9
//     0x0042741e  >>> THIS FUNCTION <<<                               <- tree #10  __ct__11cMessageBoxFv
//     0x0042742f (the 1-byte fold hub)                                <- tree #11  Initialise__11cMessageBoxFv
// Four independent confirmations: __ct__11cMessageBoxFv occurs exactly ONCE in the whole call tree and
// this function has exactly ONE caller, so the mapping is unique-to-unique; the addressed table gives
// cMessageBox::cMessageBox() PS2 0x00336420 size 0x10 against PC 0xc, a ratio of 0.75; NO row anywhere
// in the ledger mentions cMessageBox, so the name is unclaimed; and the ICF trap that BLOCKED the old
// row now CONFIRMS it -- the very next call goes to the bare-`ret` fold hub, and the oracle lists
// cMessageBox::Initialise() at size 0x8, which on PS2 is `jr ra` + `nop`, i.e. EMPTY. An empty method
// is exactly what folds to a one-byte `ret` on PC. Read as a dead end it blocked the row for a month;
// read as a size it is evidence.
//
// THE REST OF THE TU IS OPEN. The oracle's addressed table lists eight functions here and NONE of them
// has a PC row yet:
//   00336420 0x10  cMessageBox::cMessageBox()            <- 0x004239f0, byte-matched
//   00336430 0x44  cMessageBox::~cMessageBox()
//   00336480 0x08  cMessageBox::Initialise()             (empty; PC folds into the shared bare `ret`)
//   00336490 0x50  cMessageBox::ShutDown()
//   003364E0 0x420 cMessageBox::Begin(int,const sPoint&,float)
//   00336900 0x50  cMessageBox::End()
//   00336950 0x6C  cMessageBox::SetClipWindow(const sPoint&,const sPoint&)
//   003369C0 0x11C cMessageBox::GetBounds(sPoint&,sPoint&)
//
// LAYOUT: +0x00 is a TWO-ELEMENT POINTER ARRAY, and that is a match finding rather than a guess --
// see the ctor's comment in the .cpp. Independent scalar fields do not reproduce the OG's codegen;
// an unrolled 2-iteration loop does. The object is FLAT -- the ctor stores 0 to +0x00 rather than a
// vptr, so there is no vtable. What the array POINTS AT is not established (cOverlay* is the obvious
// guess from the sibling widgets, but nothing observed pins it), and the total object size is not
// established either -- the caller's operator new argument would give it. TODO both.

// THE ARRAY'S ELEMENT TYPE IS PINNED AFTER ALL, by the teardown at 0x00423a00: it Free()s both slots
// as cTextString*. So the object owns exactly two text strings, the ctor nulls them and the teardown
// releases them -- the two functions agree, which is itself the strongest evidence that they belong to
// the same class.
#include "Overlay.h"   // cTextString::Free (0x004b3920)

struct cMessageBox {
    cTextString *m_str[2];   // +0x00 / +0x04  the two owned text lines

    cMessageBox();   // 0x004239f0  null both slots
    void Initialise();   // 0x00479030 (PS2 0x00336480), empty
    ~cMessageBox();  // 0x00479030 (PS2 0x00336430; empty on PC, ICF-folded) [declared-only]
    // 0x00423a00 -- Free() both slots back-to-front and null them.
    //
    // EndBattle calls this body as End (PAL 0x00336900). The secondary manager calls it
    // as ShutDown (PAL 0x00336490). To destroy the box, the PC then calls
    // the empty destructor body at 0x00479030 and operator delete at 0x004a41b0.
    void Begin(int text, const sPoint &centre, float maxWidth);   // 0x00423a30 (PS2 0x003364e0) [declared-only]
    void BeginText(const char16_t *text, const sPoint &centre, float maxWidth);     // port: a text that the game does not have
    void Show(const unsigned short *string, const sPoint &centre, float maxWidth);  // port: for both
    void ShutDown();
    void End();      // 0x00423a00 -- PS2 cMessageBox::End (PAL 0x336900); identical body, ICF-folded with ShutDown
    // 0x00423d00 (PS2 SetClipWindow__11cMessageBoxFRC6sPointRC6sPoint 0x00336950, 0x6c) -- push the
    // clip rectangle down to both owned text strings. Named from the oracle's addressed table, and the
    // callee confirms it: the body calls cTextString::SetClipWindow (0x004b3ee0, already rowed), whose
    // oracle twin sits one tree level below cMessageBox::SetClipWindow.
    void SetClipWindow(const sPoint &mn, const sPoint &mx);
    // 0x00423d30 (PS2 GetBounds__11cMessageBoxFR6sPointR6sPoint 0x003369C0, 0x11c) -- EXPAND the
    // caller's rectangle to cover both text strings. Note it does NOT seed mn/mx on the normal path:
    // it reads them as accumulators, so the caller supplies the starting rect. Only the degenerate
    // path (no first string) writes them, with the inverted-empty pair mn={1,1} / mx={0,0}.
    void GetBounds(sPoint &mn, sPoint &mx);
};

#endif // LR2_MESSAGEBOX_H
