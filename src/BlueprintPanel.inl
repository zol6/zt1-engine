    const bool tall=area.h>=680;
    button={tall?8:2,246,tall?34:27,tall?33:28};
    cutButton={tall?8:31,tall?281:246,button.w,button.h};
    pasteButton={tall?8:60,tall?316:246,button.w,button.h};
    bpButton={tall?8:89,tall?351:246,button.w,button.h};
    bpBox={tall?49:119,std::max(5,std::min(245,area.h-400)),332,380};
    buttons=!g_hud->isOverPanel(button.x+14,button.y+14) &&
            !g_hud->isOverPanel(bpButton.x+14,bpButton.y+14);
    auto tile=[&](SDL_Rect b,bool active) {
      drawRoundHudButton(b,active,SDL_PointInRect(&mouse,&b),
                         b.x==pasteButton.x && b.y==pasteButton.y && clip.empty(),fill);
    };
    if(buttons || library) {
      tile(bpButton,library);
      int ix=bpButton.x+bpButton.w/2-7,iy=bpButton.y+bpButton.h/2-6;
      fill({ix-1,iy-1,17,15},dark);
      fill({ix,iy,15,13},{28,79,148,255});
      for(int k=0;k<3;k++) {
        fill({ix+2+5*k,iy+2,1,9},cream);fill({ix+2,iy+2+4*k,11,1},cream);
      }
      if(!library && SDL_PointInRect(&mouse,&bpButton)) bar(92,bpButton.y,171,"Blueprints (Ctrl+B)",cream);
    }
    auto drawLibrary=[&]() {
      int x=bpBox.x,y=bpBox.y;
      fill(bpBox,dark);fill({x+1,y+1,330,378},{138,152,91,255});
      fill({x+3,y+3,326,374},green);
      text(x+13,y+17,265,"Blueprint Library",gold);text(x+311,y+17,14,"X",gold);
      bar(x+8,y+33,155,"New selection",cream);
      bar(x+168,y+33,155,"Save clipboard",clip.empty()?SDL_Color{155,161,135,255}:gold);
      text(x+12,y+67,300,"Click a plan to place it.  X archives it.",cream);
      for(int j=0;j<pageSize;j++) {
        int i=page*pageSize+j;
        if(i>=int(plans.size())) break;
        auto &p=plans[i];
        SDL_Rect row{x+9,y+75+j*39,314,37};
        fill(row,SDL_PointInRect(&mouse,&row)?SDL_Color{252,223,135,255}:cream);
        text(x+16,row.y+10,214,p.name,dark);
        std::string desc=std::string(p.exhibit?"Exhibit  ":"")+std::to_string(p.width)+"x"+
          std::to_string(p.height)+"  |  "+std::to_string(p.things)+" objects  |  "+std::to_string(p.walls)+" fences";
        text(x+16,row.y+26,214,desc,green);
        SDL_Rect rename{x+235,row.y+5,57,27};
        fill(rename,SDL_PointInRect(&mouse,&rename)?dark:green);
        text(x+239,row.y+18,49,"Rename",cream);
        fill({x+294,row.y+5,1,27},{187,164,92,255});
        text(x+305,row.y+18,15,"X",{139,54,30,255});
      }
      if(plans.empty()) {
        text(x+18,y+126,293,"No blueprints saved yet.",gold);
        text(x+18,y+157,295,"Choose New selection, then drag an area",cream);
        text(x+18,y+176,295,"or Shift-click inside an exhibit.",cream);
        text(x+18,y+215,295,"Save clipboard keeps your current copy",cream);
        text(x+18,y+234,295,"for use in other zoos.",cream);
      }
      auto option=[&](int left,bool on,const char *label) {
        SDL_Rect box{left,y+343,155,28};
        fill(box,SDL_PointInRect(&mouse,&box)?dark:green);
        fill({left+3,y+349,16,16},on?gold:cream);
        fill({left+5,y+351,12,12},dark);
        if(on) text(left+7,y+357,10,"X",gold);
        text(left+24,y+357,130,label,on?gold:cream);
      };
      option(x+8,ignoreResearch,"Ignore Research");
      option(x+168,skipMissing,"Skip Missing Items");
      bar(x+9,y+314,58,"Prev",cream);
      text(x+129,y+327,104,std::to_string(page+1)+" / "+std::to_string(std::max(1,(int(plans.size())+5)/6)),cream);
      bar(x+264,y+314,58,"Next",cream);
    };
