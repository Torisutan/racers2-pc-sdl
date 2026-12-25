// Network.cpp -- PS2 oracle: Network.cpp (the network MANAGER compiland -- NOT Network Control.cpp,
// whose cNetworkControl lives in src/network/NetworkControl.cpp). Backend: base.
//
// WHICH CLASS. LR2.MAP gives Network.cpp exactly 34 .text symbols and the vtable at 0x00535be8 holds
// exactly 34 consecutive .text entries -- a flush 34-to-34 tiling (t1222). The singleton at 0x00654768
// receives its vptr from `mov dword [0x00654768],0x00535be8` at 0x004b14cd, and every consumer
// dispatches through `mov ecx,[0x00549fbc] / mov eax,[ecx] / call [eax+N]` -- 49 indirect calls that an
// e8 sweep cannot see. The class is ONE real polymorphic type in include/Network.h (2026-12-11; it was
// this TU's owner model with a hand `void* vptr` + NetworkControl.h's cNetManager vtable view), so the
// bodies below are its virtual overrides and the ledger labels are the virtual (UAE) manglings.
//
// Field offsets are MEASURED from the retail bodies, never inferred: +0x2c is the store displacement of
// 0x004b14e0, +0xd8 is the store displacement of 0x004b14f0 AND the load displacement of its getter
// twin 0x004b1500 (`mov eax,[ecx+0xd8] / ret`).
// TU-local VIEW types added 2026-10-18 (queue impl-tier1-network-7rows-218b). Evidence:
// docs/evidence/_audit/network-helper-identification-nethelp1-2026-10-18.md sections 5/6 + a fresh
// Ghidra disassembly of the 7 row bodies. The four callees this TU declares but does NOT define
// (0x004b26f0 / 0x004f3a90 / 0x004f3d00 / 0x004f3d60) have ledger rows (IDENTIFIED, unnamed); their
// names are UNRECOVERABLE (closed map + PS2 jr-ra stubs, packet s3/s4) -- every name below is a
// [local] proposal ONLY, never to be promoted into a ps2_name.
// CORRECTION to packet s6.1, measured at 0x004b1f93/0x004b2352/0x004b23eb/0x004b2405: no add-esp
// follows ANY call through the object at +0x04 -- the callee pops, so the interface virtuals are
// __stdcall (the packet inferred __cdecl from the pushed-object form, which both conventions share).

#include <windows.h>
#include <dplay8.h>       // IDirectPlay8Peer at cNetworkManager+0x04 (discovery docs/ai/discovery/Network.md s0)
#include <mmsystem.h>     // timeGetTime
#include <dplobby8.h>     // IDirectPlay8LobbiedApplication at +0x08 (Shutdown: Close = slot +0x24, Release = +0x08)
#include "MemorySystem.h" // cMemorySystem::GetMemorySys()->GetMemory / FreeMemory (0x004a40d0 / 0x004a4150)
#include "FMemcpy.h"      // fmemcpy (owner-approved asm helper): EnumerateDevices' 16-byte GUID copy
#include "PS2Network.h"   // cNetworkManager (34 virtuals) + its [local view] records + NetworkManager / gpNetworkManager
#include "ControlInterface.h"  // g_controlInterface
#include "ControlGeneric.h"   // cController (its +0x178 flag RegisterController writes)
#include <objbase.h>       // CoCreateInstance
#include <stdlib.h>        // atol
#include <string.h>
#include "FMemclear.h"     // fmemclear (owner-approved asm helper, LR2.MAP fmemclear__FPvi)
#include "DebugHandling.h"  // MyPrintf
#include "NetSessionRecord.h"
#include "MathsConstants.h"

cNetworkManager *gpNetworkManager = &NetworkManager;   // 0x00549fbc

cNetworkManager NetworkManager;   // 0x00654768

// Internal records of the manager's tables (discovery Network.md "Class model"; names [inferred], layouts
// measured from the PC bodies -- PC-only, the PS2 build has no DirectPlay).
struct cNetDeviceRecord {              // 0x90, m_devices: EnumerateDevices 0x004b1db0
    GUID guid;
    char name[0x80];
};

// One connection setting of a service provider ("port", "device", "baud", ...; 0x004b19f0 builds the tables).
struct cNetProviderSetting {           // 0x204, stride at 0x004b211e
    cNetProviderSetting(const WCHAR* settingName, int settingType) : type(settingType) { wcscpy(name, settingName); }

    WCHAR name[0x100];
    int   type;                        // 1 text, 2 number, 3 device index (SelectServiceProvider 0x004b20ac)
};

struct cNetProviderRecord {            // 0x9c, m_providers: GetServiceProviders reads +0x10/+0x90
    GUID guid;
    char name[0x80];
    int  f90;
    cNetProviderSetting* settings;     // +0x94
    int  numSettings;                  // +0x98
};

