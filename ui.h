void statusScreen(const string& s,bool error){
 note("%s",s.c_str());
 if(error){SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Grabatron Vita",s.c_str(),nullptr);return;}
 SDL_SetRenderDrawColor(renderer,0,0,0,255);SDL_RenderClear(renderer);
 auto surface=SDL_LoadBMP("app0:game/boot.bmp");
 if(surface){
  auto t=SDL_CreateTextureFromSurface(renderer,surface);SDL_FreeSurface(surface);
  SDL_Rect area{72,0,816,544};if(t)SDL_RenderCopy(renderer,t,nullptr,&area);
  SDL_RenderPresent(renderer);if(t)SDL_DestroyTexture(t);
 }else SDL_RenderPresent(renderer);
}
