#pragma once
#include "events.h"
#include <bcrypt.h>
#pragma comment(lib,"bcrypt.lib")

inline string sum256(Bytes b){
 array<Byte,32> bytes{};BCRYPT_ALG_HANDLE alg=nullptr;
 if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return "";
 auto result=BCryptHash(alg,nullptr,0,const_cast<Byte*>(b.data()),ULONG(b.size()),bytes.data(),ULONG(bytes.size()));
 BCryptCloseAlgorithmProvider(alg,0);if(result<0)return "";
 ostringstream s;for(Byte v:bytes)s<<hex<<setfill('0')<<setw(2)<<int(v);return s.str();
}
struct WebPCodec {
 using Info=int(__cdecl*)(const Byte*,size_t,int*,int*);
 using Decode=Byte*(__cdecl*)(const Byte*,size_t,Byte*,size_t,int);
 HMODULE dll=nullptr;Info info=nullptr;Decode decode=nullptr;
 void load(){
  if(dll&&info&&decode)return;
  auto path=fs::absolute(install/"codecs"/"libwebpdecoder-3.dll");
  if(sum256(readAll(path))!="aaa6b8262d282fd6f0631b83ce6b1a742ffc485246338dceb32c83817c1e40c0")throw runtime_error("WebP decoder checksum");
  dll=LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
  if(!dll)throw runtime_error("WebP decoder unavailable");
  info=reinterpret_cast<Info>(GetProcAddress(dll,"WebPGetInfo"));
  decode=reinterpret_cast<Decode>(GetProcAddress(dll,"WebPDecodeBGRAInto"));
  if(!info||!decode){FreeLibrary(dll);dll=nullptr;throw runtime_error("WebP decoder API");}
 }
 ~WebPCodec(){if(dll)FreeLibrary(dll);}
};
struct HighRes {
 WebPCodec webp;
 struct Layer{string file;int width,height;string hash;};
 struct Entry{string profile,id,source;Layer albedo{},mask{};int palette=0;};
 map<string,Entry> views,models;
 map<string,string> profiles;
 static bool profile(const string&v){
  return v=="RE2/SHDP/2.0-hotfix"||v=="RE2/TeamX/20220716"||v=="RE3/SHDP/2.0"||v=="RE3/TeamX/20220716";
 }
 ofstream log;
 void init(fs::path logpath){
  log.open(logpath);
  for(auto game:{"RE2","RE3"}){
   vector<string> available;
   for(auto pack:{"TeamX/20220716",game==string("RE2")?"SHDP/2.0-hotfix":"SHDP/2.0"}){
    string id=string(game)+"/"+pack;
    if(fs::is_directory(install/"Packs"/id))available.push_back(id);
   }
   if(available.size()==1)profiles[game]=available[0];
   else log<<game<<"\tHD=1\t"<<(available.empty()?"no installed package":"choose profile explicitly")<<"\n";
  }
  ifstream f(install/"hd.tsv");string line;
  while(getline(f,line)){
   istringstream row(line);string kind;
   Entry e{};
   if(!(row>>kind>>e.profile)||!profile(e.profile))continue;
   if(kind=="select"){profiles[e.profile.substr(0,3)]=e.profile;continue;}
   auto layer=[&](Layer&a){return bool(row>>a.file>>a.width>>a.height>>a.hash);};
   if(!(row>>e.id>>e.source)||!layer(e.albedo))continue;
   auto key=e.profile+"/"+e.id;
   if(kind=="view"&&layer(e.mask)&&e.source=="PS1-US")views[key]=e;
   if(kind=="skin"&&row>>e.palette&&e.source=="PS1-US")models[key]=e;
  }
 }
 vector<U> image(const Entry&e,const Layer&layer,int w,int h){
  auto path=install;
  string full="Packs/"+e.profile+"/"+layer.file;
  if(layer.file.empty()||layer.file[0]=='/'||layer.file.find("..")!=string::npos||layer.file.find_first_of("\\:")!=string::npos||
    (!layer.file.ends_with(".webp")&&!layer.file.ends_with(".JPG")))throw runtime_error("invalid path");
  istringstream names(full);string part;
  while(getline(names,part,'/')){
   if(part.empty()||part==".")throw runtime_error("invalid component");
   path/=part;WIN32_FIND_DATAW d{};
   HANDLE hFind=FindFirstFileW(path.c_str(),&d);
   if(hFind==INVALID_HANDLE_VALUE)throw runtime_error("missing layer");
   FindClose(hFind);
   if(d.cFileName!=path.filename().wstring()||(d.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))throw runtime_error("path case or redirected path");
  }
  auto bytes=readAll(path);
  if(layer.hash.size()!=64||sum256(bytes)!=layer.hash)throw runtime_error("file hash mismatch");
  ComPtr<IWICImagingFactory> f;ComPtr<IWICBitmapDecoder> decoder;ComPtr<IWICBitmapFrameDecode> frame;
  ComPtr<IWICBitmapScaler> scale;ComPtr<IWICFormatConverter> convert;UINT ww=0,hh=0;
  auto chk=[](HRESULT r){if(FAILED(r))throw runtime_error("WIC decode failed");};
  chk(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&f)));
  ComPtr<IWICBitmapSource> source;vector<Byte> bgra;
  if(layer.file.ends_with(".webp")){
   webp.load();int iw=0,ih=0;
   if(!webp.info(bytes.data(),bytes.size(),&iw,&ih)||iw!=layer.width||ih!=layer.height||
      iw<1||ih<1||iw>16384||ih>16384||size_t(iw)*ih>67108864)throw runtime_error("WebP dimensions");
   bgra.resize(size_t(iw)*ih*4);
   if(!webp.decode(bytes.data(),bytes.size(),bgra.data(),bgra.size(),iw*4))throw runtime_error("WebP decode failed");
   ComPtr<IWICBitmap> bm;
   chk(f->CreateBitmapFromMemory(iw,ih,GUID_WICPixelFormat32bppBGRA,iw*4,UINT(bgra.size()),bgra.data(),&bm));
   chk(bm.As(&source));
  }else{
   ComPtr<IWICStream> stream;chk(f->CreateStream(&stream));chk(stream->InitializeFromMemory(bytes.data(),DWORD(bytes.size())));
   chk(f->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnLoad,&decoder));
   chk(decoder->GetFrame(0,&frame));chk(frame.As(&source));
  }
  chk(source->GetSize(&ww,&hh));
  if(int(ww)!=layer.width||int(hh)!=layer.height||!ww||!hh||ww>16384||hh>16384)throw runtime_error("size mismatch");
  chk(f->CreateBitmapScaler(&scale));chk(scale->Initialize(source.Get(),w,h,WICBitmapInterpolationModeFant));
  chk(f->CreateFormatConverter(&convert));
  chk(convert->Initialize(scale.Get(),GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
  vector<U> out(size_t(w)*h);chk(convert->CopyPixels(nullptr,w*4,UINT(out.size()*4),(BYTE*)out.data()));return out;
 }
 void skin(int model,const string&id,const string&game){
  auto it=models.find(profiles[game]+"/"+id);if(it==models.end()||!assets.models.contains(model))return;
  auto&e=it->second;auto&b=e.albedo;
  try{
   if(!(b.file.starts_with("hires/skin/")||b.file.starts_with(game=="RE3"?"hires/skin0/":"hires/skin2/"))||e.palette<0||e.palette>2||int64_t(b.width)*2!=int64_t(b.height)*3)throw runtime_error("material UV layout");
   auto pixels=image(e,b,1536,1024);auto&m=assets.models.at(model);
   m.mw=1536;m.mh=1024;m.mpal=e.palette*256;m.material.swap(pixels);log<<id<<"\t"<<e.profile<<'/'<<b.file<<"\n";
  }catch(const exception&x){log<<id<<"\tbase\t"<<x.what()<<'\n';}
 }
 void view(Pic&p){
  string id=sceneId(p.physical,p.cut),game=donor(p.physical),profileId=profiles[game];
  log<<id<<'\t'<<game<<"\tHD=1\t";
  auto it=views.find(profileId+"/"+id);
  if(it==views.end()){log<<"base\tno verified binding\n";return;}
  auto&e=it->second;
  try{
   auto b=e.albedo;
   if(!b.file.starts_with("hires/bgd/")||int64_t(b.width)*3!=int64_t(b.height)*4)throw runtime_error("projection or layer directory");
   auto pixels=image(e,b,W,H);vector<float> depth=p.depth;
   if(!p.mask.empty()){
    auto m=e.mask;
    if(!(game=="RE2"?m.file.starts_with("hires/mask/"):m.file.starts_with("hires/mask0/")||m.file.starts_with("hires/mask1/")))throw runtime_error("required mask missing");
    // Match the complete atlas to this donor TIM, including cropped pages.
    // Apply each donor fragment at its own coordinates and depth. Never stretch an atlas over the camera.
    const auto [start,stride,rows]=p.maskLayout();
    if(!m.file.ends_with(".webp")||rows<=0||int64_t(m.width)*rows!=int64_t(m.height)*stride)throw runtime_error("mask layout");
    auto mask=image(e,m,stride,rows);depth.assign(depth.size(),999999.f);
    Read groups{offset(p.rdt,p.off)};int count=groups.u();groups.u();Read parts{offset(p.rdt,p.off+4+8*count)};
    for(int g=0;g<count;g++){
     int n=groups.u();groups.u();int ox=int(groups.h()),oy=int(groups.h());
     while(n--){
      int u=parts.b(),v=parts.b(),x=parts.b()+ox,y=parts.b()+oy,dep=parts.u(),sz=parts.u(),w=sz,h=sz;
      if(!w){w=parts.u();h=parts.u();}
      for(int j=0;j<h;j++)for(int i=0;i<w;i++){
       if(x+i<0||x+i>=320||y+j<0||y+j>=240||v+j>=rows||u+i>=stride)continue;
       auto color=mask[(v+j)*stride+u+i];if((color>>24)<128)continue;
       int k=(y+j)*320+x+i;if(dep<1022)depth[k]=min(depth[k],float(dep*32));
      }
     }
    }
   }else if(e.mask.file!="-")throw runtime_error("unexpected mask");
   p.image.swap(pixels);p.depth.swap(depth);log<<e.profile<<'/'<<b.file<<'\t'<<e.mask.file<<'\n';
  }catch(const exception&x){log<<"base\t"<<x.what()<<'\n';}
 }
};
inline HighRes hd;
