#ifndef LR2_NETWORKMANAGER_H
#define LR2_NETWORKMANAGER_H

#include "ControlData.h"      // cControlData

// cNetworkManager -- the network manager (PS2 Network.cpp; PC src/network/Network.cpp). Named after the class,
// not the compiland: a "Network.h" is shadowed by the VC98 SDK's network.h for every src/ includer. One real polymorphic
// class since 2026-12-11: it replaces the owner model that carried a hand `void* vptr` field (Network.cpp)
// and the consumer vtable view cNetManager (NetworkControl.h), which were the same object -- the singleton
// NetworkManager @0x00654768 (vptr 0x00535be8 stored at 0x004b14cd), reached through gpNetworkManager.
//
// Field offsets are MEASURED from the retail bodies (see the notes on each); the helper view types are the
// [local view] records those bodies index. Their names are [local] proposals, never ps2_names.

// The transport is DirectPlay 8 from the DX8 SDK (docs/ai/discovery/Network.md s0): +0x04 is the
// IDirectPlay8Peer and +0x08 the IDirectPlay8LobbiedApplication that Initialise 0x004b1550 creates with
// CoCreateInstance (CLSID/IID bytes = the SDK GUIDs; every call displacement + arg count = dplay8.h).
// Forward-declared here so the header does not drag windows.h into every includer (tried 17.12.2026: <dplay8.h>
// here leaks mmsystem's PlaySound->PlaySoundA macro into Menu.cpp's cLegoRacer::PlaySound); the bodies that call
// through them (src/network/Network.cpp) include <dplay8.h>.
struct IDirectPlay8Peer;
struct IDirectPlay8LobbiedApplication;
struct IDirectPlay8Address;

// The sizes cNetworkManager::Initialise takes (type name from the LR2.MAP mangling; member names [inferred] from what
// 0x004b1550 does with each).
struct sNetworkConfiguration {
    int maxPlayers;                    // +0x00
    int maxSessions;                   // +0x04
    int maxDevices;                    // +0x08
    int maxProviders;                  // +0x0c
    int numPackets;                    // +0x10 cNetPendingTable::Initialise
    int numMessageStatuses;            // +0x14 cNetMsgStatusTable::Initialise
    int maxPacketSize;                 // +0x18 cNetPendingTable::Initialise
    int typicalPacketSize;             // +0x1c cNetPendingTable::Initialise
    int unused20;                      // +0x20 not read
    int incomingBytes;                 // +0x24 cNetRingBuffer::Initialise
};

// Public out-records (type names ATTESTED by the LR2.MAP manglings; layouts measured, field names [inferred]).
struct sNetworkStatistics {            // 0x10, GetStatistics 0x004b28e0
    int sendQueueMessages;             // +0x00 IDirectPlay8Peer::GetSendQueueInfo pdwNumMsgs
    int sendQueueBytes;                // +0x04 GetSendQueueInfo pdwNumBytes
    int receiveQueueMessages;          // +0x08 m_incoming.count
    int receiveQueueBytes;             // +0x0c m_incoming.bytesUsed - m_incoming.bytesHeld
};

struct cNetworkDeviceDescription {      // 0x80, GetDevices stride 0x004b24ba
    char name[0x80];
};

struct cNetworkProviderDescription {    // 0x84, GetServiceProviders stride 0x004b2538
    char name[0x80];
    int  flags80;                      // [inferred] copied from provider record +0x90
};

struct cNetworkSessionDescription {     // 0x8c, GetSessions 0x004b25cf.. (NetworkControl m_serverList = [5])
    char name[0x80];
    int  maxPlayers;                   // DPN_APPLICATION_DESC dwMaxPlayers of the session record
    int  currentPlayers;               // dwCurrentPlayers
    int  reserved88;                   // always 0
};

// One controller frame on the wire (type -100, 0x10 B). [inferred]
struct sNetworkControlMessage {
    sNetworkControlMessage() : type(-100), gameId(0), frame(0) {}

    int          type;                 // +0x00
    int          gameId;               // +0x04 whose controller
    cControlData data;                 // +0x08
    unsigned int frame;                // +0x0c
};

