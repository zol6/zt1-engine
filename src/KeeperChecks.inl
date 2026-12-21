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
