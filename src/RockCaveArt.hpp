#pragma once
#include "RockCaves.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace RockCaves {
// Original isometric stonework. Local x runs along the facade, y points
// out of the entrance. Four views share the same mesh and rock strata.
struct Point { float x, y, z; };
struct Pixel { float x, y, depth; };
struct Painter {
  static constexpr int W = 240, H = 168, anchor = 108;
  const Spec &spec;
  int turn;
  SDL_Surface *surface;
  std::vector<float> depth = std::vector<float>(W * H, -100.f);
  static unsigned hash(unsigned v) {
    v ^= v >> 16; v *= 0x7feb352d; v ^= v >> 15; v *= 0x846ca68b;
    return v ^ (v >> 16);
  }
  Pixel project(Point p) const {
    float u = p.y, v = -p.x;
    for (int i = 0; i < turn; ++i) { float old = u; u = -v; v = old; }
    return {W/2 + 32*(u-v), anchor + 16*(u+v) - 40*p.z, u+v+p.z};
  }
  void triangle(Point a, Point b, Point c, int seed, bool mouth) {
    Pixel A = project(a), B = project(b), C = project(c);
    float dx = B.x-A.x, dy = B.y-A.y, ex = C.x-A.x, ey = C.y-A.y;
    float det = dx*ey-dy*ex;
    if (std::abs(det) < .001f) return;
    int x0 = std::max(0, int(std::min({A.x,B.x,C.x})));
    int x1 = std::min(W-1, int(std::max({A.x,B.x,C.x})));
    int y0 = std::max(0, int(std::min({A.y,B.y,C.y})));
    int y1 = std::min(H-1, int(std::max({A.y,B.y,C.y})));
    Point p{b.x-a.x,b.y-a.y,b.z-a.z}, q{c.x-a.x,c.y-a.y,c.z-a.z};
    float nx = p.y*q.z-p.z*q.y, ny = p.z*q.x-p.x*q.z, nz = p.x*q.y-p.y*q.x;
    float norm = std::sqrt(nx*nx+ny*ny+nz*nz);
    float slope = nz/norm;
    float light = std::clamp(.65f*slope + .108f*det/(1280.f*norm)
                           - .48f * (dx*q.z-ex*p.z)/(32.f*norm), -.65f, 1.f);
    int base = (spec.snowy ? 70 : 46) + int(hash(seed)%22);
    for (int y=y0; y<=y1; ++y) {
      auto *row = static_cast<Uint8 *>(surface->pixels) + y*surface->pitch;
      for (int x=x0; x<=x1; ++x) {
        float s = ((x-A.x)*ey-(y-A.y)*ex)/det;
        float t = (dx*(y-A.y)-dy*(x-A.x))/det;
        if (s < -.0001f || t < -.0001f || s+t > 1.0001f) continue;
        int i = y*W+x;
        float z = A.depth+s*(B.depth-A.depth)+t*(C.depth-A.depth);
        if (z <= depth[i]) continue;
        depth[i] = z;
        float h = a.z+s*p.z+t*q.z;
        int grain = int(hash(i+seed)%23)-11 + int(hash((y/3)*W+x/4+seed)%13)-6;
        bool snow = spec.snowy && slope + grain*.004f > .32f;
        float shade = std::clamp(.60f+h*1.35f,.60f,1.f);
        int l = int((base + 61*light + grain + 6*h)*shade);
        if (snow) l = int(162 + 74*light + grain*.45f);
        if (mouth) l = int(9 + std::max(0.f,.31f-h)*92 + grain*.22f);
        auto channel = [](int v){ return Uint8(std::clamp(v, 0, 255)); };
        row[4*x] = channel(l - (spec.snowy ? 9 : 0));
        row[4*x+1] = channel(l + (snow ? 2 : 0));
        row[4*x+2] = channel(l + (spec.snowy ? 16 : 7));
        row[4*x+3] = 255;
      }
    }
  }
  void stone(float x,float y,float z,float rx,float ry,float height,int seed) {
    constexpr int n = 9;
    Point prev[n], ring[n];
    const float radii[] = {.86f,1.f,.84f,.52f};
    const float levels[] = {0,.28f,.78f,.98f};
    for (int k=0;k<4;++k) {
      for (int j=0;j<n;++j) {
        unsigned r = hash(seed*173+k*29+j);
        float angle = j*6.2831853f/n + (seed%6)*.17f + (r%21)*.007f;
        float radius = radii[k]*(.91f+((r>>6)%19)*.01f);
        ring[j] = {x+rx*radius*std::cos(angle),y+ry*radius*std::sin(angle),
                   z+height*(levels[k]+(k ? ((r>>13)%13)*.006f-.04f : 0))};
      }
      for (int j=0;j<n;++j) {
        int m=(j+1)%n;
        if (k) {
          triangle(prev[j],prev[m],ring[j],seed,false);
          triangle(ring[j],prev[m],ring[m],seed,false);
        } else triangle({x,y,z},ring[m],ring[j],seed,false);
        if (k==3) triangle(ring[j],ring[m],{x,y,z+height},seed,false);
      }
      std::copy_n(ring,n,prev);
    }
  }
  void render() {
    float w = spec.twin ? 1.9f : 1.43f;
    stone(0,-.32f,0,w,1.15f,1.28f,4);
    for (int i=-1;i<=1;++i) {
      stone(i*w*.58f,-.66f,0,w*.45f,.79f,1.46f+.13f*i,7+i);
      stone(i*w*.48f,-.39f,1.03f,w*.40f,.77f, i==0 ? (spec.twin?1.06f:.71f) : .59f,18+i);
    }
    for (int i : {-1,1}) {
      stone(i*w*.71f,.37f,0,w*.33f,.82f,1.35f,22+i);
      stone(i*w*.77f,.94f,0,.39f,.48f,.74f,34+i);
      stone(i*w*.83f,-.68f,0,.32f,.48f,.46f,28+i);
    }
    for (int i=0;i<(spec.twin?2:1);++i) {
      float x = spec.twin ? i-.5f : 0.f;
      float r = spec.twin ? .49f : .65f;
      // A recessed, dark arch, framed by jambs and a heavy capstone.
      for (int j=0;j<12;++j) {
        auto arch = [&](int k) {
          float a = k*3.14159265f/12;
          return Point{x+r*std::cos(a),1.04f,1.03f*std::sin(a)};
        };
        triangle({x,1.04f,0},arch(j),arch(j+1),52,true);
      }
      for (int side : {-1,1}) {
        if (spec.twin && x*side<0) continue;
        stone(x+side*r,.98f,0,.29f,.42f,1.07f,42+i+side);
        stone(x+side*r*1.24f,1.27f,0,.22f,.19f,.32f,49+side);
      }
      stone(x,.80f,.84f,r+.30f,.58f,.52f,60+i);
    }
    if (spec.twin) stone(0,1.03f,0,.19f,.39f,1.05f,77);
    stone(-.11f,.26f,1.21f,w*.67f,.65f,.43f,81);
  }
};

inline SDL_Surface *frame(const Spec &c, int turn, bool icon) {
  SDL_Surface *s = SDL_CreateSurface(Painter::W,Painter::H,SDL_PIXELFORMAT_RGBA32);
  if (!s) return nullptr;
  SDL_ClearSurface(s,0,0,0,0);
  Painter{c,turn,s}.render();
  if (!icon) return s;
  SDL_Surface *small = SDL_ScaleSurface(s,48,34,SDL_SCALEMODE_LINEAR);
  SDL_DestroySurface(s);
  return small;
}
} // namespace RockCaves
