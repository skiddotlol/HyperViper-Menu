#include "visual.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <ctime>
#include <map>
#include <utility>

#include "menu_state.hpp"
#include "models.hpp"

using game::Bone, game::Model, game::Need, game::Object, game::PanelMesh, game::Picture, game::Shape;

namespace {

constexpr Vec3 kUp{0, 1, 0};
double now_ = 0;

float smooth(float from, float to, float x) {
    float t = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}
struct Every {
    double last = -100;
    bool operator()(double interval) {
        if (now_ >= last && now_ - last < interval) return false;
        last = now_;
        return true;
    }
};
menu::Theme const& theme(int t = menuSettings.theme) { return menu::kThemes[static_cast<size_t>(t)]; }

enum Look { kChrome, kRubber, kGold, kDark, kSkin, kLooks };
constexpr int kTile = 128, kColumns = 4, kRows = 2;

Color lit(Look look, Vec3 n) {
    Vec3 light = normalized({-0.45f, 0.75f, 0.5f}), bounce{2 * n.z * n.x, 2 * n.z * n.y, 2 * n.z * n.z - 1};
    float d = dot(n, light), shine = std::max(0.0f, dot(bounce, light)), rim = std::pow(1 - n.z, 3.0f);
    auto grey = [](float v) { return Color{v, v, v}; };
    if (look == kChrome || look == kGold) {
        float sky = 0.55f + 0.4f * smooth(0, 0.9f, bounce.y), floor = 0.10f + 0.30f * smooth(0, -1, bounce.y);
        float v = floor + (sky - floor) * smooth(-0.06f, 0.08f, bounce.y) + 0.6f * std::pow(shine, 40.0f) + 0.15f * rim;
        return look == kChrome ? Color{v * 0.95f, v * 0.98f, v * 1.03f} : Color{v * 1.1f, v * 0.8f, v * 0.34f};
    }
    if (look == kSkin) return grey(0.24f + 0.60f * smooth(-0.7f, 1, d) + 0.36f * std::pow(shine, 16.0f) + 0.10f * rim * smooth(-0.4f, 0.8f, n.y));
    float base = look == kRubber ? 0.075f : 0.03f;
    return grey(base + base * 1.2f * std::max(0.0f, d) + 0.16f * std::pow(shine, 10.0f) + 0.10f * rim);
}
Picture const& looks() {
    static Picture const picture = [] {
        Picture p{kTile * kColumns, kTile * kRows, {}};
        p.pixels.resize(static_cast<size_t>(p.width) * static_cast<size_t>(p.height) * 4);
        for (int y = 0; y < p.height; y++)
            for (int x = 0; x < p.width; x++) {
                int tile = y / kTile * kColumns + x / kTile;
                Vec3 n{(static_cast<float>(x % kTile) + 0.5f) / kTile * 2 - 1, (static_cast<float>(y % kTile) + 0.5f) / kTile * 2 - 1, 0};
                n = n * (1 / 0.94f);
                if (float r = std::hypot(n.x, n.y); r > 0.999f) n = n * (0.999f / r);
                n.z = std::sqrt(1 - n.x * n.x - n.y * n.y);
                Color c = lit(static_cast<Look>(std::min(tile, kLooks - 1)), n);
                auto* to = &p.pixels[(static_cast<size_t>(y) * static_cast<size_t>(p.width) + static_cast<size_t>(x)) * 4];
                for (float v : {c.r, c.g, c.b, 1.0f}) *to++ = static_cast<unsigned char>(std::clamp(v, 0.0f, 1.0f) * 255 + 0.5f);
            }
        return p;
    }();
    return picture;
}
Picture const& white() {
    static Picture const picture{2, 2, std::vector<unsigned char>(16, 255)};
    return picture;
}
struct Shade {
    Vec3 eye, up;
    Vec2 at(Look look, Vec3 p, Vec3 n, float deep = 0) const {
        Vec3 v = normalized(p - eye), x = normalized(cross(up, v)), y = cross(v, x);
        float a = dot(x, n), b = dot(y, n) - deep;
        if (float r = std::hypot(a, b); r > 1) a /= r, b /= r;
        return {(static_cast<float>(look % kColumns) + 0.5f + a * 0.47f) / kColumns, (static_cast<float>(look / kColumns) + 0.5f + b * 0.47f) / kRows};
    }
};
Shade shadeFor(Vec3 eye, Pose thing, float size) {
    Quat back = inverse(thing.rot);
    return {rotate(back, eye - thing.pos) * (1 / size), rotate(back, kUp)};
}

Vec3 pointOf(std::span<int16_t const> a, size_t i) { return Vec3{static_cast<float>(a[i * 3]), static_cast<float>(a[i * 3 + 1]), static_cast<float>(a[i * 3 + 2])} * models::kModelStep; }
Vec3 slopeOf(std::span<int8_t const> a, size_t i) { return normalized({static_cast<float>(a[i * 3]), static_cast<float>(a[i * 3 + 1]), static_cast<float>(a[i * 3 + 2])}); }

class Thing {
public:
    explicit Thing(ThingData const& data) : data_(data) {}
    bool show() {
        if (model_.alive()) return true;
        if (mesh_.at.empty()) {
            for (size_t i = 0; i < data_.at.size() / 3; i++) mesh_.at.push_back(pointOf(data_.at, i)), slope_.push_back(slopeOf(data_.slope, i));
            for (size_t r = 0; r + 1 < data_.looks.size(); r += 2) look_.insert(look_.end(), data_.looks[r], static_cast<Look>(data_.looks[r + 1]));
            mesh_.triangles.assign(data_.triangles.begin(), data_.triangles.end());
            mesh_.uv.resize(mesh_.at.size());
        }
        on_ = Bone::World;
        return model_.create(Model::Solid, looks(), mesh_);
    }
    void place(Bone on, Pose at, float size, Vec3 eye, int who = game::kMe) {
        if (!model_.alive()) return;
        if (on != on_ && !model_.attach(on, who)) return;
        on_ = on;
        model_.setPose(at, {size, size, size});
        Pose world = at;
        float scale = size;
        if (auto b = on == Bone::World ? std::nullopt : game::bone(on, who)) {
            float m = game::monkeySize(who);
            world = *b * Pose{at.pos * m, at.rot};
            scale = size * m;
        }
        Shade s = shadeFor(eye, world, scale);
        for (size_t i = 0; i < slope_.size(); i++) mesh_.uv[i] = s.at(look_[i], mesh_.at[i], slope_[i]);
        model_.setUv(mesh_.uv);
    }
    void clear() { model_.destroy(); }

private:
    ThingData const& data_;
    PanelMesh mesh_;
    std::vector<Vec3> slope_;
    std::vector<Look> look_;
    Model model_;
    Bone on_ = Bone::World;
};

struct Turn {
    Vec3 x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1}, at;
    Vec3 dir(Vec3 v) const { return x * v.x + y * v.y + z * v.z; }
    Vec3 point(Vec3 v) const { return dir(v) + at; }
};
class Muscles {
public:
    bool shown() const { return model_.alive(); }
    void clear() { model_.destroy(); }
    void draw(float grown, Vec3 eye, int who = game::kMe) {
        float round = std::clamp(-grown, 0.0f, 1.0f);
        grown = std::max(0.0f, grown);
        auto torso = game::bone(Bone::Torso, who);
        std::array<std::optional<Pose>, 4> arm{game::bone(Bone::LeftUpperArm, who), game::bone(Bone::LeftForearm, who), game::bone(Bone::RightUpperArm, who), game::bone(Bone::RightForearm, who)};
        if (!torso || !arm[0] || !arm[1] || !arm[2] || !arm[3]) return;
        auto const& d = models::kMuscles;
        size_t count = d.at.size() / 3;
        if (big_.empty()) read(count);
        float size = game::monkeySize(who);
        std::array<Turn, 4> turn;
        std::array<float, 2> flex;
        for (size_t i = 0; i < 4; i++) turn[i] = fromSculpt(*torso, *arm[i], i % 2 ? models::kForearm : models::kUpperArm, i >= 2, size);
        for (size_t i = 0; i < 2; i++) {
            Vec3 a = rotate(arm[i * 2]->rot, kUp), b = rotate(arm[i * 2 + 1]->rot, kUp);
            flex[i] = smooth(0.7f, -0.7f, dot(a, b)) * std::min(grown, 1.0f);
        }
        Shade s = shadeFor(eye, *torso, size);
        for (size_t i = 0; i < count; i++) {
            auto const& p = points_[i];
            Vec3 at = small_[i] + (big_[i] - small_[i]) * grown, n = smallSlope_[i] + (slope_[i] - smallSlope_[i]) * std::min(grown, 1.0f);
            if (round > 0) at = at + (round_[i] - small_[i]) * round, n = n + (roundSlope_[i] - smallSlope_[i]) * round;
            if (p.biceps > 0) at = at + slope_[i] * (p.biceps * flex[p.right] * 0.020f);
            Vec3 to = at * p.chest, face = n * p.chest;
            auto add = [&](Turn const& t, float share) {
                if (share <= 0) return;
                to = to + t.point(at) * share;
                face = face + t.dir(n) * share;
            };
            add(turn[p.right * 2u], p.upper);
            add(turn[p.right * 2u + 1], 1 - p.chest - p.upper);
            mesh_.at[i] = to;
            mesh_.uv[i] = s.at(kSkin, to, normalized(face), p.deep * std::min(grown, 1.0f));
        }
        if (!model_.alive()) {
            if (!model_.create(Model::Solid, looks(), mesh_)) return;
            attached_ = false;
        } else {
            model_.setPoints(mesh_.at);
            model_.setUv(mesh_.uv);
        }
        if (!attached_) {
            attached_ = model_.attach(Bone::Torso, who);
            model_.setPose({}, {1, 1, 1});
        }
        model_.setColor(game::monkeyColor(who));
    }

private:
    struct Point { float chest, upper, deep, biceps; size_t right; };
    void read(size_t count) {
        auto const& d = models::kMuscles;
        Vec3 joint{models::kUpperArm.at[0], models::kUpperArm.at[1], models::kUpperArm.at[2]};
        auto axis = [](float const* a) { return Vec3{a[0], a[1], a[2]}; };
        for (size_t i = 0; i < count; i++) {
            big_.push_back(pointOf(d.at, i)), small_.push_back(pointOf(d.softAt, i));
            slope_.push_back(slopeOf(d.slope, i)), smallSlope_.push_back(slopeOf(d.softSlope, i));
            round_.push_back(pointOf(d.fatAt, i)), roundSlope_.push_back(slopeOf(d.fatSlope, i));
            Point p{static_cast<float>(d.chest[i]) / 255, static_cast<float>(d.upper[i]) / 255, static_cast<float>(d.depth[i]) / 255 * 0.55f, 0, big_[i].x > 0};
            Vec3 left = big_[i];
            if (p.right) left.x = -left.x;
            left = left - joint;
            float along = dot(left, axis(models::kUpperArm.y)), x = dot(left, axis(models::kUpperArm.x)), z = dot(left, axis(models::kUpperArm.z));
            float front = (x * -0.65f + z * 0.76f) / std::max(0.01f, std::hypot(x, z));
            p.biceps = p.upper * smooth(0.35f, 0.95f, front) * smooth(0.09f, 0.22f, along) * smooth(0.36f, 0.25f, along);
            points_.push_back(p);
        }
        mesh_.at.resize(count), mesh_.uv.resize(count);
        mesh_.triangles.assign(d.triangles.begin(), d.triangles.end());
    }
    static Turn fromSculpt(Pose torso, Pose bone, Joint const& j, bool right, float size) {
        Quat back = inverse(torso.rot);
        Vec3 axes[3]{rotate(back, rotate(bone.rot, {1, 0, 0})), rotate(back, rotate(bone.rot, {0, 1, 0})), rotate(back, rotate(bone.rot, {0, 0, 1}))};
        Vec3 was[3]{{j.x[0], j.x[1], j.x[2]}, {j.y[0], j.y[1], j.y[2]}, {j.z[0], j.z[1], j.z[2]}}, from{j.at[0], j.at[1], j.at[2]};
        if (right) {
            from.x = -from.x;
            for (auto& w : was) w.x = -w.x;
            axes[0] = axes[0] * -1;
        }
        auto turned = [&](Vec3 v) { return axes[0] * dot(was[0], v) + axes[1] * dot(was[1], v) + axes[2] * dot(was[2], v); };
        Turn t{turned({1, 0, 0}), turned({0, 1, 0}), turned({0, 0, 1}), {}};
        t.at = rotate(back, bone.pos - torso.pos) * (1 / size) - t.dir(from);
        return t;
    }
    std::vector<Vec3> big_, small_, round_, slope_, smallSlope_, roundSlope_;
    std::vector<Point> points_;
    PanelMesh mesh_;
    Model model_;
    bool attached_ = false;
};

