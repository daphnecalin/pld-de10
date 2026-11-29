#include "render.h"
#include "textRenderer/TextRenderer.h"

void render_menu(pico_ssd1306::SSD1306& display, const ui::Menu& menu) {
    drawText(&display, font_5x8, menu.title(), 0, 0);
    for (unsigned row = 0; row < menu.visible_rows(); ++row) {
        const unsigned item = menu.scroll() + row;
        if (item >= menu.item_count()) break;
        const int y = 12 + row * 10;
        if (item == menu.cursor()) drawText(&display, font_5x8, ">", 0, y);
        drawText(&display, font_5x8, menu.item_label(item), 8, y);
        if (const char* value = menu.item_value(item))
            drawText(&display, font_5x8, value, 74, y);
    }
}
