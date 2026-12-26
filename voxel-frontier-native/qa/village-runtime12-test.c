/* Cross-platform release gate: use the same fresh-world API as the game's New
 * World menu, then compare the real vf_chunk bytes to the current Go generator. */
#define main vf_app_main
#include "../client.c"
#undef main
#include "../solo.c"
#include <assert.h>
#include <inttypes.h>

static void capture_site(const char *dir,int bio,uint32_t seed,int x,int y,int z){
 char path[2048];
 state=p;state.x=x+.5;state.y=55.5;state.z=z+.5;state.eye=1.62;state.actor_count=0;state.time=150;state.weather=VF_CLEAR;
 /* A controlled overhead camera below the altitude-58 cloud layer, so houses
  * remain visible without removing any effects or altering the blocks. */
 (void)y;user_settings[NS_LOW]=0;user_settings[NS_RANGE]=5;user_settings[NS_RES]=125;user_settings[NS_GRAPHICS]=2;view_half=tanf(101.f*.00872664625997f);zone=1;loaded=0;refill();world(0,-1.55f);
 SDL_Surface *s=SDL_CreateRGBSurfaceWithFormatFrom(frame,SW,SH,32,SW*4,SDL_PIXELFORMAT_ARGB8888);assert(s);
 int n=snprintf(path,sizeof path,"%s/village-%d-%u-%d-%d.bmp",dir,bio,(unsigned)seed,x,z);assert(n>0&&(size_t)n<sizeof path);assert(SDL_SaveBMP(s,path)==0);SDL_FreeSurface(s);
}
int main(int argc,char **argv){
 if(argc!=5)return 2;
 FILE *meta=fopen(argv[1],"r"),*raw=fopen(argv[2],"rb");assert(meta&&raw);assert(SDL_Init(SDL_INIT_VIDEO)==0);
 int sites=0,chunks=0,offers=0,bios[8][4]={{0}},shot[8]={0};char rec[4],m[VF_TEXT],path[2048];uint8_t expected[VF_CHUNK],actual[VF_CHUNK];
 for(;;){uint32_t seed;int i,j,x,y,z,bio,turn,houses,n;int k=fscanf(meta,"%3s",rec);if(k==EOF)break;
  assert(k==1&&!strcmp(rec,"V")&&fscanf(meta,"%"SCNu32" %d %d %d %d %d %d %d %d %d",&seed,&i,&j,&x,&y,&z,&bio,&turn,&houses,&n)==10);
  assert(bio>=1&&bio<=8&&turn>=0&&turn<4&&houses==8);
  assert(vf_create_classic_world(argv[3],seed,path,sizeof(path),m)&&world_gen==2&&p.seed==seed&&edit_count==0);
  SVVillage v;assert(sv_village_at(parity_world.villages,i,j,&v)&&v.x==x&&v.y==y&&v.z==z&&v.biome==bio&&v.layout==14);
  SXPlan plan=sx_plan(v);assert(plan.turn==turn&&plan.house_count==(size_t)houses);
  Place site=site_at(x,z);assert(site.valid&&site.kind==GEOVILLAGE&&site.x==x&&site.y==y&&site.z==z);
  p.x=x+.5;p.y=y+1.01;p.z=z+2.5;memset(mobs,0,sizeof mobs);resident_clear();resident_modern_sync();
  assert(resident_site.valid&&resident_site.x==x&&resident_site.y==y&&resident_site.z==z&&!mobs[2].alive);
  for(int a=0;a<2;a++){
   int role,count;assert(fscanf(meta,"%3s %d %d",rec,&role,&count)==3&&!strcmp(rec,"O"));
   assert(mobs[a].alive&&mobs[a].kind==role&&mobs[a].x==x+(a?3:-3)+.5&&mobs[a].y==y+1.01&&mobs[a].z==z+.5);
   size_t total;const LocalOffer *all=active_offers(&total);int matching=0;
   for(size_t t=0;t<total;t++)if(all[t].role==role){char id[48],cost[48],reward[48];int in,out;
    assert(fscanf(meta,"%3s %47s %47s %d %47s %d",rec,id,cost,&in,reward,&out)==6&&!strcmp(rec,"I"));
    const LocalOffer *o=all+t;assert(!strcmp(o->id,id)&&!strcmp(o->in,cost)&&o->in_n==in&&!strcmp(o->give,reward)&&o->give_n==out);matching++;offers++;
   }assert(matching==count);
  }
  for(int c=0;c<n;c++){int cx,cz;assert(fscanf(meta,"%3s %d %d",rec,&cx,&cz)==3&&!strcmp(rec,"C"));assert(fread(expected,1,sizeof expected,raw)==sizeof expected);assert(vf_chunk(cx,cz,actual));
   if(memcmp(expected,actual,sizeof expected)){size_t b=0;while(expected[b]==actual[b])b++;fprintf(stderr,"mismatch seed=%"PRIu32" biome=%d turn=%d chunk=%d,%d at local index %zu Go=%d C=%d\n",seed,bio,turn,cx,cz,b,expected[b],actual[b]);return 1;}chunks++;
  }
  if(!shot[bio-1]){capture_site(argv[4],bio,seed,x,y,z);shot[bio-1]=1;}
  /* Close/reopen reproduces generation and stored seed without migrating an
   * old save. All paths are unique disposable entries this test created. */
  assert(vf_close(m)&&vf_open_existing(path,m)&&p.seed==seed&&world_gen==2);assert(vf_close(m));
  sites++;bios[bio-1][turn]++;printf("seed %"PRIu32" biome %d turn %d at %d,%d: %d exact chunks\n",seed,bio,turn,x,z,n);fflush(stdout);
 }
 assert(fgetc(raw)==EOF);for(int b=0;b<8;b++)for(int t=0;t<4;t++)assert(bios[b][t]);
 render_workers_shutdown();SDL_Quit();fclose(meta);fclose(raw);printf("PASS: %d real villages, %d resident offers, %d complete exact chunks (%llu bytes), all biomes/facings, fresh UI-world create/reopen.\n",sites,offers,chunks,(unsigned long long)chunks*VF_CHUNK);return 0;
}
