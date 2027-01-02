if (std::getenv("ZT_CANOPY_CHECK")) {
  std::ofstream out(outDir+"/canopy.txt");
  auto &a=world->getAnimals();
  auto &f=world->getFences();
  auto &map=world->getMap();
  auto &objs=world->objectsMutable();
  if (a.members().empty()) return 1;
  auto &m=a.mutableMembers().front();
  // Disposable fixture: reuse existing exhibit geometry, never save it.
  struct Example { const char *species; int area, plant, minimum; };
  for (auto test : {Example{"tiger",196,7014,12}, {"wtiger",196,7014,8},
                    {"leopard",196,7057,7}, {"cloulep",196,7014,9},
                    {"chimp",275,7015,25}, {"gorilla",275,7015,19}, {"baboon",275,7057,10}}) {
    auto *item=ItemCatalog::get().findName(test.plant);
    m.type=a.typeOfFile(std::string("animals/")+test.species+".ai");
    if (!item || m.type<0) return 2;
    m.exhibit=-1; m.escaped=false; m.boxed=false;
    for (const auto &ex:f.exhibits()) if (int(ex.tiles.size())==test.area) {m.exhibit=ex.id; break;}
    if (m.exhibit<0) return 3;
    for(int i=int(objs.objects().size())-1;i>=0;--i) {
      auto &o=objs.objects()[i];
      if (!o.fence && f.exhibitAt(int(o.x),int(o.y))==m.exhibit &&
          PlacedObjects::fileOf(o).find("/foliage/")!=std::string::npos) objs.remove(i);
    }
    int planted=0;
    for (auto [x,y]:f.exhibit(m.exhibit)->tiles) {
      float d=test.plant==7014?.25f:.5f;
      if(world->objectFit(item->file,x+d,y+d,0)!=Fences::Fit::Ok || !objs.add(item->file,x+d,y+d,0)) continue;
      if (++planted<test.minimum-1) continue;
      a.markDirty();
      a.suitability(m.id,map,f);
      const auto *r=a.habitatRating(m);
      if (!r) return 4;
      out<<test.species<<" "<<item->name<<" "<<planted<<" tiles "<<r->plantTiles<<" bonus "<<r->canopyBonus
         <<" target "<<r->plantMin<<"-"<<r->plantMax<<" trees "<<r->trees<<std::endl;
      if ((r->trees==100)!=(planted==test.minimum)) return 5;
      if (planted==test.minimum) break;
    }
    if (planted!=test.minimum) return 6;
  }
  out<<"PASS"<<std::endl;
  return 0;
}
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
    out<<m.name<<" "<<score<<" raw "<<r.score<<" plants "<<r.plantTiles<<" bonus "<<r.canopyBonus<<" target "<<r.plantMin<<"-"<<r.plantMax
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
      ++n;
      const int multiplier=id==7057?4:id==7058?3:1;
      if(n<8 && n!=2 && n!=3 && n!=4) continue;
      auto r=rating(*elephant);
      const int effective=std::max(n,std::min(10,n*multiplier));
      if (r.plantTiles!=n || r.plantTiles+r.canopyBonus!=effective ||
          (r.trees==100)!=(effective>=9 && effective<=11) ||
          (effective>=9 && r.objects!=base.objects)) return 5;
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