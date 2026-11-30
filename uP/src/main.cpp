// Created: 10/24/26
// Updated: 11/28/26
#include "hardware/i2c.h"
#include "pico/binary_info.h"
#include "pico/stdlib.h"
#include <pico/time.h>
#include <cstdio>

#include "peripheral.h"
#include "render.h"
#include "transfer.h"
#include "core/packet.h"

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
  hw::btn_id btn;
  ui::Input input;
};

/* *********************  Type Definitions  ************************/

/* *********************  Global Variables  ************************/

// when the 6-button board arrives, add rows mapping confirm/back
// to ui::Input::Select / ui::Input::Back
constexpr ButtonMap BUTTONS[] = {
    {hw::BTN_UP, ui::Input::Up},
    {hw::BTN_DOWN, ui::Input::Down},
    {hw::BTN_LEFT, ui::Input::Left},
    {hw::BTN_RIGHT, ui::Input::Right},
};

namespace
{
  packet::Packet latest_packet{};
  bool have_packet = false;
  transfer::CommandStatus latest_command_status = transfer::CommandStatus::None;

  char input_line[48]{};
  size_t input_length = 0;
}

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

namespace
{
  uint8_t control_width(uint8_t id)
  {
    switch (id)
    {
    case 1:
    case 2:
      return 1;
    case 4:
      return 4;
    case 5:
    case 6:
      return 2;
    case 7:
      return 3;
    default:
      return 0;
    }
  }

  void handle_console_line(char *line)
  {
    unsigned id = 0;
    unsigned value = 0;
    if (std::sscanf(line, "set %u %x", &id, &value) == 2)
    {
      const uint8_t width = control_width(static_cast<uint8_t>(id));
      if (width == 0)
      {
        std::printf("Writable IDs: 1, 2, 4, 5, 6, 7\n");
        return;
      }
      latest_command_status = transfer::set_control(static_cast<uint8_t>(id), width, value);
      const bool ok = latest_command_status == transfer::CommandStatus::Ok;
      std::printf("set id=%u value=0x%X: %s (status %u)\n", id, value,
                  ok ? "OK" : "FAILED", static_cast<unsigned>(latest_command_status));
    }
    else if (std::sscanf(line, "clear %u", &id) == 1)
    {
      const uint8_t width = control_width(static_cast<uint8_t>(id));
      if (width == 0)
      {
        std::printf("Writable IDs: 1, 2, 4, 5, 6, 7\n");
        return;
      }
      latest_command_status = transfer::clear_control_override(static_cast<uint8_t>(id), width);
      const bool ok = latest_command_status == transfer::CommandStatus::Ok;
      std::printf("clear id=%u: %s\n", id, ok ? "OK" : "FAILED");
    }
    else
    {
      std::printf("Commands: set <id> <hex-value>, clear <id>\n");
    }
  }

  // Poll the PLD for a new telemetry frame and store it if valid.
  // Returns true when latest_packet was updated.
  bool poll_telemetry(void)
  {
    if (!gpio_get(PLD_DATA_READY_PIN))
      return false;

    const packet::Frame frame = transfer::spi_receive();
    const auto parsed = packet::Packet::parse(frame);
    if (parsed)
    {
      latest_packet = *parsed;
      have_packet = true;
      return true;
    }
    std::printf("Received invalid telemetry frame\n");
    return false;
  }

  // Non-blocking read of the USB console; dispatches complete lines.
  void poll_console(void)
  {
    const int ch = getchar_timeout_us(0);
    if (ch == '\r' || ch == '\n')
    {
      if (input_length != 0)
      {
        input_line[input_length] = '\0';
        handle_console_line(input_line);
        input_length = 0;
      }
    }
    else if (ch >= 0 && input_length < sizeof(input_line) - 1)
    {
      input_line[input_length++] = static_cast<char>(ch);
    }
  }
}

/* *********************  Functions  ************************/

/* *********************  Program Code  ************************/

namespace
{
  class DisplayCanvas final : public ui::app::Canvas
  {
  public:
    explicit DisplayCanvas(pico_ssd1306::SSD1306 &display) : display_(display) {}

    void text(int x, int y, const char *label) override
    {
      drawText(&display_, font_5x8, label, x, y);
    }
    void line(int x0, int y0, int x1, int y1) override
    {
      drawLine(&display_, x0, y0, x1, y1);
    }

  private:
    pico_ssd1306::SSD1306 &display_;
  };
}

int main(void)
{
  // also calls transfer::spi_setup()
  hw::peripheral_init();

  pico_ssd1306::SSD1306 display =
      pico_ssd1306::SSD1306(hw::I2C_PORT, 0x3C, pico_ssd1306::Size::W128xH64);

  DisplayCanvas canvas(display);
  static ui::app::WaveformScreen waveform;

  std::printf("RALU backpack ready\n");
  std::printf("Commands: set <id> <hex-value>, clear <id>\n");
  std::printf("Writable IDs: 1=S_L, 2=CIN, 4=Input, 5=MSA, 6=MSB, 7=MSC\n");

  ui::Settings settings;
  ui::Menu menu(ui::app::SCREENS, ui::app::SCREEN_COUNT, ui::app::SCREEN_MAIN,
                settings, MENU_VISIBLE_ROWS);

  menu.register_custom(ui::app::SCREEN_ANALYZE, &waveform);
  uint64_t next_refresh_us = 0;
  while (true)
  {
    if (poll_telemetry())
    {
      if (waveform.append(latest_packet) && menu.current_screen() == ui::app::SCREEN_ANALYZE)
        menu.mark_dirty();
    }
    poll_console();

    for (const ButtonMap &b : BUTTONS)
    {
      if (hw::btn_pressed(b.btn))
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
