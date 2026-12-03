// Operation: Salvage - standalone deterministic mode-rules prototype.
// Integration must invoke these transitions on the synchronized simulation,
// never directly on mouse input or unsynchronized network callbacks.
#pragma once
#include <array>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <vector>

namespace salvage {
using Player = std::uint8_t;
using UnitId = std::uint32_t;
using Tick = std::uint64_t;
using Cash = std::uint64_t;
constexpr Player neutral = 3;
constexpr std::size_t playerCount = 3;
enum class Faction : std::uint8_t { Unclaimed, Shared, Enemy };
enum class Alert : std::uint8_t { Unaware, Suspicious, Detected, Confirmed, Mobilised };
struct Point {
    std::int32_t x{}, y{};
    bool operator==(const Point& other) const { return x == other.x && y == other.y; }
};
struct Unit {
    Faction faction;
    bool hero = false;
    Player originalCommander = neutral;
    Player reservation = neutral;
    bool alive = true;
};
struct Sighting {
    Point position;
    bool base;
    Tick reportAt;
};
struct Intelligence {
    Point lastKnownPosition;
    bool baseDiscovered = false;
};
class Rules {
public:
    bool active(Player player) const {
        return player < playerCount && connected_[player];
    }
    // Unit registration and captures are simulation events, not client claims.
    bool registerUnit(UnitId id, Faction faction, bool hero = false,
                      Player commander = neutral) {
        if (!id || (hero && (faction != Faction::Shared || commander >= playerCount))
            || (!hero && commander != neutral)) return false;
        return units_.emplace(id, Unit{faction, hero, commander}).second;
    }
    bool capture(UnitId id, Player player) {
        auto it = units_.find(id);
        if (!active(player) || it == units_.end() || !it->second.alive ||
            it->second.faction != Faction::Unclaimed) return false;
        it->second.faction = Faction::Shared;
        return true;
    }
    bool canSelect(Player p, UnitId id) const {
        auto it = units_.find(id);
        if (!active(p) || it == units_.end()) return false;
        const auto& u = it->second;
        return u.alive && u.faction == Faction::Shared &&
            (!u.hero || u.originalCommander == p) &&
            (u.reservation == neutral || u.reservation == p);
    }
    // Every peer applies commands in the same simulation message order.
    // Replacement releases the old selection before acquiring new IDs.
    std::vector<UnitId> select(Player p, const std::vector<UnitId>& ids, bool replace) {
        std::vector<UnitId> accepted;
        if (!active(p)) return accepted;
        if (replace) releaseAll(p);
        std::set<UnitId> unique;
        for (auto id : ids) {
            if (!unique.insert(id).second || !canSelect(p, id)) continue;
            units_.at(id).reservation = p;
            accepted.push_back(id);
        }
        return accepted;
    }
    void deselect(Player p, UnitId id) {
        auto it = units_.find(id);
        if (it != units_.end() && p < playerCount && it->second.reservation == p)
            it->second.reservation = neutral;
    }
    void releaseAll(Player p) {
        if (p >= playerCount) return;
        for (auto& item : units_) if (item.second.reservation == p)
            item.second.reservation = neutral;
    }
    void setConnected(Player p, bool connected) {
        if (p >= playerCount) return;
        connected_[p] = connected;
        if (!connected) releaseAll(p);
    }
    bool canOrder(Player p, UnitId id) const {
        auto it = units_.find(id);
        return canSelect(p, id) && it->second.reservation == p;
    }
    Player displayColour(UnitId id) const {
        auto it = units_.find(id);
        if (it == units_.end() || !it->second.alive || it->second.faction != Faction::Shared)
            return neutral;
        const auto& u = it->second;
        return u.hero ? u.originalCommander : u.reservation;
    }
    Cash treasury() const { return cash_; }
    // Amount must be supplied by the real engine's existing Cash Bounty
    // calculation after attribution of an enemy kill. Never accept client money.
    bool destroy(UnitId victim, std::optional<UnitId> attacker, Cash engineBounty) {
        auto it = units_.find(victim);
        if (it == units_.end() || !it->second.alive) return false;
        auto& u = it->second;
        const auto source = attacker ? units_.find(*attacker) : units_.end();
        if (u.faction == Faction::Enemy && source != units_.end() &&
            source->second.faction == Faction::Shared && *attacker != victim) {
            // A dead attacker's already-launched projectile may still kill.
            // Saturation prevents wraparound; the engine adapter should clamp
            // to the supported money range when connecting to Player money.
            cash_ += engineBounty > std::numeric_limits<Cash>::max() - cash_
                ? std::numeric_limits<Cash>::max() - cash_ : engineBounty;
        }
        u.alive = false;
        u.reservation = neutral;
        // A destroyed scout cannot transmit a pending report.
        if (pendingReports_.erase(victim)) suspicious_ = true;
        return true;
    }
    // Debit only after the host simulation validates a build or purchase.
    bool spend(Player p, Cash cost) {
        if (!active(p) || cost > cash_) return false;
        cash_ -= cost;
        return true;
    }
    // Map/AI adapter must call this only for a real enemy scout that has
    // acquired legal LOS. No access to hidden positions is granted by Rules.
    bool observe(UnitId scout, Point pos, bool base, Tick now, Tick latency) {
        auto it = units_.find(scout);
        if (it == units_.end() || it->second.faction != Faction::Enemy ||
            !it->second.alive || !latency ||
            latency > std::numeric_limits<Tick>::max() - now) return false;
        return pendingReports_.emplace(scout, Sighting{pos, base, now + latency}).second;
    }
    void advance(Tick now) {
        for (auto it = pendingReports_.begin(); it != pendingReports_.end();) {
            if (it->second.reportAt > now) { ++it; continue; }
            if (!intelligence_) intelligence_ = Intelligence{it->second.position, it->second.base};
            else {
                intelligence_->lastKnownPosition = it->second.position;
                intelligence_->baseDiscovered |= it->second.base;
            }
            if (reports_ < 3) ++reports_;
            it = pendingReports_.erase(it);
        }
    }
    Alert alert() const {
        if (reports_ >= 3 && intelligence_ && intelligence_->baseDiscovered)
            return Alert::Mobilised;
        if (intelligence_) return intelligence_->baseDiscovered ? Alert::Confirmed : Alert::Detected;
        return suspicious_ ? Alert::Suspicious : Alert::Unaware;
    }
    const std::optional<Intelligence>& intelligence() const { return intelligence_; }
    // Ordered state digest for peer replay tests, not cryptographic security.
    std::uint64_t digest() const {
        std::uint64_t h = 14695981039346656037ULL;
        const auto mix = [&h](std::uint64_t v) {
            for (int i = 0; i < 8; ++i) { h ^= v & 255; h *= 1099511628211ULL; v >>= 8; }
        };
        mix(cash_); for (auto c : connected_) mix(c);
        mix(units_.size());
        for (const auto& [id, u] : units_) {
            mix(id); mix(static_cast<unsigned>(u.faction)); mix(u.hero);
            mix(u.originalCommander); mix(u.reservation); mix(u.alive);
        }
        mix(pendingReports_.size());
        for (const auto& [id, s] : pendingReports_) {
            mix(id); mix(static_cast<std::uint32_t>(s.position.x));
            mix(static_cast<std::uint32_t>(s.position.y)); mix(s.base); mix(s.reportAt);
        }
        mix(suspicious_); mix(reports_); mix(intelligence_.has_value());
        if (intelligence_) {
            mix(static_cast<std::uint32_t>(intelligence_->lastKnownPosition.x));
            mix(static_cast<std::uint32_t>(intelligence_->lastKnownPosition.y));
            mix(intelligence_->baseDiscovered);
        }
        return h;
    }
private:
    std::map<UnitId, Unit> units_;
    std::array<bool, playerCount> connected_{{true, true, true}};
    Cash cash_ = 0;
    std::map<UnitId, Sighting> pendingReports_;
    std::optional<Intelligence> intelligence_;
    bool suspicious_ = false;
    unsigned reports_ = 0;
};
}
