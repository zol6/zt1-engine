#pragma once
#include <SDL3/SDL.h>

namespace Management {
enum Layer { Overview, Routes, Move, Doors, Condition, FPS, Population, Count };
struct State {
  bool open = false, enabled[Count]{};
  int target = -1, gx = 0, gy = 0, selected = -1;
  int hoverX=-1,hoverY=-1;
  bool missingPath=false;
  Uint64 until = 0;
};
inline State state;
}
