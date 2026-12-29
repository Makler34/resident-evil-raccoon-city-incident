// Convert the owner's original interlude timeline to a linear stream at build time.
// Source timing: SLUS-00923 OPENING1.DAT + 0x4b02a, opening.c, spr table +0xfa4.
// No runtime guest code. PS1 US opening stills and the script stay outside the program.
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <algorithm>
#include <array>
#include <vector>
#include <io.h>
#include <fcntl.h>
using B=unsigned char;
using V=std::vector<B>;
using RGB=std::array<B,3>;
static V read(const char* file){std::ifstream s(file,std::ios::binary);return V(std::istreambuf_iterator<char>(s),{});}
static int u16(const V& b,int n){return b.at(n)+b.at(n+1)*256;}
static RGB col(int w){return {B(((w&31)*255)/31),B((((w>>5)&31)*255)/31),B((((w>>10)&31)*255)/31)};}
static constexpr int loc[]={0,0x10220,0x18440,0x28660,0x37880,0x42ea0,0x520c0,0x5d6e0,0x66900};
int main(){
    _setmode(_fileno(stdout),_O_BINARY);
    V a=read("OPENING0.DAT"),b=read("OPENING1.DAT");
    int w[9];std::array<RGB,256> palettes[9];
    for(int j=0;j<9;j++){
        w[j]=2*u16(a,loc[j]+540);
        for(int i=0;i<256;i++)palettes[j][i]=col(u16(a,loc[j]+20+i*2));
    }
    auto tex=[&](int img,int x,int y){return a.at(loc[img]+544+y*w[img]+x);};
    auto pixel=[&](int img,int x,int y){return palettes[img][tex(img,x,y)];};
    auto blend=[](RGB u,RGB v,int alpha){
        RGB r{};for(int c=0;c<3;c++)r[c]=B((u[c]*alpha+v[c]*(128-alpha))/128);return r;};
    std::vector<RGB> frame(76800);
    for(int t=0;t<3330;t++){
        int shade=t<60?255:0;
        for(int begin:{60,700,1250,2570})if(t>=begin&&t<begin+120)shade=255-255*(t-begin+1)/120;
        for(int begin:{580,1130,2450,3210})if(t>=begin&&t<begin+120)shade=255*(t-begin+1)/120;
        int count=std::max(0,(t-1250)/2-1);
        int weight=128-2*std::clamp(count+1-249,0,64);
        int off0=std::max(-264,24-(t-1-30)*288/520);
        int dx=128-count*128/660, px=128-(count+1)*128/660;
        for(int y=0;y<240;y++)for(int x=0;x<320;x++){
            RGB p{};
            if(y>=24&&y<216){
                if(t<700){
                    int y0=y-off0;
                    if(y0>=0&&y0<480){
                        if(x<256)p=pixel(y0>=256?2:0,x,y0&255);
                        else p=pixel(1,x-256+(y0>=256?64:0),y0&255);
                    }
                }else if(t<1250 || t>=2570){
                    p=col(u16(b,(t>=2570?153620:0)+20+2*(y*320+x)));
                }else{
                    int s=x+dx;
                    RGB l=pixel(s<256?3:4,s&255,y),r=pixel(s<256?5:6,s&255,y);
                    p=blend(l,r,weight);
                    if(x>=px&&x<px+192){
                        int ix=x-px,iy=y-24;
                        B i=tex(7,ix,iy),j=tex(8,ix,iy);
                        p=blend(i?palettes[7][i]:p,j?palettes[8][j]:p,weight);
                    }
                }
            }
            for(B& c:p)c=B(std::max(0,int(c)-shade));
            frame[y*320+x]=p;
        }
        if(fwrite(frame.data(),3,76800,stdout)!=76800)return 2;
    }
}