struct Gym {
    static constexpr int kMost = 5;
    Thing dumbbell{models::kDumbbell};
    Muscles muscles;
    Object label;
    int reps = 0, held = -1;
    bool low = false, on = false;
    float grown = 0, speed = 0;
    Vec3 at, eye;
    Quat turn;
    bool placed = false;
    struct Spark { Object ball; Vec3 at, vel; double until = 0; };
    std::array<Spark, 16> sparks;
};
Gym gym;

struct Workout {
    static constexpr float kSlim = 250, kNormal = 300, kStrong = 600;
    Muscles body;
    bool on = false;
    float ran = 0, shown = -1;
    double touched = -100;
    Vec3 eye;
    float goal() const { return ran < kNormal ? std::min(0.0f, ran / kSlim - 1) : std::min(1.0f, (ran - kNormal) / (kStrong - kNormal)); }
} workout;
void run(Frame const& f) {
    auto& w = workout;
    w.eye = f.head.pos;
    if (!game::has(Need::Touch) || game::touching(true) || game::touching(false)) w.touched = f.time;
    float speed = length(f.vel);
    if (speed > 1 && f.time >= w.touched && f.time - w.touched < 1) w.ran = std::min(Workout::kStrong, w.ran + std::min(speed, 8.0f) * f.dt);
    w.shown += (w.goal() - w.shown) * std::min(1.0f, 1.5f * f.dt);
}
void stopWorkout() {
    workout.body.clear();
    workout.on = false, workout.ran = 0, workout.shown = -1, workout.touched = -100;
}

