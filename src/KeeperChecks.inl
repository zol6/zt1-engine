    if(std::getenv("ZT_FOOD_LIVE_CHECKS")) {
      std::ofstream log(outDir+"/live.txt");
      using Key=std::pair<int,std::string>;
      auto counts=[&]() {
        std::map<Key,int> out;
        for(const auto &a:world->getAnimals().members())
          if(a.exhibit>=0 && !a.egg && !a.boxed) {
            auto *ex=world->getFences().exhibit(a.exhibit);
            if(!ex || ex->show || ex->tank) continue;
            auto food=world->getAnimals().keeperFoodOf(a.type);
            out[{a.exhibit,food}]=world->getItems().foodPiles(a.exhibit,food);
          }
        return out;
      };
      int estimated=0;
      for(const auto &a:world->getAnimals().members()) estimated+=a.ageEstimated;
      log<<"legacy estimated "<<estimated<<" of "<<world->getAnimals().members().size()<<std::endl;
      auto before=counts();
      world->setPaused(false);
      world->edgeScroll=false;
      world->setDate(g_sim.dayOfMonth(),g_sim.month(),g_sim.year());
      static bool noKeys[SDL_SCANCODE_COUNT]={};
      int over=0,added=0;
      auto prev=before;
      for(int tick=0;tick<2400;++tick) {
        world->update(noKeys,.05f);
        if(tick%10) continue;
        auto now=counts();
        for(auto &[key,n]:now) {
          if(n>prev[key]) {
            log<<"t="<<tick*.05<<" ex "<<key.first<<" "<<key.second<<" "<<prev[key]<<" -> "<<n<<std::endl;
            ++added;
            if(n>3) ++over;
          }
        }
        prev=now;
      }
      for(auto &[key,n]:counts())
        log<<"exhibit "<<key.first<<" "<<key.second<<" initial "<<before[key]<<" final "<<n<<std::endl;
      auto snapshot=[](World &w) {
        std::map<int,std::tuple<int,std::string,float,float,std::string>> state;
        for(auto &i:w.getItems().items()) if(i.kind==ZooItems::Kind::Food)
          state[i.id]={i.exhibit,i.food,i.units,i.full,i.placed};
        return state;
      };
      std::map<int,std::pair<double,bool>> ages;
      for(const auto &a:world->getAnimals().members()) ages[a.id]={a.ageSeconds,a.ageEstimated};
      const auto food=snapshot(*world);
      const auto saved=outDir+"/live-roundtrip.zoo";
      if(!gameSave(saved) || !gameLoad(rm,saved)) return 80;
      world=g_world;
      for(const auto &a:world->getAnimals().members())
        if(ages.at(a.id)!=std::make_pair(a.ageSeconds,a.ageEstimated)) return 81;
      if(ages.size()!=world->getAnimals().members().size()) return 82;
      log<<"age roundtrip OK "<<ages.size()<<std::endl;
      log<<"restocks "<<added<<" overstock "<<over<<" food "<<food.size()<<" roundtrip "<<(food==snapshot(*world))<<std::endl;
      return over || food.empty() || food!=snapshot(*world);
    }
    if (std::getenv("ZT_ASSIGNMENTS_CHECKS")) {
      std::ofstream report(outDir+"/assignments.txt");
      auto &staff=world->getStaff();
      auto &f=world->getFences();
      int count=0,freeCount=0,multi=0,failures=0;
      std::map<int,int> totals;
      for(const auto &m:staff.members()) {
        if(staff.types()[m.type].kind!=Staff::Kind::Keeper) continue;
        count++; freeCount+=m.exhibits.empty(); multi+=m.exhibits.size()>1;
        g_hud->showStaff(m.id);
        g_hud->refreshStaff();
        auto *l=dynamic_cast<UiListBox*>(g_hud->getElementById(3569));
        if(!l) return 70;
        if(l->getItemCount()!=m.exhibits.size() || l->getSelectedIndex()!=-1) failures++;
        report<<m.id<<" "<<m.name<<" ->";
        int i=0;
        for(int ex:m.exhibits) {
          totals[ex]++;
          auto *e=f.exhibit(ex);
          l->setSelectedIndex(i++);
          if(!e || l->getSelectedText()!=e->name || l->getSelectedData()!=std::to_string(ex)) failures++;
          report<<" "<<ex<<" "<<l->getSelectedText();
        }
        report<<std::endl;
      }
      for(auto [id,n]:totals) report<<"Exhibit ID "<<id<<" keepers "<<n<<std::endl;
      report<<"keepers "<<count<<" exhibits "<<totals.size()<<" free "<<freeCount<<" multiple "<<multi<<" failures "<<failures<<std::endl;
      return failures || !count;
    }
