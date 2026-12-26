// NetworkHelper.cpp -- cKeyboardBuffer (+ cChatHandler) from Network Helper.cpp (LR2, PC).
// Fresh TU picked from pick_next_tu 0x494fb0 (leaf-dense). PS2 oracle: Network Helper.cpp, classes
// cKeyboardBuffer (WriteChar/ReadChar/ClearBuffer/ctor/dtor) + cChatHandler. cKeyboardBuffer is a
// lock-guarded circular queue of 0x40 widechars used to buffer typed characters. Backend base.
//
// cKeyboardBuffer (0x8c bytes): u16 m_buffer[0x40] @+0x00 | int m_head(write) @+0x80 |
//   int m_tail(read) @+0x84 | int m_lock(reentrancy guard) @+0x88.

#include "NetworkHelper.h"   // cKeyboardBuffer / cChatHandler / cPacketTracker (promoted 27.11.2026)
#include "PS2Network.h"      // gpNetworkManager (UpdateTrackers: GetMessageStatus)
#include "MathsConstants.h"
#include "RaceStartConstants.h"
#include "GameControl.h"          // gTheGameManager.m_networkControl (AddMyLine)
#include "NetworkControl.h"
#include "NetMessages.h"

#include <string.h>

// PS2 0x00305e00, empty: folded onto 0x00479030.
cKeyboardBuffer::~cKeyboardBuffer()
{
}

// cKeyboardBuffer::ClearBuffer()  (OG FUN_00495010, 0x0d bytes) -- wipe the ring storage (rep stosd).
// Kept out-of-line so the ctor calls it, matching the OG.
void cKeyboardBuffer::ClearBuffer()
{
    memset(m_buffer, 0, sizeof(m_buffer));
}

// cKeyboardBuffer::cKeyboardBuffer()  (OG FUN_00494f20, 0x20 bytes) -- reset indices, clear storage.
cKeyboardBuffer::cKeyboardBuffer()
{
    m_head = 0;
    m_tail = 0;
    m_lock = 0;
    ClearBuffer();
}

// ---- cChatHandler (same .obj): an edit line + a 10-line circular chat-log ----------------------
// Edit line @+0x00 (0x18 widechars) + m_editState @+0x30; 10 chat lines @+0x34 (0x1a widechars, stride
// 0x34); m_curLine (write cursor) @+0x23c; a flag @+0x244; the embedded cKeyboardBuffer @+0x24c.
// The struct now lives in include/NetworkHelper.h (embedded in cNetworkControl @+0xb74).

// cChatHandler::GetEditLine(int&)  (OG FUN_00495130, 0x16 bytes) -- report whether the edit line still
// has room (< 0x12 chars) via the out-param, and return the edit-line buffer (== this).
unsigned short *cChatHandler::GetEditLine(int &valid)
{
    valid = (m_editState < 0x12);
    return m_edit;
}

// cChatHandler::ScrollEmUp()  (OG 0x004950c0, 0x3e bytes) -- LR2.MAP lists the name as unused code of this file.
// Bump the write cursor (mod 10) and blank the line it now points at.
void cChatHandler::ScrollEmUp()
{
    m_curLine = m_curLine + 1;
    if (m_curLine == 10)
        m_curLine = 0;
    for (int j = 0; j < 0x18; j++)
        m_lines[m_curLine][j] = 0;
}

// cChatHandler::ClearEditLine()  (OG FUN_00495060, 0x1d bytes) -- wipe the edit line, raise flag.
void cChatHandler::ClearEditLine()
{
    memset(m_edit, 0, sizeof(m_edit));
    m_editState = 0;
    m_flag244 = 1;
}

// cChatHandler::ClearLines()  (OG FUN_00495080, 0x36 bytes) -- wipe all 10 chat lines, reset cursor.
void cChatHandler::ClearLines()
{
    for (int i = 0; i < 10; i++)
        memset(m_lines[i], 0, 0x30);
    m_curLine = 9;
    m_flag244 = 1;
}

// cChatHandler::cChatHandler()  (OG FUN_00495020, 0x34 bytes) -- construct the keyboard, clear state.
// The two field stores go in the init list so they precede the embedded cKeyboardBuffer member ctor
// (declaration order), matching the OG's store / sub-ctor / clear sequence.
cChatHandler::cChatHandler()
    : m_curLine(0), m_flag244(1)
{
    ClearEditLine();
    ClearLines();
}

// cChatHandler::GetChatLine(int)  (OG FUN_00495100, 0x24 bytes)
// Return the n-th chat line relative to the current write cursor (wrapping over the 10-line ring).
unsigned short *cChatHandler::GetChatLine(int n)
{
    int idx = m_curLine + n + 1;
    if (idx >= 10)
        idx -= 10;
    return m_lines[idx];
}

// cKeyboardBuffer::WriteChar(unsigned short)  (OG FUN_00494f40, 0x64 bytes)
// Push a char at the head unless the buffer is locked or full (head+1 == tail).
void cKeyboardBuffer::WriteChar(unsigned short ch)
{
    if (m_lock == 0) {
        int next = m_head + 1;
        if (next == 0x40)
            next = 0;
        if (next != m_tail) {
            m_lock = 1;
            m_buffer[m_head] = ch;
            m_head = m_head + 1;
            if (m_head == 0x40)
                m_head = 0;
            m_lock = 0;
        }
    }
}

// cKeyboardBuffer::ReadChar()  (OG FUN_00494fb0, 0x51 bytes)
// Pop a char from the tail; 0 when empty or locked. Returns a widechar (only AX is meaningful).
unsigned short cKeyboardBuffer::ReadChar()
{
    if (m_head == m_tail)
        return 0;
    if (m_lock != 0)
        return 0;
    m_lock = 1;
    unsigned short ch = m_buffer[m_tail];
    m_tail = m_tail + 1;
    if (m_tail == 0x40)
        m_tail = 0;
    m_lock = 0;
    return ch;
}

