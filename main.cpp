#include "video.h"
#include <psp2/kernel/processmgr.h>
#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include <psp2/io/stat.h>
#include <psp2/power.h>
#include <psp2/gxm.h>
#include <psp2/display.h>
extern "C" { unsigned _newlib_heap_size_user=176*1024*1024; unsigned int sceUserMainThreadStackSize=2*1024*1024; }
#include "sound.h"
#include "ui.h"
static bool cursor=false;
static float cx=VW/2,cy=VH/2;
static int lx=0,ly=0;
void control(int ms,bool simulate){
 SceCtrlData c{};c.lx=c.ly=128;sceCtrlPeekBufferPositive(0,&c,1);
 if(simulate){
  c={};c.lx=c.ly=128;
  if((frame>=380&&frame<383)||(frame>=870&&frame<947))c.buttons|=SCE_CTRL_CROSS;
  if((frame>=1001&&frame<1003)||(frame>=1045&&frame<1047))c.buttons|=SCE_CTRL_START;
  if(frame>=696&&frame<778)c.buttons|=SCE_CTRL_DOWN;
  if(frame>=806&&frame<904)c.buttons|=SCE_CTRL_RIGHT;
  if(frame>1090){
   int phase=(frame-1091)%480;
   c.lx=phase<210?239:phase<440?17:128;
   c.ly=phase<30?38:phase>220&&phase<270?206:128;
   if((phase>=60&&phase<160)||(phase>=290&&phase<390))c.buttons|=SCE_CTRL_CROSS;
   if(phase>=204&&phase<218)c.buttons|=SCE_CTRL_RTRIGGER;
  }
 }
 static unsigned prev=0;
 U b=c.buttons,change=b^prev;prev=b;
 if((b&(SCE_CTRL_START|SCE_CTRL_SELECT))==(SCE_CTRL_START|SCE_CTRL_SELECT)){running=false;return;}
 auto axis=[](int v){int x=v-128;if(abs(x)<=24)return 0;int t=(abs(x)-24)*256/103;return x<0?-t*t:t*t;};
 int x=axis(c.lx),y=axis(c.ly);
 if(b&SCE_CTRL_RIGHT)x=65536;if(b&SCE_CTRL_LEFT)x=-65536;
 if(b&SCE_CTRL_DOWN)y=65536;if(b&SCE_CTRL_UP)y=-65536;
 if((b&SCE_CTRL_LTRIGGER)){x/=3;y/=3;}
 bool game=playing();
 tiltX=game?x:0;tiltY=game?-y:0;
 if(game)cursor=false;
 if(x||y){
  stat(FE,"dpad_enabled")=1;
  if(!game){cursor=true;cx=clamp(cx+x*ms*.000006f,0.f,VW-1.f);cy=clamp(cy+y*ms*.000006f,0.f,VH-1.f);}
 }
 static bool pressed=false,clicked=false,weapon=false;
 SceTouchData t{};sceTouchPeek(SCE_TOUCH_PORT_FRONT,&t,1);
 if(simulate){
  t.reportNum=0;
  if((frame>=470&&frame<473)||(frame>=570&&frame<573)){
   t.reportNum=1;t.report[0].x=(frame<500?284:424)*1920/VW;t.report[0].y=(frame<500?290:160)*1088/VH;
  }
 }
 bool down=t.reportNum!=0;
 if(down){lx=t.report[0].x*VW/1920;ly=t.report[0].y*VH/1088;cursor=false;cx=lx;cy=ly;}
 if(down!=pressed||down)touch(down?(pressed?2:1):0,lx,ly);
 pressed=down;
 if(change&SCE_CTRL_CROSS){
  bool active=b&SCE_CTRL_CROSS;
  if(active)clicked=!game;
  if(clicked){cursor=true;touch(active?1:0,cx,cy);}else action(1,active);
 }else if(clicked&&(b&SCE_CTRL_CROSS)&&(x||y))touch(2,cx,cy);
 if(change&SCE_CTRL_START)action(65536,b&SCE_CTRL_START);
 if(change&SCE_CTRL_CIRCLE){if(b&SCE_CTRL_CIRCLE)weapon=game;action(weapon?2:65536,b&SCE_CTRL_CIRCLE);}
 if(change&(SCE_CTRL_RTRIGGER|SCE_CTRL_SQUARE|SCE_CTRL_TRIANGLE))
  action(2,b&(SCE_CTRL_RTRIGGER|SCE_CTRL_SQUARE|SCE_CTRL_TRIANGLE));
}
void drawCursor(){
 if(!cursor)return;
 int x=cx*SX,y=cy*SY;
 for(int n=0;n<2;n++){
  SDL_SetRenderDrawColor(renderer,n?240:30,n?255:30,n?250:30,255);
  for(int i=-1+n;i<=1-n;i++){
   SDL_RenderDrawLine(renderer,x-12,y+i,x+12,y+i);
   SDL_RenderDrawLine(renderer,x+i,y-12,x+i,y+12);
  }
 }
}
uint64_t clockUs(){return sceKernelGetProcessTimeWide();}
struct Sample{int elapsed,cpu,draw,state,n;};
static Sample samples[10800];
static unsigned scanned=0,blackRows=0;
void scanRows(){
 SceDisplayFrameBuf buf{};buf.size=sizeof(buf);
 if(sceDisplayGetFrameBuf(&buf,SCE_DISPLAY_SETBUF_NEXTFRAME)<0||!buf.base||buf.width!=960||buf.height!=544)return;
 ++scanned;
 auto pixels=static_cast<const U*>(buf.base);
 for(unsigned y=0;y<buf.height;y++){
  const U* row=pixels+y*buf.pitch;
  int light=0;
  for(unsigned x=0;x<960;x+=8){
   if((row[x]&0x00f8f8f8)&&++light>12)break;
  }
  if(light<=12){if(blackRows++<8)note("Dark row %d %u",frame,y);}
 }
}
void report(int total){
 FILE* f=fopen((root+"frames.csv").c_str(),"w");if(!f)return;
 fprintf(f,"frame,interval_us,logic_us,render_us,playing,primitives\n");
 for(int i=0;i<total;i++){auto& s=samples[i];fprintf(f,"%d,%d,%d,%d,%d,%d\n",i,s.elapsed,s.cpu,s.draw,s.state,s.n);}
 fclose(f);
}
int main(int argc,char** argv){
 root="ux0:data/grabatron/";
 sceIoMkdir("ux0:data",0777);sceIoMkdir("ux0:data/grabatron",0777);
 logfile=fopen((root+"vita.log").c_str(),"w");
 note("Grabatron Vita 0.2 (build 14)");
 auto flag=readFile(root+"benchmark.txt",64);
 bool test=!flag.empty();
 const bool extended=test&&flag[0]=='2';
 bool capture=test&&!readFile(root+"capture.txt",64).empty();
 if(test){root+="bench/";sceIoMkdir("ux0:data/grabatron/bench",0777);}
 scePowerSetArmClockFrequency(444);
 scePowerSetGpuClockFrequency(222);
 scePowerSetBusClockFrequency(222);
 scePowerSetGpuXbarClockFrequency(166);
 SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"1");
 SDL_SetHint(SDL_HINT_RENDER_BATCHING,"1");
 if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER)<0){note("SDL %s",SDL_GetError());return 2;}
 auto window=SDL_CreateWindow("Grabatron Vita",0,0,960,544,0);
 renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC);
 if(!renderer){note("Video %s",SDL_GetError());return 3;}
 sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
 sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT,SCE_TOUCH_SAMPLING_STATE_START);
 try{
  statusScreen("Loading...",false);
  note("Inizio lettura dati");
  loadVM();
  note("Avvio logica");
  beginAudio();
  gameMS=L(time(nullptr))*1000;
  startGame();collect();
  auto last=clockUs(),present=last;
  int carry=0;
  unsigned activeFrames=0,slowFrames=0,worst=0;
  uint64_t activeTime=0;
  bool wasPlaying=false;
  bool bg=false;
  for(frame=0;running&&(!test||frame<(capture?1420:extended?10800:2620));frame++){
   SDL_Event event;
   while(SDL_PollEvent(&event)){
    if(event.type==SDL_QUIT)running=false;
    if(event.type==SDL_APP_WILLENTERBACKGROUND&&!bg){virt(hero,"pause()V");bg=true;wasPlaying=false;}
    if(event.type==SDL_APP_DIDENTERFOREGROUND&&bg){virt(hero,"resume()V");bg=false;}
   }
   if(bg){SDL_Delay(40);continue;}
   auto begin=clockUs();
   // Carry sub-millisecond time across frames so 60 ticks advance one second.
   int us=int(min<uint64_t>(begin-last,67000))+carry;
   int ms=test?(frame%3==0?16:17):clamp((us+500)/1000,10,67);
   carry=test?0:clamp(us-ms*1000,-500,499);
   last=begin;
   control(ms,test);
   step(ms);
   auto logicEnd=clockUs();
   // Run game logic during the previous swap, then fence before reusing draw buffers.
   if(frame) sceGxmDisplayQueueFinish();
   SDL_SetRenderDrawColor(renderer,0,0,0,255);SDL_RenderClear(renderer);
   batch.draw();drawCursor();
   auto drawEnd=clockUs();
   SDL_RenderPresent(renderer);
   auto end=clockUs();
   if(!test){
    bool active=playing();
    if(active&&wasPlaying&&!bg){
     unsigned elapsed=end-present;
     ++activeFrames;activeTime+=elapsed;worst=max(worst,elapsed);
     if(elapsed>20000)++slowFrames;
    }
    wasPlaying=active;present=end;
   }
   if(test){
    samples[frame]={int(end-present),int(logicEnd-begin),int(drawEnd-logicEnd),playing(),int(obj(stat(GFX,"drawList")).a.size())};
    present=end;
    if(frame%600==0)note("Frame %d tempo %d gioco %d oggetti %d",frame,samples[frame].elapsed,samples[frame].state,nextId);
    if(capture&&frame>=680&&samples[frame].state)scanRows();
    if(capture&&(frame==345||frame==442||frame==520||frame==706||frame==776||frame==800||frame==824||frame==876||frame==915||frame==957||frame==1040||frame==1140||frame==1280||frame==1400))shot(frame);
   }
  }
  sceGxmDisplayQueueFinish();
  if(test)report(frame);
  if(activeTime)note("Gameplay: %u frames, %.2f fps, %u over 20 ms, worst %.2f ms",activeFrames,activeFrames*1000000.0/activeTime,slowFrames,worst/1000.0);
  if(capture)note("Checked %u frames, %u dark rows",scanned,blackRows);
  virt(hero,"pause()V");note("Chiusura regolare");
 }catch(const JavaError& e){
  note("Java frame %d",frame);statusScreen("Game error. See vita.log",true);
 }catch(const exception& e){note("Frame %d: %s",frame,e.what());statusScreen(e.what(),true);}
 endAudio();
 for(auto& t:tex)if(t.gpu)SDL_DestroyTexture(t.gpu);
 SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();
 if(logfile)fclose(logfile);
 return 0;
}
