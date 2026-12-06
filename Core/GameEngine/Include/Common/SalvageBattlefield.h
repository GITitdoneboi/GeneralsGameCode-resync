#pragma once

#include "Common/AsciiString.h"
#include "Common/GameType.h"

struct SalvageBattlefield
{
    const char *path;
    const wchar_t *displayName;
    bool usaPier;
    // The camera follows the first hero's legal insertion position.
    Real heroX, heroY;
    Real hqX, hqY;
    Real alternateHqX, alternateHqY;
    Real radarX, radarY;
    Real baseAngle;
    Real supplyForward, supplyLateral;
    Real forwardFraction;
    Int patrolRouteLimit;
    Int terrainBoundary = 0;
    Real extraSupplySites[3][2] = {};
};

// Non-USA positions are candidates. Scenario startup checks the loaded terrain.
inline constexpr SalvageBattlefield salvageBattlefields[] = {
    {"Maps\\MD_USA05\\MD_USA05.map", L"Operation Salvage - USA 5", true,
        495, 1342, 0, 0, 0, 0, 0, 0, 0, 460, 70, 0.58f, 16},
    {"Maps\\MD_CHI04\\MD_CHI04.map", L"Operation Salvage - China 4", false,
        2480, 300, 400, 3120, 0, 0, 4382.70f, 4231.56f, -0.75f, 460, 70, 0.58f, 18,
        34, {{2500, 4700}, {150, 1700}, {1419.65f, 150}}},
    {"Maps\\MD_GLA05\\MD_GLA05.map", L"Operation Salvage - GLA 5", false,
        550, 350, 3820, 3870, 3350, 2040, 2050, 1670, -2.35f, 460, 70, 0.58f, 14},
    {"Maps\\MD_CHI05\\MD_CHI05.map", L"Operation Salvage - China 5", false,
        3420, 3020, 960, 600, 0, 0, 2050, 1720, 0.75f, 460, 70, 0.58f, 12},
};

inline const SalvageBattlefield *findSalvageBattlefield(const AsciiString &path)
{
    for (const auto &battlefield : salvageBattlefields)
        if (path.endsWithNoCase(battlefield.path))
            return &battlefield;
    return nullptr;
}
