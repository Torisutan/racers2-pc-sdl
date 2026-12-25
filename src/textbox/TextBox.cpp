// TextBox.cpp — cTextBoxManager value accessors (PC reconstruction). PS2 oracle: Text Box.cpp.
// See include/TextBox.h for layout/anchors. Backend: base.

#include "TextBox.h"
#include <float.h>   // FLT_MAX
#include "GameData.h"   // gpGameData @0x0053e3bc — the per-player controller-mappings table base
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "LegoSpecialChars.h"   // cSpecialCharManager -- the special strings and icons CopyOverText expands
#include "Overlay.h"            // gOverlayManager.specialMgr (+0x2494c, the registered special-char manager)
#include "EdgeControlData.h"   // sEdgeControlData
#include "LegoRacer.h"   // cLegoRacer::GetEdgeControlData
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "NPC.h"               // NPCInfo
#include "RaceData.h"          // gpRaceData
#include "OverlayTextures.h"
#include "Menu.h"              // NiceRedColour
#include <string.h>

// Named constants of this file: retail keeps each at an address of its own, plain numbers are shared. Names [inferred].
static const float gTextBoxDefaultCharTime = 0.1f;   // 0x00530a04

// [inferred names] Named in the source: retail loads them from memory where a plain number is folded or stored directly.
const float g_tbLineGap = 0.0f;   // 0x00530a00

// Sizes of the parts of a text box: its corners, the speaker's head, the text and the arrow.
static const sPoint TextBoxCornerSize(0.0225f, 0.0299f);    // 0x0056c028
static const sPoint TextBoxHeadSize(0.1104f, 0.1224f);      // 0x0056c2d8
static const sPoint TextBoxHeadOffset(0.0146f, 0.0182f);    // 0x0056c020
static const sPoint TextBoxTextOffset(0.01f, 0.02f);        // 0x0056c2d0
static const sPoint TextBoxArrowSize(0.0186f, 0.0221f);     // 0x0056bfd0
static const sPoint TextBoxArrowOffset(0.0f, 0.01f);        // 0x0056bfc8

// cTextBoxManager::cTextBoxManager(sInitTextBoxManager *)  (OG 0x00438e50, 0x2e bytes; PS2 0x00340780)
cTextBoxManager::cTextBoxManager(sInitTextBoxManager *init)
    : cObject(9, (sInitCObject *)init, 0)
{
    m_boxes[0] = 0;
}

// cTextBox::cTextBox(sInitTextBox *)  (OG 0x00437970, 0x75 bytes; PS2 0x0033eb70) -- a closed box with no
// speaker, no jibber and no overlays.
cTextBox::cTextBox(sInitCObject *init)
    : cObject(9, init, 0), m_active(0), m_npc(-1), m_jibberOnce(0), m_character(0), m_jibberPitch(1.0f),
      m_jibber(0), m_jibberIndex(-1), m_jibberTime(0.0f), m_extraString(0)
{
    int i;
    for (i = 0; i < 4; i++)
        m_strings[i] = 0;
    for (i = 0; i < 11; i++)
        m_overlays[i] = 0;
}

static const float LineHoldTime = 0.6f;      // 0x00530a08  [inferred]

// cTextBoxManager::GetDefaultTextBoxCharTime()  (OG 0x00439060, 7 bytes) — the default per-character
// reveal time (0.1s). PS2 returns the constant 0x3dcccccd.
float cTextBoxManager::GetDefaultTextBoxCharTime()
{
    return gTextBoxDefaultCharTime;
}

// cTextBoxManager::OverrideTextBoxCharTime(float)  (OG 0x00439050, 0x10 bytes) — push a char-time
// override into the managed text box (@+0x58) at field +0x18dc.
void cTextBoxManager::OverrideTextBoxCharTime(float t)
{
    m_boxes[0]->m_charTime = t;
}

// cTextBoxManager::~cTextBoxManager()  (OG 0x00438eb0, 0x0b bytes) — the vtable (0x00530a68) store + tail-call
// (jmp) of the cObject base dtor 0x004a2ed0 are what an empty dtor on a real cObject subclass emits. The ??_G
// scalar deleting dtor (OG 0x00438e90) is compiler-generated from the virtual dtor.
cTextBoxManager::~cTextBoxManager()
{
}

// cTextBox::~cTextBox()  (OG 0x00437a20, 0x0b bytes) — vtable 0x00530a10 store + jmp ~cObject, compiler-emitted
// from the empty body. ??_G (OG 0x00437a00) is compiler-generated.
cTextBox::~cTextBox()
{
}

