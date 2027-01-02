#include <cstring>
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <set>

#include "bot.hpp"
#include "fake_bot.hpp"
#include "legs.hpp"
#include "about.hpp"
#include "consent.hpp"
#include "game.hpp"
#include "imgui_menu.hpp"
#include "menu_state.hpp"
#include "mod.hpp"
#include "models.hpp"
#include "mods.hpp"
#include "others.hpp"
#include "projectiles.hpp"
#include "sound.hpp"
#include "vtable.hpp"
#ifdef HV_STEAM
#include "steam.hpp"
#endif

static int failures = 0;
#ifdef HV_STEAM
constexpr int kExtra = 1, kOwnSounds = 19;
#else
constexpr int kExtra = 0, kOwnSounds = 0;
#endif
#define CHECK(x) ((x) ? void() : (failures++, void(std::printf("FAILED line %d: %s\n", __LINE__, #x))))

struct Il2CppObject { bool alive = true, visible = true, isText = false, isModel = false; game::PanelMesh mesh; game::Picture const* picture = nullptr; game::Bone on = game::Bone::World; int whose = 0; game::Shape shape = game::Shape::Cube; Pose pose; Vec3 size; Color color; std::string text; };
static std::set<Il2CppObject*> live;
namespace il2cpp {
Ref::Ref(Il2CppObject* o) : handle_(reinterpret_cast<uintptr_t>(o)) {}
Ref& Ref::operator=(Ref&& o) noexcept { if (this != &o) { handle_ = o.handle_; o.handle_ = 0; } return *this; }
void Ref::reset() { handle_ = 0; }
Il2CppObject* Ref::get() const { return reinterpret_cast<Il2CppObject*>(handle_); }
}

namespace sim {
LobbyInfo lobby{true, true, "forest;DEFAULT;Infection;;"};
game::Input in{};
Pose head{{0, 2, 0}, {}}, left{{-0.3f, 1.7f, 0.4f}, {}}, right{{5, 5, 5}, {}};
Vec3 vel, pos{0, 1, 0};
float tunes[5]{6.5f, 1.1f, 0.00425f, 0.03f, 0.5f}, used[5]{}, gameSpeed = 6.5f, arm = 1, timeScale = 1, volume = 1, view = 500, quality[3]{1, 0, 4};
bool slip = false, slipped = false, collisions = true, loaded = true;
bool touching = false, frozen = false, bright = false, fog = false, weather = false;
Vec3 hands[2]{{0.3f, 1.7f, 0.4f}, {-0.3f, 1.7f, 0.4f}};
float rate = 90;
std::vector<float> rates{72, 80, 90, 120};
int clicks = 0, leaves = 0, changes = 0;
std::set<game::Need> missing;
game::RigPose rig{{}, {}, {}, {}, euler(0, 0, 90), euler(0, 0, -90)};
std::vector<std::pair<int, bool>> heard;
bool micThere = true, recording = true, echo = false;
int restarts = 0;
game::MicQuality mic{16000, 20000};
std::string broadcast, fetchUrl, fetchBody;
game::Fetch fetch = game::Fetch::Idle;
bool broadcasting = false, audioReady = false;
bool rigFirst = true;
int jumps = 0;
float wallAt = -1;
Vec3 wallNormal{0, 1, 0};
bool tracking = false, bending = false, bendFirst = false;
Quat torso;
game::Torso bend;
Quat seenTorso() { return rig.body.rot * (bending ? bend.body : Quat{}); }
size_t peak = 0;
int otherActor = -1;
std::optional<game::RigPose> other;
struct { bool made = false, visible = false, works = true; Pose pose; float scale = 1; game::PanelMesh mesh; } panel;
Pose bones[]{{{0, 1.6f, 0}, {}},
    {{-0.1299f, 1.5640f, -0.0106f}, {-0.1202f, 0.0034f, 0.9843f, 0.1294f}},
    {{-0.2336f, 1.1714f, -0.0206f}, {0.9645f, -0.0794f, -0.2196f, 0.1234f}},
    {{-0.2714f, 0.8061f, 0.0836f}, {0.0247f, 0.1005f, 0.9659f, 0.2374f}},
    {{0.1299f, 1.5639f, -0.0106f}, {-0.1202f, -0.0034f, -0.9843f, 0.1293f}},
    {{0.2336f, 1.1714f, -0.0206f}, {0.9645f, 0.0794f, 0.2196f, 0.1234f}},
    {{0.2714f, 0.8061f, 0.0836f}, {0.0247f, -0.1005f, -0.9659f, 0.2374f}}};
bool boned = true, snow = false, leavesHidden = false, quiet = false, bare = false, monkeyHidden = false, skyPainted = false, follows = true;
float voice = 0.05f;
struct Player { std::string note; game::Body body; std::array<Pose, 7> bones; float voice = 0; bool bodyHidden = false, there = true; int rig = 1; };
std::map<int, Player> players;
std::string note;
std::vector<game::Projectile> throwables{{"SnowballProjectile", "SnowballProjectile(Clone)"}, {"WaterBalloon", "WaterBalloonProjectile"}, {"Rock", "LavaRockProjectile"}, {"Rock2", "LavaRock_Projectile"}};
struct Shot { std::string id; Vec3 at, vel; };
std::vector<Shot> thrown, lobbyThrows;
std::string holds;
bool deaf = false;
game::TagState tag = game::TagState::Free;
int tagChanges = 0;
std::optional<int> infectionFrom;
std::string room = "MYROOM7";
std::vector<game::TagPlayer> crowd;
std::vector<std::pair<int, bool>> tags;
bool meTagged = false;
int touches = 0;
bool oneIt = false, noTagging = false;
int sent = 0;
bool stuck = false;
void (*posed)() = nullptr;
}

namespace game {
void setSnow(bool on) { sim::snow = on; sim::changes++; }
void hideLeaves(bool on) { sim::leavesHidden = on; sim::changes++; }
void setAmbience(bool on) { sim::quiet = !on; sim::changes++; }
void hideCosmetics(bool on) { sim::bare = on; sim::changes++; }
void setSkyColor(std::optional<Color> c) { sim::skyPainted = c.has_value(); sim::changes++; }
void hideMonkey(bool on, int who) {
    if (who == kMe) sim::monkeyHidden = on, sim::changes++;
    else if (sim::players.contains(who)) sim::players[who].bodyHidden = on;
}
float voice(int who) { return who == kMe ? sim::voice : sim::players.at(who).voice; }
void shareNote(std::string const& note) { if (sim::lobby.inRoom == true) sim::sent++; if (!sim::stuck) sim::note = note; }
std::string sharedNote() { return sim::note; }
uintptr_t rigMark(int who) { return sim::players.contains(who) && sim::players[who].there ? static_cast<uintptr_t>(sim::players[who].rig) : 0; }
std::optional<Body> body(int who) { return sim::players.contains(who) && sim::players[who].there ? std::optional(sim::players[who].body) : std::nullopt; }
std::vector<Note> notes() {
    std::vector<Note> all;
    for (auto& [who, p] : sim::players) if (!p.note.empty()) all.push_back({who, p.note});
    return all;
}
Color monkeyColor(int who) { if (who != kMe) return {0.1f, 0.9f, 0.2f, 1}; return {0.75f, 0.42f, 0.25f, 1}; }
std::vector<Projectile> projectiles() { return sim::throwables; }
void launchProjectile(std::string const& id, Vec3 at, Vec3 vel) { sim::thrown.push_back({id, at, vel}); sim::changes++; }
std::string lobbySees() { return sim::holds; }
void holdProjectile(std::string const& id) { sim::holds = id; }
bool throwForEveryone(Vec3 at, Vec3 vel) { if (sim::deaf) return false; sim::lobbyThrows.push_back({sim::holds, at, vel}); return true; }
void tidyProjectiles() {}
TagState tagState() { return sim::tag; }
std::optional<bool> amTagged() {
    if (sim::tag == TagState::NoTagGame) return {};
    return sim::tag == TagState::NotHost ? sim::meTagged : sim::tag == TagState::Tagged;
}
bool tagMe(bool on) {
    if (sim::tag != (on ? TagState::Free : TagState::Tagged)) return false;
    return sim::tag = on ? TagState::Tagged : TagState::Free, sim::tagChanges++, sim::changes++, true;
}
std::vector<TagPlayer> tagPlayers() {
    bool open = canAgree(sim::lobby) && sim::tag != TagState::NoTagGame;
    return open ? sim::crowd : std::vector<TagPlayer>{};
}
bool tagOther(int who, bool on) {
    if (tagPlayers().empty() || sim::tag == TagState::NotHost) return false;
    for (auto& p : sim::crowd) if (p.who == who && p.tagged != on) return p.tagged = on, sim::tags.push_back({who, on}), sim::changes++, true;
    return false;
}
std::vector<TagPlayer> taggedAround() { auto all = sim::crowd; std::erase_if(all, [](auto& p) { return !p.tagged; }); return all; }
bool touchTag(int who) {
    if (!amTagged().value_or(false) || tagPlayers().empty()) return false;
    for (auto& p : sim::crowd)
        if (p.who == who && !p.tagged && length(p.at - sim::head.pos) < 1.5f) return sim::touches++, p.tagged = true, sim::tags.push_back({who, true}), true;
    return false;
}
bool onlyOneIt() { return sim::oneIt; }
void stopTagging(bool on) { sim::noTagging = on && isClubLobby(sim::lobby, sim::room); sim::changes++; }
void setInfectionFrom(std::optional<int> players) { sim::infectionFrom = players; sim::changes++; }
char const* othersMissing() { return sim::missing.contains(Need::Others) ? "PostTick" : nullptr; }
std::string othersDetails() { return othersMissing() ? "Player has get_Other" : ""; }
int othersAround() { return static_cast<int>(sim::players.size()); }
std::string nickname() { return "MONKE"; }
float worldGravity() { return -9.81f; }
float timeScale() { return sim::timeScale; }
int ping() { return 42; }
std::vector<Zone> zones(ZoneKind) { return {{{{1, 1, 5}, {}}, {2, 2, 1}}, {{{-4, 1, 5}, {}}, {1, 3, 1}}}; }
bool whenPosed(void (*posed)()) { sim::posed = posed; return sim::follows; }
std::optional<Pose> bone(Bone b, int who) {
    if (who != kMe) return sim::players.contains(who) && b != Bone::World ? std::optional(sim::players[who].bones[size_t(b) - 1]) : std::nullopt;
    return sim::boned && b != Bone::World ? std::optional(sim::bones[int(b) - 1]) : std::nullopt;
}
float monkeySize(int) { return 1; }
bool has(Need n) { return !sim::missing.contains(n); }
LobbyInfo lobbyInfo() { return sim::lobby; }
std::string roomName() { return sim::room; }
std::optional<Input> input() {
    if (!sim::loaded) return std::nullopt;
    auto in = sim::in;
#ifdef HV_STEAM
    steam::addKeys(in);
#endif
    return in;
}
std::optional<Pose> hand(bool l) { return l ? sim::left : sim::right; }
std::optional<Pose> head() { return sim::head; }
Vec3 velocity() { return sim::vel; }
void setVelocity(Vec3 v) { sim::vel = v; sim::changes++; }
Vec3 position() { return sim::pos; }
void setPosition(Vec3 p) {
    if (length(p - sim::pos) > 2) sim::vel = {};
    sim::pos = p;
    sim::changes++;
}
void slipThisFrame() { sim::slip = true; sim::changes++; }
void setCollisions(bool on) { if (on != sim::collisions) sim::changes++; sim::collisions = on; }
void turn(float) { sim::changes++; }
bool touching(bool) { return sim::touching; }
float tune(Tune t) { return sim::tunes[int(t)]; }
void setTune(Tune t, float v) { sim::tunes[int(t)] = v; sim::changes++; }
void setFrozen(bool on) { sim::frozen = on; sim::changes++; }
void setArmLength(float m) { sim::arm = m; sim::changes++; }
std::optional<Vec3> raycast(Vec3 from, Vec3 d, float far, Vec3* normal) {
    if (sim::wallAt >= 0) {
        if (far < sim::wallAt) return std::nullopt;
        if (normal) *normal = sim::wallNormal;
        return from + d * sim::wallAt;
    }
    if (far < 10) return std::nullopt;
    if (normal) *normal = d * -1;
    return from + d * 10;
}
std::optional<RigPose> rig() { return sim::rig; }
void setRig(RigPose const& r) { sim::rig = r; sim::changes++; }
void rigTeleported() { sim::jumps++; }
void showPlayer(int actor, std::optional<RigPose> pose) { sim::otherActor = actor, sim::other = pose; }
void watchRig(void (*)(), void (*)(), bool (*)()) {}
Torso torso() { return sim::bending ? Torso{Torso::Held, sim::bend.body, sim::bend.leftElbow, sim::bend.rightElbow} : Torso{Torso::Straight, {}, {}, {}}; }
Quat torsoTurn() { return sim::bending ? sim::bend.body : Quat{}; }
void trackTorso() {
    sim::bending = sim::tracking;
    if (sim::tracking) sim::bend = {Torso::Held, inverse(sim::rig.body.rot) * sim::torso, sim::left.pos, sim::right.pos};
}
void setTorso(Torso const& t) {
    if (t.kind == Torso::Live) return;
    sim::bending = sim::bending && t.kind == Torso::Held;
    if (sim::bending) sim::bend = t;
}
void vibrate(bool, float s, float) { if (s == 1) sim::changes++; }
void leaveLobby() { sim::leaves++; }
void setTimeScale(float s) { sim::timeScale = s; sim::changes++; }
void setTimeOfDay(int) { sim::changes++; }
void stepTimeOfDay(int) { sim::changes++; }
void resetTimeOfDay() { sim::changes++; }
void setRain(bool) { sim::weather = true; sim::changes++; }
void resetWeather() { sim::weather = false; }
void setFog(Color, float, float, float) { sim::fog = true; sim::changes++; }
void resetFog() { sim::fog = false; }
void setFullbright(bool on) { sim::bright = on; sim::changes++; }
float viewDistance() { return sim::view; }
void setViewDistance(float d) { sim::view = d; sim::changes++; }
float quality(Quality q) { return sim::quality[int(q)]; }
void setQuality(Quality q, float v) { sim::quality[int(q)] = v; sim::changes++; }
float displayRate() { return sim::rate; }
std::vector<float> displayRates() { return sim::rates; }
void setDisplayRate(float r) { if (std::find(sim::rates.begin(), sim::rates.end(), r) != sim::rates.end()) sim::rate = r; }
void setVolume(float v) { sim::volume = v; sim::changes++; }
void playClick(int, float) { sim::clicks++; }
void playGameSound(int id, bool left, float v) { sim::heard.emplace_back(id, left); sim::changes++; CHECK(id >= 0 && id < 340 && v <= 0.6f); }
std::optional<bool> micRecording() { return sim::micThere ? std::optional(sim::recording) : std::nullopt; }
void setMicRecording(bool on) { sim::recording = on; }
void restartMic() { sim::recording = true; sim::restarts++; }
void setMicEcho(bool on) { sim::echo = on; }
std::optional<MicQuality> micQuality() { return sim::micThere ? std::optional(sim::mic) : std::nullopt; }
void setMicQuality(MicQuality q) { sim::mic = q; sim::changes++; }
void fetchText(std::string const& url) {
    sim::fetchUrl = url, sim::fetch = Fetch::Done, sim::changes++;
    sim::fetchBody =
        "<button class=\"small-button\" onclick=\"play('/media/sounds/bonk.mp3', 'loader-1', 'x')\"><a href=\"/en/instant/x/\" class=\"instant-link link-secondary\">Bonk &amp; Co</a></div>"
        "<button class=\"small-button\" onclick=\"play('/media/sounds/second.mp3', 'loader-2', 'y')\"><a href=\"/en/instant/y/\" class=\"instant-link link-secondary\">Second</a></div>";
}
Fetch fetchState() { return sim::fetch; }
std::string fetchTextBody() { return sim::fetchBody; }
void fetchAudio(std::string const& url) { sim::fetchUrl = url, sim::fetch = Fetch::Done, sim::audioReady = true, sim::changes++; }
bool playFetchedAudio() { if (!sim::audioReady) return false; sim::broadcasting = true, sim::changes++; return true; }
float fetchedAudioLength() { return 0.4f; }
void stopVoiceSound() { if (sim::broadcasting) sim::changes++; sim::broadcasting = false; }
bool voiceSoundActive() { return sim::broadcasting; }

std::optional<Vec3> controller(bool l) { return sim::hands[l]; }
void setController(bool l, Vec3 p) { sim::hands[l] = p; sim::changes++; }

static Il2CppObject* make() { auto* o = new Il2CppObject; live.insert(o); sim::peak = std::max(sim::peak, live.size()); return o; }
Object Object::shape(Shape s, Vec3 size, Color c, bool) { Object o; auto* p = make(); p->shape = s; p->size = size; p->color = c; o.object_ = il2cpp::Ref(p); return o; }
Object Object::text(Vec2 size, Color c, bool) { Object o = shape(Shape::Cube, {size.x, size.y, 0}, c, false); o.object_.get()->isText = true; return o; }
bool Object::alive() const { return object_.get() && object_.get()->alive; }
void Object::destroy() { if (alive()) { object_.get()->alive = false; live.erase(object_.get()); } object_.reset(); }
void Object::setPose(Pose p) { if (alive()) object_.get()->pose = p; }
void Object::setSize(Vec3 s) { if (alive() && !object_.get()->isText) object_.get()->size = s; }
void Object::setColor(Color c) { if (alive()) object_.get()->color = c; }
void Object::setVisible(bool on) { if (alive()) object_.get()->visible = on; }
void Object::setText(std::string const& s) { if (alive()) object_.get()->text = s; }
void Object::addPhysics(Vec3) {}
bool Model::create(Look, Picture const& picture, PanelMesh const& m) {
    destroy();
    CHECK(m.at.size() == m.uv.size() && picture.pixels.size() == size_t(picture.width) * size_t(picture.height) * 4);
    auto* o = make();
    o->isModel = true, o->mesh = m, o->picture = &picture;
    object_ = il2cpp::Ref(o);
    return true;
}
bool Model::alive() const { return object_.get() && object_.get()->alive; }
void Model::destroy() { if (alive()) { object_.get()->alive = false; live.erase(object_.get()); } object_.reset(); }
void Model::setMesh(PanelMesh const& m) { object_.get()->mesh = m; }
void Model::setPoints(std::vector<Vec3> const& at) { CHECK(at.size() == object_.get()->mesh.at.size()); object_.get()->mesh.at = at; }
void Model::setUv(std::vector<Vec2> const& uv) { CHECK(uv.size() == object_.get()->mesh.at.size()); object_.get()->mesh.uv = uv; }
bool Model::attach(Bone b, int who) { if (b != Bone::World && !bone(b, who)) return false; object_.get()->on = b, object_.get()->whose = who; return true; }
void Model::setPose(Pose p, Vec3 size) { object_.get()->pose = p, object_.get()->size = size; }
void Model::setColor(Color c) { object_.get()->color = c; }
bool Panel::create(unsigned char const* pixels, int w, int h) {
    if (!sim::panel.works) return false;
    std::ofstream("letters.raw", std::ios::binary).write(reinterpret_cast<char const*>(pixels), w * h * 4);
    std::ofstream("letters.txt") << w << ' ' << h;
    return sim::panel.made = true;
}
bool Panel::alive() const { return sim::panel.made; }
void Panel::setMesh(PanelMesh const& m) { sim::panel.mesh = m; }
void Panel::setPose(Pose p, float scale) { sim::panel.pose = p, sim::panel.scale = scale; }
void Panel::setVisible(bool on) { sim::panel.visible = on; }
}

static double now = 1;
static game::RigPose naturalRig(Quat headBefore) {
    Pose head{sim::head.pos + rotate(headBefore, {0, 0.1f, 0}), sim::head.rot};
    return {{sim::head.pos, yaw(yawOf(sim::head.rot))}, head, {sim::left.pos, sim::left.rot * sim::rig.leftTwist},
            {sim::right.pos, sim::right.rot * sim::rig.rightTwist}, sim::rig.leftTwist, sim::rig.rightTwist};
}
static void postTick() {
    beforeRig();
    sim::rig = naturalRig(sim::rig.head.rot);
    afterRig();
}
static void bend() { if (!beforeBend()) game::trackTorso(); }
static float difference(game::RigPose const& a, game::RigPose const& b) {
    float most = 0;
    for (auto p : {&game::RigPose::body, &game::RigPose::head, &game::RigPose::left, &game::RigPose::right})
        most = std::max({most, p == &game::RigPose::head ? 0 : length((a.*p).pos - (b.*p).pos), angleBetween((a.*p).rot, (b.*p).rot) / 57});
    return most;
}
static float rigOff() {
    float torso = sim::tracking ? angleBetween(sim::seenTorso(), sim::torso) / 57 : 0;
    return std::max(torso, difference(sim::rig, naturalRig(sim::head.rot)));
}
static void frames(int n) {
    for (int i = 0; i < n; i++) {
        now += 1 / 72.0;
        sim::tunes[0] = sim::gameSpeed;
        sim::tunes[1] = 1.1f;
        sim::slip = false;
        beforeMovement(now);
        std::copy(std::begin(sim::tunes), std::end(sim::tunes), sim::used);
        sim::slipped = sim::slip;
        if (sim::bendFirst) bend();
        if (sim::rigFirst) postTick();
        modFrame(now);
        if (!sim::rigFirst) postTick();
        if (!sim::bendFirst) bend();
        if (sim::follows && sim::posed) sim::posed();
    }
}

static void touch(int button) {
    float scale = menu::kScales[size_t(menuSettings.size)];
    sim::in.y = true;
    sim::right = {{5, 5, 5}, {}};
    frames(16);
    sim::right.pos = (sim::left * Pose{menu::box(button).pos * scale, {}}).pos - menu::kFingertip;
    frames(2);
    sim::right = {{5, 5, 5}, {}};
    frames(1);
}
static std::string rowText(int button) {
    float scale = menu::kScales[size_t(menuSettings.size)];
    for (auto* o : live) {
        if (!o->isText || !o->visible) continue;
        Vec3 off = rotate(inverse(sim::left.rot), o->pose.pos - sim::left.pos) - menu::label(button).pos * scale;
        if (std::fabs(off.y) < 1e-4f && std::fabs(off.z) < 1e-4f && off.x < 1e-4f && off.x > -0.0031f * scale) return o->text;
    }
    return "";
}
static void dump(char const* file) {
    std::ofstream out(file);
    Quat back = inverse(sim::left.rot);
    for (auto* o : live) {
        if (!o->visible) continue;
        Vec3 p = rotate(back, o->pose.pos - sim::left.pos);
        std::string words = o->text;
        if (words.find('\n') != words.npos && std::fabs(p.x - 0.064f) > 0.001f) continue;
        for (size_t at; (at = words.find('\n')) != words.npos;) words.replace(at, 1, "|");
        Vec3 s = o->size;
        if (o->shape == game::Shape::Column) s = {s.y * 2, s.x, s.z};
        out << (o->isText ? "text" : o->shape == game::Shape::Cube ? "cube" : "round") << '\t'
            << p.x << '\t' << p.y << '\t' << p.z << '\t' << s.x << '\t' << s.y << '\t'
            << s.z << '\t' << o->color.r << '\t' << o->color.g << '\t' << o->color.b << '\t' << words << '\n';
    }
}
static bool restored() {
    return sim::tunes[0] == 6.5f && sim::tunes[1] == 1.1f && sim::tunes[2] == 0.00425f && sim::tunes[3] == 0.03f && sim::tunes[4] == 0.5f && sim::collisions && sim::mic.rate == 16000 && sim::mic.bits == 20000 &&
           sim::arm == 1 && sim::timeScale == 1 && sim::volume == 1 && sim::view == 500 && sim::quality[0] == 1 &&
           sim::quality[1] == 0 && sim::quality[2] == 4 && !sim::frozen && !sim::fog && !sim::weather && !sim::bright &&
           !sim::snow && !sim::leavesHidden && !sim::quiet && !sim::bare && !sim::monkeyHidden && !sim::skyPainted;
}

static void testLobby() {
    auto lobby = [](LobbyInfo i) { return classifyLobby(i); };
    std::string normal = "forest;DEFAULT;Infection;;";
    CHECK(lobby({}) == Lobby::Unknown);
    CHECK(lobby({false, {}, {}}) == Lobby::NotInRoom);
    CHECK(lobby({true, false, normal}) == Lobby::Public);
    CHECK(lobby({true, true, normal}) == Lobby::Private);
    CHECK(lobby({true, true, {}}) == Lobby::Private);
    CHECK(lobby({true, false, "forest;MODDED_DEFAULT;Infection;;"}) == Lobby::Modded);
    CHECK(lobby({true, false, "forest;DEFAULT;MODDED_Infection;;"}) == Lobby::Modded);
    CHECK(lobby({true, false, "forest;DEFAULT;Infection;MODDED_;"}) == Lobby::Public);
    CHECK(lobby({true, false, "MODDED_;DEFAULT;Infection;;"}) == Lobby::Public);
    CHECK(lobby({true, false, "MODDED_"}) == Lobby::Public);
    CHECK(lobby({true, {}, normal}) == Lobby::Unknown);
    CHECK(lobby({true, false, {}}) == Lobby::Unknown);
    CHECK(!modsAllowed(Lobby::Unknown) && !modsAllowed(Lobby::Public) && modsAllowed(Lobby::NotInRoom));
    CHECK(lobby({true, true, "forest;DEFAULT;Casual;;"}) == Lobby::Private);
    CHECK(lobby({true, false, "forest;DEFAULT;Casual;;"}) == Lobby::Public);
}

