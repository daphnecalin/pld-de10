#include "display_app.h"

namespace ui::app {

DisplayApp::DisplayApp() : menu_(SCREENS, SCREEN_COUNT, SCREEN_MAIN, settings_, 5) {

    menu_.register_custom(SCREEN_ANALYZE, &waveform_);
}

void DisplayApp::append(const packet::Packet& packet) {
    if (waveform_.append(packet) && menu_.current_screen() == SCREEN_ANALYZE) menu_.mark_dirty();
}

void DisplayApp::handle_input(Input input) {
    const Event event = menu_.handle_input(input);
    if (event.type == EventType::Action && event.id == ACTION_RESET_SETTINGS) {
        settings_.reset_defaults();
        menu_.mark_dirty();
    }
}

void DisplayApp::draw(Canvas& canvas) {
    if (menu_.current_screen() == SCREEN_ANALYZE) {
        waveform_.draw(canvas);
    } else {
        canvas.text(0, 0, menu_.title());
        for (unsigned row = 0; row < menu_.visible_rows(); ++row) {
            const unsigned item = menu_.scroll() + row;
            if (item >= menu_.item_count()) break;
            const int y = 12 + row * 10;
            if (item == menu_.cursor()) canvas.text(0, y, ">");
            canvas.text(8, y, menu_.item_label(item));
            if (const char* value = menu_.item_value(item)) canvas.text(74, y, value);
        }
    }
    menu_.clear_dirty();
}

} // namespace ui::app