template <class B> Pose handPose(B const& f, bool right, int who = game::kMe) {
    if (auto b = game::bone(right ? Bone::RightHand : Bone::LeftHand, who)) return *b;
    return right ? f.right : f.left;
}
Vec3 inPalm(bool right) { return {right ? 0.045f : -0.045f, 0.085f, 0}; }
Quat const kGrip{0, -menu::kHalf, 0, menu::kHalf};

void drawMuscles(Gym& g, int who) {
    if (g.on && (g.reps > 0 || g.grown > 0.01f)) g.muscles.draw(std::max(0.0f, g.grown), g.eye, who);
}
void drawMuscles() {
    drawMuscles(gym, game::kMe);
    if (workout.on) workout.body.draw(workout.shown, workout.eye);
}
void burst(Gym& g, Color c, double time) {
    g.speed += 1.6f;
    for (size_t i = 0; i < g.sparks.size(); i++) {
        auto& s = g.sparks[i];
        float a = static_cast<float>(i) * 2.4f, up = 0.4f + 0.12f * static_cast<float>(i % 5);
        s.ball.destroy();
        s.ball = Object::shape(Shape::Ball, {0.018f, 0.018f, 0.018f}, i % 2 ? Color{1, 0.8f, 0.3f} : c, false);
        s.at = g.at;
        s.vel = Vec3{std::cos(a) * 1.1f, up * 2.5f, std::sin(a) * 1.1f};
        s.until = time + 0.6;
    }
}
void showGym(Gym& g, int who, bool rightGrip, Quat handRot, Vec3 eye, float dt, double time) {
    float size = game::monkeySize(who);
    if (g.held >= 0) {
        g.dumbbell.place(rightGrip ? Bone::RightHand : Bone::LeftHand, {inPalm(rightGrip), kGrip}, 1, eye, who);
        g.turn = handRot * kGrip;
    } else {
        g.turn = mix(g.turn, yaw(yawOf(lookAlong(g.at - eye))), std::min(1.0f, 4 * dt));
        float t = static_cast<float>(time);
        g.dumbbell.place(Bone::World, {g.at + kUp * (0.012f * std::sin(t * 2)), g.turn * Quat{0, 0, std::sin(std::sin(t) * 0.04f), 1}}, size, eye, who);
    }
    if (!g.label.alive()) { g.label.destroy(); g.label = Object::text({0.24f, 0.035f}, {1, 0.86f, 0.5f}); }
    char words[32];
    if (g.reps == 0) std::snprintf(words, sizeof words, "%s", g.held >= 0 ? "Curl it up!" : "Grab me");
    else std::snprintf(words, sizeof words, g.reps < Gym::kMost ? "%d / %d" : "MAX", g.reps, Gym::kMost);
    g.label.setText(words);
    Vec3 above = g.at + kUp * (0.13f * size);
    g.label.setPose({above, lookAlong(above - eye)});

    float want = static_cast<float>(g.reps) / Gym::kMost;
    for (int i = 0; i < 4; i++) {
        float step = dt / 4;
        g.speed += ((want - g.grown) * 90 - g.speed * 9) * step;
        g.grown += g.speed * step;
    }
    g.grown = std::clamp(g.grown, 0.0f, 1.25f);
    for (auto& s : g.sparks) {
        if (!s.ball.alive()) continue;
        if (time > s.until) { s.ball.destroy(); continue; }
        s.vel = s.vel - kUp * (6 * dt);
        s.at = s.at + s.vel * dt;
        float left = static_cast<float>(s.until - time) / 0.6f * 0.018f;
        s.ball.setSize({left, left, left});
        s.ball.setPose({s.at, {}});
    }
}
void rep(Frame const& f) {
    game::vibrate(gym.held == 0, 0.8f, 0.12f);
    if (gym.reps < Gym::kMost) gym.reps++;
    burst(gym, theme().on, f.time);
}
void lift(Frame& f) {
    auto& g = gym;
    g.eye = f.head.pos;
    float size = game::monkeySize();
    bool grips[]{f.in.leftGrab, f.in.rightGrab}, before[]{f.was.leftGrab, f.was.rightGrab};
    if (g.held >= 0 && !grips[g.held]) g.held = -1;
    auto palmAt = [&](size_t i) { Pose h = handPose(f, i == 1); return h.pos + rotate(h.rot, inPalm(i == 1) * size); };
    if (!g.placed) { g.at = f.head.pos + flat(forward(f.head.rot)) * 0.55f - kUp * 0.3f; g.placed = true; }
    for (size_t i = 0; i < 2 && g.held < 0; i++)
        if (grips[i] && !before[i] && length(palmAt(i) - g.at) < 0.22f * std::max(1.0f, size)) {
            g.held = static_cast<int>(i);
            g.low = true;
            game::vibrate(i == 0, 0.4f, 0.05f);
        }

    if (!g.dumbbell.show()) return;
    bool right = g.held == 1;
    if (g.held >= 0) {
        g.at = palmAt(static_cast<size_t>(g.held));
        float height = (g.at.y - f.head.pos.y) / size;
        if (height < -0.42f) g.low = true;
        if (g.low && height > -0.22f) { g.low = false; rep(f); }
    } else {
        Vec3 ahead = f.head.pos + flat(forward(f.head.rot)) * (0.55f * size) - kUp * (0.3f * size);
        if (length(g.at - f.head.pos) > 1.3f * size || std::fabs(g.at.y - f.head.pos.y) > 0.7f * size) g.at = g.at + (ahead - g.at) * std::min(1.0f, 5 * f.dt);
    }
    showGym(g, game::kMe, right, handPose(f, right).rot, f.head.pos, f.dt, f.time);
}
void drop(Gym& g) {
    g.dumbbell.clear();
    g.muscles.clear();
    g.label.destroy();
    for (auto& s : g.sparks) s.ball.destroy();
    g.reps = 0, g.held = -1;
    g.grown = g.speed = 0;
    g.on = g.placed = g.low = false;
}
void dropDumbbell() { drop(gym); }