static void testLayout() {
    CHECK(length(rotate(menu::kTextRot, {0, 0, -1}) - Vec3{1, 0, 0}) < 1e-5f);
    CHECK(length(rotate(menu::kTextRot, {0, 1, 0}) - Vec3{0, 0, 1}) < 1e-5f);
    CHECK(length(rotate(menu::kTextRot, {1, 0, 0}) - Vec3{0, -1, 0}) < 1e-5f);
    for (int a = 0; a < menu::kButtonCount; a++)
        for (int b = 0; b < a; b++) {
            auto p = menu::box(a), q = menu::box(b);
            CHECK(std::fabs(p.pos.y - q.pos.y) >= (p.size.y + q.size.y) / 2 - 1e-5f ||
                  std::fabs(p.pos.z - q.pos.z) >= (p.size.z + q.size.z) / 2 - 1e-5f);
        }
    CHECK(length(forward(lookAlong({1, 2, 3})) - normalized({1, 2, 3})) < 1e-5f);
    CHECK(length(forward(lookAlong({-1, -0.5f, -3})) - normalized({-1, -0.5f, -3})) < 1e-5f);
}

static void testEveryMod() {
    auto& all = categories();
    size_t total = 0, dead = 0;
    sim::in.y = true;
    frames(16);
    std::set<std::string> names;
    for (size_t c = 0; c < all.size(); c++) {
        int at = int(c) + 1;
        for (int p = 0; p < at / menu::kRows; p++) touch(menu::kNext);
        CHECK(rowText(at % menu::kRows) == all[c].name);
        touch(at % menu::kRows);
        for (size_t m = 0; m < all[c].mods.size(); m++) {
            auto& mod = all[c].mods[m];
            total++;
            CHECK(names.insert(mod.name).second);
            if (m && m % menu::kRows == 0) touch(menu::kNext);
            int row = int(m) % menu::kRows;
            CHECK(rowText(row) == mod.label());
            if (all[c].alwaysAllowed || all[c].name == "Bot" || mod.name == "Search MyInstants" || mod.name == "Import MP3..." || mod.name == "Own Sounds Folder") continue;
            std::string before = mod.label();
            sim::in = {};
            frames(2);
            size_t objects = live.size();
            touch(row);
            if (mod.kind == Mod::Choice) { CHECK(mod.label() != before); continue; }
            if (mod.kind == Mod::Action) continue;
            CHECK(mod.enabled);
            game::Input const uses[]{
                {.leftGrab = true}, {.rightGrab = true}, {.leftGrab = true, .rightGrab = true}, {.x = true}, {.a = true}, {.b = true},
                {.leftTrigger = 1}, {.rightTrigger = 1}, {.rightGrab = true, .rightTrigger = 1},
                {.rightGrab = true, .leftTrigger = 1}, {.leftStick = {0.9f, 0.9f}}, {.rightStick = {0.9f, -0.9f}}, {.y = true}};
            int changes = sim::changes;
            bool made = false;
            for (auto const& use : uses) {
                sim::vel = {6, -9, 4};
                sim::touching = false;
                sim::left.pos.y += 0.2f;
                sim::in = {};
                frames(6);
                sim::left.pos.y -= 0.2f;
                sim::touching = true;
                sim::in = use;
                frames(30);
                made = made || (!use.y && live.size() > objects);
            }
            std::set<std::string> const helpers{"Use Triggers Instead", "Platforms Stay 5 Seconds", "Rainbow Platforms", "Rainbow Trails",
                "Platform Outlines", "Non-Sticky Platforms", "Platform Gravity"};
            if (sim::changes == changes && !made && !mod.on) { dead++; std::printf("no effect: %s\n", mod.name.c_str()); }
            if (sim::changes == changes && !made && mod.on && restored() && !helpers.contains(mod.name)) { dead++; std::printf("no effect: %s\n", mod.name.c_str()); }
            sim::in = {};
            touch(row);
            CHECK(!mod.enabled && !mod.running);
        }
        for (int p = 0; p < menu::Navigator::pages(int(all[c].mods.size())); p++) if (rowText(menu::kBack) == "Return") break;
        touch(menu::kBack);
        while (rowText(0).rfind("Enabled", 0) != 0) touch(menu::kNext);
    }
    CHECK(dead == 0);
    CHECK(restored());
    std::printf("%zu categories, %zu mods and settings\n", all.size(), total);
    CHECK(total == 485 + kExtra + kOwnSounds);
}

static void enableAll() {
    for (auto& c : categories())
        for (auto& m : c.mods)
            if (!c.alwaysAllowed && m.kind == Mod::Toggle && !m.enabled) {
                Frame f{sim::in, sim::in, sim::head, sim::left, sim::right, sim::vel, sim::pos, 0.014f, now};
                press(m, f);
            }
}
static bool anyOn() {
    for (auto& c : categories()) for (auto& m : c.mods) if (!c.alwaysAllowed && m.running) return true;
    return false;
}

static void testLock() {
    sim::in = {true, true, true, false, true, true, 1, 1, {1, 1}, {1, 1}};
    enableAll();
    frames(72 * 20);
    std::printf("most objects at once: %zu\n", sim::peak);
    CHECK(sim::peak < 900);
    LobbyInfo const denied[]{{true, false, "forest;DEFAULT;Infection;;"}, {true, false, "forest;DEFAULT;Casual;;"}, {}, {true, {}, {}}, {true, false, {}}};
    for (auto const& lobby : denied) {
        sim::lobby = {true, true, "x"};
        frames(1);
        enableAll();
        frames(5);
        CHECK(anyOn());
        sim::lobby = lobby;
        frames(1);
        CHECK(!anyOn() && restored() && live.empty());
        int changes = sim::changes;
        frames(72);
        CHECK(sim::changes == changes && live.empty());
    }
    sim::lobby = denied[0];
    sim::in = {};
    touch(1);
    int changes = sim::changes;
    for (int row = 0; row < menu::kRows; row++) touch(row);
    CHECK(!anyOn() && sim::changes == changes);
    dump("menu-locked.tsv");
    touch(menu::kBack);
    sim::lobby = {true, true, "x"};
    frames(2);
    CHECK(anyOn());
    sim::lobby = {false, {}, {}};
    frames(2);
    CHECK(anyOn());
    turnAllOff();
    CHECK(!anyOn() && restored());
    sim::lobby = {true, true, "x"};
    frames(2);
    CHECK(!anyOn());
}

static void dumpModels(char const* file) {
    std::ofstream out(file, std::ios::binary);
    for (auto* o : live) {
        if (!o->isModel || o->mesh.at.size() < 100) continue;
        Pose base = o->on == game::Bone::World ? Pose{} : *game::bone(o->on);
        uint32_t n[]{uint32_t(o->mesh.at.size()), uint32_t(o->mesh.triangles.size()), uint32_t(o->picture->width), uint32_t(o->picture->height)};
        out.write(reinterpret_cast<char*>(n), sizeof n).write(reinterpret_cast<char*>(&o->color), sizeof o->color);
        for (auto p : o->mesh.at) { Vec3 w = (base * o->pose * Pose{{p.x * o->size.x, p.y * o->size.y, p.z * o->size.z}, {}}).pos; out.write(reinterpret_cast<char*>(&w), sizeof w); }
        out.write(reinterpret_cast<char*>(o->mesh.uv.data()), std::streamsize(o->mesh.uv.size() * sizeof(Vec2)));
        out.write(reinterpret_cast<char*>(o->mesh.triangles.data()), std::streamsize(o->mesh.triangles.size() * sizeof(int)));
        out.write(reinterpret_cast<char const*>(o->picture->pixels.data()), std::streamsize(o->picture->pixels.size()));
    }
}
static Mod& modNamed(std::string const& name) {
    for (auto& c : categories()) for (auto& m : c.mods) if (m.name == name) return m;
    std::abort();
}
static void click(std::string const& name) {
    Frame f{sim::in, sim::in, sim::head, sim::left, sim::right, sim::vel, sim::pos, 0.014f, now};
    press(modNamed(name), f);
}
static Il2CppObject* modelOn(game::Bone b, size_t least) {
    for (auto* o : live) if (o->isModel && o->on == b && o->mesh.at.size() >= least) return o;
    return nullptr;
}
static std::string words(char const* start) {
    for (auto* o : live) if (o->isText && o->text.rfind(start, 0) == 0) return o->text;
    return "";
}

static void testVisual() {
    using game::Bone;
    auto& tab = *std::find_if(categories().begin(), categories().end(), [](auto& c) { return c.name == "Visual"; });
    CHECK(tab.mods.size() == 22);
    sim::in = {};
    sim::head = {{0, 1.7f, 0}, {}};
    Pose hand = sim::bones[6];
    auto move = [&](float y) { sim::bones[6].pos = {0.2f, y, 0.45f}; };
    move(1.4f);
    click("Weight Monkey");
    frames(3);
    auto* bell = modelOn(Bone::World, 5000);
    CHECK(bell && words("Grab me") != "" && !modelOn(Bone::Torso, 100));
    sim::bones[6].pos = {1.5f, 1, 0};
    sim::in.rightGrab = true;
    frames(3);
    CHECK(modelOn(Bone::World, 5000));
    sim::in.rightGrab = false;
    frames(2);
    sim::bones[6].rot = {};
    sim::bones[6].pos = bell->pose.pos - Vec3{0.045f, 0.085f, 0};
    sim::in.rightGrab = true;
    frames(2);
    CHECK(modelOn(Bone::RightHand, 5000) == bell && words("Curl") != "");
    auto lift = [&] { move(1.0f); frames(12); move(1.55f); frames(12); };
    move(1.35f), frames(4);
    for (int i = 1; i <= 7; i++) {
        lift();
        int reps = std::min(i, 5);
        CHECK(words(reps == 5 ? "MAX" : (std::to_string(reps) + " / 5").c_str()) != "");
        auto* body = modelOn(Bone::Torso, 5000);
        CHECK(body);
        if (i == 1) CHECK(body && body->mesh.at.size() == body->mesh.uv.size());
        move(1.4f), frames(6), move(1.55f), frames(6);
        CHECK(words(reps == 5 ? "MAX" : (std::to_string(reps) + " / 5").c_str()) != "");
    }
    frames(200);
    auto* body = modelOn(Bone::Torso, 5000);
    CHECK(body);
    float most = 0, widest[2]{};
    for (auto p : body->mesh.at) {
        most = std::max(most, length(p));
        if (p.y > -0.4f) widest[p.x > 0] = std::max(widest[p.x > 0], std::fabs(p.x));
        CHECK(std::isfinite(p.x + p.y + p.z));
    }
    std::printf("muscles reach %.2f m, %.3f and %.3f wide\n", most, widest[0], widest[1]);
    CHECK(most < 1 && std::fabs(widest[0] - widest[1]) < 0.02f && widest[0] > 0.25f);
    for (auto uv : body->mesh.uv) CHECK(uv.y > 0.5f && uv.y < 1 && uv.x > 0 && uv.x < 0.25f);
    auto look = [&](char const* file, Pose from) { Pose old = sim::head; sim::head = from; frames(2); dumpModels(file); sim::head = old; };
    Pose rested = sim::bones[6];
    sim::bones[6] = hand;
    look("muscles-front.bin", {{0, 1.6f, 2.2f}, yaw(kPi)});
    look("muscles-back.bin", {{0, 1.6f, -2.2f}, {}});
    look("muscles-side.bin", {{-1.6f, 1.7f, 1.5f}, yaw(kPi * 0.75f)});
    auto front = [&] { return modelOn(Bone::Torso, 5000)->mesh.at; };
    auto straight = front();
    Pose arm = sim::bones[2];
    sim::bones[2].rot = sim::bones[1].rot * euler(150, 0, 0);
    frames(2);
    auto bent = front();
    float swell = 0;
    for (size_t i = 0; i < bent.size(); i++) if (straight[i].x < 0 && straight[i].y > -0.3f) swell = std::max(swell, length(bent[i] - straight[i]));
    CHECK(swell > 0.008f && swell < 0.05f);
    sim::bones[2] = arm;
    sim::bones[6] = rested;
    sim::in.rightGrab = false;
    frames(3);
    CHECK(modelOn(Bone::World, 5000));
    sim::head.pos.x += 6;
    frames(200);
    CHECK(length(modelOn(Bone::World, 5000)->pose.pos - sim::head.pos) < 1.4f);
    sim::head.pos.x -= 6;
    click("Workout Monkey");
    frames(2);
    CHECK(!modNamed("Weight Monkey").enabled && !modelOn(Bone::World, 5000));
    auto points = [&] { return modelOn(Bone::Torso, 5000)->mesh.at; };
    auto apart = [&](std::vector<Vec3> const& a, std::vector<Vec3> const& b) {
        float sum = 0;
        for (size_t i = 0; i < a.size(); i++) sum += length(a[i] - b[i]);
        return sum * 1000 / static_cast<float>(a.size());
    };
    sim::bones[6] = hand;
    Vec3 was = sim::vel;
    auto start = points();
    look("workout-0.bin", {{0, 1.6f, 2.2f}, yaw(kPi)});
    sim::vel = {}, sim::touching = true;
    frames(300);
    sim::touching = false;
    frames(100);
    sim::vel = {5, 0, 0};
    frames(72 * 30);
    CHECK(apart(points(), start) < 0.05f);
    auto last = points(), slim = last, normal = last;
    float jump = 0;
    for (int second = 1; second <= 170; second++) {
        for (int i = 0; i < 72; i++) {
            sim::vel = {5, 0, 0}, sim::touching = i % 30 == 0;
            frames(1);
            auto next = points();
            for (size_t k = 0; k < next.size(); k += 7) jump = std::max(jump, length(next[k] - last[k]));
            last = std::move(next);
        }
        if (second == 25) slim = last;
        if (second == 60) normal = last;
        for (int shot : {25, 60, 95}) if (second == shot) look(("workout-" + std::to_string(shot) + ".bin").c_str(), {{0, 1.6f, 2.2f}, yaw(kPi)});
    }
    look("workout-170.bin", {{0, 1.6f, 2.2f}, yaw(kPi)});
    float lost = apart(start, normal), won = apart(normal, last), half = apart(start, slim);
    std::printf("workout: %.1f mm slimmer, then %.1f mm of muscle, at most %.2f mm in a frame\n", lost, won, jump * 1000);
    CHECK(lost > 3 && won > 8 && half > lost * 0.2f && half < lost * 0.8f && jump < 0.002f);
    sim::vel = was, sim::touching = false;
    click("No Limb Mode");
    frames(2);
    CHECK(!modNamed("Workout Monkey").enabled && !modelOn(Bone::Torso, 100) && sim::monkeyHidden);
    click("No Limb Mode");
    click("Workout Monkey");
    frames(2);
    CHECK(apart(points(), start) < 0.05f);
    click("Workout Monkey");
    frames(1);
    CHECK(live.empty() && restored());
    sim::follows = false;
    click("Weight Monkey");
    frames(5);
    CHECK(words("Grab me") != "" && !modelOn(Bone::Torso, 100));
    click("Weight Monkey");
    sim::follows = true;
    sim::boned = false;
    for (auto* n : {"Weight Monkey", "Info Watch"}) click(n);
    frames(5);
    CHECK(!modelOn(Bone::Torso, 1));
    for (auto* n : {"Weight Monkey", "Info Watch"}) click(n);
    sim::boned = true;
    click("Info Watch");
    frames(30);
    CHECK(modelOn(Bone::LeftHand, 1000) && !live.empty());
    Pose wrist = sim::bones[3];
    CHECK(std::any_of(live.begin(), live.end(), [](auto* o) { return o->text.find("FPS") != o->text.npos; }));
    for (auto* o : live) if (o->text.find("FPS") != o->text.npos) {
        Vec3 out = rotate(inverse(wrist.rot), rotate(o->pose.rot, {0, 0, -1}));
        CHECK(length(out - Vec3{1, 0, 0}) < 1e-3f);
    }
    look("watch.bin", {wrist.pos + rotate(wrist.rot, {0.35f, 0, -0.05f}), lookAlong(rotate(wrist.rot, {-1, 0, 0}))});
    click("Info Watch");
    click("Weight Monkey");
    frames(3);
    look("dumbbell.bin", {{0.15f, 1.65f, 0.05f}, {}});
    click("Weight Monkey");
    frames(1);
    CHECK(live.empty());

    for (auto* n : {"Nickname Overlay", "Nickname Length Overlay", "Color Overlay", "Gravity Overlay", "Time Scale Overlay", "Ping Overlay"}) click(n);
    frames(20);
    CHECK(words("MONKE") == "MONKE\n5 chars\n#BF6B40\nGravity -9.8\nTime x1.00\nPing 42 ms");
    for (auto* n : {"Nickname Overlay", "Nickname Length Overlay", "Color Overlay", "Gravity Overlay", "Time Scale Overlay", "Ping Overlay"}) click(n);
    frames(1);
    sim::bones[6] = hand;
    CHECK(live.empty() && restored());
}

static void testPredictions() {
    Mod* mod = nullptr;
    for (auto& c : categories()) for (auto& m : c.mods) if (m.name == "Predictions") mod = &m;
    auto toggle = [&] { Frame f{sim::in, sim::in, sim::head, sim::left, sim::right, sim::vel, sim::pos, 0.014f, now}; press(*mod, f); };
    Vec3 start = sim::hands[1];
    auto swing = [&] {
        Vec3 ahead;
        for (int i = 0; i < 40; i++) {
            now += 1 / 72.0;
            sim::hands[1].z += 4 / 72.0f;
            for (auto* p : {&sim::hands[0], &sim::hands[1], &sim::head.pos}) p->y -= 0.1f;
            Vec3 real = sim::hands[1];
            beforeMovement(now);
            ahead = sim::hands[1] - real;
            CHECK(length(sim::hands[0] - Vec3{0.3f, real.y, 0.4f}) < 1e-3f);
            modFrame(now);
            CHECK(length(sim::hands[1] - real) < 1e-4f);
        }
        return ahead;
    };
    sim::in = {};
    sim::lobby = {true, true, "x"};
    frames(2);
    CHECK(length(swing()) == 0);
    toggle();
    Vec3 ahead = swing();
    std::printf("4 m/s hand, High (2x): %.3f m ahead\n", double(ahead.z));
    CHECK(std::fabs(ahead.z - 4 * 0.05f) < 0.01f && std::fabs(ahead.y) < 0.01f);
    sim::lobby = {true, false, "forest;DEFAULT;Casual;;"};
    CHECK(length(swing()) == 0);
    CHECK(!mod->running && mod->enabled);
    toggle();
    sim::lobby = {true, true, "x"};
    frames(2);
    sim::hands[1] = start;
    sim::hands[0] = {0.3f, 1.7f, 0.4f};
    sim::head.pos = {0, 2, 0};
}

static void testRate() {
    Mod* mod = nullptr;
    for (auto& c : categories()) for (auto& m : c.mods) if (m.name == "Hz") mod = &m;
    auto next = [&] { Frame f{sim::in, sim::in, sim::head, sim::left, sim::right, sim::vel, sim::pos, 0.014f, now}; press(*mod, f); };
    auto measure = [&] {
        double tick = 1 / double(sim::rate);
        long shown = 0;
        int n = 0;
        while (double(shown) * tick < 10) {
            double ready = 100 + double(shown) * tick + 0.004;
            ready += frameWait(ready);
            shown = std::max(shown + 1, long(std::ceil((ready - 100) / tick - 1e-6)));
            n++;
        }
        return n / 10.0;
    };
    while (*mod->value) next();
    CHECK(sim::rate == 90 && frameWait(1) == 0);
    struct { float screen, fps; } const cases[]{{120, 120}, {120, 120}, {90, 90}, {80, 80}, {72, 72}, {120, 60}, {90, 45}, {90, 30}};
    for (auto c : cases) {
        next();
        double got = measure();
        std::printf("%s: screen %g, %.1f fps\n", mod->label().c_str(), double(sim::rate), got);
        CHECK(sim::rate == c.screen && std::fabs(got - double(c.fps)) < 1.5);
    }
    sim::lobby = {true, false, "forest;DEFAULT;Casual;;"};
    frames(1);
    CHECK(sim::rate == 90 && frameWait(1) == 0);
    sim::lobby = {true, true, "x"};
    frames(2);
    CHECK(mod->label() == "Hz: 30" && frameWait(1e6) >= 0 && frameWait(1e6) > 0.03);
    turnAllOff();
    CHECK(*mod->value == 0 && sim::rate == 90);
}

static Mod& named(char const* n) {
    for (auto& c : categories()) for (auto& m : c.mods) if (m.name == n) return m;
    std::abort();
}
static void pressMod(char const* n) {
    Frame f{sim::in, sim::in, sim::head, sim::left, sim::right, sim::vel, sim::pos, 0.014f, now};
    press(named(n), f);
}
static std::string onScreen() {
    for (auto* o : live) if (o->isText && std::fabs((o->pose.pos - sim::head.pos).z - 0.8f) < 1e-4f) return o->text;
    return "";
}
static void restart() {
    sim::lobby = {};
    frames(1);
    for (auto& c : categories()) for (auto& m : c.mods) {
        if (m.running) { if (m.off) m.off(); m.running = false; }
        m.enabled = false;
        if (m.value) *m.value = 0;
    }
}
static bool exists(char const* f) { return std::ifstream(f).good(); }

static void testSaving() {
    std::remove("save.txt"); std::remove("save.txt.starting");
    sim::in = {};
    loadMods("save.txt");
    sim::lobby = {false, {}, {}};
    frames(2);
    CHECK(onScreen().empty());
    pressMod("Halo"); pressMod("Low Gravity"); pressMod("Pico 4 Physics"); pressMod("Theme"); pressMod("Hz"); pressMod("Rainbow Menu");
    frames(2);
    CHECK(onScreen() == "Pico 4 Physics\nLow Gravity\nHalo");
    pressMod("Predictions");
    CHECK(!named("Pico 4 Physics").enabled && named("Predictions").running);
    pressMod("Pico 4 Physics");
    sim::lobby = {true, false, "forest;DEFAULT;Casual;;"};
    frames(1);
    CHECK(!anyOn() && onScreen().empty() && live.empty());

    auto theme = named("Theme").label();
    restart();
    CHECK(!named("Halo").enabled && named("Theme").label() != theme);
    std::ofstream("save.txt", std::ios::app) << "Some Removed Mod\ton\nTheme\tNo Such Theme\ngarbage\n";
    loadMods("save.txt");
    CHECK(named("Halo").enabled && named("Low Gravity").enabled && named("Pico 4 Physics").enabled);
    CHECK(named("Theme").label() == theme && named("Hz").label() == "Hz: 144" && menuSettings.rainbow);
    CHECK(!named("Predictions").enabled);
    CHECK(!anyOn());
    sim::lobby = {true, false, "forest;DEFAULT;Casual;;"};
    frames(5);
    CHECK(!anyOn() && !exists("save.txt.starting"));
    sim::lobby = {false, {}, {}};
    frames(2);
    CHECK(onScreen() == "Pico 4 Physics\nLow Gravity\nHalo" && exists("save.txt.starting"));
    frames(72 * 11);
    CHECK(!exists("save.txt.starting"));

    restart(); loadMods("save.txt"); sim::lobby = {false, {}, {}}; frames(5);
    std::ofstream("save.txt.starting").put('x');
    for (auto& c : categories()) for (auto& m : c.mods) { if (m.running && m.off) m.off(); m.running = m.enabled = false; }
    sim::lobby = {}; 
    loadMods("save.txt");
    sim::lobby = {true, true, "x"}; frames(5);
    CHECK(!anyOn() && named("Theme").label() == theme);
    pressMod("Hide Enabled Mods List"); pressMod("Halo"); frames(2);
    CHECK(onScreen().empty() && named("Halo").running);
    pressMod("Hide Enabled Mods List");
    enableAll(); frames(2);
    auto full = onScreen();
    CHECK(std::count(full.begin(), full.end(), '\n') == 17 && full.find(" more") != full.npos);
    turnAllOff();
    if (menuSettings.rainbow) pressMod("Rainbow Menu");
    while (menuSettings.theme) pressMod("Theme");
    loadMods("");
    { std::ofstream f("old.txt", std::ios::binary); f << "Theme\tii Orange\nHalo\ton\nMenu Size\tBig\n"; }
    std::remove("save.txt");
    loadMods("save.txt", "old.txt");
    CHECK(named("Halo").enabled && menuSettings.size == 2 && menuSettings.theme == 0 && named("Theme").label() == "Theme: HyperViper");
    pressMod("Menu Size");
    CHECK(exists("save.txt") && menuSettings.size == 0);
    loadMods("save.txt", "old.txt");
    CHECK(menuSettings.size == 0);
    pressMod("Menu Size");
    turnAllOff();
    loadMods("");
    std::remove("save.txt"); std::remove("old.txt");
}

