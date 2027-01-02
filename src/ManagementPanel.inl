namespace Management {
struct Row {
  int id;
  std::string name;
  int values[4];
  std::string animal;
};
struct Panel {
  SDL_Rect icon{4,59,43,43}, menu{52,55,216,29+34*Count+4}, table{};
  SDL_Point mouse{-1,-1}, drag{};
  int first=0, sort=0, width=0, height=0, frames=0, fps=0;
  bool descending=false, dragging=false, placed=false;
  Uint64 updated=0, sample=0;
  std::vector<Row> rows;
  int emptyCount=0, singleCount=0;

  void refresh(World &w) {
    rows.clear();
    emptyCount=singleCount=0;
    auto &items=w.getItems();
    for(const auto &e:w.getFences().exhibits()) {
      if(!e.named || e.pocket) continue;
      if(state.enabled[Population]) {
        auto &animals=w.getAnimals();
        int count=animals.countIn(e.id);
        if(count>1) continue;
        Row row{e.id,e.name,{count},{}};
        if(count==0) ++emptyCount;
        else {
          ++singleCount;
          for(const auto &m:animals.members())
            if(m.exhibit==e.id && m.id!=animals.carried) { row.animal=m.name; break; }
        }
        rows.push_back(row);
        continue;
      }
      int assigned=0;
      for(const auto &m:w.getStaff().members()) {
        auto kind=w.getStaff().types()[m.type].kind;
        if(kind!=Staff::Kind::Keeper && kind!=Staff::Kind::Trainer && kind!=Staff::Kind::Scientist) continue;
        if(std::find(m.exhibits.begin(),m.exhibits.end(),e.id)!=m.exhibits.end()) ++assigned;
      }
      rows.push_back({e.id,e.name,{w.getAnimals().countIn(e.id),int(std::ceil(items.foodIn(e.id))),
                         int(items.ofKind(ZooItems::Kind::Dung,e.id).size()),assigned}});
    }
    std::stable_sort(rows.begin(),rows.end(),[&](const Row &a,const Row &b){
      if(state.enabled[Population] && a.values[0]!=b.values[0]) return a.values[0]<b.values[0];
      if(state.enabled[Population] || sort==0) return descending ? a.name>b.name : a.name<b.name;
      return descending ? a.values[sort-1]>b.values[sort-1] : a.values[sort-1]<b.values[sort-1];
    });
    first=std::clamp(first,0,std::max(0,int(rows.size())-10));
    updated=SDL_GetTicks();
  }

  static constexpr int cols[]={7,142,201,252,304,371};
  void position(int x,int y) {
    table.x=std::clamp(x,50,std::max(50,width-table.w-4));
    table.y=std::clamp(y,0,std::max(0,height-table.h-38));
  }
  bool handle(const Input &in,UiTransform t) {
    if(in.type!=InputType::POSITIONED || g_hud->hasDialog() || g_hud->hasPopup() ||
       g_hud->optionsOpen() || g_console.isOpen()) { dragging=false; return false; }
    SDL_Point p{int((in.x-t.offsetX)/t.scale),int((in.y-t.offsetY)/t.scale)};
    mouse=p;
    state.hoverX=state.hoverY=-1;
    auto &s=state;
    bool click=in.event==InputEvent::LEFT_CLICK;
    if(dragging) {
      position(p.x-drag.x,p.y-drag.y);
      if(in.event==InputEvent::LEFT_RELEASE) dragging=false;
      return true;
    }
    // A drag started on the map or in a game window still needs its release.
    if(in.event==InputEvent::LEFT_RELEASE || in.event==InputEvent::RIGHT_RELEASE) return false;
    if(SDL_PointInRect(&p,&icon)) {
      if(click) s.open=!s.open;
      return true;
    }
    if(s.open && SDL_PointInRect(&p,&menu)) {
      int row=(p.y-menu.y-29)/34;
      if(click && p.y<menu.y+27 && p.x>=menu.x+menu.w-28) s.open=false;
      else if(click && p.y>=menu.y+29 && row<Count) {
        s.enabled[row]=!s.enabled[row];
        if((row==Overview || row==Population) && s.enabled[row]) {
          s.enabled[row==Overview?Population:Overview]=false;
          first=0;
          refresh(*g_world);
        }
        if(row==Move) s.target=-1;
      }
      return true;
    }
    if((s.enabled[Overview] || s.enabled[Population]) && SDL_PointInRect(&p,&table)) {
      int x=p.x-table.x,y=p.y-table.y;
      if(in.event==InputEvent::SCROLL_DOWN || in.event==InputEvent::SCROLL_UP)
        first=std::clamp(first+(in.event==InputEvent::SCROLL_DOWN?1:-1),0,std::max(0,int(rows.size())-10));
      if(!click) return true;
      if(y<26) {
        if(x>table.w-29) s.enabled[Overview]=s.enabled[Population]=false;
        else { dragging=true; drag={x,y}; }
      } else if(y<48) {
        if(s.enabled[Population]) return true;
        for(int i=0;i<5;i++) if(x>=cols[i] && x<cols[i+1]) {
          descending=sort==i?!descending:i!=0;
          sort=i; first=0; refresh(*g_world); break;
        }
      } else {
        int n=first+(y-48)/20;
        if(n<int(rows.size()) && n<first+10) {
          auto *e=g_world->getFences().exhibit(rows[n].id);
          if(e && !e->tiles.empty()) {
            float x0=0,y0=0;
            for(auto [tx,ty]:e->tiles) { x0+=tx+.5f; y0+=ty+.5f; }
            x0/=e->tiles.size(); y0/=e->tiles.size();
            auto *tile=g_world->getMap().getTile(int(x0),int(y0));
            g_world->getRenderer().centreOnWorld(x0,y0,tile?float(tile->height):0.f);
          }
        }
      }
      return true;
    }
    if(s.enabled[Doors] && !g_hud->isOverHud(p.x,p.y)) {
      float x,y;
      if(g_world->groundAt(in.x,in.y,x,y)) { s.hoverX=int(x); s.hoverY=int(y); }
    }
    if(click && p.x<50) s.open=false;
    if(s.enabled[Move] && in.event==InputEvent::RIGHT_CLICK && g_hud->isPanelOpen(17) &&
       !g_hud->isOverHud(p.x,p.y) && g_hud->shownStaffId()>=0) {
      float wx,wy;
      int id=g_hud->shownStaffId();
      if(g_world->groundAt(in.x,in.y,wx,wy) &&
         g_world->getStaff().walkTo(id,int(wx),int(wy),g_world->getMap(),g_world->getFences())) {
        s.target=id; s.gx=int(wx); s.gy=int(wy); s.until=SDL_GetTicks()+1200;
      } else g_hud->showMessage("Cannot move this worker there.");
      return true;
    }
    return false;
  }

  void draw(SDL_Renderer *r,ResourceManager *rm,SDL_Rect area) {
    if(!g_world || g_hud->optionsOpen()) return;
    auto &s=state;
    s.selected=g_hud->isPanelOpen(17)?g_hud->shownStaffId():-1;
    width=area.w; height=area.h;
    const auto now=SDL_GetTicks();
    if(!sample || now-sample>2000) { sample=now; frames=0; }
    ++frames;
    if(now-sample>=500) {
      fps=int(1000.*frames/(now-sample)+.5); frames=0; sample=now;
    }
    const SDL_Color dark{19,34,23,255}, green{54,77,52,255}, rim{118,144,99,255},
      gold{255,220,110,255}, cream{255,244,192,255}, ink{64,49,21,255},
      red{255,103,84,255}, lime{135,249,117,255};
    auto fill=[&](SDL_Rect box,SDL_Color c) {
      if(!RenderSettings::drawsUiArt()) return;
      SDL_SetRenderDrawColor(r,c.r,c.g,c.b,255); ZT_RenderFillRect(r,&box);
    };
    auto box=[&](SDL_Rect b,SDL_Color c) {
      fill(b,dark);fill({b.x+1,b.y+1,b.w-2,b.h-2},rim);
      fill({b.x+2,b.y+2,b.w-4,b.h-4},c);
    };
    auto text=[&](int x,int y,int maxWidth,const std::string &str,SDL_Color c) {
      if(!RenderSettings::drawsUiText() || str.empty()) return;
      auto *tex=rm->getStringTexture(r,7002,str,c,7003,false);
      if(!tex) return;
      int w=0,h=0; rm->getTextSize(tex,&w,&h);
      if(w<=0 || h<=0) return;
      float scale=std::min({1.f,float(maxWidth)/w,16.f/h});
      SDL_Rect dst{x,y-int(h*scale)/2,int(w*scale),int(h*scale)};
      ZT_RenderCopy(r,tex,nullptr,&dst);
    };
    if(s.enabled[Doors] && s.missingPath) {
      int x=std::min(width-170,mouse.x+16),y=std::max(0,mouse.y-28);
      box({x,y,166,24},ink); text(x+6,y+12,153,"No path to entrance",cream);
    }
    if(s.enabled[FPS]) {
      box({width-84,5,78,24},dark);
      text(width-76,17,64,fps?std::to_string(fps)+" FPS":"-- FPS",fps>=50?lime:fps>=30?gold:red);
    }
    if(s.enabled[Condition]) {
      int x=width/2-137,y=height-79;
      box({x,y,274,24},dark);
      text(x+10,y+12,57,"Good",lime); text(x+70,y+12,59,"Worn",gold);
      text(x+130,y+12,60,"Broken",red); text(x+202,y+12,65,"Fixed",{205,205,205,255});
    }
    if(s.enabled[Move]) {
      int x=width/2-134,y=height-(s.enabled[Condition]?107:79);
      box({x,y,268,24},dark);
      text(x+9,y+12,250,s.selected<0?"Move Staff: select a worker":"Right-click a destination",gold);
    }
    if(s.enabled[Overview] || s.enabled[Population]) {
      const bool pop=s.enabled[Population];
      if(now-updated>=500) refresh(*g_world);
      int n=std::min(10,int(rows.size())-first);
      table.w=378;table.h=72+n*20;
      position(placed?table.x:width-390,placed?table.y:43);placed=true;
      int x=table.x,y=table.y;
      box(table,green);
      text(x+10,y+13,340,pop?"Empty: "+std::to_string(emptyCount)+"     One animal: "+std::to_string(singleCount):"Exhibit Overview",gold);
      text(x+table.w-19,y+13,15,"X",gold);
      fill({x+6,y+26,366,22},{199,178,107,255});
      const char *names[]={"Exhibit","Animals","Food","Dung","Keepers"};
      if(pop) {
        text(x+10,y+37,127,"Exhibit",ink);
        text(x+145,y+37,80,"Population",ink);
        text(x+230,y+37,136,"Animal",ink);
      } else for(int i=0;i<5;i++)
        text(x+cols[i]+3,y+37,cols[i+1]-cols[i]-6,std::string(names[i])+(sort==i?(descending?" -":" +"):""),ink);
      for(int j=0;j<n;j++) {
        const auto &row=rows[first+j];
        SDL_Rect b{x+6,y+48+j*20,366,20};
        fill(b,SDL_PointInRect(&mouse,&b)?gold:j%2?SDL_Color{232,217,161,255}:cream);
        text(x+10,b.y+10,127,row.name,ink);
        if(pop) {
          text(x+145,b.y+10,80,row.values[0]?"1 animal":"Empty",
               row.values[0]?SDL_Color{123,74,8,255}:SDL_Color{164,37,23,255});
          text(x+230,b.y+10,136,row.animal,ink);
          continue;
        }
        for(int i=0;i<4;i++) {
          int v=row.values[i];
          bool alert=(i==2 && v>=5) || ((i==1 || i==3) && !v && row.values[0]);
          text(x+cols[i+1]+7,b.y+10,43,std::to_string(v),alert?SDL_Color{178,35,22,255}:ink);
        }
      }
      text(x+10,y+table.h-12,350,n?std::to_string(first+1)+"-"+std::to_string(first+n)+" / "+
        std::to_string(rows.size())+"    Click row to locate    |    Wheel to scroll":pop?"No empty or single-animal exhibits":"No exhibits",cream);
    }
    // Round toolbar medallion and stacked isometric layers.
    for(int k=-21;k<=21;k++) {
      int dx=int(std::sqrt(441-k*k));
      fill({25-dx,80+k,2*dx+1,1},dark);
      if(abs(k)<20) {
        dx=int(std::sqrt(400-k*k));
        fill({25-dx,80+k,2*dx+1,1},k<0?rim:green);
      }
      if(abs(k)<17) {
        dx=int(std::sqrt(289-k*k));
        fill({25-dx,80+k,2*dx+1,1},s.open?ink:dark);
      }
    }
    for(int k=2;k>=0;k--) for(int j=-6;j<=6;j++) {
      int dx=13-2*abs(j);
      fill({25-dx,74+k*6+j,2*dx+1,1},dark);
      if(dx>2) fill({27-dx,74+k*6+j,2*dx-3,1},k==0?cream:k==1?gold:lime);
    }
    if(!s.open && SDL_PointInRect(&mouse,&icon)) {
      box({51,67,144,25},dark);text(58,79,132,"Zoo Management",cream);
    }
    if(!s.open) return;
    box(menu,green);
    text(64,69,166,"Zoo Management",gold); text(248,69,16,"X",gold);
    const char *titles[]={"Exhibit Overview","Staff Routes","Move Staff","Entrance Access","Fence Condition","Show FPS","Empty & Single Exhibits"};
    for(int i=0;i<Count;i++) {
      SDL_Rect b{58,84+34*i,204,31};
      box(b,SDL_PointInRect(&mouse,&b)?rim:dark);
      text(70,b.y+15,151,titles[i],cream);
      box({232,b.y+6,19,19},green);
      if(s.enabled[i]) {
        for(int j=0;j<4;j++) fill({235+j,b.y+14+j,2,2},lime);
        for(int j=0;j<9;j++) fill({239+j,b.y+17-j,2,2},lime);
      }
    }
  }
};
static Panel panel;
} // namespace Management
