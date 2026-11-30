#include "lamp.h"

void Lamp::glow(int ms) { level_ = ms; }

void Lamp::glow(int ms, int times) {
  auto once = [this, ms] { glow(ms); };
  for (int i = 0; i < times; ++i) {
    once();
  }
}

bool Lamp::event(int e) {
  glow(e);
  return true;
}