static void testPico() {
    sim::lobby = {true, true, "x"};
    frames(2);
    pressMod("Pico 4 Physics");
    float lead = 0, glide = 0;
    for (int i = 0; i < 60; i++) {
        now += 1 / 72.0;
        if (i < 40) sim::hands[1].z += 4 / 72.0f;
        float real = sim::hands[1].z;
        beforeMovement(now);
        if (i == 39) lead = sim::hands[1].z - real;
        if (i == 41) glide = sim::hands[1].z - real;
        if (i == 59) CHECK(sim::hands[1].z - real < 0.01f);
        modFrame(now);
    }
    std::printf("Pico hands: %.3f m ahead, %.3f m past the stop\n", double(lead), double(glide));
    CHECK(lead > 0.12f && lead < 0.16f && glide > 0.07f);
    pressMod("Pico 4 Physics");
}

static void clean() {
    turnAllOff();
    sim::in = {};
    sim::vel = {};
    sim::touching = false;
    sim::lobby = {true, true, "x"};
    frames(2);
}

static void testSpeed() {
    clean();
    CHECK(sim::used[0] == 6.5f && sim::used[1] == 1.1f);
    pressMod("Speed Boost");
    while (named("Boost Strength").label() != "Boost Strength: Strong") pressMod("Boost Strength");
    frames(3);
    CHECK(sim::used[0] == 11 && sim::used[1] == 1.6f && restored());
    sim::gameSpeed = 14;
    frames(2);
    CHECK(sim::used[0] == 14);
    sim::gameSpeed = 6.5f;
    sim::lobby = {true, false, "forest;DEFAULT;Casual;;"};
    frames(1);
    CHECK(sim::used[0] == 6.5f);
    clean();
    pressMod("Grip Speed Boost [RG]");
    frames(2);
    CHECK(sim::used[0] == 6.5f);
    sim::in.rightGrab = true;
    frames(2);
    CHECK(sim::used[0] == 11);
    clean();
    pressMod("Uncap Max Velocity"); frames(2);
    CHECK(sim::used[0] == 1000 && sim::used[1] == 1.1f);
    pressMod("Always Max Velocity"); frames(2);
    CHECK(sim::used[0] == 6.5f && sim::used[1] == 99999);
    pressMod("PBBV Walk"); frames(2);
    CHECK(sim::used[0] == 0 && sim::used[1] == 1.1f);
    clean();
    pressMod("Slippery Hands"); frames(2);
    CHECK(sim::slipped);
    pressMod("Grippy Hands"); frames(2);
    CHECK(!sim::slipped && sim::used[3] == 1 && sim::used[4] == 1);
    pressMod("Slide Control"); frames(2);
    CHECK(sim::used[2] == 1 && restored());
    clean();
    CHECK(sim::used[2] == 0.00425f && sim::used[3] == 0.03f);
}

static void testNewMods() {
    clean();
    auto fresh = [] { sim::pos = {0, 1, 0}; sim::head.pos = {0, 2, 0}; sim::vel = {}; };
    pressMod("Noclip [RT]");
    sim::in.rightTrigger = 1; frames(2);
    CHECK(!sim::collisions);
    sim::in.rightTrigger = 0; frames(1);
    CHECK(sim::collisions);
    sim::in.rightTrigger = 1; frames(2);
    pressMod("Noclip [RT]"); frames(1);
    CHECK(sim::collisions);
    pressMod("Noclip [RT]"); frames(2);
    sim::lobby = {}; frames(1);
    CHECK(sim::collisions);
    clean(); fresh();

    pressMod("Airstrike [RG + RT]");
    sim::right = {{0, 2, 0}, euler(-90, 0, 0)};
    sim::in.rightGrab = true; frames(2);
    sim::in.rightTrigger = 1; frames(1);
    CHECK(length(sim::pos - Vec3{0, 31, 10}) < 0.01f && sim::vel.y < -19);
    frames(5);
    CHECK(length(sim::pos - Vec3{0, 31, 10}) < 0.01f);
    clean(); fresh();

    pressMod("Portal Gun [RG + RT / LT]");
    sim::in.rightGrab = true; frames(2);
    sim::in.rightTrigger = 1; frames(1); sim::in.rightTrigger = 0;
    sim::right.rot = euler(-90, 90, 0); sim::in.leftTrigger = 1; frames(1);
    sim::in = {}; frames(2);
    CHECK(sim::pos.y == 1);
    sim::head.pos = {0, 3, 9.7f}; sim::vel = {0, 0, 5};
    Vec3 from = sim::pos;
    frames(1);
    CHECK(length(sim::pos - from - (Vec3{9.7f, 3, 0} - sim::head.pos)) < 0.05f && sim::vel.z == 5);
    Vec3 out = sim::pos;
    sim::head.pos = {9.7f, 3, 0}; frames(5);
    CHECK(length(sim::pos - out) < 0.01f);
    clean(); fresh();

    pressMod("Lock Height"); sim::vel = {3, -7, 2}; frames(1);
    CHECK(sim::vel.x == 3 && std::fabs(sim::vel.y) < 0.2f);
    clean(); fresh();
    pressMod("Strafe"); sim::head.rot = {-0.70710678f, 0, 0, 0.70710678f}; sim::vel = {3, 0, 0}; frames(1);
    CHECK(std::fabs(length(sim::vel) - 3) < 0.01f);
    sim::head.rot = {};
    clean(); fresh();
    sim::right = {{5, 5, 5}, {}};
}

static void testRig() {
    clean();
    sim::head = {{0, 2, 0}, yaw(0.4f)};
    sim::left = {{-0.3f, 1.7f, 0.4f}, euler(10, 20, 30)};
    sim::right = {{0.3f, 1.6f, 0.4f}, euler(-20, 10, 5)};
    CHECK(length(rotate(euler(90, 0, 0), {0, 0, 1}) - Vec3{0, -1, 0}) < 1e-5f);
    CHECK(length(rotate(euler(30, 90, 0), {1, 0, 0}) - Vec3{0, 0, -1}) < 1e-5f);
    CHECK(length(rotate(euler(0, 0, 90), {1, 0, 0}) - Vec3{0, 1, 0}) < 1e-5f);

    Category* tab = nullptr;
    for (auto& c : categories()) if (c.name == "Rig") tab = &c;
    CHECK(tab && tab->mods.size() > 70);
    auto sane = [] {
        for (auto* p : {&sim::rig.body, &sim::rig.head, &sim::rig.left, &sim::rig.right})
            if (!std::isfinite(length(p->pos)) || std::fabs(dot(p->rot, p->rot) - 1) > 1e-3f) return false;
        return true;
    };
    game::Input const uses[]{{}, {.a = true}, {.b = true}, {.rightGrab = true}, {.rightTrigger = 1}, {.rightGrab = true, .rightTrigger = 1},
                             {.leftStick = {0.9f, 0.5f}}};
    for (int order = 0; order < 6; order++) {
        bool first = order % 2 == 0;
        sim::rigFirst = first;
        sim::bendFirst = order >= 4;
        sim::tracking = order >= 2;
        sim::torso = yaw(0.5f) * euler(12, 0, 5);
        frames(3);
        CHECK(rigOff() < 1e-3f);
        for (auto& m : tab->mods) {
            if (m.kind != Mod::Toggle) continue;
            Vec3 pos = sim::pos, vel = sim::vel;
            float most = 0;
            pressMod(m.name.c_str());
            for (auto const& use : uses) {
                sim::in = use;
                for (int i = 0; i < 40; i++) {
                    frames(1);
                    if (!sane()) { CHECK(!"a broken pose"); std::printf("  %s\n", m.name.c_str()); break; }
                    sim::head.pos.x += 0.01f;
                    sim::head.rot = euler(20 * std::sin(float(i) * 0.3f), 90 * std::sin(float(i) * 0.2f), 0);
                    most = std::max(most, rigOff());
                }
            }
            if (most < 0.05f) { CHECK(!"changes nothing"); std::printf("  %s\n", m.name.c_str()); }
            CHECK(length(sim::pos - pos) == 0 && length(sim::vel - vel) == 0);
            sim::in = {};
            frames(1);
            pressMod(m.name.c_str());
            frames(3);
            if (rigOff() > 1e-3f) { CHECK(!"not put back"); std::printf("  %s\n", m.name.c_str()); }
            sim::head = {{0, 2, 0}, yaw(0.4f)};
        }
        pressMod("Lay Down"); pressMod("T Pose [A]"); pressMod("Spin Head Y"); pressMod("Ghost [A]");
        sim::in.a = true;
        frames(5);
        CHECK(rigOff() > 0.5f);
        sim::lobby = {true, false, "forest;DEFAULT;Casual;;"};
        frames(1);
        if (first) CHECK(rigOff() < 0.02f);
        frames(2);
        CHECK(rigOff() < 1e-3f);
        clean();
        frames(3);
        CHECK(rigOff() < 1e-3f);
    }
    sim::rigFirst = true;
    sim::bendFirst = false;

    for (auto n : {"Double Rig", "Double Orbit Rig", "Flash Rig"}) {
        pressMod(n); frames(2);
        int swaps = 0, moved = 0, sent = 0;
        for (int i = 0; i < 720; i++) {
            Vec3 last = sim::rig.body.pos;
            frames(1);
            swaps += length(sim::rig.body.pos - last) > 0.9f;
            if (i % 8 == 0) { sent++; moved += dot(sim::rig.body.pos - sim::head.pos, right(sim::head.rot) + Vec3{0, 1, 0}) > 0.3f || sim::rig.body.pos.y < -9000; }
        }
        CHECK(swaps > 720 * 0.85);
        CHECK(moved > sent * 0.25 && moved < sent * 0.75);
        clean(); frames(2);
    }

    auto torsoUp = [] { return rotate(sim::seenTorso(), {0, 1, 0}); };
    sim::torso = sim::head.rot * euler(10, 0, 0);
    frames(2);
    CHECK(torsoUp().y > 0.98f && sim::bending);
    pressMod("Lay Down"); frames(3);
    CHECK(sim::bending && angleBetween(sim::seenTorso(), euler(90, 0.4f * 180 / kPi, 0) * euler(10, 0, 0)) < 0.5f);
    for (auto n : {"Upside Down Rig Full", "Upside Down Rig", "Upside Down Body"}) {
        pressMod(n); frames(3);
        CHECK(torsoUp().y < -0.97f);
    }
    clean(); frames(3);
    pressMod("T Pose [A]"); sim::in.a = true; frames(3);
    CHECK(!sim::bending);
    sim::in.a = false; frames(3);
    CHECK(sim::bending && rigOff() < 1e-3f);
    clean();
    for (auto n : {"Ghost [A]", "Laggy Rig", "Freeze Rig Body"}) {
        pressMod(n); sim::in.a = true; frames(3);
        Quat still = sim::seenTorso();
        sim::torso = sim::torso * euler(0, 40, 0); frames(5);
        CHECK(angleBetween(sim::seenTorso(), still) < 0.5f);
        clean(); frames(3);
        CHECK(rigOff() < 1e-3f);
    }
    sim::tracking = false;
    frames(3);

    pressMod("Lay Down"); pressMod("Ghost [A]");
    touch(3);
    CHECK(rowText(0) == "Ghost [A]");
    dump("menu-rig.tsv");
    touch(menu::kNext); touch(menu::kNext); touch(menu::kNext);
    dump("menu-rig2.tsv");
    touch(menu::kBack);
    clean();
    sim::head = {{0, 2, 0}, yaw(0.4f)};

    auto up = [] { return rotate(sim::rig.body.rot, {0, 1, 0}); };
    pressMod("Lay Down"); frames(2);
    CHECK(std::fabs(up().y) < 0.01f);
    pressMod("Upside Down Body"); frames(2);
    CHECK(up().y < -0.99f && !named("Lay Down").enabled);
    CHECK(length(sim::rig.left.pos - sim::left.pos) < 1e-3f);
    pressMod("Upside Down Rig Full"); frames(2);
    CHECK(up().y < -0.99f && length(sim::rig.left.pos - sim::left.pos) > 0.3f);
    clean(); frames(2);
    pressMod("T Pose [A]"); sim::in.a = true; frames(2);
    CHECK(std::fabs(length(sim::rig.left.pos - sim::rig.right.pos) - 2) < 0.01f);
    clean(); frames(2);
    pressMod("Ghost [A]"); sim::in.a = true; frames(2); sim::in.a = false; frames(2);
    Vec3 stood = sim::rig.body.pos;
    sim::head.pos.x += 5; frames(5);
    CHECK(length(sim::rig.body.pos - stood) < 1e-3f);
    sim::in.a = true; frames(2); sim::in.a = false; frames(2);
    CHECK(rigOff() < 1e-3f);
    pressMod("Ghost [A]");
    int jumps = sim::jumps;
    pressMod("Invisible [B]"); sim::in.b = true; frames(3);
    CHECK(sim::rig.body.pos.y < -90000 && sim::jumps == jumps + 1);
    pressMod("Reset Rig"); frames(3);
    CHECK(rigOff() < 1e-3f && !named("Invisible [B]").enabled && sim::jumps == jumps + 2);
    sim::in = {};
    pressMod("Rig Physics [RT]"); sim::in.rightTrigger = 1; sim::vel = {}; frames(36);
    CHECK(sim::rig.body.pos.y < sim::head.pos.y - 0.5f);
    clean();
    sim::head = {{0, 2, 0}, {}}; sim::left = {{-0.3f, 1.7f, 0.4f}, {}}; sim::right = {{5, 5, 5}, {}};

    uintptr_t code = 0x1000, method = 0x2000, hook = 0x3000;
    std::vector<uintptr_t> memory(80, 7), before;
    for (size_t i : {20u, 51u}) { memory[i] = code; memory[i + 1] = method; }
    memory[30] = code; memory[79] = code;
    before = memory;
    auto ptr = [](uintptr_t v) { return reinterpret_cast<void*>(v); };
    CHECK(replaceTableEntries(memory.data(), memory.data() + memory.size(), ptr(method), ptr(code), ptr(hook)) == ptr(code));
    CHECK(memory[20] == hook && memory[51] == hook);
    memory[20] = memory[51] = code;
    CHECK(memory == before);
    CHECK(!replaceTableEntries(memory.data(), memory.data() + memory.size(), ptr(0x9), ptr(code), ptr(hook)) && memory == before);
}

static void testSound() {
    clean();
    sim::lobby = {true, true, "x"};
    frames(2);
    click("Search MyInstants");
    CHECK(takeSoundboardQuery() && !takeSoundboardQuery());
    searchSoundboard("bonk");
    CHECK(sim::fetchUrl == "https://www.myinstants.com/en/search/?name=bonk");
    frames(2);
    CHECK(named("Sound 1").label() == "Sound 1: Bonk & Co" && named("Sound 2").label() == "Sound 2: Second");
    CHECK(named("Sound 3").label() == "Sound 3: no sound yet");
    pressMod("Sound 2"); frames(2);
    CHECK(sim::broadcasting && sim::fetchUrl == "https://www.myinstants.com/media/sounds/second.mp3");
    frames(80); CHECK(!sim::broadcasting);
    pressMod("Sound 1"); frames(2); CHECK(sim::broadcasting);
    pressMod("Stop Soundboard"); CHECK(!sim::broadcasting);
    pressMod("Mute Microphone"); frames(20); CHECK(!sim::recording);
    pressMod("Sound 1"); frames(2); CHECK(sim::broadcasting && sim::recording);
    frames(80); CHECK(!sim::broadcasting && !sim::recording);
    pressMod("Mute Microphone"); frames(5); CHECK(sim::recording && !named("Mute Microphone").enabled);
    searchSoundboard("");
    CHECK(sim::fetchUrl == "https://www.myinstants.com/en/index/us/");
    frames(2);
    pressMod("Next Soundboard Page");
    CHECK(sim::fetchUrl == "https://www.myinstants.com/en/index/us/?page=2");
    frames(2);
    pressMod("Previous Soundboard Page");
    CHECK(sim::fetchUrl == "https://www.myinstants.com/en/index/us/");
    frames(2);
    clean();
    pressMod("Wolf Sound Spam [RG]"); sim::heard.clear();
    frames(72);
    CHECK(sim::heard.empty());
    sim::in.rightGrab = true; frames(72);
    CHECK(sim::heard.size() >= 8 && sim::heard.size() <= 11 && sim::heard[0] == std::pair(195, false));
    pressMod("Siren Sound Spam [RG]"); sim::heard.clear(); frames(72);
    CHECK(!named("Wolf Sound Spam [RG]").enabled);
    for (size_t i = 0; i < sim::heard.size(); i++) CHECK(sim::heard[i].first == 48 || sim::heard[i].first == 50);
    CHECK(sim::heard.size() > 5 && sim::heard[0] != sim::heard[1]);
    sim::lobby = {true, false, "forest;DEFAULT;Casual;;"}; frames(1); sim::heard.clear(); frames(72);
    CHECK(sim::heard.empty());
    clean();
    while (named("Custom Sound ID").label() != "Custom Sound ID: 0") pressMod("Sound ID -1");
    pressMod("Sound ID -1"); CHECK(named("Custom Sound ID").label() == "Custom Sound ID: 339");
    pressMod("Sound ID +50"); CHECK(named("Custom Sound ID").label() == "Custom Sound ID: 49");
    pressMod("Override Tap Sound"); frames(3); sim::heard.clear();
    sim::touching = true; frames(30);
    CHECK(sim::heard.size() == 2 && sim::heard[0].first == 49 && sim::heard[0].second != sim::heard[1].second);
    clean();
    sim::heard.clear(); pressMod("Piano High F"); CHECK(sim::heard.size() == 1 && sim::heard[0].first == 307);

    auto see = [] { for (auto* o : live) if (o->isText && o->text.rfind("MIC", 0) == 0) return o->text; return std::string(); };
    pressMod("Mute Microphone"); frames(2);
    CHECK(!sim::recording && see() == "MIC OFF");
    LobbyInfo const publicLobby{true, false, "forest;DEFAULT;Casual;;"};
    sim::lobby = publicLobby; frames(5);
    CHECK(!sim::recording && see() == "MIC OFF");
    sim::micThere = false; frames(3); sim::micThere = true; sim::recording = true; frames(1);
    CHECK(!sim::recording);
    sim::lobby = {true, true, "x"}; frames(2);
    int restarts = sim::restarts;
    pressMod("Reload Microphone"); pressMod("Low Quality Microphone"); frames(200);
    CHECK(!sim::recording && sim::restarts == restarts && sim::mic.rate == 8000);
    pressMod("Low Quality Microphone");
    pressMod("Mute Microphone"); frames(2);
    CHECK(sim::recording && see().empty() && sim::mic.rate == 16000);
    sim::recording = false; frames(5);
    CHECK(!sim::recording);
    sim::recording = true;
    pressMod("High Quality Microphone"); restarts = sim::restarts; frames(300);
    CHECK(sim::mic.rate == 24000 && sim::mic.bits == 30000 && sim::restarts == restarts + 1);
    pressMod("Low Quality Microphone"); frames(300);
    CHECK(sim::mic.rate == 8000);
    clean();
    CHECK(sim::mic.rate == 16000 && sim::mic.bits == 20000);
    pressMod("VRChat Mic Indicators [B]"); frames(2);
    CHECK(see() == "MIC ON");
    sim::lobby = publicLobby; frames(2);
    sim::in.b = true; frames(10); sim::in.b = false; frames(2);
    CHECK(!sim::recording && see() == "MIC OFF");
    sim::in.b = true; frames(10); sim::in.b = false; frames(2);
    CHECK(sim::recording && see() == "MIC ON");
    pressMod("VRChat Mic Indicators [B]");
    pressMod("Microphone Feedback"); frames(2); CHECK(sim::echo);
    pressMod("Microphone Feedback"); frames(2); CHECK(!sim::echo && see().empty());
    clean();
}

static void testLook() {
    clean();
    menuSettings = {};
    for (int i = 0; i < menu::kButtonCount; i++) CHECK(menu::lamp(0).y - menu::kDotSize / 2 > -menu::box(0).size.y / 2);
    sim::in.y = true;
    frames(1);
    auto widest = [] { float w = 0; for (auto* o : live) if (!o->isText) w = std::max(w, o->size.y); return w; };
    float first = widest();
    frames(30);
    CHECK(first < widest() - 0.01f);
    CHECK(std::fabs(widest() - menu::kOutline.size.y) < 1e-4f);
    std::set<float> reds;
    int round = 0;
    for (auto* o : live) {
        if (o->isText || !o->visible) continue;
        round += o->shape == game::Shape::Column;
        Vec3 p = rotate(inverse(sim::left.rot), o->pose.pos - sim::left.pos);
        if (std::fabs(p.x - menu::kPanel.pos.x) < 1e-5f) {
            reds.insert(o->color.r);
            CHECK(std::fabs(p.y) + (o->shape == game::Shape::Column ? o->size.x : o->size.y) / 2 <= menu::kPanel.size.y / 2 + 1e-5f);
            CHECK(std::fabs(p.z) + o->size.z / 2 <= menu::kPanel.size.z / 2 + 1e-5f);
        }
    }
    CHECK(round >= 30 && reds.size() > 5);
    touch(1);
    auto lamp = [] {
        Vec3 at = (sim::left * Pose{menu::lamp(0), {}}).pos;
        for (auto* o : live) if (!o->isText && o->visible && length(o->pose.pos - at) < 1e-4f) return o->color.g;
        return -1.0f;
    };
    frames(30);
    float off = lamp();
    touch(0); frames(30);
    CHECK(off >= 0 && lamp() > off + 0.3f);
    touch(0); frames(30);
    CHECK(lamp() == off);
    touch(menu::kBack);
    clean();
}

