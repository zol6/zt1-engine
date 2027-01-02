// Session-only clipboard. Cut tracks source object IDs until commit or
// cancellation. IDs never enter saved blueprints.
struct ZooCopy {
  using XY = std::pair<int,int>;
  using Edge = Fences::Edge;
  struct Cell {
    int x,y;
    MapTile tile;
    std::string path;
    int price=0;
  };
  struct Thing {
    float x,y;
    int facing,cost,fx,fy;
    std::string file;
    std::vector<int> colours;
  };
  struct Wall { Edge edge; int type,facing; bool gate; };
  struct Stamp {
    int width=0,height=0,base=0;
    int skipped=0, skippedWalls=0;
    bool land=false,exhibit=false;
    std::vector<Cell> cells;
    std::vector<Thing> things;
    std::vector<Wall> walls;
    bool empty() const { return cells.empty() && things.empty() && walls.empty(); }

    // A single loose segment pivots about its supporting tile. Area copies
    // retain the original edge positions relative to the selected ground.
    void anchorSingleFence() {
      if (width!=1 || height!=1 || !cells.empty() || !things.empty() || walls.size()!=1) return;
      auto &p=walls.front();
      auto [x,y]=Fences::supportTile(p.edge,p.facing);
      p.edge.x-=x;
      p.edge.y-=y;
    }

    // Quarter turn around the bounding box. Corners are ordered NW, NE, SE, SW.
    void turn() {
      for(auto &c:cells) {
        int y=c.y; c.y=c.x; c.x=height-1-y;
        auto &h=c.tile.cornerHeight;
        std::rotate(h,h+3,h+4);
        c.tile.height=h[0];
      }
      for(auto &o:things) {
        float y=o.y; o.y=o.x; o.x=height-y;
        o.facing=(o.facing+2)&7;
        std::swap(o.fx,o.fy);
      }
      for(auto &p:walls) {
        auto e=p.edge;
        p.edge={!e.alongX,height-e.y-int(!e.alongX),e.x};
        p.facing=(p.facing+2)&7;
      }
      std::swap(width,height);
    }
  } clip;
  enum Mode { Idle, Select, Drag, Paste } mode=Idle;
  int turn=0,ax=0,ay=0,bx=0,by=0,px=0,py=0,ox=0,oy=0,dz=0,cost=0;
  bool onMap=false,valid=false,whole=false,forceArea=false,ignoreRelease=false;
  SDL_Rect button{50,12,39,39},pasteButton{92,12,39,39};
  bool buttons=false;
  std::string reason;
#include "ZooMove.inl"
  void cancel() { discardCut();library=false;selectPlan=false;mode=Idle; onMap=false; valid=false; }
  bool fail(const std::string &why) { reason=why; return false; }
  static bool canStart(World &w) {
    return !w.terrain.isActive() && !w.isDraggingFence() && !w.isDraggingPath() &&
      !w.isAdjustingTank() && !w.isLayingLine() && w.animals.carried<0 &&
      w.staff.carried<0 && w.guests.carried<0 && !w.fences.isEditing();
  }
  static bool usable(const PlacedObjects::Object &o,World &w) {
    return !o.fence && !w.placedObjects.protectedGate(o) && !w.fences.isZooGate(o.typeName) &&
           o.className!="rubble" && ItemCatalog::get().find(PlacedObjects::fileOf(o));
  }
  static int pickObject(World &w,int x,int y) {
    auto &cam=w.getCamera();
    const float saved=cam.zoom, scale=(saved>0?saved:1)*w.viewScale;
    cam.zoom=scale;
    int i=w.placedObjects.pick((x-w.viewRect.x)/scale,(y-w.viewRect.y)/scale,w.worldRenderer,w.worldMap);
    cam.zoom=saved;
    return i;
  }

