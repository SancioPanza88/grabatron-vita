#pragma once
#include "native.h"
#include <SDL2/SDL.h>
static SDL_Renderer* renderer;
struct Tex{SDL_Texture* gpu=nullptr;float iw=0,ih=0;bool nearest=false;SDL_BlendMode current=SDL_BLENDMODE_BLEND;};
static Tex tex[512];
constexpr float SX=960.f/VW,SY=544.f/VH;
int imageLoad(const string& raw){
 auto n=clean(raw);
 int id=ids[n],slot=id&511;
 if(!id||!resources.count(n)){note("Texture mancante %s",n.c_str());return 0;}
 auto& t=tex[slot];
 if(!t.gpu){
  auto b=resource(n);if(b.size()<52)fail("PVR "+n);
  int w=le32(&b[4]),h=le32(&b[8]),fmt=le32(&b[16])&0xff;
  if(w<=0||h<=0||w>1024||h>1024||b.size()<52+size_t(w*h)*(fmt==18?4:2))fail("Texture "+n);
  vector<U> px(w*h);
  for(int y=0;y<h;y++){
   U* p=px.data()+(h-y-1)*w;
   const B* in=&b[52+y*w*(fmt==18?4:2)];
   if(fmt==18){memcpy(p,in,w*4);continue;}
   for(int x=0;x<w;x++){
    U v=le16(in+2*x),r,g,b,a;
    if(fmt==16){r=(v>>12)*17;g=((v>>8)&15)*17;b=((v>>4)&15)*17;a=(v&15)*17;}
    else{
     r=(v>>11)*255/31;
     if(fmt==19){g=((v>>5)&63)*255/63;b=(v&31)*255/31;a=255;}
     else {g=((v>>6)&31)*255/31;b=((v>>1)&31)*255/31;a=(v&1)*255;}
    }
    p[x]=r|(g<<8)|(b<<16)|(a<<24);
   }
  }
  t.gpu=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ABGR8888,SDL_TEXTUREACCESS_STATIC,w,h);
  if(!t.gpu||SDL_UpdateTexture(t.gpu,nullptr,px.data(),w*4)<0)fail(string("Texture: ")+SDL_GetError());
  SDL_SetTextureBlendMode(t.gpu,SDL_BLENDMODE_BLEND);t.iw=1.f/w;t.ih=1.f/h;
 }
 I r=make(IMAGE);auto& i=obj(r);i.at("w")=int(1/t.iw);i.at("h")=int(1/t.ih);
 i.at("resourceID")=id;i.at("vramFootprint")=resources[n]->length-52;
 return r;
}
SDL_Color rgba(U c){return {B(c>>16),B(c>>8),B(c),B(c>>24)};}
struct Batch{
 SDL_Vertex vs[1536];
 Tex* texture=nullptr;
 SDL_BlendMode blend=SDL_BLENDMODE_BLEND;
 int count=0;
 void flush(){
  if(!count)return;
  auto gpu=texture?texture->gpu:nullptr;
  if(texture){
   if(texture->current!=blend){SDL_SetTextureBlendMode(gpu,blend);texture->current=blend;}
  }else SDL_SetRenderDrawBlendMode(renderer,blend);
  if(SDL_RenderGeometry(renderer,gpu,vs,count,nullptr,0)<0)fail(string("Disegno ")+SDL_GetError());
  count=0;
 }
 void use(Tex* g){
  if(texture!=g||count>1530){flush();texture=g;}
 }
 void rect(Tex& t,float x,float y,float w,float h,float angle,int trans,int u,int v,int sw,int sh,U color){
  if(!t.gpu||!w||!h||!(color>>24))return;
  // Keep the first and last samples inside their own atlas cell.
  const float inset=t.nearest?0.015625f:0.5f;
  float u0=(u+inset)*t.iw,v0=(v+inset)*t.ih,u1=(u+sw-inset)*t.iw,v1=(v+sh-inset)*t.ih;
  if(trans==1||trans==6)swap(u0,u1);
  if(trans==2||trans==6)swap(v0,v1);
  u0=clamp(u0,0.f,1.f);u1=clamp(u1,0.f,1.f);v0=clamp(v0,0.f,1.f);v1=clamp(v1,0.f,1.f);
  float ca=1,sa=0;
  if(angle!=0){ca=cosf(angle);sa=sinf(angle);}
  // Same turn direction as the game's physics: the sprite's down axis is (-sin, cos).
  // The opposite sign splits the claw arm into staggered links as soon as it leans.
  float a=ca*w,b=sa*w,c=-sa*h,d=ca*h;
  const float rx=fabsf(a)+fabsf(c),ry=fabsf(b)+fabsf(d);
  if(x+rx< -1 || x-rx>VW+1 || y+ry< -1 || y-ry>VH+1)return;
  auto col=rgba(color);
  auto vert=[&](float dx,float dy,float s,float v){
   float px=(x+dx)*SX,py=(y+dy)*SY;
   // Adjacent scenery cells use exactly the same raster edge, even when zooming.
   if(t.nearest&&angle==0){px=floorf(px+0.5f);py=floorf(py+0.5f);}
   return SDL_Vertex{{px,py},col,{s,v}};
  };
  use(&t);
  auto p=vs+count;
  p[0]=vert(-a-c,-b-d,u0,v0);p[1]=vert(a-c,b-d,u1,v0);p[2]=vert(a+c,b+d,u1,v1);
  p[3]=p[0];p[4]=p[2];p[5]=vert(-a+c,-b+d,u0,v1);count+=6;
 }
 void draw(){
  static auto sprite=cls(GRAPH "primitives/Sprite"),ex=cls(GRAPH "primitives/SpriteEx"),
    tri=cls(GRAPH "primitives/Triangle2D"),grad=cls(GRAPH "primitives/Triangle2DVertexColoured"),
    line=cls(GRAPH "primitives/Line2D"),mode=cls(GRAPH "primitives/BlendMode");
  static int sampling=cls(IMAGE)->field("pointSampling")->ofs;
  static int rid=cls(IMAGE)->field("resourceID")->ofs;
  blend=SDL_BLENDMODE_BLEND;
  for(I handle:obj(stat(GFX,"drawList")).a){
   auto& o=obj(handle);auto k=o.cl;I* p=o.a.data();
   if(k==sprite||k==ex){
    if(!p[4])continue;
    auto& img=obj(p[4]).a;auto& t=tex[img[rid]&511];
    if(!t.nearest&&img[sampling]&&t.gpu){SDL_SetTextureScaleMode(t.gpu,SDL_ScaleModeNearest);t.nearest=true;}
    if(k==sprite){
     float w=p[2]*.5f,h=p[1]*.5f;
     rect(t,p[9]+w,p[10]+h,w,h,0,p[5],p[6],p[7],p[8],p[3],p[0]);
    }else{
     float scale=p[6]/131072.f;
     rect(t,p[11],p[12],scale*p[10],scale*p[3],p[5]*(6.28318530718f/16777216),p[7],p[8],p[9],p[10],p[3],p[2]);
    }
   }else if(k==tri||k==grad){
    use(nullptr);int off=k==tri?1:3;
    bool sky=k==grad&&min({p[3],p[4],p[5]})==0&&max({p[3],p[4],p[5]})==VW;
    for(int i=0;i<3;i++){
     float py=SY*p[i+off+3];
     if(sky)py=floorf(py+0.5f);
     vs[count++]={{SX*p[i+off],py},rgba(p[k==tri?0:i]),{0,0}};
    }
   }else if(k==line){
    flush();auto c=rgba(p[0]);SDL_SetRenderDrawBlendMode(renderer,blend);SDL_SetRenderDrawColor(renderer,c.r,c.g,c.b,c.a);
    SDL_RenderDrawLineF(renderer,SX*p[1],SY*p[3],SX*p[2],SY*p[4]);
   }else if(k==mode){
    auto next=p[0]==1?SDL_BLENDMODE_ADD:SDL_BLENDMODE_BLEND;
    if(next!=blend){flush();blend=next;}
   }
  }
  flush();
 }
} batch;
void shot(int idx){
 char path[80];snprintf(path,sizeof path,"frame-%04d.bmp",idx);
 auto p=SDL_CreateRGBSurfaceWithFormat(0,960,544,32,SDL_PIXELFORMAT_ABGR8888);
 if(p&&SDL_RenderReadPixels(renderer,nullptr,p->format->format,p->pixels,p->pitch)==0){
  if(SDL_SaveBMP(p,(root+path).c_str()))note("Cattura %s",SDL_GetError());
 }
 if(p)SDL_FreeSurface(p);
}
