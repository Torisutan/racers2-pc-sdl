// Message Box.cpp -- cMessageBox (front-end modal message/prompt widget). PS2 twin Message Box.cpp /
// cMessageBox. Backend base. See include/MessageBox.h for how the TU was identified and for the
// oracle's eight-function inventory.

#include "MessageBox.h"
#include "MathsConstants.h"
#include <iterator>
#include "Font.h"               // cLegoFontManager
#include "Localisation.h"
#include "GameControl.h"        // gTheGameManager

static const float MessageScale = 0.6f;        // 0x005303b8 [inferred name]
static const float MessageLineHeight = 0.1f;   // 0x005303bc [inferred name]

// cMessageBox::cMessageBox()  (OG 0x004239f0, 0xc; PS2 __ct__11cMessageBoxFv 0x00336420, 0x10) --
// zero the two leading dwords.
//
// SIX INSTRUCTIONS: mov eax,ecx / mov edx,eax / xor ecx,ecx / mov [edx],ecx / mov [edx+4],ecx / ret,
// then four 0x90 padding bytes before the next function at 0x00423a00. Extent 0xc confirmed.
//
// THE CODEGEN SAYS THIS IS AN ARRAY, NOT TWO FIELDS -- which makes the match a LAYOUT finding, not
// just a byte result. Three registers to clear two dwords is the tell. Written as independent scalar
// assignments (`f0 = 0; f4 = 0;`) VC6 folds the zero into the store immediates, giving
// `mov [eax],0` / `mov [eax+4],0` -- two 6-byte instructions and no `xor` at all, 22% and structurally
// wrong. Written as an unrolled two-iteration loop over an array it materialises the zero ONCE in a
// register and stores it ascending, which is exactly the OG: mov eax,ecx (park `this` for the ctor's
// return value) / mov edx,eax (a second base register, because ecx is about to be clobbered) /
// xor ecx,ecx / mov [edx],ecx / mov [edx+4],ecx / ret.
//
// Six shapes were compared (array+loop, array+hoisted-index loop, array+named-null, two scalars,
// chained scalars, scalars via a named zero); ONLY the loop form matches. The sibling widget in the
// same call tree, cCircularThing, clears its four index arrays the same way -- so this is the TU
// family's idiom, not a coincidence.
cMessageBox::cMessageBox()
{
    for (int i = 0; i < 2; i++)
        m_str[i] = 0;
}

// Empty (LR2.MAP); the linker folded them into 0x00479030.
cMessageBox::~cMessageBox()
{
}
void cMessageBox::Initialise()
{
}

// cMessageBox::ShutDown()  (OG 0x00423a00, 0x24) -- release the two owned text strings, back to front.
//
// MOVED HERE 2026-09-02 (tick 197) FROM src/network/NetworkControl.cpp, WHERE IT WAS ROWED UNDER AN
// INVENTED CLASS NAME. It was `cStringThing::FreeStrings`, byte-DONE and gate-green for weeks -- and
// `cStringThing` appears NOWHERE IN LR2.MAP. A green golden validates codegen, never naming, so nothing
// in the byte gates could ever have caught it; what caught it was a pre-flight assertion in the previous
// tick's bank script firing on prose.
//
// FIVE THINGS PUT IT ON cMessageBox: (1) the object is exactly the two-pointer array at +0x00/+0x04 that
// the byte-matched cMessageBox ctor nulls, and this Free()s both -- ctor and teardown agree on the
// layout; (2) the oracle tree lists ShutDown__11cMessageBoxFv under ShutDownObject__17cSecondaryManagerFv,
// whose PC twin is one of the callers; (3) the cBattleManager::EndBattle row's PS2 1:1 callee correlation
// independently placed cMessageBox::End at this address; (4) the NetworkControl call site reached the
// object through secondaryManager+0x8c, and the BattleManager row records cMessageBox::Begin being called
// on that same +0x8c slot; (5) cSecondaryManager::InitialiseObject is where the ctor is called from, so
// the manager is the owner.
//
// The loop is a DO-WHILE with a descending pointer and a separate counter -- `p--` after the body and
// `--i != 0` as the condition, which is what produces the backward walk with the count in edi.
void cMessageBox::ShutDown()
{
    for (int i = 1; i >= 0; i--) {
        if (m_str[i] != 0) {
            m_str[i]->Free();
            m_str[i] = 0;
        }
    }
}

// cMessageBox::SetClipWindow(const sPoint&, const sPoint&)  (OG 0x00423d00, 0x2d; PS2 0x00336950, 0x6c)
// -- hand the clip rectangle to both owned text strings.
//
// EXTENT IS 0x2d, NOT THE 0x30 A GAP MAP REPORTS: the body ends `ret 8` at 0x00423d2a and three 0x90
// bytes pad up to the next function at 0x00423d30. Padding is not code.
//
// THE LOOP RUNS FORWARD HERE AND BACKWARD IN ShutDown, and that is the OG s doing, not a choice: this
// one walks `add esi,4` from slot 0, while the teardown walks `sub esi,4` from slot 1. Same object,
// same two slots, opposite directions -- so the source has to spell each one the way the OG did rather
// than picking one idiom for both.
//
// Only the two-argument call needs care. On entry arg1 is at [esp+4] and arg2 at [esp+8]; after the
// first `push ebx` the OG reads [esp+0xc], which is arg2, and after `push ebp` it reads [esp+0xc]
// again, which is now arg1. So ebx holds mx and ebp holds mn, and the pushes then go `push ebx` then
// `push ebp` -- right-to-left, i.e. SetClipWindow(mn, mx) in source order. Passing them straight
// through in declaration order reproduces it.
void cMessageBox::SetClipWindow(const sPoint &mn, const sPoint &mx)
{
    for (int i = 0; i < 2; i++)
        if (m_str[i] != 0)
            m_str[i]->SetClipWindow(mn, mx);
}

