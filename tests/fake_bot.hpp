#pragma once
#include "bot_link.hpp"

class FakeBot {
public:
    FakeBot(char const* code, uint8_t id);
    ~FakeBot();
    void send(botlink::Type type, uint32_t number, botlink::Bytes content = {});
    void sendRaw(botlink::Bytes const& m);
    std::vector<botlink::Message> take();
    botlink::Key key;
    botlink::Session session{};
private:
    intptr_t socket_;
};
