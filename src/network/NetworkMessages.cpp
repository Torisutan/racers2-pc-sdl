// NetworkMessages.cpp [inferred file name] -- the message side of cNetworkManager and its tables (PC only). Its .obj is
// 0x004f2fb0..0x004f490b, between its own start-up code and that of the next one at 0x004f4910. Names [inferred].
#include <windows.h>
#include <dplay8.h>
#include "PlatformTime.h"
#include <dplobby8.h>
#include "MemorySystem.h"
#include "PS2Network.h"   // NetworkManager / gpNetworkManager
#include "ControlInterface.h"  // g_controlInterface
#include "ControlGeneric.h"   // cController
#include "FMemclear.h"
#include "FMemcpy.h"
#include "DebugHandling.h"  // MyPrintf
#include "NetSessionRecord.h"
#include "MathsConstants.h"   // TWOPI: this compiland's copy is 0x006e4e18

// OG 0x004f2fd0
long __stdcall NetworkPeerMessageHandler(void* userContext, unsigned long messageId, void* data)
{
    return NetworkManager.HandleMessage(userContext, messageId, data, 0);
}

// OG 0x004f2ff0
long __stdcall NetworkLobbyMessageHandler(void* userContext, unsigned long messageId, void* data)
{
    NetworkManager.HandleMessage(userContext, messageId, data, 1);
    return 0;
}

// Queue the message for the next Update, or handle it at once on DirectPlay's thread. (OG 0x004f3010)
long cNetworkManager::HandleMessage(void* userContext, unsigned long messageId, void* data, int lobby)
{
    sNetworkMessage msg;
    int size = GetMessageSize(messageId, lobby);
    msg.userContext = userContext;
    msg.messageId = messageId;
    msg.data = data;
    msg.size = size;
    msg.lobby = lobby;
    if (size > 0) {
        m_incoming.Push(&msg);
        return 0;
    }
    return ProcessMessage(&msg);
}

// OG 0x004f3080
int cNetworkManager::GetMessageSize(unsigned long messageId, int lobby)
{
    if (lobby != 1) {
        switch (messageId) {
        case DPN_MSGID_CREATE_PLAYER:
        case DPN_MSGID_HOST_MIGRATE:
            return sizeof(DPNMSG_CREATE_PLAYER);
        case DPN_MSGID_DESTROY_PLAYER:
        case DPN_MSGID_TERMINATE_SESSION:
            return sizeof(DPNMSG_DESTROY_PLAYER);
        case DPN_MSGID_CONNECT_COMPLETE:
        case DPN_MSGID_RECEIVE:
            return sizeof(DPNMSG_CONNECT_COMPLETE);
        case DPN_MSGID_SEND_COMPLETE:
            return sizeof(DPNMSG_SEND_COMPLETE);
        }
    }
    return 0;
}

