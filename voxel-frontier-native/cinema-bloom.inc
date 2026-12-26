#ifdef VF_CPP_CORE
static void cinema_bloom(void){(void)vf_core_cinema_bloom(frame,SW*SH,SW,SH);}
#else
/* Optional quarter-size soft bloom. Pixel art stays sharp; this only adds a
 * small halo from bright warm/cool highlights, before HUD composition. */
static void cinema_bloom(void){
 enum { BW=(SW+3)/4,BH=(SH+3)/4 };
 static uint8_t glow[BH*BW],blur[BH*BW];
 for(int y=0;y<BH;y++)for(int x=0;x<BW;x++){
  unsigned best=0;
  for(int j=0;j<4&&y*4+j<SH;j++)for(int i=0;i<4&&x*4+i<SW;i++){
   uint32_t c=frame[(y*4+j)*SW+x*4+i];unsigned r=c>>16&255,g=c>>8&255,b=c&255;
   unsigned l=(r*3+g*6+b)/10;unsigned peak=SDL_max(r,SDL_max(g,b));
   unsigned value=peak>218&&l>152?SDL_min(64,(peak-218)*2+(l-152)/4):0;
   if(value>best)best=value;
  }
  glow[y*BW+x]=(uint8_t)best;
 }
 for(int y=0;y<BH;y++)for(int x=0;x<BW;x++){
  unsigned sum=0;for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){
   int xx=SDL_clamp(x+i,0,BW-1),yy=SDL_clamp(y+j,0,BH-1);
   sum+=glow[yy*BW+xx]*(i==0?2:1)*(j==0?2:1);
  }
  blur[y*BW+x]=(uint8_t)(sum/16);
 }
 for(int y=0;y<SH;y++)for(int x=0;x<SW;x++){
  unsigned bx=x/4,by=y/4,nx=SDL_min(bx+1,BW-1),ny=SDL_min(by+1,BH-1);
  unsigned tx=x%4,ty=y%4;
  unsigned a=blur[by*BW+bx]*(4-tx)+blur[by*BW+nx]*tx,b=blur[ny*BW+bx]*(4-tx)+blur[ny*BW+nx]*tx;
  unsigned add=((a*(4-ty)+b*ty)/16)/3;
  if(!add)continue;
  uint32_t c=frame[y*SW+x];unsigned r=SDL_min(255,(c>>16&255)+add),g=SDL_min(255,(c>>8&255)+add),bl=SDL_min(255,(c&255)+add);
  frame[y*SW+x]=0xff000000u|(r<<16)|(g<<8)|bl;
 }
}

#endif
