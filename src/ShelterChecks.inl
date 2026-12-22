if (std::getenv("ZT_SHELTER_CHECKS")) {
  std::ofstream out(outDir+"/shelter.txt");
  auto &objects=world->objectsMutable();
  auto &animals=world->getAnimals();
  if (animals.members().empty()) return 1;
  auto *m=animals.member(animals.members().front().id);
  for(int id : {8114,8100,8117,8119,59022}) {
    auto *item=ItemCatalog::get().findName(id);
    if(!item || !objects.add(item->file,3,3,4)) return 2;
    const int building=objects.objects().back().id;
    m->building=building;
    m->inside=false;
    g_hud->showBuilding(building);
    capture(("empty"+std::to_string(id)).c_str());
    auto *summary=dynamic_cast<UiText*>(g_hud->getElementById(71120));
    auto *list=dynamic_cast<UiText*>(g_hud->getElementById(71121));
    if (!summary || !list) return 3;
    out<<id<<" "<<summary->getText()<<" "<<list->getText()<<std::endl;
    if(summary->getText().find("0 / ")==std::string::npos) return 4;
    m->inside=true;
    std::vector<Input> noInputs;
    g_hud->handleInputs(noInputs);
    capture(("inside"+std::to_string(id)).c_str());
    out<<summary->getText()<<std::endl;
    if(summary->getText().find("1 / ")==std::string::npos || list->getText().find(m->name)==std::string::npos) return 5;
  }
  m->inside=false;
  std::vector<Input> none;
  g_hud->handleInputs(none);
  auto *summary=dynamic_cast<UiText*>(g_hud->getElementById(71120));
  if(!summary || summary->getText().find("0 / 12")==std::string::npos) return 6;
  out<<"exit ok"<<std::endl;
  return 0;
}