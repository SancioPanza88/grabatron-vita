#pragma once
#include "vm.h"
static int tiltX=0,tiltY=0;
void sound(const string& s,I* a);
int imageLoad(const string& s);
static void writeSave(const string& name, const Bytes& buf){
 string path=root+name;
 string tmp=path+".new",bak=path+".bak";
 FILE* f=fopen(tmp.c_str(),"wb");if(!f)err("file scrittura");
 bool good=fwrite(buf.data(),1,buf.size(),f)==buf.size();if(fclose(f)||!good)err("salvataggio incompleto");
 if(auto old=fopen(path.c_str(),"rb")){fclose(old);if(auto prev=fopen(bak.c_str(),"rb")){fclose(prev);remove(bak.c_str());}rename(path.c_str(),bak.c_str());}
 if(rename(tmp.c_str(),path.c_str())){rename(bak.c_str(),path.c_str());err("salvataggio");}
}
void ioNative(const string& c,const string& s,I *a){
 auto& o=obj(*a);
 if(c==IO "PrintStream"){note("Java %s",utf(a[1]).c_str());return;}
 if(s=="<init>"){
  if(c==IO "ByteArrayInputStream"){
   auto& b=obj(a[1]).a;o.x().bytes.assign(b.begin(),b.end());
  }else if(c!=IO "ByteArrayOutputStream")o.a={a[1]};
  return;
 }
 if(s=="close"){
  if(o.cl->name==IO "FileOutputStream")writeSave(o.x().file,o.x().bytes);
  return;
 }
 if(s=="toByteArray"){
  I r=make("[B");auto& b=o.x().bytes;obj(r).a.assign(b.begin(),b.end());*a=r;return;
 }
 auto& e=obj(o.a.at(0)).x();auto& b=e.bytes;
 auto read=[&](size_t n)->uint64_t{
  if(e.pos+n>b.size())err("fine file");
  uint64_t v=0;while(n--)v=(v<<8)|b[e.pos++];return v;
 };
 auto write=[&](int n,uint64_t v){while(n--)b.push_back(v>>(n*8));};
 if(s=="readInt")*a=read(4);
 else if(s=="readShort")*a=(int16_t)read(2);
 else if(s=="readByte")*a=(int8_t)read(1);
 else if(s=="readBoolean")*a=read(1)!=0;
 else if(s=="readLong")put<uint64_t>(a,read(8));
 else if(s=="readUTF"){
  int n=read(2);if(e.pos+n>b.size())err("testo incompleto");
  *a=string16(decode(string((char*)b.data()+e.pos,n)));e.pos+=n;
 }
 else if(s=="writeInt")write(4,a[1]);
 else if(s=="writeShort")write(2,a[1]);
 else if(s=="writeLong")write(8,bits<uint64_t>(a+1));
 else if(s=="writeBoolean")write(1,a[1]!=0);
 else if(s=="writeUTF"){auto t=utf(a[1]);write(2,t.size());b.insert(b.end(),t.begin(),t.end());}
 else fail(c+s);
}
void native(CP& x,I* a,bool isStatic){
 const auto& c=x.cl->name;const auto& s=x.s;const auto& d=x.d;
 if(c==VEC){
  auto& v=obj(a[0]).a;
  if(s=="add"||s=="addElement"){v.push_back(a[1]);if(x.ret)*a=1;}
  else if(s=="size")*a=v.size();
  else if(s=="clear"||s=="removeAllElements")v.clear();
  else if(s=="ensureCapacity")v.reserve(a[1]);
  else if(s=="setSize")v.resize(a[1]);
  else if(s=="elementAt"){if(U(a[1])>=v.size())err("Vector");*a=v[a[1]];}
  else if(s=="remove"||s=="removeElementAt"||s=="removeElement"){
   if(d[1]=='I'){if(U(a[1])>=v.size())err("Vector remove");*a=v[a[1]];v.erase(v.begin()+a[1]);}
   else{auto it=find(v.begin(),v.end(),a[1]);*a=it!=v.end();if(*a)v.erase(it);}
  }else if(s!="<init>")fail(c+s);
  return;
 }
 if(c==JAVA "Object")return;
 if(c==SYSTEM "Keyb"){
  if(s=="tiltX")*a=tiltX;
  if(s=="tiltY")*a=tiltY;
  if(s=="moving")*a=!!(tiltX|tiltY);return;
 }
 if(c==SYSTEM "SoundBank"){sound(s,a);return;}
 if(c==HOST||c==APP||c==GRAB){
  if(s=="<init>")stat(HOST,"instance")=*a;
  else if(s=="openResourceAsStream"){
   auto b=resource(utf(*a));if(b.empty()){*a=0;return;}
   *a=make(IO "ByteArrayInputStream");obj(*a).x().bytes.swap(b);
  }else if(s=="openFileInput"||s=="openFileOutput"){
   string name=utf(a[1]);if(name!="savegame.bin"&&name!="options.bin"&&name!="missions.bin")err("nome file");
   if(s=="openFileInput"){
    if(name=="options.bin"&&!stat(GS,"game"))err("missing");
    auto b=readFile(root+name,2000000);if(b.empty())b=readFile(root+name+".bak",2000000);
    if(b.empty())err("missing");
    *a=make(IO "FileInputStream");obj(*a).x().bytes.swap(b);
   }else{*a=make(IO "FileOutputStream");obj(*a).x().file=name;}
  }else if(s=="getVersionString")*a=literal("1.5.5-Vita");
  else if(s=="finish")running=false;
  else if(s=="tryBuyItem")*a=-1;
  else if(x.ret)*a=0;
  return;
 }
 if(c==IMAGE){
  if(s=="getWidth")*a=obj(*a).at("w");
  else if(s=="getHeight")*a=obj(*a).at("h");
  else if(s=="createImage"||s=="createRGBImage"){
   if(d[1]=='L'&&d[2]=='j'){*a=imageLoad(utf(*a));return;}
   int w=16,h=16;if(d[1]=='I'){w=a[0];h=a[1];}
   *a=make(IMAGE);obj(*a).at("w")=w;obj(*a).at("h")=h;
  }else if(s=="getGraphics")*a=make(GRAPH "cpuGraphics");
  return;
 }
 if(c==GRAPH "cpuGraphics")return;
 if(c.rfind("java/io/",0)==0){ioNative(c,s,a);return;}
 if(c==STR||c==JAVA "StringBuilder"||c==JAVA "StringBuffer"){
  auto& t=obj(a[0]).x().str;
  if(s=="length")*a=t.size();
  else if(s=="charAt"){if(U(a[1])>=t.size())err("charAt");*a=t[a[1]];}
  else if(s=="<init>"){if(d[1]=='L'&&a[1])t=obj(a[1]).x().str;}
  else if(s=="toString")*a=string16(t);
  else if(s=="substring"){
   if(a[1]<0||a[2]<a[1]||U(a[2])>t.size())err("substring");*a=string16(t.substr(a[1],a[2]-a[1]));
  }else if(s=="append"){
   if(d[1]=='C')t+=char16_t(a[1]);
   else if(d[1]=='I')t+=decode(to_string(a[1]));
   else if(d[1]=='J')t+=decode(to_string(bits<L>(a+1)));
   else if(a[1])t+=obj(a[1]).x().str;else t+=u"null";
  }else if(s=="indexOf"){
   if(d[1]=='I')*a=t.find(char16_t(a[1]),d[2]=='I'?max(0,a[2]):0);
   else *a=t.find(obj(a[1]).x().str);
  }else if(s=="toCharArray"){
   *a=make("[C");obj(*a).a.assign(t.begin(),t.end());
  }else if(!a[1])*a=0;
  else{
   auto& u=obj(a[1]).x().str;
   if(s=="startsWith")*a=t.rfind(u,0)==0;
   else if(s=="compareTo")*a=t.compare(u);
   else if(s=="concat")*a=string16(t+u);
   else if(s=="equals")*a=t==u;
   else if(s=="equalsIgnoreCase")*a=t.size()==u.size()&&equal(t.begin(),t.end(),u.begin(),[](int a,int b){return towlower(a)==towlower(b);});
   else fail(c+s);
  }return;
 }
 if(c==JAVA "Math"){
  if(s=="abs")*a=abs(*a);else if(s=="sqrt")put<double>(a,sqrt(bits<double>(a)));
  else put<double>(a,rand()/(RAND_MAX+1.0));return;
 }
 if(c==JAVA "Character"){*a=s=="toUpperCase"?towupper(*a):!!iswlower(*a);return;}
 if(c==JAVA "Integer"){if(s=="<init>")obj(*a).x().num=a[1];else *a=obj(*a).x().num;return;}
 if(c==JAVA "System"){
  if(s=="getProperty")*a=literal("en_US");else if(s=="exit")running=false;
  else put<L>(a,gameMS);
  return;
 }
 if(c==JAVA "Thread"){
  if(s=="<init>")obj(*a).a={a[1]};
  if(s=="start")virt(obj(*a).a.at(0),"run()V");
  if(s=="sleep"&&!stat(SYSTEM "SoundBank","soundLoaded"))fail("Audio");
  return;
 }
 if(c==JAVA "Exception"||c==JAVA "RuntimeException"){
  if(s=="<init>"&&d[1]=='L')obj(*a).x().file=utf(a[1]);
  if(s=="toString")*a=string16(decode(obj(*a).x().file));
  return;
 }
 if(c.rfind("java/nio/",0)==0){
  if(s=="get"){
   auto& v=obj(a[0]).a;auto& out=obj(a[1]).a;
   if(d[2]=='S'){for(size_t i=0;i<out.size();i++)out[i]=(int16_t)((v.at(2*i)&255)|(v.at(2*i+1)<<8));}
   else for(size_t i=0;i<out.size();i++)out[i]=(v.at(i*4)&255)|((v.at(i*4+1)&255)<<8)|((v.at(i*4+2)&255)<<16)|(v.at(i*4+3)<<24);
  }
  return;
 }
 if(c==UTIL "Calendar"){
  if(s=="getInstance")*a=make(c);else{
   time_t tm0=time(nullptr);auto t=localtime(&tm0);
   switch(a[1]){case 1:*a=t->tm_year+1900;break;case 2:*a=t->tm_mon;break;case 5:*a=t->tm_mday;break;case 6:*a=t->tm_yday+1;break;case 11:*a=t->tm_hour;break;case 12:*a=t->tm_min;break;case 13:*a=t->tm_sec;break;default:*a=0;}
  }return;
 }
 if(c==UTIL "Hashtable"){
  auto& v=obj(*a).a;
  if(s=="<init>")return;
  if(s=="elements"||s=="keys"){
   *a=make(UTIL "Enumeration");for(size_t i=s=="elements";i<v.size();i+=2)obj(*a).a.push_back(v[i]);return;
  }
  for(size_t i=0;i+1<v.size();i+=2){
   I r=v[i],k=a[1];
   if(r==k||(obj(k).cl==obj(r).cl&&(obj(k).cl->name==STR?obj(r).x().str==obj(k).x().str:obj(r).x().num==obj(k).x().num))){
    *a=v[i+1];if(s=="put")v[i+1]=a[2];return;
   }
  }
  if(s=="put"){v.push_back(a[1]);v.push_back(a[2]);}*a=0;return;
 }
 if(c==UTIL "Enumeration"){
  auto& v=obj(*a);if(s=="hasMoreElements")*a=U(v.x().pos)<v.a.size();else *a=v.a.at(v.x().pos++);return;
 }
 if(c.rfind("com/jirbo",0)==0||c.rfind("com/facebook",0)==0){*a=0;return;}
 fail("Metodo "+c+"."+s+d);
}
constexpr int VW=564,VH=320;
void startGame(){
 cls(GRAB)->init();hero=make(GRAB);virt(hero,"<init>()V");
 cls(GFX)->init();graphics=make(GFX);virt(graphics,"<init>()V");refs={hero,graphics};
 stat(HOST,"lastFrameTime")=20;
 virt(hero,"init()V");stat(HOST,"loaded")=1;
 cls(FE)->init();stat(FE,"choosenControls")=stat(FE,"dpad_enabled")=stat(FE,"facebookLoginDone")=1;
 virt(stat(CANVAS,"instance"),"sizeChanged(II)V",{VW,VH});
 note("Avvio %d x %d",stat(CANVAS,"displayWidth"),stat(CANVAS,"displayHeight"));
}
void step(int ms){
 gameMS+=ms;
 stat(HOST,"lastFrameTime")=ms;stat(HOST,"fp_deltatime")=ms*66;
 invoke(CANVAS,"beginInputProcessing()V");
 virt(hero,"process()V");
 invoke(CANVAS,"endInputProcessing()V");
 invoke(GFX,"setCanvas(Landroid/graphics/Canvas;)V",{0});
 virt(stat(CANVAS,"instance"),"paint(Lcom/fgol/platform/graphics/fgolGraphics;)V",{graphics});
 if(allocations>5000)collect();
}
void touch(int kind,int x,int y){
 I p=stat(CANVAS,"instance");if(!p)return;
 virt(p,kind==1?"pointerPressed(III)V":kind==2?"pointerDragged(III)V":"pointerReleased(III)V",{0,x,y});
}
bool playing(){
 I gs=stat(APP,"gameScreen"),g=stat(GS,"game");
 return gs&&g&&stat("com/fgol/lib/gui/layout/ScreenStack","currentContainer")==gs&&!invoke(GS,"isPaused()Z")&&obj(g).at("gameState")==2;
}
void action(int key,bool on){
 auto c=stat(CANVAS,"instance");if(!c)return;
 if(key==65536&&on&&stat(GS,"currentDialog")&&stat(GS,"currentDialog")==stat(GS,"menuPause")){
  auto gs=stat(APP,"gameScreen");
  virt(gs,"controlExecuted(Lcom/fgol/lib/gui/layout/ScreenLayout;Lcom/fgol/lib/gui/control/GuiControl;)V",{gs,stat(GS,"ctrlMenu")});return;
 }
 if(key!=65536){
  if(on){
   auto w=key==2?stat(GS,"ctrlWeapon"):0;
   stat(FE,"dpad_enabled")=1;
   obj(stat(CANVAS,"pointerX")).a.at(1)=w?virt(w,"getAbsoluteXCentre()I"):-10000;
   obj(stat(CANVAS,"pointerY")).a.at(1)=w?virt(w,"getAbsoluteYCentre()I"):-10000;
  }
  key=512;
 }
 virt(c,on?"keyPressed(I)V":"keyReleased(I)V",{key});
}
