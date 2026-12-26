/* Proportional, antialiased portable HUD text; ordinary inventory uses the
 * original bitmap font until its layout is replaced. */
#include "hud-font-data.h"
enum { HF_TINY,HF_BOLD,HF_TITLE,HF_BODY };
static SDL_Texture *hud_atlas[HUD_FONT_FACES];
static SDL_Renderer *hud_font_owner;
static unsigned hud_next_code(const unsigned char **p){
 unsigned a=*(*p)++;
 if(a>=0xc2&&a<=0xdf&&(**p&0xc0)==0x80)a=((a&31)<<6)|(*(*p)++&63);
 else if(a>=0xe0&&a<=0xef&&(**p&0xc0)==0x80&&((*p)[1]&0xc0)==0x80){
  unsigned b=*(*p)++,c=*(*p)++;a=((a&15)<<12)|((b&63)<<6)|(c&63);
 }else if(a>=128){while((**p&0xc0)==0x80)(*p)++;a='?';}
 return a;
}
static int hud_font_index(unsigned g){
 if(g>=32&&g<127)return (int)g-32;
 if(g>=0x400&&g<0x460)return 95+(int)g-0x400;
 for(int i=191;i<HUD_FONT_COUNT;i++)if(hud_codes[i]==g)return i;
 return '?' -32;
}
static int hud_measure(const char *s,int face){
 int adv=0;const unsigned char *p=(const unsigned char *)s;
 while(*p)adv+=hud_advances[face][hud_font_index(hud_next_code(&p))];
 return (adv+63)/64;
}
static void hud_text(int x,int y,const char *s,uint32_t color,int face){
 if(hud_font_owner!=ren){memset(hud_atlas,0,sizeof(hud_atlas));hud_font_owner=ren;}
 if(!hud_atlas[face]){
  int w=HUD_FONT_CELL*HUD_FONT_COLS,h=HUD_FONT_CELL*HUD_FONT_ROWS;
  uint32_t *pix=malloc((size_t)w*h*sizeof(*pix));
  if(!pix)return;
  for(int i=0;i<w*h;i++)pix[i]=UINT32_C(0xffffff)|((uint32_t)hud_alphas[face][i]<<24);
  SDL_Texture *t=SDL_CreateTexture(ren,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STATIC,w,h);
  if(t){SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);if(SDL_UpdateTexture(t,NULL,pix,w*4)!=0){SDL_DestroyTexture(t);t=NULL;}}
  free(pix);hud_atlas[face]=t;
 }
 SDL_Texture *t=hud_atlas[face];
 if(!t){label(x,y,s,color,1,80);return;}
 SDL_SetTextureColorMod(t,color>>16&255,color>>8&255,color&255);
 SDL_SetTextureAlphaMod(t,color>>24);
 int adv=0;const unsigned char *p=(const unsigned char *)s;
 while(*p){
  int index=hud_font_index(hud_next_code(&p));
  SDL_Rect from={(index%HUD_FONT_COLS)*HUD_FONT_CELL,(index/HUD_FONT_COLS)*HUD_FONT_CELL,HUD_FONT_CELL,HUD_FONT_CELL};
  SDL_Rect to={x+(adv+32)/64-1,y,HUD_FONT_CELL,HUD_FONT_CELL};
  SDL_RenderCopy(ren,t,&from,&to);adv+=hud_advances[face][index];
 }
}
