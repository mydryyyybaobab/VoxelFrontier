#include "../net.c"
#include <assert.h>
static VFQuest parse(const char *s){Tok t[256];Reader r={s,t,0,0};assert(root_json(&r));return net_quest(&r,0);}
int main(void){
 VFQuest q=parse("{\"available\":true,\"day\":7,\"completed\":3,\"claimed\":false,\"offer\":8,\"active\":8,\"x\":63,\"z\":63,\"progress\":6,\"returnHere\":true}");
 assert(q.available&&q.active==8&&q.progress==6&&q.return_here);
 assert(!parse("{\"available\":true,\"day\":7,\"completed\":3,\"offer\":8,\"active\":8,\"x\":63,\"z\":63,\"progress\":100,\"returnHere\":true}").available);
 assert(!parse("{\"available\":true,\"day\":7,\"completed\":3,\"offer\":8,\"active\":10,\"x\":63,\"z\":63,\"progress\":3,\"returnHere\":true}").available);
 assert(!parse("{}").available);puts("Village quest wire: valid view, bounded counts, mismatch and old host rejected.");
}