// A message from DirectPlay, from the queue or straight from its thread. (OG 0x004f3100)
long cNetworkManager::ProcessMessage(sNetworkMessage* msg)
{
    if (msg->lobby == 1)
        return 0;

    switch (msg->messageId) {
    case DPN_MSGID_CREATE_PLAYER: {
        DPNMSG_CREATE_PLAYER *create = (DPNMSG_CREATE_PLAYER *)msg->data;
        DWORD size = 0;
        HRESULT result = m_pPeer->GetPeerInfo(create->dpnidPlayer, NULL, &size, 0);
        if (result != DPN_OK && result != DPNERR_BUFFERTOOSMALL)
            break;
        cMemorySystem *ms = cMemorySystem::GetMemorySys();
        DPN_PLAYER_INFO *info = (DPN_PLAYER_INFO *)ms->GetMemory(size, "DirectPlay peer info");
        fmemclear(info, size);
        info->dwSize = sizeof(DPN_PLAYER_INFO);
        if (m_pPeer->GetPeerInfo(create->dpnidPlayer, info, &size, 0) != 0)
            break;

        cNetPlayerRecord *player = AllocatePlayer();
        player->dpnid = create->dpnidPlayer;
        if (info->pwszName)
            WideCharToMultiByte(CP_ACP, 0, info->pwszName, -1, player->playerName, sizeof(player->playerName) - 1, NULL, NULL);
        player->receivedCursor = 0;
        player->sentCursor = 0;
        for (unsigned int i = 0x40; i-- > 0;) {
            player->sentFrames[i] = ~0u;
            player->receivedFrames[i] = ~0u;
        }
        int gameId = m_nextGameId++;
        player->gameId = gameId;
        if (info->dwPlayerFlags & DPNPLAYER_HOST)
            player->isHost = 1;
        else
            player->isHost = 0;
        if (info->dwPlayerFlags & DPNPLAYER_LOCAL)
            localPlayerIndex = (int)create->dpnidPlayer;
        else if (GetHostDpnid() == localPlayerIndex)
            AnnouncePlayerGameID(create->dpnidPlayer, player->gameId);
        cMemorySystem::GetMemorySys()->FreeMemory(info);
        break;
    }
    case DPN_MSGID_DESTROY_PLAYER:
        RemovePlayer(((DPNMSG_DESTROY_PLAYER *)msg->data)->dpnidPlayer);
        break;
    case DPN_MSGID_HOST_MIGRATE:
        if (((DPNMSG_HOST_MIGRATE *)msg->data)->dpnidNewHost == localPlayerIndex)
            MyPrintf("Asked to become the new host");
        break;
    case DPN_MSGID_TERMINATE_SESSION:
        sessionState20 = 0;
        break;
    case DPN_MSGID_ENUM_HOSTS_QUERY:
    case DPN_MSGID_INDICATE_CONNECT:
        if (serverIsReady == 0)
            return E_FAIL;
        break;
    case DPN_MSGID_ENUM_HOSTS_RESPONSE: {
        DPNMSG_ENUM_HOSTS_RESPONSE *response = (DPNMSG_ENUM_HOSTS_RESPONSE *)msg->data;
        cNetSessionRecord *session = 0;
        while (m_sessionsLock == 1)
            ;
        m_sessionsLock = 1;
        for (int i = 0; i < m_numSessions; i++) {
            if (m_sessions[i].appDesc.guidInstance == response->pApplicationDescription->guidInstance) {
                session = &m_sessions[i];
                if (session->pHostAddr) {
                    session->pHostAddr->Release();
                    session->pHostAddr = 0;
                }
                if (session->pDeviceAddr) {
                    session->pDeviceAddr->Release();
                    session->pDeviceAddr = 0;
                }
                break;
            }
        }
        if (session == 0)
            session = AllocateSession();
        if (session) {
            if (response->pAddressSender->Duplicate(&session->pHostAddr) != 0) {
                RemoveSession(session);
                break;
            }
            if (response->pAddressDevice->Duplicate(&session->pDeviceAddr) != 0) {
                RemoveSession(session);
                break;
            }
            if (response->pApplicationDescription->pwszSessionName)
                WideCharToMultiByte(CP_ACP, 0, response->pApplicationDescription->pwszSessionName, -1, session->name,
                                    sizeof(session->name) - 1, NULL, NULL);
            session->appDesc = *response->pApplicationDescription;
            session->appDesc.pwszSessionName = 0;
            session->appDesc.pwszPassword = 0;
        }
        m_sessionsLock = 0;
        break;
    }
    case DPN_MSGID_CONNECT_COMPLETE: {
        DPNMSG_CONNECT_COMPLETE *connect = (DPNMSG_CONNECT_COMPLETE *)msg->data;
        m_connectHandle = 0;
        sessionState20 = connect->hResultCode ? 0 : 2;
        break;
    }
    case DPN_MSGID_SEND_COMPLETE: {
        DPNMSG_SEND_COMPLETE *complete = (DPNMSG_SEND_COMPLETE *)msg->data;
        msgTable.SetResult((unsigned short)(UINT_PTR)complete->pvUserContext, complete->hResultCode);
        pendingTable.ReleasePendingMessage((unsigned short)(UINT_PTR)complete->pvUserContext, 1);
        break;
    }
    case DPN_MSGID_RECEIVE: {
        // Push has put the packet behind the record; the message follows the packet's header.
        DPNMSG_RECEIVE *receive = (DPNMSG_RECEIVE *)msg->data;
        cNetPlayerRecord *player = FindPlayer(receive->dpnidSender);
        int *data = (int *)((cNetPacket *)(receive + 1) + 1);
        if (player && m_messageHandler) {
            if (data[0] < 0)
                ProcessInternalMessage(data, (int)(receive->dwReceiveDataSize - sizeof(cNetPacket)), player->gameId);
            else
                m_messageHandler(data, (int)(receive->dwReceiveDataSize - sizeof(cNetPacket)), player->gameId);
        }
        break;
    }
    }
    return 0;
}

