#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

#include "../../src/bot_link.hpp"

int main(int argc, char** argv) {
    if (argc < 4) return 9;
    botlink::Link link(argv[1], static_cast<uint16_t>(std::atoi(argv[2])));
    botlink::Control c;
    c.mode = botlink::Mode::Drive, c.buttons = botlink::kJump | botlink::kCome, c.stick = {0.5f, -0.25f}, c.room = "MYROOM7";
    c.body = {{1, 2, 3}, yaw(0.5f)}, c.head = {{1, 2.1f, 3}, yaw(1)}, c.left = {{0.5f, 2, 3}, {}}, c.right = {{1.5f, 2, 3.25f}, {0, 0, 1, 0}};
    using namespace std::chrono;
    auto start = steady_clock::now();
    int heard = 0;
    for (double t = 0; t < std::atof(argv[3]); t = duration<double>(steady_clock::now() - start).count()) {
        link.update(t, duration<double>(system_clock::now().time_since_epoch()).count(), c);
        if (link.state(t) == botlink::kReady && link.report().actor == 12 && link.report().room == "MYROOM7") heard++;
        std::this_thread::sleep_for(milliseconds(14));
    }
    if (heard) std::printf("it takes %.0f ms to the DLL\n", link.delay() * 1000);
    return heard > 20 && link.delay() > 0.001f && link.delay() < 0.1f ? 0 : 1;
}
