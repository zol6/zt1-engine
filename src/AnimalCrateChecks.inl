    if(std::getenv("ZT_DURATION_CRATES")) {
      std::ofstream out(outDir+"/results.txt");
      const auto original=world->getAnimals().members();
      if(original.empty()) return 1;
      const int initial=g_goals.durationFactor;
      out<<"loaded "<<original.size()<<" duration "<<initial<<std::endl;
      for(int factor:{initial,1,0,2,-12}) for(bool stored:{false,true}) {
        if(!g_goals.setDurationFactor(factor)) return 2;
        auto &m=g_world->getAnimals().mutableMembers().back();
        m.stored=stored;
        m.boxed=stored || original.back().boxed;
        for(auto ext:{".zt1save",".zoo"}) {
          auto path=outDir+"/case"+std::to_string(factor)+(stored?"-held":"-free")+ext;
          if(!gameSave(path) || !gameLoad(rm,path)) return 3;
          const auto &now=g_world->getAnimals().members();
          if(now.size()!=original.size() || g_goals.durationFactor!=factor) return 4;
          for(size_t j=0;j<now.size();++j) {
            const auto &a=now[j], &b=original[j];
            if(a.id!=b.id || a.name!=b.name || a.type!=b.type || a.mother!=b.mother ||
               a.father!=b.father || a.ageSeconds!=b.ageSeconds ||
               a.stored!=(j+1==now.size()?stored:b.stored) || (a.stored && !a.boxed)) return 5;
          }
          out<<"PASS "<<factor<<" "<<stored<<" "<<ext<<std::endl;
        }
      }
      return 0;
    }
    if(std::getenv("ZT_CRATE_CHECKS")) {
      std::ofstream log(outDir+"/crate.txt");
      auto check=[&](bool ok,const char *label) {
        log<<(ok?"PASS ":"FAIL ")<<label<<std::endl;
        return ok;
      };
      auto &animals=world->getAnimals();
      auto &map=world->getMap();
      auto &f=world->getFences();
      int id=-1;
      for(auto &m:animals.members()) if(m.exhibit>=0 && !m.boxed && crateTool.available(m) &&
          !animals.types()[m.type].underwater) {id=m.id;break;}
      if(id<0) return 1;
      auto *a=animals.member(id);
      const auto original=*a;
      const auto count=animals.members().size();
      g_hud->showAnimal(id);
      world->centreOnAnimal(id);
      capture("crate_panel");
      auto panel=g_hud->getElementById(3101)->getLastRect();
      auto t=hudTransform(renderer);
      auto send=[&](int x,int y,InputEvent ev) {
        Input in{};in.type=InputType::POSITIONED;in.event=ev;
        in.x=x;in.y=y;in.position={x,y};
        gameInputs(renderer,rm,{in});
      };
      auto click=[&](int x,int y) {
        send(x,y,InputEvent::LEFT_CLICK);send(x,y,InputEvent::LEFT_RELEASE);
      };
      auto button=[&](){click(int((panel.x+53)*t.scale+t.offsetX),int((panel.y+64)*t.scale+t.offsetY));};
      button();
      if(!check(crateTool.id==id,"start via portrait button")) return 2;
      send(300,300,InputEvent::RIGHT_CLICK);
      if(!check(crateTool.id<0 && !a->boxed && a->x==original.x && a->y==original.y,"cancel preserves animal")) return 3;
      button();
      int x=-1,y=-1,ix=-1,iy=-1;
      bool path=false;
      for(int j=2;j<map.getHeight()-2;++j) for(int i=2;i<map.getWidth()-2;++i) {
        if(map.isPath(i,j) && !crateTool.fits(*world,i,j)) path=true;
        if(!crateTool.fits(*world,i,j)) continue;
        if(f.exhibitAt(i,j)==original.exhibit && ix<0) {ix=i;iy=j;}
        if(f.exhibitAt(i,j)<0 && (x<0 || std::hypot(i-original.x,j-original.y)<std::hypot(x-original.x,y-original.y))) {x=i;y=j;}
      }
      if(!check(x>=0 && ix>=0 && path && !crateTool.fits(*world,-1,-1),"reject path and outside, valid squares found")) return 4;
      world->getRenderer().centreOnWorld(x+.5f,y+.5f,map.getTile(x,y)->height);
      capture("crate_settle");
      int px,py;
      world->pointToWindow(x+.5f,y+.5f,map.getTile(x,y)->height,px,py);
      send(px,py,InputEvent::CURSOR_MOVE);
      capture("crate_preview");
      click(px,py);
      capture("crate_held");
      if(!check(a->stored && a->boxed && a->x==x+.5f && a->y==y+.5f && a->exhibit<0 && !a->escaped,"outside crate via click")) return 5;
      if(!check(!crateTool.fits(*world,x,y) && !world->canLayPath(x,y),"stacking and path blocked")) return 6;
      world->mouseMove(px,py-5);
      if(!check(animals.hovered==id,"select stored animal on map")) return 13;
      crateTool.start(id);
      if(!check(crateTool.put(*world,ix,iy),"reposition into current exhibit")) return 7;
      auto advance=[&](){
        for(int i=0;i<80;i++) {
          animals.update(.05f,world->getClock()+i*.05, map,f);
          animals.rehome(map,f);
        }
      };
      advance();
      if(!check(a->stored && a->boxed && a->exhibit<0 && a->hunger==original.hunger,"still closed after four seconds")) return 8;
      const auto pathName=outDir+"/crate-test.zoo";
      if(!SaveGame::save(pathName,*world,g_sim,*g_hud,g_currentMapPath) ||
         !SaveGame::load(pathName,*world,g_sim,*g_hud)) return 9;
      advance();
      a=animals.member(id);
      if(!check(a && a->stored && a->boxed && !a->escaped && a->exhibit<0 && a->name==original.name &&
                a->mother==original.mother && a->father==original.father && animals.members().size()==count,"save reload keeps identity and closed crate")) return 10;
      world->pickUpAnimal(id);
      if(!check(!animals.canDrop(id,x+.5f,y+.5f,map,f),"release outside exhibit blocked")) return 11;
      bool released=false;
      for(auto [tx,ty]:f.exhibit(original.exhibit)->tiles) {
        if(!animals.canDrop(id,tx+.5f,ty+.5f,map,f)) continue;
        animals.moveTo(id,tx+.5f,ty+.5f);
        world->mouseDown(px,py);
        released=animals.carried<0;
        break;
      }
      advance();
      if(!check(released && !a->stored && !a->boxed && !a->escaped && a->exhibit==original.exhibit,"release through normal Move Animal")) return 12;
      return 0;
    }