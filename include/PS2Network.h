#ifndef LR2_PS2NETWORK_H
#define LR2_PS2NETWORK_H

// PS2 "PS2 Network.cpp" -- the network-manager instance and the pointer every consumer dispatches through
// (`mov ecx,[0x00549fbc] / mov eax,[ecx] / call [eax+N]`). LR2.MAP: NetworkManager (.sbss), gpNetworkManager (.sdata).
#include "NetworkManager.h"

extern cNetworkManager  NetworkManager;     // 0x00654768
extern cNetworkManager *gpNetworkManager;   // 0x00549fbc (= &NetworkManager)

#endif // LR2_PS2NETWORK_H
