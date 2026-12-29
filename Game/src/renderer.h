#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <objidl.h>
#include <algorithm>
using std::min;
using std::max;
#include <gdiplus.h>
#include <Xinput.h>
#include <mmsystem.h>
#include <shlobj.h>
#include <cmath>
#include <emmintrin.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <array>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <span>
#include <stdexcept>
#include <memory>
#include <utility>
#include <numbers>

#include "../launcher/video.h"
using namespace std;
namespace fs=std::filesystem;
using U=uint32_t;
using Byte=unsigned char;
using Bytes=span<const Byte>;
constexpr float pi=std::numbers::pi_v<float>,tau=2*pi;
constexpr int W=960,H=720,SW=960,S=3;
#include <sstream>
#include <iomanip>
#include <map>
#include <random>
#include <bit>
#include <chrono>
#include <functional>
#include <optional>
#include <set>
#include <iostream>
#include <shellapi.h>
#include <wincodec.h>
#include <wrl/client.h>
#include "native_mechanics.h"
using Microsoft::WRL::ComPtr;
fs::path install,dataDir,saveDir,outputDir;
vector<Byte> readAll(fs::path p) {
 ifstream f(p,ios::binary|ios::ate);
 auto n=f.tellg();
 if(n<0||n>0x40000000)throw runtime_error("Invalid resource: "+p.filename().string());
 vector<Byte> b(static_cast<size_t>(n));f.seekg(0);
 if(!f.read((char*)b.data(),n))throw runtime_error("Resource read failed");
 return b;
}
string hexId(int n,int width=3){ostringstream o;o<<uppercase<<hex<<setw(width)<<setfill('0')<<n;return o.str();}
constexpr int Hall=0x200;
string donor(int id){return id==Hall?"RE2":"RE3";}
int unbounded(int v,int lo,int hi){if(v<lo||v>hi)throw runtime_error("Resource bounds");return v;}

