// Run on a copy of a populated zoo with path benches (e.g. c6).
if (std::getenv("ZT_BENCH_CHECKS")) {
  std::ofstream out(outDir + "/bench.txt");
  world->reindex();
  auto &guests = world->getGuests();
  const auto &objects = world->objectsMutable().objects();
  std::vector<int> benches;
  for (int i=0; i<int(objects.size()); ++i)
    if (PlacedObjects::fileOf(objects[i])=="scenery/other/bench.ai") benches.push_back(i);
  out << "guests " << guests.guests().size() << " benches " << benches.size() << std::endl;
  if (benches.empty()) return 1;
  int peak=0, crossings=0, duplicates=0;
  std::set<int> users;
  for (int t=0; t<1800; ++t) {
    guests.update(.1f,80,10);
    std::set<std::pair<int,int>> seats;
    for (const auto &g : guests.guests()) {
      if (g.anim.rfind("bench",0)==0 && g.state==Guests::State::Using) {
        if (g.slot<0 || g.slot>1 || !seats.emplace(g.building,g.slot).second) ++duplicates;
        users.insert(g.id);
      }
      if (g.anim!="walk") continue;
      for (int i : benches) {
        const auto &o=objects[i];
        const float dx=(o.facing&2)?.25f:.5f, dy=(o.facing&2)?.5f:.25f;
        if (g.x>=o.x-dx && g.x<o.x+dx && g.y>=o.y-dy && g.y<o.y+dy) {
          if(crossings<4) out<<"overlap tick "<<t<<" guest "<<g.id<<" pos "<<g.x<<","<<g.y<<" bench "<<o.x<<","<<o.y<<" state "<<int(g.state)<<std::endl;
          ++crossings;
        }
      }
    }
    peak=std::max(peak,int(seats.size()));
  }
  out << "users " << users.size() << " peak " << peak << " overlaps " << duplicates
      << " walking on benches " << crossings << std::endl;
  return users.empty() || duplicates || crossings ? 2 : 0;
}