// OG 0x004f3550
void cNetworkManager::ProcessInternalMessage(int* msg, int /*size*/, int sender)
{
    switch (msg[0]) {
    case -100:
        ReceiveControlData((sNetworkControlMessage *)msg, sender);
        break;
    case -1000:
        SendRequestedControlData(msg, sender);
        break;
    case -10:
        SetPlayerGameID((unsigned int)msg[1], msg[2]);
        break;
    case -1:
        SetPlayerGameID((unsigned int)msg[1], msg[2]);
        if (GetLocalPlayerGameID() != msg[2]) {
            int reply[3];
            reply[0] = -10;
            reply[2] = GetLocalPlayerGameID();
            reply[1] = (int)GetLocalDpnid();
            TransmitMessage((unsigned char *)reply, 0xc, 3, msg[2], *m_tracker.GetTracker());
        }
        break;
    }
}

// The host tells everyone which GameID a new player has. (OG 0x004f3620)
void cNetworkManager::AnnouncePlayerGameID(unsigned long dpnid, int gameId)
{
    int msg[3];
    msg[0] = -1;
    msg[1] = (int)dpnid;
    msg[2] = gameId;
    TransmitMessage((unsigned char *)msg, 0xc, 0xb, gameId, *m_tracker.GetTracker());
}

// cNetworkManager::TransmitMessage(unsigned char*, int, int, int, unsigned int&)  (OG 0x004f3670, 0x15c; empty on the PS2,
// 0x003220a0) -- OPEN (85.3%, only esi and edi trade places): send a message to one player (GameID `dest`), to the host (type 0x10) or to everyone (type 8). Type bits:
// 1 guaranteed, 2 in sequence, 4 only if the player can take it, 0x20 wait until it is sent, 0x40 not to ourselves.
// `tracker` gets the message id. Returns a cNetMsgStatus state, or 4 when bit 4 held the message back.
int cNetworkManager::TransmitMessage(unsigned char *msg, int len, int type, int dest, unsigned int &tracker)
{
    unsigned long flags = DPNSEND_NOCOPY;
    if (sessionState20 != 2)
        return 3;
    unsigned long dpnid;
    if (type & 8)
        dpnid = DPNID_ALL_PLAYERS_GROUP;
    else if (type & 0x10)
        dpnid = GetHostDpnid();
    else
        dpnid = GetPlayerDpnid(dest);
    cNetPacket *packet = pendingTable.CreatePacket(msg, len);
    if (packet == 0)
        return 3;
    if (type & 4) {
        if (IsSendQueueFull(dpnid) == 1)
            return 4;
    }
    unsigned long *handle;
    if (type & 0x20) {
        handle = 0;
        flags = DPNSEND_SYNC | DPNSEND_NOCOPY;
    } else
        handle = &msgTable.Allocate(packet->id)->handle;
    if (type & 1)
        flags |= DPNSEND_GUARANTEED | DPNSEND_COMPLETEONPROCESS;
    if (!(type & 2))
        flags |= DPNSEND_NONSEQUENTIAL;
    if (type & 0x40)
        flags |= DPNSEND_NOLOOPBACK;
    DPN_BUFFER_DESC buffer;
    buffer.dwBufferSize = (unsigned int)packet->size;
    buffer.pBufferData = (BYTE *)packet;
    tracker = packet->id;
    HRESULT result = m_pPeer->SendTo(dpnid, &buffer, 1, (unsigned int)m_sendTimeout, (void *)tracker, handle, flags);
    if (result != DPN_OK && result != DPNSUCCESS_PENDING)
        return 3;
    if (handle == 0)
        return 2;
    return (int)msgTable.GetStatus((unsigned short)tracker);
}

