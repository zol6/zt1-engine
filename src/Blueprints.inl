  // addition: named construction plans, independent of the current zoo.
  // Persist catalogue keys, never live objects, prices, zoo IDs or textures.
  struct PlanInfo {
    std::filesystem::path file;
    std::string name;
    int width=0,height=0,base=0,cells=0,things=0,walls=0;
    bool land=false,exhibit=false;
  };
  SDL_Rect bpButton{},bpBox{};
  bool library=false,selectPlan=false;
  bool ignoreResearch=false,skipMissing=false;
  // Only bypass an unfinished unlock in this zoo's research tree.
  // Never change catalogue availability or override scenario bans.
  bool planAvailable(const CatalogItem &item) const {
    auto &cat=ItemCatalog::get();
    if(cat.isAvailable(item)) return true;
    if(!ignoreResearch || item.unlockMonth>=0 || cat.forcedState().count(item.file)) return false;
    for(const auto &branch:Research::get().branches())
      for(const auto &category:branch.categories)
        for(const auto &program:category.programs)
          if(program.effect==0 && program.target==item.nameId && !program.done) return true;
    return false;
  }
  int page=0;
  static constexpr int pageSize=6;
  std::vector<PlanInfo> plans;
  static std::filesystem::path directory() {
    return std::filesystem::path(Paths::configFile()).parent_path()/"Blueprints";
  }
  static bool header(std::istream &in,PlanInfo &p) {
    std::string magic;
    if(!(in>>magic>>std::quoted(p.name)>>p.width>>p.height>>p.base>>p.land>>p.exhibit
        >>p.cells>>p.things>>p.walls) || magic!="ZT1BP1") return false;
    if(p.name.empty() || p.name.size()>160 || p.width<1 || p.width>512 ||
       p.height<1 || p.height>512 || p.base < -12 || p.base>12) return false;
    const int n=p.width*p.height;
    return p.cells>=0 && p.cells<=n && p.things>=0 && p.things<=4*n &&
      p.walls>=0 && p.walls<=4*n && p.cells+p.things+p.walls>0 &&
      (!p.land || p.cells>0) && (!p.exhibit || (p.land && p.walls>0));
  }
  void refreshPlans() {
    namespace fs=std::filesystem;
    plans.clear();
    std::error_code ec;
    for(fs::directory_iterator it(directory(),ec),end;!ec && it!=end;it.increment(ec)) {
      if(it->path().extension()!=".ztbp" || !it->is_regular_file(ec) ||
         it->file_size(ec)>16777216) continue;
      PlanInfo p;
      p.file=it->path();
      std::ifstream in(p.file);
      if(header(in,p)) plans.push_back(std::move(p));
    }
    std::sort(plans.begin(),plans.end(),[](const auto &a,const auto &b){
      return planNameLess(a.name,b.name);
    });
    page=std::clamp(page,0,std::max(0,(int(plans.size())-1)/pageSize));
  }
  // Compare digit runs without converting arbitrary user names to integers.
  static bool planNameLess(const std::string &a,const std::string &b) {
    auto digit=[](char c){return c>='0' && c<='9';};
    size_t i=0,j=0;
    while(i<a.size() && j<b.size()) {
      if(digit(a[i]) && digit(b[j])) {
        while(i<a.size() && a[i]=='0') ++i;
        while(j<b.size() && b[j]=='0') ++j;
        const auto startA=i,startB=j;
        while(i<a.size() && digit(a[i])) ++i;
        while(j<b.size() && digit(b[j])) ++j;
        if(i-startA!=j-startB) return i-startA<j-startB;
        const int cmp=a.compare(startA,i-startA,b,startB,j-startB);
        if(cmp) return cmp<0;
      } else {
        if(a[i]!=b[j]) return (unsigned char)a[i]<(unsigned char)b[j];
        ++i;++j;
      }
    }
    if(i==a.size() && j==b.size()) return a<b;
    return i==a.size();
  }
  void openLibrary() {
    cancel();selectPlan=false;library=true;page=0;refreshPlans();
  }
  bool availableName(const std::string &name,const std::filesystem::path &except={}) {
    if(name.size()>160 || name.find_first_not_of(" \t")==std::string::npos ||
       name.find_first_of("\r\n")!=std::string::npos) return fail("Choose a blueprint name");
    refreshPlans();
    for(const auto &p:plans)
      if(p.file!=except && Utils::string_to_lower(p.name)==Utils::string_to_lower(name))
        return fail("Name already in use");
    return true;
  }
  bool renamePlan(PlanInfo plan,const std::string &name) {
    namespace fs=std::filesystem;
    if(!availableName(name,plan.file)) return false;
    // Keep the catalogue keys, even when this zoo cannot place the blueprint.
    // Copy everything following the quoted name byte for byte.
    std::ifstream in(plan.file,std::ios::binary|std::ios::ate);
    const std::streamoff size=in.tellg();
    if(size<=0 || size>16777216) return fail("Cannot read blueprint");
    in.seekg(0);
    std::string magic,old;
    if(!(in>>magic>>std::quoted(old)) || magic!="ZT1BP1" || old!=plan.name)
      return fail("Blueprint changed. Reopen the library.");
    if(name==old) return true;
    const std::streamoff pos=in.tellg();
    if(pos<0 || pos>=size) return fail("Incomplete blueprint");
    std::string rest(size_t(size-pos),'\0');
    if(!in.read(rest.data(),size-pos)) return fail("Cannot read blueprint");
    in.close();
    auto tmp=plan.file;
    tmp+="."+std::to_string(SDL_GetPerformanceCounter())+".tmp";
    std::error_code ec;
    if(fs::exists(tmp,ec) || ec) return fail("Cannot create temporary file");
    std::ofstream out(tmp,std::ios::binary);
    out<<"ZT1BP1 "<<std::quoted(name)<<rest;
    out.close();
    if(out) fs::rename(tmp,plan.file,ec);
    if(!out || ec) {fs::remove(tmp,ec);return fail("Cannot rename blueprint");}
    refreshPlans();
    for(int i=0;i<int(plans.size());++i)
      if(plans[i].file==plan.file && plans[i].name==name) {page=i/pageSize;return true;}
    return fail("Cannot find renamed blueprint");
  }
  bool storePlan(World &w,const std::string &name) {
    namespace fs=std::filesystem;
    if(clip.empty()) return fail("Copy something first");
    if(!availableName(name)) return false;
    std::error_code ec;
    fs::create_directories(directory(),ec);
    if(ec) return fail("Cannot create Blueprints folder");
    // User input stays inside the file. Publish only a complete file.
    std::string key="plan-"+std::to_string(SDL_GetPerformanceCounter());
    auto tmp=directory()/(key+".tmp"),dest=directory()/(key+".ztbp");
    if(fs::exists(tmp,ec) || fs::exists(dest,ec) || ec) return fail("Cannot create blueprint");
    std::ofstream out(tmp);
    out<<"ZT1BP1 "<<std::quoted(name)<<" "<<clip.width<<" "<<clip.height<<" "<<clip.base<<" "
       <<clip.land<<" "<<clip.exhibit<<" "<<clip.cells.size()<<" "<<clip.things.size()<<" "<<clip.walls.size()<<"\n";
    for(const auto &c:clip.cells) {
      out<<c.x<<" "<<c.y<<" "<<int(c.tile.terrainType)<<" "<<int(c.tile.substrate);
      for(int h:c.tile.cornerHeight) out<<" "<<h;
      out<<" "<<std::quoted(c.path)<<"\n";
    }
    out<<std::setprecision(9);
    for(const auto &o:clip.things) {
      out<<o.x<<" "<<o.y<<" "<<o.facing<<" "<<std::quoted(o.file)<<" "<<o.colours.size();
      for(int v:o.colours) out<<" "<<v;
      out<<"\n";
    }
    for(const auto &p:clip.walls)
      out<<p.edge.alongX<<" "<<p.edge.x<<" "<<p.edge.y<<" "<<p.facing<<" "<<p.gate
         <<" "<<std::quoted(w.fences.types()[p.type].key)<<"\n";
    out<<"END\n";
    out.close();
    if(out) fs::rename(tmp,dest,ec);
    if(!out || ec) { fs::remove(tmp,ec);return fail("Cannot save blueprint"); }
    refreshPlans();
    for(int i=0;i<int(plans.size());i++) if(plans[i].file==dest) {page=i/pageSize;return true;}
    return fail("Cannot read saved blueprint");
  }
  void askPlanName() {
    openLibrary();
    int n=int(plans.size())+1;
    std::string suggested;
    do {
      suggested=std::string(clip.exhibit?"Exhibit ":"Blueprint ")+std::to_string(n++);
    } while(std::any_of(plans.begin(),plans.end(),[&](const PlanInfo &p){
      return Utils::string_to_lower(p.name)==Utils::string_to_lower(suggested);
    }));
    g_hud->askName("Name this blueprint",suggested,
      [this](const std::string &name) {
        if(!name.empty() && !storePlan(*g_world,name)) g_hud->showMessage(reason);
      });
  }
  bool readPlan(World &w,const std::filesystem::path &file) {
    reason="Invalid or incomplete blueprint";
    std::error_code ec;
    if(std::filesystem::file_size(file,ec)>16777216 || ec) return false;
    std::ifstream in(file);
    PlanInfo p;
    if(!header(in,p)) return false;
    Stamp next;
    next.width=p.width; next.height=p.height; next.base=p.base;
    next.land=p.land; next.exhibit=p.exhibit;
    auto &cat=ItemCatalog::get();
    std::set<XY> used;
    for(int i=0;i<p.cells;i++) {
      Cell c{};
      int terrain,material;
      if(!(in>>c.x>>c.y>>terrain>>material) || c.x<0 || c.x>=p.width || c.y<0 || c.y>=p.height ||
         !used.emplace(c.x,c.y).second || terrain<0 || terrain>17 || material<0 || material>255) return false;
      c.tile.terrainType=uint8_t(terrain);c.tile.substrate=uint8_t(material);
      for(auto &h:c.tile.cornerHeight) if(!(in>>h) || h < -12 || h>12) return false;
      c.tile.height=c.tile.cornerHeight[0];
      if(!(in>>std::quoted(c.path))) return false;
      if(!c.path.empty()) {
        auto *item=cat.find("paths/"+c.path+".ai");
        if(!item) {
          if(!skipMissing) return fail("Missing path: "+c.path);
          ++next.skipped;
          c.path.clear();
          if(!next.land) continue;
        } else {
          if(!planAvailable(*item)) return fail("Locked path: "+item->name);
          c.price=item->cost;
        }
      }
      next.cells.push_back(std::move(c));
    }
    for(int i=0;i<p.things;i++) {
      Thing o{};
      int parts;
      if(!(in>>o.x>>o.y>>o.facing>>std::quoted(o.file)>>parts) || !std::isfinite(o.x) || !std::isfinite(o.y) ||
         o.x<0 || o.y<0 || o.x>=p.width || o.y>=p.height || o.facing<0 || o.facing>7 ||
         parts<0 || parts>128 || o.file.rfind("scenery/",0)!=0) return false;
      const auto *item=cat.find(o.file);
      for(int k=0;k<parts;k++) {
        int v;
        if(!(in>>v) || v < -1 || v>255) return false;
        o.colours.push_back(v);
      }
      if(!item) {
        if(!skipMissing) return fail("Missing: "+o.file);
        ++next.skipped;
        continue;
      }
      if(item->members.count("zoogate") || w.fences.isZooGate(item->type)) return fail("Protected gate");
      if(!planAvailable(*item)) return fail("Locked: "+item->name);
      o.cost=item->cost;
      auto [fx,fy]=w.footprintOf(o.file);
      o.fx=std::max(1,fx); o.fy=std::max(1,fy);
      if(o.facing&2) std::swap(o.fx,o.fy);
      next.things.push_back(std::move(o));
    }
    std::set<Edge> edges;
    for(int i=0;i<p.walls;i++) {
      Wall a{};
      auto &e=a.edge;
      std::string key;
      if(!(in>>e.alongX>>e.x>>e.y>>a.facing>>a.gate>>std::quoted(key)) ||
         e.x<0 || e.y<0 || e.x>p.width-int(e.alongX) || e.y>p.height-int(!e.alongX) ||
         a.facing<0 || a.facing>7 || !edges.insert(e).second) return false;
      a.type=w.fences.typeIndex(key);
      if(a.type<0) {
        if(!skipMissing) return fail("Missing fence: "+key);
        ++next.skipped;
        ++next.skippedWalls;
        continue;
      }
      const auto &type=w.fences.types()[a.type];
      const auto *item=cat.find(type.file);
      if(type.zooWall || type.tank || (item && !planAvailable(*item))) return fail("Fence unavailable: "+key);
      next.walls.push_back(a);
    }
    std::string end;
    if(!(in>>end) || end!="END") return false;
    if(next.empty()) return fail("No usable items in this blueprint");
    next.anchorSingleFence();
    clip=std::move(next);turn=0;recheckAt=0;valid=false;reason.clear();
    return true;
  }
  bool planInput(const Input &in,bool down) {
    auto inside=[&](SDL_Rect b){return SDL_PointInRect(&mouse,&b);};
    if(mode!=Drag && (buttons || library) && inside(bpButton)) {
      onMap=false;
      if(down) {
        if(library) library=false; else openLibrary();
        ignoreRelease=true;
      }
      return true;
    }
    if(!library) return false;
    if(buttons && (inside(button) || inside(cutButton) || inside(pasteButton)) && in.event!=InputEvent::RIGHT_CLICK)
      return false;
    if(in.event==InputEvent::RIGHT_CLICK) {library=false;return true;}
    if(!inside(bpBox)) {
      if(down) {library=false;ignoreRelease=true;return true;}
      return false;
    }
    int x=mouse.x-bpBox.x,y=mouse.y-bpBox.y;
    int last=std::max(0,(int(plans.size())-1)/pageSize);
    if(in.event==InputEvent::SCROLL_DOWN) page=std::min(page+1,last);
    if(in.event==InputEvent::SCROLL_UP) page=std::max(page-1,0);
    if(!down) return true;
    ignoreRelease=true;
    if(y<29 && x>=bpBox.w-30) library=false;
    else if(y>=32 && y<63) {
      if(x<bpBox.w/2) {
        start(false);
        if(mode==Select) {library=false;selectPlan=true;}
      } else if(!clip.empty()) askPlanName();
    } else if(y>=74 && y<74+pageSize*39) {
      int i=page*pageSize+(y-74)/39;
      if(i>=int(plans.size())) return true;
      auto p=plans[i];
      if(x>=bpBox.w-40) {
        g_hud->askConfirm("Archive "+p.name+"?",[this,p]() {
          std::error_code ec;
          auto archived=p.file;archived.replace_extension(".archived");
          if(std::filesystem::exists(archived,ec) || ec) {g_hud->showMessage("Archive already exists");return;}
          std::filesystem::rename(p.file,archived,ec);
          if(ec) g_hud->showMessage("Cannot archive blueprint");
          refreshPlans();
        });
      } else if(x>=235) {
        g_hud->askName("Rename blueprint",p.name,[this,p](const std::string &name) {
          if(!name.empty() && !renamePlan(p,name)) g_hud->showMessage(reason);
        });
      } else if(!canStart(*g_world)) g_hud->showMessage("Finish the current tool first.");
      else if(readPlan(*g_world,p.file)) {library=false;start(true);}
      else g_hud->showMessage(reason);
    } else if(y>=343 && y<371) {
      if(x>=8 && x<163) ignoreResearch=!ignoreResearch;
      if(x>=168 && x<323) skipMissing=!skipMissing;
    } else if(y>=313 && y<341) {
      if(x<72) page=std::max(0,page-1);
      if(x>bpBox.w-72) page=std::min(last,page+1);
    }
    return true;
  }
