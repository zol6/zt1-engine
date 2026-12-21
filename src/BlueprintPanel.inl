    const bool tall=area.h>=680;
    button={2,246,tall?34:27,tall?33:28};
    pasteButton={tall?2:31,tall?281:246,button.w,button.h};
    bpButton={tall?2:60,tall?316:246,button.w,button.h};
    bpBox={49,std::max(5,std::min(245,area.h-400)),332,349};
    buttons=!g_hud->isOverPanel(button.x+14,button.y+14) &&
            !g_hud->isOverPanel(bpButton.x+14,bpButton.y+14);
    auto tile=[&](SDL_Rect b,bool active) {
      fill(b,dark);
      fill({b.x+1,b.y+1,b.w-2,b.h-2},active||SDL_PointInRect(&mouse,&b)?gold:SDL_Color{142,153,95,255});
      fill({b.x+3,b.y+3,b.w-6,b.h-6},green);
    };
    if(buttons || library) {
      tile(bpButton,library);
      int ix=bpButton.x+bpButton.w/2-9,iy=bpButton.y+bpButton.h/2-8;
      fill({ix-1,iy-1,20,18},gold);
      fill({ix,iy,18,16},{52,100,127,255});
      for(int k=0;k<3;k++) {
        fill({ix+2+6*k,iy+2,1,12},cream);fill({ix+2,iy+2+5*k,13,1},cream);
      }
      if(!library && SDL_PointInRect(&mouse,&bpButton)) bar(92,bpButton.y,171,"Blueprints (Ctrl+B)",cream);
    }
    if(library) {
      int x=bpBox.x,y=bpBox.y;
      fill(bpBox,dark);fill({x+1,y+1,330,347},{138,152,91,255});
      fill({x+3,y+3,326,343},green);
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
        text(x+16,row.y+10,265,p.name,dark);
        std::string desc=std::string(p.exhibit?"Exhibit   ":"")+std::to_string(p.width)+" x "+
          std::to_string(p.height)+"   |   Objects "+std::to_string(p.things)+"   |   Fences "+std::to_string(p.walls);
        text(x+16,row.y+26,267,desc,green);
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
      bar(x+9,y+314,58,"Prev",cream);
      text(x+129,y+327,104,std::to_string(page+1)+" / "+std::to_string(std::max(1,(int(plans.size())+5)/6)),cream);
      bar(x+264,y+314,58,"Next",cream);
      return;
    }
