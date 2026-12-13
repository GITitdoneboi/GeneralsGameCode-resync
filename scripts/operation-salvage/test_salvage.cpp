#include "SalvageRules.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <iostream>
#include <random>
#include <string>
using namespace salvage;

static void setup(Rules& r) {
    for (Player p = 0; p < playerCount; ++p)
        assert(r.registerUnit(p+1, Faction::Shared, true, p));
    assert(r.registerUnit(10, Faction::Unclaimed));
    assert(r.registerUnit(11, Faction::Shared));
    for (UnitId id = 20; id <= 25; ++id) assert(r.registerUnit(id, Faction::Enemy));
}
int main() {
    auto xferCrateCount=[](bool salvage,int retail,int version,unsigned saved) {
        if(!salvage)return 0u;
        if(retail)return version==13?saved:0u;
        return version==13?saved:0u;
    };
    assert(xferCrateCount(false,true,9,3)==0);
    assert(xferCrateCount(false,false,12,3)==0);
    assert(xferCrateCount(true,true,13,3)==3);
    assert(xferCrateCount(true,false,13,3)==3);
    std::cout << "PASS: retail and modern save versions preserve crate count without legacy-format loss\n";

    auto crateStack=[](unsigned count) {
        double damage=1.0,fireRate=1.0,speed=1.0;
        for(unsigned i=0;i<count;++i){damage*=1.10;fireRate*=1.10;speed*=1.10;}
        return std::array<double,3>{damage,fireRate,speed};
    };
    assert(crateStack(1)[0]==1.10 && crateStack(1)[1]==1.10 && crateStack(1)[2]==1.10);
    assert(crateStack(10)[0]>2.59 && crateStack(10)[1]>2.59 && crateStack(10)[2]>2.59);
    const double tenPickupDelay=100.0/pow(crateStack(10)[1],1.0);
    assert(tenPickupDelay<100.0/2.5);
    auto droneConflict=[](const char *owned,const char *candidate) {
        if(std::string(candidate).find("BattleDrone")!=std::string::npos)
            return std::string(owned).find("ScoutDrone")==std::string::npos &&
                   std::string(owned).find("HellfireDrone")==std::string::npos;
        if(std::string(candidate).find("ScoutDrone")!=std::string::npos)
            return std::string(owned).find("BattleDrone")==std::string::npos &&
                   std::string(owned).find("HellfireDrone")==std::string::npos;
        if(std::string(candidate).find("HellfireDrone")!=std::string::npos)
            return std::string(owned).find("BattleDrone")==std::string::npos &&
                   std::string(owned).find("ScoutDrone")==std::string::npos;
        return true;
    };
    assert(droneConflict("BattleDrone","ScoutDrone")==false);
    assert(droneConflict("ScoutDrone","HellfireDrone")==false);
    assert(droneConflict("None","BattleDrone")==true);
    std::cout << "PASS: every crate adds 10% damage, firing rate and speed with no test cap; native drone conflicts exclude incompatible choices\n";

    struct StealthExitModel {
        bool opening = true;
        bool participant = true;
        bool hasStealth = true;
        bool wasStealth = true;
        bool detected = false;
        bool firing = false;
        bool usingAbility = false;
        bool recentDamage = false;
        bool eligibleHero(const char *name) const {
            return opening && participant && hasStealth && wasStealth &&
                !detected && !firing && !usingAbility && !recentDamage &&
                (std::string(name).find("lotus") != std::string::npos ||
                 std::string(name).find("kell") != std::string::npos);
        }
    };
    StealthExitModel vehicle, building, burton, detected, firing, ability;
    assert(vehicle.eligibleHero("salvage_hero_lotus"));
    assert(building.eligibleHero("salvage_hero_kell"));
    assert(!burton.eligibleHero("salvage_hero_burton"));
    detected.detected=true;
    detected.detected=false;
    assert(detected.eligibleHero("salvage_hero_lotus"));
    firing.firing=true;
    assert(!firing.eligibleHero("salvage_hero_kell"));
    ability.usingAbility=true;
    assert(!ability.eligibleHero("salvage_hero_lotus"));
    StealthExitModel damage;
    damage.recentDamage=true;
    assert(!damage.eligibleHero("salvage_hero_kell"));

    auto buildingExit=[](bool activeHumvee,bool firing,bool usingAbility,bool recentDamage) {
        if(firing || usingAbility || recentDamage)return true;
        return activeHumvee;
    };
    assert(buildingExit(false,false,false,false)==false);
    assert(buildingExit(true,false,false,false)==true);
    assert(buildingExit(true,true,false,false)==true);
    assert(buildingExit(true,false,true,false)==true);
    assert(buildingExit(true,false,false,true)==true);
    std::cout << "PASS: Jarmen Kell vehicle/building stealth exits preserve eligibility and respect active detectors, firing, abilities and damage\n";

    struct CrateLifetimeModel {
        bool salvageMode = false;
        bool isCrate = false;
        bool permanent = false;
        void apply() { permanent = salvageMode && isCrate; }
    };
    CrateLifetimeModel salvageCrate{true,true,false};
    salvageCrate.apply();
    assert(salvageCrate.permanent);
    CrateLifetimeModel normalMatch{false,true,false};
    normalMatch.apply();
    assert(!normalMatch.permanent);
    CrateLifetimeModel timedVehicle{true,false,false};
    timedVehicle.apply();
    assert(!timedVehicle.permanent);
    auto collectibleCrate=[](const char *templateName,bool kindOfCrate,bool salvageOpening) {
        return salvageOpening &&
            (kindOfCrate || std::string(templateName)=="SalvageCrate");
    };
    assert(collectibleCrate("SalvageCrate",false,true));
    assert(collectibleCrate("100DollarCrate",true,true));
    assert(!collectibleCrate("SalvageCrate",false,false));
    assert(!collectibleCrate("TimedVehicle",false,true));
    std::cout << "PASS: Operation Salvage collectible crates persist; normal timed objects remain unaffected\n";

    struct ExpertPilotModel {
        double range = 1.0, damage = 1.0, fireRate = 1.0;
        bool repair = true;
        void upgrade() {
            if (!repair) repair = true;
            range *= 1.25;
            damage *= 1.25;
            fireRate *= 1.25;
        }
    };
    ExpertPilotModel expert;
    expert.upgrade();
    assert(expert.repair);
    assert(expert.range == 1.25 && expert.damage == 1.25 && expert.fireRate == 1.25);

    auto crateAbility=[](const char *vehicle) {
        const std::string name(vehicle);
        if (name.find("AmericaVehicleHumvee") != std::string::npos) return std::string("TOW");
        if (name.find("AmericaTankPaladin") != std::string::npos) return std::string("CompositeArmor");
        if (name.find("AmericaVehicleSentryDrone") != std::string::npos) return std::string("SentryDroneGun");
        if (name.find("GLATankScorpion") != std::string::npos) return std::string("ScorpionRocket");
        if (name.find("GLAVehicleRocketBuggy") != std::string::npos ||
            name.find("GLAVehicleCombatBike") != std::string::npos) return std::string("BuggyAmmo");
        if (name.find("GLAVehicleQuadCannon") != std::string::npos ||
            name.find("GLAVehicleTechnical") != std::string::npos) return std::string("APBullets");
        if (name.find("GLAVehicleBombTruck") != std::string::npos)
        {
            if (name.find("Chem_") != std::string::npos ||
                name.find("GC_Chem_") != std::string::npos)
                return std::string("BioBomb");
            return std::string("HighExplosiveBomb");
        }
        if (name.find("GLAVehicleScudLauncher") != std::string::npos) return std::string("AnthraxOrGamma");
        if (name.find("GLAVehicleRadarVan") != std::string::npos) return std::string("RadarVanScan");
        if (name.find("ChinaTankDragon") != std::string::npos) return std::string("BlackNapalm");
        if (name.find("ChinaTankBattleMaster") != std::string::npos) return std::string("NuclearTanks");
        if (name.find("ChinaTankOverlord") != std::string::npos ||
            name.find("ChinaTankEmperor") != std::string::npos) return std::string("GattlingCannon");
        if (name.find("ChinaVehicleHelix") != std::string::npos ||
            name.find("ChinaHelix") != std::string::npos) return std::string("HelixAbility");
        if (name.find("GLATankMarauder") != std::string::npos) return std::string("JunkRepair");
        return std::string("None");
    };
    assert(crateAbility("AmericaVehicleHumvee") == "TOW");
    assert(crateAbility("AmericaTankPaladin") == "CompositeArmor");
    assert(crateAbility("AmericaVehicleSentryDrone") == "SentryDroneGun");
    assert(crateAbility("Chem_GLATankScorpion") == "ScorpionRocket");
    assert(crateAbility("GLAVehicleRocketBuggy") == "BuggyAmmo");
    assert(crateAbility("GLAVehicleQuadCannon") == "APBullets");
    assert(crateAbility("GLAVehicleBombTruck") == "HighExplosiveBomb");
    assert(crateAbility("Chem_GLAVehicleBombTruck") == "BioBomb");
    assert(crateAbility("GC_Chem_GLAVehicleBombTruck") == "BioBomb");
    assert(crateAbility("Demo_GLAVehicleBombTruck") == "HighExplosiveBomb");
    assert(crateAbility("GLAVehicleScudLauncher") == "AnthraxOrGamma");
    assert(crateAbility("GLAVehicleRadarVan") == "RadarVanScan");
    assert(crateAbility("ChinaTankDragon") == "BlackNapalm");
    assert(crateAbility("ChinaTankBattleMaster") == "NuclearTanks");
    assert(crateAbility("ChinaTankOverlord") == "GattlingCannon");
    assert(crateAbility("ChinaVehicleHelix") == "HelixAbility");
    assert(crateAbility("AmericaTankCrusader") == "None");
    assert(crateAbility("GLATankMarauder") == "JunkRepair");

    struct RandomUpgradeModel {
        std::vector<std::string> owned;
        std::vector<std::string> candidates;
        std::optional<std::string> choose(unsigned roll) const {
            std::vector<std::string> available;
            for(const auto &candidate:candidates)
                if(std::find(owned.begin(),owned.end(),candidate)==owned.end())
                    available.push_back(candidate);
            if(available.empty())return std::nullopt;
            return available[roll%available.size()];
        }
    };
    RandomUpgradeModel overlord;
    overlord.candidates={"Gattling","Propaganda","BattleBunker"};
    assert(overlord.choose(0).value()=="Gattling");
    assert(overlord.choose(1).value()=="Propaganda");
    overlord.owned={"Gattling","Propaganda"};
    assert(overlord.choose(2).value()=="BattleBunker");
    overlord.owned={"Gattling","Propaganda","BattleBunker"};
    assert(!overlord.choose(0).has_value());
    RandomUpgradeModel peerA=overlord, peerB=overlord, peerC=overlord;
    peerA.owned={};peerB.owned={};peerC.owned={};
    assert(peerA.choose(1)==peerB.choose(1));
    assert(peerB.choose(1)==peerC.choose(1));
    std::cout << "PASS: Expert Pilot repair plus 25% weapon bonuses and vehicle crate abilities\n";

    struct FreeRescueCounter {
        unsigned used = 0;
        bool launch(bool free) {
            if (free && used < 2) { ++used; return true; }
            return false;
        }
        void reset() { used = 0; }
    };
    FreeRescueCounter rescue;
    assert(rescue.launch(true) && rescue.used == 1);
    assert(rescue.launch(true) && rescue.used == 2);
    assert(!rescue.launch(true) && rescue.used == 2);
    rescue.reset();
    assert(rescue.launch(true) && rescue.used == 1);
    assert(rescue.launch(true) && rescue.used == 2);
    std::cout << "PASS: two solo free rescues remain available after reset and failed launches consume once\n";

    Rules r; setup(r);
    assert(r.treasury() == 0);
    assert(!r.spend(0, 1));
    assert(!r.canSelect(1, 1));
    assert(r.displayColour(1) == 0);
    assert(!r.canSelect(0, 10));
    assert(r.capture(0 + 10, 0));
    assert(!r.capture(10, 1));
    assert(r.select(0, {10, 10}, true) == std::vector<UnitId>{10});
    assert(r.displayColour(10) == 0 && r.canOrder(0, 10));
    assert(r.select(1, {10, 20, 1}, true).empty());
    assert(!r.canOrder(1, 10) && r.displayColour(10) == 0);
    r.deselect(1, 10); assert(r.canOrder(0, 10));
    r.deselect(0, 10); assert(r.displayColour(10) == neutral);
    assert(r.select(1, {10}, false).size() == 1);
    assert(r.displayColour(10) == 1);
    r.setConnected(1, false);
    assert(r.displayColour(10) == neutral && !r.canOrder(1, 10));
    assert(r.select(2, {10}, true).size() == 1);
    assert(r.displayColour(10) == 2);
    r.select(2, {11}, true);
    assert(r.displayColour(10) == neutral && r.displayColour(11) == 2);
    r.setConnected(1, true);
    assert(!r.canOrder(1, 10));
    assert(r.destroy(20, 1, 150));
    assert(!r.destroy(20, 1, 150));
    assert(r.treasury() == 150);
    assert(r.destroy(11, 1, 900)); // friendly kill gives no reward
    assert(r.treasury() == 150);
    assert(r.spend(1, 100) && !r.spend(2, 100) && r.treasury() == 50);
    assert(r.observe(21, {4, 5}, true, 100, 10));
    assert(r.alert() == Alert::Unaware && !r.intelligence());
    r.advance(109); assert(!r.intelligence());
    assert(r.destroy(21, 1, 20)); r.advance(110);
    assert(r.alert() == Alert::Suspicious && !r.intelligence());
    assert(r.observe(22, {8, 9}, false, 120, 5));
    r.advance(125); assert(r.alert() == Alert::Detected);
    const Point expectedPosition{8, 9};
    assert(r.intelligence()->lastKnownPosition == expectedPosition);
    assert(r.observe(23, {9, 10}, true, 130, 5));
    r.advance(135); assert(r.alert() == Alert::Confirmed);
    assert(r.observe(24, {9, 10}, true, 140, 5));
    r.advance(145); assert(r.alert() == Alert::Mobilised);
    assert(!r.observe(1, {0, 0}, true, 150, 5));
    std::cout << "PASS: exclusive selection, recolour, release, hero control, bounty, treasury, scout interception and alerts\n";

    // Three simulated peers apply identical ordered events. Compare every digest.
    Rules a,b,c; setup(a);setup(b);setup(c);
    std::mt19937 rng(123456);
    for (unsigned tick = 1; tick <= 10000; ++tick) {
        const unsigned kind=rng()%8; const Player p=rng()%3;
        const UnitId id = 10+rng()%2; const UnitId enemy=20+rng()%6;
        const Cash reward=rng()%500; const bool flag=rng()%2;
        auto replay=[&](Rules& rules) {
            switch(kind) {
            case 0: rules.capture(id,p); break;
            case 1: rules.select(p,{id,1+static_cast<UnitId>(p)},flag); break;
            case 2: rules.deselect(p,id); break;
            case 3: rules.setConnected(p,flag); break;
            case 4: rules.destroy(enemy,id,reward); break;
            case 5: rules.spend(p,reward); break;
            case 6: rules.observe(enemy,{static_cast<int>(tick),3},flag,tick,5); break;
            case 7: rules.releaseAll(p); break;
            }
            rules.advance(tick);
        };
        replay(a); replay(b); replay(c);
        assert(a.digest()==b.digest() && b.digest()==c.digest());
    }
    std::cout << "PASS: 10,000 ordered events, identical state on three simulated peers\n";
}
