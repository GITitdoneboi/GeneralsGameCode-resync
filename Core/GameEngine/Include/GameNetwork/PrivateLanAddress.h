#pragma once

// Private addresses are accepted as before. 26/8 is not an RFC1918
// range: allow it only when both endpoints use the installed Radmin VPN
// interface and the destination has an on-link route through that adapter.
#include <winsock.h>
#include <iphlpapi.h>
#include <cstring>
#include <vector>

inline bool privateLanRadminRoute(unsigned ip, unsigned local)
{
    if ((ip >> 24) != 26 || (local >> 24) != 26) return false;
    static HMODULE module = LoadLibraryExW(L"iphlpapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!module) return false;
    using AdaptersFn = ULONG (WINAPI *)(PIP_ADAPTER_INFO, PULONG);
    using RouteFn = DWORD (WINAPI *)(DWORD, DWORD, PMIB_IPFORWARDROW);
    static auto adapters = reinterpret_cast<AdaptersFn>(GetProcAddress(module, "GetAdaptersInfo"));
    static auto route = reinterpret_cast<RouteFn>(GetProcAddress(module, "GetBestRoute"));
    if (!adapters || !route) return false;

    ULONG bytes = 0;
    if (adapters(nullptr, &bytes) != ERROR_BUFFER_OVERFLOW ||
        bytes < sizeof(IP_ADAPTER_INFO) || bytes > 1024 * 1024) return false;
    std::vector<unsigned char> storage(bytes);
    auto *first = reinterpret_cast<PIP_ADAPTER_INFO>(storage.data());
    if (adapters(first, &bytes) != ERROR_SUCCESS) return false;
    for (auto *a = first; a; a = a->Next) {
        if (strcmp(a->Description, "Famatech Radmin VPN Ethernet Adapter") != 0) continue;
        for (auto *address = &a->IpAddressList; address; address = address->Next) {
            if (inet_addr(address->IpAddress.String) != htonl(local)) continue;
            if (ip == local) return true;
            MIB_IPFORWARDROW best = {};
            if (route(htonl(ip), htonl(local), &best) != ERROR_SUCCESS) return false;
            return best.dwForwardIfIndex == a->Index && best.dwForwardNextHop == 0 &&
                (ntohl(best.dwForwardMask) & 0xff000000u) == 0xff000000u &&
                (ntohl(best.dwForwardDest) >> 24) == 26;
        }
    }
    return false;
}

inline bool privateLanAddressAllowed(unsigned ip, unsigned local)
{
    if ((ip >> 24) == 26 || (local >> 24) == 26)
        return privateLanRadminRoute(ip, local);
    return (ip >> 24) == 10 || (ip >> 24) == 127 ||
        (ip & 0xfff00000u) == 0xac100000u ||
        (ip & 0xffff0000u) == 0xc0a80000u ||
        (ip & 0xffc00000u) == 0x64400000u ||
        (ip & 0xffff0000u) == 0xa9fe0000u;
}
