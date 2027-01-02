if (std::getenv("ZT_HABITAT_COVERAGE")) {
  std::ofstream out(outDir+"/coverage.txt");
  auto &a=world->getAnimals();
  auto &f=world->getFences();
  auto &objects=world->objectsMutable();
  auto &map=world->getMap();
  auto &members=a.mutableMembers();
  auto animal=[&](int name) {
    return std::find_if(members.begin(),members.end(),[&](const auto &m){
      return m.exhibit>=0 && a.types()[m.type].nameId==name;
    });
  };
  auto elephant=animal(5000), giraffe=animal(5033);
  if(elephant==members.end() || giraffe==members.end()) return 1;
  const int pen=elephant->exhibit;
  auto rating=[&](const auto &m) {
    a.markDirty();
    int score=a.suitability(m.id,map,f);
    const auto r=*a.habitatRating(m);
    out<<m.name<<" "<<score<<" raw "<<r.score<<" plants "<<r.plantTiles<<" target "<<r.plantMin<<"-"<<r.plantMax
       <<" trees "<<r.trees<<" objects "<<r.objects<<" missing "<<r.noShelter<<"/"<<r.noToy<<std::endl;
    return r;
  };
  auto base=rating(*elephant);
  if(base.plantMin!=9 || base.plantMax!=11 || base.plantTiles!=19 || base.trees>=100) return 2;
  const int old=giraffe->exhibit;
  giraffe->exhibit=pen;
  auto add=[&](int id,float x,float y) {
    auto *item=ItemCatalog::get().findName(id);
    return item && world->objectFit(item->file,x,y,0)==Fences::Fit::Ok && objects.add(item->file,x,y,0);
  };
  auto tiles=f.exhibit(pen)->tiles;
  bool built=false;
  for(auto [x,y]:tiles) {
    if(!tiles.count({x-1,y-1}) || !tiles.count({x+1,y+1})) continue;
    if(add(8118,x+.5f,y+.5f)) {built=true;break;}
  }
  if(!built || rating(*elephant).objects!=base.objects || rating(*giraffe).noShelter!=0) return 3;
  objects.remove(int(objects.objects().size())-1);
  if(rating(*giraffe).noShelter!=1) return 4;
  giraffe->exhibit=old;
  auto clearPlants=[&]() {
    for(int j=int(objects.objects().size())-1;j>=0;--j) {
      auto &o=objects.objects()[j];
      if(!o.fence && f.exhibitAt(int(o.x),int(o.y))==pen &&
          (o.typeName=="bush1" || o.typeName=="umbacac" || o.typeName=="baobob")) objects.remove(j);
    }
  };
  for(int id:{7048,7058,7057}) {
    clearPlants();
    int n=0;
    for(auto [x,y]:tiles) {
      float d=id==7057?.5f:.25f;
      if(!add(id,x+d,y+d)) continue;
      if(++n<8) continue;
      auto r=rating(*elephant);
      if((r.trees==100)!=(n>=9 && n<=11) || (n>=9 && r.objects!=base.objects)) return 5;
      if(n==12) break;
    }
    if(n!=12) return 6;
  }
  clearPlants();
  int n=0;
  for(auto [x,y]:tiles) {
    if(world->getIndex().blocked(x,y) || !add(7048,x+.25f,y+.25f)) continue;
    if(!add(7048,x+.75f,y+.25f) || !add(7048,x+.25f,y+.75f) || !add(7048,x+.75f,y+.75f)) return 7;
    if(++n==10) break;
  }
  auto dense=rating(*elephant);
  if(n!=10 || dense.plantTiles!=10 || dense.trees!=100 || dense.objects!=base.objects) return 8;
  out<<"PASS"<<std::endl;
  return 0;
}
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