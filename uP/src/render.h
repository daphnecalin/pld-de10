#ifndef RENDER_H_
#define RENDER_H_

#include "ssd1306.h"

#include "core/ui.h"

// 64px tall screen, 10px rows -> 6 rows, minus 1 for the title row
// Menu scrolls using this, so keep it in sync with the layout in render.cpp
constexpr uint8_t MENU_VISIBLE_ROWS = 5;

// draw the menu's current screen into the display's buffer
// main.cpp clears the display before and calls sendBuffer() after,
// so this only draws
void render_menu(pico_ssd1306::SSD1306 &display, const ui::Menu &menu);

#endif