// cTextBoxManager::ShutDownObject()  (OG 0x00438fa0, 0x2a bytes; PS2 0x00340a70) — run the cObject base
// shutdown, then, if the pooled cTextBox (@+0x58) exists, shut it down (vtable slot 7) and delete it
// (`delete` = null test + scalar deleting dtor, slot 0), then null the slot. The pointer is re-read per guard.
// SHAPE (byte-matched 2026-10-18): the null-store is INSIDE the outer guard -- with a null pointer the OG jumps
// straight to the epilogue (insn#5 jz +25 -> pop esi), it does not fall through the second test to the store.
void cTextBoxManager::ShutDownObject()
{
    cObject::ShutDownObject();
    if (m_boxes[0] != 0)
    {
        m_boxes[0]->ShutDownObject();       // virtual ShutDownObject (cTextBox 0x00437a50)
        delete m_boxes[0];
        m_boxes[0] = 0;
    }
}

// cTextBox::InitialiseObject()  (OG 0x00437a30, 0x15 bytes; PS2 0x0033ecf0) — run the cObject base init, then
// seed this box's per-character time with the default (0.1f, copied from the pooled float const).
void cTextBox::InitialiseObject()
{
    cObject::InitialiseObject();
    m_charTime = gTextBoxDefaultCharTime;
}

// cTextBox::ShutDownObject()  (OG 0x00437a50, 0x6d bytes; PS2 0x0033ed20, vtable slot 7) — free this box's owned
// UI resources, then run the cObject base shutdown: the 4 text strings @+0xb8..+0xac (walked backward), the extra
// text string @+0xa8, and the 11 overlays @+0xa4..+0x78 (walked backward). Each slot is Free()'d and nulled iff set.
void cTextBox::ShutDownObject()
{
    for (int i = 3; i >= 0; i--)
        if (m_strings[i]) { m_strings[i]->Free(); m_strings[i] = 0; }
    if (m_extraString) { m_extraString->Free(); m_extraString = 0; }
    for (i = 10; i >= 0; i--)
        if (m_overlays[i]) { m_overlays[i]->Free(); m_overlays[i] = 0; }
    cObject::ShutDownObject();
}

// cTextBoxManager::EndAllTextBoxes()  (OG 0x00439030, 0x0f bytes) -- if the pooled text box is active, tail-call
// its End() to tear it down. Body-confirmed vs PS2 EndAllTextBoxes (0x340b50).
void cTextBoxManager::EndAllTextBoxes()
{
    cTextBox *tb = m_boxes[0];
    if (tb->m_active != 0)
        tb->End();
}

// cTextBox::EndJibber()  (OG 0x00438c90, 0x1f bytes; PS2 0x340430) -- stop the jibber speech object: if present,
// StopSound (slot 14) then null it; always clear the jibber-active flag.
void cTextBox::EndJibber()
{
    cSoundEffect **j = &m_jibber;
    if (*j) {
        (*j)->StopSound();
        *j = 0;
    }
    m_jibberTime = 0.0f;
}

// cTextBox::CheckForDownPress()  (OG 0x00438be0, 0x5d bytes; PS2 0x003402d0) -- in a running game, non-zero
// once any human racer presses down.
int cTextBox::CheckForDownPress()
{
    if (gTheGameManager.m_gameMode != 0) {
        for (int i = 0; i < gpRaceData->m_numRacers; i++) {
            if (gpRaceData->m_players[i].m_control == 1 &&
                (((sEdgeControlData *)gpRaceData->m_racers[i]->GetEdgeControlData(0))->analog & 8) != 0)
                return 1;
        }
    }
    return 0;
}

// cTextBox::End()  (OG 0x00438540, 0x72 bytes; PS2 0x33fa90) -- fully tear the box down: clear the active flag
// (+0x58), stop the jibber via EndJibber(), then free this box's owned UI resources (4 text strings @+0xb8, the
// extra @+0xa8, 11 overlays @+0xa4, all walked backward and nulled iff set). Same free-loops as ShutDownObject.
void cTextBox::End()
{
    m_active = 0;
    EndJibber();
    for (int i = 3; i >= 0; i--)
        if (m_strings[i]) { m_strings[i]->Free(); m_strings[i] = 0; }
    if (m_extraString) { m_extraString->Free(); m_extraString = 0; }
    for (i = 10; i >= 0; i--)
        if (m_overlays[i]) { m_overlays[i]->Free(); m_overlays[i] = 0; }
}

// cTextBoxManager::StartTextBox(wstr, p1, p2, type, flags, a, b)  (OG 0x00438fd0, 0x57 bytes)
// Claim the first idle box in the pool @+0x58 (active flag @+0x58 == 0), open it via cTextBox::Begin
// with the caller's args, and hand back that box. Only one pooled box, so the scan runs at most once.
cTextBox *cTextBoxManager::StartTextBox(unsigned short *wstr, const void *p1, const void *p2,
                                    int type, int flags, int a, int b)
{
    cTextBox **pool = m_boxes;
    int i = 0;
    do {
        if ((*pool)->m_active == 0) {
            m_boxes[i]->Begin(wstr, *(const sPoint *)p1, *(const sPoint *)p2, type, flags, a, b);
            return m_boxes[i];
        }
        i++;
        pool++;
    } while (i < 1);
    return 0;
}

