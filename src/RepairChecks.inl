if (std::getenv("ZT_REPAIR_CHECKS")) {
  world->reindex();
  std::ofstream out(outDir+"/repair.txt");
  auto &staff=world->getStaff();
  auto &f=world->getFences();
  for(int i=0;i<=3600;i++) {
    if(i%300==0) {
      int worn=0,broken=0,active=0,enabled=0;
      for(auto &[e,p]:f.pieces()) if(f.worn(e)) {
        ++worn;
        broken+=f.broken(e);
        if(i==0 || i==3600) out<<"edge "<<e.x<<" "<<e.y<<" "<<e.alongX<<" life "<<p.life<<" sides "<<f.exhibitAt(e.x,e.y)<<" "<<f.exhibitAt(e.x-!e.alongX,e.y-e.alongX)<<"\n";
      }
      for(auto &m:staff.members()) if(staff.types()[m.type].kind==Staff::Kind::Maint) {
        enabled+=m.duties[2];
        active+=m.job==Staff::Job::Fence;
        out<<"worker "<<m.id<<" job "<<int(m.job)<<" at "<<m.x<<" "<<m.y<<" invalid "<<m.invalid.size()<<"\n";
      }
      out<<"t "<<i/20<<" worn "<<worn<<" broken "<<broken<<" repairing "<<active<<" enabled "<<enabled<<std::endl;
    }
    if(i<3600) staff.update(.05f,world->getMap(),f);
  }
  return 0;
}
