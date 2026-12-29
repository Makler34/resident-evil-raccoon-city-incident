#include "game.h"
#include "room_audio.h"
#pragma once
// Audition and runtime share this exact mixer. Static resource storage remains
// valid for the life of the module. All positions are in stereo frames.
struct Mixer{
 room_audio::Player ambience;
 using PCM=span<const short>;
 array<PCM,42> bank{};
 array<vector<short>,OpenMenu+1> cues;
 struct Voice{PCM clip;size_t frame=0;int volume=100;};
 array<Voice,24> voices{};
 // R103 P12 and P17 use the room's second bank, independently of car effects.
 // Preserve simultaneous sounds and the original source for each initial pan.
 struct StreetSound{Voice v;int started=-1,left=127,right=127;};
 array<vector<short>,3> streetBank;
 array<StreetSound,3> streetVoices{};
 void streetCue(Game&g,int when,int id,Pt source){
  if(when<0||when!=g.frame)return;
  auto&c=streetVoices.at(id-3);
  if(c.started==when)return;
  c={};c.started=when;c.v={streetBank.at(id-3),0};
  const auto&cam=g.room().pics.at(g.h().cut);
  float x=source.x-cam.eye.x,z=source.z-cam.eye.z;
  int distance=int(sqrtf(x*x+z*z+cam.eye.y*cam.eye.y));
  int angle=(locomotion::angle(atan2f(-z,x))-
             locomotion::angle(atan2f(-cam.forward.z,cam.forward.x)))&4095;
  int d=angle&2047,pan=Game::dogLRVT[min(d,2048-d)>>3];
  if(angle<2048)c.left=pan;else c.right=pan;
  int fall=Game::dogPANVT[min(distance/250,127)];
  for(int*v:{&c.left,&c.right})if(*v>fall)*v-=fall;
  c.v.volume=max(0,60000-distance)/600;
 }

