// NoNetwork.cpp -- no network: for builds without DirectPlay, until step 10 of docs/ROADMAP.md. No connections are offered and nothing
// is sent. Port only.
#include "PS2Network.h"

cNetworkManager  NetworkManager;
cNetworkManager *gpNetworkManager = &NetworkManager;

int  cNetworkManager::Initialise(sNetworkConfiguration &/*config*/, void (* /*handler*/)(void *, int, int)) { return 0; }
void cNetworkManager::SetDeadPlayerCallback(void (* /*cb*/)(int, unsigned int)) {}
void cNetworkManager::Shutdown() {}
int  cNetworkManager::EnumerateDevices(int /*provider*/) { return 0; }
int  cNetworkManager::GetDevices(cNetworkDeviceDescription * /*out*/, int &count) { count = 0; return 0; }
int  cNetworkManager::GetServiceProviders(cNetworkProviderDescription * /*out*/, int &count) { count = 0; return 0; }
int  cNetworkManager::SelectServiceProvider(int /*a*/, int /*b*/, signed char ** /*c*/) { return 0; }
void cNetworkManager::EnumerateSessions() {}
void cNetworkManager::CancelSessionEnumeration() {}
int  cNetworkManager::GetSessions(cNetworkSessionDescription * /*out*/, int &count) { count = 0; return 0; }
int  cNetworkManager::CreateSession(unsigned char * /*name*/) { return 0; }
int  cNetworkManager::ConnectToSession(int /*index*/) { return 0; }
int  cNetworkManager::CloseSession() { return 0; }
int  cNetworkManager::CloseClient() { return 0; }
int  cNetworkManager::CloseServer() { return 0; }
void cNetworkManager::ServerIsReady(int /*ready*/) {}
int  cNetworkManager::IsServerReady() { return 0; }
int  cNetworkManager::GetConnectionStatus() { return 0; }
int  cNetworkManager::TransmitMessage(unsigned char * /*msg*/, int /*len*/, int /*type*/, int /*dest*/, unsigned int &tracker) { tracker = 0; return 0; }
int  cNetworkManager::GetMessageStatus(unsigned int /*msgId*/) { return 0; }
void cNetworkManager::FreeMessage(unsigned int /*msgId*/) {}
int  cNetworkManager::Update() { return 0; }
void cNetworkManager::SetPlayerInfo(const unsigned char * /*info*/) {}
void cNetworkManager::GetStatistics(sNetworkStatistics &stats) { stats = sNetworkStatistics(); }
int  cNetworkManager::GetLocalPlayerGameID() { return 0; }
int  cNetworkManager::GetHostPlayerGameID() { return 0; }
void cNetworkManager::GetActiveGameIDs(int * /*ids*/, int &outCount) { outCount = 0; }
void cNetworkManager::RegisterController(int /*index*/, cController * /*controller*/) {}
void cNetworkManager::BroadcastControlData(cController * /*controller*/, cControlData &/*data*/, unsigned int /*frame*/) {}
void cNetworkManager::RequestControlData(cController * /*controller*/, unsigned int /*frame*/) {}
int  cNetworkManager::IsFrameAvailable(cController * /*controller*/, unsigned int /*frame*/) { return 0; }
void cNetworkManager::StopForData(cController * /*controller*/, unsigned int /*frame*/) {}
int  cNetworkManager::AreWeBroadcastingControlData() { return 0; }
void cNetworkManager::SetBroadcastingControlData(int /*data*/) {}
