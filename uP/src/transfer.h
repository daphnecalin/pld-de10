#pragma once
#include "core/packet.h"

namespace transfer {
void spi_setup();
// Returns immediately when DATA_READY is low. Invalid frames are discarded.
std::optional<packet::Packet> poll_packet();
}