static menu::Spot searchSpot;
static void poke(bool left, Vec3 at) {
    Pose& h = left ? sim::left : sim::right;
    h = {{left ? -5.0f : 5.0f, 5, 5}, {}};
    frames(16);
    h.pos = at - menu::kFingertip;
    frames(2);
    h.pos = {left ? -5.0f : 5.0f, 5, 5};
    frames(1);
}
static float searchSize() { return menu::kScales[size_t(menuSettings.size)]; }
static void key(char id, bool left = false) {
    for (auto k : menu::kKeys)
        if (k.id == id) return poke(left, (menu::floatingKeys(searchSpot, searchSize()) * Pose{menu::box(k).pos * searchSize(), {}}).pos);
    CHECK(!"no such key");
}
static void type(char const* text) { for (bool left = false; *text; text++, left = !left) key(char(std::toupper(*text)), left); }
static void pressFloating(int button, bool left = false) {
    poke(left, (menu::floatingMenu(searchSpot) * Pose{menu::box(button).pos * searchSize(), {}}).pos);
}
static std::string floatingRow(int button) {
    Pose at = menu::floatingMenu(searchSpot);
    for (auto* o : live) {
        if (!o->isText || !o->visible) continue;
        Vec3 off = rotate(inverse(at.rot), o->pose.pos - at.pos) - menu::label(button).pos * searchSize();
        if (std::fabs(off.y) < 1e-4f && std::fabs(off.z) < 1e-4f && std::fabs(off.x) < 0.004f) return o->text;
    }
    return "";
}
static void dumpSearch(char const* file) {
    std::ofstream out(file);
    Pose menuAt = menu::floatingMenu(searchSpot), keysAt = menu::floatingKeys(searchSpot, 1);
    for (auto* o : live) {
        if (!o->visible || o->text.find('\n') != o->text.npos) continue;
        for (bool keys : {false, true}) {
            Pose at = keys ? keysAt : menuAt;
            Vec3 p = rotate(inverse(at.rot), o->pose.pos - at.pos);
            if (p.x < 0.04f || p.x > 0.07f || std::fabs(p.y) > 0.26f || std::fabs(p.z) > (keys ? 0.11f : 0.25f)) continue;
            Vec3 face = rotate(inverse(at.rot) * o->pose.rot, {0, 0, 1});
            if (std::min({std::fabs(face.x), std::fabs(face.y), std::fabs(face.z)}) > 0.01f || std::max({std::fabs(face.x), std::fabs(face.y), std::fabs(face.z)}) < 0.7f) continue;
            if (std::max({std::fabs(face.x), std::fabs(face.y), std::fabs(face.z)}) < 0.99f && std::fabs(face.x) > 0.01f) continue;
            Vec3 s = o->size;
            if (o->shape == game::Shape::Column) s = {s.y * 2, s.x, s.z};
            out << (o->isText ? "text" : o->shape == game::Shape::Cube ? "cube" : "round") << '\t' << p.x << '\t' << p.y << '\t'
                << p.z - (keys ? 0.37f : 0) << '\t' << s.x << '\t' << s.y << '\t' << s.z << '\t' << o->color.r << '\t'
                << o->color.g << '\t' << o->color.b << '\t' << o->text << '\n';
            break;
        }
    }
}
static void testSearch() {
    clean();
    menuSettings = {};
    Pose leftBefore = sim::left, rightBefore = sim::right, headBefore = sim::head;
    std::set<char> ids;
    for (size_t a = 0; a < menu::kKeys.size(); a++) {
        auto p = menu::kKeys[a];
        ids.insert(p.id);
        CHECK(std::fabs(p.y) + p.width / 2 < menu::kKeyPanel.size.y / 2 && std::fabs(p.z) + menu::kKeyHeight / 2 < menu::kKeyPanel.size.z / 2);
        for (size_t b = 0; b < a; b++) {
            auto q = menu::kKeys[b];
            CHECK(std::fabs(p.y - q.y) > (p.width + q.width) / 2 || std::fabs(p.z - q.z) > menu::kKeyHeight);
        }
    }
    CHECK(ids.size() == 41);
    for (float turn : {0.0f, 1.0f, 3.0f, -2.0f})
        for (float size : menu::kScales) {
            menu::Spot s{{1, 2, 3}, turn};
            Pose m = menu::floatingMenu(s), k = menu::floatingKeys(s, size);
            CHECK(length(rotate(m.rot, {1, 0, 0}) - rotate(yaw(turn), {0, 0, -1})) < 1e-4f);
            CHECK(length(rotate(m.rot, {0, 1, 0}) - rotate(yaw(turn), {-1, 0, 0})) < 1e-4f);
            CHECK(length(rotate(m.rot, {0, 0, 1}) - Vec3{0, 1, 0}) < 1e-4f);
            CHECK(dot(rotate(k.rot, {1, 0, 0}), normalized(s.head - k.pos)) > 0.9f && rotate(k.rot, {0, 0, 1}).y > 0.5f);
            float menuBottom = (m * Pose{Vec3{0.05f, 0, -0.2371f} * size, {}}).pos.y;
            float keysTop = (k * Pose{Vec3{0.06f, 0, menu::kKeyPanel.size.z / 2} * size, {}}).pos.y;
            CHECK(keysTop < menuBottom);
        }

    sim::head = {{0, 2, 0}, yaw(0.5f)};
    searchSpot = {sim::head.pos, 0.5f};
    touch(menu::kSearch);
    sim::in = {};
    frames(30);
    CHECK(menuOpen && !live.empty());
    CHECK(floatingRow(0).rfind("Search", 0) == 0 && floatingRow(1) != "");
    sim::heard.clear();
    int clicks = sim::clicks;
    key('W', true); key('A'); key(menu::kEnter, true);
    CHECK((sim::heard == std::vector<std::pair<int, bool>>{{66, true}, {66, false}, {66, true}}) && sim::clicks == clicks);
    key(menu::kEnter);
    CHECK(!anyOn());
    int volume = menuSettings.volume;
    menuSettings.volume = 0;
    sim::heard.clear();
    key(menu::kClear);
    CHECK(sim::heard.empty());
    menuSettings.volume = volume;
    pressFloating(menu::kNext);
    CHECK(sim::heard.empty() && sim::clicks == clicks + 1);
    pressFloating(menu::kPrevious);
    menu::Finger typing;
    CHECK(typing.press(1, 10, menu::kKeyCooldown) && !typing.press(1, 10.05, menu::kKeyCooldown));
    CHECK(!typing.press(-1, 10.06) && typing.press(1, 10.12, menu::kKeyCooldown));

    type("wallwalk");
    CHECK(floatingRow(0).rfind("wallwalk", 0) == 0 && floatingRow(1) == "Wall Walk [Grips]" && floatingRow(2) == "Legitimate Wall Walk [Grips]" && floatingRow(3).empty());
    frames(30);
    dumpSearch("menu-search-one.tsv");
    key(menu::kEnter);
    CHECK(named("Wall Walk [Grips]").enabled);
    key(menu::kEnter, true);
    CHECK(!named("Wall Walk [Grips]").enabled);
    key(menu::kErase);
    CHECK(floatingRow(0).rfind("wallwal", 0) == 0 && floatingRow(0)[7] != 'k');
    key(menu::kClear);
    type("FLY");
    CHECK(floatingRow(1) == "Fly [A]");
    pressFloating(1, true);
    CHECK(named("Fly [A]").enabled);
    frames(30);
    dumpSearch("menu-search.tsv");
    std::string first = floatingRow(1);
    pressFloating(menu::kNext);
    CHECK(floatingRow(1) != first && floatingRow(0).rfind("fly", 0) == 0);
    pressFloating(menu::kPrevious);
    CHECK(floatingRow(1) == first);
    pressFloating(0);
    CHECK(floatingRow(1) == first);
    pressFloating(1);
    CHECK(!named("Fly [A]").enabled);
    type("zz");
    CHECK(floatingRow(1) == "No results found");
    key(menu::kEnter);
    pressFloating(1);
    CHECK(!anyOn());
    for (int i = 0; i < 30; i++) key('Q');
    CHECK(floatingRow(0).size() == menu::kMaxQuery + 1);

    key(menu::kClear);
    type("SPEEDBOOST");
    CHECK(floatingRow(1) == "Speed Boost");
    for (LobbyInfo locked : {LobbyInfo{true, false, "forest;DEFAULT;Casual;;"}, LobbyInfo{}}) {
        sim::lobby = locked;
        frames(2);
        key(menu::kEnter);
        CHECK(!named("Speed Boost").enabled && !anyOn());
        pressFloating(1);
        CHECK(!named("Speed Boost").enabled && !anyOn());
    }
    key(menu::kClear);
    type("OUTLINEMENU");
    key(menu::kEnter);
    CHECK(menuSettings.outline);
    key(menu::kEnter);
    CHECK(!menuSettings.outline);
    sim::lobby = {true, true, "x"};

    key(menu::kClear);
    type("MENUSIZE");
    key(menu::kEnter);
    CHECK(menuSettings.size == 2 && floatingRow(1) == "Menu Size: Big");
    key(menu::kEnter);
    CHECK(menuSettings.size == 0 && floatingRow(1) == "Menu Size: Small");
    key(menu::kEnter);
    CHECK(menuSettings.size == 1);
    sim::head.pos.x = 0.5f;
    frames(5);
    CHECK(floatingRow(0) != "");
    sim::head.pos.x = 3;
    frames(5);
    CHECK(floatingRow(0).empty());
    searchSpot.head = sim::head.pos;
    CHECK(floatingRow(0) != "");
    sim::head.rot = yaw(2);
    sim::in.y = true; frames(2); sim::in = {}; frames(2);
    searchSpot.yaw = 2;
    CHECK(floatingRow(0) != "" && floatingRow(1) == "Menu Size: Normal");
    key(menu::kClose);
    frames(3);
    CHECK(live.empty() && !menuOpen);

    sim::left = leftBefore; sim::right = rightBefore;
    touch(3);
    std::string row = rowText(0);
    for (int button : {int(menu::kSearch), int(menu::kBack)}) {
        searchSpot = {sim::head.pos, yawOf(sim::head.rot)};
        touch(menu::kSearch);
        frames(30);
        CHECK(floatingRow(0) != "");
        sim::in = {};
        pressFloating(button);
        frames(2);
        CHECK(live.empty());
        sim::left = leftBefore; sim::right = rightBefore;
        sim::in.y = true;
        frames(30);
        CHECK(rowText(0) == row);
    }
    touch(menu::kBack);
    menuSettings.size = 0;
    sim::in = {}; frames(2); sim::in.y = true; frames(30);
    touch(1); frames(30);
    Vec3 back = (sim::left * Pose{menu::box(menu::kBack).pos * 0.8f, {}}).pos;
    bool right = false;
    for (auto* o : live)
        if (!o->isText && o->visible && o->shape == game::Shape::Cube && length(o->pose.pos - back) < 1e-4f)
            right = std::fabs(o->size.z - menu::box(menu::kBack).size.z * 0.8f) < 1e-5f;
    CHECK(right);
    touch(menu::kBack);
    menuSettings.size = 1;
    sim::head = headBefore;
    clean();
}

static void testExtras() {
    clean();
    auto once = [](char const* n, Vec3 vel, bool touching) {
        sim::vel = vel; sim::touching = touching;
        Frame f{sim::in, sim::in, sim::head, sim::left, sim::right, vel, sim::pos, 0.014f, now};
        named(n).tick(f);
        return f.vel;
    };
    once("Hop Assist", {}, true);
    CHECK(std::fabs(once("Hop Assist", {0, 5, 0}, false).y - 6.5f) < 1e-3f);
    CHECK(once("Hop Assist", {0, 5, 0}, false).y == 5);
    once("Hop Assist", {}, true);
    CHECK(once("Hop Assist", {0, 20, 0}, false).y == 20);
    once("Soft Bounce", {0, -10, 0}, false);
    CHECK(std::fabs(once("Soft Bounce", {}, true).y - 4) < 1e-3f);
    CHECK(once("Soft Bounce", {}, true).y == 0);
    once("Cruise Assist", {5, 0, 0}, true);
    Vec3 v = once("Cruise Assist", {3, -2, 0}, false);
    CHECK(std::fabs(v.x - 5) < 1e-3f && v.y == -2);
    CHECK(length(once("Cruise Assist", {}, false)) == 0);
    sim::in.leftGrab = true;
    CHECK(length(once("Anchor Movement [LG]", {5, 5, 5}, false)) < 0.2f);
    sim::in = {};
    CHECK(once("Anchor Movement [LG]", {5, 5, 5}, false).x == 5);
    clean();
    pressMod("Cinematic Slow Motion"); frames(2);
    pressMod("Cinematic Fast Motion"); frames(2);
    CHECK(!named("Cinematic Slow Motion").enabled);
    clean();
    CHECK(restored());
    for (auto& c : categories()) for (auto& m : c.mods) CHECK(m.name.find("Preset") == std::string::npos);
}

static bool near(Vec3 a, Vec3 b, float off = 1e-3f) { return length(a - b) < off; }

static void testFifty() {
    clean();
    Vec3 const start = sim::pos;
    Pose const headBefore = sim::head, rightBefore = sim::right;
    sim::head = {{0, 2, 0}, {}};
    game::Input was{};
    auto once = [&](char const* n, Vec3 vel = {}, bool touching = false) {
        now += 0.014;
        sim::vel = vel; sim::touching = touching;
        Frame f{sim::in, was, sim::head, sim::left, sim::right, vel, start, 0.014f, now};
        named(n).tick(f);
        was = sim::in;
        return f;
    };
    auto pushOff = [&](Vec3 vel) { frames(1); once("Pull Mod [Grips]", vel, true); auto f = once("Pull Mod [Grips]", vel, false); CHECK(near(f.vel, vel)); return f.pos - start; };
    auto& power = *named("Pull Mod Power").value;
    power = 0;
    CHECK(length(pushOff({6.5f, 3, 0})) == 0);
    for (auto [setting, most] : {std::pair{0, 0.25f}, {1, 0.5f}, {2, 1.0f}, {3, 2.0f}}) {
        power = setting;
        for (bool left : {false, true}) {
            sim::in = {.leftGrab = left, .rightGrab = !left};
            CHECK(near(pushOff({6.5f, 3, 0}), {most, 0, 0}));
            CHECK(near(pushOff({0, 3, -3.25f}), {0, 0, -most / 2}));
        }
    }
    CHECK(length(pushOff({0, 5, 0})) == 0);
    CHECK(near(once("Pull Mod [Grips]", {6.5f, 0, 0}, false).pos, start));
    CHECK(near(once("Pull Mod [Grips]", {6.5f, 0, 0}, true).pos, start));
    sim::wallAt = 0.8f;
    CHECK(near(pushOff({6.5f, 0, 0}), {0.5f, 0, 0}));
    sim::wallAt = -1;
    power = 0;
    sim::in = {}; frames(1);

    CHECK(near(once("Dash Fly [A]", {1, 1, 1}).vel, {1, 1, 1}));
    sim::in.a = true;
    CHECK(near(once("Dash Fly [A]").vel, {0, 0, 8}));
    was = {};
    float left = once("Dash Left [A]").vel.x;
    CHECK(left < -1 && once("Dash Left [A]").vel.x == 0);
    was = {};
    CHECK(std::fabs(once("Dash Right [A]").vel.x + left) < 1e-3f);
    Vec3 v = once("Zero Gravity Slingshot Fly [A]").vel;
    CHECK(v.z > 0.05f && std::fabs(v.y - 9.81f * 0.014f) < 1e-3f);
    sim::in = {};
    CHECK(length(once("Zero Gravity Slingshot Fly [A]").vel) == 0);
    CHECK(length(once("Slingshot Bark Fly [Sticks]").vel) == 0);
    CHECK(once("Bark Fly [Sticks]").vel.y > 0.1f);
    sim::in = {.leftStick = {0, 1}, .rightStick = {0, 1}};
    for (auto n : {"Bark Fly [Sticks]", "Slingshot Bark Fly [Sticks]"}) { v = once(n).vel; CHECK(v.z > 0.3f && v.y > 0.3f && std::fabs(v.x) < 1e-3f); }
    sim::in = {};
    pressMod("Noclip Dash [A]"); frames(2);
    CHECK(sim::collisions);
    sim::in.a = true; sim::vel = {}; frames(2);
    CHECK(!sim::collisions && sim::vel.z > 0.2f);
    sim::in = {}; frames(2);
    CHECK(sim::collisions);
    clean();

    sim::in.leftStick = {0, 1};
    auto f = once("Sticky Drive [LS]", {3, 3, 3});
    CHECK(length(f.vel) == 0 && f.pos.z > start.z && std::fabs(f.pos.y - start.y + 9.25f) < 1e-3f);
    sim::wallAt = 0.2f;
    CHECK(near(once("Sticky Drive [LS]").pos, start));
    sim::wallAt = -1;
    sim::in = {.a = true};
    f = once("Long Jump [A]", {4, 2, 0});
    CHECK(near(f.vel, {4, 2, 0}) && std::fabs(f.pos.x - start.x - 4 * 0.6f * 0.014f) < 1e-4f && f.pos.y == start.y);
    CHECK(near(once("Long Jump [A]", {1, 0, 0}).vel, {4, 2, 0}));
    now += 0.6;
    CHECK(near(once("Long Jump [A]", {1, 0, 0}).vel, {1, 0, 0}));
    sim::in = {}; once("Long Jump [A]");
    CHECK(once("Ground Helper [RG]", {1, 5, 1}).vel.y == 5);
    sim::in.rightGrab = true;
    CHECK(near(once("Ground Helper [RG]", {1, 5, 1}).vel, {1, 0, 1}) && once("Ground Helper [RG]", {0, -3, 0}).vel.y == -3);

    sim::wallNormal = {-1, 0, 0}; sim::wallAt = 0.1f;
    frames(1); once("Wall Helper [RG]", {}, true);
    CHECK(near(once("Wall Helper [RG]", {-4, 3, 2}, false).vel, {0, 3, 2}));
    CHECK(near(once("Wall Helper [RG]", {-1, 3, 2}, false).vel, {0, 3, 2}));
    sim::in.rightTrigger = 1;
    CHECK(near(once("Wall Helper [RG]", {0, 4, 0}, false).vel, {0, 6, 0}));
    CHECK(near(once("Wall Helper [RG]", {0, 4, 0}, false).vel, {0, 4, 0}));
    sim::in = {};
    CHECK(near(once("Wall Helper [RG]", {-4, 3, 2}, false).vel, {-4, 3, 2}));
    CHECK(length(once("Legitimate Wall Walk [Grips]", {}, true).vel) == 0);
    sim::in.rightGrab = true;
    CHECK(once("Legitimate Wall Walk [Grips]", {}, true).vel.x > 0.01f);
    sim::wallAt = 3;
    CHECK(length(once("Legitimate Wall Walk [Grips]", {}, false).vel) == 0);
    sim::wallAt = -1; sim::wallNormal = {0, 1, 0};
    once("Play Space Drag [Grips]"); once("Play Space Drag [Grips]");
    sim::right.pos.x += 0.1f;
    CHECK(near(once("Play Space Drag [Grips]").vel, {-1, 0, 0}));
    sim::in = {};
    sim::right.pos.x += 0.1f;
    CHECK(length(once("Play Space Drag [Grips]").vel) == 0);
    sim::right = rightBefore;
    frames(1);

    size_t before = live.size();
    sim::right.pos = {3, 2, 1};
    for (auto n : {"Checkpoint [RG / A]", "C4 [RG / A]", "Advanced Checkpoints [RG / LS / A]"}) {
        was = {}; sim::in = {.a = true};
        f = once(n);
        CHECK(near(f.pos, start) && length(f.vel) == 0);
        sim::in = {.rightGrab = true}; once(n);
        CHECK(live.size() > before);
        sim::in = {.a = true}; f = once(n);
        if (named(n).name[1] == '4') CHECK(near(f.vel, normalized(Vec3{0, 1.65f, 0} - sim::right.pos) * 25));
        else CHECK(near(f.pos - start, sim::right.pos - sim::head.pos));
        named(n).off();
        CHECK(live.size() == before);
    }
    was = {};
    char const* many = "Advanced Checkpoints [RG / LS / A]";
    for (float x : {1.0f, 2.0f, 3.0f}) {
        sim::right.pos = {x, 2, 0};
        sim::in = {.rightGrab = true}; once(many); sim::in = {}; once(many);
    }
    auto goesTo = [&] { sim::in = {.a = true}; float x = once(many).pos.x - start.x; sim::in = {}; once(many); return x; };
    CHECK(std::fabs(goesTo() - 3) < 1e-3f);
    sim::in.leftStick.x = 1; once(many); once(many); sim::in = {}; once(many);
    CHECK(std::fabs(goesTo() - 1) < 1e-3f);
    sim::in.leftStick.x = -1; once(many); sim::in = {}; once(many);
    CHECK(std::fabs(goesTo() - 3) < 1e-3f);
    for (int i = 0; i < 30; i++) { sim::in = {.rightGrab = true}; once(many); sim::in = {}; once(many); }
    CHECK(live.size() == before + 12);
    named(many).off();
    CHECK(live.size() == before);
    was = {};
    sim::in = {}; pressMod("Drop Platform [A]"); frames(1);
    before = live.size();
    for (int i = 0; i < 20; i++) { now += 0.5; sim::in = {.a = true}; frames(2); sim::in = {}; frames(2); }
    CHECK(live.size() == before + 12);
    bool solid = false;
    for (auto* o : live) solid = solid || std::fabs(o->pose.pos.y - 0.95f) < 1e-3f;
    CHECK(solid);
    pressMod("Drop Platform [A]"); frames(1);
    CHECK(live.size() <= before);

    clean();
    *named("Timer Speed").value = 5;
    pressMod("Timer"); frames(1);
    CHECK(sim::timeScale == 2);
    pressMod("Cinematic Slow Motion"); frames(1);
    CHECK(!named("Timer").enabled);
    clean();
    CHECK(sim::timeScale == 1);
    *named("Timer Speed").value = 3;
    *named("Arm Length").value = 3;
    pressMod("Extenders [RT]"); frames(1);
    CHECK(sim::arm < 1.05f);
    frames(80);
    CHECK(std::fabs(sim::arm - 1.6f) < 1e-3f);
    sim::in.rightTrigger = 1; frames(36);
    CHECK(sim::arm > 1.2f && sim::arm < 1.4f);
    pressMod("Long Arms"); frames(1);
    CHECK(!named("Extenders [RT]").enabled && std::fabs(sim::arm - 1.6f) < 1e-3f);
    clean();
    CHECK(restored());

    auto headIs = [](Quat want) { return angleBetween(sim::rig.head.rot, sim::head.rot * want) < 0.5f; };
    for (auto [n, want] : {std::pair{"Upside Down Head", euler(0, 0, 180)}, {"Backwards Head", euler(0, 180, 0)}, {"Sideways Head", euler(0, 90, 0)}, {"Broken Neck", euler(0, 0, 90)}}) {
        pressMod(n); frames(2);
        CHECK(headIs(want));
        pressMod(n); frames(2);
        CHECK(headIs({}));
    }
    pressMod("Head Bang");
    int nods = 0;
    float last = 0, most = 0, least = 90;
    for (int i = 0; i < 720; i++) {
        frames(1);
        float a = angleBetween(sim::rig.head.rot, sim::head.rot);
        nods += a > last + 20;
        most = std::max(most, a); least = std::min(least, a);
        last = a;
    }
    CHECK(nods >= 26 && nods <= 27 && most > 40 && least < 5);
    clean();
    sim::head = headBefore; sim::right = rightBefore; sim::pos = start;
    frames(2);
    CHECK(live.empty() && restored());
}

static void testHands() {
    clean();
    Pose const headBefore = sim::head, leftBefore = sim::left, rightBefore = sim::right;
    sim::head = {{0, 2, 0}, {}};
    Vec3 const home[2]{sim::hands[0], sim::hands[1]};
    Vec3 seen[2];
    auto step = [&] {
        now += 1 / 72.0;
        Vec3 real[2]{sim::hands[0], sim::hands[1]};
        beforeMovement(now);
        for (int i : {0, 1}) seen[i] = sim::hands[i];
        modFrame(now);
        CHECK(near(sim::hands[0], real[0], 1e-4f) && near(sim::hands[1], real[1], 1e-4f));
    };
    auto steps = [&](int n) { for (int i = 0; i < n; i++) step(); };
    auto unmoved = [&] { return near(seen[0], sim::hands[0], 1e-4f) && near(seen[1], sim::hands[1], 1e-4f); };
    std::vector<char const*> const all{"Auto Walk [LS]", "Auto Funny Run [RG]", "Auto Pinch Climb [RG]", "Auto Elevator Climb [RG]", "Flick Jump [A]",
        "Throw Controllers [X / A]", "Controller Flick [X / A]", "Flip Hands", "Freeze Left Hand", "Freeze Right Hand",
        "Stick Long Arms", "Multiplied Long Arms", "Vertical Long Arms", "Horizontal Long Arms"};
    game::Input const everything{.leftGrab = true, .rightGrab = true, .x = true, .a = true, .leftStick = {0.9f, 0.9f}};
    *named("Arm Length").value = 3;
    for (auto n : all) {
        pressMod(n);
        bool always = std::string(n).back() != ']';
        steps(3);
        if (std::string(n).rfind("Freeze", 0) != 0) CHECK(unmoved() == !always);
        sim::in = everything;
        float most[2]{};
        for (int i = 0; i < 72; i++) {
            sim::hands[0].x += 0.002f; sim::hands[1].x -= 0.002f;
            step();
            for (int h : {0, 1}) { most[h] = std::max(most[h], length(seen[h] - sim::hands[h])); CHECK(std::isfinite(length(seen[h]))); }
        }
        std::string name = n;
        bool rightOnly = name == "Auto Elevator Climb [RG]" || name == "Flick Jump [A]" || name == "Freeze Right Hand";
        if ((most[0] > 0.02f) != (name != "Freeze Left Hand") || (most[1] > 0.02f) != !rightOnly) { CHECK(!"wrong hands"); std::printf("  %s\n", n); }
        sim::lobby = {true, false, "forest;DEFAULT;Casual;;"};
        step();
        CHECK(unmoved());
        clean();
        sim::hands[0] = home[0]; sim::hands[1] = home[1];
        steps(2);
        CHECK(unmoved());
    }
    Vec3 const head = sim::head.pos;
    auto check = [&](char const* n, Vec3 right, Vec3 left) {
        pressMod(n); steps(3);
        if (!near(seen[0], right) || !near(seen[1], left)) { CHECK(!"wrong place"); std::printf("  %s\n", n); }
        clean(); steps(1);
    };
    auto arm = [&](Vec3 p, float x, float y) { Vec3 d = p - head; return head + Vec3{d.x * x, d.y * y, d.z * x}; };
    check("Flip Hands", home[1], home[0]);
    *named("Arm Length").value = 3;
    check("Multiplied Long Arms", arm(home[0], 1.6f, 1.6f), arm(home[1], 1.6f, 1.6f));
    check("Vertical Long Arms", arm(home[0], 1, 1.6f), arm(home[1], 1, 1.6f));
    check("Horizontal Long Arms", arm(home[0], 1.6f, 1), arm(home[1], 1.6f, 1));
    check("Stick Long Arms", home[0] + Vec3{0, 0, 0.6f}, home[1] + Vec3{0, 0, 0.6f});
    pressMod("Freeze Left Hand"); steps(1);
    sim::head.pos.y += 1; sim::hands[0].y += 1; sim::hands[1].y += 1;
    sim::hands[1].x -= 0.3f;
    step();
    CHECK(near(seen[1], home[1] + Vec3{0, 1, 0}) && near(seen[0], sim::hands[0]));
    clean();
    sim::head.pos = head; sim::hands[0] = home[0]; sim::hands[1] = home[1]; steps(1);
    pressMod("Throw Controllers [X / A]"); steps(1);
    sim::in.a = true; steps(36);
    CHECK(seen[0].y < home[0].y - 1.0f && seen[0].y > home[0].y - 1.5f && near(seen[1], home[1]));
    sim::in = {}; step();
    CHECK(unmoved());
    clean(); steps(1);
    pressMod("Controller Flick [X / A]"); steps(1);
    for (int i = 0; i < 30; i++) { sim::hands[1].z += 2 / 72.0f; step(); }
    sim::in.x = true; sim::hands[1].z += 2 / 72.0f; step();
    Vec3 let = sim::hands[1];
    steps(36);
    CHECK(std::fabs(seen[1].z - let.z - 1) < 0.15f && std::fabs(seen[1].y - let.y) < 0.05f);
    clean();
    sim::hands[1] = home[1];
    sim::head = headBefore; sim::left = leftBefore; sim::right = rightBefore;
    frames(2);
    CHECK(restored());
}

