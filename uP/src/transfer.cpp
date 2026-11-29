#include "transfer.h"
#include "hardware/spi.h"
#include "pico/stdlib.h"

namespace transfer {
namespace {
// Same SPI0 telemetry wiring and mode as the transfer firmware on main.
constexpr unsigned miso = 16, cs = 17, sck = 18, mosi = 19, ready = 20;
}
void spi_setup() {
    gpio_init(cs);
    gpio_put(cs, 1);
    gpio_set_dir(cs, GPIO_OUT);
    spi_init(spi0, 1000000);
    spi_set_format(spi0, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
    gpio_set_function(miso, GPIO_FUNC_SPI);
    gpio_set_function(sck, GPIO_FUNC_SPI);
    gpio_set_function(mosi, GPIO_FUNC_SPI);
    gpio_init(ready);
    gpio_set_dir(ready, GPIO_IN);
    gpio_pull_down(ready);
}

std::optional<packet::Packet> poll_packet() {
    if (!gpio_get(ready)) return std::nullopt;
    packet::Frame frame{};
    gpio_put(cs, 0);
    sleep_us(2);
    const int received = spi_read_blocking(spi0, 0, frame.data(), frame.size());
    sleep_us(2);
    gpio_put(cs, 1);
    sleep_us(5);
    if (received != static_cast<int>(frame.size())) return std::nullopt;
    return packet::Packet::parse(frame);
}
}