// cMessageBox::GetBounds(sPoint&, sPoint&)  (OG 0x00423d30, 0xe0; PS2 0x003369C0, 0x11c) -- expand the
// caller's rectangle to cover both owned text strings.
//
// EXTENT 0xe0, NOT the 0xf0 to the next start: the body ends ret 8 at 0x00423e0d, and the 16 bytes at
// 0x00423e10 are a SEPARATE five-byte jmp thunk plus padding (the same e9 0b 00 00 00 shape that
// precedes each of this cluster's constant initialisers).
//
// IT ACCUMULATES INTO THE OUT-PARAMS RATHER THAN SEEDING THEM. On the normal path mn/mx are only ever
// read-compared-and-narrowed, so the caller supplies the starting rectangle; only the degenerate path
// (first string null) writes them outright, with the inverted-empty pair mn={1,1} / mx={0,0}.
//
// The comparison senses come straight from the FPU status-word tests: `test ah,1` after fcomp is the
// C0 (less-than) bit, so those two are `<`; `test ah,0x41` with a JNZ skips on C0|C3 (less or equal),
// so those two are `>`.
//
// The degenerate path assigns two sPoint(x, y) temporaries; VC6 places them after the loop's pair
// (frame +8), as the OG does.
void cMessageBox::GetBounds(sPoint &mn, sPoint &mx)
{
    if (m_str[0] == 0) {
        mn = sPoint(1.0f, 1.0f);
        mx = sPoint(0.0f, 0.0f);
        return;
    }

    for (int i = 0; i < 2; i++) {
        cTextString *s = m_str[i];
        if (s != 0 && s->text[0] != 0) {
            sPoint a, b;
            s->GetStringBounds(a, b);
            if (a.x < mn.x) mn.x = a.x;
            if (a.y < mn.y) mn.y = a.y;
            if (b.x > mx.x) mx.x = b.x;
            if (b.y > mx.y) mx.y = b.y;
        }
    }
}

// cMessageBox::Begin(int, const sPoint &, float)  (OG 0x00423a30, 0x2ca; PS2 0x003364e0) -- show a text. One that is too
// wide is split at the space nearest its middle, and both lines get the scale the wider one needs.
void cMessageBox::Begin(int text, const sPoint &centre, float maxWidth)
{
    unsigned short *string = 0;
    gTheGameManager.m_localisationMgr->GetString(text, string);
    Show(string, centre, maxWidth);
}

void cMessageBox::BeginText(const char16_t *text, const sPoint &centre, float maxWidth)
{
    unsigned short string[100];
    size_t i = 0;
    for (; i + 1 < std::size(string) && text[i] != 0; i++)
        string[i] = text[i];
    string[i] = 0;
    Show(string, centre, maxWidth);
}

// A piece of Begin in retail.
void cMessageBox::Show(const unsigned short *string, const sPoint &centre, float maxWidth)
{
    static unsigned short TextBuffer[300];   // 0x00561760 (PS2 0x0048b060)

    int i;
    for (i = 0; i < 2; i++) {
        if (m_str[i] == 0) {
            sTextStringProps props;
            props.font = gTheGameManager.m_fontMgr->m_fonts[1];
            props.layer = 11;
            m_str[i] = gOverlayManager.GetTextString(props, -1);
        }
        m_str[i]->SetText(-1, 0, 0.0f);
    }

    if (string == 0)
        return;

    sPoint position = centre;
    float scale = MessageScale;
    m_str[0]->SetScale(scale);
    m_str[0]->SetPosition(position, -1);
    m_str[0]->SetText(string, 9, 0.0f);
    if (m_str[0]->cachedWidth > maxWidth) {
        int length = 0;
        const unsigned short *from = string;
        while (*from++ != 0)
            length++;
        // The place to split the text: the space nearest to the middle, or the middle itself when there is none.
        int split = length >> 1;
        const unsigned short *middle = string + (length >> 1);
        for (i = 0; i <= (length >> 1); i++) {
            if (middle[i] == ' ') {
                split = (length >> 1) + i;
                break;
            }
            if (middle[-i] == ' ') {
                split = (length >> 1) - i;
                break;
            }
        }
        unsigned short *to = TextBuffer;
        from = string;
        for (i = 0; i <= split; i++)
            *to++ = *from++;
        *to++ = 0;
        m_str[0]->SetScale(scale);
        m_str[0]->SetText(TextBuffer, 9, 0.0f);
        float width = m_str[0]->GetStringWidth();
        if (width > maxWidth)
            scale = maxWidth / width * scale;

        unsigned short *second = to;
        for (i = split + 1; i < length; i++)
            *to++ = *from++;
        *to = 0;
        m_str[1]->SetScale(scale);
        m_str[1]->SetText(second, 9, 0.0f);
        width = m_str[1]->GetStringWidth();
        if (width > maxWidth)
            scale = maxWidth / width * scale;

        m_str[0]->SetScale(scale);
        m_str[0]->SetPosition(position, -1);
        m_str[0]->SetText(TextBuffer, 9, 0.0f);
        position.y += scale * MessageLineHeight;
        m_str[1]->SetScale(scale);
        m_str[1]->SetPosition(position, -1);
        m_str[1]->SetText(second, 9, 0.0f);
    }
}

// PS2 0x00336900. The same body as ShutDown, both are at 0x00423a00.
void cMessageBox::End()
{
    for (int i = 1; i >= 0; i--) {
        if (m_str[i] != 0) {
            m_str[i]->Free();
            m_str[i] = 0;
        }
    }
}