// cNetworkManager::SetDeadPlayerCallback(void (*)(int, unsigned))  (OG 0x004b14e0, 0xa bytes) --
// vtable slot 1. cNetworkControl::StartServer registers its DeadPlayerCallback here; StartServer and
// StopClient call the same slot with a pushed 0 to clear it. `ret 4` = one stack argument, which is
// what LR2.MAP gives this symbol.
void cNetworkManager::SetDeadPlayerCallback(void (*cb)(int, unsigned int))
{
    deadPlayerCallback = cb;
}

// cNetworkManager::ServerIsReady(int)  (OG 0x004b14f0, 0xd bytes) -- vtable slot 15, the SETTER of the
// +0xd8 flag whose getter is slot 16 (0x004b1500, `mov eax,[ecx+0xd8] / ret`). cNetworkControl::
// StartServer, ::StopServer and ::ProcessServer all dispatch here; a flag set by StartServer, cleared
// by StopServer and consulted by ProcessServer IS ServerIsReady(int). Return type is not recoverable
// from the PC body (a bare store + ret 4) and LR2.MAP gives only the argument bytes -- TODO: PS2
// inlines this symbol, so the return type stays unattested; void is the choice the bytes support.
void cNetworkManager::ServerIsReady(int ready)
{
    serverIsReady = ready;
}

// cNetworkManager::SetBroadcastingControlData(int)  (OG 0x004b1530, 0x17 bytes, ret 4) --
// mov eax,[esp+4] / mov [ecx+0xe8],0 / mov [ecx+0xdc],eax / ret 4 (measured at 0x004b1530..0x004b1546).
// The +0xe8 zeroing is unconditional and precedes the data store; statement order mirrors that.
void cNetworkManager::SetBroadcastingControlData(int data)
{
    m_stopPlayer = 0;
    bcDataDC = data;
}

// cNetworkManager::CancelSessionEnumeration()  (OG 0x004b1f80, 0x1f bytes, ret 0) --
// if the +0x48 handle is live, call interface slot +0x14 with (handle, 2) and clear the handle
// (call at 0x004b1f93; the store at 0x004b1f96 is INSIDE the taken branch -- 0x004b1f88 jz skips it).
void cNetworkManager::CancelSessionEnumeration()
{
    if (enumHandle48 != 0) {
        m_pPeer->CancelAsyncOperation(enumHandle48, DPNCANCEL_ENUM);
        enumHandle48 = 0;
    }
}

// cNetworkManager::CloseSession()  (OG 0x004b2340, 0x2e bytes, ret 0) --
// clear +0x20, call interface slot +0x60 with 0 (0x004b2352); a NONZERO result returns 0
// (xor eax,eax at 0x004b2359); only on result 0 is the +0xd8 ServerIsReady flag cleared (0x004b235d)
// and 1 returned.
int cNetworkManager::CloseSession()
{
    sessionState20 = 0;
    if (m_pPeer->Close(0) != 0) {
        return 0;
    }
    serverIsReady = 0;
    return 1;
}

// cNetworkManager::CloseClient()  (OG 0x004b23e0, 0x2f bytes, ret 0) --
// same slot +0x60 gate first (0x004b23eb; nonzero -> return 0), then register the static adapter
// thunk through slot +0x0c with (0, &NetworkPeerMessageHandler, 0) (pushes at 0x004b23f9..0x004b2404,
// call at 0x004b2405) and normalise the result with the neg/sbb/inc idiom: returns 1 iff the call
// returned 0.
int cNetworkManager::CloseClient()
{
    if (m_pPeer->Close(0) != 0) {
        return 0;
    }
    return m_pPeer->Initialize(NULL, NetworkPeerMessageHandler, 0) == 0;
}

// cNetworkManager::GetLocalPlayerGameID()  (OG 0x004b27d0, 0x10 bytes, ret 0) --
// call FUN_004b26f0 [local] (this unchanged, 0 stack args); a hit returns the record's +0x04 GameID,
// a miss 0. The +0x04-is-GameID witness is the packet s5.1 family scan (both oracle getters do it).
int cNetworkManager::GetLocalPlayerGameID()
{
    cNetPlayerRecord* rec = this->GetLocalPlayerRecord();
    if (rec != 0) {
        return rec->gameId;
    }
    return 0;
}

// cNetworkManager::IsServerReady()  (OG 0x004b1500, 0x7 bytes, ret 0) --
// mov eax,[ecx+0D8h] / ret: the GETTER of the +0xd8 flag whose SETTER is slot 15 (0x004b14f0). t1224
// corrected this row off CloseServer onto IsServerReady on exactly this reading -- the body is a bare
// load of the field StartServer sets and StopServer clears. LR2.MAP gives 0 argument bytes and the
// terminator rule measures ret 0: AGREE. Return TYPE is not attested by the PC body (a bare dword
// load) and the PS2 twin is inlined: int is the choice the bytes support, TODO stays open.
int cNetworkManager::IsServerReady()
{
    return serverIsReady;
}

