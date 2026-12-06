#include "vm.h"
#include "vfs.h"
#include <assert.h>
#include <stdarg.h>
static int fail_at = -1, allocations;
void *test_malloc(size_t n) { if (allocations++ == fail_at) return NULL; return malloc(n); }
void *test_calloc(size_t n,size_t s) { if (allocations++ == fail_at) return NULL; return calloc(n,s); }
char *test_strdup(const char *s) { size_t n=strlen(s)+1; char *p=test_malloc(n); if(p)memcpy(p,s,n);return p; }
void platform_log(const char *fmt,...) { (void)fmt; }
bool vfs_mount(const char *d,const u8 *s,u32 n) { (void)d;(void)s;(void)n;return false; }
void vfs_unmount(void) {}
int vfs_packs(void) { return 0; }
void eng_scene(const char *a,const char *b,s32 c,const char *d,const s32 *e,int f) {(void)a;(void)b;(void)c;(void)d;(void)e;(void)f;}
void eng_show(const char *a,const char *b,s32 c,const char *d,const s32 *e,int f,bool h) {eng_scene(a,b,c,d,e,f);(void)h;}
void eng_hide(const char *s) {(void)s;}
bool eng_with(s32 s) {(void)s;return false;}
void eng_play(u8 a,s32 b,u8 c,float d,float e) {(void)a;(void)b;(void)c;(void)d;(void)e;}
void eng_stop(u8 a,float b) {(void)a;(void)b;}
void eng_window(u8 a) {(void)a;}
void eng_say_begin(void) {}
void eng_rollback(int mode,bool value) {(void)mode;(void)value;}
static void run(VM *vm) {
    for(int i=0;i<20 && vm->state!=VM_ENDED && vm->state!=VM_ERROR;i++) {
        vm_run(vm);
        if(vm->state==VM_SAY || vm->state==VM_PAUSE || vm->state==VM_WITH)vm_resume(vm);
    }
}
int main(int argc,char **argv) {
    assert(argc==2);
    Value assigned = {0}; value_set_str(&assigned, "retained");
    allocations=0;fail_at=0;value_set_str(&assigned, "replacement");
    assert(assigned.type==VAL_STR && !strcmp(assigned.str,"retained"));
    fail_at=-1;value_set_str(&assigned,assigned.str);
    assert(!strcmp(assigned.str,"retained"));value_free(&assigned);
    Game g; char error[256];
    allocations=0;assert(game_load(&g,argv[1],"fixture",error,sizeof(error))); int count=allocations;game_free(&g);
    for(int n=0;n<count;n++) {
        allocations=0;fail_at=n;
        assert(!game_load(&g,argv[1],"fixture",error,sizeof(error)));
        game_free(&g);
    }
    fail_at=-1;assert(game_load(&g,argv[1],"fixture",error,sizeof(error)));
    VM vm;allocations=0;vm_init(&vm,&g);vm_new_game(&vm);run(&vm);assert(vm.state==VM_ENDED);count=allocations;vm_free(&vm);
    for(int n=0;n<count;n++) {
        allocations=0;fail_at=n;vm_init(&vm,&g);vm_new_game(&vm);run(&vm);
        assert(vm.state==VM_ERROR);vm_free(&vm);
    }
    fail_at=-1;game_free(&g);
    char path[512];snprintf(path,sizeof(path),"%s/game.bin",argv[1]);
    FILE *f=fopen(path,"rb");assert(f);fseek(f,0,SEEK_END);size_t size=ftell(f);rewind(f);
    u8 *original=malloc(size),*copy=malloc(size);assert(original&&copy);assert(fread(original,1,size,f)==size);fclose(f);
    for(size_t i=0;i<size;i++) {
        f=fopen(path,"wb");assert(f);assert(fwrite(original,1,i,f)==i);fclose(f);
        game_load(&g,argv[1],"fixture",error,sizeof(error));game_free(&g);
    }
    for(int i=0;i<2000;i++) {
        memcpy(copy,original,size);size_t at=(size_t)rand()%size;copy[at]^=(u8)(1+rand()%255);
        f=fopen(path,"wb");assert(f);assert(fwrite(copy,1,size,f)==size);fclose(f);
        game_load(&g,argv[1],"fixture",error,sizeof(error));game_free(&g);
    }
    f=fopen(path,"wb");assert(f);fwrite(original,1,size,f);fclose(f);free(original);free(copy);
    puts("PASS: all game/VM allocation points, every truncation, 2000 mutations; cleanup intact");
}