struct Watch {
    bool on = false;
    Thing body{models::kWatch};
    Object face;
    Every ready;
};
Watch watch;
bool watchMod = false, watchMenu = false;
std::optional<Pose> faceInHand;
void placeFace(Watch& w, int who) {
    if (!w.on || !w.face.alive()) return;
    if (auto h = game::bone(Bone::LeftHand, who)) {
        Quat facing{-0.5f, -0.5f, 0.5f, 0.5f};
        Pose face = *h * Pose{Vec3{0.0892f, 0.004f, 0} * game::monkeySize(who), facing};
        w.face.setPose(face);
        if (auto hand = who == game::kMe ? game::hand(true) : std::nullopt) {
            Quat back = inverse(hand->rot);
            faceInHand = Pose{rotate(back, face.pos - hand->pos), back * face.rot};
        }
    }
}
void showWatch(Watch& w, int who, float fps, Vec3 eye) {
    if (!w.body.show()) return;
    w.body.place(Bone::LeftHand, {}, 1, eye, who);
    if (!w.face.alive()) { w.face.destroy(); w.face = Object::text({0.046f, 0.030f}, {0.85f, 0.7f, 1}); w.ready.last = -100; }
    if (!w.ready(0.25)) return;
    std::time_t t = std::time(nullptr);
    auto* clock = std::localtime(&t);
    char words[64];
    std::snprintf(words, sizeof words, "%02d:%02d\n%.0f FPS", clock->tm_hour, clock->tm_min, fps);
    w.face.setText(words);
}
void drop(Watch& w) { w.on = false; w.body.clear(); w.face.destroy(); }