 // Each live dog owns its tails. Simultaneous steps, impacts and the
 // player's voice must not replace each other in the campaign ring.
 array<vector<short>,12> dogBank;
 array<vector<short>,2> dogAlt;
 struct DogVoice{int actor,room;Voice sound;int left,right,voice,priority;};
 vector<DogVoice> dogVoices;
 bool dogPaused=false;
 map<U,vector<short>> fx;
 map<pair<int,int>,vector<U>> schedule;
 void loadEvents(){
  auto bytes=readAll(dataDir/"cuefx.pack");Read r{bytes};
  if(r.get<U>()!=0x31584653)throw runtime_error("Scene audio header");
  for(U i=r.get<U>();i;--i){
   auto key=r.get<U>(),n=r.get<U>();
   if(!n||n>4410000||n*4>r.s.size()||fx.contains(key))throw runtime_error("Scene audio length");
   auto&clip=fx[key];clip.resize(2*n);
   memcpy(clip.data(),r.s.data(),n*4);r.s=r.s.subspan(n*4);
  }
  if(!r.s.empty())throw runtime_error("Scene audio tail");
  ifstream f(dataDir/"cue-times.tsv");int room,t,bank,id;
  while(f>>room>>t>>bank>>id){
   U key=(U(room)<<16)|(U(bank)<<8)|U(id);
   if(!fx.contains(key))throw runtime_error("Missing scene sound");
   schedule[{room,t}].push_back(key);
  }
  if(schedule.empty()||!f.eof())throw runtime_error("Scene audio timing");
 }
 void fireEvents(int room,int tick){
  auto p=schedule.find({room,tick});
  if(p!=schedule.end())for(auto id:p->second)voices[next++%voices.size()]={fx.at(id),0};
 }
 map<pair<int,int>,int> doorType;
 map<int,array<vector<short>,2>> doors;
 size_t next=0,pos[6]={};
 int gain[6]={},music=-1,last=-1,rest=0;
 int foot[6]={};
 static constexpr int tracks[]={0,1,26,27,28,29};
 static constexpr int volumes[]={38,72,72,24,64,61};
 vector<Byte> resource;
 array<vector<short>,64> voicesXA;
 Voice dialogue{};
 int duck=0,fireTicks=0;
 static vector<short> wav(fs::path p){
  if(!fs::exists(p))return {};
  auto bytes=readAll(p);if(bytes.size()<44||word(bytes,0)!=0x46464952||word(bytes,8)!=0x45564157)throw runtime_error("RIFF");
  bool pcm=false;
  for(size_t i=12;i+8<=bytes.size();){
   U key=word(bytes,i),len=word(bytes,i+4);i+=8;
   if(i+len>bytes.size())throw runtime_error("WAV length");
   if(key==0x20746d66&&len>=16)pcm=word(bytes,i)==0x20001&&word(bytes,i+4)==44100&&word(bytes,i+12)==0x100004;
   if(key==0x61746164&&pcm&&!(len&3)){
    vector<short> v(len/2);memcpy(v.data(),bytes.data()+i,len);return v;
   }
   i+=len+(len&1);
  }
  throw runtime_error("Expected stereo 16-bit 44100 WAV");
 }
 Mixer(){
  loadEvents();
  for(int id=3;id<=5;id++){
   auto&clip=streetBank[id-3];clip=wav(dataDir/"fx"/("street-"+to_string(id)+".wav"));
   if(clip.empty())throw runtime_error("Missing R103 P12/P17 sound");
  }
  resource=readAll(dataDir/"audio.bank");Read r{resource};
  if(r.get<U>()!=0x32414352)throw runtime_error("audio header");
  for(int n=0;n<int(bank.size());n++){
   auto frames=r.get<U>();
   bool bg=n<2||(n>=26&&n<30);
   if(frames<(bg?44100u:2000u)||frames>(bg?8820000u:44100u)||r.s.size()<frames*4)throw runtime_error("audio clip");
   bank[n]=PCM(reinterpret_cast<const short*>(r.s.data()),frames*2);
   r.s=r.s.subspan(frames*4);
  }
  if(!r.s.empty())throw runtime_error("audio tail");
  for(auto c:dataSet.events){
   auto path=dataDir/"voice"/((c.id<10?"0":"")+to_string(c.id)+".wav");
   voicesXA.at(c.id)=wav(path);
  }
  static const char* names[]={"","step","turn","shatter","knock","find","unlock","snap","shot","hurt","notify","save","shot4","locked","empty","box","hurt1","hurt2","death","cancel","reload","snap4","pump","box-close","choice","barrel","fire-103","fire-109","click","error","open-menu"};
  ifstream types(dataDir/"doorfx.tsv");int src,pc,id;
  while(types>>src>>pc>>id){
   doorType[{src,pc}]=id;if(doors.contains(id))continue;
   string suffix=hexId(id,2)+".wav";
   doors[id][0]=wav(dataDir/"fx"/("door-"+suffix));
   doors[id][1]=wav(dataDir/"fx"/("door-end-"+suffix));
  }
  for(int s=2;s<=OpenMenu;s++)cues[s]=wav(dataDir/"fx"/(string(names[s])+".wav"));
  for(int s=0;s<int(dogBank.size());++s)dogBank[s]=wav(dataDir/"fx"/("cerberus-"+to_string(s)+".wav"));
  dogAlt[0]=wav(dataDir/"fx"/"cerberus-alt-3.wav");
  dogAlt[1]=wav(dataDir/"fx"/"cerberus-alt-11.wav");
 }
 void stop(){
  ambience.reset();
  music=last=-1;fill(begin(gain),end(gain),0);rest=0;
  voices={};dialogue={};dogVoices.clear();streetVoices={};duck=0;
 }
 void trigger(Game&g){
  if(g.mute){stop();return;}
  if(g.skipVoice&&dialogue.frame*2<dialogue.clip.size())duck=441;
  if(g.speech>=0){dialogue={voicesXA.at(g.speech),0};duck=0;}
  int room=g.h().room;
  if(room!=0x103||g.event=="load")streetVoices={};
  else if(!g.beforePractice&&!g.travel.browser&&!g.scene()){
   // +1662 reads the initial slot position before +1674 moves it.
   streetCue(g,g.car.ambushFrame,3,{17064,22913});
   streetCue(g,g.car.exitFrame,5,{21487,-17711});
   streetCue(g,g.car.heardFrame,4,{21487,-17711});
  }
  dogPaused=g.practice.browser||g.travel.browser||(g.page!=Screen::Play&&g.page!=Screen::GameOver);
  erase_if(dogVoices,[&](const DogVoice&v){
   return v.room!=room||!g.cast.contains(v.actor)||2*v.sound.frame>=v.sound.clip.size()
          ||g.event=="test-restore"||g.event=="travel-restore"||g.event=="load";
  });
  for(auto&s:g.dogSounds)if(s.wave>=0){
   auto occupant=[&](int lane){return find_if(dogVoices.begin(),dogVoices.end(),[&](const DogVoice&v){return v.voice==lane;});};
   for(int n=0;n<8;++n)if((s.mask&(1<<n))&&occupant(s.voice+n)==dogVoices.end()){s.voice+=n;break;}
   auto old=occupant(s.voice);
   if(old!=dogVoices.end()){
    if(old->priority>s.priority||old->priority==s.priority&&s.lock)continue;
    dogVoices.erase(old);
   }
   bool alt=s.bank>=0x115&&(s.wave==3||s.wave==11);
   auto&clip=alt?dogAlt[s.wave==11]:dogBank.at(s.wave);
   dogVoices.push_back({s.actor,room,{clip,0,s.gain},s.left,s.right,s.voice,s.priority});
   s.accepted=true;
  }
  if(g.scene())fireEvents(room,g.sceneTick);
  if(g.page==Screen::Play&&!g.fade&&!g.scene()){
   if(g.rattleAge==0)fireEvents(room,-1);
   if(g.carAge==0)fireEvents(room,-2);
   if(g.barricadeAge>=0&&g.barricadeAge<5)fireEvents(room,g.barricadeAge==4?-5:-3-(g.barricadeAge&1));
  }
  bool alley=g.doorSource==0x10d;
  bool end=alley?g.fade==81:g.closing;
  if((g.pending&&g.fade==(alley?121:106))||end){
   auto t=doorType.find({g.doorSource,g.doorPc});
   if(t!=doorType.end()){
    auto&cue=doors.at(t->second)[end?1:0];
    if(!cue.empty())voices[next++%voices.size()]={cue,0};
   }
  }
  int id=0;
  ambience.update(g);
  // Save rooms use the campaign's persisted choice between the two
  // supplied complete recordings. No extra random draw in the mixer.
  music=themeSession(g.h().room,g.w.theme);
  if(g.auxSound>Step&&g.auxSound<=OpenMenu&&!cues[g.auxSound].empty())
   voices[next++%voices.size()]={cues[g.auxSound],0};
  if(fireTicks>0)--fireTicks;
  if(!fireTicks&&!g.fade&&!g.scene()&&g.page==Screen::Play&&(room==0x103||room==0x109)){
   Pt origin=room==0x103?Pt{20639,-15566}:Pt{5536,-6573};
   float gain=clamp01(1-dist(origin,g.h().p)/10000);
   if(gain>.12f){
    voices[next++%voices.size()]={cues[room==0x103?Fire103:Fire109],0,int(gain*42)};
    fireTicks=130+g.frame%63;
   }
  }
  if(g.sound==Step){
   // A run into a new clip can mark the same foot twice within 2-3 ticks.
   if(rest)return;
   auto&d=g.driver;
   bool stairs=d.clip>=14,run=d.mode==2||d.mode==15;
   int side=foot[id]++&1;
   last=id<3?2+8*id+4*int(stairs)+2*int(run)+side:30+4*(id-3)+2*int(run)+side;
   voices[next++%voices.size()]={bank[last],0};
   rest=6615;
  }else if(g.sound>Step&&g.sound<=OpenMenu){
   if(!cues[g.sound].empty())voices[next++%voices.size()]={cues[g.sound],0};
  }
 }
 void render(short*dst,int frames){
  // Crossfade over 300 ms. A change of fixed camera never restarts the music.
  constexpr int ramp=13230;
  rest=max(0,rest-frames);
  for(int i=0;i<frames;i++){
   int l=0,r=0;
   for(int n=0;n<6;n++){
    gain[n]=clamp(gain[n]+(music==n?1:-1),0,ramp);
    if(!gain[n])continue;
    int scale=gain[n]*volumes[n]/ramp;
    auto b=bank[tracks[n]].data()+2*pos[n];
    l+=b[0]*scale/100;r+=b[1]*scale/100;
    if(++pos[n]==bank[tracks[n]].size()/2)pos[n]=0;
   }
   ambience.mix(l,r);
   if(!dogPaused)for(auto&slot:dogVoices){
    auto&v=slot.sound;if(v.frame*2>=v.clip.size())continue;
    auto b=v.clip.data()+2*v.frame++;
    l+=b[0]*v.volume*slot.left/12700;r+=b[1]*v.volume*slot.right/12700;
   }
   for(auto&c:streetVoices)if(c.v.frame*2<c.v.clip.size()){
    const auto*b=c.v.clip.data()+2*c.v.frame++;
    l+=b[0]*c.v.volume*c.left/12700;r+=b[1]*c.v.volume*c.right/12700;
   }
   for(auto&v:voices)if(v.frame*2<v.clip.size()){
    auto b=v.clip.data()+2*v.frame++;
    l+=b[0]*v.volume/100;r+=b[1]*v.volume/100;
   }
   if(dialogue.frame*2<dialogue.clip.size()){
    auto sample=dialogue.clip.data()+dialogue.frame++*2;
    int gainXA=duck?duck:441;
    l=l*3/4+sample[0]*gainXA/441;r=r*3/4+sample[1]*gainXA/441;
    if(duck&&!--duck)dialogue={};
   }
   auto limit=[](int x){
    int d=abs(x)-27000;
    return short(d<=0?x:(x<0?-1:1)*(27000+int(5760LL*d/(5760+d))));
   };
   *dst++=limit(l);*dst++=limit(r);
  }
 }
};

