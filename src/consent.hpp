#pragma once
#include <algorithm>
#include <cmath>
#include <map>
#include <string>

#include "math.hpp"

class Consent {
public:
    static constexpr double kAsk = 60, kHold = 3, kGone = 5;

    static bool handOnHead(Vec3 head, Vec3 hand) {
        Vec3 d = hand - head;
        return d.y > 0.02f && d.y < 0.5f && std::sqrt(d.x * d.x + d.z * d.z) < 0.25f;
    }
    void clear() { *this = {}; }
    void ask(double now) { until_ = now + kAsk; }
    int asking(double now) const { return static_cast<int>(std::ceil(std::clamp(until_ - now, 0.0, kAsk))); }
    void enter(std::string const& lobby) { if (lobby != lobby_) clear(), lobby_ = lobby; }
    void see(int who, bool onHead, double now) {
        auto& p = people_[who];
        if (now - p.seen > 0.5) p.since = -1;
        p.seen = now;
        if (!onHead) { p.since = -1; p.done = false; return; }
        if (p.done) return;
        if (p.since < 0) p.since = now;
        if (!p.agreed && (now > until_ || p.since < until_ - kAsk)) { p.since = now > until_ ? -1 : now; return; }
        if (now - p.since < kHold) return;
        p.agreed = !p.agreed, p.done = true;
    }
    void tidy(double now) { std::erase_if(people_, [now](auto& p) { return now - p.second.seen > kGone; }); }
    bool agreed(int who) const { auto p = people_.find(who); return p != people_.end() && p->second.agreed; }
    int count() const { return static_cast<int>(std::count_if(people_.begin(), people_.end(), [](auto& p) { return p.second.agreed; })); }
    int around() const { return static_cast<int>(people_.size()); }

private:
    struct Person { double seen = -100, since = -1; bool agreed = false, done = false; };
    std::map<int, Person> people_;
    std::string lobby_;
    double until_ = -100;
};
