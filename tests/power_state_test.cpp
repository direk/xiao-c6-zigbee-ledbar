#include <cassert>
#include <initializer_list>
#include "../firmware/xiao_ledbar/power_state.h"

int main() {
  using namespace PowerState;
  for (uint8_t behavior : {uint8_t(Off), uint8_t(On), uint8_t(Toggle), uint8_t(Previous)}) {
    for (bool on : {false, true}) {
      for (int level = 0; level <= 254; ++level) {
        Saved saved{behavior, on, uint8_t(level)};
        const auto restored = decode(encode(saved));
        assert(restored.behavior == behavior && restored.on == on && restored.level == level);
        const bool expected = behavior == On || (behavior == Previous && on) || (behavior == Toggle && !on);
        assert(bootOn(restored) == expected);
      }
    }
  }
  for (uint32_t invalid : {0UL, 0xA503FE00UL, 0xA500FF00UL, 0xA500FE02UL}) {
    const auto restored = decode(invalid);
    assert(restored.behavior == Off && !restored.on && restored.level == 254);
  }
}
