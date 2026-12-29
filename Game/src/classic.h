#pragma once
#include <map>
#include <cstdint>
#include <fstream>
#include <vector>
#include <filesystem>
#include <stdexcept>

// Shared by the launcher and the game. Images are stored as unpremultiplied
// BGRA, one pixel per source texel. Keep the 320 x 240 artwork at 3x.
namespace classic {
struct RectEntry {int16_t u,v,w,h,x,y;};
struct Pulse {uint8_t rgb[3],delta[3];int8_t wave[74][2];};
struct Tile {int room,door,index,key,x,y,px,py,bx,bz,mark,hide,seal;};
struct Picture {int w,h;std::vector<uint32_t> pixels;};
struct Bank {
 RectEntry rect[70]{};
 int8_t width[87][2]{};
 using Line=std::vector<uint8_t>;
 Line sys[151],item[194],prompt[72],area[10];
 Pulse ecg[4]{};
 std::vector<Tile> pieces;
 std::map<int,Picture> sprites;
 void load(const std::filesystem::path& data){
  if(!sprites.empty())return;
  std::ifstream f(data/"classic.pack",std::ios::binary);
  auto read=[&](void*p,size_t n){
   if(!f.read((char*)p,n))throw std::runtime_error("Truncated classic.pack");
  };
  uint32_t header[3];
  read(header,sizeof header);
  if(header[0]!=0x32495543||header[1]>1024||header[2]>256)throw std::runtime_error("Invalid classic.pack");
  static_assert(sizeof(RectEntry)==12 && sizeof(Pulse)==154 && sizeof(Tile)==52);
  read(rect,sizeof rect);read(ecg,sizeof ecg);
  read(width,sizeof width);
  auto messages=[&](auto&set){
   for(auto&line:set){
    uint16_t n;read(&n,2);
    if(n>4096)throw std::runtime_error("Invalid message");
    line.resize(n);if(n)read(line.data(),n);
   }
  };
  messages(sys);messages(item);messages(prompt);messages(area);
  pieces.resize(header[2]);read(pieces.data(),sizeof(Tile)*pieces.size());
  std::map<int,Picture> decoded;
  size_t total=0;
  for(uint32_t i=0;i<header[1];i++){
   int info[3];read(info,sizeof info);
   int key=info[0],w=info[1],h=info[2];
   if(w<1||w>512||h<1||h>512||decoded.count(key)||(total+=w*h)>4194304)
    throw std::runtime_error("Invalid interface sprite");
   auto&item=decoded[key];item.w=w;item.h=h;item.pixels.resize(w*h);
   read(item.pixels.data(),w*h*sizeof(uint32_t));
  }
  if(!decoded.count(1)||!decoded.count(30))throw std::runtime_error("Missing interface assets");
  sprites.swap(decoded);
 }
};
inline Bank bank;

struct Painter {
 Gdiplus::Graphics& g;int offset;
 Painter(Gdiplus::Graphics& context,int left=0):g(context),offset(left){
  g.SetInterpolationMode(Gdiplus::InterpolationModeNearestNeighbor);
  g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
  g.SetSmoothingMode(Gdiplus::SmoothingModeNone);
 }
 void image(int key,int x,int y,int u=0,int v=0,int w=0,int h=0,int dw=0,int dh=0){
  auto&item=bank.sprites.at(key);
  if(!w)w=item.w;if(!h)h=item.h;
  if(!dw)dw=w;if(!dh)dh=h;
  if(dw<=0||dh<=0||x+dw<=0||y+dh<=0||x>=320||y>=240)return;
  Gdiplus::Bitmap src(item.w,item.h,item.w*4,PixelFormat32bppARGB,(BYTE*)item.pixels.data());
  g.DrawImage(&src,Gdiplus::Rect(offset+3*x,3*y,3*dw,3*dh),u,v,w,h,Gdiplus::UnitPixel);
 }
 // One glyph of the proportional message font (Mojidisp). The stored
 // spacing includes the left bearing and the advance independently.
 int letter(int code,int x,int y,int color=0){
  if(code<0||code>86)return 0;
  if(code)image(50+(color>=0&&color<=4?color:0),x-bank.width[code][0],y,(code%18)*14,28+14*(code/18),14,14);
  return bank.width[code][1];
 }
 int message(const Bank::Line&line,int x,int y,int color=0,int id=0,int page=0,int nested=0){
  int start=x,section=0;
  for(size_t i=0;i<line.size();++i){
   int c=line[i];
   if(c==0xfe||c==0xf7)break;
   bool arg=c==0xf9||c==0xf8||c==0xfd||c==0xfb||c==0xea;
   int n=arg&&i+1<line.size()?line[++i]:0;
   if(c==0xfd){if(++section>page)break;continue;}
   if(section!=page)continue;
   if(c==0xfc){x=start;y+=16;}
   else if(c==0xf9)color=n;
   else if(c==0xf8){
    int which=n?n:id;
    if(!nested&&which>0&&which<194)x+=message(bank.item[which],x,y,color,0,0,1);
   }else if(c==0xea){
    image(50+(color>=0&&color<=4?color:0),x,y,n%18*14,(n/18*14-46)&255,14,14);x+=14;
   }else if(c==0xf6)x+=7;
   else if(c<87)x+=letter(c,x,y,color);
  }
  return x-start;
 }
 void sprite(int key,int slot,int du=0,int dx=0,int dy=0){
  auto&s=bank.rect[slot];image(key,s.x+dx,s.y+dy,s.u+du,s.v,s.w,s.h);
 }
 void block(int x,int y,int w,int h,uint32_t color){
  Gdiplus::SolidBrush b{Gdiplus::Color(color)};
  g.FillRectangle(&b,offset+x*3,y*3,w*3,h*3);
 }
 // Stretch the straight metal edges only. Corners are unscaled.
 void panel(int x,int y,int w,int h){
  block(x+3,y+3,w-6,h-6,0xff020220);
  for(int j=0;j<3;j++)for(int i=0;i<3;i++)if(i!=1||j!=1)
   image(1,x+(i==2?w-8:i*8),y+(j==2?h-8:j*8),128+i*8,184+j*8,8,8,i==1?w-16:8,j==1?h-16:8);
 }
};
} // classic