static void testNewSettings() {
    clean();
    auto reopen = [] { sim::in = {}; frames(2); sim::in.y = true; frames(16); };
    reopen();
    touch(1);
    CHECK(rowText(menu::kBack) == "Return");
    pressMod("Disable Return Button"); pressMod("Disable Search Button"); reopen(); touch(1);
    CHECK(rowText(menu::kBack).empty());
    std::string first = rowText(0);
    touch(menu::kBack); touch(menu::kSearch);
    CHECK(rowText(0) == first);
    reopen();
    CHECK(rowText(0).rfind("Enabled", 0) == 0);
    pressMod("Disable Return Button"); pressMod("Disable Search Button"); reopen();

    pressMod("Alphabetize Menu"); pressMod("Swap Button Colors"); reopen();
    dump("menu-sorted.tsv");
    pressMod("Swap Button Colors"); reopen();
    CHECK(rowText(0).rfind("Enabled", 0) == 0);
    auto lower = [](std::string t) { for (auto& c : t) c = char(std::tolower((unsigned char)c)); return t; };
    std::string last;
    size_t shown = categories().size();
    for (size_t i = 1; i <= shown; i++) {
        size_t row = i % size_t(menu::kRows);
        if (row == 0) touch(menu::kNext);
        CHECK(lower(rowText(int(row))) > last);
        last = lower(rowText(int(row)));
    }
    touch(menu::kNext);
    CHECK(rowText(0).rfind("Enabled", 0) == 0);
    std::string tab = rowText(1);
    Category* opened = nullptr;
    for (auto& c : categories()) if (c.name == tab) opened = &c;
    CHECK(opened);
    touch(1);
    Mod* second = nullptr;
    for (auto& m : opened->mods) if (m.label() == rowText(1)) second = &m;
    CHECK(second && lower(rowText(0)) < lower(rowText(1)));
    if (second && second->kind == Mod::Toggle) { touch(1); CHECK(second->enabled); touch(1); CHECK(!second->enabled); }
    pressMod("Alphabetize Menu"); reopen();
    touch(menu::kBack);
    while (rowText(0).rfind("Enabled", 0) != 0) touch(menu::kNext);

    sim::in = {}; frames(2);
    Pose const leftBefore = sim::left, rightBefore = sim::right;
    sim::left = {{-1, 1, 0}, {}}; sim::right = {{1, 1, 0}, {}};
    auto gun = [](game::Input in) { Frame f{in, in, sim::head, sim::left, sim::right, {}, {}, 0.014f, now}; return gunHand(f); };
    game::Input const grip{.rightGrab = true}, both{.rightGrab = true, .rightTrigger = 1}, lefts{.leftGrab = true, .leftTrigger = 1};
    CHECK(!gun({}).grip && gun(grip).grip && !gun(grip).trigger && gun(both).trigger && !gun(lefts).grip && gun(grip).hand.pos.x == 1);
    pressMod("Gripless Guns");
    CHECK(gun({}).grip && !gun({}).trigger);
    pressMod("Gripless Guns"); pressMod("Triggerless Guns");
    CHECK(!gun({}).trigger && gun(grip).trigger);
    pressMod("Triggerless Guns"); pressMod("Swap Gun Hand");
    CHECK(gun(lefts).grip && gun(lefts).trigger && !gun(both).grip && gun(lefts).hand.pos.x == -1);
    pressMod("Swap Gun Hand");
    pressMod("Teleport Gun [RG + RT]");
    sim::in = grip; frames(3);
    auto dot = [] { for (auto* o : live) if (!o->isText && o->visible) return o->pose.pos; return Vec3{}; };
    CHECK(near(dot(), {1, -9, 0}));
    pressMod("Smooth Gun Pointer"); frames(1);
    sim::right.pos.x = 2; frames(2);
    CHECK(dot().x > 1.1f && dot().x < 1.6f);
    frames(72);
    CHECK(near(dot(), {2, -9, 0}, 0.01f));
    pressMod("Smooth Gun Pointer");
    sim::left = leftBefore; sim::right = rightBefore;
    clean();
    CHECK(live.empty() && restored());
}

static void testPointing() {
    clean();
    Pose const leftBefore = sim::left, rightBefore = sim::right;
    Vec3 const start = sim::pos;
    for (Quat turn : {euler(-90, 0, 0), euler(-90, 70, 0), euler(-60, -120, 30)}) {
        sim::left = {{-1, 3, 0}, turn}; sim::right = {{1, 3, 0}, turn};
        Vec3 const way = normalized(rotate(turn, menu::kFingertip));
        auto somethingAt = [](Vec3 at) { for (auto* o : live) if (!o->isText && o->visible && near(o->pose.pos, at, 0.01f)) return true; return false; };
        for (bool left : {false, true}) {
            if (left) pressMod("Swap Gun Hand");
            Vec3 hit = (left ? sim::left : sim::right).pos + way * 10;
            for (auto n : {"Fly Towards Gun [RG + RT]", "Platform Gun [RG + RT]", "Teleport Gun [RG + RT]", "Airstrike [RG + RT]", "Portal Gun [RG + RT / LT]", "Draw Gun [RG + RT]", "Rig Gun [RG + RT]"}) {
                pressMod(n);
                sim::in = left ? game::Input{.leftGrab = true} : game::Input{.rightGrab = true};
                frames(2);
                if (!somethingAt(hit)) { CHECK(!"aims somewhere else"); std::printf("  %s\n", n); }
                clean();
            }
            if (left) pressMod("Swap Gun Hand");
        }
        pressMod("Hand Fly [RG]"); sim::in.rightGrab = true; frames(1);
        Vec3 from = sim::pos; frames(20);
        CHECK(length(sim::pos - from) > 0.5f && near(normalized(sim::pos - from), way, 0.01f));
        clean();
        pressMod("Laser Pointers"); frames(2);
        CHECK(somethingAt(sim::left.pos + way * 10) && somethingAt(sim::right.pos + way * 10));
        clean();
        for (bool left : {false, true}) {
            pressMod(left ? "Left Grapple [LT]" : "Right Grapple [RT]"); sim::vel = {};
            sim::in = left ? game::Input{.leftTrigger = 1} : game::Input{.rightTrigger = 1}; frames(3);
            CHECK(length(sim::vel) > 0.1f && near(normalized(sim::vel), way, 0.02f) && somethingAt((left ? sim::left : sim::right).pos + way * 10));
            clean();
        }
        pressMod("Throw Balls [A]"); sim::in.a = true; frames(1);
        CHECK(somethingAt(sim::right.pos + way * 0.3f));
        clean();
    }
    sim::left = leftBefore; sim::right = rightBefore; sim::pos = start;
    clean();
    CHECK(live.empty() && restored());
}

static void testEnabledTab() {
    clean();
    std::vector<char const*> const names{"Halo", "Crown", "Tail", "Wings", "Low Gravity", "Hand Cubes", "Fireflies", "Speed Boost", "Compass"};
    sim::in.y = true; frames(16);
    CHECK(rowText(0) == "Enabled (0)");
    touch(0);
    CHECK(rowText(0) == "Nothing is on yet");
    touch(0);
    for (auto n : names) pressMod(n);
    touch(menu::kBack);
    CHECK(rowText(0) == "Enabled (9)");
    touch(0);
    CHECK(rowText(0) == "Speed Boost" && named("Speed Boost").running);
    dump("menu-enabled.tsv");
    touch(0);
    CHECK(!named("Speed Boost").enabled && !named("Speed Boost").running && rowText(0) == "Low Gravity");
    pressMod("Speed Boost");
    touch(menu::kBack); touch(0);
    touch(menu::kNext);
    CHECK(rowText(0) == "Compass" && rowText(1).empty());
    touch(0);
    CHECK(!named("Compass").enabled && rowText(7) == "Fireflies");
    sim::lobby = {true, false, "forest;DEFAULT;Casual;;"};
    frames(2);
    touch(0);
    CHECK(named("Speed Boost").enabled && !anyOn());
    sim::lobby = {true, true, "x"};
    touch(menu::kBack);
    clean();
}

static void testMenuSettings() {
    clean();
    auto title = [] {
        Vec3 at = (sim::left * Pose{menu::kTitle.pos * menu::kScales[size_t(menuSettings.size)], {}}).pos;
        for (auto* o : live) if (o->isText && o->visible && length(o->pose.pos - at) < 1e-4f) return o->text;
        return std::string("?");
    };
    auto reopen = [] { sim::in = {}; frames(2); sim::in.y = true; frames(16); };
    pressMod("Uppercase Mode"); reopen();
    CHECK(title() == "HYPERVIPER MENU <color=white>[1]</color>" && rowText(1) == "FLY" && rowText(menu::kNext) == ">");
    pressMod("Lowercase Mode"); reopen();
    CHECK(rowText(1) == "fly");
    pressMod("Lowercase Mode"); pressMod("Underline Text"); reopen();
    CHECK(rowText(1) == "<u>Fly</u>");
    pressMod("Underline Text"); pressMod("Disable Page Number"); pressMod("Disable Menu Title"); pressMod("Disable Disconnect Button"); reopen();
    CHECK(title().empty() && rowText(menu::kLeave).empty());
    int leaves = sim::leaves;
    touch(menu::kLeave);
    CHECK(sim::leaves == leaves);
    pressMod("Disable Page Number"); pressMod("Disable Menu Title"); pressMod("Disable Disconnect Button");
    pressMod("Checkbox Buttons"); pressMod("Outline Menu"); pressMod("Halo"); reopen();
    touch(0);
    CHECK(rowText(0) == "[x] Halo");
    touch(menu::kBack);
    pressMod("Checkbox Buttons"); pressMod("Outline Menu"); pressMod("Halo");

    pressMod("Right Hand Menu [B]");
    sim::in = {}; sim::in.y = true; frames(2);
    CHECK(live.empty());
    sim::in = {}; sim::in.b = true;
    sim::left = {{5, 5, 5}, {}}; sim::right = {{0.3f, 1.7f, 0.4f}, {}}; frames(16);
    CHECK(!live.empty());
    Pose menu{sim::right.pos, Quat{0, 0, 1, 0}};
    int clicks = sim::clicks;
    sim::left.pos = (menu * Pose{menu::box(1).pos * menu::kScales[size_t(menuSettings.size)], {}}).pos - menu::kFingertip;
    CHECK(sim::left.pos.x < sim::right.pos.x);
    frames(2);
    CHECK(sim::clicks == clicks + 1);
    sim::left.pos = {5, 5, 5}; frames(16);
    sim::left.pos = (menu * Pose{menu::box(menu::kBack).pos * menu::kScales[size_t(menuSettings.size)], {}}).pos - menu::kFingertip;
    frames(2);
    pressMod("Right Hand Menu [B]");
    sim::left = {{-0.3f, 1.7f, 0.4f}, {}}; sim::right = {{5, 5, 5}, {}};
    clean();
    CHECK(live.empty());
}

static std::string aboutText() {
    for (auto* o : live)
        if (o->isText && o->visible && (o->text.find("What it does") != o->text.npos || o->text.find("WHAT IT DOES") != o->text.npos)) return o->text;
    return "";
}
static void ask(int button) {
    float scale = menu::kScales[size_t(menuSettings.size)];
    sim::in.y = true;
    Vec3 at = (sim::left * Pose{menu::box(button).pos * scale, {}}).pos - menu::kFingertip;
    sim::right = {at + rotate(sim::left.rot, {0.08f, 0, 0}), {}};
    frames(16);
    sim::in.a = true;
    frames(3);
    sim::right.pos = at;
    frames(2);
    sim::right.pos = at + rotate(sim::left.rot, {0.08f, 0, 0});
    frames(3);
    sim::in.a = false;
    frames(2);
}
static bool mentions(std::string const& text, std::string const& word) {
    auto part = [](char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0; };
    for (size_t at = text.find(word); at != text.npos; at = text.find(word, at + 1))
        if ((at == 0 || !part(text[at - 1])) && (at + word.size() >= text.size() || !part(text[at + word.size()]) || text[at + word.size()] == 's')) return true;
    return false;
}
static void testAbout() {
    size_t count = 0;
    for (auto& c : categories())
        for (auto& m : c.mods) {
            count++;
            auto a = aboutMod(m);
            bool bad = a.what.size() < 10 || a.how.size() < 5 || a.what.back() != '.' || a.how.back() != '.';
            for (bool capitals : {false, true}) {
                size_t lines = 3;
                for (auto* part : {&a.what, &a.how}) lines += wrapped(*part, menu::kAboutWidth / (menu::kAboutLine / 1.15f) * 0.95f, capitals).size();
                bad = bad || lines > static_cast<size_t>(menu::kAboutLines);
            }
            std::string how = a.how;
            size_t open = m.name.find('[');
            if (open != m.name.npos) {
                std::string keys = m.name.substr(open);
                std::pair<char const*, char const*> const names[]{{"A", "A"}, {"B", "B"}, {"X", "X"}, {"LT", "left trigger"}, {"RT", "right trigger"},
                    {"LG", "left grip"}, {"RG", "right grip"}, {"LS", "left stick"}, {"RS", "right stick"}, {"Grips", "grip"}, {"Sticks", "stick"}, {"Triggers", "triggers"}};
                for (auto [key, name] : names) {
                    if (!mentions(keys, key)) continue;
                    std::string any = how;
                    if (std::strlen(key) > 1) for (auto& ch : any) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                    if (!mentions(any, name)) { bad = true; std::printf("%s is not in the text of ", name); }
                }
            }
            if (bad) std::printf("bad text: %s\n", m.name.c_str());
            CHECK(!bad);
        }
    CHECK(count == aboutCount());
    CHECK(wrapped("aa bb", 1, false).size() == 2 && wrapped("aa bb", 9, false).size() == 1 && wrapped("", 9, false).size() == 1);

    clean();
    menuSettings = {};
    Pose leftBefore = sim::left, rightBefore = sim::right, headBefore = sim::head;
    auto title = [] {
        Vec3 at = (sim::left * Pose{menu::kTitle.pos, {}}).pos;
        for (auto* o : live) if (o->isText && o->visible && length(o->pose.pos - at) < 1e-4f) return o->text;
        return std::string();
    };
    sim::in = {}; frames(2);
    touch(1);
    CHECK(rowText(0) == "Fly [A]");
    Vec3 before = sim::pos;
    pressMod("Fly [A]");
    ask(1);
    CHECK(title() == "Trigger Fly [RT]" && !named("Trigger Fly [RT]").enabled && length(sim::pos - before) == 0);
    CHECK(aboutText().find("Hold right trigger") != std::string::npos);
    CHECK(rowText(0).empty() && rowText(6).empty() && rowText(7) == "Trigger Fly [RT]" && rowText(menu::kBack) == "Return");
    touch(3); CHECK(title() == "Trigger Fly [RT]");
    dump("about-fly.tsv");
    touch(7); CHECK(named("Trigger Fly [RT]").enabled);
    touch(7); CHECK(!named("Trigger Fly [RT]").enabled);
    touch(menu::kNext); CHECK(title() == "Joystick Fly [LS]");
    touch(menu::kPrevious); touch(menu::kPrevious); touch(menu::kPrevious);
    CHECK(title() == "Fly Speed");
    dump("about-choice.tsv");
    touch(menu::kBack);
    CHECK(aboutText().empty() && rowText(0) == "Fly [A]" && rowText(1) == "Trigger Fly [RT]");
    sim::right = {{5, 5, 5}, {}}; frames(2);
    sim::in.a = true; frames(5); sim::in.a = false; frames(2);
    CHECK(length(sim::pos - before) > 0.1f);
    pressMod("Fly [A]");
    ask(2);
    CHECK(!aboutText().empty());
    sim::in = {}; frames(3); sim::in.y = true; frames(16);
    CHECK(aboutText().empty() && rowText(0) == "Fly [A]");
    touch(menu::kBack);
    ask(1);
    CHECK(aboutText().empty() && rowText(0) == "Fly [A]");
    sim::lobby = {true, false, "forest;DEFAULT;Infection;;"};
    frames(3);
    ask(0);
    CHECK(title() == "Fly [A]" && !aboutText().empty());
    touch(7); CHECK(!named("Fly [A]").enabled);
    touch(menu::kBack);
    sim::lobby = {true, true, "x"};
    frames(2);
    menuSettings.upper = true;
    menuSettings.hideReturn = true;
    ask(5 + kExtra);
    CHECK(aboutText().find("HOLD A TO SPEED UP") != std::string::npos && rowText(menu::kBack) == "RETURN");
    dump("about-capitals.tsv");
    sim::in = {}; frames(3);
    menuSettings = {};
    sim::in = {}; frames(3);

    pressMod("Flick Jump [A]");
    sim::in.y = true; frames(16);
    sim::right = {(sim::left * Pose{menu::box(3).pos, {}}).pos - menu::kFingertip + rotate(sim::left.rot, {0.08f, 0, 0}), {}};
    frames(3);
    beforeMovement(now += 0.01);
    float idle = sim::hands[0].y;
    modFrame(now);
    sim::in.a = true;
    beforeMovement(now += 0.01);
    CHECK(std::fabs(sim::hands[0].y - idle) < 0.2f);
    modFrame(now);
    sim::in.a = false; frames(2);
    sim::right = {{5, 5, 5}, {}}; frames(2);
    sim::in.a = true;
    beforeMovement(now += 0.01);
    CHECK(sim::hands[0].y < idle - 1);
    modFrame(now);
    pressMod("Flick Jump [A]");
    sim::in = {}; frames(3);

    sim::head = {{0, 2, 0}, yaw(0.5f)};
    searchSpot = {sim::head.pos, 0.5f};
    touch(menu::kSearch);
    sim::in = {}; frames(30);
    key('H', true); key('A', true); key('L', true); key('O', true);
    Pose at = menu::floatingMenu(searchSpot);
    sim::right = {(at * Pose{menu::box(1).pos + Vec3{0.08f, 0, 0}, {}}).pos - menu::kFingertip, {}};
    frames(3); sim::in.a = true; frames(2);
    sim::right.pos = (at * Pose{menu::box(1).pos, {}}).pos - menu::kFingertip; frames(2);
    sim::right = {{5, 5, 5}, {}}; sim::in = {}; frames(30);
    CHECK(aboutText().find("golden ring") != std::string::npos && !named("Halo").enabled);
    key(menu::kErase, true); frames(3);
    CHECK(aboutText().empty() && floatingRow(1) == "Half Volume");
    key(menu::kClose, true);
    sim::in = {}; frames(5);
    CHECK(!menuOpen);
    sim::left = leftBefore, sim::right = rightBefore, sim::head = headBefore;
    clean();
}

static void aim(float x, float y) {
    constexpr float k = 0.70710678f;
    Quat rot = sim::panel.pose.rot;
    Vec3 at{(x / imgui_menu::kWidth - 0.5f) * sim::panel.scale, (imgui_menu::kHeight / 2.0f - y) / imgui_menu::kWidth * sim::panel.scale, -0.4f};
    sim::right = {sim::panel.pose.pos + rotate(rot, at), rot * inverse(Quat{k, 0, 0, k})};
}
static void click(float x, float y) {
    aim(x, y);
    sim::in.rightTrigger = 0; frames(8);
    sim::in.rightTrigger = 1; frames(8);
    sim::in.rightTrigger = 0; frames(8);
}
static void clickTab(int i) { click(140, 76 + std::min(42.0f, std::floor(768.0f / static_cast<float>(categories().size() + (menuSettings.hideSearch ? 1 : 2)))) * (static_cast<float>(i) + 0.45f)); }
static void clickRow(int i, float top = 102) { click(600, top + 30 + 68 * static_cast<float>(i)); }
static void clickKey(char id) {
    for (auto k : menu::kKeys) if (k.id == id) click(735 - k.y * 2225, 575 + (2 * menu::kKeyStep - k.z) / menu::kKeyStep * 58);
}
static void tapY() { sim::in.y = true; frames(3); sim::in.y = false; frames(3); }
static void dumpWindow(char const* name) {
    frames(40);
    std::ofstream f(name, std::ios::binary);
    auto put = [&f](auto const& v) {
        auto n = static_cast<uint32_t>(v.size());
        f.write(reinterpret_cast<char const*>(&n), 4);
        f.write(reinterpret_cast<char const*>(v.data()), static_cast<std::streamsize>(n * sizeof v[0]));
    };
    put(sim::panel.mesh.at), put(sim::panel.mesh.uv), put(sim::panel.mesh.color), put(sim::panel.mesh.triangles);
}
static void testWindow() {
    clean();
    menuSettings = {};
    Pose leftBefore = sim::left, rightBefore = sim::right, headBefore = sim::head;
    sim::lobby = {true, true, "forest;DEFAULT;Infection;;"};
    sim::in = {};
    frames(5);
    CHECK(!sim::panel.visible);
    pressMod("ImGui Menu");
    frames(5);
    CHECK(sim::panel.visible && menuOpen);
    Vec3 to = sim::panel.pose.pos - sim::head.pos;
    CHECK(length(to) > 0.7f && length(to) < 1 && dot(normalized(to), forward(sim::panel.pose.rot)) > 0.95f);
    tapY(); CHECK(!sim::panel.visible && !menuOpen);
    tapY(); CHECK(sim::panel.visible);
    size_t objects = live.size();

    clickTab(1);
    int clicks = sim::clicks;
    clickRow(0);
    CHECK(named("Fly [A]").enabled && named("Fly [A]").running && sim::clicks == clicks + 1);
    CHECK(live.size() <= objects + 3);
    dumpWindow("window-mods.mesh");
    clickTab(0);
    dumpWindow("window-enabled.mesh");
    clickRow(0);
    CHECK(!named("Fly [A]").enabled);
    CHECK(sim::panel.mesh.at.size() <= 65535);
    for (int i : sim::panel.mesh.triangles) if (i < 0 || static_cast<size_t>(i) >= sim::panel.mesh.at.size()) { CHECK(!"triangle in range"); break; }
    for (auto& v : sim::panel.mesh.at) if (std::fabs(v.x) > 0.501f || std::fabs(v.y) > 0.36f) { CHECK(!"inside the window"); break; }

    for (int i = 0; i < static_cast<int>(categories().size()) + 2; i++) {
        clickTab(i);
        aim(600, 400);
        sim::in.rightStick = {0, -1}; frames(200); sim::in.rightStick = {};
        for (auto& v : sim::panel.mesh.at) if (std::fabs(v.x) > 0.501f || std::fabs(v.y) > 0.36f) { CHECK(!"inside the window"); break; }
    }

    clickTab(1);
    dumpWindow("window-mods-hint.mesh");
    auto askRow = [](int i, float top = 102) { sim::in.a = true; frames(2); clickRow(i, top); sim::in.a = false; frames(5); };
    pressMod("Fly [A]");
    Vec3 stood = sim::pos;
    askRow(1);
    CHECK(!named("Trigger Fly [RT]").enabled && length(sim::pos - stood) == 0);
    dumpWindow("window-about.mesh");
    pressMod("Fly [A]");
    clickRow(1); clickRow(8);
    CHECK(!named("Fly [A]").enabled && !anyOn());
    int trigger = -1;
    for (int y = 330; y < 840 && trigger < 0; y += 20) {
        click(600, static_cast<float>(y));
        if (named("Trigger Fly [RT]").enabled) trigger = y;
    }
    CHECK(trigger > 0);
    click(600, static_cast<float>(trigger));
    CHECK(!named("Trigger Fly [RT]").enabled);
    click(350, 126);
    clickRow(1);
    CHECK(named("Trigger Fly [RT]").enabled);
    clickRow(1);
    aim(600, 400);
    sim::in.rightStick = {0, -1}; frames(200); sim::in.rightStick = {};
    auto listed = [] { frames(40); return sim::panel.mesh.at; };
    aim(600, 97); auto lower = listed();
    askRow(5);
    CHECK(!anyOn());
    click(350, 126);
    aim(600, 97); auto again = listed();
    size_t moved = 0;
    for (size_t i = 0; i < lower.size() && i < again.size(); i++) moved += length(lower[i] - again[i]) > 1e-4f;
    CHECK(lower.size() == again.size() && moved < lower.size() / 50);
    clickTab(2); clickRow(0); CHECK(anyOn()); clickRow(0); CHECK(!anyOn());
    aim(600, 132); sim::in.a = true; frames(5); sim::in.rightTrigger = 1; frames(6); sim::in.a = false; frames(6); sim::in.rightTrigger = 0; frames(8);
    CHECK(!anyOn());
    clickTab(2);
    clickRow(0); CHECK(anyOn()); clickRow(0);

    pressMod("Platforms [Grips]");
    objects = live.size();
    clickTab(1);
    CHECK(live.size() <= objects + 1);

    aim(1000, 840);
    frames(3);
    Vec3 was = sim::panel.pose.pos;
    sim::in.rightGrab = true; frames(3);
    CHECK(live.size() <= objects + 1);
    sim::right.pos.x += 0.3f; frames(3);
    CHECK(std::fabs((sim::panel.pose.pos - was).x - 0.3f) < 0.01f);
    sim::in.rightGrab = false; frames(3);
    sim::right.pos.x -= 0.3f; frames(3);
    CHECK(std::fabs((sim::panel.pose.pos - was).x - 0.3f) < 0.01f);
    pressMod("Platforms [Grips]");
    sim::pos = sim::pos + Vec3{0, 0, 2}, sim::head.pos.z += 2, sim::left.pos.z += 2, sim::right.pos.z += 2;
    Vec3 there = sim::panel.pose.pos;
    frames(3);
    CHECK(length(sim::panel.pose.pos - there - Vec3{0, 0, 2}) < 0.01f);
    sim::head.pos.x += 5; frames(3);
    CHECK(length(sim::panel.pose.pos - sim::head.pos) < 1);
    sim::head.pos.x -= 5; frames(3);

    clickTab(static_cast<int>(std::find_if(categories().begin(), categories().end(), [](auto& c) { return c.name == "Bot"; }) - categories().begin()) + 1);
    dumpWindow("window-bot.mesh");
    clickRow(1);
    for (char c : {'H', 'A', 'L', 'O'}) clickKey(c);
    clickKey(menu::kEnter);
    CHECK(bot::code().empty());
    clickKey(menu::kClear);
    for (char c : {'Q', 'R', 'S', 'T', '2', '3', '4', '5'}) clickKey(c);
    dumpWindow("window-code.mesh");
    clickKey(menu::kEnter);
    CHECK(bot::code() == "QRST" && !anyOn());
    bot::setCode("");

    int search = static_cast<int>(categories().size()) + 1;
    clickTab(search);
    for (char c : {'H', 'A', 'L', 'O'}) clickKey(c);
    dumpWindow("window-search.mesh");
    sim::heard.clear();
    clickKey(menu::kEnter);
    CHECK(named("Halo").enabled && sim::heard.size() == 1);
    clickRow(0, 166);
    CHECK(!named("Halo").enabled);
    clickKey(menu::kErase); clickKey(menu::kClear); clickKey(menu::kClose);

    sim::lobby = {true, false, "forest;DEFAULT;Infection;;"};
    frames(3);
    clickTab(1);
    clickRow(0);
    CHECK(!named("Fly [A]").enabled && !anyOn());
    dumpWindow("window-locked.mesh");
    sim::in.a = true; frames(2); clickRow(3); sim::in.a = false;
    dumpWindow("window-about-locked.mesh");
    click(350, 126);
    int leaves = sim::leaves;
    click(1080, 53);
    CHECK(sim::leaves == leaves + 1);
    int settings = 0, row = -1;
    for (size_t c = 0; c < categories().size(); c++)
        if (categories()[c].name == "Menu Settings")
            for (size_t m = 0; m < categories()[c].mods.size(); m++)
                if (categories()[c].mods[m].name == "ImGui Menu") settings = static_cast<int>(c) + 1, row = static_cast<int>(m);
    clickTab(settings);
    dumpWindow("window-settings.mesh");
    clickRow(row);
    CHECK(!menuSettings.imgui && !sim::panel.visible && !menuOpen);
    sim::lobby = {true, true, "forest;DEFAULT;Infection;;"};
    sim::in.y = true; frames(16);
    CHECK(rowText(1) == "Fly" || rowText(1) == categories()[0].name);
    sim::in = {}; frames(3);

    sim::missing = {game::Need::Panel};
    menuSettings.imgui = true;
    sim::in.y = true; frames(16);
    CHECK(rowText(1) == categories()[0].name && !sim::panel.visible);
    sim::in = {}; frames(3);
    sim::missing.clear();
    menuSettings.imgui = false; frames(3);
    sim::in.y = true; frames(3); 
    menuSettings.imgui = true; frames(3);
    CHECK(sim::panel.visible);
    sim::in = {}; frames(3);
    sim::panel.made = sim::panel.works = false;
    frames(3);
    CHECK(!menuOpen);
    sim::in.y = true; frames(16);
    CHECK(rowText(1) == categories()[0].name);
    sim::in = {}; frames(3);
    menuSettings = {};
    named("ImGui Menu").enabled = false;
    sim::left = leftBefore, sim::right = rightBefore, sim::head = headBefore;
    frames(3);
    clean();
}

