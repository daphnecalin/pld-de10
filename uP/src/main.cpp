// Created: 10/24/26
// Updated: 11/28/26
#include "hardware/i2c.h"
#include "pico/binary_info.h"
#include "pico/stdlib.h"
#include <pico/time.h>
#include <stdio.h>

#include "peripheral.h"
#include "render.h"
#include "transfer.h"

#include "core/menus.h"
#include "core/settings.h"
#include "core/ui.h"

#include "core/waveform.h"
#include "shapeRenderer/ShapeRenderer.h"
#include "ssd1306.h"

// more docs: https://ssd1306.harbys.me/

/* *********************  Type Definitions  ************************/

// physical button -> abstract menu input
struct ButtonMap
{
  button_id btn;
  ui::Input input;
};

/* *********************  Type Definitions  ************************/

/* *********************  Global Variables  ************************/

// when the 6-button board arrives, add rows mapping confirm/back
// to ui::Input::Select / ui::Input::Back
constexpr ButtonMap BUTTONS[] = {
    {BTN_UP, ui::Input::Up},
    {BTN_DOWN, ui::Input::Down},
    {BTN_LEFT, ui::Input::Left},
    {BTN_RIGHT, ui::Input::Right},
};

/* *********************  Global Variables  ************************/

/* *********************  Functions  ************************/

// act on events the menu can't handle itself
static void handle_event(ui::Event ev, ui::Settings &settings, ui::Menu &menu)
{
  switch (ev.type)
  {
  case ui::EventType::None:
    break;

  case ui::EventType::Action:
    if (ev.id == ui::app::ACTION_RESET_SETTINGS)
    {
      settings.reset_defaults();
      menu.mark_dirty(); // setting values on screen changed
    }
    break;

  case ui::EventType::SettingChanged:
    // TODO: push the new config to the FPGA once that exists
    break;
  }
}

/* *********************  Functions  ************************/

/* *********************  Program Code  ************************/

namespace {
class DisplayCanvas final : public ui::app::Canvas {
public:
    explicit DisplayCanvas(pico_ssd1306::SSD1306& display) : display_(display) {}

    void text(int x, int y, const char* label) override {
        drawText(&display_, font_5x8, label, x, y);
    }
    void line(int x0, int y0, int x1, int y1) override {
        drawLine(&display_, x0, y0, x1, y1);
    }

private:
    pico_ssd1306::SSD1306& display_;
};
}

int main(void)
{
  peripheral_init();

  pico_ssd1306::SSD1306 display =
      pico_ssd1306::SSD1306(I2C_PORT, 0x3C, pico_ssd1306::Size::W128xH64);

  DisplayCanvas canvas(display);
  static ui::app::WaveformScreen waveform;
  transfer::spi_setup();

  ui::Settings settings;
  ui::Menu menu(ui::app::SCREENS, ui::app::SCREEN_COUNT, ui::app::SCREEN_MAIN,
                settings, MENU_VISIBLE_ROWS);

  menu.register_custom(ui::app::SCREEN_ANALYZE, &waveform);
  uint64_t next_refresh_us = 0;
  while (true)
  {
    if (const auto packet = transfer::poll_packet()) {
      if (waveform.append(*packet) && menu.current_screen() == ui::app::SCREEN_ANALYZE)
        menu.mark_dirty();
    }
    for (const ButtonMap &b : BUTTONS)
    {
      if (button_pressed(b.btn))
      {
        handle_event(menu.handle_input(b.input), settings, menu);
      }
    }

    // only redraw when something changed
    if (menu.dirty() && time_us_64() >= next_refresh_us)
    {
      display.clear();
      if (menu.current_screen() == ui::app::SCREEN_ANALYZE)
        waveform.draw(canvas);
      else
        render_menu(display, menu);
      display.sendBuffer();
      next_refresh_us = time_us_64() + 75000;
      menu.clear_dirty();
    }
  }
}

/* *********************  Program Code  ************************/
