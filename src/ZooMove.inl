  int grabX=-1,grabY=-1;
  int pivotX() const { return cutting && grabX>=0 ? grabX : clip.width/2; }
  int pivotY() const { return cutting && grabY>=0 ? grabY : clip.height/2; }
  std::vector<XY> extraPath;
  // A short shift may run into the path bordering a rectangular pen.
  // Offer to carry that strip too, without ever claiming another enclosure.
  bool planCut(World &w,bool commit,ZooCopy *proposal=nullptr) {
    extraPath.clear();
    if(relocate(w,commit)) return true;
    const int dx=ox-fromX,dy=oy-fromY;
    if(commit || !clip.land || clip.walls.empty() || (dx!=0)==(dy!=0) ||
       abs(dx)>=clip.width || abs(dy)>=clip.height ||
       clip.cells.size()!=size_t(clip.width*clip.height)) return false;
    int x1=fromX+clip.width-1,y1=fromY+clip.height-1;
    auto extra=[&](int x,int y){return x<fromX || x>x1 || y<fromY || y>y1;};
    bool path=false;
    for(int n=1;n<=4;n++) {
      int l=fromX-(dx<0?n:0),r=x1+(dx>0?n:0);
      int t=fromY-(dy<0?n:0),b=y1+(dy>0?n:0);
      for(int y=t;y<=b;y++) for(int x=l;x<=r;x++) if(extra(x,y)) {
        if(w.fences.exhibitAt(x,y)>=0 || !w.fences.insideZoo(x,y)) return false;
        if(w.worldMap.isPath(x,y)) path=true;
      }
      if(!path) continue;
      ZooCopy candidate;
      candidate.cutting=true;
      if(!candidate.capture(w,l,t,r,b)) continue;
      if(candidate.clip.walls.size()!=clip.walls.size()) return false;
      for(int id:cutIds) if(std::find(candidate.cutIds.begin(),candidate.cutIds.end(),id)==candidate.cutIds.end())
        return false;
      for(int id:candidate.cutIds) {
        auto *o=w.placedObjects.byId(id);
        if(!o) return false;
        if(extra(int(o->x),int(o->y)) &&
           (o->className!="objects" || o->subClass!="other" || o->structure))
          return false;
      }
      candidate.ox=l+dx;candidate.oy=t+dy;
      if(!candidate.relocate(w,false)) continue;
      for(auto &cell:candidate.clip.cells) if(extra(l+cell.x,t+cell.y))
        extraPath.emplace_back(l+cell.x,t+cell.y);
      if(proposal) *proposal=std::move(candidate);
      reason.clear();
      return true;
    }
    return false;
  }
  bool confirmPath(World &w) {
    ZooCopy proposal;
    if(!planCut(w,false,&proposal) || extraPath.empty()) return false;
    ignoreRelease=false;
    g_hud->askConfirm("Move the highlighted path strip and its furniture too? This cannot be undone.",
      [this,proposal=std::move(proposal)]() mutable {
        if(!g_world || !cutting || mode!=Paste || !canStart(*g_world)) return;
        if(!proposal.relocate(*g_world,true)) {g_hud->showMessage(proposal.reason);return;}
        cancel();
        Sound::get().play("sounds/place");
      });
    return g_hud->hasDialog();
  }
  bool cutting=false;
  SDL_Rect cutButton{};
  int fromX=0,fromY=0;
  std::vector<int> cutIds;
  void discardCut() {
    if(cutting && mode==Paste) clip={};
    cutting=false;cutIds.clear();extraPath.clear();grabX=grabY=-1;
  }

  // Nothing is removed until every source and destination check has passed.
  // Read live entities at commit, since the simulation can run during preview.
  bool relocate(World &w,bool commit) {
    auto &map=w.worldMap;
    auto &f=w.fences;
    int dx=ox-fromX,dy=oy-fromY;
    if(!dx && !dy) return fail("Choose a different destination");
    std::set<XY> src,dst;
    std::set<int> pens;
    std::map<Edge,Fences::Piece> walls;
    auto inside=[&](int x,int y){
      return map.getTile(x,y) && f.insideZoo(x,y) && !w.walkways.at(x,y) &&
        (x!=w.zooReader.getEntranceX() || y!=w.zooReader.getEntranceY());
    };
    for(auto &c:clip.cells) {
      int x=fromX+c.x,y=fromY+c.y;
      if(w.index.at(x,y)==WorldIndex::What::Filter || w.index.at(x,y)==WorldIndex::What::Base)
        return fail("Fixed structure in the way");
      if(!inside(x,y) || !inside(x+dx,y+dy)) return fail("Outside zoo or protected ground");
      if(!c.path.empty() && f.tileFit(x,y,map,true)!=Fences::Fit::Ok)
        return fail("Protected path");
      if(w.pathTypeAt(x,y)!=c.path) return fail("Source changed - select again");
      src.emplace(x,y); dst.emplace(x+dx,y+dy);
      int id=f.exhibitAt(x,y);
      if(id>=0) pens.insert(id);
    }
    for(int id:pens) {
      auto *pen=f.exhibit(id);
      if(!pen || pen->tank || !std::includes(src.begin(),src.end(),pen->tiles.begin(),pen->tiles.end()))
        return fail("Select the entire exhibit (Shift+click)");
    }
    auto touches=[](const std::set<XY> &cells,Edge e) {
      return cells.count({e.x,e.y}) || cells.count({e.x-int(!e.alongX),e.y-int(e.alongX)});
    };
    if(clip.land) for(auto &[e,p]:f.pieces()) if(touches(src,e)) {
      if(f.types()[p.type].zooWall || p.tank>=0 || f.types()[p.type].tank)
        return fail("Protected wall or tank");
      for(int id:{f.exhibitAt(e.x,e.y),f.exhibitAt(e.x-int(!e.alongX),e.y-int(e.alongX))})
        if(id>=0 && !pens.count(id)) return fail("Include the exhibit sharing this fence");
      walls.emplace(e,p);
    }
    if(walls.size()!=clip.walls.size()) return fail("Fence layout changed - select again");
    for(auto &p:clip.walls) {
      auto it=walls.find({p.edge.alongX,p.edge.x+fromX,p.edge.y+fromY});
      if(it==walls.end() || it->second.type!=p.type || it->second.gate!=p.gate)
        return fail("Fence changed - select again");
    }
    for(auto &[e,p]:f.pieces()) if(touches(dst,e) && !walls.count(e))
      return fail("Another fence is in the way");
    for(auto [x,y]:dst) if(!src.count({x,y})) {
      if(f.tileFit(x,y,map,true)!=Fences::Fit::Ok || f.exhibitAt(x,y)>=0 ||
         w.index.blocked(x,y) || map.isPath(x,y)) return fail("Blocked tile: "+std::to_string(x)+", "+std::to_string(y));
      if(!clip.land && (!w.canLayPath(x,y) || w.terrain.isWater(x,y)))
        return fail("Path needs clear, dry ground");
    }
    if(cutIds.size()!=clip.things.size()) return fail("Select again");
    for(size_t i=0;i<cutIds.size();++i) {
      auto *o=w.placedObjects.byId(cutIds[i]);
      auto &t=clip.things[i];
      if(!o || !usable(*o,w) || o->x!=t.x+fromX || o->y!=t.y+fromY ||
          o->facing!=t.facing || PlacedObjects::fileOf(*o)!=t.file)
        return fail("Object changed - select again");
      if(o->visitorsNow>0) return fail("Wait for visitors to leave");
      if(src.empty() && w.objectFit(t.file,t.x+ox,t.y+oy,t.facing)!=Fences::Fit::Ok)
        return fail("Object blocked");
      if(src.empty() && f.exhibitAt(int(o->x),int(o->y))!=f.exhibitAt(int(o->x)+dx,int(o->y)+dy))
        return fail("Move the whole exhibit or stay within it");
    }
    auto selected=[&](float x,float y){return src.count({int(x),int(y)})!=0;};
    auto landing=[&](float x,float y){return dst.count({int(x),int(y)})!=0;};
    for(auto &o:w.placedObjects.objects()) if(!o.fence && (selected(o.x,o.y)||landing(o.x,o.y)) &&
        std::find(cutIds.begin(),cutIds.end(),o.id)==cutIds.end())
      return fail("Include the entire object or clear the area");
    for(auto &o:w.placedObjects.objects()) if(!o.fence && !selected(o.x,o.y) && !src.empty()) {
      auto [fx,fy]=w.footprintOf(PlacedObjects::fileOf(o));
      if(o.facing&2) std::swap(fx,fy);
      for(int y=int(o.y-fy*.25f+.01f);y<=int(o.y+fy*.25f-.01f);++y)
        for(int x=int(o.x-fx*.25f+.01f);x<=int(o.x+fx*.25f-.01f);++x)
          if(src.count({x,y})) return fail("Include the entire "+o.typeName);
    }
    for(auto &a:w.animals.members()) {
      if(pens.count(a.exhibit)) {
        if(!selected(a.x,a.y)) return fail("Return loose animals first");
      } else if(selected(a.x,a.y)||landing(a.x,a.y)) return fail("Animal in the way");
      if(src.empty() && std::find(cutIds.begin(),cutIds.end(),a.buildingGoal)!=cutIds.end())
        return fail("Wait for the animal to finish");
    }
    for(auto &g:w.guests.guests()) {
      if(landing(g.x,g.y) && !selected(g.x,g.y)) return fail("Guest in the way");
      if(selected(g.x,g.y) && (g.hidden || g.state==Guests::State::Using || g.state==Guests::State::Caught))
        return fail("Wait for guests to finish");
      if(g.building>=0 && g.building<int(w.placedObjects.objects().size()) &&
         std::find(cutIds.begin(),cutIds.end(),w.placedObjects.objects()[g.building].id)!=cutIds.end())
        return fail("A guest is using this object");
    }
    for(auto &m:w.staff.members()) if(landing(m.x,m.y)&&!selected(m.x,m.y))
      return fail("Employee in the way");
    for(auto &i:w.items.items()) if(landing(i.x,i.y)&&!selected(i.x,i.y))
      return fail("Food or litter in the way");
    for(auto &p:clip.walls) if(p.gate) {
      auto e=target(p);
      int x=e.x-int(!e.alongX),y=e.y-int(e.alongX);
      if(!inside(e.x,e.y)||!inside(x,y)) return fail("Gate outside zoo");
      for(auto [u,v]:{XY{x,y},XY{e.x,e.y}}) if(!dst.count({u,v}) && !src.count({u,v}) &&
          (w.index.blocked(u,v)||f.exhibitAt(u,v)>=0||w.terrain.isWater(u,v)))
        return fail("Gate exit blocked");
    }
    if(!commit) return true;

    // Snapshot before writing. Each exposed strip takes the ground displaced
    // at the far end of its translation chain, including sloped corners.
    std::map<XY,MapTile> ground;
    for(auto [x,y]:src) ground[{x+dx,y+dy}]=*map.getTile(x,y);
    for(auto [x,y]:src) if(!dst.count({x,y})) {
      int u=x,v=y;
      do { u+=dx;v+=dy; } while(src.count({u,v}));
      ground[{x,y}]=*map.getTile(u,v);
    }
    if(clip.land) for(auto &[xy,t]:ground) *map.getTileMutable(xy.first,xy.second)=t;
    for(auto [x,y]:src) if(map.isPath(x,y)) map.setPath(x,y,"");
    for(auto &c:clip.cells) if(!c.path.empty()) map.setPath(ox+c.x,oy+c.y,c.path);
    for(auto &[e,p]:walls) f.edges.erase(e);
    for(auto &[e,p]:walls) {
      p.ownerX+=dx;p.ownerY+=dy;
      f.edges.emplace(Edge{e.alongX,e.x+dx,e.y+dy},p);
    }
    if(!walls.empty()) {++f.edgeVersion;f.sharedPortalCache.clear();}
    for(int id:pens) {
      auto *pen=f.exhibit(id);
      std::set<XY> moved;
      for(auto [x,y]:pen->tiles) moved.emplace(x+dx,y+dy);
      pen->tiles.swap(moved);
      if(pen->closingSet) {pen->closing.x+=dx;pen->closing.y+=dy;}
    }
    for(int id:cutIds) {
      auto *o=w.placedObjects.byId(id);
      o->x+=dx;o->y+=dy;
    }
    for(auto &i:w.items.list) if(selected(i.x,i.y)) {i.x+=dx;i.y+=dy;}
    for(auto &a:w.animals.mutableMembers()) if(pens.count(a.exhibit)) {
      a.x+=dx;a.y+=dy;
      for(auto &[x,y]:a.path) {x+=dx;y+=dy;}
      if(a.tileX>=0) {a.tileX+=dx;a.tileY+=dy;}
      if(a.drinkX>=0) {a.drinkX+=dx;a.drinkY+=dy;}
      if(a.drinkGoX>=0) {a.drinkGoX+=dx;a.drinkGoY+=dy;}
    }
    for(auto &[xy,t]:ground) map.updateSideCodesAround(xy.first,xy.second);
    map.touch();
    w.animals.markDirty();
    w.reindex();
    if(!src.empty()) for(auto &m:w.staff.members()) {
      bool move=selected(m.x,m.y);
      if(move || pens.count(m.visit) || selected(m.goalX,m.goalY) || landing(m.goalX,m.goalY) ||
         (m.job==Staff::Job::Fence && walls.count(m.jobEdge))) {
        w.staff.moveTo(m.id,m.x+(move?dx:0),m.y+(move?dy:0));
        w.staff.placed(m.id,map,f);
      }
    }
    const int selectedGuest=w.guests.selected;
    for(auto &g:w.guests.mutableGuests()) {
      if(selected(g.x,g.y)) w.guests.putDown(g.id,g.x+dx,g.y+dy);
      else if(!g.hidden && (g.state==Guests::State::Walking || g.state==Guests::State::Leaving))
        for(size_t i=g.pathAt;i<g.path.size();++i) {
          auto [x,y]=g.path[i];
          if(selected(x,y)||landing(x,y)) {w.guests.putDown(g.id,g.x,g.y);break;}
        }
    }
    w.guests.selected=selectedGuest;
    if(!src.empty()) w.staff.rebuildWorkList(map,f);
    w.reindex();
    w.undoSteps.clear();w.undoFresh=true;
    return true;
  }