// cNetworkManager::GetConnectionStatus()  (OG 0x004b1510, 0x4 bytes, ret 0) --
// mov eax,[ecx+20h] / ret: returns the dword at +0x20, the same field CloseSession clears at
// 0x004b2348. LR2.MAP gives 0 argument bytes, the body measures ret 0: AGREE. cNetworkControl::
// ProcessClient is the rowed caller that dispatches to this slot.
// TODO: the ORACLE names the ACCESSOR GetConnectionStatus; the field keeps its measured name
// sessionState20 because nothing attests a field-level name, only the accessor's name is oracle.
int cNetworkManager::GetConnectionStatus()
{
    return sessionState20;
}

// cNetworkManager::AreWeBroadcastingControlData()  (OG 0x004b1520, 0x7 bytes, ret 0) --
// mov eax,[ecx+0DCh] / ret: the GETTER of the +0xdc field that SetBroadcastingControlData (0x004b1530)
// stores its argument into. LR2.MAP gives 0 argument bytes, ret 0 measured: AGREE. Return type int for
// the same reason and with the same TODO as IsServerReady.
int cNetworkManager::AreWeBroadcastingControlData()
{
    return bcDataDC;
}

// cNetworkManager::GetHostPlayerGameID()  (OG 0x004b27f0, 0x33 bytes, ret 0) --
// scans the +0x0c player table for the record whose +0x28 isHost == 1 and returns that record's
// +0x04 GameID; no hit, or a non-positive +0x14 count, returns 0. Arity per the row's evidence:
// LR2.MAP gives 0 argument bytes and the LAST-ret walk measures ret 0 at 0x004b2822 (t1223's first-ret
// walk reported the garbage ret 61564 from an instruction interior). cNetworkControl::
// MaintainPlayerData(float) dispatches to this slot.
int cNetworkManager::GetHostPlayerGameID()
{
    for (int i = 0; i < playerCount; i++) {
        if (playerTable[i].isHost == 1) {
            return playerTable[i].gameId;
        }
    }
    return 0;
}

// cNetworkManager::GetActiveGameIDs(int*,int&)  (OG 0x004b2830, 0x39 bytes, ret 8) --
// writes the +0x14 count through the reference argument FIRST, then copies every record's +0x04
// GameID into the array argument in table order. The count is RE-LOADED from [ecx+14h] inside the loop
// (0x004b285d) -- the toolchain does that when a caller-visible pointer may alias the object, so the
// loop bound is re-read here on purpose rather than hoisted into a local. LR2.MAP gives 8 argument
// bytes, ret 8 measured: AGREE. cNetworkControl::ServerStartingRace dispatches to this slot.
// TODO: return type not attested by the PC body (eax is left holding the loop cursor at 0x004b2865);
// void is the choice the bytes support.
void cNetworkManager::GetActiveGameIDs(int* ids, int& outCount)
{
    outCount = playerCount;
    for (int i = 0; i < playerCount; i++) {
        ids[i] = playerTable[i].gameId;
    }
}

// cNetworkManager::GetPlayerDpnid(int) [inferred]  (OG 0x004b2670, 0x3c bytes) -- the DPNID of a GameID.
unsigned long cNetworkManager::GetPlayerDpnid(int gameId)
{
    for (int i = 0; i < playerCount; i++) {
        if (playerTable[i].gameId == gameId) {
            return playerTable[i].dpnid;
        }
    }
    return 0;
}

// cNetworkManager::GetHostDpnid() [inferred]  (OG 0x004b26b0, 0x32 bytes) -- the DPNID of the host player.
unsigned long cNetworkManager::GetHostDpnid()
{
    for (int i = 0; i < playerCount; i++) {
        if (playerTable[i].isHost == 1) {
            return playerTable[i].dpnid;
        }
    }
    return 0;
}

// cNetworkManager::GetLocalPlayerRecord() [inferred]  (OG 0x004b26f0, 0x35 bytes) -- the local player's record.
cNetPlayerRecord* cNetworkManager::GetLocalPlayerRecord()
{
    for (int i = 0; i < playerCount; i++) {
        if (playerTable[i].dpnid == localPlayerIndex) {
            return &playerTable[i];
        }
    }
    return 0;
}

// cNetworkManager::SetPlayerInfo(const unsigned char*)  (OG 0x004b2730, 0x52 bytes, ret 4) --
// the local player record (GetLocalPlayerRecord, 0 stack args) and the info pointer must both be
// non-null; of an info string longer than 0x1f chars only those are copied (the original cuts the caller's text, the
// `mov byte ptr [edx+1Fh],al` after the first repne scas), then the string is strcpy'd into the
// record's name at +0x08 (the second strlen + rep movs pair).
void cNetworkManager::SetPlayerInfo(const unsigned char* info)
{
    cNetPlayerRecord* rec = this->GetLocalPlayerRecord();
    if (rec != 0 && info != 0) {
        size_t length = strlen((const char*)info);
        if (length > 0x1f)
            length = 0x1f;
        memcpy(rec->playerName, info, length);
        rec->playerName[length] = 0;
    }
}

