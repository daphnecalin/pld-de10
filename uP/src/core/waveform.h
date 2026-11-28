#pragma once

#include "custom_screen.h"
#include "packet.h"

namespace ui::app {

// Drawing operations used by the 128 x 64 UI. The board adapter owns the display.
class Canvas {
public:
    virtual ~Canvas() = default;
    virtual void text(int x, int y, const char* label) = 0;
    virtual void line(int x0, int y0, int x1, int y1) = 0;
};

class WaveformScreen final : public CustomScreen {
public:
    static constexpr unsigned CAPACITY = 8;
    void append(const packet::Packet& packet);
    void draw(Canvas& canvas) const;
    bool handle_input(Input) override { return false; } // Left/Back belongs to Menu.

private:
    enum class Level { Low, High, Unknown };
    std::array<Level, CAPACITY> samples_{};
    unsigned count_ = 0;
};

void load_demo_capture(WaveformScreen& screen);

} // namespace ui::app
