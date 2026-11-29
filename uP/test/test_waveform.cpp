#include "display_app.h"
#include "doctest.h"

#include <algorithm>
#include <array>
#include <string>
#include <vector>

namespace {
struct TestCanvas : ui::app::Canvas {
    std::vector<std::string> labels;
    std::array<std::array<bool, 128>, 64> pixels{};

    void text(int x, int y, const char* label) override {
        REQUIRE(x >= 0);
        REQUIRE(x + 5 * std::string(label).size() <= 128);
        REQUIRE(y >= 0);
        REQUIRE(y + 8 <= 64);
        labels.emplace_back(label);
    }
    void line(int x0, int y0, int x1, int y1) override {
        REQUIRE(x0 >= 0);
        REQUIRE(x1 < 128);
        REQUIRE(y0 >= 0);
        REQUIRE(y1 < 64);
        REQUIRE(x0 <= x1);
        REQUIRE(y0 <= y1);
        REQUIRE((x0 == x1 || y0 == y1));
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                pixels[y][x] = true;
    }
};
}

namespace {
TestCanvas draw(ui::app::DisplayApp& app) {
    TestCanvas c;
    app.draw(c);
    return c;
}
bool has(const TestCanvas& c, const char* text) {
    return std::find(c.labels.begin(), c.labels.end(), text) != c.labels.end();
}
packet::Packet sample(uint16_t seq) {
    packet::Packet p{};
    p.sequence_number = seq;
    p.signal_count = 2;
    p.signals[0] = {8, 4, seq >= 6 ? 10u : 3u};
    p.signals[1] = {2, 1, seq >= 5 ? 1u : 0u};
    return p;
}
}

TEST_CASE("Hold compares CIN and reg_a across a live buffer rollover") {
    using ui::Input;
    ui::app::DisplayApp app;
    draw(app);
    for (uint16_t i = 1; i <= 8; ++i) app.append(sample(i));
    CHECK_FALSE(app.dirty()); // acquisition on Main is independent of refresh
    app.handle_input(Input::Right);
    REQUIRE(has(draw(app), "Signals / LIVE"));
    app.handle_input(Input::Right);
    auto cin = draw(app);
    REQUIRE(has(cin, "LIVE 1 samp/div #8"));
    CHECK(cin.pixels[35][64]); // sample 5 edge
    CHECK(cin.pixels[43][63]);
    CHECK(cin.pixels[28][65]);

    app.handle_input(Input::Right);
    draw(app);
    for (uint16_t i = 9; i <= 48; ++i) app.append(sample(i));
    CHECK_FALSE(app.dirty());
    app.handle_input(Input::Left);
    CHECK(has(draw(app), "Signals / HOLD"));
    app.handle_input(Input::Down);
    app.handle_input(Input::Right);
    const auto bus = draw(app);
    CHECK(has(bus, "HOLD 1 samp/div #8"));
    CHECK(has(bus, "reg_a  A"));
    CHECK(has(bus, "3"));
    CHECK(has(bus, "A"));
    CHECK(bus.pixels[35][80]); // sample 6 boundary
    CHECK_FALSE(bus.pixels[35][79]);
    app.handle_input(Input::Down);
    CHECK(draw(app).pixels[35][40]); // same transition at twice the scale
    app.handle_input(Input::Down);
    CHECK(has(draw(app), "HOLD 4 samp/div #8"));
    app.handle_input(Input::Right);
    CHECK(has(draw(app), "LIVE 4 samp/div #48"));
    app.handle_input(Input::Left);
    app.handle_input(Input::Left);
    CHECK(has(draw(app), "Main"));
}

TEST_CASE("Absent signals, unknown IDs, sequence rollover, gaps and retries") {
    using ui::Input;
    ui::app::DisplayApp app;
    app.handle_input(Input::Right);
    CHECK(has(draw(app), "Waiting for signals"));
    app.append(sample(65535));
    auto missing = sample(0);
    missing.signals[1] = {42, 1, 0};
    app.append(missing);
    CHECK(has(draw(app), "ID 42"));
    app.handle_input(Input::Right);
    CHECK(has(draw(app), "CIN  ?"));
    app.append(sample(0));
    CHECK_FALSE(app.dirty());
    app.append(sample(3));
    auto trace = draw(app);
    CHECK(trace.pixels[35][16]); // absent CIN
    CHECK_FALSE(trace.pixels[21][16]); // wrap is contiguous
    CHECK(trace.pixels[21][32]); // visible sequence discontinuity
    CHECK_FALSE(trace.pixels[35][32]); // no invented CIN edge
}