// Internal records (defined in src/network/Network.cpp: they hold SDK types). [inferred] names.
struct cNetDeviceRecord;               // 0x90: GUID guid; char name[0x80]          (EnumerateDevices)
struct cNetProviderRecord;             // 0x9c: GUID guid; char name[0x80]; int f90, f94, f98
struct cNetSessionRecord;              // 0xd0: DPN_APPLICATION_DESC; 2 x IDirectPlay8Address*; char name[0x80]

// One DirectPlay message as it waits in the ring buffer (0x14 B; 0x004f3010 builds it, Push copies it). [inferred]
struct sNetworkMessage {
    void*         userContext;         // +0x00  the three arguments of the DirectPlay message handler
    unsigned long messageId;           // +0x04  DPN_MSGID_*
    void*         data;                // +0x08  DPNMSG_* record
    int           size;                // +0x0c  bytes of that record to queue, 0 = handle at once
    int           lobby;               // +0x10  1 = from the lobby interface
};

// [inferred] incoming-message ring buffer embedded at manager+0x9c (0x24 B; packet s4). Methods have
// ledger rows, PC-only, no PS2 symbol: names [inferred].
struct cNetRingBuffer {
    volatile int guard;                // +0x00 spin test-and-set
    char* base;                        // +0x04
    char* read;                        // +0x08
    char* write;                       // +0x0c
    char* end;                         // +0x10
    int   size;                        // +0x14
    int   bytesUsed;                   // +0x18
    int   bytesHeld;                   // +0x1c bytes held by the last Pop
    int   count;                       // +0x20 message count
    cNetRingBuffer() : guard(0), base(0), size(0), bytesUsed(0), bytesHeld(0), count(0) {}   // [inferred]
    void  Initialise(int bytes);       // [inferred] 0x004f3e70
    void  Shutdown();                  // [inferred] 0x004f3eb0: guard, FreeMemory(base), base = 0 (cNetworkManager::Shutdown)
    int   Reserve(int bytes, int* used);   // [inferred] 0x004f3ef0: adds bytes to *used if the buffer has room
    int   Push(sNetworkMessage* msg);  // [inferred] 0x004f3f20, returns 1/0
    int   Pop(void** msg);             // [inferred] 0x004f40d0, returns 1/0
};

// [inferred] 64-entry sent-message tracker embedded at manager+0xf0 (0x140 B; packet s4). Same shape as
// cPacketTracker but NOT it (0x40 entries, `== 1` test).
struct cNetMessageTracker {
    unsigned int ids[0x40];            // +0x000
    char         inUse[0x40];          // +0x100
    void Initialise();                 // [inferred] 0x004f4870
    unsigned int* GetTracker();        // [inferred] 0x004f4890: a free entry, 0 when full
    void Update();                     // [inferred] 0x004f48c0
};

// [local view] player record: table at manager+0x0c, count at manager+0x14, stride 0x250 (measured
// scale in 0x004b26f0, packet s5.1). +0x04 = GameID: both oracle-named getters (0x004b27d0,
// 0x004b27f0) return *(rec+4) from a scan hit (packet s5.1).
struct cNetPlayerRecord {                 // 0x250, POD (no ctor/dtor); layout: discovery docs/ai/discovery/NetworkB.md
    unsigned long dpnid;                  // +0x000 DPNID (GetLocalPlayerRecord key == manager+0x24) [inferred name]
    int           gameId;                 // +0x004 the GameID (rec->gameId = m_nextGameId++ 0x004f322a)
    char          playerName[0x20];       // +0x008 name copied in by SetPlayerInfo (31 chars + NUL)
    int           isHost;                 // +0x028 DPNPLAYER_HOST (0x004f3236; GetHostPlayerGameID scans ==1) [inferred]
    char          _gap2c[0x44 - 0x2c];    // +0x02c untouched by every measured body
    struct cController* controller;       // +0x044 the controller RegisterController binds to this record
    volatile unsigned int receivedFrames[0x40];   // +0x048 frames received from this player (writer 0x004f44c0; -1 on create)
    volatile unsigned int sentFrames[0x40];       // +0x148 frames sent/relayed for this player (0x004f4190, 0x004f44c0)
    volatile int  sentCursor;             // +0x248 wraps at 0x40
    volatile int  receivedCursor;         // +0x24c wraps at 0x40

