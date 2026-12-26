#include "../solo.c"
#include <assert.h>
int main(int argc,char **argv){
 assert(argc==2);char dest[2048],temp[2048],other[2048],linkname[2048],readback[512];
 snprintf(dest,sizeof(dest),"%s/settings-v1.txt",argv[1]);
 snprintf(temp,sizeof(temp),"%s/settings-v1.txt.vfnew",argv[1]);
 snprintf(other,sizeof(other),"%s/not-prefs.txt",argv[1]);
 snprintf(linkname,sizeof(linkname),"%s/link.txt",argv[1]);
 const char *a="VFSET1 75 10 3 0 2 0 125 55 0 0 0 1\n",*b="VFSET1 80 10 3 0 2 0 125 55 0 0 0 1\n";
 size_t n=0;assert(vf_pref_write(dest,a,strlen(a))&&vf_pref_read(dest,readback,sizeof(readback),&n)&&n==strlen(a)&&!memcmp(a,readback,n));
 assert(vf_pref_write(dest,b,strlen(b))&&vf_pref_read(dest,readback,sizeof(readback),&n)&&!memcmp(b,readback,n));
 FILE *f=fopen(temp,"wb");assert(f);fputs("sentinel",f);fclose(f);
 assert(!vf_pref_write(dest,a,strlen(a))&&vf_pref_read(dest,readback,sizeof(readback),&n)&&!memcmp(b,readback,n));
 f=fopen(temp,"rb");assert(f);assert(fread(readback,1,8,f)==8&&!memcmp(readback,"sentinel",8));fclose(f);
 f=fopen(other,"wb");assert(f);fputs("unrelated",f);fclose(f);
 assert(!vf_pref_write(other,a,strlen(a)));
#ifndef _WIN32
 assert(symlink(other,linkname)==0);assert(!vf_pref_write(linkname,a,strlen(a))&&!vf_pref_read(linkname,readback,sizeof(readback),&n));
#endif
 f=fopen(other,"rb");assert(f);assert(fread(readback,1,9,f)==9&&!memcmp(readback,"unrelated",9));fclose(f);
 puts("Preferences guarded IO: atomic write/replace, occupied staging refused, unrelated file and symlink untouched.");
}
