#pragma once
#include <stdint.h>

// This exact class is shared by the firmware and the host tests.
class LightLogic {
public:
  enum Sky { UNKNOWN, DAY, NIGHT };
  Sky sky = UNKNOWN;
  bool on = false;
  bool manual = false;
  bool onWhenDark = true;
  uint32_t confirmMs = 5000;
  bool confirming() const { return pending != UNKNOWN; }
  bool pendingDark() const { return pending == NIGHT; }
  uint32_t remainingMs(uint32_t now) const {
    if (!confirming()) return 0;
    uint32_t elapsed=(uint32_t)(now-since);
    return elapsed>=confirmMs?0:confirmMs-elapsed;
  }

  void command(bool value) { on = value; manual = true; }
  bool automaticValue() const { return sky != UNKNOWN && ((sky == NIGHT) == onWhenDark); }
  void automatic() { manual = false; on = automaticValue(); }

  void sampleDigital(bool dark, uint32_t now) {
    Sky next = dark ? NIGHT : DAY;
    if (next == sky) { pending = UNKNOWN; return; }
    if (pending != next) { pending = next; since = now; return; }
    if ((uint32_t)(now - since) < confirmMs) return;
    bool first = (sky == UNKNOWN);
    sky = next;
    pending = UNKNOWN;
    // A manual command made before the first valid reading is preserved.
    if (!first) manual = false;
    if (!manual) on = automaticValue();
  }
private:
  Sky pending = UNKNOWN;
  uint32_t since = 0;
};
