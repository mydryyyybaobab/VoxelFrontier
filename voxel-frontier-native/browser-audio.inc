/* Original browser procedural SFX, generated natively as bounded SDL PCM.
 * app.js: triangle/square oscillator, exponential release, filtered footstep. */
enum { VF_AUDIO_HIT,VF_AUDIO_USE,VF_AUDIO_STEP,VF_AUDIO_SWIM };
static SDL_AudioDeviceID audio_device;
static int audio_init,game_volume=55;
static uint32_t audio_noise=1598971u;
static float hand_swing;
static double step_distance,step_x,step_z;
static int step_anchor;
static void audio_sound(int kind){
 if(game_volume<=0)return;
 if(!audio_init){
  audio_init=1;
  if(SDL_InitSubSystem(SDL_INIT_AUDIO)==0){
   SDL_AudioSpec goal={0},actual={0};
   goal.freq=48000;goal.format=AUDIO_F32SYS;goal.channels=1;goal.samples=512;
   audio_device=SDL_OpenAudioDevice(NULL,0,&goal,&actual,0);
   if(audio_device)SDL_PauseAudioDevice(audio_device,0);
  }
 }
 if(!audio_device||SDL_GetQueuedAudioSize(audio_device)>24000)return;
 float data[4600];
 int samples=kind>=VF_AUDIO_STEP?4560:4320;
 double phase=0,white=0,filtered=0,freq0=kind==VF_AUDIO_HIT?145:260;
 double a=1-exp(-6.283185307179586*(kind==VF_AUDIO_SWIM?1500:820)/48000);
 for(int i=0;i<samples;i++){
  double t=i/48000.;
  if(kind>=VF_AUDIO_STEP){
   audio_noise^=audio_noise<<13;audio_noise^=audio_noise>>17;audio_noise^=audio_noise<<5;
   white=.72*white+.28*((audio_noise>>8)*(2./16777215)-1);
   double gain=1-(double)i/samples;
   filtered+=a*(white*gain*gain-filtered);
   data[i]=(float)(game_volume*.0025*filtered);
  }else{
   double f=freq0*pow(70./freq0,fmin(1,t/.075));phase+=f/48000.;phase-=floor(phase);
   double start=game_volume*.00055,vol=start*pow(.001/start,fmin(1,t/.08));
   data[i]=(float)(vol*(kind==VF_AUDIO_HIT?1-4*fabs(phase-.5):phase<.5?1:-1));
  }
 }
 SDL_QueueAudio(audio_device,data,(uint32_t)samples*sizeof(float));
}
static void audio_walk(int walk){
 double delta=step_anchor?hypot(state.x-step_x,state.z-step_z):0;
 step_x=state.x;step_z=state.z;step_anchor=1;
 if(!walk||delta>=1){step_distance=0;return;}
 step_distance+=delta;
 if(step_distance<1.1)return;
 step_distance=fmod(step_distance,1.1);
 int b=voxel((int)floor(state.x),(int)floor(state.y+.55),(int)floor(state.z));
 audio_sound(water(b)?VF_AUDIO_SWIM:VF_AUDIO_STEP);
}
