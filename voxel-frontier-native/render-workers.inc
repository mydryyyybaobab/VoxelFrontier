#ifdef VF_CPP_CORE
static int render_workers_count,render_thread_override;
static void render_rows_bridge(const void *ctx,int begin,int end){render_rows((const VFRenderJob *)ctx,begin,end);}
static void render_parallel(const VFRenderJob *job){render_workers_count=vf_core_render_rows(render_rows_bridge,job,job->sw,job->sh,render_thread_override);}
static void render_workers_shutdown(void){vf_core_render_shutdown();render_workers_count=0;}
#else
/* CPU material shader workers. Each immutable job renders disjoint scanlines.
 * The owning thread prepares all global read-only scene data and waits for every
 * worker before advancing simulation or invoking SDL graphics APIs. */
#ifndef VF_VITA
enum { VF_RENDER_WORKERS=3 };
typedef struct {const VFRenderJob *job;SDL_atomic_t next_row;} VFRenderQueue;
static void render_queue(VFRenderQueue *q){
 for(;;){int row=SDL_AtomicAdd(&q->next_row,8);if(row>=q->job->sh)break;render_rows(q->job,row,SDL_min(row+8,q->job->sh));}
}
typedef struct {
 SDL_Thread *thread; SDL_sem *start,*done;
 VFRenderQueue *queue;
 int stop;
} VFRenderWorker;
static VFRenderWorker render_workers[VF_RENDER_WORKERS];
static int render_workers_count,render_workers_initialized;
/* 0 chooses a bounded hardware-based limit. Tests can force serial rendering. */
static int render_thread_override;
static int render_worker_main(void *ptr){
 VFRenderWorker *w=ptr;
 for(;;){
  if(SDL_SemWait(w->start)!=0)return 1;
  if(w->stop)break;
  render_queue(w->queue);
  SDL_SemPost(w->done);
 }
 return 0;
}
static void render_workers_shutdown(void){
 for(int i=0;i<render_workers_count;i++){
  VFRenderWorker *w=render_workers+i;w->stop=1;SDL_SemPost(w->start);SDL_WaitThread(w->thread,NULL);
  SDL_DestroySemaphore(w->start);SDL_DestroySemaphore(w->done);*w=(VFRenderWorker){0};
 }
 render_workers_count=0;render_workers_initialized=0;
}
static void render_workers_init(void){
 if(render_workers_initialized)return;
 render_workers_initialized=1;
 int cap=VF_RENDER_WORKERS;
#ifdef __ANDROID__
 cap=2; /* keep one cluster available for OS/network, cap thermal load */
#endif
 int count=SDL_min(cap,SDL_max(0,SDL_GetCPUCount()-1));
 if(atexit(render_workers_shutdown)!=0)return;
 for(int i=0;i<count;i++){
  VFRenderWorker *w=render_workers+i;
  w->start=SDL_CreateSemaphore(0);w->done=SDL_CreateSemaphore(0);
  if(w->start&&w->done)w->thread=SDL_CreateThread(render_worker_main,"vf-shader",w);
  if(!w->thread){if(w->start)SDL_DestroySemaphore(w->start);if(w->done)SDL_DestroySemaphore(w->done);*w=(VFRenderWorker){0};break;}
  render_workers_count++;
 }
}
static void render_parallel(const VFRenderJob *job){
 if(render_thread_override==1||job->sw*job->sh<24000){render_rows(job,0,job->sh);return;}
 render_workers_init();int count=render_workers_count;
 if(render_thread_override>1)count=SDL_min(count,render_thread_override-1);
 if(count==0){render_rows(job,0,job->sh);return;}
 VFRenderQueue queue={.job=job};SDL_AtomicSet(&queue.next_row,0);
 for(int i=0;i<count;i++){
  VFRenderWorker *w=render_workers+i;w->queue=&queue;
  SDL_SemPost(w->start);
 }
 render_queue(&queue);
 for(int i=0;i<count;i++)SDL_SemWait(render_workers[i].done);
}
#else
static void render_workers_shutdown(void){}
static void render_parallel(const VFRenderJob *job){render_rows(job,0,job->sh);}
#endif

#endif