// cTextBox::CheckForButtonString(const unsigned short*, unsigned short*&)  (OG 0x00438ac0, 0x8e bytes;
// PS2 0x00340210) — check whether `text` begins with one of the 3 special button tokens; on a hit, look
// up the actual button string for this box's player (gpGameData->m_mappings[m_character], stride 0xac
// at +0xb4) via cSecondaryManager::GetButtonString and hand it back through `out`, returning how many
// characters of `text` the token consumed. Returns 0 when no token matches.
// The token table holds `char*` while the text is widechar, so each compare sign-extends the char and
// zero-extends the wide char (the OG's `movsx eax,al` against a zero-extended `mov cx,[esi]`).
// Body-confirmed vs PS2 0x340210.
int cTextBox::CheckForButtonString(const unsigned short *text, unsigned short *&out)
{
    static const char *SpecialStrings[3] = { "~~ACC", "~~BRK", "~~REV" };   // 0x00541b1c (PS2 SpecialStrings$2132)

    for (int i = 0; i < 3; i++) {
        const char *s = SpecialStrings[i];
        bool match = true;
        int n = 0;
        const unsigned short *p = text;
        while (*s) {
            n++;
            if (*s++ != *p++) {
                match = false;
                break;
            }
        }
        if (match) {
            out = gTheGameManager.GetSecondaryManager()->GetButtonString(gpGameData->m_mappings[m_character], i);
            return n;
        }
    }
    return 0;
}

// cTextBox::Begin(unsigned short *, const sPoint &, const sPoint &, int, eTextBoxJibberFlags, int, int)  (OG 0x00437dc0,
// 0x77a bytes; PS2 0x0033f190) -- open the box: nine overlays for the frame, the speaker's face and name, the arrow, and the
// text split into lines. A size without a height makes the box as high as its text. Speakers 61 and 62 are the two players.
void cTextBox::Begin(unsigned short *text, const sPoint &position, const sPoint &size, int npc, int jibberFlags,
                     int maxLines, int character)
{
    cOverlayTextureManager *textures = gTheGameManager.m_overlayTextureMgr;
    sPoint boxSize = size;
    m_active = 1;
    m_npc = npc;
    m_jibberOnce = 0;
    m_npcType = jibberFlags;
    m_character = character;
    m_lineTime = 0.0f;
    m_lineDuration = 0.0f;
    m_position = position;
    m_maxLines = maxLines;
    m_nextLine = 0;
    m_currentString = -1;
    m_jibberIndex = -1;

    sOverlayProps props;
    props.corner[0] = sPoint(0.0f, 0.0f);
    props.corner[1] = TextBoxCornerSize;
    props.i44 = 7;
    int i;
    for (i = 0; i < 9; i++) {
        props.texture = textures->m_tex[40 + i];
        if (m_overlays[i] == 0)
            m_overlays[i] = gOverlayManager.GetOverlay(props);
        m_overlays[i]->SetLayer(5);
    }
    if (m_overlays[9] == 0)
        m_overlays[9] = gOverlayManager.GetOverlay(props);
    m_overlays[9]->SetLayer(6);
    props.texture = textures->m_tex[49];
    if (m_overlays[10] == 0)
        m_overlays[10] = gOverlayManager.GetOverlay(props);
    m_overlays[10]->SetLayer(6);

    sTextStringProps textProps;
    textProps.font = (cFont *)gTheGameManager.m_fontMgr->m_fonts[0];
    textProps.layer = 6;
    if (m_extraString == 0)
        m_extraString = gOverlayManager.GetTextString(textProps, -1);
    for (i = 0; i < 4; i++) {
        if (m_strings[i] == 0)
            m_strings[i] = gOverlayManager.GetTextString(textProps, -1);
    }

    float height = SplitUpText(text, boxSize);
    height += TextBoxArrowSize.y + TextBoxArrowOffset.y;
    float minHeight = TextBoxHeadOffset.y * 2.0f + TextBoxHeadSize.y;
    if (height < minHeight)
        height = minHeight;
    if (boxSize.y <= 0.0f)
        boxSize.y = height;

    sPoint namePosition = m_position;
    namePosition.x += TextBoxHeadSize.x + TextBoxHeadOffset.x;
    namePosition += TextBoxTextOffset;
    if (npc != 61 && npc != 62) {
        m_extraString->SetText(NPCInfo[npc].field_00, 0, 0.0f);
    } else {
        unsigned char name[8];
        strcpy((char *)name, npc == 61 ? "~~1UP" : "~~2UP");
        m_extraString->SetText(name, 0, 0.0f);
    }
    m_extraString->SetPosition(namePosition, -1);
    m_extraString->SetColour(NiceRedColour);

    int face;
    if (npc != 61 && npc != 62)
        face = NPCInfo[npc].field_04;
    else
        face = textures->GetPlayerFaceIndex(&gpRaceData->m_players[npc - 61].m_character);
    if (face == -1) {
        m_overlays[9]->SetVisibility(0);
    } else {
        sPoint headSize = TextBoxHeadSize;
        sPoint headPosition = position;
        headPosition += TextBoxHeadOffset;
        m_overlays[9]->SetTexture(gTheGameManager.m_overlayTextureMgr->m_tex[face]);
        m_overlays[9]->SetPosition(headPosition);
        m_overlays[9]->SetSize(headSize);
    }

    // The corners.
    sPoint partPosition, partSize;
    partPosition = position;
    m_overlays[0]->SetPosition(partPosition);
    partPosition.x += boxSize.x - TextBoxCornerSize.x;
    m_overlays[1]->SetPosition(partPosition);
    partPosition.y += boxSize.y - TextBoxCornerSize.y;
    m_overlays[2]->SetPosition(partPosition);
    partPosition.x = position.x;
    m_overlays[3]->SetPosition(partPosition);

    // The top and the bottom.
    partSize.x = boxSize.x - (TextBoxCornerSize.x + TextBoxCornerSize.x);
    partSize.y = TextBoxCornerSize.y;
    partPosition = position;
    partPosition.x += TextBoxCornerSize.x;
    m_overlays[4]->SetPosition(partPosition);
    m_overlays[4]->SetSize(partSize);
    partPosition.y += boxSize.y - TextBoxCornerSize.y;
    m_overlays[6]->SetPosition(partPosition);
    m_overlays[6]->SetSize(partSize);

    // The left and the right side.
    partSize.x = TextBoxCornerSize.x;
    partSize.y = boxSize.y - (TextBoxCornerSize.y + TextBoxCornerSize.y);
    partPosition = position;
    partPosition.y += TextBoxCornerSize.y;
    m_overlays[7]->SetPosition(partPosition);
    m_overlays[7]->SetSize(partSize);
    partPosition.x += boxSize.x - TextBoxCornerSize.x;
    m_overlays[5]->SetPosition(partPosition);
    m_overlays[5]->SetSize(partSize);

    // The middle.
    partSize.x = boxSize.x - (TextBoxCornerSize.x + TextBoxCornerSize.x);
    partSize.y = boxSize.y - (TextBoxCornerSize.y + TextBoxCornerSize.y);
    partPosition = position;
    partPosition += TextBoxCornerSize;
    m_overlays[8]->SetPosition(partPosition);
    m_overlays[8]->SetSize(partSize);

    sPoint arrowPosition, arrowSize;
    arrowPosition = position;
    arrowSize = TextBoxArrowSize;
    arrowPosition.x += (boxSize.x - TextBoxArrowSize.x) * 0.5f;
    arrowPosition.x += TextBoxArrowOffset.x;
    arrowPosition.y += boxSize.y - TextBoxArrowSize.y - TextBoxArrowOffset.y;
    m_overlays[10]->SetPosition(arrowPosition);
    m_overlays[10]->SetSize(arrowSize);
    StartJibber();
}