  bool capture(World &w,int x0,int y0,int x1,int y1,int exhibit=-1,int object=-1,bool pathOnly=false) {
    Stamp next;
    if(cutting) cutIds.clear();
    auto &f=w.fences;
    auto &map=w.worldMap;
    std::set<XY> tiles;
    if(exhibit>=0) {
      auto *ex=f.exhibit(exhibit);
      if(!ex || !ex->named || ex->pocket || ex->tank || ex->tiles.empty()) return fail("Select a land exhibit");
      tiles=ex->tiles;
      x0=x1=tiles.begin()->first; y0=y1=tiles.begin()->second;
      for(auto [x,y]:tiles) {
        x0=std::min(x,x0);x1=std::max(x,x1);
        y0=std::min(y,y0);y1=std::max(y,y1);
      }
      next.exhibit=true;
    } else {
      if(x0>x1) std::swap(x0,x1);
      if(y0>y1) std::swap(y0,y1);
      for(int y=y0;y<=y1;++y) for(int x=x0;x<=x1;++x) tiles.emplace(x,y);
    }
    next.width=x1-x0+1; next.height=y1-y0+1;
    next.land=object<0 && !pathOnly;
    next.base=INT_MAX;
    if(object<0) for(auto [x,y]:tiles) {
      auto *tile=map.getTile(x,y);
      const auto *ex=f.exhibit(f.exhibitAt(x,y));
      if(!tile || !f.insideZoo(x,y) || (ex && ex->tank) || w.walkways.at(x,y))
        return fail("Select ground inside the zoo, without tanks or raised paths");
      if(x==w.zooReader.getEntranceX() && y==w.zooReader.getEntranceY())
        return fail("The zoo entrance is protected");
      Cell c{x-x0,y-y0,*tile,w.pathTypeAt(x,y)};
      c.tile.objectId=0;
      for(int h:c.tile.cornerHeight) next.base=std::min(next.base,h);
      if(!c.path.empty()) {
        auto *item=ItemCatalog::get().find("paths/"+c.path+".ai");
        if(!item) return fail("Missing path type: "+c.path);
        c.price=item->cost;
      } else if(pathOnly) return fail("No path here");
      next.cells.push_back(c);
    }
    const auto &objects=w.placedObjects.objects();
    if(!pathOnly) for(int i=0;i<int(objects.size());++i) {
      const auto &o=objects[i];
      if(object>=0 ? i!=object : !tiles.count({int(o.x),int(o.y)})) continue;
      if(w.placedObjects.protectedGate(o)) return fail("The zoo entrance is protected");
      if(!usable(o,w)) continue;
      auto file=PlacedObjects::fileOf(o);
      const auto *item=ItemCatalog::get().find(file);
      if(!item) return fail("Cannot buy "+o.typeName);
      auto [fx,fy]=w.footprintOf(file);
      fx=std::max(1,fx); fy=std::max(1,fy);
      if((o.facing&2)!=0) std::swap(fx,fy);
      if(object>=0) {
        x0=int(std::floor(o.x-fx*.25f+.01f)); y0=int(std::floor(o.y-fy*.25f+.01f));
        next.width=int(std::floor(o.x+fx*.25f-.01f))-x0+1;
        next.height=int(std::floor(o.y+fy*.25f-.01f))-y0+1;
        next.base=0;
      } else if(!tiles.count({int(std::floor(o.x-fx*.25f+.01f)),int(std::floor(o.y-fy*.25f+.01f))}) ||
                !tiles.count({int(std::floor(o.x+fx*.25f-.01f)),int(std::floor(o.y+fy*.25f-.01f))}))
        return fail("Include the entire "+o.typeName+" in the selection");
      if(cutting) cutIds.push_back(o.id);
      next.things.push_back({o.x-x0,o.y-y0,o.facing,item->cost,fx,fy,file,o.colours});
    }
    if(next.land) for(const auto &[e,p]:f.pieces()) {
      if(!tiles.count({e.x,e.y}) && !tiles.count({e.x-int(!e.alongX),e.y-int(e.alongX)})) continue;
      const auto &type=f.types()[p.type];
      if(type.zooWall || type.tank || p.tank>=0) continue;
      bool gate=p.gate;
      if(gate && !next.exhibit) {
        const auto *owner=f.exhibit(f.exhibitOf(e));
        gate=owner && std::includes(tiles.begin(),tiles.end(),owner->tiles.begin(),owner->tiles.end());
      }
      next.walls.push_back({{e.alongX,e.x-x0,e.y-y0},p.type,p.facing,gate});
    }
    if(next.empty()) return fail("Nothing to copy");
    recheckAt=0;
    if(cutting) {fromX=x0;fromY=y0;grabX=grabY=-1;extraPath.clear();}
    clip=std::move(next); mode=Paste; turn=0; reason.clear(); valid=false;
    return true;
  }
  bool select(World &w) {
    if(forceArea || ax!=bx || ay!=by) return capture(w,ax,ay,bx,by);
    int ex=w.fences.exhibitAt(ax,ay);
    int i=pickObject(w,px,py);
    if(!whole && i>=0 && !w.placedObjects.objects()[i].fence)
      return capture(w,ax,ay,ax,ay,-1,i);
    if(whole || ex>=0) {
      if(ex<0) return fail("Click inside a land exhibit");
      if(!capture(w,ax,ay,ax,ay,ex)) return false;
      if(cutting) {grabX=ax-fromX;grabY=ay-fromY;}
      return true;
    }
    if(w.worldMap.isPath(ax,ay)) return capture(w,ax,ay,ax,ay,-1,-1,true);
    Edge e;
    if(!cutting && w.pickFence(px,py,e)) {
      auto *p=w.fences.at(e);
      if(!p || w.fences.types()[p->type].zooWall || p->tank>=0) return fail("Protected wall or tank");
      clip={}; clip.width=clip.height=1;
      clip.walls.push_back({{e.alongX,0,0},p->type,p->facing,false});
      clip.anchorSingleFence();
      turn=0; mode=Paste; return true;
    }
    return capture(w,ax,ay,ax,ay);
  }
  Edge target(const Wall &p) const { return {p.edge.alongX,p.edge.x+ox,p.edge.y+oy}; }