float clamp01(float x){return clamp(x,0.f,1.f);}
float wrap(float t){return remainderf(t,tau);}
struct V{
 float x=0,y=0,z=0;
 V operator+(V v)const{return{x+v.x,y+v.y,z+v.z};}
 V operator-(V v)const{return{x-v.x,y-v.y,z-v.z};}
 V operator*(float f)const{return{x*f,y*f,z*f};}
};
float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
V unit(V a){return a*(1/sqrtf(max(0.000001f,dot(a,a))));}
struct Mat {
 V a,b,c;
 V operator*(V v)const{return a*v.x+b*v.y+c*v.z;}
 Mat operator*(Mat m)const{return {*this*m.a,*this*m.b,*this*m.c};}
};
Mat rx(float a){float s=sinf(a),c=cosf(a);return {{1,0,0},{0,c,s},{0,-s,c}};}
Mat ry(float a){float s=sinf(a),c=cosf(a);return {{c,0,-s},{0,1,0},{s,0,c}};}
Mat rz(float a){float s=sinf(a),c=cosf(a);return {{c,s,0},{-s,c,0},{0,0,1}};}
U channel(float a){return (U)clamp(a,0.f,255.f);}
U rgb(float r,float g,float b){return 0xff000000|(channel(r)<<16)|(channel(g)<<8)|channel(b);}
U color15(int x){return rgb((x&31)*8.22f,((x>>5)&31)*8.22f,((x>>10)&31)*8.22f);}
U tint(U a,float r,float g,float b){return rgb(((a>>16)&255)*r,((a>>8)&255)*g,(a&255)*b);}
U mix(U a,U b,int w){
 w=clamp(w,0,256);
 return 0xff000000|(((((a&0xff00ff)*(256-w)+(b&0xff00ff)*w)>>8)&0xff00ff))|((((a&0xff00)*(256-w)+(b&0xff00)*w)>>8)&0xff00);
}
struct Read {
 Bytes s;
 template<class T>T get(){if(s.size()<sizeof(T))throw runtime_error("truncated");T t;memcpy(&t,s.data(),sizeof t);s=s.subspan(sizeof t);return t;}
 int i(){return get<int>();}
 int u(){return get<uint16_t>();}
 float h(){return get<int16_t>();}
 int b(){return get<Byte>();}
 V pos(){return {h(),h(),h()};}
 V point(){return {float(i()),float(i()),float(i())};}
 Bytes chunk(){unsigned n=get<U>();if(s.size()<n)throw runtime_error("resource");auto a=s.first(n);s=s.subspan(n);return a;}
};
Bytes offset(Bytes data,size_t n){if(n>data.size())throw runtime_error("Offset exceeds data size");return data.subspan(n);}
U word(Bytes data,size_t n){if(n>data.size())throw runtime_error("Word offset");Read r{data.subspan(n)};return r.get<U>();}
#include "room_order.h"
struct Pic {
 V eye,right,down,forward;float focus;
 vector<U> image;
 vector<float> depth;
 V project(V a) const {
  V v=a-eye;float d=dot(v,forward);float s=focus*S/max(1.f,d);
  return {SW*.5f+dot(v,right)*s,H*.5f+dot(v,down)*s,d};
 }
 Bytes raw,mask,rdt; int physical=0,cut=0,off=0;
 void load(Read &r,Bytes room,int roomId,int id){
  physical=roomId;cut=id;rdt=room;
  Read desc{offset(room,word(room,36)+32*id)};desc.u();focus=desc.u()>>7;
  eye=desc.point();forward=unit(desc.point()-eye);right=unit({forward.z,0,-forward.x});down=cross(forward,right);
  off=desc.i();raw=r.chunk();mask=r.chunk();
  if(raw.size()!=320*240*4)throw runtime_error("Expected 320x240 BGRA frame");
 }
 void release(){vector<U>().swap(image);vector<float>().swap(depth);}
 struct MaskLayout{size_t start;int stride,rows;};
 MaskLayout maskLayout()const{
  // TIM row widths are measured in 16-bit words. 8-bit pages can be cropped.
  size_t start=size_t(word(mask,8))+20;
  if(start>mask.size()||word(mask,4)!=9)throw runtime_error("Background mask header");
  U size=word(mask,start-4);
  int stride=2*int(size&65535),rows=int(size>>16);
  if(!stride||!rows||size_t(stride)*rows>mask.size()-start)throw runtime_error("Background mask size");
  return {start,stride,rows};
 }
 void decode(){
  if(!image.empty())return;
  auto bg=raw,tex=mask,room=rdt;
  depth.assign(320*240,999999.f);
  image.resize(SW*H);
  vector<U> sourcePixels(320*240);
  memcpy(sourcePixels.data(),bg.data(),sourcePixels.size()*4);
  if(!tex.empty()){
   auto [start,stride,rows]=maskLayout();
   Read groups{offset(room,off)};int count=groups.u();groups.u();
   Read parts{offset(room,off+4+8*count)};
   for(int g=0;g<count;++g){
    int n=groups.u();groups.u();int ox=int(groups.h()),oy=int(groups.h());
    while(n--){
     int u=parts.b(),v=parts.b(),x=parts.b()+ox,y=parts.b()+oy,dep=parts.u(),sz=parts.u(),w=sz,h=sz;
     if(!w){w=parts.u();h=parts.u();}
     for(int j=0;j<h;++j)for(int i=0;i<w;++i){
      if(u+i>=stride||v+j>=rows)continue;
       size_t t=start+size_t(v+j)*stride+u+i;
      if(x+i<0||x+i>=320||y+j<0||y+j>=240||t>=tex.size())continue;
      int ix=tex[t];if(!ix)continue;
      int k=(y+j)*320+x+i;
      // RE2 uses its ordinary mask format in the hall. RE3 sub-table
      // sprites must compare against actors in the same or a deeper bank.
      if(physical!=Hall)depth[k]=min(depth[k],room_order::mask(dep));
      else if(dep<1022)depth[k]=min(depth[k],float(dep*32));
     }
    }
   }
  }
  for(int y=0;y<H;++y)for(int x=0;x<SW;++x){
   int i=(x+2)/S-1,j=(y+2)/S-1,wx=(x+2)%S*85,wy=(y+2)%S*85;
   int l=max(i,0),m=min(i+1,319),a=max(j,0)*320,b=min(j+1,239)*320;
   U col=mix(mix(sourcePixels[a+l],sourcePixels[a+m],wx),mix(sourcePixels[b+l],sourcePixels[b+m],wx),wy);
   image[y*SW+x]=col;
  }
 }
};
struct Zone { int src=0,dst=0,level=128;V a[4]{};
 bool hit(V p)const{
  bool pos=false,neg=false;
  for(int k=0;k<4;k++){V x=a[(k+1)%4]-a[k],y=p-a[k];float c=x.x*y.z-x.z*y.x;pos|=c>0;neg|=c<0;}
  return pos!=neg;
 }
};
struct Room {
 int objectCount=0;
 int id=0,cx=0,cz=0,xx=0,zz=0,base=0;
 vector<Pic> pics;
 vector<original::Shape> shapes;
 Bytes dogBlocks{};
 vector<Zone> zones,extents;
 void load(Read&r,int key){
  id=key;bool re2=id==Hall;
  auto dat=r.chunk();objectCount=!re2&&dat.size()>2?dat[2]:0;pics.resize(unbounded(r.i(),1,128));for(int i=0;i<int(pics.size());++i)pics[i].load(r,dat,id,i);
  dogBlocks=offset(dat,word(dat,0x38)); // Local EM20 uses each donor room’s own pBlock.
  int k=word(dat,32);Read head{offset(dat,k)};
  int n=0;if(!re2)n=head.i();
  cx=int(head.h());cz=int(head.h());
  if(re2){n=head.i();xx=cx;zz=cz;base=-1800;}
  else{xx=int(head.h());zz=int(head.h());head.h();base=int(head.h());}
  unbounded(n,1,1024);
  for(int i=0;i<n-1;++i){
   Read t{offset(dat,k+16+i*16)};original::Shape b{};
   b.x=int(t.h());b.z=int(t.h());b.r=int(t.h());b.b=int(t.h());b.id=t.u();b.type=t.u();
   if(re2){
    b.r=b.x+USHORT(b.r);b.b=b.z+USHORT(b.b);
    U floors=t.get<U>();b.lo=countr_zero(floors);b.hi=31-countl_zero(floors);b.top=-(b.hi+1)*1800;
   }else{b.lo=t.get<int8_t>();b.hi=t.get<int8_t>();b.top=int(t.h());}
   shapes.push_back(b);
  }
  auto end=word(dat,44);int prev=-1;
  for(U i=word(dat,40);i+20<=end&&i+20<=dat.size();i+=20){
   Read t{offset(dat,i)};int active=t.b();Zone z{};z.level=t.b();z.src=t.b();z.dst=t.b();
   if(z.src==255)break;
   for(V&v:z.a){v.x=t.h();v.z=t.h();}
   if(z.src!=prev)extents.push_back(z);
   else if(active&&z.dst<int(pics.size()))zones.push_back(z);
   prev=z.src;
  }
 }
};
struct Vertex{V p;int a,b;float w;bool skin;};
struct UV{int idx;float u,v;int pal;};
struct Face {UV t[3];};
struct Bone{int parent;V delta,bias;vector<Vertex> vert;vector<Face> face;vector<V> normals;int originals=-1;};
constexpr int MaxParts=32;
struct Frame {
 V origin{},travel{},rot[MaxParts]{},feet[2]{};
 U sequence=0;
};
struct Pose {
 int actor=0;
 V origin{},angles[MaxParts]{};
 Mat joints[MaxParts]{};
 bool ready=false,anklesFromBody=false;
 U show=~0u;
 U polyLevel[MaxParts]{}; // GT3 BGR override, neutral value 0x808080
 V support{};float turn=0;
};
struct Motion{
 int bank,num,split;
 vector<Frame> seq;
};
struct Model{
 // RE3 Om_trans submits GT3 primitives to the ordering table as units.
 // Both item box lids have 48 GT3s and no quads in their original TMD.
 bool maskByFace=false;
 vector<Motion> library;
 const Motion&motion(int bank,int num,int split=0)const{
  for(auto&v:library)if(v.bank==bank&&v.num==num&&v.split==split)return v;
  throw runtime_error("Missing actor motion");
 }
 void readMotions(Read&r){
  int n=r.i();if(n<1||n>1600)throw runtime_error("PLD catalog");
  library.resize(n);
  for(auto&t:library){
   t.bank=r.i();t.num=r.i();t.split=r.i();
   int frames=r.i();if(frames<1||frames>399)throw runtime_error("PLW length");
   t.seq.resize(frames);
   for(auto&f:t.seq){
    f.origin.y=r.h();f.origin.x=r.h();f.origin.z=r.h();f.travel=r.pos();f.sequence=r.get<U>();
    for(size_t j=0;j<bones.size();j++)f.rot[j]={r.u()*(tau/4096.f),r.u()*(tau/4096.f),r.u()*(tau/4096.f)};
    if(t.split)for(auto&foot:f.feet)foot=r.pos()*.125f;
   }
  }
 }
 vector<Bone>bones;vector<vector<Frame>> clips;Bytes tex;U pal[1536]{};int paletteSize=0,texWidth=0;
 const vector<Frame>&frames(int id,int room)const{return clips.at(id);}
 void load(Read&r,bool player){
  bones.resize(unbounded(r.i(),1,MaxParts));
  for(auto&b:bones){b.parent=r.i();b.delta=r.pos();b.bias=r.pos();}
  auto tim=r.chunk();auto clut=word(tim,8);
  if(clut<524||clut>3084||(clut-12)%512)throw runtime_error("Invalid CLUT size");
  Read p{offset(tim,20)};paletteSize=(clut-12)/2;
  // TIM transparency belongs to the decoded CLUT word. Entry zero
  // can be an opaque colour, including the STP black word 0x8000.
  for(int j=0;j<paletteSize;j++){
   int c=p.u();pal[j]=c?color15(c):0;
  }
  tex=offset(tim,20+clut);texWidth=int(tex.size()/256);
  if(texWidth<1||texWidth>1024||tex.size()%256)throw runtime_error("Texture size");
  for(Bone&b:bones){
   b.vert.resize(unbounded(r.i(),0,256));
   for(auto&v:b.vert){v.p=r.pos();v.a=r.b();v.b=r.b();v.w=r.u()/4096.f;v.skin=r.b()!=0;}
   b.face.resize(unbounded(r.i(),0,4096));
   for(auto&f:b.face)for(auto&t:f.t){t.idx=r.b();t.u=r.u();t.v=r.b();t.pal=r.b()*256;}
  }
  int count=r.i();
  if((count<1||count>256)||bones.size()>MaxParts)throw runtime_error("Animation set");
  clips.resize(count);
  for(int id=0;id<count;id++){
   auto&clip=clips[id];int size=r.i();
   if(size<1||size>=400)throw runtime_error("Animation length");
   clip.resize(size);
   for(auto&f:clip){
    f.origin.y=r.h();f.origin.x=r.h();f.origin.z=r.h();f.travel=r.pos();f.sequence=r.get<U>();
    for(size_t i=0;i<bones.size();i++){
     auto a=[&](){return r.u()*(tau/4096.f);};f.rot[i]={a(),a(),a()};
    }
    if(player&&((id>=14&&id<22)||(count==31&&id>=23)||(count==36&&id>=22&&id<30)))for(auto&foot:f.feet)foot=r.pos()*.125f;
   }
  }
  for(int j=0;j<int(bones.size());++j){
   auto& b=bones[j];if(b.parent>=j)throw runtime_error("Bone parent");
   for(auto&v:b.vert)if(max(v.a,v.b)>=int(bones.size()))throw runtime_error("Bone index");
   for(auto&f:b.face)for(auto&t:f.t)if(t.idx>=int(b.vert.size()))throw runtime_error("Vertex index");
  }
 }
 vector<U> material;int mw=0,mh=0,mpal=0;
};
#include "lighting.h"
struct Assets {
 struct ObjectPose{int x,y,z,yaw,pitch,roll;};
 vector<Byte> pack,propPack,barrelPack,stagePack;
 map<int,Model> objects;map<int,ObjectPose> placements;
 map<int,Room> rooms;map<int,Model> models;
 // The isolated target selector reads only the native avatar models.
 vector<Byte> dogCastData;
 array<Model,5> dogCast;
 Model& actor(){return models.at(0);}
 Model& dogActor(int id){
  if(!id)return actor();
  if(dogCastData.empty()){
   dogCastData=readAll(dataDir/"cerberus-actors.pack");Read r{dogCastData};
   if(r.get<U>()!=0x31474344)throw runtime_error("Cerberus target pack");
   for(auto&m:dogCast)m.load(r,false);
   if(!r.s.empty())throw runtime_error("Cerberus trailing data");
  }
  return dogCast.at(id-1);
 }
 void load(){
  pack=readAll(dataDir/"rooms.pack");
  Read r{pack};if(r.get<U>()!=0x33445052)throw runtime_error("rooms.pack format");
  int count=unbounded(r.i(),1,256);
  while(count--){int id=r.i();if(rooms.count(id))throw runtime_error("Room ID duplicate");rooms[id].load(r,id);}
  count=unbounded(r.i(),1,1024);
  while(count--){int id=r.i();if(models.count(id))throw runtime_error("Model ID duplicate");models[id].load(r,id==0);}
  actor().readMotions(r);
  if(!r.s.empty())throw runtime_error("Unexpected room data");
  auto loadProps=[&](vector<Byte>&bytes,const char*name){
  bytes=readAll(dataDir/name);Read props{bytes};
  if(props.get<U>()!=0x314f5052)throw runtime_error("objects.pack format");
  int n=unbounded(props.i(),1,1024);
  while(n--){
   int token=props.i();
   if(objects.count(token))throw runtime_error("Duplicate object");
   objects[token].load(props,false);
   if(objects[token].bones.size()!=1)throw runtime_error("Object skeleton");
  }
  if(!props.s.empty())throw runtime_error("Unexpected object data");
  };
  loadProps(propPack,"objects.pack");
  loadProps(barrelPack,"barrels.pack");
  loadProps(stagePack,"stage.pack");
  for(int room:{0x100,0x10c})objects.at(room*256).maskByFace=true;
  lighting::load(models,objects);
  for(int id:{66305,67584,166305,167584})if(!objects.contains(id))throw runtime_error("Missing barrel part");
  ifstream f(dataDir/"objects.tsv");int token;ObjectPose pose{};
  while(f>>token>>pose.x>>pose.y>>pose.z>>pose.yaw>>pose.pitch>>pose.roll)placements.emplace(token,pose);
  if(placements.empty())throw runtime_error("Missing object placements");
 }
};
inline Assets assets;
// Joint_trans2 composes PS1 rotation matrices in 12-bit fixed point.
// Keep the rounding of each parent transform before visiting the next joint.
namespace locomotion {
inline Mat bodyYaw(int actor,float yaw);
inline V quantized(V v){return {floorf(v.x),floorf(v.y),floorf(v.z)};}
inline V mulQ(Mat m,V v){
 auto lane=[&](float a,float b,float c){
  return float(floor(double(a)*v.x+double(b)*v.y+double(c)*v.z));
 };
 return {lane(m.a.x,m.b.x,m.c.x),lane(m.a.y,m.b.y,m.c.y),lane(m.a.z,m.b.z,m.c.z)};
}
inline Mat compose(Mat m,Mat n){
 auto v=[&](V a){return mulQ(m,a*4096.f)*(1.f/4096);};
 return {v(n.a),v(n.b),v(n.c)};
}
inline void skeleton(const Model&m,const Pose&pose,V pos,float yaw,Mat*rot,V*world){
 pos=pos+pose.support;Mat orient=bodyYaw(pose.actor,yaw+pose.turn);
 for(int i=0;i<int(m.bones.size());i++){
  const auto&b=m.bones[i];int p=b.parent;
  Mat parent=p<0?orient:rot[p];
  world[i]=(p<0?pos:world[p])+mulQ(parent,p<0?pose.origin:b.delta);
  // The ankle position follows the shin. On an RE3 IK stride its axes are
  // authored relative to the facing direction, not to the flexed knee.
  bool sole=pose.anklesFromBody&&(i==11||i==14);
  rot[i]=compose(sole?orient:parent,pose.joints[i]);
 }
}
}
struct Surface{
 vector<U> pixels=vector<U>(W*H);
 vector<float> z=vector<float>(SW*H);
 const Pic*cam=nullptr;
 void begin(const Pic&pic){
  cam=&pic;
  for(int y=0;y<H;y++){
   memcpy(&pixels[y*W],&pic.image[y*SW],SW*4);
   float*row=z.data()+y*SW;
   for(int x=0;x<320;x++)row[x*3]=row[x*3+1]=row[x*3+2]=pic.depth[(y/3)*320+x];
  }
 }
 void tri(V a,V b,V c,const Model&m,const Face&face,V ca,V cb,V cc,V hue,bool projected=false,float orderBias=0){
  if(!projected&&min({a.z,b.z,c.z})<64)return;
  float det=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
  if(fabs(det)<.01f)return;
  int l=max(0,(int)floorf(min({a.x,b.x,c.x}))),rr=min(SW-1,(int)ceilf(max({a.x,b.x,c.x})));
  int lo=max(0,(int)floorf(min({a.y,b.y,c.y}))),hi=min(H-1,(int)ceilf(max({a.y,b.y,c.y})));
  float iv=1/det;
  const auto&t=face.t;
  // md_sub.c: GT3 uses AVSZ3, then OTZ >> 3. Mask depths are stored
  // in 32-unit buckets. Test a rigid lid against the room as a whole
  // triangle, while keeping continuous depth between its own triangles.
  int slot=m.maskByFace?(341*(int(a.z)+int(b.z)+int(c.z)))>>15:0;
  for(int y=lo;y<=hi;y++)for(int x=l;x<=rr;x++){
   float dx=x+.5f-a.x,dy=y+.5f-a.y;
   float f=(dx*(c.y-a.y)-dy*(c.x-a.x))*iv,g=((b.x-a.x)*dy-(b.y-a.y)*dx)*iv,h=1-f-g;
   if(min({f,g,h})<-.00001f)continue;
   float d=a.z*h+b.z*f+c.z*g;
   // Large door panels are subdivided on the original. Interpolate in
   // perspective for this separate close-up to keep the surface rigid.
   if(cam->physical==-1){
    float inv=h/a.z+f/b.z+g/c.z;
    d=1.f/inv;h*=d/a.z;f*=d/b.z;g*=d/c.z;
   }
   d+=orderBias;
   float prior=z[y*SW+x];
   if(m.maskByFace){
    float mask=cam->depth[(y/S)*320+x/S];
    if(orderBias+float(slot*32)>=mask||(prior!=mask&&d>=prior))continue;
   }else if(d>=prior)continue;
   int u=int(t[0].u*h+t[1].u*f+t[2].u*g+.5f),v=int(t[0].v*h+t[1].v*f+t[2].v*g+.5f);
   if(u<0||u>=m.texWidth||v<0||v>=256||t[0].pal<0||t[0].pal>=m.paletteSize)continue;
   auto index=m.tex[v*m.texWidth+u];
   U color=m.pal[t[0].pal+index];
   if(!m.material.empty()&&m.mpal==t[0].pal){
    auto px=m.material[(v*m.mh/256)*m.mw+u*m.mw/m.texWidth];
    color=px;
   }
   if(!(color>>24))continue;
   z[y*SW+x]=d;
   V shade=ca*h+cb*f+cc*g;
   pixels[y*W+x]=tint(color,shade.x*hue.x,shade.y*hue.y,shade.z*hue.z);
  }
 }
 // A dog close to the camera can cover most of a frame with several
 // overlapping faces. Keep the scalar order within each pixel and the
 // original order between faces, but test four neighbouring samples
 // together. SSE2 is a baseline feature of the project's x64 target.
 void dogTriangle(V a,V b,V c,const Model&m,const Face&face,V ca,V cb,V cc,V hue,bool projected,float orderBias){
  if(!projected&&min({a.z,b.z,c.z})<64)return;
  float det=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
  if(fabs(det)<.01f)return;
  int l=max(0,(int)floorf(min({a.x,b.x,c.x}))),rr=min(SW-1,(int)ceilf(max({a.x,b.x,c.x})));
  int lo=max(0,(int)floorf(min({a.y,b.y,c.y}))),hi=min(H-1,(int)ceilf(max({a.y,b.y,c.y})));
  if(rr<l||hi<lo)return;
  const auto&t=face.t;
  // Keep the original material lookup for HD replacements and special passes.
  if(rr-l<8||cam->physical==-1||m.maskByFace||(!m.material.empty()&&m.mpal==t[0].pal)||
     hue.x!=1||hue.y!=1||hue.z!=1){
   tri(a,b,c,m,face,ca,cb,cc,hue,projected,orderBias);return;
  }
  if(t[0].pal<0||t[0].pal+256>m.paletteSize)return;
  static_assert(SW%4==0&&W==SW);
  const U*pal=m.pal+t[0].pal;
  const auto*tex=m.tex.data();
  auto splat=[](float v){return _mm_set1_ps(v);};
  auto iv=splat(1/det),oy=splat(c.y-a.y),py=splat(b.y-a.y);
  auto limit=splat(-.00001f);
  auto width=_mm_set1_epi32(m.texWidth),height=_mm_set1_epi32(256);
  auto stride=_mm_set1_epi32((m.texWidth<<16)|1);
  int first=l&~3;
  auto initial=_mm_set_ps(first+3.5f,first+2.5f,first+1.5f,first+.5f);
  auto left=splat(l+.5f),right=splat(rr+.5f);
  for(int y=lo;y<=hi;y++){
   float dy=y+.5f-a.y;
   auto fy=splat(dy*(c.x-a.x)),gy=splat((b.x-a.x)*dy);
   auto xs=initial;
   auto*depth=z.data()+y*SW;
   auto*row=pixels.data()+y*W;
   for(int x=first;x<=rr;x+=4,xs=_mm_add_ps(xs,splat(4))){
    auto dx=_mm_sub_ps(xs,splat(a.x));
    auto f=_mm_mul_ps(_mm_sub_ps(_mm_mul_ps(dx,oy),fy),iv);
    auto g=_mm_mul_ps(_mm_sub_ps(gy,_mm_mul_ps(py,dx)),iv);
    auto h=_mm_sub_ps(_mm_sub_ps(splat(1),f),g);
    auto live=_mm_cmpge_ps(_mm_min_ps(_mm_min_ps(f,g),h),limit);
    if(!_mm_movemask_ps(live))continue;
    auto blend=[&](float v0,float v1,float v2){
     return _mm_add_ps(_mm_add_ps(_mm_mul_ps(splat(v0),h),_mm_mul_ps(splat(v1),f)),_mm_mul_ps(splat(v2),g));
    };
    auto d=_mm_add_ps(blend(a.z,b.z,c.z),splat(orderBias));
    auto prior=_mm_loadu_ps(depth+x);
    live=_mm_and_ps(live,_mm_cmplt_ps(d,prior));
    if(!_mm_movemask_ps(live))continue;
    live=_mm_and_ps(live,_mm_and_ps(_mm_cmpge_ps(xs,left),_mm_cmple_ps(xs,right)));
    auto uv=[&](float p,float q,float r){return _mm_cvttps_epi32(_mm_add_ps(blend(p,q,r),splat(.5f)));};
    auto u=uv(t[0].u,t[1].u,t[2].u),v=uv(t[0].v,t[1].v,t[2].v);
    auto mask=_mm_and_si128(_mm_castps_si128(live),_mm_and_si128(_mm_cmplt_epi32(u,width),_mm_cmplt_epi32(v,height)));
    mask=_mm_andnot_si128(_mm_srai_epi32(_mm_or_si128(u,v),31),mask);
    // Disabled lanes read texel zero, including any sample outside the box.
    auto uv16=_mm_or_si128(u,_mm_slli_epi32(v,16));
    alignas(16) int index[4];
    _mm_store_si128((__m128i*)index,_mm_and_si128(_mm_madd_epi16(uv16,stride),mask));
    auto color=_mm_set_epi32(pal[tex[index[3]]],pal[tex[index[2]]],pal[tex[index[1]]],pal[tex[index[0]]]);
    mask=_mm_and_si128(mask,_mm_cmpgt_epi32(_mm_srli_epi32(color,24),_mm_setzero_si128()));
    if(!_mm_movemask_ps(_mm_castsi128_ps(mask)))continue;
    auto component=[&](__m128i bits,__m128 light){
     auto src=_mm_cvtepi32_ps(_mm_and_si128(bits,_mm_set1_epi32(255)));
     auto value=_mm_mul_ps(src,light);
     return _mm_cvttps_epi32(_mm_min_ps(_mm_max_ps(value,_mm_setzero_ps()),splat(255)));
    };
    auto r=component(_mm_srli_epi32(color,16),blend(ca.x,cb.x,cc.x));
    auto green=component(_mm_srli_epi32(color,8),blend(ca.y,cb.y,cc.y));
    auto blue=component(color,blend(ca.z,cb.z,cc.z));
    auto result=_mm_or_si128(_mm_set1_epi32(0xff000000),_mm_or_si128(blue,
                _mm_or_si128(_mm_slli_epi32(r,16),_mm_slli_epi32(green,8))));
    auto select=[&](__m128i value,__m128i old){
     return _mm_or_si128(_mm_and_si128(mask,value),_mm_andnot_si128(mask,old));
    };
    _mm_storeu_ps(depth+x,_mm_castsi128_ps(select(_mm_castps_si128(d),_mm_castps_si128(prior))));
    auto*dst=(__m128i*)(row+x);
    _mm_storeu_si128(dst,select(result,_mm_loadu_si128(dst)));
   }
  }
 }
 void shadow(V pos,float size,U tint=0x050502,bool player=false){
  V v=cam->project(pos);
  if(v.z<100)return;
  const float orderBias=room_order::bias(cam->physical,cam->cut,pos);
  float w=size*cam->focus*S/v.z,h=w*max(.18f,cam->forward.y*.77f);
  for(int y=max(0,int(v.y-h));y<=min(H-1,int(v.y+h));++y)for(int x=max(0,int(v.x-w));x<=min(SW-1,int(v.x+w));++x){
   float f=(x-v.x)/w,g=(y-v.y)/h,fall=1-f*f-g*g;if(fall>0&&z[y*SW+x]>orderBias+v.z-150)pixels[y*W+x]=mix(pixels[y*W+x],tint,int(player?min(1.f,fall*2.5f)*226:fall*153));
  }
 }
 void drawModel(const Model&m,V pos,float yaw,int motion,float t,V hue={1,1,1},float sc=1,const Pose*pose=nullptr,const Model*weapon=nullptr,V*muzzle=nullptr,bool canine=false){
  auto&c=m.clips.at(motion);float idx=fmodf(t+float(c.size())*8,float(c.size()));int fi=int(idx);float k=idx-fi;
  const Frame&f=c.at(fi),&n=c.at((fi+1)%c.size());
  Mat rot[MaxParts];V world[MaxParts];
  if(pose)locomotion::skeleton(m,*pose,pos,yaw,rot,world);
  else for(int i=0;i<(int)m.bones.size();++i){
   const auto&b=m.bones[i];int p=b.parent;
   if(p<0)world[i]=pos+ry(yaw)*((f.origin*(1-k)+n.origin*k)*sc);
   else world[i]=world[p]+rot[p]*(b.delta*sc);
   V a=f.rot[i],d=n.rot[i]-a;
   V rot3=a+V{wrap(d.x),wrap(d.y),wrap(d.z)}*k;
   rot[i]=(p<0?ry(yaw):rot[p])*(rx(rot3.x)*ry(rot3.y)*rz(rot3.z));
  }
  V location[256],uv[256],shade[256];
  auto light=lighting::select(*cam,pos);
  const float orderBias=room_order::bias(cam->physical,cam->cut,pos);
  for(int bone=0;bone<int(m.bones.size());bone++){
   if(pose&&!(pose->show&(1u<<bone)))continue;
   // Jill PLW contains the right hand and gun in place of PLD part 4.
   bool grip=bone==4&&weapon;
   auto&model=grip?*weapon:m;
   auto&b=model.bones[grip?0:bone];
   if(b.vert.size()<=3)continue;
   if(grip&&muzzle){
    auto tip=max_element(b.vert.begin(),b.vert.end(),[](auto&a,auto&b){return a.p.y<b.p.y;});
    *muzzle=world[bone]+rot[bone]*tip->p;
   }
   int j=0;
   for(auto&v:b.vert){
    auto trans=[&](int i){if(grip)i=bone;return world[i]+rot[i]*((v.p+(v.skin?m.bones[i].bias:V{}))*sc);};
    location[j]=trans(v.a)*(1-v.w)+trans(v.b)*v.w;uv[j]=cam->project(location[j]);
    V normal=b.normals.empty()?V{}:b.normals[j];
    V first=rot[grip?bone:v.a]*normal,second=rot[grip?bone:v.b]*normal;
    shade[j]=light.level(first)*(1-v.w)+light.level(second)*v.w;
    if(pose&&pose->polyLevel[bone]){
     U rgb=pose->polyLevel[bone];auto&v=shade[j];
     v={v.x*(rgb&255)/128.f,v.y*((rgb>>8)&255)/128.f,v.z*((rgb>>16)&255)/128.f};
    }
    j++;
   }
   // Joint_trans2, Md_rtp and SortGT3/4_neo_uv. At a close camera
   // the hardware reciprocal saturates, so even a back vertex can
   // contribute to the projected winding. The two halves of a GT4
   // share the winding test from its first three indices.
   const bool closeActor=pose&&b.originals>=0&&cam->physical==0x10d&&cam->cut==9;
   if(closeActor)for(int k=0;k<j;k++){
    V p=location[k]-cam->eye;
    float d=clamp(floorf(dot(p,cam->forward)),0.f,32767.f);
    float q=d*2<=cam->focus?131071.f/65536:cam->focus/d;
    auto project=[&](V axis,float centre){
     return S*clamp(floorf(centre+floorf(dot(p,axis))*q),-1024.f,1023.f);
    };
    uv[k]={project(cam->right,160),project(cam->down,120),d};
   }
   bool front=false;
   for(int it=0;it<int(b.face.size());it++){
    const auto&f=b.face[it];
    int a=f.t[0].idx,b1=f.t[1].idx,c1=f.t[2].idx;
    if(closeActor){
     V u=uv[b1]-uv[a],v=uv[c1]-uv[a];
     if(it<b.originals||!((it-b.originals)&1)){
      int sum=int(uv[a].z+uv[b1].z+uv[c1].z);
      // main.c truncates the OT at index 7. A GT4 has one depth
      // bucket for all four vertices. VAR1 emits 012, then 132.
      int bucket=it<b.originals?(sum*341)>>15:
        (sum+int(uv[b.face[it+1].t[1].idx].z))>>7;
      front=u.x*v.y>u.y*v.x&&bucket>=8;
     }
     if(!front||max({abs(u.x),abs(v.x),abs(u.x-v.x)})>=1024.f*S||
        max({abs(u.y),abs(v.y),abs(u.y-v.y)})>=512.f*S)continue;
    }
    if(canine)dogTriangle(uv[a],uv[b1],uv[c1],model,f,shade[a],shade[b1],shade[c1],hue,closeActor,orderBias);
    else tri(uv[a],uv[b1],uv[c1],model,f,shade[a],shade[b1],shade[c1],hue,closeActor,orderBias);
   }
  }
 }
 void bmp(const fs::path&path){
  BITMAPFILEHEADER f{};BITMAPINFOHEADER b{};b.biSize=sizeof b;b.biWidth=W;b.biHeight=-H;b.biPlanes=1;b.biBitCount=32;
  f.bfType=0x4d42;f.bfOffBits=sizeof f+sizeof b;f.bfSize=f.bfOffBits+pixels.size()*4;
  ofstream file(path,ios::binary);file.write((char*)&f,sizeof f);file.write((char*)&b,sizeof b);file.write((char*)pixels.data(),pixels.size()*4);
 }
};
