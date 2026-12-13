#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <ctime>
#include <algorithm>
#include <string>
#include <vector>
#include <map>
#include <unordered_map>
#include <memory>
#include <stdexcept>
#include <zlib.h>
#include "manifest.h"
using namespace std;
using B=uint8_t;
using Bytes=vector<B>;
using I=int32_t;
using U=uint32_t;
using L=int64_t;
static string root;
static FILE *logfile;
template<class... T> void note(const char *format,T...args){
 if(logfile){fprintf(logfile,format,args...);fputc(10,logfile);fflush(logfile);}
#ifndef __vita__
 fprintf(stderr,format,args...);fputc(10,stderr);
#endif
}
[[noreturn]] void fail(const string& s){note("ERRORE %s",s.c_str());throw runtime_error(s);}
U le16(const B* p){return p[0]|(U(p[1])<<8);}
U le32(const B* p){return le16(p)|(le16(p+2)<<16);}
U be16(const B* p){return (U(p[0])<<8)|p[1];}
U be32(const B* p){return (be16(p)<<16)|be16(p+2);}
Bytes readFile(const string& name,size_t limit=100*1024*1024){
 FILE* f=fopen(name.c_str(),"rb"); if(!f)return {};
 fseek(f,0,SEEK_END);size_t n=ftell(f);rewind(f);
 if(n>limit){fclose(f);fail("File troppo grande "+name);}
 Bytes b(n);auto got=fread(b.data(),1,n,f);fclose(f);if(got!=n)fail("Lettura "+name);
 return b;
}
struct Zip {
 struct File{U pos,compressed,size,crc,method;};
 map<string,File> index;
 Bytes mem;
 FILE* fp=nullptr;
 size_t len=0;
 ~Zip(){if(fp)fclose(fp);}
 Bytes part(size_t k,size_t n){
  if(k>len||n>len-k)fail("ZIP incompleto");
  if(!fp)return Bytes(mem.begin()+k,mem.begin()+k+n);
  Bytes b(n);if(fseek(fp,k,SEEK_SET)!=0||fread(b.data(),1,n,fp)!=n)fail("Errore lettura ZIP");
  return b;
 }
 bool open(const string& name){
  fp=fopen(name.c_str(),"rb");if(!fp)return false;
  fseek(fp,0,SEEK_END);len=ftell(fp);parse();return true;
 }
 void parse(){
  if(!fp)len=mem.size();
  Bytes end=part(len-min<size_t>(len,65557),min<size_t>(len,65557));
  int k=int(end.size())-22;
  for(;k>=0;k--)if(le32(&end[k])==0x06054b50)break;
  if(k<0||le32(&end[k+12])>2000000)fail("ZIP non valido");
  auto cd=part(le32(&end[k+16]),le32(&end[k+12]));
  for(size_t p=0;p+46<=cd.size();){
   B* d=cd.data()+p;int n=le16(d+28);
   if(le32(d)!=0x02014b50||p+46+n>cd.size())fail("Indice ZIP non valido");
   index[string((char*)d+46,n)]={le32(d+42),le32(d+20),le32(d+24),le32(d+16),le16(d+10)};
   p+=46+n+le16(d+30)+le16(d+32);
  }
 }
 Bytes get(const string& name){
  if(!index.count(name))return {};
  auto f=index.at(name);
  if(f.compressed>12000000||f.size>12000000)fail("Voce ZIP non valida");
  auto h=part(f.pos,30);
  auto b=part(f.pos+30+le16(&h[26])+le16(&h[28]),f.compressed);
  if(!f.method)return b;
  Bytes dst(f.size);z_stream z={};
  z.next_in=b.data();z.avail_in=b.size();z.next_out=dst.data();z.avail_out=f.size;
  if(f.method!=8||inflateInit2(&z,-15)!=Z_OK)fail("Compressione ZIP non supportata");
  int r=inflate(&z,Z_FINISH);inflateEnd(&z);
  if(r!=Z_STREAM_END||z.total_out!=f.size)fail("Dati corrotti "+name);
  return dst;
 }
} package;
static string prefix;
static map<string,const Entry*> resources;
static map<int,string> names;
static map<string,int> ids;
static Bytes content(const string& name){return package.fp?package.get(prefix+name):readFile((prefix.empty()?root:prefix)+name,12000000);}
static Bytes checked(const Entry& e,Bytes b){
 if(b.size()!=e.length||crc32(0,b.data(),b.size())!=e.crc)fail(string("Controlla ")+e.path);
 return b;
}
static string clean(string s){
 if(!s.empty()&&s[0]=='/')s.erase(0,1);
 auto k=s.find('.');if(k!=string::npos)s.resize(k);
 if(!resources.count(s)&&resources.count(s+"_16b"))s+="_16b";
 return s;
}
static Bytes resource(const string& name){
 string s=clean(name);
 if(!resources.count(s)){note("Risorsa assente %s",s.c_str());return {};}
 auto &e=*resources.at(s);return checked(e,content(e.path));
}
static void openData(Zip& jar){
 #ifdef __vita__
 prefix="app0:game/";
 #endif
 jar.mem=content("game.jar");
 if(jar.mem.empty())jar.mem=content("vendor/grabatron-classes.jar");
 if(jar.mem.empty())jar.mem=content("grabatron-classes.jar");
 if(jar.mem.empty())fail("Manca Grabatron_PC_Windows.zip");
 jar.parse();
 for(auto& e:files){
  string s=e.path;
  if(s=="data/raw_ids.txt"){
   auto b=checked(e,content(s));b.push_back(0);
   char token[128];unsigned id;
   for(char* t=strtok((char*)b.data(),"\r\n");t;t=strtok(nullptr,"\r\n"))
    if(sscanf(t,"%127s %x",token,&id)==2){names[id]=token;ids[token]=id;}
  }else{
   if(package.fp&&!package.index.count(prefix+s))fail("Manca "+s);
   s=s.substr(9);resources[s.substr(0,s.find('.'))]=&e;
  }
 }
}
