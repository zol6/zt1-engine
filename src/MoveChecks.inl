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
  int failures=0;
  auto before=f.pieces().size();
  for(int pen:{20,22,24}) {
    c.start(false,true);
    auto [x0,y0]=*f.exhibit(pen)->tiles.begin();
    c.ax=c.bx=x0+2;c.ay=c.by=y0+3;c.whole=true;c.forceArea=false;
    if(!c.select(*world)) {out<<"failed "<<pen<<" "<<c.reason<<std::endl;return 74;}
    if(c.place(*world,c.ax,c.ay-4,0,false)) return 82;
    if(!c.place(*world,c.ax,c.ay+4,0,false) || c.ox!=x0 || c.oy!=y0+4) {
      out<<"blocked "<<pen<<" "<<c.reason<<std::endl;failures++;c.cancel();continue;
    }
    ZooCopy proposal;
    if(!c.planCut(*world,false,&proposal) || c.extraPath.empty()) return 83;
    if(c.place(*world,c.ax,c.ay+4,0,true) || f.exhibitAt(x0,y0)!=pen) return 84;
    auto added=proposal.cutIds.size()-c.cutIds.size();
    if(!c.confirmPath(*world) || !g_hud->hasDialog()) return 85;
    g_hud->answerDialog(false);
    if(f.exhibitAt(x0,y0)!=pen || !c.cutting || !c.confirmPath(*world) || !g_hud->hasDialog()) return 88;
    g_hud->answerDialog(true);
    if(c.cutting || !c.clip.empty()) return 89;
    if(f.exhibitAt(x0,y0)==pen || f.exhibitAt(x0,y0+4)!=pen) return 86;
    out<<"moved "<<pen<<" path + furniture "<<added<<std::endl;
    c.cancel();
  }
  if(failures || f.pieces().size()!=before) return 87;
  int n=0;
  for(auto &a:world->getAnimals().members()) if(a.exhibit==20||a.exhibit==22||a.exhibit==24) {
    if(f.exhibitAt(int(a.x),int(a.y))!=a.exhibit) return 76;
    ++n;
  }
  out<<"tigers "<<n<<std::endl;
  static const bool keys[SDL_SCANCODE_COUNT]={};
  world->setPaused(false);
  for(int k=0;k<60;k++) world->update(keys,.1f,0.f);
  if(!gameSave(outDir+"/moved.zoo")) return 77;
  out<<"saved"<<std::endl;
  return n==9?0:78;
}