    // [inferred], always inlined
    unsigned int GetNewestReceivedFrame()
    {
        unsigned int newest = 0;
        for (unsigned int i = 0x40; i-- > 0;) {
            if (receivedFrames[i] > newest && receivedFrames[i] != 0xffffffffu)
                newest = receivedFrames[i];
        }
        return newest;
    }
    unsigned int GetNewestSentFrame()
    {
        unsigned int newest = 0;
        for (unsigned int i = 0x40; i-- > 0;) {
            if (sentFrames[i] > newest && sentFrames[i] != 0xffffffffu)
                newest = sentFrames[i];
        }
        return newest;
    }
    void AddReceivedFrame(unsigned int frame)
    {
        receivedFrames[receivedCursor] = frame;
        receivedCursor++;
        if (receivedCursor == 0x40)
            receivedCursor = 0;
    }
    void AddSentFrame(unsigned int frame)
    {
        sentFrames[sentCursor] = frame;
        sentCursor++;
        if (sentCursor == 0x40)
            sentCursor = 0;
    }
};

// One sent message whose outcome is still wanted (0x10 B). [inferred] names.
struct cNetMsgStatus {
    cNetMsgStatus() { Reset(); }
    void Reset() { id = 0; handle = 0; status = 0; }
    void Cancel(IDirectPlay8Peer* peer);           // [inferred] 0x004f3b00
    void Start(unsigned short msgId);              // [inferred] 0x004f3b20

    unsigned short id;                             // +0x00
    unsigned long  handle;                         // +0x04 DPNHANDLE of the asynchronous SendTo
    int            status;                         // +0x08 0 free, 1 being sent, 2 sent, 3 failed
    unsigned long  startTime;                      // +0x0c timeGetTime()
};

// [local view] sent-message status table embedded at manager+0xc0 (packet s6): +0x00 hand-rolled
// test-and-set guard (s6.2), +0x04 items, +0x08 capacity, +0x0c used. Names unrecoverable.
// +0x10: the eviction limit Expire compares `used` against (0x004f3dd0; discovery Network.md s4).
struct cNetMsgStatusTable {
    volatile int   guard;
    cNetMsgStatus* items;
    int capacity;
    int used;
    int limit;                                     // +0x10 [inferred name]
    cNetMsgStatusTable() : guard(0), items(0), capacity(0), used(0) {}   // [inferred]
    void Initialise(int numItems);                 // [inferred] 0x004f3b40
    void Shutdown(IDirectPlay8Peer* peer);         // [inferred] 0x004f3ba0: cancels each live entry, then every send, frees items
    cNetMsgStatus* Allocate(unsigned short msgId); // [inferred] 0x004f3c20, 0 when full
    int  SetResult(unsigned short msgId, int error);   // [inferred] 0x004f3c90, returns 1 if the message is known
    unsigned int GetStatus(unsigned short msgId);  // [local] FUN_004f3d00
    void FreeEntry(unsigned short msgId);          // [local] FUN_004f3d60
    void Expire();                                 // [inferred] 0x004f3dd0 (timeGetTime eviction)
};

// A packet as it goes on the wire (0x004f3980 fills it). [inferred] names.
struct cNetPacket {
    int            size;                           // +0x00 whole packet, this header included; the message follows it
    unsigned short checksum;                       // +0x04 sum of every byte, taken while this is 0
    unsigned short id;                             // +0x06 message id, never below 0x10
};

// One entry of the packet pool (0xc B). [inferred] names.
struct cNetPacketSlot {
    cNetPacketSlot() { packet = 0; inUse = 0; size = 0; }
    unsigned short GetId()
    {
        if (inUse == 1)
            return packet->id;
        return 0;
    }

    // [inferred] name and inline form: FindBuffer 0x004f3a83 stores the flag before it reads the packet; written in place,
    // VC6 turns the two around whatever their order in the source.
    void SetInUse(int use) { inUse = use; }

    cNetPacket* packet;                            // +0x00
    int         inUse;                             // +0x04
    int         size;                              // +0x08 room for the packet
};

