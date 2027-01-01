#include "bot_link.hpp"

#include <algorithm>
#include <bit>
#include <cstring>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
using Length = int;
static void closeSocket(intptr_t s) { closesocket(static_cast<SOCKET>(s)); }
static bool dontWait(intptr_t s) { u_long on = 1; return ioctlsocket(static_cast<SOCKET>(s), FIONBIO, &on) == 0; }
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
using Length = socklen_t;
static void closeSocket(intptr_t s) { ::close(static_cast<int>(s)); }
static bool dontWait(intptr_t s) { return fcntl(static_cast<int>(s), F_SETFL, O_NONBLOCK) == 0; }
#endif

namespace botlink {
namespace {
constexpr size_t kHead = 17, kProof = 16;
constexpr std::string_view kLetters = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";

constexpr std::array<uint32_t, 64> kRound{
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

template <class T> void put(Bytes& out, T v) {
    auto raw = std::bit_cast<std::array<uint8_t, sizeof(T)>>(v);
    out.insert(out.end(), raw.begin(), raw.end());
}
bool atHome(uint32_t address) {
    uint32_t a = ntohl(address);
    return a >> 24 == 10 || a >> 16 == 0xC0A8 || a >> 20 == 0xAC1 || a >> 24 == 127;
}
bool usable(Pose const& p) {
    for (float v : {p.pos.x, p.pos.y, p.pos.z, p.rot.x, p.rot.y, p.rot.z, p.rot.w})
        if (!std::isfinite(v) || std::fabs(v) > 20000) return false;
    return std::fabs(dot(p.rot, p.rot) - 1) < 0.1f;
}
}

Key sha256(uint8_t const* data, size_t size) {
    std::array<uint32_t, 8> h{0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    Bytes m(data, data + size);
    m.push_back(0x80);
    while (m.size() % 64 != 56) m.push_back(0);
    for (int i = 7; i >= 0; i--) m.push_back(static_cast<uint8_t>(static_cast<uint64_t>(size) * 8 >> (i * 8)));
    for (size_t at = 0; at < m.size(); at += 64) {
        std::array<uint32_t, 64> w{};
        for (size_t i = 0; i < 64; i++) {
            if (i < 16) {
                for (size_t b = 0; b < 4; b++) w[i] = w[i] << 8 | m[at + i * 4 + b];
                continue;
            }
            uint32_t a = w[i - 15], b = w[i - 2];
            w[i] = w[i - 16] + (std::rotr(a, 7) ^ std::rotr(a, 18) ^ a >> 3) + w[i - 7] + (std::rotr(b, 17) ^ std::rotr(b, 19) ^ b >> 10);
        }
        auto s = h;
        for (size_t i = 0; i < 64; i++) {
            uint32_t one = s[7] + (std::rotr(s[4], 6) ^ std::rotr(s[4], 11) ^ std::rotr(s[4], 25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + kRound[i] + w[i];
            uint32_t two = (std::rotr(s[0], 2) ^ std::rotr(s[0], 13) ^ std::rotr(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
            s = {one + two, s[0], s[1], s[2], s[3] + one, s[4], s[5], s[6]};
        }
        for (size_t i = 0; i < 8; i++) h[i] += s[i];
    }
    Key out{};
    for (size_t i = 0; i < 32; i++) out[i] = static_cast<uint8_t>(h[i / 4] >> (24 - i % 4 * 8));
    return out;
}

Key hmac(Key const& key, uint8_t const* data, size_t size) {
    Bytes in(64, 0x36), out(64, 0x5c);
    for (size_t i = 0; i < key.size(); i++) in[i] ^= key[i], out[i] ^= key[i];
    in.insert(in.end(), data, data + size);
    auto first = sha256(in.data(), in.size());
    out.insert(out.end(), first.begin(), first.end());
    return sha256(out.data(), out.size());
}

bool isCode(std::string_view code) {
    return code.size() == 4 && code.find_first_not_of(kLetters) == code.npos;
}

Key keyOf(std::string_view code) {
    std::string words = "HyperViper Bot " + std::string(code);
    Key k = sha256(reinterpret_cast<uint8_t const*>(words.data()), words.size());
    for (int i = 1; i < 20000; i++) k = sha256(k.data(), k.size());
    return k;
}

Bytes pack(Key const& key, Message const& m) {
    Bytes out{'H', 'V', 'B', '2', m.type};
    out.insert(out.end(), m.session.begin(), m.session.end());
    put(out, m.number);
    out.insert(out.end(), m.content.begin(), m.content.end());
    auto proof = hmac(key, out.data(), out.size());
    out.insert(out.end(), proof.begin(), proof.begin() + kProof);
    return out;
}

std::optional<Message> unpack(Key const& key, uint8_t const* d, size_t size) {
    if (size < kHead + kProof || size > 400 || std::memcmp(d, "HVB2", 4) != 0) return std::nullopt;
    size_t end = size - kProof;
    auto proof = hmac(key, d, end);
    int wrong = 0;
    for (size_t i = 0; i < kProof; i++) wrong |= proof[i] ^ d[end + i];
    if (wrong) return std::nullopt;
    Message m{static_cast<Type>(d[4]), {}, 0, Bytes(d + kHead, d + end)};
    std::copy(d + 5, d + 13, m.session.begin());
    std::memcpy(&m.number, d + 13, 4);
    return m;
}

Bytes write(Control const& c) {
    Bytes out{static_cast<uint8_t>(c.mode), c.buttons};
    put(out, c.stick.x), put(out, c.stick.y);
    for (auto const* p : {&c.body, &c.head, &c.left, &c.right})
        for (float v : {p->pos.x, p->pos.y, p->pos.z, p->rot.x, p->rot.y, p->rot.z, p->rot.w}) put(out, v);
    bool good = c.room.size() <= 12 && std::all_of(c.room.begin(), c.room.end(), [](char l) { return (l >= 'A' && l <= 'Z') || (l >= '0' && l <= '9'); });
    std::string room = good ? c.room : "";
    out.push_back(static_cast<uint8_t>(room.size()));
    out.insert(out.end(), room.begin(), room.end());
    return out;
}

void Link::close() {
    if (socket_ >= 0) closeSocket(socket_);
    socket_ = -1;
    found_ = false;
    heard_ = tried_ = -100;
}

void Link::receive(double now) {
    uint8_t data[512];
    for (int i = 0; i < 64; i++) {
        sockaddr_in from{};
        Length size = sizeof(from);
        auto n = recvfrom(socket_, reinterpret_cast<char*>(data), sizeof(data), 0, reinterpret_cast<sockaddr*>(&from), &size);
        if (n < 0) return;
        if (!atHome(from.sin_addr.s_addr)) continue;
        auto m = unpack(key_, data, static_cast<size_t>(n));
        if (!m) continue;
        if (m->type == kFind && !connected(now)) {
            if (!found_ || m->session != session_) last_ = 0;
            session_ = m->session, address_ = from.sin_addr.s_addr, to_ = from.sin_port;
            found_ = true, asked_ = now;
        } else if (m->type == kStatus && found_ && m->session == session_ && m->number > last_ && m->content.size() >= 9 && m->content.size() <= 40) {
            last_ = m->number, heard_ = now;
            report_.state = static_cast<State>(m->content[0]);
            uint32_t echo;
            std::memcpy(&report_.actor, &m->content[1], 4), std::memcpy(&echo, &m->content[5], 4);
            report_.room.assign(m->content.begin() + 9, m->content.end());
            for (auto const& s : times_)
                if (echo && s.number == echo && now - s.at < 1) delay_ += (static_cast<float>(now - s.at) / 2 - delay_) * 0.1f;
        }
    }
}

void Link::update(double now, double clock, Control const& c) {
    if (socket_ < 0) {
        if (now - tried_ < 5) return;
        tried_ = now;
#ifdef _WIN32
        static bool started = [] { WSADATA w; return WSAStartup(MAKEWORD(2, 2), &w) == 0; }();
        (void)started;
#endif
        socket_ = static_cast<intptr_t>(::socket(AF_INET, SOCK_DGRAM, 0));
        sockaddr_in here{};
        here.sin_family = AF_INET;
        here.sin_port = htons(port_);
        here.sin_addr.s_addr = htonl(INADDR_ANY);
        failed_ = socket_ < 0 || !dontWait(socket_) || bind(socket_, reinterpret_cast<sockaddr*>(&here), sizeof(here)) != 0;
        if (failed_) { close(); tried_ = now; return; }
    }
    receive(now);
    if (!found_ || now - std::max(heard_, asked_) > 5 || now - told_ < 1.0 / 100) return;
    if (!usable(c.body) || !usable(c.head) || !usable(c.left) || !usable(c.right)) return;
    told_ = now;
    sent_ = std::max(sent_ + 1, static_cast<uint32_t>(std::clamp((clock - 1767225600.0) * 100, 1.0, 4.2e9)));
    times_[next_++ % times_.size()] = {sent_, now};
    auto m = pack(key_, {kControl, session_, sent_, write(c)});
    sockaddr_in to{};
    to.sin_family = AF_INET, to.sin_port = to_, to.sin_addr.s_addr = address_;
    sendto(socket_, reinterpret_cast<char const*>(m.data()), static_cast<Length>(m.size()), 0, reinterpret_cast<sockaddr*>(&to), sizeof(to));
}

}
