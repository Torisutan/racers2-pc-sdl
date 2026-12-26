#ifndef LR2_NETWORKHELPER_H
#define LR2_NETWORKHELPER_H
#include "LayoutCheck.h"

// Network Helper.cpp -- cKeyboardBuffer, cChatHandler, cPacketTracker (PS2 oracle: Network Helper.cpp,
// 0x305e00-0x306460). PROMOTED to a header 27.11.2026 (was .cpp-local in src/network/NetworkHelper.cpp) so
// cNetworkControl can embed the real sub-objects: cChatHandler @+0xb74 and cPacketTracker @+0x2804 (offsets
// attested by the PS2 ctor __ct__15cNetworkControlFP19sInitNetworkControl 0x303a40, which constructs
// cChatHandler on this+0xb74, and by GetTracker__14cPacketTrackerFv being called on this+0x2804).

// cKeyboardBuffer (0x8c bytes): a lock-guarded circular queue of 0x40 widechars.
struct cKeyboardBuffer {
    unsigned short m_buffer[0x40];   // +0x00  ring storage (0x40 widechars)
    int            m_head;           // +0x80  write index
    int            m_tail;           // +0x84  read index
    int            m_lock;           // +0x88  reentrancy guard

    cKeyboardBuffer();                              // FUN_00494f20
    // PS2 __dt__15cKeyboardBufferFv 0x305e00. On PC the out-of-line body is EMPTY and ICF-folds onto the
    // shared bare-`c3` hub 0x00479030 (the ??_G of cNetworkControl calls it on this+0xdc0). Declared-only.
    ~cKeyboardBuffer();
    void           ClearBuffer();                   // FUN_00495010
    void           WriteChar(unsigned short ch);   // FUN_00494f40
    unsigned short ReadChar();                      // FUN_00494fb0
};

// cChatHandler (0x2d8 bytes): an edit line + a 10-line circular chat-log + the keyboard queue.
struct cChatHandler {
    unsigned short  m_edit[0x18];        // +0x00  edit-line text
    int             m_editState;         // +0x30
    unsigned short  m_lines[10][0x1a];   // +0x34  10 circular chat lines
    int             m_curLine;           // +0x23c write cursor (mod 10)
    int             m_myPlayerId;        // +0x240 [inferred] cNetworkControl::ProcessServer stores the local
                                         //        player id here (cNetworkControl+0xdb4)
    int             m_flag244;           // +0x244
    int             m_gap248;            // +0x248
    cKeyboardBuffer m_keyboard;          // +0x24c (cNetworkControl+0xdc0)

    cChatHandler();                      // FUN_00495020
    void            ClearEditLine();     // FUN_00495060
    void            ClearLines();        // FUN_00495080
    void            ScrollEmUp();        // 0x004950c0 (LR2.MAP, unused)
    unsigned short *GetChatLine(int n);  // FUN_00495100
    unsigned short *GetEditLine(int &valid); // FUN_00495130
    void            AddMyLine();         // FUN_00495150 (PS2 AddMyLine__12cChatHandlerFv)
    void            Update();            // 0x004952b0 (PS2 Update__12cChatHandlerFv @0x306240)
    void AddNewLine(struct sPacket_ChatMessage *, int);                 // LR2.MAP, unused; return type [inferred]
    void Initialise();                                                  // LR2.MAP, unused; return type [inferred]
    void Shutdown();                                                    // LR2.MAP, unused; return type [inferred]
};

// cPacketTracker (0x280 bytes): a pool of 0x80 4-byte tracker entries with a parallel in-use byte array.
struct cPacketTracker {
    unsigned int m_trackers[0x80];   // +0x000
    char m_inUse[0x80];      // +0x200
    cPacketTracker() : m_trackers(), m_inUse() {}   // port: retail never clears them
    unsigned int *GetTracker();   // 0x00495360 (PS2 0x00306380) -- the free entry, 0 when full; fed to TransmitMessage's unsigned int&
    void UpdateTrackers();        // 0x00495390 (PS2 0x003063c0)
    void Initialise();                                                  // LR2.MAP, unused; return type [inferred]
    void Shutdown();                                                    // LR2.MAP, unused; return type [inferred]
};

LR2_CHECK(sizeof(cKeyboardBuffer) == 0x8c);
LR2_CHECK(sizeof(cChatHandler) == 0x2d8);
LR2_CHECK(sizeof(cPacketTracker) == 0x280);

#endif // LR2_NETWORKHELPER_H
