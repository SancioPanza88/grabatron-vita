#include <atomic>
#pragma once
#define STB_VORBIS_HEADER_ONLY
#define STB_VORBIS_NO_STDIO
#include "stb_vorbis.c"
struct AudioTrack {
 Bytes data;
 stb_vorbis* stream=nullptr;
 int rate=0,channels=0,frames=0;
 void open(int resourceId,bool music){
  if(!names.count(resourceId))return;
  data=resource(names[resourceId]);
  if(data.size()<12)return;
  if(!memcmp(data.data(),"PCM!",4)){
   channels=le32(data.data()+4);rate=le32(data.data()+8);
   frames=(data.size()-12)/2/channels;
  }else if(music){
   int error=0;stream=stb_vorbis_open_memory(data.data(),data.size(),&error,nullptr);
   if(!stream)note("OGG %d errore %d",resourceId,error);
  }else{
   short* samples=nullptr;
   frames=stb_vorbis_decode_memory(data.data(),data.size(),&channels,&rate,&samples);
   if(frames>0){data.resize(12+2*channels*frames);memcpy(data.data()+12,samples,2*frames*channels);}
   else frames=0;
   free(samples);
  }
 }
};
struct Voice{
 AudioTrack sample;
 bool playing=false,loop=false;
 uint64_t phase=0;
 int pitch=65536,l=100,r=100,fade=0,fadeStep=0;
};
static Voice fx[256];
static AudioTrack tracks[16];
static int nfx=0,nmusic=0,which=-1,musicVolume=100;
static bool enabled=true,loopMusic=false;
static SDL_AudioDeviceID device;
struct Command {const string* name; I args[5];};
static Command queueSfx[2048];
static atomic<unsigned> pending{0},consumed{0},lost{0};
static atomic<int> activeTrack{-1};
static atomic<bool> activeVoice[256];
static void audioCommand(const string& s,I* a);
static unsigned mixCount=0,peaks=0;
static void SDLCALL mix(void*,Uint8* buf,int bytes){
 short* out=(short*)buf;int len=bytes/4;
 static int acc[8192];if(len>4096){memset(buf,0,bytes);return;}
 memset(acc,0,len*2*sizeof(int));mixCount++;
 auto until=pending.load(memory_order_acquire);
 auto i=consumed.load(memory_order_relaxed);
 while(i!=until){auto& command=queueSfx[i&2047];audioCommand(*command.name,command.args);++i;}
 consumed.store(i,memory_order_release);
 if(which>=0&&tracks[which].stream){
  auto st=tracks[which].stream;
  int got=stb_vorbis_get_samples_short_interleaved(st,2,out,len*2);
  if(got<len){
   if(loopMusic){stb_vorbis_seek_start(st);got+=stb_vorbis_get_samples_short_interleaved(st,2,out+got*2,(len-got)*2);}
   else which=-1;
  }
  for(int j=0;j<2*got;j++)acc[j]=out[j]*musicVolume;
 }
 for(int id=0;id<nfx;id++){
  Voice& v=fx[id];if(!v.playing||!v.sample.frames)continue;
  auto& b=v.sample;const short* p=(short*)(b.data.data()+12);
  uint64_t step=(uint64_t)v.pitch*b.rate/44100,limit=(uint64_t)b.frames<<16;
  for(int i=0;i<len;i++){
   if(v.phase>=limit){
    if(!v.loop){v.playing=false;break;}v.phase-=limit;
   }
   unsigned k=(v.phase>>16)*b.channels;v.phase+=step;
   if(v.fadeStep){
    v.fade+=v.fadeStep;
    if(v.fade>=65536){v.fade=65536;v.fadeStep=0;}
    else if(v.fade<=0){v.fade=0;v.playing=false;break;}
   }
   acc[2*i]+=p[k]*((v.l*v.fade)>>16);
   acc[2*i+1]+=p[k+b.channels-1]*((v.r*v.fade)>>16);
  }
 }
 activeTrack.store(which,memory_order_relaxed);
 for(int j=0;j<nfx;++j)activeVoice[j].store(fx[j].playing,memory_order_relaxed);
 for(int j=0;j<len*2;j++){int val=acc[j]/125;out[j]=clamp(val,-32768,32767);if(val)peaks++;}
}
void beginAudio(){
 SDL_AudioSpec want={};want.freq=44100;want.format=AUDIO_S16SYS;want.channels=2;want.samples=1024;want.callback=mix;
 if(SDL_InitSubSystem(SDL_INIT_AUDIO)==0)device=SDL_OpenAudioDevice(nullptr,0,&want,nullptr,0);
 if(!device)note("Audio SDL %s",SDL_GetError());
}
void endAudio(){
 if(device){SDL_CloseAudioDevice(device);device=0;}
 for(auto& a:tracks)if(a.stream)stb_vorbis_close(a.stream);
 note("Audio blocchi %u, campioni non nulli %u, comandi persi %u",mixCount,peaks,lost.load());
}
void sound(const string& s,I* a){
 if(s=="musicSetFiles"){
  auto& list=obj(a[0]).a;
  if(!nmusic&&device){nmusic=min<int>(list.size(),16);for(int i=0;i<nmusic;i++)tracks[i].open(list[i],true);}
  note("Musiche %d",nmusic);return;
 }
 if(s=="sfxSetFiles"){
  auto& list=obj(a[0]).a;
  if(!nfx&&device){nfx=min<int>(list.size(),256);for(int i=0;i<nfx;i++)fx[i].sample.open(list[i],false);}
  stat(SYSTEM "SoundBank","soundLoaded")=1;
  if(device)SDL_PauseAudioDevice(device,0);
  note("Effetti %d",nfx);return;
 }
 if(s=="musicGetCurrent"){*a=activeTrack.load(memory_order_relaxed);return;}
 if(s=="sfxIsPlaying"){*a=(*a>=0&&*a<nfx&&activeVoice[*a].load(memory_order_relaxed));return;}
 if(!device||s=="sfxClearSavedLoops"||s=="sfxGetDurations")return;
 // Only the audio thread touches playback state. Method names live in the constant pool.
 auto pos=pending.load(memory_order_relaxed);
 if(pos-consumed.load(memory_order_acquire)>=2048){lost++;return;}
 auto& cmd=queueSfx[pos&2047];cmd.name=&s;
 int n=s=="sfxPlayStereo"?5:s=="sfxPlay"?4:(s=="sfxSetVolumeStereo"||s=="musicPlay")?3:
       (s=="sfxStop"||s=="sfxSetRate")?2:(s=="shutdown"||s=="musicStop")?0:1;
 for(int i=0;i<n;++i)cmd.args[i]=a[i];
 pending.store(pos+1,memory_order_release);
}
static void audioCommand(const string& s,I* a){
 if(s=="enableSound"||s=="shutdown"){
  enabled=s=="enableSound"&&a[0];if(!enabled){which=-1;for(auto& v:fx)v.playing=false;}return;
 }
 if(s=="musicGetCurrent"){*a=which;return;}
 if(s=="musicStop"){which=-1;return;}
 if(s=="musicSetVolume"){musicVolume=clamp(*a,0,100);return;}
 if(s=="musicPlay"){
  if(enabled&&*a>=0&&*a<nmusic&&tracks[*a].stream){
   if(which!=a[0]){which=a[0];stb_vorbis_seek_start(tracks[which].stream);}
   loopMusic=a[1];musicVolume=clamp(a[2],0,100);
  }
  return;
 }
 if(s=="sfxClearSavedLoops"||s=="sfxGetDurations")return;
 if(*a<0||*a>=nfx){if(s=="sfxIsPlaying")*a=0;return;}
 auto& v=fx[*a];
 if(s=="sfxIsPlaying"){*a=v.playing;return;}
 if(s=="sfxStop"){
  if(a[1]<=0)v.playing=false;
  else v.fadeStep=-max(1,int((65536LL*65536)/(44100LL*a[1])));
 }else if(s=="sfxSetRate")v.pitch=clamp(a[1],16384,262144);
 else if(s=="sfxSetVolumeStereo"){v.l=clamp(a[1],0,100);v.r=clamp(a[2],0,100);}
 else if(enabled&&(s=="sfxPlay"||s=="sfxPlayStereo")){
  bool stereo=s=="sfxPlayStereo";int duration=a[3+stereo];
  v.playing=v.sample.frames>0;v.loop=a[1];v.phase=0;v.pitch=65536;
  v.l=clamp(a[2],0,100);v.r=stereo?clamp(a[3],0,100):v.l;
  v.fadeStep=duration>0?max(1,int((65536LL*65536)/(44100LL*duration))):0;
  v.fade=duration>0?0:65536;
 }
}
