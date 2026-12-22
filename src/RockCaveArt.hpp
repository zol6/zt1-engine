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
    float u = spec.twin ? p.y*.80f : p.y, v = spec.twin ? -p.x*.94f : -p.x;
    for (int i = 0; i < turn; ++i) { float old = u; u = -v; v = old; }
    return {W/2 + 26*(u-v), anchor + 13*(u+v) - 28*p.z, u+v+p.z};
  }
  // Light from the upper left, with a dark contact band at each joint.
  // Bed is gravel under the arch, the cap is snow accumulated on ledges.
  enum Material { Rock, Bed, Cap, Recess };
  void triangle(Point a, Point b, Point c, int seed, Material mat, float joint=0) {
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
    Point normal{nx/norm,ny/norm,nz/norm};
    float across = (project(normal).x - W/2)/36.77f;
    float light = std::clamp(.65f*slope - .64f*across, -.85f, 1.f);
    int base = 60 + int(hash(seed)%26);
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
        float px=a.x+s*p.x+t*q.x, py=a.y+s*p.y+t*q.y;
        float strata = h*59 + px*8 - py*11;
        int grain = int(hash(i+seed)%18)-9 + int(hash((y/2)*W+x/3+seed)%17)-8;
        grain += int(hash(int(strata)+seed)%11)-5;
        float rim = std::clamp((h-joint)*6.f,0.f,1.f);
        float shade = (.37f + .63f*rim);
        if (h < .83f && py < .86f && std::abs(px)<(spec.twin?1.15f:.87f))
          shade *= std::clamp(.35f + .52f*py,.15f,.8f);
        if (seed==25 || seed==22 || seed==34 || seed==36) shade *= .78f + .24f*rim;
        if(seed==25) shade *= std::clamp(.65f+(.53f-std::abs(py-.4f)),.6f,1.1f);
        int l = int((base + 67*light + grain)*shade);
        // Thin fractured mineral seams follow the tilted bedding planes.
        float vein=strata*.43f+1.6f*std::sin(px*6+py*3+h*4)+.52f*std::sin(py*18-px*13);
        float band=vein-std::floor(vein);
        l+=int(rim*((band<.16f?-23.f:band<.32f?15.f:0.f)+9*std::sin(vein*1.7f)));
        int red=l, green=l, blue=l+5;
        if (mat==Recess) red=green=blue=std::max(3,10+grain/4);
        if (mat==Bed) {
          float sun=std::clamp(.13f+std::max(py-.65f,std::abs(px)-(spec.twin?1.1f:.79f))*1.6f,.13f,1.f);
          l=int((153+grain*3)*sun);
          red=l+9; green=l*5/6; blue=l*2/3;
          if(spec.snowy) {
            l=int((215+grain*.38f)*sun);
            red=l; green=l+3; blue=l+9;
          }
        }
        if (mat==Cap || (spec.snowy && seed==25 && h>1.26f-.26f*std::sin(7*py+2*px) && slope>.07f)) {
          l=int(208+49*light+grain*.32f);
          red=l; green=l+3; blue=l+7;
        }
        auto channel=[](int v){return Uint8(std::clamp(v,0,255));};
        row[4*x]=channel(red);
        row[4*x+1]=channel(green);
        row[4*x+2]=channel(blue);
        row[4*x+3]=255;
      }
    }
  }

  // Tilted stone prisms. The skirt is wide at ground level, with chipped
  // shoulders, a bevel under the cap, and a separate inset snow surface.
  void slab(float x,float y,float z,float rx,float ry,float height,int seed,
            float lean=0,float tilt=0,bool frosted=true) {
    constexpr int n=8;
    Point prev[n], ring[n];
    const bool cap=spec.snowy && frosted;
    const float radii[]={.87f,1.f,.91f,.74f,.69f};
    const float levels[]={0,.19f,.72f,.97f,1.02f};
    for (int k=0;k<(cap?5:4);++k) {
      for (int j=0;j<n;++j) {
        unsigned r=hash(seed*173+j);
        float a=j*6.2831853f/n+(seed%6)*.17f+(r%17)*.009f;
        float radius=radii[k]*(.91f+((r>>6)%19)*.01f);
        float dx=std::cos(a)*radius,dy=std::sin(a)*radius;
        float t=levels[k];
        if(seed==25) { dx*=1.13f-.59f*t; dy*=1.14f-.56f*t; }
        if(height>.55f) { dx*=1.04f-.16f*t; dy*=1.08f-.21f*t; }
        float ragged=(((r>>13)%13)*.009f-.05f);
        ring[j]={x+rx*dx+lean*t,y+ry*dy-.07f*t,
                 z+height*(t+(k?ragged:0))+tilt*dx*t};
      }
      for(int j=0;j<n;++j) {
        int m=(j+1)%n;
        if(k) {
          Material mat=k==4 || (cap && k==3 && (seed==24 || height<.6f)) ? Cap : Rock;
          triangle(prev[j],prev[m],ring[j],seed,mat,z);
          triangle(ring[j],prev[m],ring[m],seed,mat,z);
        } else triangle({x,y,z},ring[m],ring[j],seed,Rock,z);
        if(k==(cap?4:3))
          triangle(ring[j],ring[m],{x+lean,y-.07f,z+height*(cap?1.055f:1.f)},seed,cap?Cap:Rock,z);
      }
      std::copy_n(ring,n,prev);
    }
  }
  // Depth differences reveal contact shadows between overlapping stones.
  void finish() {
    for(int y=1;y<H-1;++y) for(int x=1;x<W-1;++x) {
      int i=y*W+x;
      if(depth[i]<-50) continue;
      auto *rgb=static_cast<Uint8*>(surface->pixels)+y*surface->pitch+x*4;
      float shade=0, glint=0;
      for(int dir : {-W-1,-W,-W+1,-1,1,W-1,W,W+1}) {
        float horizon=0;
        for(int r : {1,3,7,13}) {
          if(x<r||x+r>=W||y<r||y+r>=H) break;
          float dz=depth[i+dir*r]-depth[i];
          horizon=std::max(horizon,std::min(1.f,(dz-.04f*r)*5/r));
          if(r==1 && dir<0 && dz<-.09f) glint+=.25f;
        }
        shade+=horizon*(dir<0?.16f:.085f);
      }
      float gain=(1.03f-.88f*shade);
      for(int c=0;c<3;c++)
        rgb[c]=Uint8(std::clamp(int(rgb[c]*gain+glint*42-3),0,255));
    }
  }
  void render() {
    float w=spec.twin?1.92f:1.42f;
    // A rough scree apron traces the footprint, fading to small pebbles.
    auto edge=[&](int i) {
      float a=(i%80)*6.2831853f/80;
      auto rounded=[](float v){return std::copysign(std::pow(std::abs(v),.48f),v);};
      float r=.89f+.001f*(hash(i%80)%157);
      return Point{rounded(std::cos(a))*w*r,rounded(std::sin(a))*1.54f*r,0};
    };
    for(int i=0;i<80;i++) {
      auto a=edge(i);
      triangle({0,0,0},a,edge(i+1),1,Bed);
      if (i%2==0 && !spec.snowy) {
        float size=.022f+.001f*(hash(i)%54);
        slab(a.x*.96f,a.y*.98f,0,size,size,size*.8f,90+i);
      }
    }
    // Deep rear wall, massive flanking uprights, and forward leaning
    // buttresses. The entrance floor remains visible below the overhang.
    slab(0,-.84f,0,w*.78f,.48f,.98f,19,.04f,-.08f);
    slab(-w*.54f,-.60f,0,.48f,.56f,1.00f,12,.17f,.17f);
    slab(w*.58f,-.62f,0,.46f,.54f,.94f,9,-.08f,-.13f);
    float post=w-.49f;
    for(int side : {-1,1}) {
      float x=post*side;
      slab(x,.04f,0,.34f,.65f,side<0?1.04f:.94f,51+side,-side*.12f,-side*.18f);
      slab(x,.73f,0,.29f,.37f,.87f,35+side,-side*.11f,.07f,false);
      slab(x+side*.04f,1.03f,0,.28f,.29f,.48f,43+side,-.08f,-.07f);
      slab(x+side*.22f,.80f,0,.16f,.19f,.28f,96+side,.04f,-.04f);
      slab(x+side*.20f,-.71f,0,.20f,.39f,.56f,60+side,.01f,.09f,false);
    }
    if(spec.twin) slab(0,.70f,0,.19f,.47f,.99f,65,.075f,-.08f,false);
    // Deep shadow inside, behind both openings.
    Point a{-post,-.22f,0},b{post,-.22f,0},c{post,-.22f,1.03f},d{-post,-.22f,1.03f};
    triangle(a,b,c,0,Recess); triangle(c,d,a,0,Recess);
    // A low, broad overhanging roof with a split stone lip.
    slab(0,.48f,.81f,w*.72f,.87f,.14f,26,-.04f,-.09f,false);
    slab(.04f,.41f,.89f,w*.79f,.91f,.16f,24,-.05f,-.12f);
    slab(-post-.28f,.52f,0,.37f,.46f,1.35f,25,.24f,.27f);
    slab(-post-.29f,-.27f,0,.21f,.4f,.79f,22,.14f,.22f);
    slab(-w*.28f,-.88f,.78f,w*.36f,.36f,.34f,72,.025f,-.12f);
    if(spec.twin) slab(w*.32f,-.88f,.78f,.54f,.38f,.31f,79,-.08f,-.09f);
    for(int s : {-1,1}) {
      slab(s*(post+.08f),1.16f,0,.24f,.2f,.31f,81+s,.05f*s,.09f);
      slab(s*(post+.32f),.45f,0,.19f,.32f,.48f,88+s,-.08f*s,-.11f);
      for(int j=0;j<8;++j) {
        float r=.055f+.012f*(hash(j+10*s)%8);
        slab(s*(post+.18f*std::sin(4.f*j)),1.28f+.11f*std::cos(2.f*j),0,r,r,r*1.2f,140+s*9+j);
      }
    }
    finish();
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