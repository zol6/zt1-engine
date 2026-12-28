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
  std::map<int,float> hunger;
  std::set<int> walking;
  std::map<int,int> timers;
  for(auto &m:g.guests()){
    hunger[m.id]=m.hunger;
    ++timers[m.hungerCheck];
    if(m.need=="food") walking.insert(m.id);
  }
  out<<"timers";
  for(auto [s,n]:timers) out<<" "<<s<<":"<<n;
  out<<std::endl;
  int peakRise=0,peakFood=0,peakSecond=0,peakHungry=0,total=0,second=0;
  const int duration=std::getenv("ZT_LONG_SERVICE_CHECKS") ? 3600 : 1800;
  for(int t=0;t<duration;t++){
    g.update(.1f,80,10);
    int rises=0,starts=0,high=0;
    for(auto &m:g.guests()){
      auto &old=hunger[m.id];
      rises+=m.hunger>old;
      old=m.hunger;
      high+=m.hunger>g.uiThreshold;
      if(m.need=="food" && m.state==Guests::State::Walking) starts+=walking.insert(m.id).second;
      else walking.erase(m.id);
    }
    second+=starts;total+=starts;
    peakRise=std::max(peakRise,rises);peakFood=std::max(peakFood,starts);
    peakHungry=std::max(peakHungry,high);
    if(t%10==9){
      if(second>peakSecond) out<<"wave "<<t/10<<" "<<second<<std::endl;
      peakSecond=std::max(peakSecond,second);second=0;
    }
    if(t==1799){
      out<<"midpoint "<<peakRise<<" "<<peakFood<<" "<<peakSecond<<" "<<peakHungry<<" "<<total<<std::endl;
      for(auto [i,before]:counts)
        out<<i<<" "<<objs[i].typeName<<" midway "<<targeted[i].size()<<" used "<<used[i].size()<<" visits "<<objs[i].visitorsTotal-before<<std::endl;
    }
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
  out<<"peak rises/100ms "<<peakRise<<" food/100ms "<<peakFood<<" food/s "<<peakSecond<<" hungry "<<peakHungry<<" starts "<<total<<std::endl;
  for(auto &m:g.guests()) if(m.building>=0 && m.building<int(objs.size()) && m.state==Guests::State::Walking &&
      (m.need=="food" || m.need=="drink")) out<<"pending "<<m.building<<" "<<m.x<<","<<m.y<<" "<<m.speed<<std::endl;
  for(auto &[key,n]:trips)out<<"trip "<<key<<" "<<n<<" entered "<<entries[key]<<" places "<<places[key].size()<<" changed "<<drops[key]<<std::endl;
  for(auto [i,before]:counts)
    out<<i<<" "<<objs[i].typeName<<" targets "<<targeted[i].size()<<" used "<<used[i].size()<<" visits "<<objs[i].visitorsTotal-before<<std::endl;
  return 0;
}