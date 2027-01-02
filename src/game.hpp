#pragma once
#include <optional>
#include <string>
#include <vector>

#include "il2cpp.hpp"
#include "lobby_gate.hpp"
#include "math.hpp"

namespace game {

struct Input {
    bool leftGrab, rightGrab, x, y, a, b;
    float leftTrigger, rightTrigger;
    Vec2 leftStick, rightStick;
};

bool init();
MethodInfo const* updateMethod();

enum class Need {
    None, Move, Noclip, Turn, Raycast, Touch, Jump, Slide, Freeze, Arms, Hands, TimeScale, Sky, Weather, Fog,
    Light, View, Lod, Textures, Smoothing, Volume, Physics, Leave, Rig, Sounds, Mic, Panel,
    Models, Body, Voice, Hide, Snow, Leaves, SkyColor, Ambience, Cosmetics,
    MapZones, Wind, Nickname, Gravity, Clock, Ping, Others, Projectiles, Tagging, Soundboard
};
bool has(Need n);

LobbyInfo lobbyInfo();
std::string roomName();
std::optional<Input> input();
std::optional<Pose> hand(bool left);
std::optional<Pose> head();

Vec3 velocity();
void setVelocity(Vec3 v);
Vec3 position();
void setPosition(Vec3 p);
void turn(float degrees);
bool touching(bool leftHand);
enum class Tune { MaxJumpSpeed, JumpMultiplier, SlideControl, SlideFactor, IceThreshold };
float tune(Tune t);
void setTune(Tune t, float value);
void slipThisFrame();
void setCollisions(bool on);
void setFrozen(bool on);

enum class TagState { NotHost, NoTagGame, Tagged, Free };
TagState tagState();
bool tagMe(bool on);
std::optional<bool> amTagged();
void setInfectionFrom(std::optional<int> players);
struct TagPlayer { int who; Vec3 at; bool tagged; Vec3 hand, left; };
std::vector<TagPlayer> tagPlayers();
std::vector<TagPlayer> taggedAround();
bool tagOther(int who, bool on);
bool touchTag(int who);
bool onlyOneIt();
void stopTagging(bool on);
void setArmLength(float multiplier);
std::optional<Vec3> controller(bool left);
void setController(bool left, Vec3 p);
std::optional<Vec3> raycast(Vec3 from, Vec3 direction, float distance, Vec3* normal = nullptr);
void vibrate(bool leftHand, float strength, float seconds);
void leaveLobby();

inline constexpr int kMe = 0;

struct Torso {
    enum Kind { Live, Held, Straight } kind = Live;
    Quat body;
    Vec3 leftElbow, rightElbow;
};
struct RigPose {
    Pose body, head, left, right;
    Quat leftTwist, rightTwist;
    Torso torso = {};
};
std::optional<RigPose> rig();
void setRig(RigPose const& r);
void showPlayer(int actor, std::optional<RigPose> pose);
void rigTeleported();
Torso torso();
Quat torsoTurn();
void trackTorso();
void setTorso(Torso const& t);
void watchRig(void (*before)(), void (*after)(), bool (*bend)());
void beforePostTick(Il2CppObject* rig);
void afterPostTick(Il2CppObject* rig);
void beforeBending();
void afterBending();

void setTimeScale(float s);
void setTimeOfDay(int index);
void stepTimeOfDay(int change);
void resetTimeOfDay();
void setRain(bool on);
void resetWeather();
void setFog(Color c, float fade, float height, float heightFade);
void resetFog();
void setFullbright(bool on);
float viewDistance();
void setViewDistance(float d);
enum class Quality { Lod, TextureLimit, AntiAliasing };
float quality(Quality q);
void setQuality(Quality q, float value);
float displayRate();
std::vector<float> displayRates();
void setDisplayRate(float hz);
void setVolume(float v);
void setSnow(bool on);
void hideLeaves(bool on);
void setAmbience(bool on);
void hideCosmetics(bool on);
void setSkyColor(std::optional<Color> c);
void hideMonkey(bool on, int who = kMe);
float voice(int who = kMe);
Color monkeyColor(int who = kMe);
std::string nickname();
float worldGravity();
float timeScale();
int ping();
struct Zone { Pose pose; Vec3 size; };
enum class ZoneKind { Map, Network, Wind };
std::vector<Zone> zones(ZoneKind kind);
void playClick(int sound, float volume);
void playGameSound(int id, bool left, float volume);

enum class Fetch { Idle, Busy, Done, Failed };
void fetchText(std::string const& url);
Fetch fetchState();
std::string fetchTextBody();
void fetchAudio(std::string const& url);
bool playFetchedAudio();
float fetchedAudioLength();
void stopVoiceSound();
bool voiceSoundActive();

std::optional<bool> micRecording();
void setMicRecording(bool on);
void restartMic();
void setMicEcho(bool on);
struct MicQuality { int rate, bits; };
std::optional<MicQuality> micQuality();
void setMicQuality(MicQuality q);

enum class Shape { Ball = 0, Column = 2, Cube = 3 };

class Object {
public:
    Object() = default;
    static Object shape(Shape s, Vec3 size, Color color, bool solid);
    static Object text(Vec2 size, Color color, bool topLeft = false);

    bool alive() const;
    void destroy();
    void setPose(Pose p);
    void setSize(Vec3 size);
    void setColor(Color c);
    void setVisible(bool on);
    void setText(std::string const& s);
    void addPhysics(Vec3 velocity);

private:
    il2cpp::Ref object_, transform_, material_, label_;
};

struct PanelMesh {
    std::vector<Vec3> at;
    std::vector<Vec2> uv;
    std::vector<Color> color;
    std::vector<int> triangles;
};
class Panel {
public:
    bool create(unsigned char const* pixels, int width, int height);
    bool alive() const;
    void setMesh(PanelMesh const& mesh);
    void setPose(Pose p, float scale);
    void setVisible(bool on);

private:
    il2cpp::Ref object_, transform_, mesh_, at_, uv_, color_, triangles_;
};

struct Picture { int width, height; std::vector<unsigned char> pixels; };
enum class Bone { World, Torso, LeftUpperArm, LeftForearm, LeftHand, RightUpperArm, RightForearm, RightHand };
std::optional<Pose> bone(Bone b, int who = kMe);
float monkeySize(int who = kMe);

class Model {
public:
    enum Look { Solid, Glow };
    bool create(Look look, Picture const& picture, PanelMesh const& mesh);
    bool alive() const;
    void destroy();
    void setMesh(PanelMesh const& mesh);
    void setPoints(std::vector<Vec3> const& at);
    void setUv(std::vector<Vec2> const& uv);
    bool attach(Bone b, int who = kMe);
    void setPose(Pose p, Vec3 size);
    void setColor(Color c);

private:
    il2cpp::Ref object_, transform_, material_, mesh_, at_, uv_, color_, triangles_;
};


bool whenPosed(void (*posed)());

struct Projectile { std::string id, name; };
std::vector<Projectile> projectiles();
void launchProjectile(std::string const& id, Vec3 at, Vec3 vel);
void holdProjectile(std::string const& id);
std::string lobbySees();
bool throwForEveryone(Vec3 at, Vec3 vel);
void tidyProjectiles();

void shareNote(std::string const& note);
std::string sharedNote();
struct Body { Pose head, left, right; };
std::optional<Body> body(int who);
uintptr_t rigMark(int who);
struct Note { int who; std::string text; };
std::vector<Note> notes();
char const* othersMissing();
std::string othersDetails();
int othersAround();

}