using Pair = std::array<Object, 2>;
void clearPair(Pair& p) { for (auto& o : p) o.destroy(); }
void ensure(Pair& pair, Shape shape, Vec3 size, Color c) {
    for (auto& o : pair) if (!o.alive()) { o.destroy(); o = Object::shape(shape, size, c, false); }
}
template <class B> void showLimbs(Pair& limbs, B const& b, Color c) {
    ensure(limbs, Shape::Ball, {0.1f, 0.1f, 0.1f}, c);
    for (size_t i = 0; i < 2; i++) limbs[i].setPose({(i ? b.left : b.right).pos, {}}), limbs[i].setColor(c);
}
template <class B> void showPointers(Pair& dots, B const& b, Color c) {
    ensure(dots, Shape::Ball, {0.02f, 0.02f, 0.02f}, c);
    for (size_t i = 0; i < 2; i++) dots[i].setPose((i ? b.left : b.right) * Pose{menu::kFingertip, {}}), dots[i].setColor(c);
}
void showSpeed(Object& label, float speed, bool fast, Vec3 hand, Vec3 eye) {
    if (!label.alive()) { label.destroy(); label = Object::text({0.2f, 0.04f}, {1, 1, 1}); }
    char words[24];
    std::snprintf(words, sizeof words, "%.1f m/s", speed);
    label.setText(words);
    label.setColor(fast ? Color{0, 1, 0} : Color{1, 1, 1});
    Vec3 at = hand + kUp * 0.1f;
    label.setPose({at, lookAlong(at - eye)});
}
void showVoice(Pair& disc, float loud, Vec3 head, menu::Theme const& colors) {
    float size = loud * 16;
    Vec3 normal;
    auto floor = size > 0.05f ? game::raycast(head - kUp * 0.4f, {0, -1, 0}, 500, &normal) : std::nullopt;
    if (!floor) return clearPair(disc);
    ensure(disc, Shape::Column, {0.1f, 0.05f, 0.1f}, colors.on);
    Quat flat = lookAlong(normal) * euler(90, 0, 0);
    disc[0].setColor(colors.panelA), disc[1].setColor(colors.on);
    disc[0].setSize({size, 0.05f, size}), disc[1].setSize({size + 0.05f, 0.025f, size + 0.05f});
    for (auto& o : disc) o.setPose({*floor, flat});
}

