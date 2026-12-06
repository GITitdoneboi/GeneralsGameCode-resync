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
    Real radarAngleOffset = 0.0f;
    bool useConfiguredMainSupply = false;
};

// Non-USA positions are candidates. Scenario startup checks the loaded terrain.
inline constexpr SalvageBattlefield salvageBattlefields[] = {
    {"Maps\\MD_USA05\\MD_USA05.map", L"Breakwater Landing", true,
        495, 1342, 0, 0, 0, 0, 0, 0, 0, 460, 70, 0.58f, 16},
    {"Maps\\MD_CHI04\\MD_CHI04.map", L"Frostline Ravine", false,
        2480, 300, 400, 3120, 0, 0, 3150, 2850, -0.75f, 460, 70, 0.58f, 18,
        34, {{2500, 4700}, {115, 1170}, {1419.65f, 150}}, -1.5707963268f},
    {"Maps\\MD_GLA05\\MD_GLA05.map", L"Dustwater Crossing", false,
        550, 350, 3820, 3870, 3350, 2040, 2050, 1670, -2.35f, 460, 70, 0.58f, 14},
    {"Maps\\MD_CHI05\\MD_CHI05.map", L"Iron Gorge", false,
        2725, 169, 450, 3504, 0, 0, 2050, 1720, 0.75f, 460, 70, 0.58f, 12,
        0, {{315, 3410}, {560, 3650}, {0, 0}}, 0.0f, true},
};

inline const SalvageBattlefield *findSalvageBattlefield(const AsciiString &path)
{
    for (const auto &battlefield : salvageBattlefields)
        if (path.endsWithNoCase(battlefield.path))
            return &battlefield;
    return nullptr;
}
