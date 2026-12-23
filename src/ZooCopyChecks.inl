    if (std::getenv("ZT_COPY_CHECKS")) {
      std::ofstream log(outDir+"/copy.txt");
      auto &w=*world;
      auto &tool=copyTool;
      auto &map=w.getMap();
      auto &f=w.getFences();
      auto &objs=w.getObjects().objects();
      std::vector<int> pens;
      for(auto &e:f.exhibits()) if(e.named && !e.pocket && !e.tank) pens.push_back(e.id);
      int failures=0;
      auto check=[&](bool ok,const std::string &name) {
        log<<(ok?"PASS ":"FAIL ")<<name<<std::endl;
        if(!ok) ++failures;
      };
      auto click=[&](int x,int y,InputEvent ev) {
        Input in{};in.event=ev;in.type=InputType::POSITIONED;
        in.position={x,y};in.x=x;in.y=y;
        gameInputs(renderer,rm,{in});
      };
      auto seek=[&](int &x,int &y) {
        for(y=2;y<map.getHeight()-2;++y) for(x=2;x<map.getWidth()-2;++x)
          if(f.insideZoo(x,y) && tool.place(w,x,y,1e9,false) &&
             std::none_of(tool.clip.cells.begin(),tool.clip.cells.end(),[&](const auto &c){
               return map.isPath(c.x+tool.ox,c.y+tool.oy);
             })) return true;
        return false;
      };
      auto verify=[&](std::string name,bool wantPen) {
        const auto count=objs.size(),walls=f.pieces().size(),animals=w.getAnimals().members().size();
        int x,y;
        if(!seek(x,y)) {
          std::map<std::string,int> why;
          for(int j=0;j<map.getHeight();++j) for(int i=0;i<map.getWidth();++i)
            if(!tool.place(w,i,j,1e9,false)) ++why[tool.reason];
          for(auto &[key,n]:why) log<<key<<"="<<n<<" ";
          log<<name<<" no free site "<<tool.reason<<std::endl;return false;}
        int price=tool.cost;
        int gates=0;
        for(auto &p:tool.clip.walls) gates+=p.gate;
        log<<name<<" at "<<x<<","<<y<<" cost "<<price<<" objects "<<tool.clip.things.size()
           <<" tiles "<<tool.clip.cells.size()<<" walls "<<tool.clip.walls.size()<<" gates "<<gates<<std::endl;
        std::vector<MapTile> before;
        for(auto &c:tool.clip.cells) before.push_back(*map.getTile(c.x+tool.ox,c.y+tool.oy));
        if(price>0) check(!tool.place(w,x,y,price-1,true),name+" refuses insufficient funds");
        if(!tool.place(w,x,y,1e9,true)) {log<<"commit failed "<<tool.reason<<std::endl;return false;}
        check(objs.size()==count+tool.clip.things.size() && f.pieces().size()==walls+tool.clip.walls.size() &&
              w.getAnimals().members().size()==animals,name+" new structures only");
        int paid=tool.cost;
        check(price==paid,name+" quote");
        bool same=true;
        for(auto &c:tool.clip.cells) {
          auto *t=map.getTile(c.x+tool.ox,c.y+tool.oy);
          if(tool.clip.land) {
            same &= t->terrainType==c.tile.terrainType;
            for(int k=0;k<4;k++) same &= t->cornerHeight[k]==c.tile.cornerHeight[k]+tool.dz;
          }
          same &= w.pathTypeAt(c.x+tool.ox,c.y+tool.oy)==c.path;
        }
        check(same,name+" ground and paths");
        if(wantPen) {
          auto c=tool.clip.cells.front();
          int id=f.exhibitAt(c.x+tool.ox,c.y+tool.oy);
          auto *e=f.exhibit(id);
          check(e && e->named && e->tiles.size()==tool.clip.cells.size(),name+" independent pen");
          for(auto &p:tool.clip.walls) if(p.gate) check(f.at(tool.target(p))->gate,name+" gate");
          if(e) log<<"created "<<e->name<<std::endl;
        }
        if(tool.clip.things.empty() && tool.clip.walls.empty() &&
           std::all_of(tool.clip.cells.begin(),tool.clip.cells.end(),[](const auto &c){return !c.path.empty();}))
          check(tool.place(w,x,y,0,true) && tool.cost==0,name+" identical overlap free");
        else check(!tool.place(w,x,y,1e9,true),name+" collision");
        auto money=w.undo();
        bool restored=money.construction==paid && objs.size()==count && f.pieces().size()==walls;
        for(size_t i=0;i<before.size();i++) {
          const auto &c=tool.clip.cells[i];
          auto *t=map.getTile(c.x+tool.ox,c.y+tool.oy);
          restored &= t->terrainType==before[i].terrainType && t->height==before[i].height &&
                      !map.isPath(c.x+tool.ox,c.y+tool.oy);
          for(int k=0;k<4;k++) restored &= t->cornerHeight[k]==before[i].cornerHeight[k];
        }
        check(restored,name+" undo and refund");
        return true;
      };
      log<<"enabled "<<Features::copyTool<<" zoo "<<map.getWidth()<<" pens "<<pens.size()<<" objects "<<objs.size()<<std::endl;
      const int chain=f.typeIndex("chainlnk");
      if(chain<0) return 71;
      for(int facing:{0,2,4,6}) {
        tool.clip={};tool.clip.width=tool.clip.height=1;
        tool.clip.walls.push_back({{facing%4==0,0,0},chain,facing,false});
        tool.clip.anchorSingleFence();
        for(int turn=0;turn<4;++turn) {
          const auto &p=tool.clip.walls.front();
          check(Fences::supportTile(p.edge,p.facing)==std::make_pair(0,0),
                "single fence follows cursor "+std::to_string(facing)+" turn "+std::to_string(turn));
          tool.clip.turn();
        }
        check(verify("single fence "+std::to_string(facing),false),"single fence placement");
      }
      tool.clip={};
      auto t=hudTransform(renderer);
      auto pressButton=[&](){int x=tool.button.x+14;
        int sx=int(x*t.scale+t.offsetX),sy=int((tool.button.y+14)*t.scale+t.offsetY);
        click(sx,sy,InputEvent::LEFT_CLICK);click(sx,sy,InputEvent::LEFT_RELEASE);
      };
      pressButton();
      check(tool.mode==ZooCopy::Select,"start via icon");
      auto key=[&](int k,SDL_Keymod mods) {
        auto saved=SDL_GetModState();
        SDL_SetModState(mods);
        Input in{};in.event=InputEvent::KEY_DOWN;in.type=InputType::BUTTON;in.key=k;
        tool.key(in);
        SDL_SetModState(saved);
      };
      if(!pens.empty()) {
        auto *e=f.exhibit(pens.front());
        auto cell=*std::next(e->tiles.begin(),e->tiles.size()/2);
        int x=cell.first,y=cell.second;
        auto *tile=map.getTile(x,y);
        w.getRenderer().centreOnWorld(x+.5f,y+.5f,tile->height);
        capture("copy_select");
        int sx,sy;w.pointToWindow(x+.5f,y+.5f,tile->height,sx,sy);
        auto saved=SDL_GetModState();
        SDL_SetModState(SDL_KMOD_SHIFT);
        click(sx,sy,InputEvent::LEFT_CLICK); click(sx,sy,InputEvent::LEFT_RELEASE);
        SDL_SetModState(saved);
        check(tool.mode==ZooCopy::Paste && tool.clip.exhibit && tool.clip.cells.size()==e->tiles.size(),"Shift click");
        key(SDLK_Q,SDL_KMOD_NONE);
        check(tool.turn==3,"Q reverse");
        key(SDLK_E,SDL_KMOD_NONE);
        check(tool.turn==0,"E forward");
        click(sx,sy,InputEvent::RIGHT_CLICK);
        key(SDLK_V,SDL_KMOD_CTRL);
        check(tool.mode==ZooCopy::Paste,"Ctrl+V");
        key(SDLK_C,SDL_KMOD_CTRL);
        check(tool.mode==ZooCopy::Select,"Ctrl+C");
      }
      int persisted=0;
      std::string save=outDir+"/copy-result.zoo";
      bool path=false;
      for(int y=1;y<map.getHeight() && !path;++y) for(int x=1;x<map.getWidth() && !path;++x)
        if(map.isPath(x,y) && tool.capture(w,x,y,x,y,-1,-1,true)) path=verify("path",false);
      check(path,"path copied "+tool.reason);
      if(path) {
        const auto one=tool.clip;
        auto second=one.cells.front();
        second.x=1;
        tool.clip.width=2;
        tool.clip.cells.push_back(second);
        int x,y;
        bool site=seek(x,y);
        check(site,"overlap site");
        if(site) {
          map.setPath(x-1,y,second.path);
          tool.clip.land=true;
          tool.clip.base=second.tile.height;
          const auto before=*map.getTile(x,y);
          const bool preview=tool.place(w,x,y,1e9,false);
          const int price=tool.cost;
          check(preview && !map.isPath(x,y) && price>=second.price,"partial overlap preview");
          check(tool.place(w,x,y,price,true) && tool.cost==price && w.pathTypeAt(x,y)==second.path,"partial overlap paste");
          auto refund=w.undo();
          check(refund.construction==price && w.pathTypeAt(x-1,y)==second.path && !map.isPath(x,y) &&
                map.getTile(x,y)->height==before.height && map.getTile(x,y)->terrainType==before.terrainType,"partial overlap undo");
          tool.clip=one;
          std::string other=second.path=="path"?"dirtpath":"path";
          map.setPath(x-1,y,other);
          check(tool.place(w,x-1,y,1e9,true) && tool.cost==second.price &&
                w.pathTypeAt(x-1,y)==second.path,"replace path");
          check(w.undo().construction==second.price && w.pathTypeAt(x-1,y)==other,"replace path undo");
          map.setPath(x-1,y,"");
        }
      }
      bool bench=false,building=false;
      for(int i=0;i<int(objs.size());i++) {
        const auto name=objs[i].typeName;
        bool isBench=name.find("bench")!=std::string::npos;
        bool isBuilding=objs[i].className=="building" && !w.getObjects().protectedGate(objs[i]);
        if((!bench && isBench) || (!building && isBuilding)) {
          if(!tool.capture(w,0,0,0,0,-1,i)) {log<<name<<" "<<tool.reason<<std::endl;continue;}
          if(isBench) {
            auto &o=objs[i];
            auto *t0=map.getTile(int(o.x),int(o.y));
            w.getRenderer().centreOnWorld(o.x,o.y,t0->height);
            capture("copy_bench_source");
            int mx,my;w.pointToWindow(o.x,o.y,t0->height,mx,my);
            bool picked=false;
            for(int j=0;j<20 && !picked;++j) for(int k=-10;k<=10 && !picked;++k) {
              if(tool.pickObject(w,mx+k,my-j)!=i) continue;
              pressButton();
              click(mx+k,my-j,InputEvent::LEFT_CLICK);
              click(mx+k,my-j,InputEvent::LEFT_RELEASE);
              picked=tool.mode==ZooCopy::Paste && tool.clip.things.size()==1 && tool.clip.things[0].file==PlacedObjects::fileOf(o);
            }
            check(picked,"bench mouse selection");
          }
          tool.clip.turn();
          if(verify(name,false)) {if(isBench) bench=true;else building=true;}
        }
        if(bench && building) break;
      }
      check(bench,"bench");check(building,"building");
      bool drag=false;
      for(int y=1;y<map.getHeight() && !drag;++y) for(int x=1;x<map.getWidth()-2 && !drag;++x) {
        if(!map.isPath(x,y) || !map.isPath(x+1,y)) continue;
        if(!tool.capture(w,x,y,x+1,y)) continue;
        auto *t0=map.getTile(x,y);
        w.getRenderer().centreOnWorld(x+.5f,y+.5f,t0->height);
        capture("copy_strip_source");
        int x0,y0,x1,y1;
        w.pointToWindow(x+.5f,y+.5f,t0->height,x0,y0);
        w.pointToWindow(x+1.5f,y+.5f,map.getTile(x+1,y)->height,x1,y1);
        pressButton();
        click(x0,y0,InputEvent::LEFT_CLICK);
        click(x1,y1,InputEvent::CURSOR_MOVE);
        click(x1,y1,InputEvent::LEFT_RELEASE);
        check(tool.mode==ZooCopy::Paste && tool.clip.cells.size()==2,"mouse drag");
        tool.clip.turn();
        drag=verify("path strip",false);
      }
      check(drag,"area");

      bool copied=false;
      for(int id:pens) {
        if(!tool.capture(w,0,0,0,0,id)) {log<<"pen "<<id<<" "<<tool.reason<<std::endl;continue;}
        log<<"pen "<<id<<" "<<tool.clip.width<<"x"<<tool.clip.height<<std::endl;
        bool already=copied;
        tool.clip.turn();
        if(!verify("exhibit",true)) continue;
        copied=true; if(already) continue;
        int x,y;
        if(!seek(x,y)) return 67;
        auto *tile=map.getTile(x,y);
        w.getRenderer().centreOnWorld(x+.5f,y+.5f,tile->height);
        capture("copy_settle");
        int sx,sy;w.pointToWindow(x+.5f,y+.5f,tile->height,sx,sy);
        click(sx,sy,InputEvent::CURSOR_MOVE);
        capture("copy_preview");
        log<<"preview "<<tool.valid<<" "<<tool.reason<<" xy "<<sx<<","<<sy<<std::endl;
        double cash=g_sim.cash();
        int quote=tool.cost;
        click(sx,sy,InputEvent::LEFT_CLICK);click(sx,sy,InputEvent::LEFT_RELEASE);
        check(w.canUndo(),"mouse placement");
        capture("copy_placed");
        persisted=int(objs.size());
        check(gameSave(save),"save pasted zoo");
        log<<"charge "<<cash-g_sim.cash()<<" expected "<<quote<<std::endl;
        undoAndBook();
        check(std::abs(cash-g_sim.cash())<.01,"book balance restored");
        click(sx,sy,InputEvent::RIGHT_CLICK);
        check(tool.mode==ZooCopy::Idle && !tool.clip.empty(),"cancel retains clipboard");
      }
      check(copied,"full exhibit");
      if(!pens.empty()) {
        auto id=pens.front();
        if(tool.capture(w,0,0,0,0,id)) {
          int x,y;
          if(seek(x,y)) {
            int before=int(objs.size());
            bool ok=tool.place(w,x,y,1e9,true);
            int nextX,nextY;
            bool second=ok && seek(nextX,nextY) && tool.place(w,nextX,nextY,1e9,true);
            check(second && int(objs.size())==before+2*int(tool.clip.things.size()),"repeated paste");
            if(second) {
              w.undo();
              check(int(objs.size())==before+int(tool.clip.things.size()),"undo only last paste");
            }
          }
        }
      }
      if(copied && persisted) {
        int animalCount=int(w.getAnimals().members().size());
        bool loaded=gameLoad(rm,save);
        world=g_world;
        check(loaded,"reload pasted zoo");
        if(loaded) {
          int after=0;
          for(auto &e:world->getFences().exhibits()) if(e.named && !e.pocket && !e.tank) ++after;
          log<<"after reload "<<after<<" pens, "<<world->getObjects().objects().size()<<" objects"<<std::endl;
          check(after==int(pens.size())+1 && int(world->getObjects().objects().size())==persisted &&
                int(world->getAnimals().members().size())==animalCount,"reload counts");
          check(copyTool.clip.empty(),"clipboard reset on load");
          capture("copy_reloaded");
        }
      }
      log<<"FAILURES "<<failures<<std::endl;
      return failures;
    }