if(std::getenv("ZT_MOVE_CHECKS")){
  auto &f=world->getFences();
  std::ofstream out(outDir+"/move.txt");
  auto &c=copyTool;
  auto t=hudTransform(renderer);
  Input in{};in.type=InputType::POSITIONED;
  in.x=int((c.cutButton.x+14)*t.scale+t.offsetX);
  in.y=int((c.cutButton.y+14)*t.scale+t.offsetY);
  in.position={in.x,in.y};
  in.event=InputEvent::LEFT_CLICK;gameInputs(renderer,rm,{in});
  in.event=InputEvent::LEFT_RELEASE;gameInputs(renderer,rm,{in});
  out<<"toolbar "<<c.cutting<<" "<<c.buttons<<std::endl;
  if(!c.cutting || c.mode!=ZooCopy::Select) return 70;
  int id=20;
  if(!c.capture(*world,0,0,0,0,id)) {out<<"capture "<<c.reason<<std::endl;return 71;}
  out<<"cut "<<c.fromX<<" "<<c.fromY<<" size "<<c.clip.width<<" "<<c.clip.height<<" objects "<<c.clip.things.size()<<" walls "<<c.clip.walls.size()<<std::endl;
  int x=c.fromX+c.clip.width/2,y=c.fromY+c.clip.height/2;
  for(auto [dx,dy]:{std::pair<int,int>{0,0},{0,-4},{0,4},{-4,0},{4,0}}) {
    bool ok=c.place(*world,x+dx,y+dy,0,false);
    out<<dx<<","<<dy<<" "<<ok<<" "<<c.reason<<std::endl;
  }
  c.cancel();
  out<<"cancel "<<c.clip.empty()<<std::endl;
  for(int id:{20,22,24}) {
    c.cutting=true;
    if(!c.capture(*world,0,0,0,0,id)) {out<<"failed "<<id<<" "<<c.reason<<std::endl;return 74;}
    out<<"ok "<<id<<" objects "<<c.clip.things.size()<<std::endl;
    c.cancel();
  }
  for(int x0:{36,35}) for(int x1:{70,71,72}) for(int y1:{88,89,90}) {
    c.cutting=true;
    if(!c.capture(*world,x0,74,x1,y1)) {out<<"select failed "<<c.reason<<std::endl;continue;}
    int u=x0+c.clip.width/2,v=74+c.clip.height/2+4;
    if(!c.place(*world,u,v,0,false)) {out<<"blocked "<<x0<<" "<<x1<<" "<<y1<<" "<<c.reason<<std::endl;continue;}
    auto before=f.pieces().size();
    if(!c.place(*world,u,v,0,true) || before!=f.pieces().size()) return 75;
    for(auto &m:world->getStaff().members()) if(m.exhibits.size() && m.visit>=0 && !f.exhibit(m.visit)) return 81;
    for(int id:{20,22,24}) {
      auto *pen=f.exhibit(id);
      if(!pen || pen->tiles.size()!=(id==24?144:120)) return 80;
    }
    out<<"moved "<<x0<<" "<<x1<<" "<<y1<<std::endl;
    int n=0;
    for(auto &a:world->getAnimals().members()) if(a.exhibit==20||a.exhibit==22||a.exhibit==24) {
      if(f.exhibitAt(int(a.x),int(a.y))!=a.exhibit) return 76;
      ++n;
    }
    out<<"tigers "<<n<<std::endl;
    c.cancel();
    static const bool keys[SDL_SCANCODE_COUNT]={};
    world->setPaused(false);
    for(int k=0;k<60;k++) world->update(keys,.1f,0.f);
    if(!gameSave(outDir+"/moved.zoo")) return 77;
    out<<"saved"<<std::endl;
    return n==9?0:78;
  }
  return 79;
}
