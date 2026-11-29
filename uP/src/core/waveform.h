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
    // True when a new observation changes the live view.
    bool append(const packet::Packet& packet);
    void draw(Canvas& canvas) const;
    bool handle_input(Input input) override;
    void on_exit() override;

private:
    struct History {
        std::array<packet::Packet, 32> packets{};
        unsigned next = 0;
        unsigned count = 0;
        const packet::Packet& at(unsigned i) const;
    };
    History live_, frozen_;
    bool held_ = false;
    bool trace_ = false;
    unsigned scale_ = 1;
    uint8_t selected_ = 2; // Prefer CIN in the RALU demo.

    const History& history() const { return held_ ? frozen_ : live_; }
    // Sorted IDs observed anywhere in the active history.
    unsigned channels(std::array<uint8_t, 256>& ids) const;
    unsigned selection(const std::array<uint8_t, 256>& ids, unsigned count) const;
};

} // namespace ui::app