static void testWatchMenu() {
    clean();
    menuSettings = {};
    Pose leftBefore = sim::left, rightBefore = sim::right, headBefore = sim::head, boneBefore = sim::bones[3];
    sim::lobby = {true, true, "forest;DEFAULT;Infection;;"};
    sim::in = {};
    sim::right = {{5, 5, 5}, {}};
    frames(3);
    auto away = [] { sim::right = {{5, 5, 5}, {}}; frames(3); };
    auto tap = [&] {
        away();
        sim::right = {(sim::bones[3] * Pose{{0.0892f, 0.004f, 0}, {}}).pos - menu::kFingertip, {}};
        frames(4);
        away();
        frames(40);
    };
    auto finger = [](float x, float y, float deep) {
        Vec3 at{(x / imgui_menu::kWidth - 0.5f) * sim::panel.scale, (imgui_menu::kHeight / 2.0f - y) / imgui_menu::kWidth * sim::panel.scale, deep};
        sim::right = {sim::panel.pose.pos + rotate(sim::panel.pose.rot, at) - menu::kFingertip, {}};
    };
    auto pokeScreen = [&](float x, float y) {
        finger(x, y, -0.04f); frames(6);
        finger(x, y, 0.02f); frames(6);
        finger(x, y, -0.04f); frames(6);
        away();
    };
    CHECK(!sim::panel.made);
    auto tabAt = [&](int i) { pokeScreen(i < 12 ? 100.0f : 1100.0f, 114 + 58 * static_cast<float>(i % 12)); };
    int const every = static_cast<int>(categories().size()) + 2;
    pressMod("Watch Menu");
    frames(40);
    CHECK(!sim::panel.visible && !menuOpen && modelOn(game::Bone::LeftHand, 1000));
    tap();
    CHECK(sim::panel.visible && menuOpen);
    Vec3 to = sim::panel.pose.pos - sim::head.pos;
    CHECK(length(to) > 0.5f && length(to) < 0.7f);
    int clicks = sim::clicks;
    tap(); CHECK(!sim::panel.visible && !menuOpen && sim::clicks == clicks + 1 && modelOn(game::Bone::LeftHand, 1000));
    tap(); CHECK(sim::panel.visible && menuOpen);
    for (size_t i = 0; i < 4; i++) CHECK(sim::panel.mesh.color[i].a < 0.5f);
    dumpWindow("watch-all.mesh");
    CHECK(sim::panel.mesh.at.size() <= 65535);

    pokeScreen(400, 150);
    CHECK(named("Fly [A]").enabled);
    dumpWindow("watch-on.mesh");
    {
        auto shares = [](char const* name, int page, int pressed) {
            Visuals v; MenuNote m;
            frames(40);
            auto code = codeOf(name);
            return readNote(sim::note, v, m) && v.has(Visuals::Watch) && m.where == MenuNote::Window && m.page == page && m.pressed == pressed && m.rows[static_cast<size_t>(pressed)].code == code;
        };
        CHECK(shares("Fly [A]", 0, 0));
        std::vector<std::string> names;
        for (auto& c : categories()) for (auto& mod : c.mods) names.push_back(mod.name);
        pokeScreen(400, 150 + 79 * 5);
        CHECK(shares(names[10].c_str(), 1, 2));
        pokeScreen(400, 150 + 79 * 5);
        if (!named("Fly [A]").enabled) pokeScreen(400, 150);
        frames(20);
    }
    pokeScreen(400, 150);
    CHECK(!named("Fly [A]").enabled);
    finger(800, 150, -0.05f); frames(6);
    CHECK(!anyOn());
    finger(800, 150, 0.01f); frames(3);
    CHECK(named("Trigger Fly [RT]").enabled);
    frames(60);
    CHECK(named("Trigger Fly [RT]").enabled);
    finger(800, 150, -0.008f); frames(4); finger(800, 150, 0.01f); frames(4);
    CHECK(named("Trigger Fly [RT]").enabled);
    finger(800, 150, -0.05f); frames(6); away();
    pokeScreen(800, 150);
    CHECK(!anyOn());
    click(400, 150); click(800, 150);
    CHECK(!anyOn());
    away();
    finger(400, 150, 0.02f); frames(12); away();
    CHECK(!anyOn());

    auto inside = [] { for (auto& v : sim::panel.mesh.at) if (std::fabs(v.x) > 0.501f || std::fabs(v.y) > 0.36f) return false; return true; };
    pokeScreen(880, 800);
    pokeScreen(400, 150);
    CHECK(!named("Fly [A]").enabled && anyOn());
    pokeScreen(400, 150);
    CHECK(!anyOn());
    pokeScreen(300, 800);
    pokeScreen(400, 150); CHECK(named("Fly [A]").enabled); pokeScreen(400, 150);
    pokeScreen(300, 800);
    dumpWindow("watch-end.mesh");
    CHECK(inside());
    for (int i = 0; i <= every; i++) {
        tabAt(i);
        CHECK(inside());
        if (i == every - 1) dumpWindow("watch-search.mesh");
        if (categories()[3].name == "Gravity" && i == 4) dumpWindow("watch-category.mesh");
    }
    tabAt(every - 1);
    for (char c : {'H', 'A', 'L', 'O'})
        for (auto k : menu::kKeys) if (k.id == c) pokeScreen(600 - k.y * 1930, 512 + (2 * menu::kKeyStep - k.z) / menu::kKeyStep * 58);
    dumpWindow("watch-found.mesh");
    pokeScreen(400, 210);
    CHECK(named("Halo").enabled);
    pokeScreen(400, 210);
    CHECK(!named("Halo").enabled);
    tabAt(every);
    sim::in.a = true; finger(400, 150, -0.05f); frames(6); finger(400, 150, 0.02f); frames(6); finger(400, 150, -0.05f); frames(6); away(); sim::in.a = false; frames(5);
    CHECK(!named("Fly [A]").enabled);
    dumpWindow("watch-about.mesh");
    pokeScreen(600, 800);
    pokeScreen(400, 150); CHECK(named("Fly [A]").enabled); pokeScreen(400, 150);
    auto colorNow = [] { frames(4); return sim::panel.mesh.color[0]; };
    for (int i = 0; i < static_cast<int>(menu::kThemes.size()); i++) {
        menuSettings.theme = i;
        Color c = colorNow();
        auto const& p = menu::kThemes[static_cast<size_t>(i)];
        CHECK(c.b <= std::max(p.panelA.b, p.panelB.b) + 0.02f && c.r <= std::max(p.panelA.r, p.panelB.r) + 0.02f && c.a < 0.5f);
        if (i == 1 || i == 9) dumpWindow(i == 1 ? "watch-orange.mesh" : "watch-jarvis.mesh");
    }
    menuSettings.theme = 0;

    tap(); CHECK(!menuOpen);
    Vec3 step{0.4f, 0.2f, 0.1f};
    sim::left.pos = sim::left.pos + step, sim::bones[3].pos = sim::bones[3].pos + step;
    tap(); CHECK(menuOpen);
    tap(); CHECK(!menuOpen);
    tapY(); CHECK(menuOpen);
    tapY(); CHECK(!menuOpen);

    pressMod("Info Watch"); frames(3); CHECK(modelOn(game::Bone::LeftHand, 1000));
    pressMod("Info Watch"); frames(3); CHECK(modelOn(game::Bone::LeftHand, 1000));

    sim::lobby = {true, false, "forest;DEFAULT;Infection;;"};
    frames(5);
    tap(); CHECK(menuOpen);
    pokeScreen(400, 150);
    CHECK(!named("Fly [A]").enabled && !anyOn());
    dumpWindow("watch-locked.mesh");
    sim::lobby = {true, true, "forest;DEFAULT;Infection;;"};
    frames(5);
    tap();

    pressMod("ImGui Menu"); frames(5);
    CHECK(menuSettings.imgui && !menuSettings.watch && sim::panel.visible && !modelOn(game::Bone::LeftHand, 1000));
    pressMod("Watch Menu"); frames(5);
    CHECK(!sim::panel.visible && !menuSettings.imgui && menuSettings.watch && modelOn(game::Bone::LeftHand, 1000));
    pressMod("Watch Menu"); frames(5);
    CHECK(!sim::panel.visible && !menuOpen && !modelOn(game::Bone::LeftHand, 1000));
    CHECK(std::none_of(live.begin(), live.end(), [](auto* o) { return o->visible; }));

    sim::missing = {game::Need::Body};
    pressMod("Watch Menu");
    sim::left = leftBefore, sim::in.y = true; frames(16);
    CHECK(rowText(1) == categories()[0].name && !sim::panel.visible);
    sim::in = {}; frames(3);
    pressMod("Watch Menu");
    sim::missing.clear();

    menuSettings = {};
    sim::left = leftBefore, sim::right = rightBefore, sim::head = headBefore, sim::bones[3] = boneBefore;
    frames(3);
    clean();
}

#ifdef HV_STEAM
static void mouse(float x, float y) {
    auto& d = steam::desktop;
    d.mouseOn = 1, d.mouseX = x, d.mouseY = y;
    frames(3); d.mouseDown = 1; frames(3); d.mouseDown = 0; frames(3);
}
static void typeKeys(char const* text) { for (; *text; text++) { steam::desktop.typed = *text; frames(1); steam::desktop.typed = 0; frames(1); } }
static void testDesktop() {
    auto& d = steam::desktop;
    clean();
    sim::lobby = {false, {}, {}};
    d = {};
    d.flat = 1;
    auto tab = [](int i) { mouse(140, 76 + std::min(42.0f, std::floor(768.0f / static_cast<float>(categories().size() + (menuSettings.hideSearch ? 1 : 2)))) * (static_cast<float>(i) + 0.45f)); };
    auto row = [](int i) { mouse(600, 102 + 30 + 68 * static_cast<float>(i)); };
    frames(5);
    CHECK(!screenMenu() && live.empty());
    d.toggle = 1; frames(2);
    CHECK(screenMenu() && screenMenu()->triangles.size() > 300 && menuOpen && live.empty() && !sim::panel.visible);
    CHECK(screenMenu()->uv.size() == screenMenu()->at.size() && screenMenu()->color.size() == screenMenu()->at.size());
    tab(1); row(0);
    CHECK(named("Fly [A]").enabled);
    d.keys = steam::kRightTrigger | steam::kRightGrab; frames(2);
    CHECK(game::input()->rightTrigger == 0 && !game::input()->rightGrab);
    d.mouseOn = 0; frames(2);
    CHECK(game::input()->rightTrigger == 1 && game::input()->rightGrab);
    d.keys = 0; frames(2);
    sim::vel = {}; Vec3 from = sim::pos;
    d.keys = steam::kA; frames(10);
    CHECK(length(sim::pos - from) > 0.1f || length(sim::vel) > 1);
    d.keys = 0; frames(2);
    tab(static_cast<int>(categories().size()) + 1);
    CHECK(steam::typing);
    d.keys = steam::kA | steam::kLeftTrigger; d.moveY = 1;
    frames(2);
    CHECK(!game::input()->a && game::input()->leftTrigger == 0 && game::input()->leftStick.y == 0);
    d.keys = 0, d.moveY = 0;
    d.toggle = 1; frames(2); CHECK(screenMenu() && steam::typing);
    d.toggle = 2; frames(2); CHECK(!screenMenu() && !steam::typing);
    d.toggle = 1; frames(2); CHECK(screenMenu() && steam::typing);
    typeKeys("KEYBOARD FL\b"); typeKeys("\n");
    CHECK(named("Keyboard Fly [W A S D]").enabled);
    tab(0);
    CHECK(!steam::typing && named("Fly [A]").enabled);
    d.toggle = 1; frames(2);
    CHECK(!screenMenu() && !menuOpen && !steam::typing && !steam::overMenu);
    sim::head = {{0, 2, 0}, {}};
    d.moveY = 1; frames(2); CHECK(sim::vel.z > 1 && std::fabs(sim::vel.y) < 0.01f); float slow = sim::vel.z;
    d.keys = steam::kFast; frames(2); CHECK(std::fabs(sim::vel.z - slow * 2) < 0.1f);
    d.moveY = 0; d.keys = steam::kUpKey; frames(2); CHECK(sim::vel.y > 1);
    d.keys = 0; frames(2); CHECK(length(sim::vel) < 0.01f);
    sim::lobby = {true, false, "forest;DEFAULT;Infection;;"};
    frames(3); sim::changes = 0; sim::vel = {1, 2, 3};
    d.keys = steam::kA | steam::kRightGrab | steam::kRightTrigger | steam::kUpKey; d.moveY = 1; d.turn = 5; frames(20);
    CHECK(sim::changes == 0 && sim::vel.x == 1);
    d.keys = 0, d.moveY = 0;
    d.toggle = 1; frames(2); tab(1); bool was = named("Hand Fly [RG]").enabled;
    for (int i = 0; i < 6; i++) row(i);
    CHECK(sim::changes == 0 && named("Hand Fly [RG]").enabled == was);
    d.turn = 0; d.toggle = 1; frames(2);
    sim::lobby = {false, {}, {}}; frames(3);
    d.turn = 5; sim::changes = 0; frames(3); CHECK(sim::changes > 0); d.turn = 0;
    sim::wallAt = -1;
    d.eye = {0, 3, -3}, d.look = normalized(Vec3{0.3f, -0.2f, 1});
    Pose hand{{0.3f, 1.7f, 0.4f}, {}}; steam::aim(hand);
    Vec3 target = d.eye + d.look * 10;
    CHECK(length(normalized(target - hand.pos) - pointing(hand)) < 0.01f);
    d.flat = 0; Pose same{{1, 1, 1}, {}}; steam::aim(same); CHECK(same.rot.w == 1);
    clean();
    sim::lobby = {false, {}, {}};
    d.flat = 1; d.toggle = 1; frames(2);
    tab(static_cast<int>(categories().size()) + 1);
    typeKeys("TYPE BOT CODE\n"); frames(2);
    CHECK(live.empty() && screenMenu() && steam::typing && bot::code().empty());
    typeKeys("AB23\n"); frames(2);
    CHECK(bot::code() == "AB23" && live.empty());
    bot::setCode("");
    d = {}; d.toggle = 2; frames(3);
    clean();
    CHECK(!screenMenu());
    d = {};
}
#endif

#ifdef HV_STEAM
static void testOwnSounds() {
    namespace fs = std::filesystem;
    fs::remove_all("hv-sounds-test");
    fs::create_directories("hv-sounds-test/HyperViper Sounds");
    std::ofstream("hv-sounds-test/HyperViper Sounds/Bonk.mp3") << "x";
    std::ofstream("hv-sounds-test/HyperViper Sounds/Alpha.MP3") << "x";
    std::ofstream("hv-sounds-test/HyperViper Sounds/skip.txt") << "x";
    setSaveFolder("hv-sounds-test");
    auto find = [](char const* name) -> Mod* {
        for (auto& c : categories())
            for (auto& m : c.mods) if (m.name == name) return &m;
        return nullptr;
    };
    auto click = [](char const* name) {
        for (auto& c : categories())
            for (auto& m : c.mods) if (m.name == name) { Frame f{sim::in, sim::in, sim::head, sim::left, sim::right, sim::vel, sim::pos, 0.014f, now}; press(m, f); }
    };
    clean();
    sim::lobby = {false, {}, {}};
    frames(2);
    CHECK(find("Own Sound 1") && find("Own Sound 1")->label() == "Own Sound 1: no file");
    click("Reload Own Sounds");
    CHECK(find("Own Sound 1")->label() == "Own Sound 1: Alpha");
    CHECK(find("Own Sound 2")->label() == "Own Sound 2: Bonk");
    CHECK(find("Own Sound 3")->label() == "Own Sound 3: no file");
    click("Own Sound 2");
    frames(2);
    CHECK(sim::broadcasting);
    CHECK(sim::fetchUrl.rfind("file:///", 0) == 0 && sim::fetchUrl.find("Bonk.mp3") != std::string::npos);
    click("Stop Soundboard");
    CHECK(!sim::broadcasting);
    fs::remove_all("hv-sounds-test");
    setSaveFolder("");
}
#endif
static void testLateStart() {
    clean();
    std::remove("late.txt"); std::remove("late.txt.starting");
    loadMods("late.txt");
    pressMod("Rain"); pressMod("Fullbright"); pressMod("Low Detail Models"); pressMod("Speed Boost");
    restart();
    loadMods("late.txt");
    sim::loaded = false;
    sim::lobby = {false, {}, {}};
    int changes = sim::changes;
    frames(20);
    CHECK(!anyOn() && sim::changes == changes);
    sim::loaded = true;
    frames(3);
    CHECK(sim::weather && sim::bright && sim::quality[0] == 0.4f && sim::used[0] > 6.5f);
    clean();
    CHECK(restored());
    loadMods("");
    std::remove("late.txt"); std::remove("late.txt.starting");
}

static void testMissing() {
    sim::missing = {game::Need::Move};
    touch(1);
    touch(0);
    CHECK(!anyOn());
    CHECK(rowText(0).find("not in this version") != std::string::npos);
    touch(menu::kBack);
    sim::missing.clear();
    int leaves = sim::leaves;
    touch(menu::kLeave);
    CHECK(sim::leaves == leaves + 1);
}

