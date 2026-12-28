if (std::getenv("ZT_SERVICE_CHECKS")) {
  world->reindex();
  std::ofstream out(outDir+"/service.txt");
  auto &g=world->getGuests();
  auto &objs=world->objectsMutable().objects();
  int x,y;
  g.entrance(x,y);
  auto reachable=g.reachableFrom(x,y);
  out<<"gate "<<x<<","<<y<<" network "<<reachable.size()<<" guests "<<g.guests().size()<<std::endl;
  std::map<int,int> counts;
  for(int i=0;i<int(objs.size());i++) {
    auto &o=objs[i];
    if(o.fence || (o.label.empty() && o.typeName!="bench" && o.typeName!="trshcan"))continue;
    auto doors=g.doorTiles(o);
    if(doors.empty() && o.typeName!="bench" && o.typeName!="trshcan")continue;
    counts[i]=o.visitorsTotal;
    out<<i<<" "<<o.typeName<<" "<<o.x<<","<<o.y<<" dir "<<o.facing<<" total "<<o.visitorsTotal<<" doors";
    for(auto [dx,dy]:doors)out<<" "<<dx<<","<<dy<<(reachable.count({dx,dy})?"+":g.canWalk(dx,dy)?"?":"-");
    out<<std::endl;
  }
  std::map<int,std::set<int>> targeted,used;
  std::map<int,std::pair<int,std::string>> last;
  std::map<std::string,int> trips,entries,drops;
  std::map<std::string,std::set<int>> places;
  for(int t=0;t<1800;t++){
    g.update(.1f,80,10);
    if(t%5) continue;
    int hungry=0,thirsty=0,toilet=0,tired=0,food=0,drink=0;
    for(auto &m:g.guests()) {
      hungry+=m.hunger>=75;thirsty+=m.thirst>=75;toilet+=m.bathroom>=75;tired+=m.tired>=75;
      food+=m.inventory[0]!=0;drink+=m.inventory[1]!=0;
      auto &prev=last[m.id];
      if(!prev.second.empty() && (m.building!=prev.first || m.need!=prev.second)) ++drops[prev.second];
      if(m.building>=0 && m.state==Guests::State::Walking && !m.need.empty()) {
        if(prev.first!=m.building || prev.second!=m.need) ++trips[m.need];
        prev={m.building,m.need};
      } else {
        if(m.state==Guests::State::Using && prev.first==m.building && !prev.second.empty()) {
          ++entries[prev.second];places[prev.second].insert(m.building);
        }
        prev={-1,""};
      }
    }
    if(t%300==0 || t==1795) out<<"need "<<t/10<<" n "<<g.guests().size()<<" hungry "<<hungry<<" thirsty "<<thirsty<<" wc "<<toilet<<" tired "<<tired<<" holding "<<food<<"/"<<drink<<std::endl;
    for(auto &m:g.guests()) if(m.building>=0) {
      targeted[m.building].insert(m.id);
      if(m.state==Guests::State::Using)used[m.building].insert(m.id);
    }
  }
  for(auto &[key,n]:trips)out<<"trip "<<key<<" "<<n<<" entered "<<entries[key]<<" places "<<places[key].size()<<" changed "<<drops[key]<<std::endl;
  for(auto [i,before]:counts)
    out<<i<<" "<<objs[i].typeName<<" targets "<<targeted[i].size()<<" used "<<used[i].size()<<" visits "<<objs[i].visitorsTotal-before<<std::endl;
  return 0;
}