/* FutoXBoard non-commercial Linux port. See original LICENSE.md. */
#include "engine.h"
#include <stdio.h>
#include <string.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); return 1; } } while(0)
int main(void) {
    CHECK(fxb_abi_version()==1);
    CHECK(!fxb_create(NULL) && !fxb_create("xx"));
    fxb_engine *e=fxb_create("uk"), *other=fxb_create("ru");
    CHECK(e && other);
    const char *words[]={"hello","привет","привіт"};
    int p=-999;
    for (size_t i=0;i<3;i++) {
        const char *w=words[i]; size_t n=strlen(w);
        CHECK(fxb_add(e,w,n,100)==FXB_OK);
        CHECK(fxb_lookup(e,w,n,&p)==FXB_OK);
        CHECK(p>=0 && p<=255);
        CHECK(fxb_lookup(other,w,n,&p)==FXB_NOT_FOUND);
    }
    const char *bad[]={"\xc0\xaf","\xed\xa0\x80","\xf4\x90\x80\x80","\xe2\x82","\x80","\xe2\x28\xa1"};
    for(size_t i=0;i<sizeof bad/sizeof bad[0];i++){
        p=-999;
        CHECK(fxb_add(e,bad[i],strlen(bad[i]),100)==FXB_INVALID);
        CHECK(fxb_lookup(e,bad[i],strlen(bad[i]),&p)==FXB_INVALID && p==-999);
        CHECK(fxb_remove(e,bad[i],strlen(bad[i]))==FXB_INVALID);
    }
    char longword[49]; memset(longword,'a',sizeof longword);
    CHECK(fxb_add(e,longword,sizeof longword,100)==FXB_INVALID);
    CHECK(fxb_add(e,"a\0b",3,100)==FXB_INVALID);
    CHECK(fxb_add(e,"",0,100)==FXB_INVALID);
    CHECK(fxb_add(e,"a",1,-1)==FXB_INVALID);
    CHECK(fxb_add(e,"a",1,256)==FXB_INVALID);
    CHECK(fxb_add(NULL,"a",1,100)==FXB_INVALID);
    CHECK(fxb_lookup(e,"hello",5,NULL)==FXB_INVALID);
    CHECK(fxb_remove(e,"hello",5)==FXB_OK);
    p=-999;
    CHECK(fxb_lookup(e,"hello",5,&p)==FXB_NOT_FOUND && p==-999);
    CHECK(fxb_remove(e,"hello",5)==FXB_NOT_FOUND);
    CHECK(fxb_lookup(e,words[2],strlen(words[2]),&p)==FXB_OK);
    fxb_destroy(other); fxb_destroy(e); fxb_destroy(NULL);
    puts("FutoXBoard C ABI smoke PASS");
    return 0;
}