struct Effects{
 static constexpr int length=735,count=6;
 Mixer mix;
 HWAVEOUT device=nullptr;
 array<WAVEHDR,count> queue{};
 array<array<short,length*2>,count> pcm{};
 int head=0;
 bool playing=false,suspended=false;
 ULONGLONG retry=0;
 bool open(){
  if(device)return true;
  if(GetTickCount64()<retry)return false;
  retry=GetTickCount64()+3000;
  WAVEFORMATEX fmt{WAVE_FORMAT_PCM,2,44100,176400,4,16,0};
  if(waveOutOpen(&device,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR){device=nullptr;return false;}
  for(int i=0;i<count;i++){
   auto&b=queue[i];b={};
   b.lpData=(LPSTR)pcm[i].data();b.dwBufferLength=sizeof(pcm[i]);
   if(waveOutPrepareHeader(device,&b,sizeof b)!=MMSYSERR_NOERROR){close();return false;}
  }
  return true;
 }
 void pause(){
  if(device&&playing&&!suspended)suspended=waveOutPause(device)==MMSYSERR_NOERROR;
 }
 void close(){
  if(!device)return;
  waveOutReset(device);playing=suspended=false;head=0;mix.stop();
  for(auto&b:queue)if(b.dwFlags&WHDR_PREPARED)waveOutUnprepareHeader(device,&b,sizeof b);
  waveOutClose(device);device=nullptr;
 }
 void pump(){
  for(int n=0;n<count;n++){
   auto&b=queue[head];
   if(b.dwFlags&WHDR_INQUEUE)break;
   mix.render(pcm[head].data(),length);
   if(waveOutWrite(device,&b,sizeof b)!=MMSYSERR_NOERROR){close();return;}
   playing=true;head=(head+1)%count;
  }
 }
 void update(Game&game,bool active){
  if(!active||game.mute){pause();return;}
  if(!open())return;
  if(suspended){waveOutRestart(device);suspended=false;}
  mix.trigger(game);pump();
 }
 ~Effects(){close();}
};
struct Audition{
 Mixer mix;ofstream wave;uint32_t audioSize=0;
 Audition(fs::path p):wave(p,ios::binary){
  static const U hdr[]={0x46464952,0,0x45564157,0x20746d66,16,0x20001,44100,176400,0x100004,0x61746164,0};
  wave.write((const char*)hdr,sizeof(hdr));
 }
 void add(Game&g){
  mix.trigger(g);array<short,2940> samples{};mix.render(samples.data(),1470);
  wave.write((const char*)samples.data(),sizeof(samples));audioSize+=sizeof(samples);
 }
 ~Audition(){U riff=audioSize+36;wave.seekp(4);wave.write((char*)&riff,4);wave.seekp(40);wave.write((char*)&audioSize,4);}
};