// [inferred] name.  (PC 0x004047a0, folded with the other functions that return 0 and take one argument)
int cNetworkManager::IsSendQueueFull(unsigned long /*dpnid*/)
{
    return 0;
}

// cNetworkManager::GetMessageStatus(unsigned int)  (OG 0x004f37d0, 0x13 bytes, ret 4) --
// mov eax,[esp+4] / add ecx,0xc0 / push eax / call FUN_004f3d00 [local] / ret 4. The plain dword
// load of the argument proves the row's unsigned-int parameter (a short parameter would movzx).
int cNetworkManager::GetMessageStatus(unsigned int msgId)
{
    return (int)msgTable.GetStatus((unsigned short)msgId);
}

// cNetworkManager::FreeMessage(unsigned int)  (OG 0x004f37f0, 0x24 bytes, ret 4) --
// FreeEntry(id) on the +0xc0 status table (call at 0x004f37ff), then ReleasePendingMessage(id, 0)
// on the +0x70 pending table (call at 0x004f380a; the 2nd arg is unread by the callee, packet s5.4).
void cNetworkManager::FreeMessage(unsigned int msgId)
{
    msgTable.FreeEntry((unsigned short)msgId);
    pendingTable.ReleasePendingMessage((unsigned short)msgId, 0);
}

// Split the pool into its three sizes. (OG 0x004f3820, 0x102)
void cNetPendingTable::Initialise(int numPackets, int maxSize, int typicalSize)
{
    count = numPackets & ~3;
    typicalSize += sizeof(cNetPacket);
    smallSize = typicalSize >> 1;
    mediumSize = typicalSize;
    largeSize = (int)((size_t)maxSize + sizeof(cNetPacket));
    numSmall = count >> 2;
    numMedium = count >> 1;
    numLarge = count >> 2;
    int bytes = smallSize * numSmall;
    bytes += mediumSize * numMedium;
    bytes += largeSize * numLarge;
    char *buffer = (char *)cMemorySystem::GetMemorySys()->GetMemoryHigh((size_t)bytes, "Network packets");
    memory = buffer;
    slots = new cNetPacketSlot[(size_t)count];
    cNetPacketSlot *slot = slots;
    int i;
    for (i = 0; i < numSmall; i++) {
        slot->SetInUse(0);
        slot->size = smallSize;
        slot->packet = (cNetPacket *)buffer;
        slot++;
        buffer += smallSize;
    }
    for (i = 0; i < numMedium; i++) {
        slot->SetInUse(0);
        slot->size = mediumSize;
        slot->packet = (cNetPacket *)buffer;
        slot++;
        buffer += mediumSize;
    }
    for (i = 0; i < numLarge; i++) {
        slot->SetInUse(0);
        slot->size = largeSize;
        slot->packet = (cNetPacket *)buffer;
        slot++;
        buffer += largeSize;
    }
}

// OG 0x004f3930
void cNetPendingTable::Shutdown()
{
    while (guard == 1)
        ;
    guard = 1;
    delete [] slots;
    slots = 0;
    cMemorySystem *ms = cMemorySystem::GetMemorySys();
    ms->FreeMemory(memory);
    memory = 0;
    guard = 0;
}

// Copy a message into a free packet behind its header: size, checksum and a new id. (OG 0x004f3980, 0xa9)
// OPEN (97%): retail forms the copy address in ecx, ours in edx.
cNetPacket *cNetPendingTable::CreatePacket(const void *data, int size)
{
    int total = (int)((size_t)size + sizeof(cNetPacket));
    while (guard == 1)
        ;
    guard = 1;
    cNetPacket *packet = FindBuffer(total);
    if (packet) {
        lastId++;
        if (lastId < 0x10)
            lastId = 0x10;
        packet->id = lastId;
        packet->size = total;
        fmemcpy(packet + 1, data, (size_t)size);
        packet->checksum = 0;
        unsigned short sum = 0;
        for (int i = 0; i < packet->size; i++)
            sum += ((unsigned char *)packet)[i];
        packet->checksum = sum;
    }
    guard = 0;
    return packet;
}