  // addition: preview and commit use the same checks. Stage only the touched
  // ground while testing native placement rules. No simulation runs here.
  bool place(World &w,int cx,int cy,double cash,bool commit) {
    auto &map=w.worldMap;
    auto &f=w.fences;
    ox=cx-pivotX(); oy=cy-pivotY();
    cost=0; dz=0; reason.clear();
    auto *at=map.getTile(cx,cy);
    if(!at || clip.empty()) return fail("Outside the map");
    if(cutting) return planCut(w,commit);
    if(clip.land) dz=at->height-clip.base;
    struct Stage {
      struct Ground { MapTile *tile; MapTile before; int x,y; };
      std::vector<Ground> old;
      Fences &f;
      int preview;
      World &w;
      int message;
      ~Stage() {
        for(auto &g:old) *g.tile=g.before;
        f.previewType=preview;
        w.fitMessage=message;
      }
    } stage{{},f,f.previewType,w,w.fitMessage};
    f.previewType=-1;
    auto groundCost=[&](const MapTile &t,const MapTile &c) {
      int delta=0;
      for(int k=0;k<4;k++) delta=std::max(delta,std::abs(t.cornerHeight[k]-c.cornerHeight[k]));
      return int(delta*Original::elevationCost+(t.terrainType==c.terrainType?0:w.terrain.typeCost(c.terrainType)));
    };
    std::set<XY> footprint;
    for(const auto &c:clip.cells) {
      int x=c.x+ox,y=c.y+oy;
      auto *t=map.getTileMutable(x,y);
      if(!t || f.tileFit(x,y,map,true)!=Fences::Fit::Ok ||
         (x==w.zooReader.getEntranceX() && y==w.zooReader.getEntranceY()))
        return fail("Outside zoo or protected tile");
      // Join paths on the existing grade. Keep the terrain, furniture
      // and pedestrians on shared tiles out of the land-edit footprint.
      if(map.isPath(x,y) && !c.path.empty() && !clip.exhibit &&
         !w.walkways.at(x,y) && f.exhibitAt(x,y)<0) {
        const auto old=w.pathTypeAt(x,y);
        if(old==c.path) continue;
        if(old.empty() || w.index.blocked(x,y) || !map.pathShapeOk(x,y) || w.terrain.isWater(x,y))
          return fail("Cannot replace this path");
        cost+=c.price;
        continue;
      }
      if(map.isPath(x,y) || w.walkways.at(x,y) || f.exhibitAt(x,y)>=0 || w.index.blocked(x,y))
        return fail("Destination occupied");
      if(clip.land) {
        footprint.emplace(x,y);
        for(auto e:{Edge{true,x,y},Edge{true,x,y+1},Edge{false,x,y},Edge{false,x+1,y}})
          if(f.at(e)) return fail("Existing fence or wall");
        MapTile next=*t;
        next.terrainType=c.tile.terrainType;
        next.substrate=c.tile.substrate;
        for(int k=0;k<4;k++) {
          int h=c.tile.cornerHeight[k]+dz;
          if(h < -12 || h > 12) return fail("Height outside build range");
          next.cornerHeight[k]=h;
        }
        next.height=next.cornerHeight[0];
        cost+=groundCost(*t,next);
        stage.old.push_back({t,*t,x,y});
        *t=next;
      }
      if(!c.path.empty()) {
        if(!w.canLayPath(x,y) || w.terrain.isWater(x,y)) return fail("Path needs clear, dry ground");
        cost+=c.price;
      }
    }
    if(clip.land) {
      auto touches=[&](float x,float y){return footprint.count({int(x),int(y)})!=0;};
      for(const auto &o:w.placedObjects.objects())
        if(!o.fence && touches(o.x,o.y)) return fail("Object in the way");
      for(const auto &m:w.animals.members()) if(touches(m.x,m.y)) return fail("Animal in the way");
      for(const auto &m:w.staff.members()) if(touches(m.x,m.y)) return fail("Employee in the way");
      for(const auto &m:w.guests.guests()) if(touches(m.x,m.y)) return fail("Guest in the way");
    }
    // A lake can be painted up to a fence after construction. Lay the
    // fence on the destination ground first, then apply the copied water.
    auto fenceStep=[&](const Wall &p,bool build) {
      Edge e=target(p);
      auto *a=map.getTileMutable(e.x,e.y);
      auto *b=map.getTileMutable(e.x-int(!e.alongX),e.y-int(e.alongX));
      if(!a || !b) return false;
      auto ta=a->terrainType,tb=b->terrainType;
      if(footprint.count({e.x,e.y}) && (ta==9 || ta==10)) a->terrainType=Original::pathOnLakeTerrain;
      if(footprint.count({e.x-int(!e.alongX),e.y-int(e.alongX)}) && (tb==9 || tb==10)) b->terrainType=Original::pathOnLakeTerrain;
      f.previewType=p.type;
      bool ok=!f.at(e) && f.canPlace(e,map);
      if(ok && build) {
        f.place(e,p.type,w.dragCount,map,p.facing);
        ok=f.at(e)!=nullptr;
      }
      a->terrainType=ta;b->terrainType=tb;
      return ok;
    };
    for(const auto &p:clip.walls) {
      Edge e=target(p);
      if(!fenceStep(p,false)) return fail("Fence blocked or outside zoo");
      if(f.exhibitAt(e.x,e.y)>=0 || f.exhibitAt(e.x-int(!e.alongX),e.y-int(e.alongX))>=0)
        return fail("Existing exhibit in the way");
      cost+=f.layCost(e,p.type);
      if(p.gate) cost+=f.types()[p.type].gateCost;
    }
    for(const auto &o:clip.things) {
      if(w.objectFit(o.file,o.x+ox,o.y+oy,o.facing)!=Fences::Fit::Ok)
        return fail("Blocked: "+o.file);
      cost+=o.cost;
    }
    if(cost<0 || (cost>0 && cost>cash)) return fail("Not enough money");
    if(!commit) return true;

    using Step=World::UndoStep;
    std::vector<Step> group;
    // Keep the old undo group until construction has succeeded.
    std::vector<int> added;
    auto rollback=[&]() {
      for(auto it=added.rbegin();it!=added.rend();++it) {
        int i=w.placedObjects.indexOf(*it);
        if(i>=0) w.placedObjects.remove(i);
      }
      for(auto &u:group) if(u.kind==Step::Kind::Fence) f.remove(u.edge,map,false);
    };
    for(const auto &[tile,before,x,y]:stage.old) {
      Step u{Step::Kind::Ground};
      u.previous=before;u.x=x;u.y=y;
      u.money=float(groundCost(before,*tile));
      group.push_back(std::move(u));
    }
    for(const auto &o:clip.things) {
      if(!w.placedObjects.add(o.file,o.x+ox,o.y+oy,o.facing)) {
        rollback(); return fail("Missing object artwork");
      }
      auto *fresh=w.placedObjects.last();
      fresh->openedMonth=f.month();
      added.push_back(fresh->id);
      for(int k=0;k<int(o.colours.size());k++) if(o.colours[k]>=0)
        w.placedObjects.setColour(*fresh,k,o.colours[k]);
      Step u{Step::Kind::Object};
      u.id=fresh->id; u.money=float(o.cost);
      group.push_back(std::move(u));
    }
    if(!clip.walls.empty()) ++w.dragCount;
    for(const auto &p:clip.walls) {
      Edge e=target(p);
      if(!fenceStep(p,true)) { rollback(); return fail("Fence placement failed"); }
      Step u{Step::Kind::Fence};
      u.edge=e; u.money=float(f.types()[p.type].cost+(p.gate?f.types()[p.type].gateCost:0));
      group.push_back(std::move(u));
    }
    if(!stage.old.empty()) {
      stage.old.clear();
      for(const auto &c:clip.cells) map.updateSideCodesAround(c.x+ox,c.y+oy);
      map.touch();
    }
    for(const auto &c:clip.cells) if(!c.path.empty()) {
      Step u{Step::Kind::Path};
      u.x=ox+c.x; u.y=oy+c.y; u.money=float(c.price);
      u.pathType=w.pathTypeAt(u.x,u.y);
      if(u.pathType==c.path) continue;
      map.setPath(u.x,u.y,c.path);
      group.push_back(std::move(u));
    }
    if(group.empty()) return true; // An identical paste preserves the last undo.
    w.reindex();
    if(!clip.walls.empty()) {
      auto made=f.updateExhibits(map,w.date.day,w.date.month,w.date.year);
      if(clip.exhibit && made.size()!=1) {
        auto previous=std::move(w.undoSteps);
        w.undoSteps=std::move(group);
        w.undo();
        w.undoSteps=std::move(previous);
        return fail("A complete fence loop is required");
      }
      for(int id:made) {
        auto *ex=f.exhibit(id);
        if(!ex || ex->tank) continue;
        // Mark this exhibit before moving its gate (exhibitAt only sees named pens).
        ex->named=true;
        for(const auto &p:clip.walls) if(p.gate) {
          auto e=target(p);
          if(f.exhibitAt(e.x,e.y)==id || f.exhibitAt(e.x-int(!e.alongX),e.y-int(e.alongX))==id)
            f.moveGate(e);
        }
        int gate=f.finishExhibit(id,f.nextExhibitName(w.resourceManager->getString(6208)),map);
        if(gate>0) {
          cost+=gate;
          group.back().money+=gate;
        }
        w.staff.exhibitAccess(id,map,f);
      }
      w.animals.rehome(map,f);
    }
    if(cost>0 && cost>cash) {
      auto previous=std::move(w.undoSteps);
      w.undoSteps=std::move(group);
      w.undo();
      w.undoSteps=std::move(previous);
      return fail("Not enough money for the gate");
    }
    w.undoSteps=std::move(group);
    w.undoFresh=true;
    w.animals.markDirty();
    w.reindex();

    return true;
  }

#include "Blueprints.inl"

