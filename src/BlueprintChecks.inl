    if(std::getenv("ZT_BLUEPRINT_CHECKS")) {
      std::ofstream log(outDir+"/blueprints.txt");
      int failures=0;
      auto check=[&](bool ok,const std::string &name) {
        log<<(ok?"PASS ":"FAIL ")<<name<<" "<<(ok?"":copyTool.reason)<<std::endl;
        if(!ok) ++failures;
      };
      auto click=[&](int x,int y) {
        auto t=hudTransform(renderer);
        Input in{};in.type=InputType::POSITIONED;in.x=int(x*t.scale+t.offsetX);in.y=int(y*t.scale+t.offsetY);
        in.position={in.x,in.y};
        in.event=InputEvent::LEFT_CLICK;gameInputs(renderer,rm,{in});
        in.event=InputEvent::LEFT_RELEASE;gameInputs(renderer,rm,{in});
      };
      auto toggle=[&](){click(copyTool.bpButton.x+14,copyTool.bpButton.y+14);};
      toggle();check(copyTool.library,"toolbar");
      capture("blueprint_empty");
      check(copyTool.bpBox.x>=copyTool.bpButton.x+copyTool.bpButton.w,"library clears toolbar");
      check(copyTool.planNameLess("Exhibit 2","Exhibit 10") &&
            copyTool.planNameLess("Area 3 Z 2","Area 3 Z 23") &&
            !copyTool.planNameLess("Exhibit 10","Exhibit 2"),"numeric name order");
      click(copyTool.button.x+14,copyTool.button.y+14);
      check(!copyTool.library && copyTool.mode==ZooCopy::Select,"direct copy from library");
      toggle();
      std::vector<int> ids;
      for(auto &e:world->getFences().exhibits()) if(e.named && !e.pocket && !e.tank) ids.push_back(e.id);
      if(ids.empty()) return 61;
      auto enter=[&](const char *name) {
        Input key{};key.type=InputType::BUTTON;
        if(*name) {
          key.event=InputEvent::TEXT_INPUT;SDL_strlcpy(key.text,name,sizeof(key.text));
          gameInputs(renderer,rm,{key});
        }
        key.event=InputEvent::KEY_DOWN;key.key=SDLK_RETURN;
        gameInputs(renderer,rm,{key});
      };
      auto b=copyTool.bpBox;
      click(b.x+32,b.y+47);
      check(copyTool.selectPlan && copyTool.mode==ZooCopy::Select,"new selection button");
      auto *pen=world->getFences().exhibit(ids.front());
      auto cell=*std::next(pen->tiles.begin(),pen->tiles.size()/2);
      auto *tile=world->getMap().getTile(cell.first,cell.second);
      world->getRenderer().centreOnWorld(cell.first+.5f,cell.second+.5f,tile->height);
      capture("blueprint_select");
      int sx,sy;
      world->pointToWindow(cell.first+.5f,cell.second+.5f,tile->height,sx,sy);
      auto t=hudTransform(renderer);
      auto mods=SDL_GetModState();SDL_SetModState(SDL_KMOD_SHIFT);
      click(int((sx-t.offsetX)/t.scale),int((sy-t.offsetY)/t.scale));
      SDL_SetModState(mods);
      check(g_hud->hasDialog(),"name dialog");
      enter("Lion Habitat");
      check(copyTool.plans.size()==1 && copyTool.plans.front().name=="Lion Habitat","named from UI");
      click(b.x+220,b.y+47);
      check(g_hud->hasDialog(),"save clipboard button");
      enter("Big cats");
      check(copyTool.plans.size()==2,"save clipboard");
      capture("blueprint_saved");
      if(copyTool.plans.size()!=2) return 66;
      const auto original=copyTool.plans.front();
      auto body=[](const std::filesystem::path &file) {
        std::ifstream in(file,std::ios::binary);
        std::string magic,label;
        in>>magic>>std::quoted(label);
        return std::string(std::istreambuf_iterator<char>(in),{});
      };
      const auto payload=body(original.file);
      check(!copyTool.renamePlan(original,"lion habitat"),"reject duplicate rename");
      check(!copyTool.renamePlan(original,"   "),"reject blank rename");
      click(b.x+257,b.y+91);
      check(g_hud->hasDialog(),"rename dialog");
      capture("blueprint_rename");
      enter("Tiger Valley");
      check(copyTool.plans.size()==2 && copyTool.plans.back().name=="Tiger Valley" &&
            copyTool.plans.back().file==original.file,"rename and reorder from UI");
      check(!payload.empty() && body(original.file)==payload,"unchanged plan content");
      check(!copyTool.clip.empty(),"rename preserves clipboard");
      click(copyTool.pasteButton.x+14,copyTool.pasteButton.y+14);
      check(!copyTool.library && copyTool.mode==ZooCopy::Paste,"direct paste from library");
      toggle();
      capture("blueprint_renamed");
      check(copyTool.readPlan(*world,original.file),"renamed plan loads");
      std::string title="Savanna";
      for(int id:ids) {
        if(!copyTool.capture(*world,0,0,0,0,id)) {check(false,"select");continue;}
        auto name=id==ids.front()?title:"Exhibit "+std::to_string(id);
        check(copyTool.storePlan(*world,name),"save "+name);
        std::filesystem::path file;
        for(auto &p:copyTool.plans) if(p.name==name) file=p.file;
        auto before=copyTool.clip;
        check(copyTool.readPlan(*world,file),"read "+name);
        check(copyTool.clip.cells.size()==before.cells.size() && copyTool.clip.things.size()==before.things.size() &&
              copyTool.clip.walls.size()==before.walls.size(),"counts");
      }
      check(!copyTool.storePlan(*world,title),"duplicate refused");
      if(!gameLoad(rm,outDir+"/second.zoo")) return 62;
      world=g_world;
      capture("blueprint_other");
      toggle();
      check(copyTool.library && copyTool.plans.size()==ids.size()+2,"other zoo library");
      capture("blueprint_library");
      check(std::any_of(copyTool.plans.begin(),copyTool.plans.end(),[&](const auto &p) {
        return p.file==original.file && p.name=="Tiger Valley";
      }),"renamed plan persists across zoos");
      int index=-1;
      for(int i=0;i<int(copyTool.plans.size());i++) if(copyTool.plans[i].name==title) index=i;
      if(index<0) return 63;
      auto box=copyTool.bpBox;
      if(index>=6) click(box.x+285,box.y+325);
      click(box.x+58,box.y+84+39*(index%6));
      check(!copyTool.library && copyTool.mode==ZooCopy::Paste,"load by click");
      if(copyTool.mode!=ZooCopy::Paste) return 64;
      auto &map=world->getMap();
      for(int y=1;y<map.getHeight();y++) for(int x=1;x<map.getWidth();x++) {
        if(!copyTool.place(*world,x,y,1e9,false)) continue;
        int quote=copyTool.cost;
        check(copyTool.place(*world,x,y,1e9,true),"place in other zoo");
        auto c=copyTool.clip.cells.front();
        check(world->getFences().exhibitAt(copyTool.ox+c.x,copyTool.oy+c.y)>=0,"new exhibit");
        check(world->undo().construction==quote,"undo and refund");
        log<<"FAILURES "<<failures<<std::endl;
        return failures;
      }
      return 65;
    }