// Claim the first free buffer that is large enough, starting at the size class that fits. (OG 0x004f3a30, 0x5e)
cNetPacket *cNetPendingTable::FindBuffer(int size)
{
    cNetPacketSlot *slot = slots;
    cNetPacketSlot *end = &slots[count];
    cNetPacket *result = 0;
    if (size > smallSize)
        slot += numSmall;
    if (size > mediumSize)
        slot += numMedium;
    for (; slot < end; slot++) {
        if (slot->inUse != 1 && slot->size >= size) {
            slot->SetInUse(1);
            result = slot->packet;
            break;
        }
    }
    return result;
}

// OG 0x004f3a90
void cNetPendingTable::ReleasePendingMessage(unsigned short msgId, int /*flag*/)
{
    while (guard == 1)
        ;
    guard = 1;
    cNetPacketSlot *end = &slots[count];
    for (cNetPacketSlot *slot = slots; slot < end; slot++) {
        if (slot->GetId() == msgId) {
            slot->SetInUse(0);
            break;
        }
    }
    guard = 0;
}

// OG 0x004f3b00
void cNetMsgStatus::Cancel(IDirectPlay8Peer *peer)
{
    if (status == 1)
        peer->CancelAsyncOperation(handle, 0);
}

// OG 0x004f3b20
void cNetMsgStatus::Start(unsigned short msgId)
{
    id = msgId;
    startTime = PlatformMilliseconds();
    status = 1;
}

// OG 0x004f3b40
void cNetMsgStatusTable::Initialise(int numItems)
{
    capacity = numItems;
    used = 0;
    limit = numItems / 4 * 3;
    items = new cNetMsgStatus[(size_t)numItems];
}

// OG 0x004f3ba0
void cNetMsgStatusTable::Shutdown(IDirectPlay8Peer *peer)
{
    while (guard == 1)
        ;
    guard = 1;
    cNetMsgStatus *item = items;
    for (int i = 0; i < capacity; i++, item++) {
        if (item->status != 0) {
            item->Cancel(peer);
            item->Reset();
        }
    }
    peer->CancelAsyncOperation(0, DPNCANCEL_SEND);
    delete [] items;
    items = 0;
    used = 0;
    capacity = 0;
    guard = 0;
}

// OG 0x004f3c20
cNetMsgStatus *cNetMsgStatusTable::Allocate(unsigned short msgId)
{
    cNetMsgStatus *result = 0;
    while (guard == 1)
        ;
    guard = 1;
    cNetMsgStatus *item = items;
    for (int i = 0; i < capacity; i++, item++) {
        if (item->status == 0) {
            used++;
            item->Start(msgId);
            result = item;
            break;
        }
    }
    guard = 0;
    return result;
}

// OG 0x004f3c90
int cNetMsgStatusTable::SetResult(unsigned short msgId, int error)
{
    int status = (error != 0) + 2;
    while (guard == 1)
        ;
    guard = 1;
    cNetMsgStatus *item = items;
    for (int i = 0; i < capacity; i++, item++) {
        if (item->id == msgId) {
            item->status = status;
            guard = 0;
            return 1;
        }
    }
    guard = 0;
    return 0;
}

// OG 0x004f3d00
unsigned int cNetMsgStatusTable::GetStatus(unsigned short msgId)
{
    unsigned int status = 0;
    while (guard == 1)
        ;
    guard = 1;
    cNetMsgStatus *item = items;
    for (int i = 0; i < capacity; i++, item++) {
        if (item->id == msgId) {
            status = (unsigned int)item->status;
            break;
        }
    }
    guard = 0;
    return status;
}

// OG 0x004f3d60
void cNetMsgStatusTable::FreeEntry(unsigned short msgId)
{
    while (guard == 1)
        ;
    guard = 1;
    cNetMsgStatus *item = items;
    for (int i = 0; i < capacity; i++, item++) {
        if (item->id == msgId) {
            used--;
            item->Reset();
            break;
        }
    }
    guard = 0;
}

