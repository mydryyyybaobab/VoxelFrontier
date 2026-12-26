#include "../net.c"
#include <assert.h>
static Tok tokens[16000];
static int parse(const char *s){Reader r={s,tokens,0,0};return root_json(&r);}
int main(void){
 assert(parse("{\"ok\":true,\"n\":-12.5e+2,\"v\":[null,false,\"Привет\"]}"));
 assert(parse("{\"text\":\"one\\nline\\u0020two\"}"));
 assert(!parse("{\"n\":}"));
 assert(!parse("{\"n\":12.}"));
 assert(!parse("{\"n\":01}"));
 assert(!parse("{\"n\":1e}"));
 assert(!parse("{\"ok\":truth}"));
 assert(!parse("{\"text\":\"bad\\q\"}"));
 assert(!parse("{\"text\":\"bad\\u12\"}"));
 assert(!parse("{} trailing"));
 assert(!parse("[]"));
 const size_t n=((VF_CHUNK+2)/3)*4;
 char *encoded=malloc(n+3);assert(encoded);
 encoded[0]='"';memset(encoded+1,'A',n-2);encoded[n-1]='=';encoded[n]='=';encoded[n+1]='"';encoded[n+2]=0;
 Reader r={encoded,tokens,0,0};uint8_t data[VF_CHUNK];
 assert(value(&r,0)==0&&bytes(&r,0,data));for(int i=0;i<VF_CHUNK;i++)assert(data[i]==0);
 encoded[n-1]='A';assert(!bytes(&r,0,data));encoded[n-1]='=';
 encoded[n-2]='B';assert(!bytes(&r,0,data));
 free(encoded);
#if !defined(_WIN32) && !defined(__ANDROID__)
 char b[8]={0};Res limited={b,0,sizeof(b)};
 assert(vn_write("abc",1,3,&limited)==3&&limited.len==3);
 assert(vn_write("12345",1,5,&limited)==0&&limited.len==3);
 assert(vn_write("1234",1,4,&limited)==4&&limited.len==7);
#endif
 puts("Local transport safety: strict JSON root/atoms/escapes, canonical chunk encoding, bounded response buffer.");
}
