#include "waveform.h"

#include <algorithm>

namespace ui::app {
namespace {
constexpr unsigned CIN_ID = 2;
constexpr int PLOT_X = 32;
constexpr int SAMPLE_WIDTH = (128 - PLOT_X) / WaveformScreen::CAPACITY;
constexpr int HIGH_Y = 22;
constexpr int LOW_Y = 40;
}

void WaveformScreen::append(const packet::Packet& packet) {
    Level level = Level::Unknown;
    for (unsigned i = 0; i < packet.signal_count; ++i) {
        const auto& signal = packet.signals[i];
        if (signal.id == CIN_ID && signal.width == 1) {
            level = (signal.value & 1) ? Level::High : Level::Low;
            break;
        }
    }
    if (count_ == CAPACITY) {
        std::move(samples_.begin() + 1, samples_.end(), samples_.begin());
        --count_;
    }
    samples_[count_++] = level;
}

void WaveformScreen::draw(Canvas& canvas) const {
    canvas.text(0, 0, "Analyze / Demo");
    canvas.text(0, 56, "Left: Back");
    if (count_ == 0) {
        canvas.text(0, 28, "Waiting for samples");
        return;
    }
    canvas.text(0, 28, "CIN");
    for (unsigned i = 0; i < count_; ++i) {
        const int x = PLOT_X + i * SAMPLE_WIDTH;
        if (samples_[i] == Level::Unknown) {
            canvas.text(x, 28, "?");
            continue;
        }
        const int y = samples_[i] == Level::High ? HIGH_Y : LOW_Y;
        if (i > 0 && samples_[i-1] != Level::Unknown && samples_[i-1] != samples_[i]) {
            canvas.line(x, HIGH_Y, x, LOW_Y);
        }
        canvas.line(x, y, x + SAMPLE_WIDTH - 1, y);
    }
}

void load_demo_capture(WaveformScreen& screen) {
    constexpr unsigned values[] = {0, 0, 1, 1, 0, 1, 0, 0};
    packet::Packet packet{};
    packet.signal_count = 1;
    for (unsigned value : values) {
        ++packet.sequence_number;
        packet.signals[0] = {CIN_ID, 1, value};
        screen.append(packet);
    }
}

} // namespace ui::app
