#pragma once
#include "world.h"
// Jill's bound files and fixed inspection messages from the US resources.
// No other hero inherits these pages through the item box.
inline bool fieldDocument(int id){return id==134||id==155||id==160;}
inline bool personalFile(int id){return id==131||id==132||fieldDocument(id);}
struct Details{
 struct Leaf{fs::path file;int width,height;};
 map<int,vector<Leaf>> files;
 map<pair<int,int>,vector<wstring>> checks;
 int pageCount(int id)const{auto it=files.find(id);return it==files.end()?0:int(it->second.size());}
 const vector<wstring>* line(int room,int pc)const{
  auto it=checks.find({room,pc});return it==checks.end()?nullptr:&it->second;
 }
 static wstring decode(const string&bytes){
  int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes.data(),int(bytes.size()),nullptr,0);
  if(!n)return {};
  wstring value(size_t(n),L' ');
  MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes.data(),int(bytes.size()),value.data(),n);
  return value;
 }
 void load(){
  auto dir=dataDir/"details";ifstream pageIndex(dir/"file_pages.tsv"),messages(dir/"checks.tsv");
  string text;int room=0,pc=0;
  while(getline(messages,text)){
   istringstream row(text);
   if(!(row>>room>>pc)||row.get()!='\t')continue;
   string bytes;getline(row,bytes);auto s=decode(bytes);
   for(size_t p=0;(p=s.find(L"<br>",p))!=wstring::npos;)s.replace(p,4,L"\n");
   // Preserve the supplied line breaks, with three lines per message panel.
   wistringstream stream(s);wstring line,chunk;int count=0;
   while(getline(stream,line)){
    if(line.empty())continue;
    if(count==((room==0x108&&pc==1488)?2:3)||chunk.size()+line.size()>170){checks[{room,pc}].push_back(chunk);chunk.clear();count=0;}
    if(count++)chunk+=L'\n';chunk+=line;
   }
   if(!chunk.empty())checks[{room,pc}].push_back(chunk);
  }
  while(getline(pageIndex,text)){
   int item,index,width,height;string name;istringstream row(text);
   if(!(row>>item>>index>>name>>width>>height))continue;
   if(item==133)item=131;else if(item==161)item=132;
   if(!personalFile(item)||index!=pageCount(item)||name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_./-")!=string::npos||
      name.find("..")!=string::npos||name[0]=='/'||!name.ends_with(".bmp")||width<=0||width>2048||height<=0||height>2048)
    throw runtime_error("File index");
   auto path=dir/name;if(!fs::is_regular_file(path))throw runtime_error("Missing file page");
   files[item].push_back({path,width,height});
  }
 }
};
inline Details details;