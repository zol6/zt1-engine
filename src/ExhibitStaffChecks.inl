if(std::getenv("ZT_EXHIBIT_STAFF_CHECKS")) {
  std::ofstream out(outDir+"/roster.txt");
  auto &staff=world->getStaff();
  auto &animals=world->getAnimals();
  g_hud->setPanelOpen(30,true);
  g_hud->refreshExhibits();
  auto *pens=dynamic_cast<UiListBox*>(g_hud->exhibitElement(4305));
  auto *rows=dynamic_cast<UiListBox*>(g_hud->exhibitElement(4326));
  auto *tab=dynamic_cast<UiButton*>(g_hud->exhibitElement(4311));
  if(!pens || !rows || !tab) return 60;
  int tested=0,clicked=0;
  for(const auto &ex:world->getFences().exhibits()) {
    if(!ex.named || g_hud->exhibitRow(ex.id)<0) continue;
    pens->setSelectedIndex(g_hud->exhibitRow(ex.id));
    g_hud->refreshExhibits();
    tab->choose();
    g_hud->syncExhibitTabs();
    std::vector<std::pair<std::string,int>> keepers;
    for(const auto &m:staff.members()) if(std::count(m.exhibits.begin(),m.exhibits.end(),ex.id))
      keepers.emplace_back(m.name,m.id);
    std::sort(keepers.begin(),keepers.end());
    int n=0;
    for(const auto &a:animals.members()) if(a.exhibit==ex.id && !a.escaped && !a.boxed) ++n;
    out<<ex.name<<" animals "<<n<<" staff "<<keepers.size()<<" rows "<<rows->getItemCount()<<std::endl;
    if(rows->getItemCount()!=n+1+keepers.size()) return 61;
    tested++;
    if(ex.id==20) {
      capture("roster");
      rows->setSelectedIndex(n);
      g_hud->refreshExhibits();
      if(rows->getScrollMaximum()>0 && !rows->getScrollPosition()) return 68;
      capture("workers");
    }
    if(keepers.empty()) continue;
    for(size_t i=0;i<keepers.size();i++) {
      rows->setSelectedIndex(n+1+int(i));
      if(rows->getSelectedText()!=keepers[i].first) return 62;
    }
    rows->setSelectedIndex(-1);
    g_hud->refreshExhibits();
    if(!clicked && n) {
      rows->setSelectedIndex(n+1);
      g_hud->refreshExhibits();
      if(g_hud->shownStaffId()!=keepers.front().second) return 63;
      rows->setSelectedIndex(0);
      auto name=rows->getSelectedText();
      g_hud->refreshExhibits();
      auto *a=animals.member(g_hud->shownAnimalId());
      if(!a || a->name!=name) return 64;
      auto *worker=staff.member(keepers.front().second);
      auto saved=worker->exhibits;
      worker->exhibits.clear();
      g_hud->refreshExhibits();
      if(rows->getItemCount()!=n+keepers.size()) return 65;
      worker->exhibits=saved;
      g_hud->refreshExhibits();
      if(rows->getItemCount()!=n+1+keepers.size()) return 66;
      clicked++;
    }
  }
  out<<"PASS lists "<<tested<<" selection and reassignment "<<clicked<<std::endl;
  return tested && clicked ? 0 : 67;
}
