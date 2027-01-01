#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "math.hpp"

namespace botlink {

using Bytes = std::vector<uint8_t>;
using Key = std::array<uint8_t, 32>;
using Session = std::array<uint8_t, 8>;
inline constexpr uint16_t kPort = 47811;
enum Type : uint8_t { kFind = 1, kControl = 2, kStatus = 3 };
enum class Mode : uint8_t { Stop, Human, Drive, Follow, Copy, Mirror, Ride, Dance, Record, Race };
enum Buttons : uint8_t { kJump = 1, kCome = 2 };
enum State : uint8_t { kNone = 0, kReady = 1, kLocked = 2, kNoRoom = 3 };

struct Control {
    Mode mode = Mode::Stop;
    uint8_t buttons = 0;
    Vec2 stick;
    Pose body, head, left, right;
    std::string room;
};
struct Report { State state = kNone; int32_t actor = -1; std::string room; };
struct Message { Type type; Session session; uint32_t number; Bytes content; };

Key sha256(uint8_t const* data, size_t size);
Key hmac(Key const& key, uint8_t const* data, size_t size);
bool isCode(std::string_view code);
Key keyOf(std::string_view code);
Bytes pack(Key const& key, Message const& m);
std::optional<Message> unpack(Key const& key, uint8_t const* data, size_t size);
Bytes write(Control const& c);

class Link {
public:
    explicit Link(std::string_view code, uint16_t port = kPort) : key_(keyOf(code)), port_(port) {}
    ~Link() { close(); }
    Link(Link const&) = delete;
    Link& operator=(Link const&) = delete;
    void update(double now, double clock, Control const& c);
    void close();
    bool connected(double now) const { return now - heard_ < 1.5; }
    State state(double now) const { return connected(now) ? report_.state : kNone; }
    Report const& report() const { return report_; }
    float delay() const { return delay_; }
    bool failed() const { return failed_; }

private:
    void receive(double now);
    Key key_;
    uint16_t port_;
    intptr_t socket_ = -1;
    bool failed_ = false, found_ = false;
    Session session_{};
    uint32_t address_ = 0, sent_ = 0, last_ = 0;
    uint16_t to_ = 0;
    double heard_ = -100, asked_ = -100, told_ = -100, tried_ = -100;
    Report report_;
    float delay_ = 0.02f;
    struct Sent { uint32_t number = 0; double at = 0; };
    std::array<Sent, 64> times_{};
    size_t next_ = 0;
};

}