  static bool busy() {
    return !g_world || !g_hud || g_hud->hasDialog() || g_hud->optionsOpen() ||
           g_hud->hasPopup() || UiText::isEditing() || g_console.isOpen();
  }
  static double funds() { return g_sim.unlimited || Features::infiniteMoney ? 1e300 : g_sim.cash(); }
  void start(bool paste,bool cut=false) {
    if(!canStart(*g_world)) { g_hud->showMessage("Finish the current tool first."); return; }
    if(paste && clip.empty()) { g_hud->showMessage("Copy something first."); return; }
    if(!paste) {discardCut();cutting=cut;}
    else if(cutting && mode!=Paste) discardCut();
    selectPlan=false;library=false;
    g_hud->dropPicks();
    g_hud->bulldozerOff();
    g_world->hoverOff();
    Management::state.open=false;
    mode=paste?Paste:Select;
    onMap=false; valid=false;recheckAt=0;reason.clear();
  }
  bool key(const Input &in) {
    if(!Features::copyTool || busy()) return false;
    if(in.event==InputEvent::KEY_ESCAPE && library) {library=false;return true;}
    if(in.event==InputEvent::KEY_DOWN && in.key==SDLK_B && (SDL_GetModState()&SDL_KMOD_CTRL)) {
      if(library) library=false; else openLibrary();
      return true;
    }
    if(in.event==InputEvent::KEY_ESCAPE && mode!=Idle) { cancel(); return true; }
    if(in.event!=InputEvent::KEY_DOWN) return false;
    auto mods=SDL_GetModState();
    if((mods&SDL_KMOD_CTRL) && (in.key==SDLK_C || in.key==SDLK_X || in.key==SDLK_V)) {
      start(in.key==SDLK_V,in.key==SDLK_X);
      return true;
    }
    if(mode==Paste && (in.key==SDLK_Q || in.key==SDLK_E)) {
      if(cutting) return true;
      int n=in.key==SDLK_E?1:3;
      turn=(turn+n)%4;
      for(int i=0;i<n;++i) clip.turn();
      valid=false;recheckAt=0;
      return true;
    }
    return false;
  }
  SDL_Point mouse{-1,-1};
  int rawX=-1,rawY=-1;
  Uint64 recheckAt=0;
  bool updateCursor(World &w) {
    float x,y;
    if(!w.groundAt(rawX,rawY,x,y)) return false;
    bx=int(std::floor(x));by=int(std::floor(y));
    return true;
  }
  bool input(const Input &in,UiTransform t) {
    if(!Features::copyTool) {cancel();return false;}
    if(in.type!=InputType::POSITIONED || busy()) return false;
    mouse={int((in.x-t.offsetX)/t.scale),int((in.y-t.offsetY)/t.scale)};
    rawX=in.x;rawY=in.y;
    if(in.event==InputEvent::LEFT_RELEASE && ignoreRelease) {ignoreRelease=false;return true;}
    const bool down=in.event==InputEvent::LEFT_CLICK;
    if(planInput(in,down)) return true;
    const bool cutHit=buttons && SDL_PointInRect(&mouse,&cutButton);
    const bool copyHit=buttons && SDL_PointInRect(&mouse,&button);
    const bool pasteHit=buttons && SDL_PointInRect(&mouse,&pasteButton);
    if(in.event==InputEvent::RIGHT_CLICK && mode!=Idle) {cancel();return true;}
    if(mode!=Drag && (copyHit || cutHit || pasteHit)) {
      onMap=false;
      if(down && (!pasteHit || !clip.empty())) {start(pasteHit,cutHit);ignoreRelease=true;}
      return true;
    }
    if(mode==Idle) return false;
    if(in.event==InputEvent::SCROLL_UP || in.event==InputEvent::SCROLL_DOWN) return false;
    if(g_hud->isOverHud(mouse.x,mouse.y) ||
        (Management::state.open && SDL_PointInRect(&mouse,&Management::panel.menu)) ||
        (Management::state.enabled[Management::Overview] && SDL_PointInRect(&mouse,&Management::panel.table))) {
      onMap=false;
      if(mode==Drag) {
        if(in.event==InputEvent::LEFT_RELEASE) mode=Select;
        return true;
      }
      if(down) cancel();
      return false;
    }
    auto &w=*g_world;
    onMap=updateCursor(w);
    if(mode==Drag && in.event==InputEvent::LEFT_RELEASE) {
      mode=Select;
      if(onMap && !select(w)) g_hud->showMessage(reason);
      else if(onMap && selectPlan && mode==Paste) askPlanName();
    } else if(onMap && down) {
      if(mode==Select) {
        ax=bx;ay=by;px=in.x;py=in.y;
        whole=(SDL_GetModState()&SDL_KMOD_SHIFT)!=0;
        forceArea=(SDL_GetModState()&SDL_KMOD_ALT)!=0;
        mode=Drag;
      } else if(mode==Paste) {
        ignoreRelease=true;
        if(!canStart(w)) { cancel();return true; }
        recheckAt=0;
        if(cutting) {
          ox=bx-pivotX();oy=by-pivotY();
          if(confirmPath(w)) return true;
        }
        if(!place(w,bx,by,funds(),true)) {
          g_hud->showMessage(reason);
          Sound::get().play("sounds/noplace");
        } else {
          if(cutting) cancel();
          if(cost>0) g_sim.spend(ZooSim::Construction,cost);
          Sound::get().play("sounds/place");
        }
      }
    }
    return true;
  }