// [local view] pending-message table embedded at manager+0x70 (0x2c B; packet s6): a pool of packet buffers in
// three sizes, a quarter of them small, half of them medium, a quarter large.
struct cNetPendingTable {
    volatile int    guard;                         // +0x00
    char*           memory;                        // +0x04 "Network packets"
    cNetPacketSlot* slots;                         // +0x08 the small ones first, then medium, then large
    int             count;                         // +0x0c
    int             smallSize;                     // +0x10
    int             mediumSize;                    // +0x14
    int             largeSize;                     // +0x18
    int             numSmall;                      // +0x1c
    int             numMedium;                     // +0x20
    int             numLarge;                      // +0x24
    unsigned short  lastId;                        // +0x28 id of the newest packet; 0x10 in the ctor (0x004b148a)
    cNetPendingTable() : guard(0), memory(0), slots(0), count(0), lastId(0x10) {}   // [inferred]
    void Initialise(int numPackets, int maxSize, int typicalSize);   // [inferred] 0x004f3820
    void Shutdown();                                             // [inferred] 0x004f3930: guard, free +0x08 and +0x04 blocks
    cNetPacket* CreatePacket(const void* data, int size);        // [inferred] 0x004f3980, 0 when no buffer is free
    cNetPacket* FindBuffer(int size);                            // [inferred] 0x004f3a30
    void ReleasePendingMessage(unsigned short msgId, int flag); // [local] FUN_004f3a90, 2nd arg unread (s5.4)
};

// Field offsets beyond +0x2c/+0xd8 are cited inline; all measured from the 2026-10-18 row bodies.

struct cNetworkManager {
    // Inlined in NetworkManager's start-up code 0x004b1410. Every store comes before the vptr store, so they are
    // member initialisers, not body statements.
    cNetworkManager()
        : m_pPeer(0), m_pLobbiedApp(0), playerTable(0), playerCount(0), m_nextGameId(0), m_lobbyLaunched(0),
          sessionState20(0), m_messageHandler(0), m_providers(0), m_numProviders(0), m_selectedProvider(-1),
          m_pHostAddress(0), m_pDeviceAddress(0), enumHandle48(0), m_enumGeneration(0), m_connectHandle(0),
          m_devices(0), m_numDevices(0), m_sendTimeout(0), m_sessionsLock(0), serverIsReady(0) {}
    // --- 34 virtuals, PS2 __vt__15cNetworkManager order == PC vtable 0x00535be8 (every slot's PC row carries
    // the PS2 name; verified 2026-12-11). Signatures are the LR2.MAP manglings; return types from the PC bodies
    // and callers; void/int per the PS2 stub bodies 0x00321f80..0x003221a0 (li v0 / nop; discovery Network.md s7).
    // Bodies without a reconstruction are declared-only.
    virtual int  Initialise(struct sNetworkConfiguration &config, void (*handler)(void *, int, int));  // 0
    virtual void SetDeadPlayerCallback(void (*cb)(int, unsigned int));      // 1  0x004b14e0
    virtual void Shutdown();                                                // 2
    virtual int  EnumerateDevices(int provider);                            // 3  0x004b1db0
    virtual int  GetDevices(struct cNetworkDeviceDescription *out, int &count);     // 4
    virtual int  GetServiceProviders(struct cNetworkProviderDescription *out, int &count);  // 5
    virtual int  SelectServiceProvider(int a, int b, signed char **c);      // 6
    virtual void EnumerateSessions();                                       // 7
    virtual void CancelSessionEnumeration();                                // 8  0x004b1f80
    virtual int  GetSessions(struct cNetworkSessionDescription *out, int &count);   // 9
    virtual int  CreateSession(unsigned char *name);                        // 10 0x004b2160
    virtual int  ConnectToSession(int index);                               // 11 0x004b22c0
    virtual int  CloseSession();                                            // 12 0x004b2340
    virtual int  CloseClient();                                             // 13 0x004b23e0
    virtual int  CloseServer();                                             // 14 0x004b2370
    virtual void ServerIsReady(int ready);                                  // 15 0x004b14f0
    virtual int  IsServerReady();                                           // 16 0x004b1500
    virtual int  GetConnectionStatus();                                     // 17 0x004b1510
    virtual int  TransmitMessage(unsigned char *msg, int len, int type, int dest, unsigned int &tracker);  // 18 0x004f3670
    virtual int GetMessageStatus(unsigned int msgId);                       // 19 0x004f37d0 (signed: PS2 0x3063c0 slt, PC UpdateTrackers jle; owner-approved 18.12.2026)
    virtual void FreeMessage(unsigned int msgId);                           // 20 0x004f37f0
    virtual int  Update();                                                  // 21 0x004b2410
    virtual void SetPlayerInfo(const unsigned char *info);                        // 22 0x004b2730
    virtual void GetStatistics(struct sNetworkStatistics &stats);           // 23 0x004b28e0
    virtual int  GetLocalPlayerGameID();                                    // 24 0x004b27d0
    virtual int  GetHostPlayerGameID();                                     // 25 0x004b27f0
    virtual void GetActiveGameIDs(int *ids, int &outCount);                 // 26 0x004b2830
    virtual void RegisterController(int index, struct cController *controller);  // 27 0x004b2870
    virtual void BroadcastControlData(struct cController *controller, struct cControlData &data, unsigned int frame);  // 28 0x004f4190
    virtual void RequestControlData(struct cController *controller, unsigned int frame);  // 29 0x004f4450
    virtual int  IsFrameAvailable(struct cController *controller, unsigned int frame);    // 30 0x004f46a0
    virtual void StopForData(struct cController *controller, unsigned int frame);         // 31 0x004f4710
    virtual int  AreWeBroadcastingControlData();                            // 32 0x004b1520
    virtual void SetBroadcastingControlData(int data);                      // 33 0x004b1530
    virtual ~cNetworkManager() = default;

