#pragma once
#include <array>
#include <deque>
#include <utility>

#include "game.hpp"

namespace props {

inline double clock_ = 0;
inline constexpr Quat kNoTurn{};
inline constexpr Color kColors[]{{1, 0.5f, 0}, {0.2f, 0.45f, 0.85f}, {0.9f, 0.15f, 0.15f}, {0.2f, 0.75f, 0.3f},
                                 {0.6f, 0.25f, 0.85f}, {1, 0.45f, 0.7f}, {1, 1, 1}, {0.05f, 0.05f, 0.05f}};

struct Pool {
    size_t cap;
    double life;
    std::deque<std::pair<game::Object, double>> items = {};
    void add(game::Object o) {
        if (items.size() >= cap) pop();
        items.emplace_back(std::move(o), clock_);
    }
    void pop() { items.front().first.destroy(); items.pop_front(); }
    void expire() { while (life > 0 && !items.empty() && clock_ - items.front().second > life) pop(); }
    void clear() { while (!items.empty()) pop(); }
};

template <size_t N>
struct Props {
    std::array<game::Object, N> items;
    template <class Make>
    void ensure(Make make) {
        for (size_t i = 0; i < N; i++)
            if (!items[i].alive()) { items[i].destroy(); items[i] = make(i); }
    }
    void clear() { for (auto& o : items) o.destroy(); }
};
inline game::Object cube(Vec3 size, Color c, bool solid = false) { return game::Object::shape(game::Shape::Cube, size, c, solid); }
inline game::Object ball(float size, Color c, bool solid = false) { return game::Object::shape(game::Shape::Ball, {size, size, size}, c, solid); }

struct Every {
    double last = -1;
    bool operator()(double interval) {
        if (clock_ - last < interval) return false;
        last = clock_;
        return true;
    }
};

}
