if (std::getenv("ZT_CAVE_CHECKS")) {
      std::ofstream log(outDir + "/caves.txt");
      auto &catalog = ItemCatalog::get();
      int checked=0;
      for (auto *item : catalog.inCategory("shelters",false)) {
        const int id=item->nameId;
        if (id<8100 || id>8122) continue;
        int expected=0;
        switch(id) {
        case 8104: case 8107: case 8110: case 8120: expected=2; break;
        case 8113: expected=4; break;
        case 8114: case 8116: case 8118: expected=6; break;
        case 8115: case 8117: case 8119: expected=12; break;
        case 8100: case 8102: case 8103: case 8105: case 8108: case 8111: case 8121: expected=6; break;
        case 8106: case 8109: case 8112: case 8122: expected=12; break;
        default: continue;
        }
        std::unique_ptr<IniReader> ai(rm->getIniReader(item->file));
        log<<item->name<<" capacity "<<item->capacity<<std::endl;
        if (!ai || item->capacity!=expected || ai->getInt("characteristics/integers","ccapacity")!=expected ||
            ai->getInt("slot","capacity")!=expected) return 17;
        ++checked;
      }
      log<<"checked stock shelters "<<checked<<std::endl;
      if (checked!=22) return 18;
      auto &rs = Research::get();
      auto *b = rs.branch(0);
      if (!b) return 1;
      int category = -1;
      for (int i=0; i<int(b->categories.size()); ++i)
        if (b->categories[i].nameId == 23203) category=i;
      if (category<0) return 2;
      for (auto &pr : b->categories[category].programs)
        log << pr.name << " target " << pr.target << " done " << pr.done << std::endl;
      std::fill(b->enabled.begin(),b->enabled.end(),false);
      b->enabled[category]=true;
      b->fundingLevel=3;
      rs.pick(*b);
      for (int tick=0; tick<10000 && rs.current(*b); ++tick) {
        auto result=rs.advance(3,[](int i,double amt){return g_sim.payTick(ZooSim::Research,i,amt);});
        for (auto *p : result.completed) {
          applyResearch(*p);
          log << "researched " << p->target << std::endl;
        }
      }
      auto &objects=world->objectsMutable();
      auto &map=world->getMap();
      int X=-1,Y=-1;
      for (int y=7;y<map.getHeight()-7 && X<0;++y)
        for (int x=7;x<map.getWidth()-7 && X<0;++x) {
          bool ok=true;
          for (int j=-5;j<=5 && ok;++j)
            for (int i=-5;i<=5 && ok;++i) {
              auto *t=map.getTile(x+i,y+j);
              ok=t && world->getFences().insideZoo(x+i,y+j) && !world->getIndex().blocked(x+i,y+j)
                 && !map.isPath(x+i,y+j) && t->height==0 && t->terrainType!=9 && t->terrainType!=10;
            }
          if(ok) X=x,Y=y;
        }
      log << "site " << X << "," << Y << std::endl;
      if(X<0) return 3;
      std::vector<int> placed;
      for(int i=0;i<4;i++) {
        auto *item=catalog.findName(59020+i);
        if(!item || !catalog.isAvailable(*item))return 4;
        float x=X+(i%2 ? 2.5f : -2.5f),y=Y+(i>=2?2.f:-2.5f);
        std::unique_ptr<IniReader> ai(rm->getIniReader(item->file));
        const std::string ints="characteristics/integers";
        if (!ai || ai->getInt(ints,"ccapacity")!=(i>=2?12:8) ||
            ai->getIntList("slot","entrpos").size()!=(i>=2?4:2) ||
            ai->getInt(ints,"cfootprintx")!=6 || ai->getInt(ints,"cfootprinty")!=(i>=2?4:6)) return 5;
        log << item->name << " $" << item->cost << " " << item->icons.size() << " icons" << std::endl;
        if(world->objectFit(item->file,x,y,4)!=Fences::Fit::Ok || !objects.add(item->file,x,y,4))return 6;
        placed.push_back(objects.objects().back().id);
      }
      // Visual check: standard, large and twin shelters at the same scale.
      SDL_SetRenderDrawColor(renderer, 76,100,46,255);
      SDL_RenderClear(renderer);
      for (int j=0;j<2;++j) {
        const auto *stock=catalog.findName(j?8102:8100);
        std::unique_ptr<Animation> base(rm->getAnimation(j?"objects/rckcave2/idle/idle":"objects/rckcave1/idle/idle"));
        if (!stock || !base) return 16;
        for(int k=0;k<2;k++) {
          auto side=k?CompassDirection::SW:CompassDirection::SE;
          float y=104.f+166*(2*j+k);
          base->drawAnchored(renderer,150,y,side);
          for(int n=0;n<2;n++)
            objects.byId(placed[2*n+j])->art->drawAnchored(renderer,440.f+310*n,y,side);
        }
      }
      if(auto *shot=SDL_RenderReadPixels(renderer,nullptr)) {
        IMG_SavePNG(shot,(outDir+"/comparison.png").c_str());
        SDL_DestroySurface(shot);
      }
      world->reindex();
      world->centreOn(X,Y);
      g_hud->showPanel(3,"shelters");
      capture("cave-panel");
      g_hud->scrollBuyPanel(3,g_hud->scrollBuyPanel(3,0));
      if (!g_hud->selectBuyItem(3,catalog.findName(59022)->file)) return 14;
      for(int i=0;i<4;++i) {
        world->centreOn(X,Y);
        capture(("caves"+std::to_string(i)).c_str());
        world->rotateView(1);
      }
      g_hud->showPanel(0,"");
      const auto path=outDir+"/caves.zoo";
      if(!gameSave(path)||!gameLoad(rm,path))return 7;
      world=g_world;
      for(int i=0;i<4;++i) {
        auto *o=world->objectsMutable().byId(placed[i]);
        if(!o || !o->art || !catalog.isAvailable(*catalog.findName(59020+i)))return 8;
      }
      for (int i=2;i<4;i++) {
        const auto *o=world->objectsMutable().byId(placed[i]);
        int count=0;
        for(int dy=-2;dy<=2;++dy) for(int dx=-2;dx<=2;++dx)
          count+=world->getIndex().blocked(int(o->x)+dx,int(o->y)+dy);
        log<<"restored footprint "<<count<<std::endl;
        if(count!=6) return 19;
      }
      log<<"placed and restored all four caves"<<std::endl;
      auto &animals=world->getAnimals();
      auto &terrain=world->getMap();
      auto &fences=world->getFences();
      for(int i=0;i<4;i++) {
        const auto *obj=world->objectsMutable().byId(placed[i]);
        int type=animals.typeOfFile(i%2?"animals/polarbr.ai":"animals/lion.ai");
        int capacity=i>=2?12:8;
        std::vector<int> ids;
        for(int n=0;n<=capacity;n++) {
          float dx=i>=2 ? (n%2?1.f:-1.f) : 0;
          int id=animals.adopt(type,false,obj->x+dx,obj->y+(i>=2?2.2f:2.7f),terrain,fences,true);
          auto *m=animals.member(id);
          if(!m)return 9;
          m->boxed=false;
          m->buildingGoal=obj->id;
          ids.push_back(id);
        }
        int peak=0;
        bool left=false,right=false;
        for(int tick=0;tick<200;tick++) {
          animals.update(.05f,10*i+.05*tick,terrain,fences);
          int now=0;
          for(int id:ids) {
            const auto *m=animals.member(id);
            if(m && m->building==placed[i] && m->inside) {
              ++now;
              left |= m->x<obj->x;
              right |= m->x>obj->x;
            }
          }
          peak=std::max(peak,now);
        }
        log<<"cave "<<i<<" peak "<<peak<<" limit "<<capacity<<" sides "<<left<<right<<std::endl;
        if(peak!=capacity || (i>=2 && !(left && right)))return 10+i;
      }
      return 0;
    }
