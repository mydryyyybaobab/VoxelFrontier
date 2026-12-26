#define _GNU_SOURCE 1
#define VF_ANDROID_PRIVATE_DIR_TEST 1
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <string.h>
#include <stdio.h>
static int rename_mode,deny_link,sync_mode,link_calls,rename_calls;
static int injected_rename(int a,const char *from,int b,const char *to,unsigned flags){
 ++rename_calls;assert(flags==1);
 if(rename_mode==1){errno=ENOSYS;return -1;}
 if(rename_mode==2){errno=EACCES;return -1;}
 if(rename_mode==3){int fd=openat(b,to,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);assert(fd>=0&&write(fd,"RACE",4)==4);close(fd);}
 return (int)syscall(SYS_renameat2,a,from,b,to,flags);
}
static int injected_link(int a,const char *from,int b,const char *to,int flags){
 ++link_calls;if(deny_link){errno=EACCES;return -1;}return linkat(a,from,b,to,flags);
}
static int injected_sync(int fd){
 struct stat st;assert(fstat(fd,&st)==0);
 if((sync_mode==1&&S_ISDIR(st.st_mode))||(sync_mode==2&&S_ISREG(st.st_mode))){errno=EIO;return -1;}
 return fsync(fd);
}
#define VF_TEST_RENAME_NOREPLACE injected_rename
#define main vf_android_publish_fixture_main
#include "../client.c"
#undef main
#define linkat injected_link
#define fsync injected_sync
#include "../solo.c"
#undef linkat
#undef fsync
static const char *a="VFSET1 75 10 3 0 2 0 125 55 0 0 0 1\n";
static const char *b="VFSET1 75 10 3 0 2 0 125 55 1 0 0 1\n";
static void name(char *out,size_t cap,const char *root,const char *leaf){assert(snprintf(out,cap,"%s/%s",root,leaf)>0);}
static void diagnostic(const char *expected){char d[48];vf_storage_diagnostic(d,sizeof(d));assert(!strcmp(d,expected));}
static void text_equal(const char *path,const char *expected){FILE *f=fopen(path,"rb");assert(f);char text[512]={0};size_t n=fread(text,1,sizeof(text)-1,f);assert(fclose(f)==0);assert(n==strlen(expected)&&!memcmp(text,expected,n));}
static void absent(const char *path){struct stat st;assert(lstat(path,&st)!=0&&errno==ENOENT);}
int main(int argc,char **argv){
 assert(argc==2);
 char root[2048],p[2048],stage[2048],m[VF_TEXT],world[2048];
 name(root,sizeof(root),argv[1],"private");assert(!mkdir(root,0700));assert(vf_set_private_dir(root));
 name(p,sizeof(p),root,"settings-v1.txt");name(stage,sizeof(stage),root,"settings-v1.txt.vfnew");
 deny_link=1;assert(strlen(p)<sizeof(settings_path));strcpy(settings_path,p);
 settings_open(0);assert(!user_settings[NS_COORDS]);settings_change(NS_COORDS,1);
 assert(!settings_error&&user_settings[NS_COORDS]==1&&rename_calls==1&&link_calls==0);
 user_settings[NS_COORDS]=0;assert(settings_read(p)&&user_settings[NS_COORDS]==1);absent(stage);
 settings_change(NS_COORDS,1);assert(!settings_error&&user_settings[NS_COORDS]==0);
 assert(rename_calls==1&&link_calls==0);absent(stage);diagnostic("");
 name(save_name,sizeof(save_name),root,"frontier-c.txt");
 assert(vf_create_world(save_name,6042,world,sizeof(world),m));assert(vf_close(m));assert(vf_open_existing(world,m));assert(vf_close(m));
 assert(link_calls==0&&rename_calls==2);
 name(p,sizeof(p),root,"dirsync.txt");sync_mode=1;
 assert(vf_pref_write(p,a,strlen(a)));text_equal(p,a);diagnostic("");
 assert(vf_pref_write(p,b,strlen(b)));text_equal(p,b);diagnostic("");sync_mode=0;
 name(p,sizeof(p),root,"fallback.txt");name(stage,sizeof(stage),root,"fallback.txt.vfnew");
 rename_mode=1;assert(!vf_pref_write(p,a,strlen(a)));diagnostic("publish-link/13");absent(p);absent(stage);assert(link_calls==1);
 deny_link=0;assert(vf_pref_write(p,a,strlen(a)));text_equal(p,a);absent(stage);assert(link_calls==2);deny_link=1;rename_mode=0;
 name(p,sizeof(p),root,"rename-deny.txt");name(stage,sizeof(stage),root,"rename-deny.txt.vfnew");
 rename_mode=2;assert(!vf_pref_write(p,a,strlen(a)));diagnostic("publish-rename/13");absent(p);absent(stage);assert(link_calls==2);
 name(p,sizeof(p),root,"race.txt");name(stage,sizeof(stage),root,"race.txt.vfnew");
 rename_mode=3;assert(!vf_pref_write(p,a,strlen(a)));diagnostic("publish-rename/17");text_equal(p,"RACE");absent(stage);assert(link_calls==2);rename_mode=0;
 name(p,sizeof(p),root,"file-sync.txt");name(stage,sizeof(stage),root,"file-sync.txt.vfnew");
 sync_mode=2;assert(!vf_pref_write(p,a,strlen(a)));diagnostic("file-sync/5");absent(p);absent(stage);
 sync_mode=0;assert(vf_pref_write(p,a,strlen(a)));text_equal(p,a);
 sync_mode=2;assert(!vf_pref_write(p,b,strlen(b)));diagnostic("file-sync/5");text_equal(p,a);absent(stage);sync_mode=0;
 int fd=open(stage,O_WRONLY|O_CREAT|O_EXCL,0600);assert(fd>=0&&write(fd,"OWN",3)==3);close(fd);
 assert(!vf_pref_write(p,b,strlen(b)));diagnostic("temp/17");text_equal(stage,"OWN");text_equal(p,a);
 name(p,sizeof(p),argv[1],"outside.txt");assert(!vf_pref_write(p,a,strlen(a)));diagnostic("dir/1");absent(p);
 puts("Android publish faults: actual coordinates toggle/reload, actual world new/reload, hardlinks denied, atomic rename collision, unsupported kernel fallback, permission failure, dir-sync warning, file-sync failure, preexisting temp and outside rejection.");
 return 0;
}
