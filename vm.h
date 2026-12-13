#pragma once
#include <cwctype>
#include "archive.h"
#define SYSTEM "com/fgol/platform/system/"
#define HOST SYSTEM "Host"
#define GRAPH "com/fgol/platform/graphics/"
#define IMAGE GRAPH "fgolImage"
#define CANVAS GRAPH "fgolCanvas"
#define GFX GRAPH "glGraphics"
#define GAME "com/fgol/game/"
#define APP GAME "GameApp"
#define FE GAME "FrontEnd"
#define GS GAME "GameScreen"
#define GRAB "com/fgol/grabatron1/Grabatron"
#define JAVA "java/lang/"
#define IO "java/io/"
#define UTIL "java/util/"
#define STR JAVA "String"
#define VEC UTIL "Vector"
struct Class;
struct Method;
struct Member {int ofs=-1; I stat[2]={};bool wide=false;};
struct CP {
 string s,d;
 int tag=0,i=0,j=0;
 I lo=0,hi=0;
 Class *cl=nullptr,*prev=nullptr;
 Member *field=nullptr;
 Method *target=nullptr;
 // Cache a second receiver for alternating sprite and object subclasses.
 Class *other=nullptr;
 Method *alternate=nullptr;
 enum Native { Generic, Size, At, Append, Clear, Abs, Sqrt } nativeId=Generic;
 int nargs=0,ret=0;
};
struct Handler {int start,end,pc;};
struct Method {
 uint64_t ticks=0;
 void (*fast)(CP*,I*)=nullptr;
 Class *cl=nullptr;
 string name;
 int locals=0,stack=0;
 Bytes code;
 vector<Handler> handlers;
};
struct Class {
 string name;
 Class* base=nullptr;
 vector<Class*> ifaces;
 vector<CP> cp;
 map<string,Member> fields;
 map<string,Method> methods;
 bool ready=false,linked=false;
 int count=0;
 vector<pair<string,int>> own;
 void link(){
  if(linked)return;
  linked=true;
  if(base){base->link();count=base->count;}
  for(auto& x:own){auto& f=fields[x.first];f.ofs=count;count+=x.second;}
 }
 bool is(Class *t){
  for(Class *k=this;k;k=k->base){
   if(k==t)return true;
   for(auto a:k->ifaces)if(a==t)return true;
  }
  return false;
 }
 Member *field(const string& s){
  for(Class *k=this;k;k=k->base){
   auto p=k->fields.find(s);
   if(p!=k->fields.end())return &p->second;
  }
  fail(name+" campo "+s);
 }
 Method* method(const string& s){
  for(Class *k=this;k;k=k->base){
   auto p=k->methods.find(s);if(p!=k->methods.end())return &p->second;
  }
  return nullptr;
 }
 void init();
};
static map<string,Class> registry;
Class* cls(const string& s){auto& k=registry[s];if(k.name.empty())k.name=s;return &k;}
I& stat(const char* c,const char* s){return cls(c)->field(s)->stat[0];}
struct Extra {
 u16string str;
 Bytes bytes;
 string file;
 int pos=0,num=0;
};
struct Obj {
 Class* cl;
 bool mark=false;
 int width=1;
 vector<I> a;
 unique_ptr<Extra> more;
 Extra& x(){if(!more)more.reset(new Extra);return *more;}
 I& at(const char *s){return a[cl->field(s)->ofs];}
};
const I REF=0x5ca00000;
const U MAXOBJ=262144;
Obj* pool[MAXOBJ];
static vector<I> freeList,refs;
static I nextId=1;
static int allocations=0;
struct JavaError{I handle;};
I make(Class *c,int length=-1,int w=1){
 I id;
 if(!freeList.empty()){id=freeList.back();freeList.pop_back();}
 else id=nextId++;
 if(U(id)>=MAXOBJ||length>8000000)fail("Limite memoria");
 Obj *o=pool[id]=new Obj();o->cl=c;o->width=w;
 o->a.resize(length<0?c->count:length*w);allocations++;
 return id+REF;
}
I make(const string& c){return make(cls(c));}
[[noreturn]] void err(const char* what){
 I id=make(JAVA "Exception");pool[id-REF]->x().file=what;throw JavaError{id};
}
inline Obj& obj(I r){
 if(U(r)-REF>=MAXOBJ||!pool[r-REF])err("riferimento nullo");
 return *pool[r-REF];
}
static map<string,I> interned;
u16string decode(const string& s){
 u16string ret;for(size_t i=0;i<s.size();){
  int c=(B)s[i++];int n=c<128?0:c<224?1:2;
  if(n)c&=n==1?31:15;
  while(n--&&i<s.size())c=c*64+(s[i++]&63);
  ret+=(char16_t)c;
 }return ret;
}
string encode(const u16string& s){
 string out;for(unsigned c:s){
  if(c&&c<128)out+=char(c);
  else {if(c>=2048){out+=char(224|(c>>12));out+=char(128|((c>>6)&63));}
  else out+=char(192|(c>>6));
  out+=char(128|(c&63));}
 }return out;
}
I string16(const u16string& s){I id=make(STR);obj(id).x().str=s;return id;}
I literal(const string& s){I& r=interned[s];if(!r)r=string16(decode(s));return r;}
string utf(I id){return id?encode(obj(id).x().str):"null";}
// Only called at a frame boundary. Arrays and fields share the same 32-bit cells.
void collect(){
 vector<Obj*> work;
 auto push=[&](I n){if(U(n)-REF<U(nextId)){auto o=pool[n-REF];if(o&&!o->mark){o->mark=true;work.push_back(o);}}};
 for(auto& k:registry)for(auto& x:k.second.fields)if(x.second.ofs<0)push(x.second.stat[0]);
 for(auto& x:interned)push(x.second);
 for(auto x:refs)push(x);
 while(!work.empty()){
  auto t=work.back();work.pop_back();
  for(auto v:t->a)push(v);
 }
 for(int id=1;id<nextId;++id)if(auto o=pool[id]){
  if(o->mark)o->mark=false;
  else{delete o;pool[id]=nullptr;freeList.push_back(id);}
 }
 allocations=0;
}
int slots(char c){return c=='J'||c=='D'?2:c=='V'?0:1;}
int params(const string& s){
 int n=0;
 for(size_t i=1;s.at(i)!=')';i++){
  if(s[i]=='['){n++;while(s[i]=='[')i++;}
  else n+=slots(s[i]);
  if(s[i]=='L')i=s.find(';',i);
 }
 return n;
}
struct Reader {
 const B* p;
 U u1(){return *p++;}
 U u2(){auto v=be16(p);p+=2;return v;}
 U u4(){auto v=be32(p);p+=4;return v;}
};
// Individual class files are accepted only from the reference build (see manifest.h).
void readClass(const Bytes& b){
 Reader a{b.data()+8};vector<CP> c(a.u2());
 for(size_t i=1;i<c.size();++i){
  auto& v=c[i];v.tag=a.u1();
  switch(v.tag){
   case 1:{int n=a.u2();v.s.assign((const char*)a.p,n);a.p+=n;break;}
   case 3:case 4:v.lo=a.u4();break;
   case 5:case 6:v.hi=a.u4();v.lo=a.u4();++i;break;
   case 7:case 8:v.i=a.u2();break;
   case 9:case 10:case 11:case 12:v.i=a.u2();v.j=a.u2();break;
   default:fail("Formato Java");
  }
 }
 for(auto& x:c){if(x.tag==7)x.cl=cls(c[x.i].s);if(x.tag==8)x.lo=literal(c[x.i].s);}
 for(auto& x:c)if(x.tag>=9&&x.tag<=11){
  x.cl=c[x.i].cl;CP& y=c[x.j];x.s=c[y.i].s;x.d=c[y.j].s;
  if(x.tag>9){x.nargs=params(x.d);x.ret=slots(x.d[x.d.find(')')+1]);}
 }
 a.u2();auto k=c[a.u2()].cl;k->base=c[a.u2()].cl;
 for(int n=a.u2();n--;)k->ifaces.push_back(c[a.u2()].cl);
 for(int n=a.u2();n--;){
  int access=a.u2();string s=c[a.u2()].s;string d=c[a.u2()].s;auto& m=k->fields[s];
  m.wide=slots(d[0])==2;
  if(!(access&8))k->own.emplace_back(s,1+m.wide);
  for(int l=a.u2();l--;){
   string t=c[a.u2()].s;int size=a.u4();
   if(t=="ConstantValue"){auto& v=c[a.u2()];m.stat[0]=v.lo;m.stat[1]=v.hi;}
   else a.p+=size;
  }
 }
 for(int n=a.u2();n--;){
  a.u2();string s=c[a.u2()].s;s+=c[a.u2()].s;
  auto& m=k->methods[s];m.cl=k;m.name=s;
  for(int l=a.u2();l--;){
   string t=c[a.u2()].s;int size=a.u4();auto end=a.p+size;
   if(t=="Code"){
    m.stack=a.u2();m.locals=a.u2();int length=a.u4();
    m.code.assign(a.p,a.p+length);a.p+=length;
    for(int q=a.u2();q--;){Handler h;h.start=a.u2();h.end=a.u2();h.pc=a.u2();a.u2();m.handlers.push_back(h);}
   }
   a.p=end;
  }
 }
 k->cp.swap(c);
}
static I stackVM[131072];
static int depth=0,top=0;
static bool running=true;
static long long gameMS;
static I frame=0,hero=0,graphics=0;
void run(Method* m,I* args);
void Class::init(){
 if(ready)return;
 ready=true;if(base)base->init();
 auto i=methods.find("<clinit>()V");if(i!=methods.end())run(&i->second,stackVM+top);
}
I invoke(const char* c,const char* s,initializer_list<I> params={}){
 auto k=cls(c);k->init();I* a=stackVM+top;
 copy(params.begin(),params.end(),a);
 auto m=k->method(s);if(!m)fail(k->name+"."+s);
 run(m,a);return a[0];
}
I virt(I id,const char* s,initializer_list<I> params={}){
 auto k=obj(id).cl;I* a=stackVM+top;a[0]=id;
 copy(params.begin(),params.end(),a+1);
 auto m=k->method(s);if(!m)fail(k->name+"."+s);
 run(m,a);return a[0];
}
static void installFast();
void loadVM(){
 Zip j;openData(j);
 for(auto& e:classes)readClass(checked(e,j.get(e.path)));
 auto host=cls(HOST);
 host->own.emplace_back("mFacebook",1);host->fields["mFacebook"];
 for(auto s:{"strResourcePackage","instance","defaultOrientation","dodgyCalibratePosition","dodgyCurrentSensorPosition","billingAvailable","sensorTilt","hasFocus","finishedLoading","isLoading","doFinishedLoading","applicationPaused","crapDevice","fp_deltatime","lastFrameTime","loaded"})host->fields[s];
 for(auto s:{"vramFootprint","pointSampling","resourceID","invalidated","isDynamic","w","h"}){
  cls(IMAGE)->own.emplace_back(s,1);cls(IMAGE)->fields[s];
 }
 host->fields["sensorTilt"].stat[0]=make(cls("[F"),3);
 cls(JAVA "System")->fields["out"].stat[0]=make(IO "PrintStream");
 cls(SYSTEM "SoundBank")->fields["soundLoaded"];
 cls("android/os/Build")->fields["DEVICE"].stat[0]=literal("desktop");
 cls("android/os/Build")->fields["MANUFACTURER"].stat[0]=literal("PC");
 cls("android/os/Build$VERSION")->fields["SDK_INT"].stat[0]=28;
 cls("java/nio/ByteOrder")->fields["LITTLE_ENDIAN"].stat[0]=make("java/nio/ByteOrder");
 for(auto& p:registry)p.second.link();
 for(auto& p:registry)for(auto& v:p.second.cp)
 if(v.tag==9)v.field=v.cl->field(v.s);
 else if(v.tag==10||v.tag==11){
  if(v.cl->name==VEC){
   if(v.s=="size")v.nativeId=CP::Size;
   else if(v.s=="elementAt")v.nativeId=CP::At;
   else if(v.s=="add"||v.s=="addElement")v.nativeId=CP::Append;
   else if(v.s=="clear"||v.s=="removeAllElements")v.nativeId=CP::Clear;
  }else if(v.cl->name==JAVA "Math"){
   if(v.s=="abs"&&v.d=="(I)I")v.nativeId=CP::Abs;
   if(v.s=="sqrt"&&v.d=="(D)D")v.nativeId=CP::Sqrt;
  }
 }
 installFast();
 note("Classi verificate %d",(int)size(classes));
}
template<class T>T bits(const I* p){T t;memcpy(&t,p,sizeof(t));return t;}
template<class T>void put(I* p,T t){memcpy(p,&t,sizeof(t));}
I multi(const string& t,int d,I* dims){
 if(*dims<0)err("array");
 I r=make(cls(t),*dims,(t=="[J"||t=="[D")?2:1);
 if(d>1)for(auto& e:obj(r).a)e=multi(t.substr(1),d-1,dims+1);
 return r;
}
void native(CP& x,I* a,bool isStatic);
static inline I* element(I id,I index,int width){
 auto& o=obj(id);if(U(index)>=o.a.size()/width)err("indice array");
 return o.a.data()+index*width;
}
void dispatch(CP& x,I *a,int op){
 Class *k=x.cl;
 if(op==184){if(!k->ready)k->init();}
 else if(op!=183)k=obj(*a).cl;
 if(x.prev!=k){
  if(x.other==k){
   swap(x.prev,x.other);swap(x.target,x.alternate);
  }else{
   x.other=x.prev;x.alternate=x.target;
   x.prev=k;x.target=k->method(x.s+x.d);
  }
 }
 if(x.target){run(x.target,a);return;}
 switch(x.nativeId){
  case CP::Size:*a=obj(*a).a.size();return;
  case CP::At:{auto& v=obj(*a).a;if(U(a[1])>=v.size())err("Vector");*a=v[a[1]];return;}
  case CP::Append:obj(*a).a.push_back(a[1]);if(x.ret)*a=1;return;
  case CP::Clear:obj(*a).a.clear();return;
  case CP::Abs:*a=abs(*a);return;
  case CP::Sqrt:put<double>(a,sqrt(bits<double>(a)));return;
  default:native(x,a,op==184);
 }
}
struct Scope{int save;~Scope(){top=save;--depth;}};
#define OPINT(n,oper) case n:--sp;sp[-1]=sp[-1] oper sp[0];break
#define OPLONG(n,oper) case n:sp-=2;put<L>(sp-2,bits<L>(sp-2) oper bits<L>(sp));break
#define OPFLOAT(n,oper) case n:--sp;put<float>(sp-1,bits<float>(sp-1) oper bits<float>(sp));break
#define TEST(n,oper) case n:pc=(*--sp oper 0)?at+(int16_t)be16(pc):pc+2;break
#define CMP(n,oper) case n:sp-=2;pc=(sp[0] oper sp[1])?at+(int16_t)be16(pc):pc+2;break
void run(Method* m,I* locals){
 Scope sc{top};++depth;
 I* base=locals+m->locals,*sp=base;
 top=(base-stackVM)+m->stack+4;
 if(depth>320||top>131000)fail("Stack Java");
 auto cp=m->cl->cp.data();auto start=m->code.data();auto pc=start,at=start;
 if(m->fast){m->fast(cp,locals);return;}
 if(m->code.empty())fail(m->name+" astratto");
 for(;;)try{
  for(;;){
   at=pc;int op=*pc++;
   #ifdef PROFILE
   if(playingProfile)++m->ticks;
   #endif
   switch(op){
    case 0:break;
    case 1:*sp++=0;break;
    case 2 ... 8:*sp++=op-3;break;
    case 9:case 10:*sp++=op-9;*sp++=0;break;
    case 11 ... 13:put<float>(sp++,op-11);break;
    case 16:*sp++=(int8_t)*pc++;break;
    case 17:*sp++=(int16_t)be16(pc);pc+=2;break;
    case 18:*sp++=cp[*pc++].lo;break;
    case 19:case 20:{auto& x=cp[be16(pc)];pc+=2;*sp++=x.lo;if(op==20)*sp++=x.hi;break;}
    case 21:case 23:case 25:*sp++=locals[*pc++];break;
    case 22:case 24:{int t=*pc++;*sp++=locals[t];*sp++=locals[t+1];break;}
    case 26 ... 29:case 34 ... 37:case 42 ... 45:*sp++=locals[(op-26)&3];break;
    case 30 ... 33:case 38 ... 41:{int t=(op-30)&3;*sp++=locals[t];*sp++=locals[t+1];break;}
    case 46:case 48:case 50 ... 53:{--sp;I v=*element(sp[-1],*sp,1);sp[-1]=op==51?(int8_t)v:op==52?(uint16_t)v:op==53?(int16_t)v:v;break;}
    case 47:case 49:{auto p=element(sp[-2],sp[-1],2);sp[-2]=p[0];sp[-1]=p[1];break;}
    case 54:case 56:case 58:locals[*pc++]=*--sp;break;
    case 55:case 57:{int i=*pc++;locals[i+1]=*--sp;locals[i]=*--sp;break;}
    case 59 ... 62:case 67 ... 70:case 75 ... 78:locals[(op-59)&3]=*--sp;break;
    case 63 ... 66:case 71 ... 74:{int i=(op-63)&3;locals[i+1]=*--sp;locals[i]=*--sp;break;}
    case 79:case 81:case 83 ... 86:sp-=3;*element(sp[0],sp[1],1)=sp[2];break;
    case 80:case 82:{sp-=4;auto p=element(sp[0],sp[1],2);p[0]=sp[2];p[1]=sp[3];break;}
    case 87:--sp;break;
    case 89:sp[0]=sp[-1];++sp;break;
    OPINT(96,+);OPINT(100,-);OPINT(104,*);OPINT(126,&);OPINT(128,|);OPINT(130,^);
    OPLONG(97,+);OPLONG(101,-);OPLONG(105,*);OPLONG(127,&);OPLONG(129,|);
    OPFLOAT(98,+);OPFLOAT(102,-);OPFLOAT(106,*);OPFLOAT(110,/);
    case 107:sp-=2;put<double>(sp-2,bits<double>(sp-2)*bits<double>(sp));break;
    case 108:case 112:{--sp;I v=sp[-1],d=sp[0];if(!d)err("divisione");sp[-1]=(d==-1)?(op==108?-v:0):(op==108?v/d:v%d);break;}
    case 109:{sp-=2;L d=bits<L>(sp);if(!d)err("divisione long");put<L>(sp-2,bits<L>(sp-2)/d);break;}
    case 116:sp[-1]=-sp[-1];break;
    case 117:put<L>(sp-2,-bits<L>(sp-2));break;
    case 118:sp[-1]^=0x80000000u;break;
    case 120:--sp;sp[-1]=U(sp[-1])<<(*sp&31);break;
    case 122:--sp;sp[-1]>>=(*sp&31);break;
    case 124:--sp;sp[-1]=U(sp[-1])>>(*sp&31);break;
    case 121:--sp;put<uint64_t>(sp-2,bits<uint64_t>(sp-2)<<(*sp&63));break;
    case 123:--sp;put<L>(sp-2,bits<L>(sp-2)>>(*sp&63));break;
    case 132:locals[pc[0]]+=(int8_t)pc[1];pc+=2;break;
    case 133:sp[0]=sp[-1]>>31;++sp;break;
    case 134:put<float>(sp-1,sp[-1]);break;
    case 135:put<double>(sp-1,sp[-1]);++sp;break;
    case 136:--sp;break;
    case 139:sp[-1]=I(bits<float>(sp-1));break;
    case 141:put<double>(sp-1,bits<float>(sp-1));++sp;break;
    case 142:--sp;sp[-1]=I(bits<double>(sp-1));break;
    case 144:--sp;put<float>(sp-1,bits<double>(sp-1));break;
    case 145:sp[-1]=(int8_t)sp[-1];break;
    case 146:sp[-1]=(uint16_t)sp[-1];break;
    case 147:sp[-1]=(int16_t)sp[-1];break;
    case 148:{sp-=4;auto a=bits<L>(sp),b=bits<L>(sp+2);*sp++=(a>b)-(a<b);break;}
    case 149:case 150:{sp-=2;float a=bits<float>(sp),b=bits<float>(sp+1);*sp++=a==b?0:a<b?-1:a>b?1:op==150?1:-1;break;}
    TEST(153,==);TEST(154,!=);TEST(155,<);TEST(156,>=);TEST(157,>);TEST(158,<=);
    CMP(159,==);CMP(160,!=);CMP(161,<);CMP(162,>=);CMP(163,>);CMP(164,<=);
    CMP(165,==);CMP(166,!=);TEST(198,==);TEST(199,!=);
    case 167:pc=at+(int16_t)be16(pc);break;
    case 170:case 171:{
     pc=start+((pc-start+3)&~3);I off=be32(pc),val=*--sp,lo=be32(pc+4);
     if(op==170){if(val>=lo&&val<=I(be32(pc+8)))off=be32(pc+12+(val-lo)*4);}
     else for(int i=0;i<lo;i++)if(I(be32(pc+8+i*8))==val){off=be32(pc+12+i*8);break;}
     pc=at+off;break;
    }
    case 172:case 174:case 176:locals[0]=sp[-1];return;
    case 173:case 175:locals[0]=sp[-2];locals[1]=sp[-1];return;
    case 177:return;
    case 178 ... 181:{
     CP& v=cp[be16(pc)];pc+=2;auto f=v.field;int w=1+int(f->wide);
     if(op<180&&!v.cl->ready)v.cl->init();
     if(op&1)sp-=w;
     I* p=op<180?f->stat:obj(*--sp).a.data()+f->ofs;
     if(op&1){p[0]=sp[op==181];if(w==2)p[1]=sp[1+(op==181)];}
     else{*sp++=*p;if(w==2)*sp++=p[1];}
     break;
    }
    case 182 ... 185:{CP& v=cp[be16(pc)];pc+=op==185?4:2;sp-=v.nargs+(op!=184);dispatch(v,sp,op);sp+=v.ret;break;}
    case 187:{auto k=cp[be16(pc)].cl;pc+=2;if(!k->ready)k->init();*sp++=make(k);break;}
    case 188:case 189:{
     int t=op==188?*pc++:0;if(op==189)pc+=2;
     static Class* ar=cls("[");if(sp[-1]<0)err("dimensione");
     sp[-1]=make(ar,sp[-1],(t==7||t==11)?2:1);break;
    }
    case 190:{auto& o=obj(sp[-1]);sp[-1]=o.a.size()/o.width;break;}
    case 191:throw JavaError{sp[-1]};
    case 192:pc+=2;break;
    case 193:{auto k=cp[be16(pc)].cl;pc+=2;sp[-1]=sp[-1]&&obj(sp[-1]).cl->is(k);break;}
    case 197:{auto k=cp[be16(pc)].cl;int d=pc[2];pc+=3;sp-=d;auto r=multi(k->name,d,sp);*sp++=r;break;}
    default:fail("Opcode "+to_string(op));
   }
  }
 }catch(JavaError& e){
  int pos=at-start;bool found=false;
  for(auto h:m->handlers)if(pos>=h.start&&pos<h.end){sp=base;*sp++=e.handle;pc=start+h.pc;found=true;break;}
  if(!found){note("  %s.%s @%d",m->cl->name.c_str(),m->name.c_str(),pos);throw;}
  if(e.handle&&obj(e.handle).x().file!="missing")note("eccezione %s @%d %s",m->name.c_str(),pos,e.handle?obj(e.handle).x().file.c_str():"null");
 }
}

#ifdef FAST
void hotInstall0();
void hotInstall1();
void hotInstall2();
void hotInstall3();
void hotInstall4();
void hotInstall5();
static void installFast(){hotInstall0();hotInstall1();hotInstall2();hotInstall3();hotInstall4();hotInstall5();}
#else
static void installFast(){}
#endif
