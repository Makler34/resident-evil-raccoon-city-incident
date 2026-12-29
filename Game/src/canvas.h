#include "game.h"
#pragma once
namespace gd=Gdiplus;
using F=gd::PointF;
using Box=gd::RectF;
using Col=gd::Color;
constexpr U ivory=0xffe6e5d8,gold=0xffe5bf76,green=0xff91d3ad,grey=0xff93a49d,brick=0xffef896c;
struct Canvas{
 gd::Bitmap bmp;
 gd::Graphics g;
 gd::FontFamily textFont{L"Segoe UI"},fixedFont{L"Consolas"},titleFont{L"Georgia"};
 Canvas(Surface&s):bmp(W,H,W*4,PixelFormat32bppRGB,(BYTE*)s.pixels.data()),g(&bmp){
  g.SetSmoothingMode(gd::SmoothingModeAntiAlias);
  g.SetTextRenderingHint(gd::TextRenderingHintAntiAliasGridFit);
 }
 void line(float x,float y,float a,float b,U c,float w=1){gd::Pen pen(Col(c),w);g.DrawLine(&pen,x,y,a,b);}
 void block(float x,float y,float w,float h,U c){gd::SolidBrush b{Col(c)};g.FillRectangle(&b,x,y,w,h);}
 void rect(float x,float y,float w,float h,U c,float width=1){gd::Pen p(Col(c),width);g.DrawRectangle(&p,x,y,w,h);}
 void grad(float x,float y,float w,float h,U a,U b,bool vertical=false){
  gd::LinearGradientBrush f(Box(x,y,w,h),Col(a),Col(b),vertical?90.f:0.f);g.FillRectangle(&f,x,y,w,h);
 }
 void dot(float x,float y,float r,U c){gd::SolidBrush b{Col(c)};g.FillEllipse(&b,x-r,y-r,2*r,2*r);}
 void ring(float x,float y,float r,U c,float w=1){gd::Pen p(Col(c),w);g.DrawEllipse(&p,x-r,y-r,2*r,2*r);}
 void shape(initializer_list<F> points,U c){gd::SolidBrush b{Col(c)};g.FillPolygon(&b,points.begin(),int(points.size()));}
 void label(const wstring &s,float x,float y,float size,U c=ivory,int style=0,float w=900,int align=0,float h=42){
  gd::Font font(style&4?&titleFont:style&2?&fixedFont:&textFont,size,(style&1)?gd::FontStyleBold:gd::FontStyleRegular,gd::UnitPixel);
  gd::SolidBrush b{Col(c)};gd::StringFormat fmt;
  fmt.SetAlignment(gd::StringAlignment(align));fmt.SetTrimming(gd::StringTrimmingEllipsisWord);
  if(h<size*2.15f)fmt.SetFormatFlags(gd::StringFormatFlagsNoWrap|gd::StringFormatFlagsNoClip);
  g.DrawString(s.c_str(),-1,&font,Box(x,y,w,h),&fmt,&b);
 }
};
