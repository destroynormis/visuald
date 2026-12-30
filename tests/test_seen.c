#include "rl_internal.h"
#include "test.h"
int main(void) {
    uint8_t p[80474]={128,56,1,0,218,1};
    uint8_t *q=p+80000;
    q[0]=208; q[1]=1; q[4]=18; q[5]=39;
    q[32]=208; q[33]=1; q[36]=1; q[40]=10;
    uint8_t bytes[RL_SEEN_MASK_SIZE+1u];
    for (size_t i=0;i<sizeof bytes;++i) bytes[i]=(uint8_t)(i*17u+3u);
    rl_slice_t mask={bytes,RL_SEEN_MASK_SIZE};
    q[464]=10; q[468]=1; q[472]=bytes[8]^1; q[473]=bytes[9]^42;
    rl_slice_t s={p,sizeof p},entry;
    rl_seen_t a={0};
    rl_buffer_t b={0};
    CHECK(rl_seen_open(s,&a)==RL_OK);
    CHECK(rl_seen_get_raw(&a,9999,&entry)==RL_ERR_NOT_FOUND);
    CHECK(rl_seen_get_raw(&a,0,&entry)==RL_OK);
    b.size=7;
    CHECK(rl_seen_extract(entry,NULL,NULL,&b)==RL_ERR_UNSUPPORTED && b.size==7);
    rl_slice_t invalid[]={{NULL,0},{NULL,256},{bytes,0},{bytes,255},{bytes,257}};
    for (size_t i=0;i<sizeof invalid/sizeof invalid[0];++i) {
        CHECK(rl_seen_extract_with_mask(entry,invalid[i],NULL,NULL,&b)==RL_ERR_INVALID_ARG);
        CHECK(b.size==7 && !b.data);
    }
    rl_limits_t limits=rl_default_limits();
    limits.max_alloc_bytes=2;
    CHECK(rl_seen_extract_with_mask(entry,mask,&limits,NULL,&b)==RL_ERR_OVERFLOW && b.size==7);
    limits.max_alloc_bytes=3;
    rl_slice_t short_entry={entry.data,entry.size-1};
    CHECK(rl_seen_extract_with_mask(short_entry,mask,NULL,NULL,&b)==RL_ERR_TRUNCATED && b.size==7);
    CHECK(rl_seen_extract_with_mask(entry,mask,&limits,NULL,&b)==RL_OK && b.size==1 && *b.data==42);
    rl_buffer_free(&b);
    /* 232 literal bytes span 261 packed bytes and cross the mask boundary. */
    uint8_t large[472+261]={0};
    memcpy(large,q,472);
    large[36]=232; large[40]=13; large[41]=1;
    large[464]=13; large[465]=1; large[468]=232;
    for (size_t i=0;i<261;++i) {
        uint8_t value=(uint8_t)(i%9u ? i-i/9u-1u : 255u);
        large[472+i]=value^bytes[(8u+i)%256u];
    }
    rl_slice_t full={large,sizeof large};
    CHECK(rl_seen_extract_with_mask(full,mask,NULL,NULL,&b)==RL_OK && b.size==232);
    for (size_t i=0;i<b.size;++i) CHECK(b.data[i]==i);
    rl_buffer_free(&b);
    q[4]=0;
    CHECK(rl_seen_extract_with_mask(entry,mask,NULL,NULL,&b)==RL_ERR_UNSUPPORTED);
    --s.size;
    CHECK(rl_seen_open(s,&a)==RL_ERR_BAD_FORMAT);
    s.size=40000;
    CHECK(rl_seen_open(s,&a)==RL_ERR_TRUNCATED);
    memcpy(p,"PACL",4);
    CHECK(rl_seen_open(s,&a)==RL_ERR_BAD_FORMAT);
    for (s.size=0;s.size<2;++s.size) CHECK(rl_seen_open(s,&a)==RL_ERR_TRUNCATED);
    return 0;
}