// cTextBox::SplitUpText(unsigned short *, const sPoint &)  (OG 0x004385c0, 0x378; PS2
// SplitUpText__8cTextBoxFPUsRC6sPoint 0x33fb50) -- body-confirmed. Word-wrap `text` into the box's line
// array (+0xc0, up to 0x18 lines of 0x100 bytes) and return the height the wrapped text needs.
//
// The source text is streamed through a 0x100-wide chunk buffer (CopyOverText refills it), so the scan
// pointer can run off the end mid-word and has to be topped up. Two escapes interrupt the scan and are
// handled by REDIRECTING the read pointer at a substitution string and remembering where to resume:
//   * "XXX"  -> the current character's name (gpGameData table, stride 0x14, wide name at +4)
//   * '~...' -> a controller-button glyph string, via CheckForButtonString
// While redirected (`inButton`) the chunk is NOT refilled and a NUL means "end of substitution, resume",
// not "end of text" -- which is why both of those tests are guarded by the flag.
//
// Words accumulate into Word and are flushed to the current line on a space or a forced break; the
// break test compares the running LINE width against the available width while the WORD still fits, so a
// word too long to ever fit is not spun on forever.
float cTextBox::SplitUpText(unsigned short *text, const sPoint &size)
{
    if (text == 0)
        return 0.0f;

    float maxWidth = size.x - TextBoxTextOffset.x * 2.0f - TextBoxHeadOffset.x - TextBoxHeadSize.x;
    cFont *font = (cFont *)gTheGameManager.m_fontMgr->m_fonts[0];
    float lineHeight = font->charHeight * font->scaleY + g_tbLineGap;
    float spaceWidth = font->spaceWidth * font->scaleX;

    static unsigned short CharBuffer[256];   // 0x0056c030
    static unsigned short Word[32];   // 0x0056bfd8
    int consumed, written;
    CopyOverText(text, CharBuffer, 0x100, consumed, written);

    int numWords = 0;
    m_numLines = 0;
    unsigned short *next = text + consumed;
    unsigned short *line = m_lines[0];
    unsigned short *word = Word;
    unsigned short *from = CharBuffer;
    float lineWidth = 0.0f;
    float wordWidth = 0.0f;
    float charWidth = 0.0f;
    unsigned short *resume = 0;
    int inserted = 0;    // reading a name or a button string instead of the text
    int newLine = 0;
    int done = 0;
    while (!done) {
        if (from[0] == 'X' && from[1] == 'X' && from[2] == 'X' && !inserted) {
            resume = from + 3;
            inserted = 1;
            from = gpGameData->m_names[m_character].name;
        } else {
            if (*from == '~' && !inserted) {
                unsigned short *button = 0;
                int length = CheckForButtonString(from, button);
                if (length != 0) {
                    inserted = 1;
                    resume = from + length;
                    from = button;
                    continue;
                }
            }
            if (*from == 0) {
                if (inserted == 1) {
                    from = resume;
                    inserted = 0;
                    continue;
                }
                done = 1;
                newLine = 1;
            } else if (*from == '\\' && from[1] == 'n') {
                newLine = 1;
                from += 2;
            } else if (*from == '\n') {
                from++;
            }

            if (*from == ' ' || newLine == 1) {
                if (numWords > 0)
                    *line++ = ' ';
                *word = 0;
                unsigned short *copy = Word;
                while (1) {
                    if (*copy == 0)
                        break;
                    *line++ = *copy++;
                }
                lineWidth += spaceWidth;
                word = Word;
                numWords++;
                wordWidth = 0.0f;
            } else {
                if (*from == '_' || *from == '\n')
                    *from = ' ';
                int length = 1;
                if (font->GetCharacterWidth(from, length, charWidth)) {
                    wordWidth += charWidth;
                    lineWidth += charWidth;
                    if (lineWidth > maxWidth && wordWidth <= maxWidth)
                        newLine = 1;
                }
                for (int i = 0; i < length; i++)
                    *word++ = *from++;
                from--;
            }

            if (newLine == 1) {
                if (m_numLines < 0x18) {
                    *line = 0;
                    m_numLines++;
                    line = m_lines[m_numLines];
                    lineWidth = wordWidth;
                    numWords = 0;
                    newLine = 0;
                } else {
                    done = 1;
                }
            }
            from++;
            if (from - CharBuffer >= written && !done && !inserted) {
                CopyOverText(next, CharBuffer, 0x100, consumed, written);
                from = CharBuffer;
                next += consumed;
            }
        }
    }

    int lines = m_numLines;
    if (lines > m_maxLines)
        lines = m_maxLines;
    return (lines + 1) * lineHeight + TextBoxTextOffset.y;
}