    // Data members: PC-only (the PS2 instance is the vptr alone), so every name is [inferred]; offsets are
    // measured (discovery docs/ai/discovery/Network.md "Class model"). Object size 0x230 (next static 0x00654998).
    IDirectPlay8Peer* m_pPeer;                      // +0x04  CoCreateInstance 0x004b164e
    IDirectPlay8LobbiedApplication* m_pLobbiedApp;  // +0x08  CoCreateInstance 0x004b1670
    cNetPlayerRecord* playerTable;                  // +0x0c  packet s5.1
    int   m_maxPlayers;                             // +0x10  config+0; Host desc.dwMaxPlayers
    int   playerCount;                              // +0x14  packet s5.1
    int   m_nextGameId;                             // +0x18  rec->gameId = m_nextGameId++ (0x004f322a) [inferred name]
    int   m_lobbyLaunched;                          // +0x1c  = (lobby handle != 0) 0x004b16d0
    int   sessionState20;                           // +0x20 cleared by CloseSession store at 0x004b2348
    int   localPlayerIndex;                         // +0x24  packet s5.1; the local DPNID (GetSendQueueInfo arg)
    void (*m_messageHandler)(void *, int, int);     // +0x28  Initialise 2nd arg (0x004b157b)
    void (*deadPlayerCallback)(int, unsigned int);   // +0x2c  the cNetworkControl dead-player hook
    cNetProviderRecord* m_providers;                // +0x30  stride 0x9c, "Network service providers"
    int   m_maxProviders;                           // +0x34  config+0xc
    int   m_numProviders;                           // +0x38  GetServiceProviders 0x004b24fa
    int   m_selectedProvider;                       // +0x3c  -1 = none (ctor); CreateSession/ConnectToSession guard
    IDirectPlay8Address* m_pHostAddress;            // +0x40  EnumHosts pAddrHost 0x004b1f4f
    IDirectPlay8Address* m_pDeviceAddress;          // +0x44  EnumHosts pDeviceInfo; Host prgpDeviceInfo
    unsigned long enumHandle48;                     // +0x48 EnumHosts DPNHANDLE (dplay8.h: typedef DWORD), cleared at 0x004b1f96
    int   m_enumGeneration;                         // +0x4c  ++ as EnumHosts pvUserContext 0x004b1f2b
    cNetSessionRecord* m_sessions;                  // +0x50  stride 0xd0, "Network sessions"
    int   m_maxSessions;                            // +0x54  config+4
    int   m_numSessions;                            // +0x58  ConnectToSession / GetSessions
    unsigned long m_connectHandle;                  // +0x5c  Connect phAsyncHandle (DPNHANDLE = DWORD)
    cNetDeviceRecord* m_devices;                    // +0x60  stride 0x90, "Network devices"
    int   m_maxDevices;                             // +0x64  config+8
    int   m_numDevices;                             // +0x68  EnumerateDevices
    int   m_sendTimeout;                            // +0x6c  ctor 0; TransmitMessage hands it to SendTo as dwTimeOut (0x004f3771) [inferred name]
    cNetPendingTable pendingTable;                  // +0x70  (0x2c B)
    cNetRingBuffer m_incoming;                      // +0x9c  incoming-message ring buffer
    cNetMsgStatusTable msgTable;                    // +0xc0
    volatile int m_sessionsLock;                    // +0xd4  spin guard, GetSessions 0x004b258a: the wait loop re-loads it
                                                    //        each pass (0x004b2594), which only a volatile field does
    int   serverIsReady;                            // +0xd8  set by StartServer, cleared by StopServer
    int   bcDataDC;                                 // +0xdc  store displacement of 0x004b153e
    // StopForData's wait state (0x004f4720..; polled + re-requested by 0x004f47c0) [inferred names]:
    unsigned int m_stopFrame;                       // +0xe0  frame being waited for
    struct cController* m_stopController;           // +0xe4
    cNetPlayerRecord* m_stopPlayer;                 // +0xe8  zeroed by SetBroadcastingControlData 0x004b1534; DESTROY_PLAYER clears it on a match
    int   padEC;                                    // +0xec
    cNetMessageTracker m_tracker;                   // +0xf0  (0x140 B, ends at 0x230)

