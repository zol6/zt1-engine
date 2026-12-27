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
    if(o.fence || o.label.empty() || o.typeName=="bench" || o.typeName=="trshcan")continue;
    auto doors=g.doorTiles(o);
    if(doors.empty())continue;
    counts[i]=o.visitorsTotal;
    out<<i<<" "<<o.typeName<<" "<<o.x<<","<<o.y<<" dir "<<o.facing<<" total "<<o.visitorsTotal<<" doors";
    for(auto [dx,dy]:doors)out<<" "<<dx<<","<<dy<<(reachable.count({dx,dy})?"+":g.canWalk(dx,dy)?"?":"-");
    out<<std::endl;
  }
  std::map<int,std::set<int>> targeted,used;
  for(int t=0;t<1800;t++){
    g.update(.1f,80,10);
    if(t%5==0)for(auto &m:g.guests()) if(m.building>=0) {
      targeted[m.building].insert(m.id);
      if(m.state==Guests::State::Using)used[m.building].insert(m.id);
    }
  }
  for(auto [i,before]:counts)
    out<<i<<" "<<objs[i].typeName<<" targets "<<targeted[i].size()<<" used "<<used[i].size()<<" visits "<<objs[i].visitorsTotal-before<<std::endl;
  return 0;
}