static void testLegs() {
    auto at = [](Vec3 p) { return Pose{p, {}}; };
    Legs legs;
    float const dt = 1 / 72.0f;
    float step = 0;
    auto floor = [&](Vec3 p, float deepest) -> std::optional<float> {
        float h = p.z > 6 ? step : 0;
        return p.y >= h && p.y - h <= deepest ? std::optional(h) : std::nullopt;
    };
    auto fingers = [](Pose foot, int i) {
        (void)i;
        return foot.pos.y + std::min(0.0f, rotate(foot.rot, {0, 0.2f, 0}).y) - 0.035f;
    };
    auto check = [&](BotPose const& p, Vec3 neck, Quat face, char const* what) {
        for (int i : {0, 1}) {
            Pose foot = i ? p.right : p.left;
            Vec3 hip = neck + rotate(face, {i ? -0.13f : 0.13f, Legs::kShoulder - Legs::kHip, 0});
            if (length(foot.pos - hip) > Legs::kReach + 0.004f) { std::printf("%s: a leg comes loose\n", what); CHECK(false); };
            CHECK(std::fabs(dot(foot.rot, foot.rot) - 1) < 0.01f);
        }
        CHECK(length(p.body.pos - neck - rotate(face, {0, -Legs::kHip, 0.01f})) < 1e-3f);
    };
    CHECK(length(rotate(Legs::kLeftFoot, {1, 0, 0}) - Vec3{0, 1, 0}) < 1e-4f && length(rotate(Legs::kRightFoot, {1, 0, 0}) - Vec3{0, -1, 0}) < 1e-4f);
    for (Quat q : {Legs::kLeftFoot, Legs::kRightFoot}) CHECK(length(rotate(q, {0, 1, 0}) - Vec3{0, 0, 1}) < 1e-4f);

    Vec3 neck{0, Legs::kHeight, 0};
    auto p = legs.update(at(neck), {}, dt, floor);
    for (int i = 0; i < 100; i++) p = legs.update(at(neck), {}, dt, floor);
    check(p, neck, {}, "standing");
    CHECK(p.left.pos.x > 0.1f && p.right.pos.x < -0.1f);
    CHECK(std::fabs(fingers(p.left, 0)) < 0.03f && std::fabs(fingers(p.right, 1)) < 0.03f);
    {
        Vec3 hip = neck + Vec3{0.13f, Legs::kShoulder - Legs::kHip, 0};
        CHECK(length(p.left.pos - hip) > 0.97f * Legs::kReach);
    }
    for (float speed : {0.5f, 1.5f, 3.0f}) {
        legs.reset();
        neck = {0, Legs::kHeight, 0};
        float v = 0;
        float slid = 0, most = 0;
        int both = 0, steps = 0;
        BotPose old = legs.update(at(neck), {}, dt, floor);
        bool wasUp = false;
        for (int i = 0; i < 280; i++) {
            v += (speed - v) * 6 * dt;
            neck.y = legs.height(v), neck.z += v * dt;
            if (neck.z >= 5) break;
            p = legs.update(at(neck), {}, dt, floor);
            check(p, neck, {}, "walking");
            bool up[2];
            for (int k : {0, 1}) {
                Vec3 a = k ? p.right.pos : p.left.pos, b = k ? old.right.pos : old.left.pos;
                up[k] = a.y > Legs::kWrist + 0.012f;
                if (std::max(a.y, b.y) <= Legs::kWrist + 0.002f) slid = std::max(slid, length(Vec3{a.x - b.x, 0, a.z - b.z}));
                most = std::max(most, a.y);
            }
            both += up[0] && up[1];
            steps += up[0] && !wasUp;
            wasUp = up[0];
            old = p;
        }
        std::printf("legs at %.1f m/s: slide %.1f mm, highest %.2f m, both up %d frames, %d steps\n", speed, slid * 1000, most, both, steps);
        CHECK(both == 0 && steps >= 2 && slid < 0.005f);
    }
    legs.reset(); neck = {0, Legs::kHeight, 0};
    for (int i = 0; i < 200; i++) p = legs.update({neck, yaw(std::min(1.5f, i * 0.02f))}, {}, dt, floor);
    check(p, neck, yaw(1.5f), "turning");
    CHECK(angleBetween(p.left.rot, yaw(1.5f) * euler(45, 0, 0) * Legs::kLeftFoot) < 26);
    for (int i = 0; i < 40; i++) p = legs.update(at({0, Legs::kHeight + 1, 0}), {}, dt, floor);
    CHECK(p.left.pos.y > 0.9f && p.right.pos.y > 0.9f);
    for (int i = 0; i < 40; i++) p = legs.update(at({0, Legs::kHeight, 0}), {}, dt, floor);
    CHECK(std::fabs(p.left.pos.y - Legs::kWrist) < 0.02f);
    for (int i = 0; i < 40; i++) p = legs.update(at({0, Legs::kHeight + 1, i * dt * 2}), {}, dt, floor);
    for (Pose const& foot : {p.left, p.right}) CHECK(std::fabs(foot.pos.z - 39 * dt * 2) < 0.1f);
    legs.reset();
    legs.update(at({0, Legs::kHeight, 0}), {}, dt, floor);
    for (int i = 0; i < 40; i++) check(legs.update(at({1, Legs::kHeight, 0}), {}, dt, floor), {1, Legs::kHeight, 0}, {}, "pushed");
    legs.reset();
    for (int i = 0; i < 60; i++) p = legs.update(at({0, Legs::kHeight, i * dt * 3}), {}, dt, floor);
    auto a = legs.ahead(p, 0.05f);
    CHECK(std::fabs(a.body.pos.z - p.body.pos.z - 0.15f) < 0.02f && length(legs.ahead(p, 100).body.pos - p.body.pos) < 0.61f);
    CHECK(length(a.left.pos - p.left.pos) < 1e-5f || length(a.right.pos - p.right.pos) < 1e-5f);
    p = legs.update(at({50, Legs::kHeight, 0}), {}, dt, floor);
    check(p, {50, Legs::kHeight, 0}, {}, "teleport");

    legs.reset();
    neck = {0, Legs::kHeight, 0};
    auto stand = legs.update(at(neck), {}, dt, floor);
    auto hipsOf = [](BotPose const& b) { return twistOf(b.body.rot * Quat{0, 0, -1, 0} * euler(6, 0, 0)); };
    float part = 0;
    for (float want : {0.3f, 0.7f}) {
        for (int i = 0; i < 100; i++) p = legs.update(at(neck), yaw(want), dt, floor);
        CHECK(length(p.left.pos - stand.left.pos) < 1e-3f && length(p.right.pos - stand.right.pos) < 1e-3f && angleBetween(p.left.rot, stand.left.rot) < 0.1f);
        CHECK(hipsOf(p) > want * 0.25f && hipsOf(p) < want * 0.65f && hipsOf(p) / want > part);
        part = hipsOf(p) / want;
    }
    for (int i = 0; i < 200; i++) p = legs.update(at(neck), yaw(1.3f), dt, floor);
    CHECK(angleBetween(p.left.rot, yaw(1.3f) * euler(45, 0, 0) * Legs::kLeftFoot) < 26 && std::fabs(hipsOf(p) - 1.3f) < 0.05f);
    for (Quat bend : {euler(40, 0, 0), euler(-25, 0, 0), euler(0, 0, 30), euler(30, 25, -15)}) {
        legs.reset();
        legs.update(at(neck), {}, dt, floor);
        for (int i = 0; i < 150; i++) {
            Quat now_ = mix({}, bend, std::min(1.0f, i / 60.0f));
            Vec3 top = rotate(now_, {0, Legs::kHip, 0});
            top.y = legs.height(0);
            Vec3 hips = top - rotate(now_, {0, Legs::kHip, 0});
            p = legs.update(at(top), now_, dt, floor);
            CHECK(std::fabs(legs.height(0) - top.y) < 0.02f && length(p.body.pos - hips) < 0.03f);
            CHECK(length(p.left.pos - stand.left.pos) < 0.03f && length(p.right.pos - stand.right.pos) < 0.03f);
        }
        CHECK(angleBetween(p.body.rot, stand.body.rot) > 10);
    }
    for (Quat odd : {euler(120, 0, 0), euler(0, 0, 180), euler(179, 90, 0)}) {
        for (int i = 0; i < 20; i++) p = legs.update(at(neck), odd, dt, floor);
        for (Pose const& b : {p.body, p.left, p.right}) CHECK(std::isfinite(b.pos.x + b.pos.y + b.pos.z) && std::fabs(dot(b.rot, b.rot) - 1) < 0.01f && length(b.pos - neck) < 1.6f);
    }
}
static void testBot() {
    using namespace botlink;
    auto hex = [](Key const& k) { std::string s; char b[3]; for (auto v : k) std::snprintf(b, 3, "%02x", v), s += b; return s; };
    auto bytes = [](char const* s) { return reinterpret_cast<uint8_t const*>(s); };
    CHECK(hex(sha256(bytes("abc"), 3)) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(hex(sha256(bytes("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"), 56)) == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    CHECK(isCode("AB23") && !isCode("AB2") && !isCode("AB20") && !isCode("ab23") && !isCode("ABCD2345") && !isCode(""));

    clean();
    menuSettings = {};
    std::remove("save.txt"); std::remove("save.txt.starting");
    loadMods("save.txt");
    CHECK(named("Bot Status").label() == "Bot Status: Type the code first");
    pressMod("Gorilla Human [LS + A]");
    sim::changes = 0;
    frames(30);
    CHECK(sim::changes == 0);
    pressMod("Stop Bot");
    CHECK(!named("Gorilla Human [LS + A]").enabled);

    int tab = 0, row = 0;
    for (size_t c = 0; c < categories().size(); c++)
        if (categories()[c].name == "Bot") tab = static_cast<int>(c) + 1;
    for (size_t m = 0; m < categories()[size_t(tab) - 1].mods.size(); m++) if (categories()[size_t(tab) - 1].mods[m].name == "Type Bot Code") row = int(m);
    auto open = [&] {
        sim::in = {}; frames(3);
        touch(menu::kBack);
        while (rowText(0).rfind("Enabled", 0) != 0) touch(menu::kNext);
        for (int p = 0; p < tab / menu::kRows; p++) touch(menu::kNext);
        touch(tab % menu::kRows);
        CHECK(rowText(row) == "Type Bot Code");
        dump("menu-bot.tsv");
        touch(row);
        searchSpot = {sim::head.pos, yawOf(sim::head.rot)};
        sim::in = {};
        frames(30);
    };
    open();
    CHECK(floatingRow(0).rfind("Code", 0) == 0 && floatingRow(1) == "4 letters, then Enter");
    type("AB00");
    key(menu::kEnter);
    CHECK(floatingRow(1) == "That code isn't right" && bot::code().empty());
    key(menu::kClear);
    type("AB234");
    CHECK(floatingRow(0).rfind("AB23", 0) == 0 && floatingRow(0).size() == 5);
    dumpSearch("menu-code.tsv");
    key(menu::kEnter);
    CHECK(bot::code() == "AB23" && floatingRow(0).empty());
    CHECK(!anyOn());
    frames(3);
    CHECK(named("Bot Status").label() == "Bot Status: Looking for it");

    FakeBot real("AB23", 7), stranger("AB24", 9);
    auto last = [&] { auto all = real.take(); return all.empty() ? Bytes(140, 99) : all.back().content; };
    stranger.send(kFind, 1); stranger.sendRaw({1, 2, 3}); stranger.sendRaw(Bytes(500, 'H'));
    frames(20);
    CHECK(real.take().empty() && stranger.take().empty());
    real.send(kFind, 1);
    frames(72);
    auto got = real.take();
    CHECK(got.size() > 60 && got.size() < 75);
    for (size_t i = 0; i < got.size(); i++) CHECK(got[i].type == kControl && got[i].session == real.session && got[i].content.size() == 123 && (!i || got[i].number > got[i - 1].number));
    CHECK(named("Bot Status").label() == "Bot Status: Looking for it");
    uint32_t n = 1;
    int32_t player = 4;
    std::string room = "MYROOM7";
    uint32_t echo = 0;
    auto report = [&](uint8_t state) {
        Bytes b{state};
        for (auto v : {static_cast<uint32_t>(player), echo}) for (int i = 0; i < 4; i++) b.push_back(static_cast<uint8_t>(v >> (i * 8)));
        b.insert(b.end(), room.begin(), room.end());
        return b;
    };
    auto answer = [&](uint8_t state) { real.send(kStatus, ++n, report(state)); frames(6); };
    stranger.send(kStatus, 5, report(1));
    frames(3);
    CHECK(named("Bot Status").label() == "Bot Status: Looking for it");
    answer(kReady);
    CHECK(named("Bot Status").label() == "Bot Status: Connected");
    answer(kLocked); CHECK(named("Bot Status").label() == "Bot Status: In a locked lobby");
    answer(kNoRoom); CHECK(named("Bot Status").label() == "Bot Status: Not in a lobby");
    answer(kReady);
    real.send(kStatus, 2, report(kLocked)); frames(6);
    CHECK(named("Bot Status").label() == "Bot Status: Connected");
    { auto now_ = real.session; real.session.fill(3); real.send(kStatus, 99, report(kLocked)); frames(6); real.session = now_; }
    CHECK(named("Bot Status").label() == "Bot Status: Connected");

    char const* moves[]{"Gorilla Human [LS + A]", "Drive Bot [LS + A]", "Follow Me", "Copy Me", "Mirror Me", "Ride Bot [LS + A]", "Bot Dance", "Record Bot Race", "Bot Race"};
    for (int i = 0; i < 9; i++) {
        pressMod(moves[i]);
        answer(kReady);
        int on = 0;
        for (auto* m : moves) on += named(m).running;
        auto c = last();
        CHECK(on == 1 && !c.empty() && c[0] == i + 1);
    }
    pressMod("Stop Bot");
    answer(kReady);
    CHECK(last()[0] == 0);
    sim::in.a = true; sim::in.leftStick = {0.5f, -0.25f};
    answer(kReady);
    { auto c = last(); float x, y; std::memcpy(&x, &c[2], 4); std::memcpy(&y, &c[6], 4); CHECK(c[1] == kJump && x == 0.5f && y == -0.25f); }
    sim::in = {};
    pressMod("Call Bot");
    answer(kReady);
    { auto c = last(); CHECK(c[1] == kCome && std::string(c.begin() + 123, c.end()) == "MYROOM7"); }
    frames(80); answer(kReady);
    CHECK(last()[1] == 0);

    pressMod("Mirror Me");
    sim::tracking = true;
    auto torsoBefore = sim::torso;
    sim::torso = sim::rig.body.rot * euler(20, 35, -10);
    answer(kReady);
    { auto c = last(); Quat q; std::memcpy(&q, &c[22], 16); CHECK(angleBetween(q, sim::torso) < 1); Vec3 l; std::memcpy(&l, &c[66], 12); CHECK(length(l - sim::rig.left.pos) < 1e-4f); }
    sim::tracking = false; sim::torso = torsoBefore;
    answer(kReady);
    { auto c = last(); Quat q; std::memcpy(&q, &c[22], 16); CHECK(angleBetween(q, sim::rig.body.rot) < 0.1f); }
    pressMod("Stop Bot");

    CHECK(!sim::other);
    pressMod("Gorilla Human [LS + A]");
    sim::wallAt = 1; sim::vel = {};
    answer(kReady); frames(300);
    answer(kReady); frames(2);
    CHECK(sim::other && sim::otherActor == 4);
    CHECK(length(sim::other->body.pos - sim::rig.body.pos - Vec3{0, -Legs::kHip, 0}) < 0.011f && rotate(sim::other->body.rot, {0, 1, 0}).y < -0.99f);
    CHECK(length(sim::other->head.pos - sim::other->body.pos) < 1e-4f && rotate(sim::other->head.rot, {0, 1, 0}).y > 0.99f);
    {
        auto c = last();
        Vec3 body, foot;
        std::memcpy(&body, &c[10], 12), std::memcpy(&foot, &c[66], 12);
        CHECK(c[0] == 1 && length(body - sim::other->body.pos) < 0.02f && length(foot - sim::other->left.pos) < 0.02f);
    }
    float eyes = sim::head.pos.y - sim::rig.body.pos.y, stand = Legs::kHeight + std::max(0.0f, eyes);
    sim::wallAt = stand; sim::vel = {0, -3, 0};
    answer(kReady); CHECK(std::fabs(sim::vel.y) < 0.3f);
    sim::wallAt = stand - 0.2f; answer(kReady); CHECK(sim::vel.y > 1.5f);
    sim::wallAt = stand + 0.2f; answer(kReady); CHECK(sim::vel.y < -1.5f);
    sim::wallAt = stand; sim::vel = {}; sim::in.leftStick = {0, 1};
    frames(1);
    { Vec3 d = flat(forward(sim::head.rot)); CHECK(dot(sim::vel, d) < 0.5f); }
    for (int i = 0; i < 12; i++) answer(kReady);
    { Vec3 d = flat(forward(sim::head.rot)); CHECK(std::fabs(dot(sim::vel, d) - 3) < 0.1f); }
    sim::in = {}; for (int i = 0; i < 12; i++) answer(kReady);
    sim::in.a = true; frames(1);
    CHECK(sim::vel.y == 5.5f);
    sim::wallAt = stand + 0.6f; sim::vel.y = -2; answer(kReady);
    CHECK(sim::vel.y == -2);
    sim::wallAt = stand; answer(kReady);
    CHECK(std::fabs(sim::vel.y) < 0.3f);
    room = "OTHER1"; answer(kReady); sim::vel.y = -3; frames(3);
    CHECK(!sim::other && sim::vel.y == -3 && named("Bot Status").label() == "Bot Status: In another lobby");
    CHECK((answer(kReady), last()[0] == 0));
    room = "MYROOM7"; answer(kReady);
    CHECK(sim::other);
    sim::in = {}; frames(120); sim::vel.y = -3; frames(5);
    CHECK(sim::vel.y == -3 && !sim::other && named("Bot Status").label() == "Bot Status: Looking for it");
    sim::wallAt = -1;
    pressMod("Stop Bot");

    frames(72 * 6); real.take();
    CHECK((frames(72), real.take().empty()));
    real.session.fill(8); n = 0;
    real.send(kFind, 1); frames(3); answer(kReady);
    CHECK(named("Bot Status").label() == "Bot Status: Connected");

    pressMod("Follow Me");
    sim::lobby = {true, false, "forest;DEFAULT;Casual;;"};
    frames(3); real.take();
    real.send(kFind, 50); answer(kReady); frames(72);
    CHECK(real.take().empty());
    sim::lobby = {true, true, "x"};
    frames(3); real.send(kFind, 60); frames(6); n = 60; answer(kReady);
    CHECK(last()[0] == 3);

    bot::setCode("");
    loadMods("save.txt");
    CHECK(bot::code() == "AB23");
    pressMod("Forget Bot Code");
    CHECK(bot::code().empty() && !exists("save.txt.starting"));
    std::ifstream saved("save.txt");
    CHECK(std::string(std::istreambuf_iterator<char>(saved), {}).find("AB23") == std::string::npos);
    touch(menu::kBack);
    while (rowText(0).rfind("Enabled", 0) != 0) touch(menu::kNext);
    clean();
}

static sim::Player& someone(int who, Vec3 at) {
    auto& p = sim::players[who];
    p.note = sim::note;
    p.body = {{at + Vec3{0, 1.7f, 0}, {}}, {at + Vec3{-0.3f, 1.4f, 0.4f}, {}}, {at + Vec3{0.3f, 1.4f, 0.4f}, {}}};
    for (size_t i = 0; i < 7; i++) p.bones[i] = {sim::bones[i].pos + at, sim::bones[i].rot};
    return p;
}
static size_t near(Vec3 at, float far = 1.5f) {
    size_t n = 0;
    for (auto* o : live) n += o->visible && length(o->pose.pos - (at + Vec3{0, 1.4f, 0})) < far;
    return n;
}
static bool says(Vec3 at, std::string const& text) {
    for (auto* o : live) if (o->isText && o->visible && o->text == text && length(o->pose.pos - (at + Vec3{0, 1.4f, 0})) < 1.5f) return true;
    return false;
}
static void testAdvantages() {
    clean();
    using T = game::TagState;
    auto& status = modNamed("Tag Status");
    sim::tag = T::Free, sim::tagChanges = 0;
    CHECK(status.label() == "Tag Status: Not tagged");
    click("Tag Self"), click("Tag Self");
    CHECK(sim::tag == T::Tagged && sim::tagChanges == 1 && status.label() == "Tag Status: Tagged");
    click("Untag Self");
    CHECK(sim::tag == T::Free && sim::tagChanges == 2);
    sim::tag = T::NotHost;
    click("Tag Self"), click("Untag Self"), click("Anti Tag"), frames(200);
    CHECK(sim::tag == T::NotHost && sim::tagChanges == 2 && status.label() == "Tag Status: Free, not host");
    sim::tag = T::Tagged, frames(2);
    CHECK(sim::tag == T::Free);
    sim::tagChanges = 0;
    for (int i = 0; i < 72 * 5; i++) sim::tag = T::Tagged, frames(1);
    CHECK(sim::tagChanges >= 4 && sim::tagChanges <= 5);
    click("Anti Tag");
    sim::tag = T::Tagged, frames(200);
    CHECK(sim::tag == T::Tagged);
    sim::tag = T::Free;

    click("Infection to Tag"), frames(1);
    CHECK(sim::infectionFrom == 99);
    click("Tag to Infection"), frames(1);
    CHECK(sim::infectionFrom == 1 && !modNamed("Infection to Tag").enabled);
    sim::lobby = {true, false, "forest;DEFAULT;Casual;;"}, frames(200);
    CHECK(!sim::infectionFrom);
    sim::lobby = {true, true, "x"}, frames(200);
    CHECK(sim::infectionFrom == 1);
    click("Tag to Infection");
    CHECK(!sim::infectionFrom);

    click("No Tag Freeze"), sim::frozen = true, frames(1);
    CHECK(!sim::frozen);
    click("Freeze Movement"), frames(1);
    CHECK(sim::frozen && !modNamed("No Tag Freeze").enabled);
    click("Freeze Movement");
    clean();
}

static void testClub() {
    CHECK(isClubLobby({true, true, {}}, "HYPERVIPER") && isClubLobby({true, true, {}}, "hyperviper"));
    for (auto code : {"", "HYPERVIPE", "HYPERVIPER1", "MYROOM7", "HYPERVIPEX"}) CHECK(!isClubLobby({true, true, {}}, code));
    CHECK(!isClubLobby({true, false, "x"}, "HYPERVIPER") && !isClubLobby({true, {}, "x"}, "HYPERVIPER") && !isClubLobby({false, true, {}}, "HYPERVIPER") && !isClubLobby({}, "HYPERVIPER"));
    clean();
    using T = game::TagState;
    using Tags = std::vector<std::pair<int, bool>>;
    auto& status = modNamed("Lobby Status");
    auto reset = [] {
        auto at = [](float z) { return sim::head.pos + Vec3{0, 0, z}; };
        sim::crowd = {{1, at(3), false, {}, {}}, {2, at(6), false, {}, {}}, {3, at(20), false, {}, {}}}, sim::tags.clear();
    };
    auto did = [](Tags const& want) { frames(72); bool same = sim::tags == want; sim::tags.clear(); return same; };
    char const* buttons[]{"Tag All", "Untag All", "Tag Random", "Tag Nearest", "Tag Farthest"};
    char const* auras[]{"Tag Aura", "Grip Tag Aura [RG]", "Untag Aura [RG]", "Tag Aura All", "No Tagging"};
    auto nothing = [&] {
        reset(), sim::crowd[1].tagged = true;
        sim::in = {.rightGrab = true};
        for (auto b : buttons) click(b);
        for (auto a : auras) click(a);
        frames(100);
        CHECK(sim::tags.empty());
        for (auto a : auras) click(a);
        sim::in = {};
    };
    sim::lobby = {true, true, "x"}, sim::tag = T::Tagged, sim::room = "MYROOM7";
    CHECK(status.label() == "Lobby Status: Nobody agreed yet");
    nothing();
    CHECK(!sim::noTagging);
    sim::room = "HYPERVIPER", sim::lobby = {true, false, "forest;MODDED_X;MODDED_Casual;;"};
    nothing();
    sim::lobby = {true, true, "x"}, sim::tag = T::NoTagGame;
    CHECK(status.label() == "Lobby Status: No tag game");
    nothing();

    sim::tag = T::Free, reset();
    CHECK(status.label() == "Lobby Status: Ready");
    click("Tag All");
    CHECK(did({{1, true}, {2, true}, {3, true}}));
    click("Untag All");
    CHECK(did({{1, false}, {2, false}, {3, false}}));
    click("Tag Nearest");
    CHECK(did({{1, true}}));
    click("Tag Farthest");
    CHECK(did({{3, true}}));
    click("Tag Random");
    CHECK(did({{2, true}}));
    reset(), sim::oneIt = true, click("Tag All");
    CHECK(did({{1, true}}));
    sim::oneIt = false;
    reset(), click("Tag All"), frames(2);
    CHECK(sim::tags.size() == 1);
    sim::room = "MYROOM7", frames(72), sim::room = "HYPERVIPER", frames(72);
    CHECK(sim::tags.size() == 1);

    for (int i = 0; i < 3 && modNamed("Tag Aura Range").label() != "Tag Aura Range: Normal"; i++) click("Tag Aura Range");
    CHECK(modNamed("Tag Aura Range").label() == "Tag Aura Range: Normal");
    reset(), click("Tag Aura"), frames(72);
    CHECK(sim::tags.empty());
    sim::tag = T::Tagged;
    CHECK(did({{1, true}}));
    click("Tag Aura"), reset(), click("Tag Aura All"), frames(72);
    CHECK(sim::tags.empty());
    sim::crowd[0].tagged = true;
    CHECK(did({{2, true}}));
    click("Tag Aura All"), click("Untag Aura [RG]"), frames(72);
    CHECK(sim::tags.empty());
    sim::in = {.rightGrab = true};
    CHECK(did({{1, false}}));
    click("Untag Aura [RG]"), sim::in = {};
    click("No Tagging"), frames(1);
    CHECK(sim::noTagging);
    click("No Tagging");
    CHECK(!sim::noTagging);

    auto hand = sim::right;
    auto wall = sim::wallAt;
    sim::right = {{0, 2, 0}, {}}, sim::wallAt = 30;
    Vec3 way = pointing(sim::right);
    auto aim = [&](char const* gun) {
        click(gun);
        sim::in = {.rightGrab = true}, frames(5), sim::in.rightTrigger = 1, frames(72);
        sim::in = {}, frames(2), click(gun);
    };
    reset(), sim::crowd[1].at = sim::right.pos + way * 10 + Vec3{0.3f, 0, 0}, sim::crowd[0].at = sim::right.pos - way * 3;
    aim("Tag Gun [RG + RT]");
    CHECK(did({{2, true}}));
    aim("Untag Gun [RG + RT]");
    CHECK(did({{2, false}}));
    aim("Tag All Except Gun [RG + RT]");
    CHECK(sim::tags.size() == 2 && !sim::crowd[1].tagged);
    sim::right = hand, sim::wallAt = wall;
    auto walk = [&](int n) { for (int i = 0; i < n; i++) { Vec3 at = sim::pos; frames(1); sim::head.pos = sim::head.pos + (sim::pos - at); } };
    sim::tag = T::NotHost, sim::meTagged = false, reset();
    Vec3 home = sim::pos;
    CHECK(status.label() == "Lobby Status: Get tagged first");
    click("Tag All"), walk(100);
    CHECK(sim::tags.empty() && length(sim::pos - home) < 0.1f);
    sim::meTagged = true;
    CHECK(status.label() == "Lobby Status: Ready, not host");
    click("Tag All"), walk(10);
    CHECK(sim::tags.empty() && length(sim::head.pos - sim::crowd[0].at) < 0.6f);
    walk(250);
    CHECK((sim::tags == Tags{{1, true}, {2, true}, {3, true}}) && sim::touches == 3 && length(sim::pos - home) < 0.1f);
    sim::tags.clear(), click("Untag All"), sim::in = {.rightGrab = true}, click("Untag Aura [RG]"), walk(100), click("Untag Aura [RG]"), sim::in = {};
    CHECK(sim::tags.empty() && sim::crowd[0].tagged && length(sim::pos - home) < 0.1f);
    reset(), sim::room = "MYROOM7", click("Tag All"), walk(100);
    CHECK(sim::tags.empty() && length(sim::pos - home) < 0.1f);
    sim::meTagged = false, sim::crowd[2].tagged = true, sim::crowd[2].hand = sim::crowd[2].at + Vec3{1, 0, 0};
    click("Tag Self"), walk(20);
    CHECK(length(sim::head.pos - sim::crowd[2].hand) < 0.1f);
    sim::meTagged = true, walk(3);
    CHECK(length(sim::pos - home) < 0.1f);
    sim::meTagged = false, click("Tag Self"), walk(250);
    CHECK(length(sim::pos - home) < 0.1f);
    sim::crowd.clear(), sim::tags.clear(), sim::room = "MYROOM7", sim::tag = T::Free;
    clean();
}

static void testConsent() {
    Vec3 head{1, 2, 3};
    CHECK(Consent::handOnHead(head, head + Vec3{0.05f, 0.2f, 0}) && !Consent::handOnHead(head, head + Vec3{0.3f, -0.4f, 0}) && !Consent::handOnHead(head, head + Vec3{0.5f, 0.2f, 0}) && !Consent::handOnHead(head, head + Vec3{0, 0.8f, 0}));
    clean();
    sim::lobby = {true, true, "x"}, sim::room = "JOHN123", sim::tag = game::TagState::Free;
    auto at = [](float z) { return sim::head.pos + Vec3{0, 0, z}; };
    sim::crowd = {{1, at(3), false, {}, {}}, {2, at(6), false, {}, {}}};
    auto sign = [](size_t i, bool on, bool left = false) { (left ? sim::crowd[i].left : sim::crowd[i].hand) = on ? sim::crowd[i].at + Vec3{0, 0.2f, 0} : Vec3{}; };
    auto all = [] { sim::tags.clear(), click("Tag All"), frames(72); for (auto& p : sim::crowd) p.tagged = false; std::vector<int> who; for (auto& t : sim::tags) who.push_back(t.first); return who; };
    using Who = std::vector<int>;
    auto& ask = modNamed("Ask to Join");
    frames(20);
    CHECK(ask.label() == "Ask to Join: 0 of 2 agreed" && all() == Who{});
    sign(0, true), frames(72 * 5);
    CHECK(all() == Who{});
    click("Ask to Join"), frames(72);
    CHECK(all() == Who{});
    sign(0, false), frames(20), sign(0, true), frames(72 * 2), sign(0, false), frames(72 * 2);
    CHECK(all() == Who{});
    sign(0, true, true), frames(72 * 4);
    CHECK(all() == Who{1} && ask.label().rfind("Ask to Join: 1 of 2 agreed, ", 0) == 0);
    frames(72 * 5);
    CHECK(all() == Who{1});
    sign(0, false, true), frames(72 * 60);
    CHECK(all() == Who{1} && ask.label() == "Ask to Join: 1 of 2 agreed");
    sign(0, true), frames(72 * 4);
    CHECK(all() == Who{});
    sign(0, false), frames(20), sign(0, true), frames(72 * 4), sign(0, false);
    CHECK(all() == Who{});
    click("Ask to Join"), sign(0, true), sign(1, true), frames(72 * 4), sign(0, false), sign(1, false);
    CHECK((all() == Who{1, 2}));
    auto two = sim::crowd[1];
    sim::crowd.pop_back(), frames(72 * 6), sim::crowd.push_back(two), frames(20);
    CHECK(all() == Who{1});
    sim::room = "JOHN124", frames(20);
    CHECK(all() == Who{});
    click("Ask to Join"), sign(0, true), frames(72 * 4), sign(0, false);
    CHECK(all() == Who{1});
    sim::lobby = {true, false, "forest;DEFAULT;Casual;;"}, frames(72);
    CHECK(all() == Who{} && !canAgree(sim::lobby));
    sim::lobby = {true, true, "x"}, frames(72);
    CHECK(all() == Who{});
    sim::crowd.clear(), sim::tags.clear(), sim::room = "MYROOM7";
    clean();
}

static void testProjectiles() {
    CHECK(projectileName("SnowballProjectile(Clone)") == "Snowball" && projectileName("LMSnowball_Projectile Variant") == "LM Snowball" && projectileName("waterBalloon2") == "Water Balloon2" && projectileName("Projectile") == "Projectile");
    clean();
    auto& pick = modNamed("Projectile");
    auto seconds = [](double s) { frames(int(s * 72)); };
    now += 100;
    sim::in = {}, sim::vel = {};
    pickProjectile("");
    click("Projectile");
    CHECK(pick.label() == "Projectile: Lava Rock (1/4)");
    click("Projectile");
    CHECK(pick.label() == "Projectile: Lava Rock 2 (2/4)");
    click("Previous Projectile"), click("Previous Projectile");
    CHECK(pick.label() == "Projectile: Water Balloon (4/4)");
    click("Skip 10 Projectiles");
    CHECK(pick.label() == "Projectile: Lava Rock 2 (2/4)");
    click("Projectile");
    CHECK(pickedProjectile() == "SnowballProjectile");

    sim::right = {{0.3f, 1.5f, 0.4f}, euler(-90, 0, 0)};
    auto during = [&](char const* name, game::Input in) {
        sim::thrown.clear(), sim::in = {};
        click(name);
        seconds(1);
        CHECK(sim::thrown.empty());
        sim::in = in;
        seconds(4);
        CHECK(sim::thrown.size() >= 28 && sim::thrown.size() <= 33);
        for (auto& s : sim::thrown) CHECK(s.id == "SnowballProjectile");
        sim::in = {};
        size_t n = sim::thrown.size();
        seconds(1);
        CHECK(sim::thrown.size() == n);
        click(name);
        return sim::thrown[1];
    };
    auto drop = during("Spam Projectile [A]", {.a = true});
    CHECK(length(drop.vel - Vec3{0, -6, 0}) < 0.01f && drop.at.y < sim::right.pos.y && length(drop.at - sim::right.pos) < 0.3f);
    auto shot = during("Projectile Launcher [RG]", {.rightGrab = true});
    CHECK(length(shot.vel - pointing(sim::right) * 50) < 0.01f && length(shot.at - sim::right.pos) < 0.3f);
    sim::right.rot = {};
    size_t before = live.size();
    auto spawned = during("Projectile Gun [RG + RT]", {.rightGrab = true, .rightTrigger = 1});
    CHECK(length(spawned.vel) > 5 && live.size() == before);

    click("Random Projectile"), click("Projectile Launcher [RG]");
    sim::thrown.clear(), sim::in.rightGrab = true;
    seconds(40);
    std::set<std::string> kinds;
    for (auto& s : sim::thrown) kinds.insert(s.id);
    CHECK(kinds.size() == 4);
    click("Random Projectile");
    auto all = std::exchange(sim::throwables, {});
    seconds(35), sim::thrown.clear(), seconds(3);
    CHECK(sim::thrown.empty() && pick.label() == "Projectile: None loaded yet" && pickedProjectile() == "SnowballProjectile");
    click("Projectile");
    sim::throwables = all;
    seconds(3);
    CHECK(!sim::thrown.empty() && sim::thrown.back().id == "SnowballProjectile");
    click("Projectile Launcher [RG]");
    for (auto* name : {"Spam Projectile [A]", "Projectile Launcher [RG]", "Projectile Gun [RG + RT]"}) {
        sim::in = {}, click(name), sim::lobbyThrows.clear(), seconds(1);
        CHECK(sim::lobbyThrows.empty());
        sim::in = {.rightGrab = true, .rightTrigger = 1}, sim::in.a = true;
        seconds(4);
        CHECK(sim::lobbyThrows.size() >= 28 && sim::lobbyThrows.size() <= 33);
        for (auto& s : sim::lobbyThrows) CHECK(s.id == "SnowballProjectile" && length(s.at - sim::right.pos) < 0.3f && length(s.vel) > 5 && length(s.vel) < 51);
        click(name);
        if (name[0] != 'P' || name[11] == 'L') for (size_t i = 1; i <= 5; i++) CHECK(length((sim::lobbyThrows.end() - long(i))->vel - (sim::thrown.end() - long(i))->vel) < 0.01f);
    }
    click("Random Projectile"), click("Spam Projectile [A]"), click("Projectile Launcher [RG]");
    sim::lobbyThrows.clear(), seconds(40);
    kinds.clear();
    for (auto& s : sim::lobbyThrows) kinds.insert(s.id);
    CHECK(kinds.size() == 4 && sim::lobbyThrows.size() <= 322);
    click("Random Projectile");
    sim::deaf = true, sim::lobbyThrows.clear(), seconds(1), sim::deaf = false, frames(16);
    CHECK(sim::lobbyThrows.size() >= 1 && sim::lobbyThrows.size() <= 3);
    sim::lobby = {true, false, "forest;DEFAULT;Infection;;"};
    frames(3), sim::thrown.clear(), sim::lobbyThrows.clear(), seconds(2);
    CHECK(sim::thrown.empty() && sim::lobbyThrows.empty());
    clean();
    sim::right = {{5, 5, 5}, {}};
}
static void testOthers() {
    std::set<unsigned> codes{codeOf(kMainMenu), codeOf(kEnabledList), codeOf(kSearchPage), codeOf(kCodePage)};
    size_t names = 4;
    for (auto& c : categories()) {
        names++, codes.insert(codeOf(tabName(c.name)));
        for (auto& m : c.mods) names++, codes.insert(codeOf(m.name));
    }
    CHECK(codes.size() == names);
    for (auto* n : Visuals::kNames) CHECK(modNamed(n).name == n);
    for (auto* n : Effects::kNames) CHECK(modNamed(n).name == n);

    Visuals v{.on = 0x80001235u, .theme = 1, .reps = 4, .held = -1, .bell = {12.35f, -3.1f, 700}, .shape = -0.5f, .fps = 90}, v2;
    MenuNote m, m2;
    m.where = MenuNote::Floating, m.size = 2, m.rightHand = m.reading = m.outline = true, m.at = {-8, 2.05f, 3}, m.yaw = 1.5708f, m.pitch = -0.17453f;
    m.page = 3, m.pages = 9, m.title = {codeOf("Fly [A]"), 1}, m.rows[2] = {codeOf("Menu Size"), 30}, m.pressed = 4, m.presses = 7;
    auto text = writeNote(v, m);
    CHECK(text.size() < 200 && readNote(text, v2, m2));
    CHECK(writeNote(v2, m2) == text && v2.on == v.on && length(v2.bell - v.bell) < 0.05f && m2.rows[2].value == 30 && m2.reading && !m2.flip && length(m2.at - m.at) < 0.05f);
    for (size_t i = 0; i < text.size(); i++) {
        CHECK(i == text.find(';', 2) || i + 1 == text.find(';', 2) || !readNote(text.substr(0, i), v2, m2));
        for (char c : {'9', '-', ';', ',', 'z', '\0', '\xff', ' '}) {
            auto bad = text;
            bad[i] = c;
            if (!readNote(bad, v2, m2)) continue;
            CHECK(v2.theme >= 0 && v2.theme < int(menu::kThemes.size()) && m2.size >= 0 && m2.size < int(menu::kScales.size()) && m2.pressed < menu::kButtonCount && v2.held <= 1 && v2.reps <= 5);
        }
    }
    for (auto* bad : {"", "1", "1;", "hello", "1;0,0,0,-1,0,0,0,0,72;", "1;0,99999999999,0,-1,0,0,0,0,72"}) CHECK(!readNote(bad, v2, m2));
    {
        auto swap = [](std::string s, std::string const& a, std::string const& b) { CHECK(s.find(a) != std::string::npos); return s.replace(s.find(a), a.size(), b); };
        CHECK(readNote("2" + text.substr(1), v2, m2) && m2.rows[2].value == 30 && v2.on == v.on);
        CHECK(readNote(swap(text, "1;80001235,1,", "1;80001235,57,"), v2, m2) && v2.on == v.on && m2.reading && v2.theme < int(menu::kThemes.size()));
        CHECK(readNote(swap(text, ";2,2,", ";2,44,"), v2, m2) && m2.size < int(menu::kScales.size()) && m2.where == MenuNote::Floating);
        CHECK(readNote(swap(text, ",90;", ",90,5,-3,abc;"), v2, m2) && v2.fps == 90 && m2.page == 3);
        CHECK(readNote(swap(text, ",4,7;", ",4,7,11;"), v2, m2) && m2.presses == 7 && m2.rows[2].value == 30);
        CHECK(readNote(text + ";more,1;2", v2, m2) && m2.rows[2].value == 30);
        CHECK(!readNote(text.substr(0, text.size() - 3), v2, m2) && v2.on == v.on && v2.fps == 90 && m2.where == MenuNote::Closed);
        for (int i = 0; i < int(menu::kThemes.size()); i++) {
            Visuals t = v; t.theme = i;
            auto sent = writeNote(t, m);
            auto old = sent.substr(sent.find(',') + 1);
            CHECK(std::atoi(old.c_str()) < 9 && readNote(sent, v2, m2) && v2.theme == i && v2.on == v.on);
        }
    }
    CHECK(!readNote(text + "0", v2, m2) && !readNote(std::string(5000, '1'), v2, m2));

    clean();
    menuSettings = {};
    auto seconds = [](double s) { frames(int(s * 72)); };
    sim::players.clear();
    sim::lobby = {true, true, "forest;DEFAULT;Infection;;"};
    sim::in = {};
    sim::head = {{0, 1.7f, 0}, {}};
    seconds(3);
    size_t before = live.size();
    int sent = sim::sent;
    seconds(5);
    CHECK(!hideFromOthers && !modNamed("Hide From Menu Users").enabled);
    std::string const idle = sim::note;
    CHECK(readNote(idle, v2, m2) && v2.on == 0 && m2.where == MenuNote::Closed && sim::sent == sent);

    sim::missing.insert(game::Need::Others);
    frames(2);
    CHECK(othersStatus() == "HyperViper users: can't find PostTick");
    CHECK(aboutMod(modNamed("Hide From Menu Users")).how.find("get_Other") != std::string::npos);
    sim::missing.erase(game::Need::Others);
    sim::missing = {game::Need::Body, game::Need::Models, game::Need::Rig, game::Need::Hide, game::Need::Voice, game::Need::Panel};
    someone(9, {0, 0, 3}).note = "1;7f,0,2,0,0,0,0,0,72;1,1,0,0,0,0,0,0,0,1,-1,0;" + writeNote({}, m).substr(writeNote({}, m).rfind(';') + 1);
    seconds(1);
    CHECK(othersStatus() == "HyperViper users: 1 of 1" && near({0, 0, 3}) > 20 && !sim::players[9].bodyHidden);
    CHECK(!modelOn(game::Bone::Torso, 100) && !modelOn(game::Bone::LeftHand, 100));
    sim::missing.clear(), sim::players.clear();
    seconds(0.5);

    CHECK(othersStatus() == "HyperViper users: 0 of 0");
    sim::players[1].note = idle, sim::players[2].note = "", sim::players[3].note = "2;new";
    seconds(0.5);
    CHECK(othersStatus() == "HyperViper users: 2 of 3, 1 on another build");
    sim::in.y = true;
    seconds(1);
    bool counted = false;
    for (auto* o : live) counted = counted || (o->isText && o->text.find("HyperViper users: 2 of 3") != std::string::npos);
    CHECK(counted);
    dump("menu-count.tsv");
    sim::in.y = false;
    click("Hide From Menu Users");
    seconds(1.5);
    CHECK(sim::note.empty() && othersStatus().find("you're hidden") != std::string::npos);
    click("Hide From Menu Users");
    seconds(1);
    sim::stuck = true, sim::note = "";
    seconds(5);
    CHECK(othersStatus().find("yours isn't arriving") != std::string::npos);
    sim::stuck = false;
    seconds(7);
    CHECK(sim::note == idle && othersStatus() == "HyperViper users: 2 of 3, 1 on another build");
    sim::players.clear();
    seconds(0.5);

    Vec3 there{0, 0, 3};
    sim::left = {{-0.3f, 1.7f, 0.4f}, {}};
    touch(1), touch(0), touch(menu::kNext);
    seconds(0.5);
    std::string row = rowText(0), title = categories()[0].name;
    auto& friendly = someone(7, there);
    seconds(0.5);
    std::vector<std::string> mine;
    for (int i = 0; i < menu::kRows; i++) mine.push_back(rowText(i));
    CHECK(!row.empty() && says(there, "Page 2 of " + std::to_string(menu::Navigator::pages(int(categories()[0].mods.size()), menu::kRows))));
    for (auto& r : mine) CHECK(says(there, r));
    for (auto* b : {"<", ">", "Disconnect", "Return"}) CHECK(says(there, b));
    CHECK(near(there) > 30);
    auto titleAt = [&] { for (auto* o : live) if (o->isText && o->text == mine[0] && length(o->pose.pos - friendly.body.left.pos) < 0.5f) return o->pose.pos; return Vec3{}; };
    Vec3 was = titleAt();
    friendly.body.left.pos = friendly.body.left.pos + Vec3{0, 0.2f, 0};
    frames(1);
    CHECK(length(titleAt() - was - Vec3{0, 0.2f, 0}) < 1e-3f);
    touch(0);
    seconds(0.4);
    friendly.note = sim::note;
    seconds(0.4);
    bool told = false;
    for (auto* start : {"Turned on ", "Turned off ", "Used ", "Set "}) for (auto* o : live) told = told || (o->isText && o->text.starts_with(start));
    CHECK(told);
    seconds(5);
    CHECK(says(there, "Page 2 of " + std::to_string(menu::Navigator::pages(int(categories()[0].mods.size()), menu::kRows))));
    CHECK(sim::note.find("Fly") == std::string::npos);
    {
        auto keep = std::exchange(sim::left, friendly.body.left);
        auto all = live;
        std::erase_if(live, [&](auto* o) { return length(o->pose.pos - friendly.body.left.pos) > 0.6f; });
        dump("menu-other.tsv");
        live = all, sim::left = keep;
    }
    auto was2 = friendly.body;
    friendly.body.head.pos.z += 30;
    frames(2);
    CHECK(!says(there, mine[1]));
    friendly.body = was2;
    frames(2);
    CHECK(says(there, mine[1]));
    sim::players.clear();
    seconds(0.5);
    sim::in = {};
    frames(5);
    clean();
    for (auto& c : categories()) for (auto& mod : c.mods) if (mod.enabled) click(mod.name.c_str());
    seconds(1);
    CHECK(sim::note == idle);

    menuSettings = {};
    for (auto const* all : {"Visual", "Effects"})
        for (auto& c : categories()) {
            if (c.name != all) continue;
            for (auto& mod : c.mods) {
                bool shared = std::find(Visuals::kNames.begin(), Visuals::kNames.end(), mod.name) != Visuals::kNames.end() ||
                              std::find(Effects::kNames.begin(), Effects::kNames.end(), mod.name) != Effects::kNames.end();
                click(mod.name.c_str());
                seconds(0.6);
                std::string note = sim::note;
                CHECK((note == idle) == !shared);
                if (shared) {
                    click(mod.name.c_str());
                    seconds(4);
                    CHECK(sim::note == idle);
                    size_t none = live.size();
                    auto& p = someone(7, there);
                    p.note = note, p.voice = 0.3f;
                    for (int i = 0; i < 150; i++) {
                        for (auto* pose : {&p.body.head, &p.body.left, &p.body.right}) pose->pos.x += 0.02f * (i < 75 ? 1.0f : -1.0f);
                        frames(1);
                    }
                    bool body = false;
                    for (auto* o : live) body = body || o->whose == 7;
                    bool seen = live.size() > none || body || p.bodyHidden;
                    if (!seen) std::printf("not seen on others: %s\n", mod.name.c_str());
                    CHECK(seen && !sim::monkeyHidden);
                    p.note = idle;
                    seconds(0.5);
                    CHECK(!p.bodyHidden);
                    sim::players.clear();
                    seconds(12);
                    if (live.size() != none) std::printf("left behind: %s\n", mod.name.c_str());
                    CHECK(live.size() == none);
                } else click(mod.name.c_str());
            }
        }

    click("Weight Monkey"), click("Workout Monkey"), click("Info Watch");
    sent = sim::sent;
    for (int i = 0; i < 40; i++) { click("Show Pointers"); frames(18); }
    CHECK(sim::sent - sent <= 42 && sim::sent > sent);
    sent = sim::sent;
    seconds(10);
    CHECK(sim::sent - sent < 12);

    {
        Vec3 spot{0, 0, 4};
        someone(8, spot);
        seconds(1);
        size_t all = near(spot);
        CHECK(all > 0 && othersStatus() == "HyperViper users: 1 of 1");
        sim::players[8].there = false;
        seconds(1);
        CHECK(near(spot) == 0 && othersStatus() == "HyperViper users: 1 of 1");
        sim::players[8].there = true;
        seconds(1);
        CHECK(near(spot) > 0 && othersStatus() == "HyperViper users: 1 of 1");
        sim::players[8].there = false;
        frames(8);
        CHECK(near(spot) > 0);
        sim::players[8].there = true;
        seconds(1);
        int moved = 0;
        for (auto* o : live) if (o->whose == 8) moved++, o->text = "old";
        sim::players[8].rig = 2;
        frames(3);
        int fresh = 0, stale = 0;
        for (auto* o : live) if (o->whose == 8) (o->text == "old" ? stale : fresh)++;
        CHECK(moved > 0 && fresh > 0 && stale == 0);
        sim::players[8].note = "9;from the future";
        seconds(1);
        CHECK(near(spot) == 0 && othersStatus() == "HyperViper users: 1 of 1, 1 on another build");
        sim::players.clear();
        seconds(1);
    }
    for (int i = 0; i < 3; i++) someone(3 + i, {float(i) * 3 - 3, 0, 4});
    seconds(1);
    CHECK(near({-3, 0, 4}) > 0 && near({3, 0, 4}) > 0);
    sim::players.erase(3);
    seconds(0.5);
    CHECK(near({-3, 0, 4}) == 0 && near({3, 0, 4}) > 0);

    click("Hide From Menu Users");
    seconds(1.5);
    CHECK(sim::note.empty() && near({3, 0, 4}) > 0);
    click("Hide From Menu Users");
    seconds(1);
    CHECK(!sim::note.empty());

    sim::stuck = true;
    sim::lobby = {true, false, "forest;DEFAULT;Infection;;"};
    seconds(0.5);
    CHECK(near({3, 0, 4}) == 0);
    sim::stuck = false;
    seconds(1.5);
    sent = sim::sent;
    CHECK(sim::note.empty());
    seconds(5);
    CHECK(sim::sent == sent && sim::note.empty() && othersStatus().empty());
    sim::lobby = {true, true, "forest;DEFAULT;Infection;;"};
    seconds(1);
    CHECK(!sim::note.empty());
    sim::lobby = {false, {}, {}};
    seconds(0.2);
    CHECK(sim::note.empty() && near({3, 0, 4}) == 0);
    sim::lobby = {true, true, "forest;DEFAULT;Infection;;"};
    sim::players.clear();
    click("Weight Monkey"), click("Workout Monkey"), click("Info Watch");
    clean();
    seconds(3);
    CHECK(live.size() <= before);
}

int main() {
    testLobby();
    testLayout();
    frames(3);
    testEveryMod();
    testVisual();
    testLock();
    testPredictions();
    testRate();
    testSaving();
    testPico();
    testSpeed();
    testNewMods();
    testRig();
    testSound();
    testExtras();
    testFifty();
    testHands();
    testNewSettings();
    testPointing();
    testLook();
    testSearch();
    testEnabledTab();
    testAbout();
    testMenuSettings();
    testLegs();
    testProjectiles();
    testAdvantages();
    testClub();
    testConsent();
    testOthers();
    testBot();
#ifdef HV_STEAM
    testDesktop();
    testOwnSounds();
#endif
    testLateStart();
    testMissing();
    CHECK(sim::clicks > 100);
    touch(1);
    touch(0);
    touch(3);
    CHECK(rowText(0) == "Fly [A]");
    for (int i = 0; i < 4; i++) { frames(56); dump(("fade-" + std::to_string(i) + ".tsv").c_str()); }
    dump("menu-mods.tsv");
    touch(0);
    touch(3);
    touch(menu::kBack);
    frames(30);
    dump("menu-main.tsv");
    sim::in = {};
    frames(1);
    CHECK(live.empty());
    testWatchMenu();
    testWindow();
    std::printf(failures ? "%d failed\n" : "all passed\n", failures);
    return failures != 0;
}