// cPacketTracker -- a pool of 0x80 packet trackers (4-byte entries @+0x00..+0x200) with a parallel byte
// in-use flag array @+0x200. Struct in include/NetworkHelper.h (embedded in cNetworkControl @+0x2804).

// cPacketTracker::GetTracker()  (OG 0x00495360, 0x24 bytes; PS2 0x00306380) — find the first free slot
// (flag byte @+0x200+i == 0), mark it in use, and return the address of its 4-byte tracker entry
// (this + i*4); return 0 if the pool is full (all 0x80 flags set). Body-confirmed vs PS2 0x306380.
unsigned int *cPacketTracker::GetTracker()
{
    for (int i = 0; i < 0x80; i++) {
        if (m_inUse[i] == 0) {
            m_inUse[i] = 1;
            return &m_trackers[i];
        }
    }
    // Port: retail returns 0, and every caller writes to it. 128 messages in one step are possible now that there are answers.
    return &m_trackers[0x7f];
}

// cPacketTracker::UpdateTrackers()  (OG 0x00495390, 0x4d bytes; PS2 0x003063c0) -- free every in-use tracker
// whose message the network manager reports past status 1 (GetMessageStatus).
void cPacketTracker::UpdateTrackers()
{
    for (int i = 0; i < 0x80; i++) {
        if (m_inUse[i] != 0 && gpNetworkManager->GetMessageStatus(m_trackers[i]) > 1) {
            m_inUse[i] = 0;
        }
    }
}

// cChatHandler::Update()  (OG 0x004952b0, 0x8c; PS2 Update__12cChatHandlerFv @0x306240) -- drain every
// character the keyboard buffer has queued and apply it to the edit line.
//
// The PC OUTLINES the buffer read into cKeyboardBuffer::ReadChar; the PS2 twin inlines the whole
// head/tail/lock dance, which is why the twin's body looks far more tangled than this one. A 0 means the
// buffer handed back nothing (it was locked), backspace rubs out one character, CR or LF commits the line,
// and anything else appends while the line has room.
void cChatHandler::Update()
{
    // The keyboard sub-object's address is computed ONCE into a local (`lea edi,[esi+588]`) and reused as
    // the `this` of every ReadChar call.
    cKeyboardBuffer *kb = &m_keyboard;
    if (kb->m_head != kb->m_tail) {
        do {
            unsigned short ch = kb->ReadChar();
            // CR/LF is written FIRST: MSVC lays the case blocks out in source order, and the OG emits the
            // AddMyLine block immediately after the jump table.
            switch (ch) {
            case 10:
            case 13:
                AddMyLine();
                break;
            case 0:
                break;
            case 27:        // port: gives up the line; in retail the menu stays locked until the enter key
                ClearEditLine();
                m_flag244 = 1;
                gTheGameManager.m_networkControl->m_unk2a84 = 0;
                break;
            case 8:
                if (m_editState > 0) {
                    m_editState = m_editState - 1;
                    m_edit[m_editState] = 0;
                    m_flag244 = 1;
                }
                break;
            default:
                if (m_editState < 0x12) {
                    m_edit[m_editState] = CleanNetLetter(ch);       // port: retail looks up any letter in the font
                    m_editState = m_editState + 1;
                    m_flag244 = 1;
                }
                break;
            }
        } while (kb->m_head != kb->m_tail);
    }
}

// cChatHandler::AddMyLine()  (OG 0x00495150, 0x160 bytes; PS2 0x00305fd0) -- put the edit line into the chat log
// behind the first three letters of the local player's name, and send the same line to the other players.
void cChatHandler::AddMyLine()
{
    gTheGameManager.m_networkControl->m_unk2a84 = 0;
    if (m_edit[0] != 0) {
        cNetworkControl *network = gTheGameManager.m_networkControl;
        unsigned int tracker;
        sPacket_ChatMessage msg;
        msg.type = NET_MESSAGE_CHAT;
        sPlayerName *name = network->FindPlayerName(m_myPlayerId);
        ScrollEmUp();
        m_lines[m_curLine][0] = msg.text[0] = name->name[0];
        m_lines[m_curLine][1] = msg.text[1] = name->name[1];
        m_lines[m_curLine][2] = msg.text[2] = name->name[2];
        m_lines[m_curLine][3] = msg.text[3] = ':';
        m_lines[m_curLine][4] = msg.text[4] = ' ';
        for (int i = 0; i < 0x13; i++) {
            m_lines[m_curLine][i + 5] = m_edit[i];
            msg.text[i + 5] = m_edit[i];
        }
        gpNetworkManager->TransmitMessage((unsigned char *)&msg, sizeof(msg), 0x4b, m_myPlayerId, tracker);
        ClearEditLine();
        m_flag244 = 1;
    }
}

// Name from LR2.MAP, port only: a line of another player. Who says it is what their record says, not what they claim.
void cChatHandler::AddNewLine(sPacket_ChatMessage *packet, int player)
{
    const int length = 0x18;
    CleanNetText(packet->text, length);
    const sPlayerName *name = gTheGameManager.m_networkControl->FindPlayerName(player);
    if (name == 0 || packet->text[0] == 0 || packet->text[1] == 0 || packet->text[2] == 0)
        return;
    ScrollEmUp();
    for (int i = 0; i < length; i++)
        m_lines[m_curLine][i] = packet->text[i];
    for (int i = 0; i < 3 && name->name[i] != 0; i++)
        m_lines[m_curLine][i] = name->name[i];
    m_flag244 = 1;
}
