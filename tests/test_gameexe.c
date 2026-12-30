#include "rl_internal.h"
#include "test.h"
#include <stdlib.h>
typedef struct { int left, live; } budget;
static void *allocate(void *user,size_t n) {
    budget *b=user;
    if (!b->left) return NULL;
    --b->left;
    void *p=malloc(n);
    if (p) ++b->live;
    return p;
}
static void *resize(void *user,void *p,size_t n) {
    (void)user;
    return realloc(p,n);
}
static void release(void *user,void *p) {
    budget *b=user;
    --b->live;
    free(p);
}
int main(void) {
    uint8_t input[] = " ;ignore\r\n #CAPTION = \"a=b\" \r\n#SIZE=42";
    rl_gameexe_t g = {0};
    rl_slice_t s = {input,sizeof input-1}, key = {(const uint8_t *)"#CAPTION",8}, v;
    budget b={1,0};
    rl_alloc_t alloc={allocate,resize,release,&b};
    CHECK(rl_gameexe_parse(s,&alloc,&g)==RL_ERR_OUT_OF_MEMORY && !b.live);
    b.left=2;
    CHECK(rl_gameexe_parse(s,&alloc,&g)==RL_OK && b.live==2);
    rl_gameexe_free(&g);
    CHECK(!b.live);
    CHECK(rl_gameexe_parse(s,NULL,&g) == RL_OK);
    memset(input,0,sizeof input);
    CHECK(rl_gameexe_count(&g) == 2);
    CHECK(rl_gameexe_find(&g,key,&v) == RL_OK && v.size == 5 && !memcmp(v.data,"\"a=b\"",5));
    CHECK(rl_gameexe_entry(&g,1,&key,&v) == RL_OK && v.size == 2);
    rl_gameexe_free(&g);
    rl_gameexe_free(&g);
    CHECK(rl_gameexe_parse(s,NULL,&g) == RL_ERR_BAD_FORMAT);
    input[0] = '#';
    s.size = 1;
    CHECK(rl_gameexe_parse(s,NULL,&g) == RL_ERR_BAD_FORMAT);
    s.size = 0;
    CHECK(rl_gameexe_parse(s,NULL,&g) == RL_ERR_TRUNCATED);
    return 0;
}
