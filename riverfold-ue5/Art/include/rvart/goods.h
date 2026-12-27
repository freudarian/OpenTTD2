// Riverfold: how goods look on trucks and wagons.
#pragma once
#include <cstdint>

namespace rv::art {

/** In the order of rv::CargoLook. */
enum class Goods : uint8_t { People, Bags, Heap, Logs, Stack, Sacks, Animals, Tank, Crates, Containers, Rolls, Safe };

} // namespace rv::art