#include <stdio.h>
extern void *operator new(unsigned int size);                      // engine op-new wrapper (OG 0x004a4190)
inline void *operator new(unsigned int, void *p) { return p; }     // placement new

// The runtime-filled .data owner-name buffer at 0x00553888 — NOT a string literal. The same buffer is passed
// by cCheckPointSupervisor::InitialiseObject 0x004bc050 and the two Race*.cpp InitialiseObjects.

// cTextBoxManager::InitialiseObject()  (OG 0x00438ec0, 0xe0 bytes; vtable slot 4) — first time through, build
// the pooled cTextBox into +0x58 from an sInitCObject descriptor named "Text Box 0", run its own
// InitialiseObject (vtable slot 4) and mark it with flag 0x400000; then the cObject base init.
//
// SIZE 0xe0 RE-DERIVED AND CONFIRMED CORRECT: `ret` at 0x00438f9f and cTextBoxManager::ShutDownObject starts
// immediately at 0x00438fa0 — NO padding at all, so the usual "scan to the `90` run" rule gives nothing here;
// the next tracked function's address is what closes it.
//
// FOURTH INSTANCE OF THE sInitCObject SHAPE (13p cCheckPointSupervisor, 13q cStartOfRace + cRaceManager).
// Two things are new, and the second one was NOT guessable from the listing:
//
// (1) THE NAME IS OVERWRITTEN. The descriptor is built with the placeholder "NoName", copied, and then the
//     copy's `name` member is replaced by a String24 built from a sprintf'd "Text Box %d". The third String24
//     ctor call and the fourth `rep movsd` are that replacement, not a third string in the descriptor.
//
// (2) **THE BODY IS A LOOP WITH A CONSTANT TRIP COUNT OF ONE**, which VC6 folds into straight-line code:
//     the back edge is gone and `i` is constant-folded into the sprintf argument (`push 0`) and into the
//     +0x58 store. The PS2 twin 0x340860 shows it plainly as `do { ... } while (i < 1)` over a pool slot,
//     with `this` advancing by 4 per iteration. WITHOUT the loop this function cannot be matched: the frame
//     is 0x98 = 24 + 24 + 0x34 + 0x34 with NO room for the scratch buffer or the third String24, because
//     both are LOOP-BODY locals that VC6 packs onto the two dead descriptor temporaries at +0x10 and +0x28.
//     Three straight-line spellings were tried first and all came out one or two 24-byte slots too large
//     (0xb0 / 0xb0 / 0x94); the packing is a consequence of scope, not something a cast can spell.
//
// THE ORACLE NAMES THE CTOR PARAMETER `sInitTextBox`, NOT sInitCObject: the twin calls
// __ct__8cTextBoxFP12sInitTextBox. The layout is identical (0x34 = int + two String24) and this TU builds it
// with sInitCObject, which is what makes the codegen right; whether sInitTextBox is a derived class, a
// typedef, or a separate declaration of the same shape is UNRESOLVED. Recorded rather than guessed.
void cTextBoxManager::InitialiseObject()
{
    if (!m_State.flag23) {
        sInitCObject init(2, String24("NoName"), String24(""));
        sInitCObject arg = init;
        for (int i = 0; i < 1; i++) {
            char buf[20];
            sprintf(buf, "Text Box %d", i);
            arg.name = String24(buf);
            m_boxes[i] = new cTextBox(&arg);
            m_boxes[i]->InitialiseObject();   // virtual InitialiseObject (cTextBox 0x00437a30)
            m_boxes[i]->m_State.SetFlag22(1);
        }
    }
    cObject::InitialiseObject();                      // cObject::InitialiseObject 0x004a2f10
}

