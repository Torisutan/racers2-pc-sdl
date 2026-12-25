#ifndef LR2_NETSESSIONRECORD_H
#define LR2_NETSESSIONRECORD_H

// One session found on the network. Both files of cNetworkManager use it: the manager lists and joins sessions, the
// message side fills the records. Needs <dplay8.h>. Name and members [inferred], header name too.
struct cNetSessionRecord {             // 0xd0, m_sessions: ConnectToSession 0x004b22fa/0x004b2310
    DPN_APPLICATION_DESC appDesc;      // +0x00 (0x48)
    IDirectPlay8Address* pHostAddr;    // +0x48
    IDirectPlay8Address* pDeviceAddr;  // +0x4c
    char name[0x80];                   // +0x50 GetSessions strcpy source
};

#endif // LR2_NETSESSIONRECORD_H
