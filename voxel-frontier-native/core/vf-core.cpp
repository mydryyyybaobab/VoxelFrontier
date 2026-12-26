/* Native 1.2 C++20 engine subsystem migration. Rendering math and gameplay
 * data retain their 1.1 meanings. This module owns scheduling, cache
 * generation and bloom. No C++ exception crosses the stable C ABI. */
#include "../vf-core-api.h"
#include <SDL.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <climits>
#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <span>
#include <thread>
namespace {
constexpr int max_workers=3;
struct Job {
 VFCoreRows rows;
 const void *context;
 int height;
 std::atomic<int> next{0};
 void run() noexcept {
  for(;;){int row=next.fetch_add(8,std::memory_order_relaxed);if(row>=height)return;
   rows(context,row,std::min(row+8,height));}
 }
};
class RenderPool final {
 std::array<std::thread,max_workers> workers_{};
 std::mutex mutex_;
 std::condition_variable start_,done_;
 Job *job_=nullptr;
 unsigned long long epoch_=0;
 int count_=0,active_=0,pending_=0;
 bool initialized_=false,stopping_=false;
 void worker(int index) noexcept {
  std::unique_lock lock(mutex_);
  unsigned long long seen=0;
  for(;;){
   start_.wait(lock,[&]{return stopping_||epoch_!=seen;});
   if(stopping_)return;
   seen=epoch_;
   if(index>=active_)continue;
   Job *current=job_;
   lock.unlock();current->run();lock.lock();
   if(--pending_==0)done_.notify_one();
  }
 }
 void ensure() noexcept {
  if(initialized_)return;
  initialized_=true;
#ifdef __ANDROID__
  constexpr int cap=2;
#else
  constexpr int cap=max_workers;
#endif
  const int wanted=std::clamp(SDL_GetCPUCount()-1,0,cap);
  for(int i=0;i<wanted;i++){
   /* std::thread creation failure preserves the workers already created. */
   try{workers_[i]=std::thread([this,i]{worker(i);});++count_;}
   catch(...){break;}
  }
 }
public:
 RenderPool()=default;
 RenderPool(const RenderPool &)=delete;
 RenderPool &operator=(const RenderPool &)=delete;
 ~RenderPool(){shutdown();}
 int run(VFCoreRows rows,const void *context,int width,int height,int override_count){
  if(override_count==1||width*height<24000){rows(context,0,height);return count_;}
  ensure();const int active=override_count>1?std::min(count_,override_count-1):count_;
  if(!active){rows(context,0,height);return count_;}
  Job job{rows,context,height};
  {
   std::lock_guard lock(mutex_);
   job_=&job;active_=pending_=active;++epoch_;
  }
  start_.notify_all();job.run();
  {
   std::unique_lock lock(mutex_);
   done_.wait(lock,[&]{return pending_==0;});
   job_=nullptr;active_=0;
  }
  return count_;
 }
 void shutdown() noexcept {
  {std::lock_guard lock(mutex_);stopping_=true;}
  start_.notify_all();
  for(int i=0;i<count_;i++)if(workers_[i].joinable())workers_[i].join();
  count_=active_=pending_=0;epoch_=0;job_=nullptr;initialized_=stopping_=false;
 }
};
RenderPool &pool(){static RenderPool instance;return instance;}
constexpr int max_span=176,levels=64;
constexpr size_t max_lamps=160;
constexpr bool solid_for_height(unsigned b) noexcept {
 return b&&b!=16&&!(b>=38&&b<=44)&&b!=45&&b!=55&&!(b>=30&&b<=37);
}
constexpr bool emissive(unsigned b) noexcept {return b==45||b==55;}
class CacheSweep final {
 std::span<const uint8_t> voxels_;
 std::span<uint8_t> heights_;
 std::span<VFCoreLamp> lamps_;
 std::array<uint8_t,max_span*max_span> columns_{};
 int span_,lo_,hi_,minx_,minz_;
 size_t index(int x,int y,int z) const noexcept{return (static_cast<size_t>(y)*span_+z)*span_+x;}
public:
 CacheSweep(std::span<const uint8_t> voxels,std::span<uint8_t> heights,std::span<VFCoreLamp> lamps,int span,int lo,int hi,int minx,int minz) noexcept:
  voxels_(voxels),heights_(heights),lamps_(lamps),span_(span),lo_(lo),hi_(hi),minx_(minx),minz_(minz){}
 int run() noexcept {
  std::fill(heights_.begin(),heights_.end(),uint8_t{0});
  for(int y=0;y<levels;y++)for(int z=lo_;z<hi_;z++){
   auto row=voxels_.subspan(index(0,y,z),span_);
   auto top=heights_.subspan(static_cast<size_t>(z)*span_,span_);
   auto lit=std::span(columns_).subspan(static_cast<size_t>(z)*span_,span_);
   for(int x=lo_;x<hi_;x++){
    const unsigned b=row[x];if(solid_for_height(b))top[x]=static_cast<uint8_t>(y);if(emissive(b))lit[x]=1;
   }
  }
  size_t count=0;
  for(int z=lo_;z<hi_&&count<lamps_.size();z++)for(int x=lo_;x<hi_&&count<lamps_.size();x++)if(columns_[static_cast<size_t>(z)*span_+x])
   for(int y=0;y<levels&&count<lamps_.size();y++){
    const int b=voxels_[index(x,y,z)];if(emissive(b))lamps_[count++]={minx_+x,y,minz_+z,b};
   }
  return static_cast<int>(count);
 }
};
constexpr int max_bloom_width=1024,max_bloom_height=512;
class BloomPass final {
 std::array<uint8_t,(max_bloom_width/4)*(max_bloom_height/4)> glow_{},blur_{};
public:
 void run(std::span<uint32_t> frame,int width,int height) noexcept {
  const int bw=(width+3)/4,bh=(height+3)/4;
  for(int y=0;y<bh;y++)for(int x=0;x<bw;x++){
   unsigned best=0;
   for(int j=0;j<4&&y*4+j<height;j++)for(int i=0;i<4&&x*4+i<width;i++){
    const uint32_t c=frame[(y*4+j)*width+x*4+i];unsigned r=c>>16&255,g=c>>8&255,b=c&255;
    unsigned l=(r*3+g*6+b)/10,peak=std::max({r,g,b});
    const unsigned value=peak>218&&l>152?std::min(64u,(peak-218)*2+(l-152)/4):0;
    best=std::max(best,value);
   }
   glow_[y*bw+x]=static_cast<uint8_t>(best);
  }
  for(int y=0;y<bh;y++)for(int x=0;x<bw;x++){
   unsigned sum=0;for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){
    int xx=std::clamp(x+i,0,bw-1),yy=std::clamp(y+j,0,bh-1);
    sum+=glow_[yy*bw+xx]*(i==0?2:1)*(j==0?2:1);
   }
   blur_[y*bw+x]=static_cast<uint8_t>(sum/16);
  }
  for(int y=0;y<height;y++)for(int x=0;x<width;x++){
   unsigned bx=x/4,by=y/4,nx=std::min(bx+1,static_cast<unsigned>(bw-1)),ny=std::min(by+1,static_cast<unsigned>(bh-1));
   unsigned tx=x%4,ty=y%4;
   unsigned a=blur_[by*bw+bx]*(4-tx)+blur_[by*bw+nx]*tx,b=blur_[ny*bw+bx]*(4-tx)+blur_[ny*bw+nx]*tx;
   unsigned add=((a*(4-ty)+b*ty)/16)/3;
   if(!add)continue;
   uint32_t c=frame[y*width+x];unsigned r=std::min(255u,(c>>16&255)+add),g=std::min(255u,(c>>8&255)+add),bl=std::min(255u,(c&255)+add);
   frame[y*width+x]=0xff000000u|(r<<16)|(g<<8)|bl;
  }
 }
};
} // namespace
extern "C" int vf_core_render_rows(VFCoreRows rows,const void *context,int width,int height,int thread_override) {
 if(!rows||width<=0||height<=0||width>8192||height>8192)return 0;
 return pool().run(rows,context,width,height,thread_override);
}
extern "C" void vf_core_render_shutdown(void) {pool().shutdown();}
extern "C" int vf_core_scan_cache(const uint8_t *map,size_t map_len,int span,int lo,int hi,int minx,int minz,
 uint8_t *upper,size_t upper_len,VFCoreLamp *lamps,size_t lamp_cap){
 if(!map||!upper||!lamps||span<=0||span>max_span||lo<0||hi<lo||hi>span||minx>INT_MAX-span||minz>INT_MAX-span)return -1;
 const size_t area=static_cast<size_t>(span)*span;
 if(map_len<area*levels||upper_len<area)return -1;
 CacheSweep sweep({map,area*levels},{upper,area},{lamps,std::min(lamp_cap,max_lamps)},span,lo,hi,minx,minz);
 return sweep.run();
}
extern "C" int vf_core_cinema_bloom(uint32_t *frame,size_t pixels,int width,int height){
 if(!frame||width<=0||height<=0||width>max_bloom_width||height>max_bloom_height)return 0;
 const size_t n=static_cast<size_t>(width)*height;if(pixels<n)return 0;
 BloomPass pass;pass.run({frame,n},width,height);return 1;
}
