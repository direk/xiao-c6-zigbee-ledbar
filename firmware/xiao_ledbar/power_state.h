#pragma once
#include <stdint.h>

namespace PowerState {
enum Behavior : uint8_t { Off = 0, On = 1, Toggle = 2, Previous = 255 };
struct Saved {
  uint8_t behavior;
  bool on;
  uint8_t level;
};
constexpr bool valid(uint8_t behavior) {
  return behavior == Off || behavior == On || behavior == Toggle || behavior == Previous;
}
constexpr bool bootOn(Saved saved) {
  return saved.behavior == On || (saved.behavior == Toggle && !saved.on) ||
         (saved.behavior == Previous && saved.on);
}
// Store one atomic NVS value, with a format marker to reject corrupt/old data.
constexpr uint32_t encode(Saved saved) {
  return 0xA5000000UL | (uint32_t(saved.behavior) << 16) |
         (uint32_t(saved.level) << 8) | uint32_t(saved.on);
}
constexpr Saved decode(uint32_t value) {
  return (value >> 24) == 0xA5 && valid(uint8_t(value >> 16)) &&
         uint8_t(value >> 8) <= 254 && uint8_t(value) <= 1
      ? Saved{uint8_t(value >> 16), bool(value & 1), uint8_t(value >> 8)}
      : Saved{Off, false, 254};
}
}
