#pragma once

// Recovery is a consented LAN match feature, not an IP range whitelist.
// LAN's roster uses host-order IPv4 addresses. Only reject invalid endpoints;
// the lobby roster and authenticated session establish eligibility.
inline bool privateLanEndpointValid(unsigned ip)
{
    const unsigned first = ip >> 24;
    return first != 0 && first < 224; // excludes unspecified, multicast and limited broadcast
}