// cTextBox::SetTextSpeed(float)  (OG 0x00438b50, 0x86 bytes) -- scale the jibber's pitch and the typewriter time per
// character. Speed 0 leaves the text standing.
void cTextBox::SetTextSpeed(float f)
{
    m_jibberPitch = f;
    if (m_jibber)
        m_jibber->SetPitch(f == 0.0f ? 1.0f : f);
    for (int i = 0; i < 4; i++) {
        if (m_strings[i])
            m_strings[i]->props.charPeriod = f == 0.0f ? FLT_MAX : m_charTime / f;
    }
}

// cTextBoxManager::SetTextSpeed(float)  (OG 0x00439040, 0x10; PS2 SetTextSpeed__15cTextBoxManagerFf
// 0x00340ba0) -- a PURE FORWARDER: hand the speed straight to the pooled cTextBox at +0x58.
//
// SIZE CORRECTED THIS TICK, 0xd -> 0x10. The row carried 0xd, which stops one instruction short: four
// instructions (mov eax,[esp+4] / mov ecx,[ecx+88] / push eax / call) sum to exactly 0xd, and a
// __thiscall taking one stack argument CANNOT end on a `call` -- it still owes its own `ret 4`. That
// `c2 04 00` sits at 0x0043904d, and the already-rowed OverrideTextBoxCharTime starts at 0x00439050,
// so the extent is exactly 0x10 with NO padding (the row also claimed three 0x90 bytes; there are none).
//
// The callee is a DIRECT call, not a vcall, so it is declared non-virtually (cTextBox::SetTextSpeed). The 14x PS2/PC
// size ratio the row flags as its weak point is explained by exactly this: the PS2 side does the work
// this forwarder delegates.
void cTextBoxManager::SetTextSpeed(float f)
{
    m_boxes[0]->SetTextSpeed(f);
}

// --- cTextBox::GetRandomJibber(int, int&)  (OG 0x00438d60, 0xe5 bytes) -------------------------
// PS2 GetRandomJibber__8cTextBoxFiRi @0x003405f0 (LR2.MAP:4366 symbol row + LR2.MAP:18660 .text row,
// owner Text Box.cpp, PS2 size 0x188). Picks the jibber sound for NPC index `idx`, sprintf's a
// "<Name><n>" key, and hands it to the sound manager's slot 17; THAT vcall's EAX IS the return.
//
// The views below are TU-local externs over .data addresses (link gaps, the documented per-TU
// convention). None of them is a new definition.
#include "Random.h"          // cRandomWrapper::GetRandomWrapper 0x004b99b0 -- the draw is INLINED here

// JibberInfo at 0x005436e0 -- 6 records x 12 bytes {count, fmtName, altName}. The 6-record BOUND is
// ORACLE-ATTESTED: LR2.MAP:20701 `00382BE0 00000048 .data JibberInfo (NPC.cpp)`, 0x48 = 72 = 6*12, so the
// dword triple at 0x00543728 is NOT a 7th record. Measured rows: 0 Berg, 1 GenFemale, 2 GenMale,
// 3 Martian, 4 Warrior, 5 Angry.
// THE STRIDE-12 STRUCT VIEW IS LOAD-BEARING FOR THE BYTES: the OG folds the index once into
// `lea edi,[eax+eax*2] / shl edi,2` and then reads [edi+disp] for BOTH the count (+0) and the fmtName
// (+4). Indexing a flat `void *[18]` view of the same address (the former NPCText.cpp alias) instead
// emits `imul`/SIB-scaled forms and misaligns the whole block. UNIQUE extern name because the type --
// and therefore the mangled symbol -- genuinely differs from that flat view.
#include "NPC.h"   // sJibberInfo / gJibberInfo (0x005436e0, LR2.MAP `JibberInfo`, NPC.cpp)
#include "RaceData.h"   // sRaceData *gpRaceData @0x0053e3c0 (canonical, PS2-attested layout)
#include "NPCText.h"               // g_npcTextMgr @0x00554490 -- the sound OWNER arg of the slot-17 vcall