// Forget the oldest messages while the table is more than three quarters full. (OG 0x004f3dd0)
void cNetMsgStatusTable::Expire()
{
    unsigned long now = PlatformMilliseconds();
    while (guard == 1)
        ;
    guard = 1;
    while (used > limit) {
        cNetMsgStatus *item = items;
        int oldest = -1;
        unsigned long oldestAge = 0;
        for (int i = 0; i < capacity; i++, item++) {
            if (item->status != 0 && oldestAge < now - item->startTime) {
                oldestAge = now - item->startTime;
                oldest = i;
            }
        }
        if (oldest == -1)
            break;
        used--;
        items[oldest].Reset();
    }
    guard = 0;
}

// OG 0x004f3e70
void cNetRingBuffer::Initialise(int bytes)
{
    base = read = write = (char *)cMemorySystem::GetMemorySys()->GetMemoryHigh((size_t)bytes, "Network receive buffer");
    end = base + bytes;
    size = bytes;
    bytesUsed = bytesHeld = count = 0;
}

// OG 0x004f3eb0
void cNetRingBuffer::Shutdown()
{
    while (guard == 1)
        ;
    guard = 1;
    cMemorySystem *ms = cMemorySystem::GetMemorySys();
    ms->FreeMemory(base);
    base = 0;
    guard = 0;
}

// OG 0x004f3ef0
int cNetRingBuffer::Reserve(int bytes, int *used)
{
    int total = *used + bytes;
    if (total <= size) {
        *used = total;
        return 1;
    }
    return 0;
}

// Queue a DirectPlay message behind its length; what a received packet points at is copied behind the record. (OG 0x004f3f20)
int cNetRingBuffer::Push(sNetworkMessage *msg)
{
    while (guard == 1)
        ;
    guard = 1;
    if (base == 0) {
        guard = 0;
        return 0;
    }
    int payloadSize = msg->size;
    int receivedSize = 0;
    void *received = 0;
    int used = bytesUsed;
    int length = (int)((size_t)payloadSize + sizeof(sNetworkMessage));
    void *data = msg->data;
    char *position = write;
    if (msg->messageId == DPN_MSGID_RECEIVE) {
        received = ((DPNMSG_RECEIVE *)data)->pReceiveData;
        receivedSize = (int)(((DPNMSG_RECEIVE *)data)->dwReceiveDataSize);
        length += receivedSize;
    }
    if (position + 4 > end) {
        if (!Reserve(end - position, &used)) {
            guard = 0;
            return 0;
        }
        position = base;
    }
    if (!Reserve(4, &used)) {
        guard = 0;
        return 0;
    }
    memcpy(position, &length, sizeof(length));
    position += 4;
    if (position + length > end) {
        if (!Reserve(end - position, &used)) {
            guard = 0;
            return 0;
        }
        position = base;
    }
    if (!Reserve(length, &used)) {
        guard = 0;
        return 0;
    }
    msg->data = position + sizeof(sNetworkMessage);
    fmemcpy(position, msg, sizeof(sNetworkMessage));
    position += sizeof(sNetworkMessage);
    fmemcpy(position, data, (size_t)payloadSize);
    position += payloadSize;
    if (receivedSize > 0) {
        fmemcpy(position, received, (size_t)receivedSize);
        position += receivedSize;
    }
    write = position;
    bytesUsed = used;
    count++;
    guard = 0;
    return 1;
}

// Give back what the last Pop handed out, then hand out the next message. A message that would not fit before the
// end of the buffer starts at its base. (OG 0x004f40d0)
int cNetRingBuffer::Pop(void **msg)
{
    while (guard == 1)
        ;
    guard = 1;
    bytesUsed -= bytesHeld;
    bytesHeld = 0;
    if (base == 0 || read == write) {
        guard = 0;
        return 0;
    }
    if (read + 4 > end) {
        bytesHeld = end - read;
        read = base;
    }
    int length;
    memcpy(&length, read, sizeof(length));
    read += 4;
    bytesHeld += 4;
    if (read + length > end) {
        bytesHeld += end - read;
        read = base;
    }
    *msg = read;
    read += length;
    bytesHeld += length;
    count--;
    guard = 0;
    return 1;
}

