if(std::getenv("ZT_RATING_CHECKS")) {
  std::ofstream out(outDir+"/rating.txt");
  auto &a=world->getAnimals();
  std::set<std::pair<int,int>> seen;
  for(const auto &m:a.members()) {
    const auto &t=a.types()[m.type];
    if((t.nameId!=5031 && t.nameId!=5034 && t.nameId!=5037 && t.nameId!=5041) || !seen.emplace(m.type,m.exhibit).second) continue;
    int score=a.suitability(m.id,world->getMap(),world->getFences());
    auto *r=a.habitatRating(m);
    out<<m.name<<" "<<t.key<<" pen "<<m.exhibit<<" "<<score<<std::endl;
    if(!r) continue;
    out<<r->score<<" land "<<r->terrain<<" objects "<<r->objects<<" trees "<<r->trees<<" rocks "<<r->rocks<<" hills "<<r->elevation<<" shelter "<<r->shelters<<" toys "<<r->toys<<std::endl;
    out<<"plants "<<r->foliage<<"/"<<t.treePref<<" rock "<<r->rockShare<<"/"<<t.rockPref<<" hills "<<r->hills<<"/"<<t.elevationPref<<" unused "<<r->unusedShelters<<" no "<<r->noShelter<<std::endl;
    for(int k=0;k<18;k++) if(r->count[k] || t.compatTerrain[k]>0) out<<k<<" "<<r->pct[k]<<" / "<<t.compatTerrain[k]<<" count "<<r->count[k]<<std::endl;
    for(auto [id,v]:r->dislikes)out<<rm->getString(id)<<" "<<v<<std::endl;
    g_hud->showAnimal(m.id);
    world->centreOnAnimal(m.id);
    capture(("base"+std::to_string(t.nameId)).c_str());
    auto panel=g_hud->getElementById(3101)->getLastRect();
    auto tr=hudTransform(renderer);
    auto send=[&](InputEvent ev,int x,int y) {
      Input in{};in.type=InputType::POSITIONED;in.event=ev;
      in.x=int((panel.x+x)*tr.scale+tr.offsetX);in.y=int((panel.y+y)*tr.scale+tr.offsetY);in.position={in.x,in.y};
      gameInputs(renderer,rm,{in});
    };
    send(InputEvent::LEFT_CLICK,26,64);send(InputEvent::LEFT_RELEASE,26,64);
    capture(("rating"+std::to_string(t.nameId)).c_str());
    for(int j=0;j<7;j++) send(InputEvent::SCROLL_DOWN,80,140);
    capture(("detail"+std::to_string(t.nameId)).c_str());
    for(int j=0;j<7;j++) send(InputEvent::SCROLL_DOWN,80,140);
    capture(("liked"+std::to_string(t.nameId)).c_str());
    if (!t.needShelter) continue;
    for(int id:{7033,9222,8115}) {
      auto *item=ItemCatalog::get().findName(id);
      if(!item) continue;
      for(auto [x,y]:world->getFences().exhibit(m.exhibit)->tiles) {
        if(world->getFences().exhibitAt(x,y)!=m.exhibit || world->getIndex().blocked(x,y)) continue;
        auto &objs=world->objectsMutable();
        if(world->objectFit(item->file,x+.5f,y+.5f,0)!=Fences::Fit::Ok || !objs.add(item->file,x+.5f,y+.5f,0)) continue;
        a.markDirty();
        out<<item->name<<" score "<<a.suitability(m.id,world->getMap(),world->getFences())<<" raw "<<a.habitatRating(m)->score<<std::endl;
        objs.remove(int(objs.objects().size())-1);
        a.markDirty();
        break;
      }
    }
  }
  return seen.empty()?1:0;
}