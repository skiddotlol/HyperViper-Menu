#include "fake_bot.hpp"
#ifdef _WIN32
#include <winsock2.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

FakeBot::FakeBot(char const* code, uint8_t id) : key(botlink::keyOf(code)) {
    session.fill(id);
#ifdef _WIN32
    WSADATA w; WSAStartup(MAKEWORD(2, 2), &w);
#endif
    socket_ = static_cast<intptr_t>(::socket(AF_INET, SOCK_DGRAM, 0));
#ifdef _WIN32
    u_long on = 1; ioctlsocket(static_cast<SOCKET>(socket_), FIONBIO, &on);
#else
    fcntl(static_cast<int>(socket_), F_SETFL, O_NONBLOCK);
#endif
}
FakeBot::~FakeBot() {
#ifdef _WIN32
    closesocket(static_cast<SOCKET>(socket_));
#else
    ::close(static_cast<int>(socket_));
#endif
}
void FakeBot::sendRaw(botlink::Bytes const& m) {
    sockaddr_in to{};
    to.sin_family = AF_INET, to.sin_port = htons(botlink::kPort), to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    sendto(socket_, reinterpret_cast<char const*>(m.data()), static_cast<int>(m.size()), 0, reinterpret_cast<sockaddr*>(&to), sizeof(to));
}
void FakeBot::send(botlink::Type type, uint32_t number, botlink::Bytes content) { sendRaw(botlink::pack(key, {type, session, number, std::move(content)})); }
std::vector<botlink::Message> FakeBot::take() {
    std::vector<botlink::Message> all;
    uint8_t d[600];
    for (;;) {
        auto n = recv(socket_, reinterpret_cast<char*>(d), sizeof(d), 0);
#ifdef _WIN32
        if (n < 0 && WSAGetLastError() == WSAECONNRESET) continue;
#endif
        if (n < 0) return all;
        if (auto m = botlink::unpack(key, d, static_cast<size_t>(n))) all.push_back(*m);
    }
}