// [inferred] Has the local player's `frame` gone out already? Always inlined: BroadcastControlData asks it on both its paths. Kept
// out of the header: there it changes the code of cLegoWorld::InitialiseObject in LoadWorld.cpp.
inline int cNetworkManager::IsFrameSent(unsigned int frame)
{
    cNetPlayerRecord *player = GetLocalPlayerRecord();
    int i = 0x40;
    while (i--) {
        if (player->sentFrames[i] == frame)
            return 1;
    }
    return 0;
}

// cNetworkManager::BroadcastControlData(cController*, cControlData&, unsigned int)  (OG 0x004f4190, 0x2be; vtable slot 28)
// PS2 0x00322140: an empty stub, so the PC body is the only evidence. Send this machine's controls for `frame`, once. The host
// sends them to everybody, stops for a player whose frames are further behind than the input delay, and passes on the frames it
// has from each player but has not sent yet.
void cNetworkManager::BroadcastControlData(cController * /*controller*/, cControlData &data, unsigned int frame)
{
    sNetworkControlMessage msg;
    unsigned int tracker;
    if (GetLocalPlayerRecord() == 0)
        return;
    if (GetLocalPlayerGameID() != GetHostPlayerGameID()) {
        if (IsFrameSent(frame))
            return;
        msg.data = data;
        msg.frame = frame;
        msg.gameId = GetLocalPlayerGameID();
        int result = TransmitMessage((unsigned char *)&msg, sizeof(msg), 0x12, 0, tracker);
        if (result != 3 && result != 4)
            GetLocalPlayerRecord()->AddSentFrame(frame);
        return;
    }

    if (!IsFrameSent(frame)) {
        msg.data = data;
        msg.frame = frame;
        msg.gameId = GetLocalPlayerGameID();
        int result = TransmitMessage((unsigned char *)&msg, sizeof(msg), 0x4a, 0, tracker);
        if (result != 3 && result != 4)
            GetLocalPlayerRecord()->AddSentFrame(frame);
    }
    unsigned int newest = GetLocalPlayerRecord()->GetNewestSentFrame();
    for (int i = 0; i < playerCount; i++) {
        cNetPlayerRecord *player = &playerTable[i];
        if (playerTable[i].isHost == 0) {
            unsigned int sent = player->GetNewestSentFrame();
            unsigned int received = player->GetNewestReceivedFrame();
            unsigned int delay = (unsigned int)g_controlInterface->GetInputDelay();
            if (newest > delay && received < newest - delay)
                StopForData(player->controller, received + 1);
            while (sent < received) {
                sent++;
                msg.frame = sent;
                msg.gameId = playerTable[i].gameId;
                cController *source = playerTable[i].controller;
                msg.data = *(const cControlData *)source->GetData(sent);
                TransmitMessage((unsigned char *)&msg, sizeof(msg), 0x4a, 0, tracker);
            }
        }
    }
}

// cNetworkManager::RequestControlData(cController*, unsigned int)  (OG 0x004f4450, 0x6b; vtable slot 29)
// PS2 0x?: an empty stub there (the PS2 build has no networking), so the PC body is the only evidence.
// Ask the player owning `controller` to resend `frame`: message tag -1000, then the frame.
void cNetworkManager::RequestControlData(cController *controller, unsigned int frame)
{
    int msg[2];
    msg[0] = -1000;
    msg[1] = (int)frame;
    for (int i = 0; i < playerCount; i++) {
        if (playerTable[i].controller == controller) {
            unsigned int tracker;
            TransmitMessage((unsigned char *)msg, 8, 2, playerTable[i].gameId, tracker);
            return;
        }
    }
}

// Takes a player's controller frame; the host also passes it on to everyone else. (OG 0x004f44c0)
void cNetworkManager::ReceiveControlData(sNetworkControlMessage *msg, int /*sender*/)
{
    int i;
    cNetPlayerRecord *player;
    cController *controller;
    for (i = 0; i < playerCount; i++) {
        if (playerTable[i].gameId == msg->gameId) {
            player = &playerTable[i];
            controller = playerTable[i].controller;
            break;
        }
    }
    if (i < playerCount) {
        controller->AddNewData(msg->data, msg->frame, msg->frame);
        player->AddReceivedFrame(msg->frame);
        if (GetHostPlayerGameID() == GetLocalPlayerGameID()) {
            int j = 0x40;
            while (j--) {
                if (player->sentFrames[j] == msg->frame)
                    return;
            }
            sNetworkControlMessage relay = *msg;
            unsigned int tracker;
            TransmitMessage((unsigned char *)&relay, sizeof(relay), 0x4a, 0, tracker);
            player->AddSentFrame(msg->frame);
        }
    }
}

