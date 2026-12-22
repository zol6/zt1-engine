if (std::getenv("ZT_CAVE_CHECKS")) {
      std::ofstream log(outDir + "/caves.txt");
      auto &catalog = ItemCatalog::get();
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
        float x=X+(i%2 ? 2.5f : -2.5f)+(i>=2?.5f:0.f),y=Y+(i>=2?2.5f:-2.5f);
        std::unique_ptr<IniReader> ai(rm->getIniReader(item->file));
        const std::string ints="characteristics/integers";
        if (!ai || ai->getInt(ints,"ccapacity")!=(i>=2?12:8) ||
            ai->getIntList("slot","entrpos").size()!=(i>=2?4:2) ||
            ai->getInt(ints,"cfootprintx")!=(i>=2?8:6) || ai->getInt(ints,"cfootprinty")!=6) return 5;
        log << item->name << " $" << item->cost << " " << item->icons.size() << " icons" << std::endl;
        if(world->objectFit(item->file,x,y,4)!=Fences::Fit::Ok || !objects.add(item->file,x,y,4))return 6;
        placed.push_back(objects.objects().back().id);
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
          float dx=i>=2 ? (n%2?.5f:-.5f) : 0;
          int id=animals.adopt(type,false,obj->x+dx,obj->y+2.7f,terrain,fences,true);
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