struct Guest {
    Visuals v;
    Gym gym;
    Muscles body;
    float shape = -1;
    Watch watch;
    Object speed;
    Pair disc, limbs, dots;
    Effects effects;
    float fast = 0;
    Vec3 before;
    bool started = false;
    void clear() {
        drop(gym), drop(watch);
        body.clear();
        speed.destroy();
        for (auto* p : {&disc, &limbs, &dots}) clearPair(*p);
        effects.clear();
    }
};
std::map<int, Guest> guests;

void posed();
void runWatch(Frame const& f) {
    now_ = f.time;
    static float fps = 72;
    fps += (1 / f.dt - fps) * 0.05f;
    watch.on = true;
    showWatch(watch, game::kMe, fps, f.head.pos);
    if (!game::whenPosed(posed)) placeFace(watch, game::kMe);
}
void leaveWatch() {
    if (watchMod || watchMenu) return;
    drop(watch);
    faceInHand.reset();
}

void posed() {
    drawMuscles();
    placeFace(watch, game::kMe);
    for (auto& [who, g] : guests) {
        drawMuscles(g.gym, who);
        if (g.v.has(Visuals::Workout)) g.body.draw(g.shape, g.gym.eye, who);
        placeFace(g.watch, who);
    }
}

struct Boxes {
    std::vector<Model> items;
    std::vector<game::Zone> zones;
    Every ready;
    void draw(game::ZoneKind kind, Color c) {
        if (ready(1.5)) zones = game::zones(kind);
        while (items.size() > zones.size()) { items.back().destroy(); items.pop_back(); }
        while (items.size() < zones.size()) items.emplace_back();
        static PanelMesh const cube = [] {
            PanelMesh m;
            for (int i = 0; i < 8; i++) m.at.push_back({i & 1 ? 0.5f : -0.5f, i & 2 ? 0.5f : -0.5f, i & 4 ? 0.5f : -0.5f});
            m.uv.assign(8, {0.5f, 0.5f});
            m.color.assign(8, {1, 1, 1, 1});
            m.triangles = {0, 2, 3, 0, 3, 1, 5, 7, 6, 5, 6, 4, 4, 6, 2, 4, 2, 0, 1, 3, 7, 1, 7, 5, 2, 6, 7, 2, 7, 3, 4, 0, 1, 4, 1, 5};
            return m;
        }();
        for (size_t i = 0; i < zones.size(); i++) {
            if (!items[i].alive() && !items[i].create(Model::Glow, white(), cube)) return;
            items[i].setPose(zones[i].pose, zones[i].size);
            items[i].setColor({c.r, c.g, c.b, 0.25f});
        }
    }
    void clear() {
        for (auto& m : items) m.destroy();
        items.clear();
        zones.clear();
        ready.last = -100;
    }
};
std::array<Boxes, 3> boxes;
template <game::ZoneKind K> void clearBoxes() { boxes[static_cast<size_t>(K)].clear(); }