// cNetworkManager::SetPlayerGameID(unsigned long,int) [inferred]  (OG 0x004b2790, 0x36 bytes)
void cNetworkManager::SetPlayerGameID(unsigned long dpnid, int gameId)
{
    for (int i = 0; i < playerCount; i++) {
        if (playerTable[i].dpnid == dpnid) {
            playerTable[i].gameId = gameId;
        }
    }
}

// cNetworkManager::GetLocalDpnid() [inferred]  (OG 0x004b27e0, 4 bytes)
unsigned long cNetworkManager::GetLocalDpnid()
{
    return (unsigned int)localPlayerIndex;
}

// The DirectPlay application GUID {69E5D608-7FA4-11D2-90DC-00409503B8D0}, .rdata just before the vtable
// 0x00535be8; read only here (CreateSession / EnumerateSessions). No PS2 twin (no DirectPlay there). Name [inferred].
static const GUID g_guidApp = { 0x69e5d608, 0x7fa4, 0x11d2, { 0x90, 0xdc, 0x00, 0x40, 0x95, 0x03, 0xb8, 0xd0 } };  // 0x00535bd8

// cNetworkManager::EnumerateSessions()  (OG 0x004b1ee0, 0x9a bytes, ret 0; PS2 stub 0x00321ff0 is void)
// -- cancel any running enumeration (virtual slot 8), clear the session count and start an asynchronous EnumHosts
// for this game's GUID, tagged with the next enumeration generation. The descriptor is zeroed with fmemclear.
void cNetworkManager::EnumerateSessions()
{
    DPN_APPLICATION_DESC desc;
    CancelSessionEnumeration();
    fmemclear(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.guidApplication = g_guidApp;
    m_numSessions = 0;
    m_pPeer->EnumHosts(&desc, m_pHostAddress, m_pDeviceAddress, NULL, 0, INFINITE, 0, INFINITE,
                       (void *)++m_enumGeneration, &enumHandle48, 0);
}

// cNetworkManager::CreateSession(unsigned char*)  (OG 0x004b2160, 0x15b bytes, ret 4; PS2 stub 0x00322020 returns 0)
// -- host a session: name the local peer "UNINITIALISED", then Host() on the selected device. Both descriptor
// blocks are zeroed with the inlined fmemclear (owner-approved asm helper). docs/ai/discovery/Network.md s2.
int cNetworkManager::CreateSession(unsigned char *name)
{
    WCHAR session[0x100];
    WCHAR player[0x18];
    DPN_APPLICATION_DESC desc;
    DPN_PLAYER_INFO info;
    if (m_selectedProvider == -1)
        return 0;
    fmemclear(&info, sizeof(info));
    info.dwSize = sizeof(info);
    info.dwInfoFlags = DPNINFO_NAME;
    MultiByteToWideChar(CP_ACP, 0, "UNINITIALISED", -1, player, 0x2f);
    info.pwszName = player;
    if (m_pPeer->SetPeerInfo(&info, NULL, NULL, DPNSETPEERINFO_SYNC) != 0)
        return 0;
    fmemclear(&desc, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.guidApplication = g_guidApp;
    desc.dwMaxPlayers = (unsigned int)m_maxPlayers;
    MultiByteToWideChar(CP_ACP, 0, (char *)name, -1, session, 0x1ff);
    desc.pwszSessionName = session;
    if (m_pPeer->Host(&desc, &m_pDeviceAddress, 1, NULL, NULL, NULL, 0) != 0)
        return 0;
    sessionState20 = 2;
    serverIsReady = 0;
    return 1;
}

// cNetworkManager::CloseServer()  (OG 0x004b2370, 0x62 bytes, ret 0) --
// clear +0x20, then the interface's +0x90 slot with (0,0,0) (0x004b2387..0x004b2391) gates the close:
// a nonzero result returns 0. Next the same EndSession slot +0x60 (0x004b23a7) and the RegisterCallback
// slot +0x0c with (0, &NetworkPeerMessageHandler, 0) (0x004b23c1); each nonzero result returns 0.
// Only when all three return 0 is the +0xd8 ServerIsReady flag cleared and 1 returned.
int cNetworkManager::CloseServer()
{
    sessionState20 = 0;
    if (m_pPeer->TerminateSession(NULL, 0, 0) != 0) {
        return 0;
    }
    if (m_pPeer->Close(0) != 0) {
        return 0;
    }
    if (m_pPeer->Initialize(NULL, NetworkPeerMessageHandler, 0) != 0) {
        return 0;
    }
    serverIsReady = 0;
    return 1;
}

// cNetworkManager::Shutdown()  (OG 0x004b1700, 0xdd bytes, ret 0; PS2 stub 0x00321fa0 is void) --
// close + release the lobby interface, then (only while the peer exists) tear down the three message tables,
// close the session (virtual slot 12, 0x004b174b), release both addresses and the peer; finally free the four
// tables Initialise allocated (providers, players, sessions, devices: the free order at 0x004b177a..0x004b17d7).
void cNetworkManager::Shutdown()
{
    if (m_pLobbiedApp != NULL) {
        m_pLobbiedApp->Close(0);
        m_pLobbiedApp->Release();
        m_pLobbiedApp = NULL;
    }
    if (m_pPeer != NULL) {
        m_incoming.Shutdown();
        msgTable.Shutdown(m_pPeer);
        pendingTable.Shutdown();
        CloseSession();
        if (m_pDeviceAddress != NULL) {
            m_pDeviceAddress->Release();
            m_pDeviceAddress = NULL;
        }
        if (m_pHostAddress != NULL) {
            m_pHostAddress->Release();
            m_pHostAddress = NULL;
        }
        m_pPeer->Release();
        m_pPeer = NULL;
    }
    if (m_providers != NULL) {
        cMemorySystem *ms = cMemorySystem::GetMemorySys();
        ms->FreeMemory(m_providers);
        m_providers = NULL;
    }
    if (playerTable != NULL) {
        cMemorySystem *ms = cMemorySystem::GetMemorySys();
        ms->FreeMemory(playerTable);
        playerTable = NULL;
    }
    if (m_sessions != NULL) {
        cMemorySystem *ms = cMemorySystem::GetMemorySys();
        ms->FreeMemory(m_sessions);
        m_sessions = NULL;
    }
    if (m_devices != NULL) {
        cMemorySystem *ms = cMemorySystem::GetMemorySys();
        ms->FreeMemory(m_devices);
        m_devices = NULL;
    }
}

// cNetworkManager::AllocatePlayer() [inferred]  (OG 0x004b17e0, 0x22 bytes) -- the next free player record, 0 if full.
cNetPlayerRecord* cNetworkManager::AllocatePlayer()
{
    if (playerCount >= m_maxPlayers) {
        return 0;
    }
    return &playerTable[playerCount++];
}

// cNetworkManager::FindPlayer(unsigned long) [inferred]  (OG 0x004b1810, 0x3a bytes) -- player record of a DPNID.
cNetPlayerRecord* cNetworkManager::FindPlayer(unsigned long dpnid)
{
    for (int i = 0; i < playerCount; i++) {
        if (playerTable[i].dpnid == dpnid) {
            return &playerTable[i];
        }
    }
    return 0;
}

// cNetworkManager::RemovePlayer(unsigned long) [inferred]  (OG 0x004b1850, 0xbb bytes) -- report the last frame received
// from a player who is gone and close the gap in the table.
void cNetworkManager::RemovePlayer(unsigned long dpnid)
{
    for (int i = 0; i < playerCount; i++) {
        if (playerTable[i].dpnid == dpnid) {
            cNetPlayerRecord* player = &playerTable[i];
            if (player == m_stopPlayer) {
                m_stopPlayer = 0;
            }
            if (deadPlayerCallback) {
                unsigned int lastFrame = 0;
                for (unsigned int j = 0x40; j-- > 0;) {
                    if (player->receivedFrames[j] > lastFrame && player->receivedFrames[j] != -1) {
                        lastFrame = player->receivedFrames[j];
                    }
                }
                deadPlayerCallback(player->gameId, lastFrame);
            }
            for (int k = i; k < playerCount - 1; k++) {
                playerTable[k] = playerTable[k + 1];
            }
            playerCount--;
            return;
        }
    }
}
// cNetworkManager::AllocateSession() [inferred]  (OG 0x004b1910, 0x4a bytes) -- the next free session record.
cNetSessionRecord* cNetworkManager::AllocateSession()
{
    if (m_numSessions >= m_maxSessions) {
        return 0;
    }
    m_sessions[m_numSessions].pHostAddr = 0;
    m_sessions[m_numSessions].pDeviceAddr = 0;
    return &m_sessions[m_numSessions++];
}

// cNetworkManager::RemoveSession(cNetSessionRecord*) [inferred]  (OG 0x004b1960, 0x8a bytes) -- release the
// session's two addresses and close the gap in the table.
void cNetworkManager::RemoveSession(cNetSessionRecord* session)
{
    for (int i = 0; i < m_numSessions; i++) {
        if (&m_sessions[i] == session) {
            if (m_sessions[i].pHostAddr) {
                m_sessions[i].pHostAddr->Release();
            }
            if (m_sessions[i].pDeviceAddr) {
                m_sessions[i].pDeviceAddr->Release();
            }
            for (int j = i; j < m_numSessions - 1; j++) {
                m_sessions[j] = m_sessions[j + 1];
            }
            m_numSessions--;
            return;
        }
    }
}

// cNetworkManager::EnumerateServiceProviders() [inferred]  (OG 0x004b19f0, 0x386 bytes) -- list the kinds of connection
// DirectPlay offers, each with the settings SelectServiceProvider needs for it.
int cNetworkManager::EnumerateServiceProviders()
{
    DWORD size = 0;
    int count = 0;
    HRESULT result = m_pPeer->EnumServiceProviders(NULL, NULL, NULL, &size, (DWORD *)&count, 0);
    if (result != DPN_OK && result != DPNERR_BUFFERTOOSMALL)
        return 0;
    cMemorySystem *ms = cMemorySystem::GetMemorySys();
    DPN_SERVICE_PROVIDER_INFO *buf = (DPN_SERVICE_PROVIDER_INFO *)ms->GetMemory(size, "DirectPlay service providers");
    if (m_pPeer->EnumServiceProviders(NULL, NULL, buf, &size, (DWORD *)&count, 0) != 0) {
        cMemorySystem::GetMemorySys()->FreeMemory(buf);
        return 0;
    }
    if (count > m_maxProviders)
        count = m_maxProviders;
    m_numProviders = count;
    cNetProviderRecord *provider = m_providers;
    for (int i = 0; i < m_numProviders; i++, provider++) {
        provider->guid = buf[i].guid;
        WideCharToMultiByte(CP_ACP, 0, buf[i].pwszName, -1, provider->name, sizeof(provider->name) - 1, NULL, NULL);
        if (buf[i].guid == CLSID_DP8SP_TCPIP) {
            static cNetProviderSetting settings[] = {
                cNetProviderSetting(L"port", 2)
            };
            provider->f90 = 0;
            provider->numSettings = 1;
            provider->settings = settings;
        } else if (buf[i].guid == CLSID_DP8SP_IPX) {
            provider->f90 = 1;
            provider->numSettings = 0;
            provider->settings = 0;
        } else if (buf[i].guid == CLSID_DP8SP_SERIAL) {
            static cNetProviderSetting settings[] = {
                cNetProviderSetting(L"device", 3), cNetProviderSetting(L"baud", 2), cNetProviderSetting(L"flowcontrol", 1),
                cNetProviderSetting(L"parity", 1), cNetProviderSetting(L"stopbits", 1)
            };
            provider->f90 = 2;
            provider->numSettings = 5;
            provider->settings = settings;
        } else if (buf[i].guid == CLSID_DP8SP_MODEM) {
            static cNetProviderSetting settings[] = {
                cNetProviderSetting(L"device", 3), cNetProviderSetting(L"baud", 2), cNetProviderSetting(L"flowcontrol", 1),
                cNetProviderSetting(L"parity", 1), cNetProviderSetting(L"stopbits", 1), cNetProviderSetting(L"phonenumber", 1)
            };
            provider->f90 = 3;
            provider->numSettings = 6;
            provider->settings = settings;
        } else {
            provider->f90 = 4;
            provider->numSettings = 0;
            provider->settings = 0;
        }
    }
    cMemorySystem::GetMemorySys()->FreeMemory(buf);
    return 1;
}

// cNetworkManager::EnumerateDevices(int)  (OG 0x004b1db0, 0x126 bytes, ret 4; PS2 stub 0x00321fb0 returns 1)
// -- enumerate the devices of service provider `provider` into a temporary DPN_SERVICE_PROVIDER_INFO block
// and copy each GUID (inlined fmemcpy, 0x004b1e58) + narrowed name into the device table. Network.md s1.
int cNetworkManager::EnumerateDevices(int provider)
{
    DWORD size = (size_t)m_maxDevices * sizeof(DPN_SERVICE_PROVIDER_INFO);
    cMemorySystem *ms = cMemorySystem::GetMemorySys();
    DPN_SERVICE_PROVIDER_INFO *buf = (DPN_SERVICE_PROVIDER_INFO *)ms->GetMemory(size, "Temporary network devices");
    DWORD count;
    if (m_pPeer->EnumServiceProviders(&m_providers[provider].guid, NULL, buf, &size, &count, 0) != 0) {
        cMemorySystem::GetMemorySys()->FreeMemory(buf);
        return 0;
    }
    m_numDevices = (int)count;
    for (int i = 0; i < m_numDevices; i++) {
        fmemcpy(&m_devices[i].guid, &buf[i].guid, sizeof(GUID));
        WideCharToMultiByte(CP_ACP, 0, buf[i].pwszName, -1, m_devices[i].name, sizeof(m_devices[i].name) - 1, NULL, NULL);
    }
    cMemorySystem::GetMemorySys()->FreeMemory(buf);
    return 1;
}

// cNetworkManager::ConnectToSession(int)  (OG 0x004b22c0, 0x73 bytes, ret 4; PS2 stub 0x00322050 returns 0)
// -- stop enumerating (virtual slot 8), then Connect() to session `index`; only DPNSUCCESS_PENDING
// (cmp eax,0x15800e at 0x004b2319) counts as success. Network.md s3.
int cNetworkManager::ConnectToSession(int index)
{
    CancelSessionEnumeration();
    if (m_selectedProvider == -1)
        return 0;
    if (index >= m_numSessions)
        return 0;
    cNetSessionRecord *session = &m_sessions[index];
    if (m_pPeer->Connect(&session->appDesc, session->pHostAddr, session->pDeviceAddr,
                         NULL, NULL, NULL, 0, NULL, NULL, &m_connectHandle, 0) != DPNSUCCESS_PENDING)
        return 0;
    sessionState20 = 1;
    return 1;
}

// cNetworkManager::Update()  (OG 0x004b2410, 0x58 bytes, ret 0; PS2 stub 0x003220d0 returns 1) --
// drain the incoming ring buffer into ProcessMessage (rotated while: Pop at 0x004b2422 and 0x004b243f),
// then age the sent-message tracker and the status table. Network.md s4.
int cNetworkManager::Update()
{
    void *msg;
    while (m_incoming.Pop(&msg) == 1)
        ProcessMessage((sNetworkMessage *)msg);
    m_tracker.Update();
    msgTable.Expire();
    return 1;
}

// cNetworkManager::GetDevices(cNetworkDeviceDescription*,int&)  (OG 0x004b2470, 0x7f bytes, ret 8; PS2 stub returns 1)
// -- clamp the caller's capacity to the device count, copy the names, report whether all fitted (setge).
int cNetworkManager::GetDevices(cNetworkDeviceDescription *out, int &count)
{
    count = (m_numDevices < count) ? m_numDevices : count;
    for (int i = 0; i < count; i++)
        strcpy(out[i].name, m_devices[i].name);
    return count >= m_numDevices;
}

// cNetworkManager::GetServiceProviders(cNetworkProviderDescription*,int&)  (OG 0x004b24f0, 0x8d bytes, ret 8)
// -- same clamp/copy/report as GetDevices over the provider table, plus the record's +0x90 word (0x004b254d).
int cNetworkManager::GetServiceProviders(cNetworkProviderDescription *out, int &count)
{
    count = (m_numProviders < count) ? m_numProviders : count;
    for (int i = 0; i < count; i++) {
        strcpy(out[i].name, m_providers[i].name);
        out[i].flags80 = m_providers[i].f90;
    }
    return count >= m_numProviders;
}

// cNetworkManager::GetSessions(cNetworkSessionDescription*,int&)  (OG 0x004b2580, 0xe8 bytes, ret 8) --
// the session table is filled by the DirectPlay callback thread, so it is read under the +0xd4 spin guard
// (wait while 1, take, ..., release at 0x004b264c). Copies name + max/current players; reserved88 = 0.
int cNetworkManager::GetSessions(cNetworkSessionDescription *out, int &count)
{
    while (m_sessionsLock == 1)
        ;
    m_sessionsLock = 1;
    count = (m_numSessions < count) ? m_numSessions : count;
    for (int i = 0; i < count; i++) {
        strcpy(out[i].name, m_sessions[i].name);
        out[i].maxPlayers = (int)m_sessions[i].appDesc.dwMaxPlayers;
        out[i].currentPlayers = (int)m_sessions[i].appDesc.dwCurrentPlayers;
        out[i].reserved88 = 0;
    }
    m_sessionsLock = 0;
    return count >= m_numSessions;
}

// cNetworkManager::GetStatistics(sNetworkStatistics&)  (OG 0x004b28e0, 0x5a bytes, ret 4; PS2 stub is void)
// -- the peer's send queue for the local player, plus the incoming ring buffer's count and net bytes. s5.
void cNetworkManager::GetStatistics(sNetworkStatistics &stats)
{
    DWORD numMsgs = 0;
    DWORD numBytes = 0;
    m_pPeer->GetSendQueueInfo((unsigned int)localPlayerIndex, &numMsgs, &numBytes, 0);
    stats.sendQueueMessages = (int)numMsgs;
    stats.sendQueueBytes = (int)numBytes;
    stats.receiveQueueMessages = m_incoming.count;
    stats.receiveQueueBytes = m_incoming.bytesUsed - m_incoming.bytesHeld;
}

// cNetworkManager::RegisterController(int,cController*)  (OG 0x004b2870, 0x68 bytes, ret 8) --
// scans the player table (count at +0x14, stride 0x250) for the record whose GameID (+0x04) is the
// index argument; on a hit the controller is stored in the record's +0x44 slot and the controller's
// +0x178 flag is set to 0 when the index is the local player (GetLocalPlayerGameID, virtual slot
// +0x60; 0x004b28a6) and to 1 otherwise (0x004b28b0 / 0x004b28b6). Every matching record is updated.
void cNetworkManager::RegisterController(int index, cController* controller)
{
    for (int i = 0; i < playerCount; i++) {
        if (playerTable[i].gameId == index) {
            playerTable[i].controller = controller;
            const int remote = index != this->GetLocalPlayerGameID();
            const cControlLock lock(g_controlInterface);
            controller->f178 = remote;
        }
    }
}


// cNetworkManager::Initialise(sNetworkConfiguration&, void (*)(void*, int, int))  (OG 0x004b1550, 0x1a7 bytes, ret 8)
// -- allocate the four tables and the message buffers the configuration asks for, create the DirectPlay peer and
// lobby interfaces and list the service providers.
int cNetworkManager::Initialise(sNetworkConfiguration &config, void (*handler)(void *, int, int))
{
    DPNHANDLE connection = 0;
    cMemorySystem *ms;
    m_maxPlayers = config.maxPlayers;
    m_maxSessions = config.maxSessions;
    m_maxDevices = config.maxDevices;
    m_maxProviders = config.maxProviders;
    m_messageHandler = handler;
    ms = cMemorySystem::GetMemorySys();
    playerTable = (cNetPlayerRecord *)ms->GetMemoryHigh((size_t)m_maxPlayers * sizeof(cNetPlayerRecord), "Network players");
    ms = cMemorySystem::GetMemorySys();
    m_sessions = (cNetSessionRecord *)ms->GetMemoryHigh((size_t)m_maxSessions * sizeof(cNetSessionRecord), "Network sessions");
    ms = cMemorySystem::GetMemorySys();
    m_devices = (cNetDeviceRecord *)ms->GetMemoryHigh((size_t)m_maxDevices * sizeof(cNetDeviceRecord), "Network devices");
    ms = cMemorySystem::GetMemorySys();
    m_providers = (cNetProviderRecord *)ms->GetMemoryHigh((size_t)m_maxProviders * sizeof(cNetProviderRecord), "Network service providers");
    pendingTable.Initialise(config.numPackets, config.maxPacketSize, config.typicalPacketSize);
    m_incoming.Initialise(config.incomingBytes);
    msgTable.Initialise(config.numMessageStatuses);
    if (CoCreateInstance(CLSID_DirectPlay8Peer, NULL, CLSCTX_INPROC_SERVER, IID_IDirectPlay8Peer, (void **)&m_pPeer) != 0)
        return 0;
    if (CoCreateInstance(CLSID_DirectPlay8LobbiedApplication, NULL, CLSCTX_INPROC_SERVER, IID_IDirectPlay8LobbiedApplication,
                         (void **)&m_pLobbiedApp) != 0)
        return 0;
    if (m_pPeer->Initialize(NULL, NetworkPeerMessageHandler, 0) != 0)
        return 0;
    if (m_pLobbiedApp->Initialize(NULL, NetworkLobbyMessageHandler, &connection, 0) != 0)
        return 0;
    m_lobbyLaunched = (connection != 0);
    m_tracker.Initialise();
    m_stopPlayer = 0;
    return EnumerateServiceProviders();
}

// cNetworkManager::SelectServiceProvider(int, int, signed char**)  (OG 0x004b1fa0, 0x1a9 bytes, ret 12) -- make the host
// and device addresses of service provider `provider` and check the caller's text for each of its settings.
int cNetworkManager::SelectServiceProvider(int provider, int numValues, signed char **values)
{
    char text[0x104];   // size from the retail frame
    int value;
    if (provider >= m_numProviders)
        return 0;
    m_selectedProvider = provider;
    cNetProviderRecord *record = &m_providers[provider];
    if (CoCreateInstance(CLSID_DirectPlay8Address, NULL, CLSCTX_INPROC_SERVER, IID_IDirectPlay8Address, (void **)&m_pHostAddress) != 0)
        return 0;
    if (CoCreateInstance(CLSID_DirectPlay8Address, NULL, CLSCTX_INPROC_SERVER, IID_IDirectPlay8Address, (void **)&m_pDeviceAddress) != 0)
        return 0;
    if (m_pHostAddress->SetSP(&record->guid) != 0)
        return 0;
    if (m_pDeviceAddress->SetSP(&record->guid) != 0)
        return 0;
    if (numValues != record->numSettings)
        return 0;
    for (int i = 0; i < record->numSettings; i++) {
        switch (record->settings[i].type) {
        case 1:
            strcpy(text, (char *)values[i]);
            break;
        case 2:
            value = atol((char *)values[i]);
            break;
        case 3:
            value = atol((char *)values[i]);
            if (value >= m_numDevices)
                return 0;
            break;
        case 4:         // nothing to check
        case 5:
            continue;
        }
    }
    return 1;
}