// FRAME: exactly ONE local. `sub esp,0x18` and the String24 lives at T-0x1c = [esp+0xc] after the three
// prologue pushes plus the late `push ebx`; a1 = [esp+0x28], a2 = [esp+0x2c]. `this` is ESI only until the
// join at 0x00438dbd, where ESI is REASSIGNED to a2, so `this` dies after its single +0x64 read and `io`
// is re-read from memory at every use (3 loads + 1 store, NEVER cached). ONE epilogue; the `type == 2` arm
// is a FORCED TABLE INDEX (`b805000000 mov eax,5` + `eb3a jmp`), not a return. No x87 anywhere, and zero
// F7: there is NO division and NO modulo in this function.
cSoundEffect *cTextBox::GetRandomJibber(int idx, int &io)
{
    cSoundInterface *snd = cSoundInterface::GetSoundSystem(1);

    // Which JibberInfo record: an angry override; a per-NPC GENDER pick for the two special ids; else the
    // NPC's stored jibber bit. The 61/62 arm folds to `gpRaceData + idx*0x344 - 0xc3b4`, which IS
    // `(idx - 0x3d)*0x344 + 0x380` = session record (idx-61) field +0x3C, NULL-TESTED: null -> 1
    // (JibberGenFemale), non-null -> 2 (JibberGenMale). The stored jibberBit 2 at ids 61/62 is
    // deliberately OVERRIDDEN by this branch -- that is the whole point of it.
    int jib;
    if (m_npcType == 2) {
        jib = 5;                                              // JibberAngry
    } else if (idx == 61 || idx == 62) {
        jib = 1 + (gpRaceData->m_players[idx - 61].m_characterId != 0);
    } else {
        jib = NPCInfo[idx].jibberBit;
    }

    // Count, minus one when the caller supplied a floor so the re-roll cannot land on the same index.
    int count = gJibberInfo[jib].count;
    if (io >= 0)
        count--;

    // The draw, INLINED from the shared pool -- GetRandomWrapper() only returns the pool pointer.
    // Stream b1 (@+0x34, the 0xc-byte short stream {multiplier +0, increment +4, STATE +8}).
    // NO MODULO: a `%`, a logical final shift or an unsigned multiply is a BEHAVIOUR change.
    cRandqUINT32 *b1 = &cRandomWrapper::GetRandomWrapper()->b1;
    b1->m_state = b1->m_state * b1->m_mult + b1->m_inc;
    int v = (int)((b1->m_state >> 8) * count) >> 24;

    // ... and bump past the floor the caller gave us. Both this and the `count-1` above RE-READ io; the
    // store is the only write to it.
    if (io >= 0 && v >= io)
        v++;
    io = v;

    String24 name;
    sprintf(name.d, "%s%d", gJibberInfo[jib].fmtName, io + 1);
    void *owner = gTheGameManager.m_npcTextMgr;
    return snd->SfxGetSound(owner, &name);
}

// cTextBox::StartJibber()  (OG 0x00438c40, 0x47 bytes; PS2 0x00340380) -- replace the running jibber with a new
// random one, if the speaker has any.
void cTextBox::StartJibber()
{
    EndJibber();
    if (m_npcType != 1 && m_npc > -1 && NPCInfo[m_npc].jibberBit != -1) {
        m_jibber = GetRandomJibber(m_npc, m_jibberIndex);
        m_jibber->SetPitch(m_jibberPitch);
        m_jibber->StartSound();
    }
}

// cTextBox::UpdateJibber(float)  (OG 0x00438cb0, 0xa8 bytes; PS2 0x00340480) -- every 0.05s see whether the
// jibber has finished playing, and if so follow it with another one.
void cTextBox::UpdateJibber(float dt)
{
    if (m_npcType != 1 && m_npc > -1 && NPCInfo[m_npc].jibberBit != -1) {
        if (m_jibber != 0) {
            m_jibberTime += dt;
            if (m_jibberTime < 0.05f)
                return;
            cSoundInterface *snd = cSoundInterface::GetSoundSystem(1);
            int index = m_jibber->GetSoundIndex();
            if (snd->GetSoundStatus(index) != 0)
                return;
            EndJibber();
        }
        if (m_jibberOnce == 0) {
            m_jibber = GetRandomJibber(m_npc, m_jibberIndex);
            m_jibber->SetPitch(m_jibberPitch);
            m_jibber->StartSound();
        }
    } else {
        EndJibber();
    }
}

