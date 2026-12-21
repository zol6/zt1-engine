// Temporary relocation uses the original animal and its crate artwork.
// Placement is a preview only until click, so cancel or saving during
// selection cannot leave the animal at the cursor.
struct AnimalCrateTool {
  int id=-1, px=0, py=0;
  bool onMap=false, swallow=false;

  bool available(const Animals::Member &m) const {
    return !m.egg && !m.dying && !m.takenAway && !m.hidden && !m.inside &&
           m.caughtBy<0 && m.victim<0 && m.claimedBy<0 && m.showTank<0 &&
           !m.rampaging && !m.tranquilised && m.mauling<0 && !m.escaped;
  }
  void start(int animal) {
    auto *m=g_world->getAnimals().member(animal);
    if(!Features::manualCrates || !m) return;
    if(id==animal) {id=-1;return;}
    if(!available(*m) || !ZooCopy::canStart(*g_world)) {
      g_hud->showMessage("This animal cannot be crated right now.");
      return;
    }
    copyTool.cancel();
    g_hud->dropPicks();
    g_hud->bulldozerOff();
    Management::state.open=false;
    g_world->hoverOff();
    id=animal;
    onMap=false;
  }
  bool target(World &w,int &x,int &y) const {
    float wx=0,wy=0;
    if(!w.groundAt(px,py,wx,wy)) return false;
    x=int(std::floor(wx)); y=int(std::floor(wy));
    return w.getMap().getTile(x,y)!=nullptr;
  }
  bool fits(World &w,int x,int y) const {
    auto &map=w.getMap();
    auto &f=w.getFences();
    const auto *tile=map.getTile(x,y);
    if(!tile || f.tileFit(x,y,map)!=Fences::Fit::Ok || w.getTerrainTool().isWater(x,y) ||
       map.isPath(x,y) || w.getWalkways().at(x,y) || w.getIndex().blocked(x,y)) return false;
    for(int h:tile->cornerHeight) if(h!=tile->height) return false;
    if(const auto *e=f.exhibit(f.exhibitAt(x,y)); e && (e->tank || e->show)) return false;
    for(auto edge:{Fences::Edge{true,x,y},Fences::Edge{true,x,y+1},
                   Fences::Edge{false,x,y},Fences::Edge{false,x+1,y}})
      if(const auto *p=f.at(edge);p && p->gate) return false;
    auto here=[&](auto &a){return int(a.x)==x && int(a.y)==y;};
    for(const auto &a:w.getAnimals().members()) if(a.id!=id && here(a)) return false;
    for(const auto &s:w.getStaff().members()) if(here(s)) return false;
    for(const auto &g:w.getGuests().guests()) if(!g.hidden && here(g)) return false;
    for(const auto &i:w.getItems().items()) if(here(i)) return false;
    return true;
  }
  bool put(World &w,int x,int y) {
    auto &a=w.getAnimals();
    auto *m=a.member(id);
    if(!m || !available(*m) || !ZooCopy::canStart(w) || !fits(w,x,y)) return false;
    const int old=m->exhibit;
    a.box(id);
    m->stored=true;
    m->boxTimer=m->boxCheck=m->rattleLeft=0;
    m->x=x+.5f; m->y=y+.5f;
    m->swimZ=m->swimTo=0;
    m->exhibit=-1;
    m->foodItem=m->building=m->huntAnimal=m->fleeFrom=-1;
    m->sleeping=false;
    a.markDirty(old);
    w.reindex();
    id=-1;
    return true;
  }
  bool input(const Input &in,UiTransform t) {
    if(in.type!=InputType::POSITIONED) return false;
    if(in.event==InputEvent::LEFT_RELEASE && swallow) {swallow=false;return true;}
    if(id<0) return false;
    if(!Features::manualCrates || ZooCopy::busy()) {id=-1;return false;}
    if(in.event==InputEvent::RIGHT_CLICK) {id=-1;return true;}
    px=in.x;py=in.y;
    onMap=!g_hud->isOverHud(int((px-t.offsetX)/t.scale),int((py-t.offsetY)/t.scale));
    if(!onMap) {
      if(in.event==InputEvent::LEFT_CLICK) id=-1;
      return false;
    }
    if(in.event==InputEvent::LEFT_CLICK) {
      swallow=true;
      int x,y;
      if(!target(*g_world,x,y) || !put(*g_world,x,y))
        g_hud->showMessage("Choose a free, flat, dry tile away from gates.");
      else g_hud->showMessage("Crated. Use Move Animal to release in an exhibit.",{255,240,161,255});
      return true;
    }
    return in.event==InputEvent::CURSOR_MOVE || in.event==InputEvent::LEFT_RELEASE;
  }
  void draw(SDL_Renderer *r) {
    if(id<0) return;
    if(!Features::manualCrates || ZooCopy::busy() || copyTool.mode!=ZooCopy::Idle || copyTool.library) {id=-1;return;}
    auto &w=*g_world;
    auto *m=w.getAnimals().member(id);
    if(!m || !available(*m) || !ZooCopy::canStart(w)) {id=-1;return;}
    if(!onMap) return;
    int x,y;
    if(!target(w,x,y)) return;
    auto *tile=w.getMap().getTile(x,y);
    SDL_Color tint=fits(w,x,y)?SDL_Color{111,255,140,255}:SDL_Color{255,84,65,255};
    SDL_FPoint outline[5];
    for(int k=0;k<4;++k) {
      int sx,sy;
      w.pointToWindow(x+int(k==1||k==2),y+int(k>=2),tile->cornerHeight[k],sx,sy);
      outline[k]={float(sx),float(sy)};
    }
    outline[4]=outline[0];
    SDL_SetRenderDrawColor(r,tint.r,tint.g,tint.b,255);
    SDL_RenderLines(r,outline,5);
    int sx,sy;
    w.pointToWindow(x+.5f,y+.5f,tile->height,sx,sy);
    if(auto *art=w.getAnimals().crate(*m)) {
      float ax,ay;
      SDL_GetRenderScale(r,&ax,&ay);
      const float scale=std::max(std::abs(outline[1].x-outline[3].x),
                                 std::abs(outline[0].x-outline[2].x))/64.f;
      if(scale<=0) return;
      SDL_SetRenderScale(r,scale,scale);
      art->drawAnchored(r,sx/scale,sy/scale,CompassDirection::SE,&tint,0);
      SDL_SetRenderScale(r,ax,ay);
    }
  }
};
static AnimalCrateTool crateTool;
