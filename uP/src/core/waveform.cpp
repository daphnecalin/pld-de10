#include "waveform.h"

#include <algorithm>
#include <cstdio>

namespace ui::app {
namespace {
constexpr const char* names[] = {
    "lab_clk", "S_L", "CIN", "COUT", "input_data", "msa", "msb",
    "msc", "reg_a", "reg_b", "output_data", "a_and_b", "a_or_b", "a_plus_b"
};

const char* name(unsigned id, char (&fallback)[16]) {
    if (id < sizeof(names) / sizeof(names[0])) return names[id];
    std::snprintf(fallback, sizeof(fallback), "ID %u", id);
    return fallback;
}

const packet::Signal* find_signal(const packet::Packet& packet, unsigned id) {
    for (unsigned i = 0; i < packet.signal_count; ++i)
        if (packet.signals[i].id == id) return &packet.signals[i];
    return nullptr;
}
}

const packet::Packet& WaveformScreen::History::at(unsigned i) const {
    return packets[(next + packets.size() - count + i) % packets.size()];
}

bool WaveformScreen::append(const packet::Packet& packet) {
    if (packet.signal_count > packet.signals.size()) return false;
    if (live_.count && live_.at(live_.count - 1).sequence_number == packet.sequence_number)
        return false;
    live_.packets[live_.next] = packet;
    live_.next = (live_.next + 1) % live_.packets.size();
    if (live_.count < live_.packets.size()) ++live_.count;
    return !held_;
}

unsigned WaveformScreen::channels(std::array<uint8_t, 256>& ids) const {
    std::array<bool, 256> seen{};
    for (unsigned i = 0; i < history().count; ++i) {
        const auto& p = history().at(i);
        for (unsigned j = 0; j < p.signal_count; ++j) seen[p.signals[j].id] = true;
    }
    unsigned count = 0;
    for (unsigned id = 0; id < seen.size(); ++id)
        if (seen[id]) ids[count++] = static_cast<uint8_t>(id);
    return count;
}

unsigned WaveformScreen::selection(const std::array<uint8_t, 256>& ids, unsigned count) const {
    for (unsigned i = 0; i < count; ++i)
        if (ids[i] == selected_) return i;
    return 0;
}

bool WaveformScreen::handle_input(Input input) {
    if (input == Input::Left || input == Input::Back) {
        if (!trace_) return false;
        trace_ = false;
        return true;
    }
    if (trace_) {
        if (input == Input::Right || input == Input::Select) {
            if (!held_) frozen_ = live_;
            held_ = !held_;
        } else if (input == Input::Up) {
            scale_ = std::max(1u, scale_ / 2);
        } else if (input == Input::Down) {
            scale_ = std::min(4u, scale_ * 2);
        }
        return true;
    }
    std::array<uint8_t, 256> ids;
    const unsigned count = channels(ids);
    if (!count) return false;
    unsigned i = selection(ids, count);
    if (input == Input::Up) i = (i + count - 1) % count;
    if (input == Input::Down) i = (i + 1) % count;
    selected_ = ids[i];
    trace_ = input == Input::Right || input == Input::Select;
    return true;
}

void WaveformScreen::on_exit() {
    trace_ = false;
    held_ = false;
}

void WaveformScreen::draw(Canvas& canvas) const {
    char label[32], fallback[16];
    const History& h = history();
    if (!trace_) {
        canvas.text(0, 0, held_ ? "Signals / HOLD" : "Signals / LIVE");
        std::array<uint8_t, 256> ids;
        const unsigned count = channels(ids);
        if (!count) { canvas.text(0, 24, "Waiting for signals"); return; }
        const unsigned cursor = selection(ids, count);
        const unsigned first = cursor / 5 * 5;
        for (unsigned i = first; i < std::min(first + 5, count); ++i) {
            const int y = 13 + 10 * (i - first);
            if (i == cursor) canvas.text(0, y, ">");
            canvas.text(8, y, name(ids[i], fallback));
        }
        return;
    }

    const auto& newest = h.at(h.count - 1);
    const auto* current = find_signal(newest, selected_);
    if (current)
        std::snprintf(label, sizeof(label), "%s  %lX", name(selected_, fallback),
                      static_cast<unsigned long>(current->value));
    else
        std::snprintf(label, sizeof(label), "%s  ?", name(selected_, fallback));
    canvas.text(0, 0, label);
    const unsigned visible = std::min(h.count, 8 * scale_);
    const unsigned first = h.count - visible;
    const int step = 16 / scale_;
    std::snprintf(label, sizeof(label), "%s %u samp/div #%u", held_ ? "HOLD" : "LIVE", scale_,
                  static_cast<unsigned>(h.at(h.count - 1).sequence_number));
    canvas.text(0, 11, label);
    // Eight divisions. Plot from left to right in capture order.
    for (int x = 0; x < 128; x += 16) canvas.line(x, 48, x, 50);
    canvas.text(0, 55, held_ ? "Right: live  Left: list" : "Right: hold  Left: list");
    for (unsigned i = 0; i < visible;) {
        const auto& p = h.at(first + i);
        const auto* s = find_signal(p, selected_);
        const int x = i * step;
        bool contiguous = i && static_cast<uint16_t>(h.at(first+i-1).sequence_number + 1) == p.sequence_number;
        if (i && !contiguous) canvas.line(x, 21, x, 24);
        if (!s) { canvas.line(x, 35, x + 1, 35); ++i; continue; }
        if (s->width == 1) {
            const int y = (s->value & 1) ? 28 : 43;
            const auto* prev = contiguous ? find_signal(h.at(first+i-1), selected_) : nullptr;
            if (prev && prev->width == 1 && ((prev->value ^ s->value) & 1))
                canvas.line(x, 28, x, 43);
            canvas.line(x, y, x + step - 1, y);
            ++i;
            continue;
        }
        unsigned end = i + 1;
        while (end < visible) {
            const auto& next = h.at(first + end);
            const auto* other = find_signal(next, selected_);
            if (!other || other->width != s->width || other->value != s->value ||
                static_cast<uint16_t>(h.at(first+end-1).sequence_number + 1) != next.sequence_number) break;
            ++end;
        }
        const int right = end * step - 1;
        canvas.line(x, 27, right, 27);
        canvas.line(x, 44, right, 44);
        canvas.line(x, 27, x, 44);
        const int digits = std::snprintf(label, sizeof(label), "%lX", static_cast<unsigned long>(s->value));
        if (digits * 5 + 1 <= right - x + 1) canvas.text(x + 1, 32, label);
        i = end;
    }
}
} // namespace ui::app