// cTextBox::CopyOverText(unsigned short *, unsigned short *, int, int &, int &)  (OG 0x00438940, 0x174 bytes;
// PS2 0x0033ffd0) -- copy the next chunk of `src`, expanding special strings and keeping the code of a special
// icon in one piece. Past the soft limit the copy goes on, uncounted, until it is out of the special one or at
// the hard limit.
void cTextBox::CopyOverText(unsigned short *src, unsigned short *dst, int max, int &consumed, int &written)
{
    unsigned short *p = dst;
    unsigned short *s = src;
    int softLimit = max - (max >> 2);
    int hardLimit = softLimit + 0x10;
    if (hardLimit >= max)
        hardLimit = max - 1;

    consumed = 0;
    written = 0;
    unsigned short *resume;
    int len;
    int iconLeft = 0;
    int inSpecial = 0;
    int full = 0;
    cSpecialCharManager *specialChars = gOverlayManager.specialMgr;

    for (;;) {
        if (inSpecial) {
            if (iconLeft > 0) {
                iconLeft--;
                if (iconLeft == 0)
                    inSpecial = 0;
            } else if (*s == 0) {
                s = resume;
                inSpecial = 0;
            }
        } else if (*s == 0) {
            break;
        }

        if (!inSpecial && specialChars != 0) {
            if (specialChars->IsCharASpecialCharIcon(s, len)) {
                inSpecial = 1;
                iconLeft = len;
                if (!full)
                    consumed += len;
            } else {
                static unsigned short CharBuffer[64];   // 0x0056c234
                unsigned short *out = CharBuffer;
                if (specialChars->IsCharASpecialCharString(s, len, out)) {
                    inSpecial = 1;
                    *out = 0;
                    resume = s + len;
                    s = CharBuffer;
                    if (!full)
                        consumed += len;
                }
            }
        }

        *p++ = *s++;
        if (full) {
            if (!inSpecial && p - dst > hardLimit)
                break;
        } else {
            if (!inSpecial)
                consumed++;
            written++;
            if (!inSpecial && written > softLimit)
                full = 1;
        }
    }
    *p = 0;
}


// cTextBox::UpdateObject(float)  (OG 0x00437ac0, 0x2fa bytes) -- spell the text out line by line: when a line has had
// its time, move the older ones up and start the next one in the row below. The arrow blinks while lines remain.
int cTextBox::UpdateObject(float dt)
{
    if (m_active == 0)
        return 0;
    UpdateJibber(dt);
    if (m_jibberOnce != 0)
        return 0;

    m_lineTime += dt * m_jibberPitch;
    if (m_lineTime >= LineHoldTime && CheckForDownPress() != 0) {
        m_lineTime = 0.0f;
        m_lineDuration = 0.0f;
    }
    if (m_nextLine >= m_numLines && m_lineTime >= m_lineDuration) {
        m_jibberOnce = 1;
        m_charTime = gTextBoxDefaultCharTime;
        return 1;
    }

    if (m_lineTime >= m_lineDuration) {
        int current = (m_currentString + 1) % m_maxLines;
        int i;
        sPoint position;
        m_lineTime -= m_lineDuration;
        cFont *font = gTheGameManager.m_fontMgr->m_fonts[0];
        float lineHeight = font->charHeight * font->scaleY + g_tbLineGap;
        for (i = 1; i < m_maxLines; i++) {
            int line = m_nextLine - i;
            if (line < 0)
                break;
            int slot = current - i;
            if (slot < 0)
                slot += m_maxLines;
            m_strings[slot]->SetText(m_lines[line], 0, 0.0f);
        }
        if (m_nextLine >= m_maxLines) {
            for (i = 0; i < m_maxLines; i++) {
                if (i != current) {
                    position = sPoint(0.0f, -lineHeight);
                    m_strings[i]->MovePosition(position);
                }
            }
        }
        int row = m_nextLine;
        if (row > m_maxLines - 1)
            row = m_maxLines - 1;
        position = m_position;
        position.x += TextBoxHeadSize.x + TextBoxHeadOffset.x;
        position += TextBoxTextOffset;
        position.y = (row + 1) * lineHeight + position.y;
        m_strings[current]->SetPosition(position, -1);
        m_strings[current]->SetText(m_lines[m_nextLine], 0, 0.0f);
        m_lineDuration = m_strings[current]->GetNumChars() * m_charTime;
        m_strings[current]->SetText(m_lines[m_nextLine], 0x10, m_charTime / m_jibberPitch);
        m_currentString = current;
        m_nextLine++;
        if (m_nextLine >= m_numLines)
            m_overlays[10]->SetVisibility(0);
    }
    if (m_nextLine < m_numLines) {
        if (((int)(m_lineTime * 100.0f) & 0x7f) < 0x40)
            m_overlays[10]->SetVisibility(1);
        else
            m_overlays[10]->SetVisibility(0);
    }
    return 1;
}