    // helpers this batch CALLS but does not own (bodies are other IDENTIFIED ledger rows):
    cNetPlayerRecord* GetLocalPlayerRecord();       // [local] FUN_004b26f0, thiscall 0 args (s5.1/s7)
    int IsFrameSent(unsigned int frame);             // [inferred], inline in NetworkMessages.cpp, its only user
    // Table helpers of the DirectPlay message handler; PC-only, names [inferred].
    int EnumerateServiceProviders();                      // 0x004b19f0 [declared-only]
    cNetPlayerRecord* AllocatePlayer();                   // 0x004b17e0
    cNetPlayerRecord* FindPlayer(unsigned long dpnid);    // 0x004b1810
    void RemovePlayer(unsigned long dpnid);               // 0x004b1850
    cNetSessionRecord* AllocateSession();                 // 0x004b1910
    void RemoveSession(cNetSessionRecord* session);       // 0x004b1960
    unsigned long GetPlayerDpnid(int gameId);             // 0x004b2670
    unsigned long GetHostDpnid();                         // 0x004b26b0
    // [inferred] name. TransmitMessage 0x004f36ef asks it when type bit 4 is set and holds the message back on 1; the body
    // is the shared `return 0` 0x004047a0 (ret 4), so it never does. [declared-only]
    int IsSendQueueFull(unsigned long dpnid);
    void SetPlayerGameID(unsigned long dpnid, int gameId); // 0x004b2790
    unsigned long GetLocalDpnid();                        // 0x004b27e0
    long ProcessMessage(sNetworkMessage* msg);      // [inferred] 0x004f3100 (0x40a B, switch on msg type)
    long HandleMessage(void* userContext, unsigned long messageId, void* data, int lobby); // [inferred] 0x004f3010 DirectPlay message entry
    int  GetMessageSize(unsigned long messageId, int lobby);     // [inferred] 0x004f3080: bytes to queue, 0 = handle at once
    void ProcessInternalMessage(int* msg, int size, int sender); // [inferred] 0x004f3550: the messages with a negative type
    void AnnouncePlayerGameID(unsigned long dpnid, int gameId);  // [inferred] 0x004f3620
    void ReceiveControlData(sNetworkControlMessage* msg, int sender);   // [inferred] 0x004f44c0 (-100)
    void SendRequestedControlData(int* msg, int sender);         // [inferred] 0x004f4600 (-1000)
    int  HasStopFrameArrived(int unused);                        // [inferred] 0x004f47c0
};

// The handlers Initialise (0x004b1684 / 0x004b16ac), CloseClient and CloseServer give to DirectPlay: the PFNDPNMESSAGEHANDLER
// type spelled without windows.h. Names [inferred].
#ifdef LR2_DIRECTX   // called by DirectPlay
long __stdcall NetworkPeerMessageHandler(void* userContext, unsigned long messageId, void* data);    // 0x004f2fd0
long __stdcall NetworkLobbyMessageHandler(void* userContext, unsigned long messageId, void* data);   // 0x004f2ff0
#endif

#endif // LR2_NETWORKMANAGER_H
