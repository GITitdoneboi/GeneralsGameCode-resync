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

// Call without arguments on a machine without Radmin, or pass the selected
// Radmin IPv4 address on an active adapter. No traffic is sent by this test.
int main(int argc,char**argv) {
    unsigned local=argc==2?ntohl(inet_addr(argv[1])):0x1a010201u;
    unsigned peer=0x1a010203u;
    const bool expected=argc==2;
    if(privateLanAddressAllowed(local,local)!=expected)return 11;
    if(privateLanAddressAllowed(peer,local)!=expected)return 12;
    if(privateLanAddressAllowed(peer,0xc0a80001))return 13;
    if(privateLanAddressAllowed(0x08080808,local))return 14;
    if(!privateLanAddressAllowed(0x64400001,0x64400002))return 15;
    if(!privateLanAddressAllowed(0xc0a80001,0xc0a80002))return 16;
    if(privateLanAddressAllowed(0x08080808,0xc0a80002))return 17;
    PrivateRecoveryProgressScope s(nullptr);
    recoveryProgress(RecoveryStage::Replay,648,900);
    std::puts("PRIVATE_LAN_ADDRESS_PROGRESS_HEADERS_PASS");
    return 0;
}