Object speedLabel;
Pair voiceDisc, limbs, dots;
template <Pair* P> void clearPair() { clearPair(*P); }

enum { kBody = 100 };
Mod toggle(char const* name, Need need, void (*tick)(Frame&), void (*off)(), void (*on)() = nullptr, int group = 0) {
    Mod m;
    m.name = name, m.need = need, m.tick = tick, m.on = on, m.off = off, m.group = group;
    return m;
}
template <void (*Set)(bool)> void every(Frame& f) {
    static Every ready;
    now_ = f.time;
    if (ready(1)) Set(true);
}
template <void (*Set)(bool)> void now() { Set(true); }
template <void (*Set)(bool)> void undo() { Set(false); }
void quiet(bool on) { game::setAmbience(!on); }

}

Category visualCategory() {
    using game::ZoneKind;
    return {"Visual", {
        toggle("Weight Monkey", Need::Body, [](Frame& f) {
            now_ = f.time;
            lift(f);
            if (!game::whenPosed(posed)) drawMuscles();
        }, dropDumbbell, [] { gym.on = true; }, kBody),
        toggle("Workout Monkey", Need::Body, [](Frame& f) {
            now_ = f.time;
            run(f);
            if (!game::whenPosed(posed)) drawMuscles();
        }, stopWorkout, [] { workout.on = true; }, kBody),
        toggle("No Limb Mode", Need::Hide, [](Frame& f) {
            showLimbs(limbs, f, game::monkeyColor());
        }, [] { game::hideMonkey(false); clearPair<&limbs>(); }, [] { game::hideMonkey(true); }, kBody),
        toggle("Remove Cosmetics", Need::Cosmetics, every<game::hideCosmetics>, undo<game::hideCosmetics>, now<game::hideCosmetics>),
        toggle("Info Watch", Need::Body, [](Frame& f) { if (!watchMenu) runWatch(f); },
               [] { watchMod = false; leaveWatch(); }, [] { watchMod = true; }),
        toggle("Velocity Label", Need::Jump, [](Frame& f) {
            showSpeed(speedLabel, length(f.vel), length(f.vel) >= game::tune(game::Tune::MaxJumpSpeed), f.right.pos, f.head.pos);
        }, [] { speedLabel.destroy(); }),
        toggle("Audio Visualizer", Need::Voice, [](Frame& f) {
            showVoice(voiceDisc, game::voice(), f.head.pos, theme());
        }, clearPair<&voiceDisc>),
        toggle("Show Pointers", Need::None, [](Frame& f) {
            showPointers(dots, f, theme().on);
        }, clearPair<&dots>),
        toggle("Visualize Map Triggers", Need::MapZones, [](Frame& f) { now_ = f.time; boxes[0].draw(ZoneKind::Map, theme().on); }, clearBoxes<ZoneKind::Map>),
        toggle("Visualize Network Triggers", Need::MapZones, [](Frame& f) { now_ = f.time; boxes[1].draw(ZoneKind::Network, {1, 0, 0}); }, clearBoxes<ZoneKind::Network>),
        toggle("Visualize Wind Barriers", Need::Wind, [](Frame& f) { now_ = f.time; boxes[2].draw(ZoneKind::Wind, {0, 0, 1}); }, clearBoxes<ZoneKind::Wind>),
        toggle("Enable Snow", Need::Snow, every<game::setSnow>, undo<game::setSnow>, now<game::setSnow>),
        toggle("Remove Leaves", Need::Leaves, every<game::hideLeaves>, undo<game::hideLeaves>, now<game::hideLeaves>),
        toggle("Disable Ambience", Need::Ambience, every<quiet>, undo<quiet>, now<quiet>),
        toggle("Custom Skybox Color", Need::SkyColor, [](Frame& f) {
            float t = 0.5f + 0.5f * static_cast<float>(std::sin(f.time * 2));
            game::setSkyColor(menuSettings.rainbow ? rainbow(static_cast<float>(f.time) * 0.15f) : lerp(theme().panelA, theme().panelB, t));
        }, [] { game::setSkyColor(std::nullopt); }),
    }};
}

