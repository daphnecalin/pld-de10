#include "render.h"

#include "textRenderer/TextRenderer.h"

// more docs: https://ssd1306.harbys.me/

void render_menu(pico_ssd1306::SSD1306 &display, const ui::Menu &menu)
{
  // TODO: draw the current screen
  //
  // custom screens (menu.current_kind() == ui::ScreenKind::Custom):
  //   switch on menu.current_screen() (ui::app::SCREEN_ANALYZE, ...) and call
  //   a dedicated draw function for that screen. nothing to draw yet
  //
  // list screens:
  //   - title row:   menu.title()
  //   - item rows:   i from menu.scroll() to menu.scroll() + menu.visible_rows(),
  //                  stopping at menu.item_count()
  //       label:     menu.item_label(i)
  //       value:     menu.item_value(i), only for settings (nullptr otherwise),
  //                  e.g. drawn right-aligned or after the label
  //   - cursor:      marker (e.g. ">") on the row where i == menu.cursor()
  //   - row y:       position on screen is (i - menu.scroll()), not i
  //
  // drawing: drawText(&display, font_5x8, text, x, y)
  //   font_5x8 is 5px wide + 1px spacing, so 21 characters fit across 128px

  (void)display;
  (void)menu;
}
