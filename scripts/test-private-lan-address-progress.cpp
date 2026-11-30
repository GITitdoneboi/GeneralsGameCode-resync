#include <winsock.h>
#include <windows.h>
#include <cstdio>
#include <cwchar>
#include "GameNetwork/PrivateLanAddress.h"
// Windows RPC headers may define the identifier small as a macro.
#ifndef small
#define small char
#endif
#include "PrivateLanProgress.h"

// No packets are sent. Valid endpoints do not depend on subnet or adapter.
int main() {
    const unsigned allowed[]={0x1a010201u,0x1a010203u,0x64400001u,0xc0a80001u,
        0x7f000001u,0xc6336401u,0xcb007102u,0x0a000001u,0xa9fe0001u};
    const unsigned invalid[]={0u,0x00010203u,0xe0000001u,0xefffffffu,0xffffffffu};
    for(unsigned ip:allowed)if(!privateLanEndpointValid(ip))return 11;
    for(unsigned ip:invalid)if(privateLanEndpointValid(ip))return 12;
    PrivateRecoveryProgressScope s(nullptr);
    recoveryProgress(RecoveryStage::Replay,648,900);
    std::puts("PRIVATE_LAN_ADDRESS_PROGRESS_HEADERS_PASS");
    return 0;
}