void menuWatch(Frame const* f) {
    bool was = std::exchange(watchMenu, f != nullptr);
    if (f) runWatch(*f);
    else if (was) leaveWatch();
}
std::optional<Pose> watchFace(Pose const& leftHand) {
    if (!watchMenu || !faceInHand) return {};
    return leftHand * *faceInHand;
}

Visuals yourVisuals() {
    Visuals v;
    v.theme = menuSettings.theme;
    if (watchMod || watchMenu) v.on |= 1u << Visuals::Watch;
    if (gym.on) v.reps = gym.reps, v.held = gym.held, v.bell = gym.at;
    if (workout.on) v.shape = workout.shown;
    return v;
}
void showVisuals(int who, Visuals const& all, Body const& b, Vec3 eye, float dt, double now) {
    now_ = now;
    Visuals v = all;
    auto without = [&v](game::Need n, unsigned kinds) { if (!game::has(n)) v.on &= ~kinds; };
    without(game::Need::Body, 1u << Visuals::Weight | 1u << Visuals::Workout | 1u << Visuals::Watch);
    without(game::Need::Hide, 1u << Visuals::NoLimbs);
    without(game::Need::Voice, 1u << Visuals::Voice);
    auto& g = guests[who];
    auto const& colors = theme(v.theme);
    auto before = std::exchange(g.v, v);
    auto stopped = [&](int k) { return before.has(k) && !v.has(k); };
    bool first = !std::exchange(g.started, true);
    if (first) g.before = b.head.pos;
    if (float step = length(b.head.pos - g.before); step < 3) g.fast += (step / dt - g.fast) * std::min(1.0f, 8 * dt);
    g.before = b.head.pos;

    g.gym.eye = eye;
    if (stopped(Visuals::Weight)) drop(g.gym);
    if (v.has(Visuals::Weight)) {
        auto& w = g.gym;
        bool right = v.held == 1;
        Pose hand = handPose(b, right, who);
        Vec3 at = v.held >= 0 ? hand.pos + rotate(hand.rot, inPalm(right) * game::monkeySize(who)) : v.bell;
        w.at = !w.on || v.held >= 0 || length(w.at - at) > 4 ? at : w.at + (at - w.at) * std::min(1.0f, 6 * dt);
        if (w.on && v.reps > w.reps) burst(w, colors.on, now);
        if (!w.on) w.grown = static_cast<float>(v.reps) / Gym::kMost;
        w.on = true, w.reps = v.reps, w.held = v.held;
        if (w.dumbbell.show()) showGym(w, who, right, hand.rot, eye, dt, now);
    }
    if (stopped(Visuals::Workout)) g.body.clear();
    if (v.has(Visuals::Workout)) g.shape = before.has(Visuals::Workout) ? g.shape + (v.shape - g.shape) * std::min(1.0f, 1.5f * dt) : v.shape;

    if (stopped(Visuals::NoLimbs)) game::hideMonkey(false, who), clearPair(g.limbs);
    if (v.has(Visuals::NoLimbs)) game::hideMonkey(true, who), showLimbs(g.limbs, b, game::monkeyColor(who));
    if (stopped(Visuals::Watch)) drop(g.watch);
    if (v.has(Visuals::Watch)) g.watch.on = true, showWatch(g.watch, who, static_cast<float>(v.fps), eye);
    if (stopped(Visuals::Velocity)) g.speed.destroy();
    if (v.has(Visuals::Velocity)) showSpeed(g.speed, g.fast, g.fast >= 6.5f, b.right.pos, eye);
    if (stopped(Visuals::Voice)) clearPair(g.disc);
    if (v.has(Visuals::Voice)) showVoice(g.disc, game::voice(who), b.head.pos, colors);
    if (stopped(Visuals::Pointers)) clearPair(g.dots);
    if (v.has(Visuals::Pointers)) showPointers(g.dots, b, colors.on);
    for (int k = 0; k < Effects::kCount; k++) {
        if (stopped(Visuals::kCount + k)) g.effects.stop(static_cast<Effects::Kind>(k));
        if (v.has(Visuals::kCount + k)) g.effects.tick(static_cast<Effects::Kind>(k), b, v.on & Visuals::kRainbowTrails);
    }
    g.effects.expire();
    if (!game::whenPosed(posed)) posed();
}
void forgetVisuals(int who) {
    auto at = guests.find(who);
    if (at == guests.end()) return;
    if (at->second.v.has(Visuals::NoLimbs)) game::hideMonkey(false, who);
    at->second.clear();
    guests.erase(at);
}
