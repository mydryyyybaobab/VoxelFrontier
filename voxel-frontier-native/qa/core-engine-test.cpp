#include "../vf-core-api.h"
#include <SDL.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
namespace {
constexpr int SW=480,SH=270;
static uint32_t frame[SW*SH];
#include "../cinema-bloom.inc"
struct RowsFixture {std::array<std::atomic<int>,270> count{};};
void visit(const void *ctx,int begin,int end){
 auto &fixture=*const_cast<RowsFixture *>(static_cast<const RowsFixture *>(ctx));
 assert(begin>=0&&end<=270&&begin<end);
 for(int i=begin;i<end;i++)fixture.count[i].fetch_add(1,std::memory_order_relaxed);
}
void test_rows(){
 int max_used=0;
 for(int cycle=0;cycle<6;cycle++){
  for(int mode=0;mode<5;mode++)for(int round=0;round<16;round++){
   RowsFixture fixture;
   int workers=vf_core_render_rows(visit,&fixture,480,270,mode);assert(workers>=0&&workers<=3);max_used=std::max(max_used,workers);
   for(auto &value:fixture.count)assert(value.load()==1);
  }
  vf_core_render_shutdown();
 }
 RowsFixture fixture;assert(vf_core_render_rows(visit,&fixture,0,270,0)==0);
 for(auto &value:fixture.count)assert(value.load()==0);
 printf("Renderer: 480 completed frames, all 129600 row visits exact; max workers=%d; repeated shutdown/restart OK.\n",max_used);
}
void test_cache(){
 constexpr int span=176,area=span*span;std::vector<uint8_t> vox(area*64),height(area),expected(area);
 std::array<VFCoreLamp,160> lamps{},ref{};uint32_t rand=0x9a8b7c63;
 for(auto &b:vox){rand=rand*1664525u+1013904223u;b=static_cast<uint8_t>((rand>>24)%82);}
 for(int radius=0;radius<=5;radius++){
  int lo=(5-radius)*16,hi=(6+radius)*16;std::fill(expected.begin(),expected.end(),0);int n=0;
  for(int z=lo;z<hi;z++)for(int x=lo;x<hi;x++)for(int y=0;y<64;y++){
   int b=vox[(y*span+z)*span+x];
   if(b&&b!=16&&!(b>=38&&b<=44)&&b!=45&&b!=55&&!(b>=30&&b<=37))expected[z*span+x]=static_cast<uint8_t>(y);
   if((b==45||b==55)&&n<160)ref[n++]={-211+x,y,-351+z,b};
  }
  int count=vf_core_scan_cache(vox.data(),vox.size(),span,lo,hi,-211,-351,height.data(),height.size(),lamps.data(),lamps.size());
  assert(count==n&&height==expected);
  for(int i=0;i<n;i++)assert(lamps[i].x==ref[i].x&&lamps[i].y==ref[i].y&&lamps[i].z==ref[i].z&&lamps[i].b==ref[i].b);
 }
 assert(vf_core_scan_cache(vox.data(),1,span,0,span,0,0,height.data(),height.size(),lamps.data(),lamps.size())<0);
 printf("Cache: 6 radii incl full 176x176x64, exact original heights and stable first 160 lamps. Invalid input rejected.\n");
}
void test_bloom(){
 std::array<uint32_t,SW*SH> cpp{};uint32_t rand=0x1029384;
 for(int i=0;i<8;i++){
  for(size_t p=0;p<cpp.size();p++){rand=rand*1664525u+1013904223u;cpp[p]=frame[p]=0xff000000u|(rand&0xffffffu);}
  cinema_bloom();assert(vf_core_cinema_bloom(cpp.data(),cpp.size(),SW,SH));assert(!memcmp(cpp.data(),frame,sizeof(frame)));
 }
 assert(!vf_core_cinema_bloom(cpp.data(),1,SW,SH));assert(!vf_core_cinema_bloom(cpp.data(),cpp.size(),-1,SH));
 printf("Bloom: 8 x 129600 random pixels exact original implementation; bounds rejected.\n");
}
} // namespace
int main(){test_rows();test_cache();test_bloom();return 0;}
