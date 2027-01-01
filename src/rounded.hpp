#pragma once
#include <algorithm>
#include <vector>

#include "game.hpp"
#include "menu_state.hpp"

class Rounded {
public:
    bool alive() const { return !parts_.empty() && parts_[0].object.alive(); }

    void build(menu::Box const& box, float radius, int slices = 0) {
        destroy();
        at_ = box.pos;
        Vec3 s = box.size;
        float r = std::min({radius, s.y / 2, s.z / 2}), y = s.y - 2 * r, z = s.z - 2 * r;
        auto cube = [this](Vec3 offset, Vec3 size, float level) {
            if (size.y > 1e-5f && size.z > 1e-5f)
                parts_.push_back({game::Object::shape(game::Shape::Cube, size, {}, false), offset, size, {}, level});
        };
        if (slices) {
            cube({0, 0, (z + r) / 2}, {s.x, y, r}, 0);
            cube({0, 0, -(z + r) / 2}, {s.x, y, r}, 1);
            float h = z / static_cast<float>(slices);
            for (int i = 0; i < slices; i++) {
                float n = static_cast<float>(i) + 0.5f;
                cube({0, 0, z / 2 - h * n}, {s.x, s.y, h}, n / static_cast<float>(slices));
            }
        } else {
            cube({}, {s.x, y, s.z}, 0);
            cube({}, {s.x, s.y, z}, 0);
        }
        Vec3 corner{2 * r, s.x / 2 - 0.0002f, 2 * r};
        constexpr Quat kFlat{0, 0, -menu::kHalf, menu::kHalf};
        for (float side : {-1.0f, 1.0f})
            for (float end : {-1.0f, 1.0f}) {
                if ((side > 0 && y < 1e-5f) || (end > 0 && z < 1e-5f)) continue;
                parts_.push_back({game::Object::shape(game::Shape::Column, corner, {}, false), {0, side * y / 2, end * z / 2}, corner, kFlat,
                                  end > 0 ? 0.0f : 1.0f});
            }
    }
    void destroy() { for (auto& p : parts_) p.object.destroy(); parts_.clear(); }
    void setVisible(bool on) { for (auto& p : parts_) p.object.setVisible(on); }
    void setColor(Color c) { for (auto& p : parts_) p.object.setColor(c); }
    template <class F> void setColors(F colorAt) { for (auto& p : parts_) p.object.setColor(colorAt(p.level)); }
    void place(Pose hand, float scale, bool resize, float sink = 0) {
        for (auto& p : parts_) {
            if (resize) p.object.setSize(p.size * scale);
            p.object.setPose(hand * Pose{(at_ + p.offset - Vec3{sink, 0, 0}) * scale, p.rot});
        }
    }

private:
    struct Part { game::Object object; Vec3 offset, size; Quat rot; float level; };
    std::vector<Part> parts_;
    Vec3 at_;
};
