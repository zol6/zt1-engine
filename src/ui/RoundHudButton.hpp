#pragma once
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>

// Raised green rim with a recessed brass face, lit from the upper right.
template<class Fill>
inline void drawRoundHudButton(SDL_Rect b, bool active, bool hover, bool disabled, Fill fill) {
  const int cx=b.x+b.w/2, cy=b.y+b.h/2, radius=(std::min(b.w,b.h)-1)/2;
  auto disc=[&](int r, int dy, SDL_Color top, SDL_Color bottom) {
    for(int y=-r;y<=r;++y) {
      int x=int(std::sqrt(double(r*r+r)-y*y));
      auto shade=[&](int a,int z){return Uint8(a+(z-a)*(y+r)/(2*r));};
      fill({cx-x,cy+dy+y,2*x+1,1},
           SDL_Color{shade(top.r,bottom.r),shade(top.g,bottom.g),shade(top.b,bottom.b),255});
    }
  };
  disc(radius,1,{26,40,29,255},{13,23,17,255});
  disc(radius,0,{103,141,96,255},{32,52,36,255});
  disc(radius-1,0,{48,81,57,255},{50,70,43,255});
  disc(radius-2,0,{23,35,23,255},{116,128,78,255});
  if(disabled) disc(radius-3,0,{192,194,172,255},{77,82,72,255});
  else if(active) disc(radius-3,0,{140,90,25,255},{255,224,112,255});
  else disc(radius-3,0,hover?SDL_Color{255,255,194,255}:SDL_Color{255,222,128,255},
                        hover?SDL_Color{211,150,50,255}:SDL_Color{124,84,29,255});
}
