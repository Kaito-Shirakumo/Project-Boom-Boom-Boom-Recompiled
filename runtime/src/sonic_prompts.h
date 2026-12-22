#pragma once
#include "sonic_options.h"
#include <vector>
#include <cmath>
#include <cstring>

namespace sonic {
// Scaleform exports (DefineSubImage, tag 1008). Positions refer to the
// unscaled DDS, before GX2 texture scaling. Keep other atlas cells intact.
struct Cell { int x,y,w,h; const char *ps,*xb; };
constexpr Cell hud[] = {
 {547,355,31,31,"+","A"}, {580,355,31,31,"O","B"},
 {646,355,31,31,"^","Y"}, {679,355,31,31,"#","X"},
 {741,355,59,30,"R1","RB"}, {802,355,59,30,"L1","LB"},
 {514,355,31,31,"OPTIONS","MENU"}, {613,355,31,31,"CREATE","VIEW"}
};
constexpr Cell title[] = {
 {993,119,31,31,"^","Y"}, {993,86,31,31,"OPTIONS","MENU"},
 {993,53,31,31,"CREATE","VIEW"}, {990,648,32,32,"O","B"}
};
constexpr Cell menu[] = {{330,147,31,31,"^","Y"},{297,147,31,31,"CREATE","VIEW"}};

inline bool ink(const Cell& c,int family,float x,float y) {
 const char* text=family==2?c.ps:c.xb;
 float u=std::abs(x-c.w*.5f),v=std::abs(y-c.h*.5f);
 if(family==2) switch(*text) {
 case '+':return std::max(u,v)<8 && std::abs(u-v)<2;
 case 'O':if(!text[1])return std::abs(std::sqrt(u*u+v*v)-8)<1.55f;break;
 case '#':return std::abs(std::max(u,v)-7)<1.5f;
 case '^':return y>=6 && y<23 && u<=(y-6)*.57f && (y>20 || u>(y-11)*.57f);
 }
 // Small monochrome legends, rendered independent of the installed fonts.
 constexpr char letters[]="ABCEILMNOPRSTUVWXY1";
 constexpr unsigned rows[][7]={
 {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{15,16,16,16,16,16,15},
 {31,16,16,30,16,16,31},{31,4,4,4,4,4,31},{16,16,16,16,16,16,31},
 {17,27,21,21,17,17,17},{17,25,25,21,19,19,17},{14,17,17,17,17,17,14},
 {30,17,17,30,16,16,16},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},
 {31,4,4,4,4,4,4},{17,17,17,17,17,17,14},{17,17,17,17,17,10,4},
 {17,17,17,21,21,27,17},{17,17,10,4,10,17,17},{17,17,10,4,4,4,4},{4,12,4,4,4,4,14}};
 int n=int(std::strlen(text));
 float sx=std::min(2.6f,(c.w-3.f)/(6*n-1)),sy=std::min(2.6f,sx*1.6f);
 int col=int(std::floor((x-c.w*.5f)/sx+(6*n-1)*.5f)),row=int(std::floor((y-c.h*.5f)/sy+3.5f));
 if(col<0||col>=6*n||col%6==5||row<0||row>=7)return false;
 const char* glyph=std::strchr(letters,text[col/6]);
 return glyph && (rows[glyph-letters][row] & (16u>>(col%6)));
}
inline bool patch_atlas(std::vector<uint8_t>& data,unsigned w,unsigned h,int family) { return false; return false;
 if(w!=1024 || (h!=512 && h!=1024))return false;
 // Match the native circle border at independent points. The DDS loader
 // can swap red/blue, but preserves these alpha samples.
 auto match=[&](int x,int y){
  auto a=[&](int dy){return data[((y+dy)*1024+x+15)*4+3];};
  return a(0)==11 && a(1)==166 && a(2)==255 && a(27)==185 && a(30)==3;
 };
 auto paint=[&](const Cell& c){
  if(family==1)return;
  for(int y=0;y<c.h;y++)for(int x=0;x<c.w;x++){
   auto p=data.data()+((c.y+y)*1024+c.x+x)*4;
   if(!p[3])continue;
   int hits=0;
   for(int a=0;a<4;a++)for(int b=0;b<4;b++)
    hits+=ink(c,family,x+(a+.5f)/4,y+(b+.5f)/4);
   p[0]=p[1]=p[2]=uint8_t(27+hits*14);
  }
 };
 if(data.size()==w*h*4) {
  if(h==512 && match(547,355) && match(580,355) && match(679,355)){
   for(auto& c:hud)paint(c);
   return true;
  }
  if(h==1024 && match(993,119) && match(993,53) && match(993,86)){
   for(auto& c:title)paint(c);
   return true;
  }
 }
 // duplicated_views_i1 is BC3. Keep the original alpha plane and all
 // blocks outside the icon interior, including shared atlas borders.
 if(h==1024 && data.size()==w*h &&
    !std::memcmp(data.data()+16*(37*256+86),"\xfe\x84\xb7\x03",4) &&
    !std::memcmp(data.data()+16*(37*256+77),"\xfe\x08\x71\x29",4)){
  if(family!=1)for(auto& c:menu)
   for(int y=(c.y+3)&~3;y+4<=c.y+c.h;y+=4)
    for(int x=(c.x+3)&~3;x+4<=c.x+c.w;x+=4){
     auto p=data.data()+16*(y/4*256+x/4)+8;
     p[0]=p[1]=255;p[2]=0xe3;p[3]=0x18;
     for(int j=0;j<4;j++){
      unsigned row=0;
      for(int i=0;i<4;i++)if(!ink(c,family,x+i+.5f-c.x,y+j+.5f-c.y))row|=1u<<(2*i);
      p[4+j]=uint8_t(row);
     }
    }
  return true;
 }
 return false;
}
}
