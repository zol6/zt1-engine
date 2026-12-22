if (std::getenv("ZT_COMPOST_CHECKS")) {
  std::ofstream out(outDir+"/compost.txt");
  auto &objects=world->objectsMutable();
  if (!objects.add("scenery/building/compost.ai",3.f,3.f,4)) return 1;
  const int id=objects.objects().back().id;
  world->reindex();
  g_hud->showBuilding(id);
  capture("compost0");
  int i=0;
  for (int button : {71111,71112,71112,71111}) {
    click(button);
    capture(("compost"+std::to_string(++i)).c_str());
    auto *o=objects.byId(id);
    const int expected=i==2?10000:i==3?50:5000;
    out<<"selected "<<o->price<<std::endl;
    if(o->price!=expected) return 2;
    for(auto &b:objects.all()) if(b.typeName=="compost") b.price=o->price;
    auto &st=world->getStaff();
    st.takeRecycling();
    auto income=[&](){ double sum=0; for(auto &b:objects.objects()) if(b.typeName=="compost") sum+=b.income; return sum; };
    double before=income();
    for(auto &m:world->getAnimals().members()) if(m.exhibit>=0)
      world->getItems().add(ZooItems::Kind::Dung,m.exhibit,m.x+.3f,m.y);
    double paid=0;
    for(int t=0;t<1200 && !paid;++t) {
      world->update(SDL_GetKeyboardState(nullptr),.1f);
      paid=st.takeRecycling();
    }
    out<<"paid "<<paid<<" income "<<income()-before<<std::endl;
    if(!paid || std::fmod(paid,expected)!=0 || paid!=income()-before) return 3;
  }
  auto path=outDir+"/compost.zoo";
  if(!gameSave(path)||!gameLoad(rm,path)) return 4;
  auto *restored=g_world->objectsMutable().byId(id);
  if(!restored || restored->price!=5000) return 5;
  out<<"restored 5000"<<std::endl;
  return 0;
}