// Answers RequestControlData with the frame asked for, if it exists yet. (OG 0x004f4600)
void cNetworkManager::SendRequestedControlData(int *msg, int sender)
{
    sNetworkControlMessage reply;
    unsigned int tracker;
    if (GetLocalPlayerRecord()->GetNewestSentFrame() >= (unsigned int)msg[1]) {
        reply.frame = (unsigned int)msg[1];
        cController *controller = GetLocalPlayerRecord()->controller;
        reply.data = *(const cControlData *)controller->GetData((unsigned int)msg[1]);
        reply.gameId = GetLocalPlayerGameID();
        TransmitMessage((unsigned char *)&reply, sizeof(reply), 2, sender, tracker);
    }
}

// cNetworkManager::IsFrameAvailable(cController*, unsigned int)  (OG 0x004f46a0, 0x6c; vtable slot 30)
// PS2: a `return 1` stub. Has `frame` arrived from the player owning `controller`? Unknown controllers
// never block (1); otherwise scan the 64-entry received-frame ring from the top.
int cNetworkManager::IsFrameAvailable(cController *controller, unsigned int frame)
{
    int available = 1;
    for (int i = 0; i < playerCount; i++) {
        if (playerTable[i].controller == controller) {
            cNetPlayerRecord *player = &playerTable[i];
            int j = 0x40;
            while (j--) {
                if (player->receivedFrames[j] == frame)
                    return 1;
            }
            available = 0;
            break;
        }
    }
    return available;
}

// cNetworkManager::StopForData(cController*, unsigned int)  (OG 0x004f4710, 0xaa; vtable slot 31)
// PS2: an empty stub. Hold the game until `frame` of the player owning `controller` has arrived.
void cNetworkManager::StopForData(cController *controller, unsigned int frame)
{
    m_stopFrame = frame;
    m_stopPlayer = 0;
    m_stopController = controller;
    for (int i = 0; i < playerCount; i++) {
        if (playerTable[i].controller == controller) {
            m_stopPlayer = &playerTable[i];
            break;
        }
    }
    if (m_stopPlayer != 0) {
        g_controlInterface->SetPaused(1);
        g_controlInterface->StartRetry();
        while (HasStopFrameArrived(0) == 0)
            Update();
        g_controlInterface->SetPaused(0);
    }
}

// Has the frame StopForData waits for arrived? If not, ask for it again every 90 ms. (OG 0x004f47c0)
int cNetworkManager::HasStopFrameArrived(int /*unused*/)
{
    if (m_stopPlayer == 0)
        return 1;
    int i = 0x40;
    while (i--) {
        if (m_stopPlayer->receivedFrames[i] == m_stopFrame) {
            m_stopPlayer = 0;
            return 1;
        }
    }
    unsigned int sec;
    unsigned int usec;
    g_controlInterface->GetRetryTime(sec, usec);
    if (sec > 0 || usec > 90000) {
        RequestControlData(m_stopController, m_stopFrame);
        g_controlInterface->StartRetry();
    }
    return 0;
}

// OG 0x004f4870
void cNetMessageTracker::Initialise()
{
    for (int i = 0; i < 0x40; i++) {
        ids[i] = 0;
        inUse[i] = 0;
    }
}

// OG 0x004f4890
unsigned int *cNetMessageTracker::GetTracker()
{
    for (int i = 0; i < 0x40; i++) {
        if (inUse[i] == 0) {
            inUse[i] = 1;
            return &ids[i];
        }
    }
    return 0;
}

// OG 0x004f48c0
void cNetMessageTracker::Update()
{
    for (int i = 0; i < 0x40; i++) {
        if (inUse[i] == 1 && gpNetworkManager->GetMessageStatus(ids[i]) > 1) {
            gpNetworkManager->FreeMessage(ids[i]);
            inUse[i] = 0;
        }
    }
}
