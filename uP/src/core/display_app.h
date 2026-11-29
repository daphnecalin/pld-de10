#pragma once

#include "menus.h"
#include "waveform.h"

namespace ui::app {

// Owns the registered screen for the lifetime of the menu.
class DisplayApp {
public:
    DisplayApp();
    DisplayApp(const DisplayApp&) = delete;
    DisplayApp& operator=(const DisplayApp&) = delete;

    void append(const packet::Packet& packet);
    void handle_input(Input input);
    bool dirty() const { return menu_.dirty(); }
    void draw(Canvas& canvas);

private:
    Settings settings_;
    WaveformScreen waveform_;
    Menu menu_;
};

} // namespace ui::app