  // Draw only a projection. The original objects and terrain are never rendered
  // as bought or owned while moving the cursor.
  void drawMap(SDL_Renderer *r) {
    if(!Features::copyTool || mode==Idle || busy() || !onMap) return;
    auto &w=*g_world;
    if(!updateCursor(w)) {valid=false;reason="Outside the map";return;}
    bool paste=mode==Paste;
    // Do not redo all footprint and fence checks on every rendered frame.
    // Always check again at commit, even if the pointer has not moved.
    if(!paste) { valid=true; recheckAt=0; }
    else if(ox!=bx-pivotX() || oy!=by-pivotY() || SDL_GetTicks()>=recheckAt) {
      valid=place(w,bx,by,funds(),false);
      recheckAt=SDL_GetTicks()+180;
    }
    auto point=[&](float x,float y,float h) {
      int sx,sy;w.pointToWindow(x,y,h,sx,sy);
      return SDL_FPoint{float(sx),float(sy)};
    };
    SDL_Color tint=!paste?SDL_Color{255,214,78,255}:valid?SDL_Color{85,250,146,255}:SDL_Color{255,73,55,255};
    auto quad=[&](float x,float y,float width,float height,const MapTile &t,int offset,SDL_Color color,int alpha) {
      SDL_FPoint v[5]={point(x,y,t.cornerHeight[0]+offset),point(x+width,y,t.cornerHeight[1]+offset),
        point(x+width,y+height,t.cornerHeight[2]+offset),point(x,y+height,t.cornerHeight[3]+offset)};
      v[4]=v[0];
      SDL_SetRenderDrawColor(r,color.r,color.g,color.b,195);
      SDL_RenderLines(r,v,5);
      color.a=Uint8(alpha);
      ZT_Vertex vertices[4];
      for(int i=0;i<4;i++) vertices[i]={v[i],color,{0,0}};
      int indices[]={0,1,2,0,2,3};
      ZT_RenderGeometry(r,nullptr,vertices,4,indices,6);
    };
    SDL_BlendMode previous;
    SDL_GetRenderDrawBlendMode(r,&previous);
    SDL_SetRenderDrawBlendMode(r,SDL_BLENDMODE_BLEND);
    if(!paste) {
      int x0=mode==Drag?ax:bx,y0=mode==Drag?ay:by;
      for(int y=std::min(y0,by);y<=std::max(y0,by);++y)
        for(int x=std::min(x0,bx);x<=std::max(x0,bx);++x)
          if(auto *t=w.worldMap.getTile(x,y)) quad(x,y,1,1,*t,0,tint,58);
    } else {
      if(cutting) {
        for(auto &cell:clip.cells)
          quad(fromX+cell.x,fromY+cell.y,1,1,cell.tile,0,{45,48,57,255},145);
        for(auto [x,y]:extraPath) if(auto *t=w.worldMap.getTile(x,y)) {
          quad(x,y,1,1,*t,0,{255,196,49,255},155);
          quad(x+ox-fromX,y+oy-fromY,1,1,*t,0,{255,196,49,255},95);
        }
      }
      std::map<XY,const MapTile*> proposed;
      for(const auto &c:clip.cells) {
        int x=c.x+ox,y=c.y+oy;
        if(clip.land) proposed[{x,y}]=&c.tile;
        if(auto *t=w.worldMap.getTile(x,y)) {
          auto col=tint;
          if(valid && clip.land && (c.tile.terrainType==9 || c.tile.terrainType==10)) col={79,198,255,255};
          quad(x,y,1,1,clip.land?c.tile:*t,clip.land?dz:0,col,c.path.empty()?58:175);
        }
      }
      auto tileAt=[&](int x,int y) {
        auto it=proposed.find({x,y});
        MapTile t;
        if(it!=proposed.end()) {
          t=*it->second;
          for(auto &k:t.cornerHeight) k+=dz;
          t.height=t.cornerHeight[0];
        } else if(auto *old=w.worldMap.getTile(x,y)) t=*old;
        return t;
      };
      struct Ghost { SDL_FPoint p; Animation *art; CompassDirection side; };
      std::vector<Ghost> ghosts;
      for(const auto &o:clip.things) {
        float x=ox+o.x,y=oy+o.y;
        if(!w.worldMap.getTile(int(x),int(y))) continue;
        auto t=tileAt(int(x),int(y));
        quad(x-o.fx*.25f,y-o.fy*.25f,o.fx*.5f,o.fy*.5f,t,0,tint,90);
        const auto *h=t.cornerHeight;
        float u=x-int(x),v=y-int(y);
        auto p=point(x,y,(1-v)*((1-u)*h[0]+u*h[1])+v*((1-u)*h[3]+u*h[2]));
        float angle=o.facing*.78539816f;
        if(auto *art=w.placedObjects.artOfFile(o.file))
          ghosts.push_back({p,art,w.worldRenderer.screenSide(std::sin(angle),-std::cos(angle))});
      }
      std::stable_sort(ghosts.begin(),ghosts.end(),[](auto &a,auto &b){return a.p.y<b.p.y;});
      float oldX=1,oldY=1;
      SDL_GetRenderScale(r,&oldX,&oldY);
      float zoom=std::max(.01f,w.getCamera().zoom*w.viewScale);
      SDL_SetRenderScale(r,zoom,zoom);
      SDL_Color ghostTint=valid?SDL_Color{132,255,169,255}:SDL_Color{255,89,80,255};
      for(auto &g:ghosts) g.art->drawAnchored(r,g.p.x/zoom,g.p.y/zoom,g.side,&ghostTint,0);
      SDL_SetRenderScale(r,oldX,oldY);
      for(auto &p:clip.walls) {
        auto e=target(p);
        auto [tx,ty]=Fences::supportTile(e,p.facing);
        auto t=tileAt(tx,ty);
        auto corner=[&](int x,int y) {
          int i=y==ty?(x==tx?0:1):(x==tx?3:2);
          return point(x,y,t.cornerHeight[i]);
        };
        auto a=corner(e.x,e.y),b=corner(e.x+int(e.alongX),e.y+int(!e.alongX));
        auto c=p.gate && valid?SDL_Color{255,220,68,255}:tint;
        SDL_SetRenderDrawColor(r,c.r,c.g,c.b,255);
        for(int k=0;k<5;k++) SDL_RenderLine(r,a.x,a.y-k,b.x,b.y-k);
      }
    }
    SDL_SetRenderDrawBlendMode(r,previous);
  }
  void drawHud(SDL_Renderer *r,ResourceManager *rm,SDL_Rect area) {
    if(!Features::copyTool) {buttons=false;cancel();return;}
    // Modal input is blocked in input(). Keep the last toolbar geometry
    // valid for clicks arriving between dialog dismissal and the next draw.
    if(busy()) return;
    auto fill=[&](SDL_Rect b,SDL_Color c) {
      if(!RenderSettings::drawsUiArt()) return;
      SDL_SetRenderDrawColor(r,c.r,c.g,c.b,255);ZT_RenderFillRect(r,&b);
    };
    auto text=[&](int x,int y,int maxWidth,const std::string &str,SDL_Color c) {
      if(!RenderSettings::drawsUiText()) return;
      auto *tex=rm->getStringTexture(r,7002,str,c,7003,false);
      if(!tex) return;
      int w=0,h=0;rm->getTextSize(tex,&w,&h);
      if(w<=0 || h<=0) return;
      float scale=std::min({1.f,float(maxWidth)/w,16.f/h});
      SDL_Rect dst{x,y-int(h*scale)/2,int(w*scale),int(h*scale)};
      ZT_RenderCopy(r,tex,nullptr,&dst);
    };
    const SDL_Color dark{19,34,23,255},green{49,73,46,255},gold{255,218,101,255},cream{255,242,187,255};
    auto bar=[&](int x,int y,int width,const std::string &label,SDL_Color color) {
      fill({x,y,width,26},dark);fill({x+1,y+1,width-2,24},{142,153,95,255});
      fill({x+2,y+2,width-4,22},green);text(x+9,y+13,width-18,label,color);
    };
#include "BlueprintPanel.inl"

    if(buttons) {
      auto medal=[&](SDL_Rect b,bool active,bool paste) {
        int x=b.x+b.w/2,y=b.y+b.h/2;
        tile(b,active);
        auto page=[&](int l,int top,SDL_Color face) {
          fill({l,top,11,14},dark);fill({l+1,top+1,9,12},face);
          for(int k=0;k<3;k++) fill({l+3,top+4+k*3,5,1},green);
        };
        if(!paste) { page(x-8,y-9,gold);page(x-2,y-4,cream); }
        else {
          fill({x-7,y-8,15,18},dark);
          page(x-5,y-6,clip.empty()?SDL_Color{161,164,152,255}:cream);
          fill({x-4,y-10,9,5},dark);
          fill({x-3,y-9,7,3},clip.empty()?SDL_Color{207,208,198,255}:gold);
        }
      };
      medal(button,!cutting && (mode==Select || mode==Drag),false);
      tile(cutButton,cutting);
      int cx=cutButton.x+cutButton.w/2,cy=cutButton.y+cutButton.h/2;
      for(int sign:{-1,1}) {
        for(int i=-4;i<=8;++i) fill({cx+sign*i*2/3-1,cy-i-1,3,2},cream);
        for(int u=-3;u<=3;++u) for(int v=-3;v<=3;++v)
          if(u*u+v*v<=11) fill({cx+4*sign+u,cy+5+v,1,1},u*u+v*v<4?dark:gold);
      }
      if(!library && SDL_PointInRect(&mouse,&cutButton)) bar(118,cutButton.y,141,"Cut  (Ctrl+X)",cream);
      medal(pasteButton,mode==Paste,true);
      if(!library && SDL_PointInRect(&mouse,&button)) bar(92,button.y,141,"Copy  (Ctrl+C)",cream);
      else if(!library && !clip.empty() && SDL_PointInRect(&mouse,&pasteButton)) bar(92,pasteButton.y,141,"Paste  (Ctrl+V)",cream);
    }
    if(library) {drawLibrary();return;}
    if(mode==Idle) return;
    std::string line;
    SDL_Color c=cream;
    if(mode==Select) line=std::string(selectPlan?"Blueprint: ":cutting?"Cut: ":"Copy: ")+"click an item  |  Drag an area  |  Shift+click an exhibit  |  Right-click to cancel";
    if(mode==Drag) line="Selection: "+std::to_string(abs(ax-bx)+1)+" x "+std::to_string(abs(ay-by)+1)+(cutting?"   |   Release to move":"   |   Release to copy");
    if(mode==Paste) {
      line="Paste  "+std::to_string(clip.width)+" x "+std::to_string(clip.height)+"   |   Q/E rotate   |   Right-click cancels   |   ";
      if(cutting) line="Move  "+std::to_string(clip.width)+" x "+std::to_string(clip.height)+"   |   X "+std::to_string(ox-fromX)+"   Y "+std::to_string(oy-fromY)+"   |   ";
      if(clip.skipped) line+="Skipped "+std::to_string(clip.skipped)+(clip.skippedWalls?" (fence gaps!) | ":" | ");
      if(!onMap) line+="Move over the map";
      else if(valid) {line+=cutting?(!extraPath.empty()?"Click to include gold path strip":"Click to move (no Undo)  |  Right-click cancels"):"$"+std::to_string(cost);c={152,255,153,255};}
      else {line+=reason;c={255,161,126,255};}
    }
    int width=std::min(588,area.w-150);
    bar((area.w-width)/2,area.h-113,width,line,c);
  }
};
static ZooCopy copyTool;
