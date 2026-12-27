if (std::getenv("ZT_REPAIR_CHECKS")) {
  world->reindex();
  std::ofstream out(outDir+"/repair.txt");
  auto &staff=world->getStaff();
  auto &f=world->getFences();
  static const bool keys[SDL_SCANCODE_COUNT] = {};
  world->setPaused(false);
  for(auto &a:world->getAnimals().members()) out<<"animal "<<a.name<<" exhibit "<<a.exhibit<<"\n";
  for(int i=0;i<=900;i++) {
    if(i%75==0) {
      int worn=0,broken=0,active=0,enabled=0;
      for(auto &[e,p]:f.pieces()) if(f.worn(e)) {
        ++worn;
        broken+=f.broken(e);
        out<<"edge "<<f.types()[p.type].key<<" "<<e.x<<" "<<e.y<<" "<<e.alongX<<" life "<<p.life<<" sides "<<f.exhibitAt(e.x,e.y)<<" "<<f.exhibitAt(e.x-!e.alongX,e.y-e.alongX)<<"\n";
      }
      for(auto &m:staff.members()) if(staff.types()[m.type].kind==Staff::Kind::Maint) {
        enabled+=m.duties[2];
        active+=m.job==Staff::Job::Fence;
        out<<"worker "<<m.id<<" job "<<int(m.job)<<" at "<<m.x<<" "<<m.y<<" target "<<m.jobEdge.x<<" "<<m.jobEdge.y<<" invalid "<<m.invalid.size()<<"\n";
      }
      out<<"t "<<i/5<<" worn "<<worn<<" broken "<<broken<<" repairing "<<active<<" enabled "<<enabled<<std::endl;
    }
    if(i<900) world->update(keys,.2f,0.f);
  }
  return 0;
}
