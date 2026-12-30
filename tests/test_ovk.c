#include "rl_internal.h"
#include "test.h"
int main(void) {
    uint8_t p[24]={1,0,0,0,4,0,0,0,20,0,0,0,47};
    memcpy(p+20,"OggS",4);
    rl_slice_t s={p,sizeof p},entry;
    rl_ovk_t a={0};
    CHECK(rl_ovk_open(s,NULL,&a)==RL_OK);
    CHECK(rl_ovk_find(&a,47,&entry)==RL_OK && entry.data==p+20);
    CHECK(rl_ovk_find(&a,48,&entry)==RL_ERR_NOT_FOUND);
    rl_ovk_free(&a);
    for (s.size=0;s.size<sizeof p;++s.size) CHECK(rl_ovk_open(s,NULL,&a)!=RL_OK);
    p[20]=0;
    CHECK(rl_ovk_open(s,NULL,&a)==RL_ERR_BAD_FORMAT);
    memset(p,255,4);
    CHECK(rl_ovk_open(s,NULL,&a)==RL_ERR_BAD_FORMAT);
    return 0;
}
