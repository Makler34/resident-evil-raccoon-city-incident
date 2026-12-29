#pragma once
// Playback of the intact BGM/voice-bank pairs in the supplied room archives.
// Data only. No guest code, console, OS MIDI synth or external audio files.
namespace room_audio {
inline int le(Bytes s,size_t p){
 if(p+2>s.size())throw runtime_error("Short bank record");
 return s[p]+(s[p+1]<<8);
}
struct Sample{
 vector<short> pcm;
 int loop=-1;
 void read(Bytes s){
  constexpr int filter[5][2]={{0,0},{60,0},{115,-52},{98,-55},{122,-60}};
  int h1=0,h2=0,repeat=0;
  if(s.size()%16)throw runtime_error("ADPCM alignment");
  for(size_t p=0;p<s.size();p+=16){
   int pred=s[p]>>4,shift=s[p]&15,flags=s[p+1];
   if(pred>4||shift>12)throw runtime_error("Invalid ADPCM header");
   if(flags&4)repeat=int(pcm.size());
   for(int n=0;n<28;n++){
    int nib=(s[p+2+n/2]>>((n&1)*4))&15;
    int x=((nib<8?nib:nib-16)*4096)>>shift;
    x+=(h1*filter[pred][0]+h2*filter[pred][1]+32)>>6;
    h2=h1;h1=clamp(x,-32768,32767);pcm.push_back(short(h1));
   }
   if(flags&1){if(flags&2)loop=repeat;break;}
  }
  if(pcm.empty())throw runtime_error("Empty sound");
 }
};
struct File {
 Bytes stream[2],head;
 vector<Sample> samples;
 void load(Bytes b,Bytes v,bool sub){
  for(int n=0;n<=int(sub);n++){
   auto size=word(b,0);
   if(size<12||size>b.size()||!le(b,8))throw runtime_error("Sequence header");
   stream[n]=b.first(size);b=b.subspan(size);
  }
  head=b;
  if(b.size()<32||word(b,0)!=v.size()||word(b,4)!=b.size())throw runtime_error("Bank pair");
  int count=unbounded(le(b,22),1,256);
  samples.resize(count);
  for(int n=0;n<count;n++){
   int at=word(b,8)+n*2,begin=le(b,at)*8,end=le(b,at+2)*8;
   if(begin>=end||size_t(end)>v.size())throw runtime_error("Sample interval");
   samples[n].read(v.subspan(begin,end-begin));
  }
 }
};
struct Library{
 map<int,File> files;
 vector<Byte> bytes;
 Library(){
  bytes=readAll(dataDir/"ambience.pack");Read r{bytes};
  if(r.get<U>()!=0x314d4742)throw runtime_error("Room audio format");
  int count=unbounded(r.i(),1,128);
  while(count--){
   int id=r.i();auto seq=r.chunk();auto wave=r.chunk();files[id].load(seq,wave,id>=64);
  }
  if(!r.s.empty())throw runtime_error("Room audio tail");
 }
};
struct Channel {int program=0,pan=64,level=127,bend=8192;};
struct Voice{
 const Sample*sample=nullptr;
 int note,channel;Bytes attr;
 double position=0,rate=1;
 float l=0,r=0,amplitude=0,volume=0;
 int envelope=0,wait=0;
 void pitch(int bend){
  float offset=(bend-8192)*(bend<8192?attr[12]:attr[13])/8192.f;
  rate=clamp<double>(exp2((note-attr[4]+attr[5]/128.f+offset)/12),.001,4.);
 }
 void release(){if(envelope!=3){envelope=3;wait=0;}}
 void tick(){
  if(wait>0){--wait;return;}
  int a=le(attr,16),b=le(attr,18);
  bool rising=false,exponential=false;
  int speed=0;
  switch(envelope){
   case 0:speed=(a>>8)&127;rising=true;exponential=a&0x8000;break;
   case 1:speed=((a>>4)&15)*4;exponential=true;break;
   case 2:speed=(b>>6)&127;rising=!(b&0x4000);exponential=b&0x8000;break;
   case 3:speed=(b&31)*4;exponential=b&32;break;
  }
  int scale=speed>>2,period=1<<max(0,scale-11);
  float step=float((rising?7-(speed&3):-8+(speed&3))*(1<<max(0,11-scale)))/32768;
  if(exponential){
   if(rising&&amplitude>.75f)period*=4;
   if(!rising)step=min(-1.f/32768,step*amplitude);
  }
  wait=period-1;amplitude=clamp01(amplitude+step);
  if(envelope==0&&amplitude>=1)envelope=1;
  else if(envelope==1&&amplitude<=(1+(a&15))*.0625f)envelope=2;
  else if(envelope==3&&amplitude==0)sample=nullptr;
 }
 void add(float&left,float&right){
  if(!sample)return;
  auto&v=sample->pcm;
  while(position>=v.size()){
   if(sample->loop<0){sample=nullptr;return;}
   position-=v.size()-sample->loop;
  }
  size_t at=size_t(position);
  float k=float(position-at);
  float value=v[at]*(1-k)+v[min(at+1,v.size()-1)]*k;
  position+=rate;tick();
  left+=value*amplitude*l;right+=value*amplitude*r;
 }
};
struct Deck {
 const File*file=nullptr;
 Bytes stream;
 int id=-1,run=0,nrpn=0,repeats=0,division=0;
 size_t cursor=12,mark=12;
 double delay=0,unit=0;
 float gain=0;
 bool playing=false;
 array<Channel,16> channels{};
 map<int,pair<int,int>> automation;
 array<Voice,20> voices{};
 int u8(){
  if(cursor>=stream.size())throw runtime_error("Sequence boundary");
  return stream[cursor++];
 }
 unsigned delta(){
  unsigned x=0;
  for(int n=0;n<4;n++){int d=u8();x=(x<<7)|(d&127);if(d<128)return x;}
  throw runtime_error("Sequence delta");
 }
 void start(const File&f,int fileId,int channel){
  *this=Deck{};id=fileId;file=&f;stream=f.stream[channel];playing=true;
  division=le(stream,8);unit=word(stream,4)*.0441/division;
 }
 void stop(){
  playing=false;for(auto&v:voices)if(v.sample)v.release();
 }
 void event(){
  int cmd=u8();
  if(cmd>=128)run=cmd;
  else{--cursor;cmd=run;}
  int c=cmd&15;auto&ch=channels[c];
  bool loop=false,beginLoop=false;
  switch(cmd>>4){
   case 8:case 9:{
    int note=u8(),vel=u8();
    if((cmd>>4)==8||!vel){
     for(auto&v:voices)if(v.sample&&v.channel==c&&v.note==note)v.release();
     break;
    }
    auto h=file->head;
    if(ch.program>=le(h,18))throw runtime_error("Program number");
    size_t p=32+16*ch.program;
    if(p+16>h.size())throw runtime_error("Program record");
    size_t first=32+16*le(h,18)+ch.program*word(h,12)*32;
    for(int i=0;i<h[p];i++){
     size_t at=first+i*32;
     if(at+32>h.size())throw runtime_error("Tone number");
     auto a=h.subspan(at,32);
     if(note<a[6]||note>a[7])continue;
     int idx=le(a,22)-1;
     if(idx<0||idx>=int(file->samples.size()))throw runtime_error("Invalid tone sample");
     auto it=find_if(voices.begin(),voices.end(),[](auto&v){return !v.sample;});
     if(it==voices.end())it=min_element(voices.begin(),voices.end(),[](auto&v,auto&w){return v.amplitude*v.volume<w.amplitude*w.volume;});
     Voice&v=*it;v=Voice{};v.sample=&file->samples[idx];v.attr=a;v.note=note;v.channel=c;
     v.pitch(ch.bend);
     int vol=h[p+1],place=h[p+4];
     if(auto it=automation.find(ch.program);it!=automation.end()){
      auto [gain,pos]=it->second;
      if(gain<128)vol=gain;if(pos<128)place=pos;
     }
     int level=h[24]*(h[24]*vol/127)/127*vel/127*ch.level/127*a[2]/127;
     int pan=clamp(place+h[25]+ch.pan+a[3]-3*64,0,127);
     float left=level*min(1.f,pan/63.f)/127.f,right=level*min(1.f,(127-pan)/63.f)/127.f;
     v.volume=level/127.f;v.l=left*left;v.r=right*right;
    }
    break;
   }
   case 11:{
    int type=u8(),value=u8();
    if(type==99){nrpn=value;if(value==30)loop=true;}
    if(type==6&&nrpn==20){beginLoop=true;repeats=value;}
    if(type==7){
     if(ch.level)for(auto&v:voices)if(v.sample&&v.channel==c){
      float g=float(value)/ch.level;v.l*=g;v.r*=g;
     }
     ch.level=value;
    }
    if(type==10)ch.pan=value;
    break;
   }
   case 12:ch.program=u8();break;
   case 14:{
    int low=u8();ch.bend=low+128*u8();
    for(auto&v:voices)if(v.sample&&v.channel==c)v.pitch(ch.bend);break;
   }
   case 15:{
    int code=u8();
    if(code==81){int tempo=u8();tempo=tempo*256+u8();tempo=tempo*256+u8();unit=tempo*.0441/division;}
    else if(code==47){stop();return;}
    else throw runtime_error("Unknown sequence control");
    break;
   }
   default:throw runtime_error("Sequence command");
  }
  delay+=delta()*unit;
  if(beginLoop)mark=cursor;
  if(loop&&(repeats==127||--repeats>0))cursor=mark;
 }
 void add(float&l,float&r){
  if(playing){
   int bound=0;
   while(playing&&delay<=0){if(++bound>4096)throw runtime_error("Unbounded audio event list");event();}
   delay--;
  }
  for(auto&v:voices)if(v.sample)v.add(l,r);
 }
};
struct Layer {
 Deck current,tail;
 int selected=-1;
 void choose(Library&lib,int id,int part){
  if(id==selected)return;
  if(current.id>=0){tail=move(current);current=Deck{};}
  selected=id;
  if(id>=0)current.start(lib.files.at(id),id,part);
 }
 void mix(float&l,float&r){
  auto add=[&](Deck&d,float amount){
   float a=0,b=0;d.add(a,b);
   d.gain=clamp01(d.gain+amount);l+=a*d.gain;r+=b*d.gain;
  };
  if(current.id>=0)add(current,1.f/441);
  if(tail.id>=0&&tail.gain>0)add(tail,-1.f/44100);
 }
};
struct Player {
 Library library;
 Layer layers[3];
 bool firstWarehouse=false,preRoll=false;
 int gate=441;
 map<pair<int,int>,vector<array<int,4>>> levels;
 Player(){
  ifstream f(dataDir/"automix.tsv");int room,cut,slot,p,vol,pan;
  while(f>>room>>cut>>slot>>p>>vol>>pan){
   if(slot<0||slot>=3)throw runtime_error("Audio layer");
   levels[{room,cut}].push_back({slot,p,vol,pan});
  }
  if(levels.empty())throw runtime_error("Missing room audio controls");
 }
 void reset(){for(auto&v:layers)v={};gate=441;preRoll=false;}
 void update(Game&g){
  int room=g.h().room,t=g.sceneTick;
  preRoll=g.story==Story::Open&&t<4138;
  int main=-1,sub=-1,other=-1;
  bool brad=g.w.flags[3][0],met=g.w.flags[3][139];
  if(room!=0x101)firstWarehouse=false;
  if(room==0x10d){
   if(g.story!=Story::Open||t>=4008)main=46;
   if(g.story==Story::Alley){if(t>=5596)other=18;else if(t<5580)sub=18;}
   else if(g.story!=Story::Open||t>=4434)sub=18;
  }else if(room==0x101){
   if(g.story==Story::Dario){firstWarehouse=true;if(t>=7956)sub=1;}
   else if(!firstWarehouse)main=30;
  }else if(isSaveRoom(room)){
   // The separate PCM player owns these rooms, including after reload.
   main=sub=other=-1;
  }
  else if(room==0x107){
   if(g.story==Story::BarAttack){if(t>=40920)main=4;}
   else if(g.story==Story::BarTalk){if(t<42022)main=4;if(t>=42236)sub=2;}
   else if(g.barTick)main=4;else other=2;
  }else if(room==0x110){
   if(g.story!=Story::Meet&&g.w.nemesis!=4){
    if(g.story==Story::Choice||g.page==Screen::Choice)other=0;else sub=0;
   }
  }else if(room>=0x102&&room<=0x10a){
   if(!brad||room==0x102)main=30;
   else{main=31;sub=room<0x109?20:met?0:21;}
  }
  // Fade when the actual destination bank changes. Never restart on a cut.
  if(g.fade>13&&g.pending){
   int next=g.pending->dst;
   if(room==0x10d||room==0x107||room==0x100||room==0x10c||room==0x110||
      next==0x100||next==0x10c||next==0x107||next==Hall)main=sub=other=-1;
   else if(next==0x110||(room==0x108&&next==0x109)||(room==0x109&&next==0x108))sub=other=-1;
  }
  layers[0].choose(library,main,0);layers[1].choose(library,sub<0?-1:64+sub,0);
  layers[2].choose(library,other<0?-1:64+other,1);
  int cut=g.h().cut;
  if(g.scene()){
   auto&shots=dataSet.shots.at(g.sequence);
   auto next=shots.upper_bound(t);if(next!=shots.begin())cut=prev(next)->second.cut;
  }
  for(int camera:{-1,cut}){
   auto line=levels.find({room,camera});
   if(line==levels.end())continue;
   for(auto [slot,p,vol,pan]:line->second)layers[slot].current.automation[p]={vol,pan};
  }
 }
 void mix(int&l,int&r){
  float a=0,b=0;for(auto&layer:layers)layer.mix(a,b);
  // The opening sequence advances while the first shot is still muted.
  gate=preRoll?0:min(441,gate+1);
  l+=int(a*(.86f/441)*gate);r+=int(b*(.86f/441)*gate);
 }
};
}
