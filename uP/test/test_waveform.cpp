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

TEST_CASE("Main -> Analyze draws the known CIN trace -> Left restores Main") {
    ui::app::DisplayApp app;
    TestCanvas main;
    REQUIRE(app.dirty());
    app.draw(main);
    const std::vector<std::string> main_labels{"Main", ">", "Analyze", "Settings"};
    CHECK(main.labels == main_labels);
    CHECK_FALSE(app.dirty());

    for (int visit = 0; visit < 2; ++visit) {
        app.handle_input(ui::Input::Right);
        REQUIRE(app.dirty());
        TestCanvas analyze;
        app.draw(analyze);
        const std::vector<std::string> analyze_labels{"Analyze / Demo", "Left: Back", "CIN"};
        CHECK(analyze.labels == analyze_labels);
        decltype(analyze.pixels) expected{};
        for (int x = 32; x < 128; ++x) {
            const bool high = (x >= 56 && x < 80) || (x >= 92 && x < 104);
            expected[high ? 22 : 40][x] = true;
        }
        for (int edge : {56, 80, 92, 104})
            for (int y = 22; y <= 40; ++y)
                expected[y][edge] = true;
        CHECK(analyze.pixels == expected);
        CHECK_FALSE(app.dirty());

        app.handle_input(ui::Input::Left);
        REQUIRE(app.dirty());
        TestCanvas back;
        app.draw(back);
        CHECK(back.labels == main.labels);
        CHECK(back.pixels == main.pixels);
    }
}

TEST_CASE("The waveform represents missing CIN as unknown and scrolls out the oldest sample") {
    ui::app::WaveformScreen screen;
    TestCanvas empty;
    screen.draw(empty);
    CHECK(std::count(empty.labels.begin(), empty.labels.end(), "Waiting for samples") == 1);

    packet::Packet packet{};
    packet.signal_count = 2;
    packet.signals[0] = {3, 1, 1};
    packet.signals[1] = {2, 1, 0};
    screen.append(packet);
    packet.signal_count = 1; // Only COUT survives in this snapshot.
    screen.append(packet);
    packet.signal_count = 2;
    packet.signals[1].value = 1;
    for (unsigned i = 0; i < 7; ++i) screen.append(packet);

    TestCanvas capture;
    screen.draw(capture);
    CHECK(std::count(capture.labels.begin(), capture.labels.end(), "?") == 1);
    CHECK_FALSE(capture.pixels[22][32]);
    CHECK_FALSE(capture.pixels[40][32]);
    CHECK_FALSE(capture.pixels[30][44]); // No fabricated edge across the gap.
    CHECK(capture.pixels[22][44]);
    CHECK(capture.pixels[22][127]);
}
