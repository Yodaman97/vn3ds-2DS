#define main inherited_host_main
#include "../../engine/host/main_host.c"
#undef main
#include "../../engine/source/rollback.h"
#include <assert.h>
#include <pthread.h>
/* Snapshot capture runs on the caller, while background audio and file work
 * can allocate concurrently. Only count and fail allocations on the caller. */
static _Thread_local int fail_alloc=-1,alloc_count;
void *__real_calloc(size_t,size_t);
char *__real_strdup(const char*);
void *__wrap_calloc(size_t n,size_t z){if(fail_alloc>=0 && alloc_count++==fail_alloc)return NULL;return __real_calloc(n,z);}
char *__wrap_strdup(const char*s){if(fail_alloc>=0 && alloc_count++==fail_alloc)return NULL;return __real_strdup(s);}
static void *allocation_on_worker(void *arg)
{
 (void)arg;
 void *p=__wrap_calloc(1,1);
 assert(p);
 free(p);
 return NULL;
}
static void test_fault_isolation(void)
{
 pthread_t worker;
 alloc_count=0;fail_alloc=0;
 assert(!pthread_create(&worker,NULL,allocation_on_worker,NULL));
 assert(!pthread_join(worker,NULL));
 assert(!alloc_count);
 assert(!__wrap_calloc(1,1));
 assert(alloc_count==1);
 fail_alloc=-1;
}
static void key(u32 k){Input i={0};i.down=i.held=k;app_update(&i,1.0f/60);bg_idle();}
static void next(void){E.text_done=true;key(KEY_A_);}
static void say(const char *s){assert(E.vm.state==VM_SAY);if(strcmp(E.vm.say_text,s)){fprintf(stderr,"Expected %s, got %s\n",s,E.vm.say_text);abort();}}
int main(int argc,char **argv){
 test_fault_isolation();
 assert(argc==3 || argc==4);snprintf(root_dir,sizeof(root_dir),"%s",argv[2]);mkdir(root_dir,0755);
 gfx_init();audio_init();app_init(argv[1]);assert(E.loaded);app_new_game();
 if(argc==4){assert(!E.game.rollback_supported || !E.game.rollback_enabled);next();assert(!app_rollback());app_shutdown();audio_exit();gfx_exit();puts("PASS: policy fails closed while gameplay continues");return 0;}
 say("First 0.");assert(!app_rollback());s32 image=E.stage.s[0].image;assert(E.stage.n==2);s32 actor=E.stage.s[1].image;assert(E.music_res>=0);s32 music=E.music_res;
 next();say("Second 7.");assert(E.stage.s[0].image!=image);assert(E.stage.s[1].image!=actor);assert(E.music_res==-1);
 key(KEY_B_);say("First 0.");assert(E.stage.s[0].image==image);assert(E.stage.s[1].image==actor);assert(!strcmp(E.vm.say_who,"Eileen"));assert(E.music_res==music);assert(audio_playing(CH_MUSIC));assert(!strcmp(mg_var_str("note"),"calm"));assert(!strcmp(mg_var_str("flags"),""));
 for(int i=0;i<100;i++){next();say("Second 7.");assert(app_rollback());say("First 0.");assert(rollback_bytes()<=ROLLBACK_BUDGET);}
 next();next();say("Nested 7.");assert(E.vm.ncalls==1);
 assert(app_rollback());say("Second 7.");assert(E.vm.ncalls==0);
 next();next();assert(E.vm.state==VM_MENU);
 app_choose(0);say("Left 11.");assert(app_rollback());assert(E.vm.state==VM_MENU);
 app_choose(1);say("Right 22.");
 assert(save_write(1));next();say("Blocked.");assert(!app_rollback());
 assert(app_load_slot(1));say("Right 22.");assert(!rollback_count());
 next();say("Blocked.");next();say("After block.");assert(app_rollback());say("Blocked.");
 next();next();say("Suspended.");assert(!app_rollback());next();say("Resumed.");next();say("Disabled.");assert(!app_rollback());
 app_new_game();say("First 0.");
 for(int i=0;i<100;i++){rollback_capture();assert(rollback_bytes()<=ROLLBACK_BUDGET);assert(rollback_count()<=ROLLBACK_STEPS);}
 printf("Bounded history: %d states, %zu charged bytes (cap %u)\n",rollback_count(),rollback_bytes(),ROLLBACK_HISTORY_BUDGET);
 assert(rollback_count()>1);int n=rollback_count();key(KEY_B_);assert(rollback_count()==n-1);
 Input held={0};held.held=KEY_B_;for(int i=0;i<60;i++)app_update(&held,1.0f/60);assert(rollback_count()<n-1);
 rollback_clear();
 alloc_count=0;fail_alloc=10000;rollback_capture();fail_alloc=-1;int allocations=alloc_count;assert(allocations>=4);rollback_clear();
 printf("Snapshot capture allocations: %d\n",allocations);
 for(int f=0;f<allocations;f++) {
   alloc_count=0;fail_alloc=f;rollback_capture();fail_alloc=-1;
   say("First 0.");assert(!rollback_count());assert(!rollback_bytes());rollback_clear();
 }
 /* Oversized values must not evict or corrupt the live game state. */
 char *large=malloc(ROLLBACK_STEP_MAX+1);memset(large,'x',ROLLBACK_STEP_MAX);large[ROLLBACK_STEP_MAX]=0;
 Value *v=&E.vm.vars[0];value_set_str(v,large);free(large);rollback_capture();assert(!rollback_count());assert(strlen(v->str)==ROLLBACK_STEP_MAX);
 app_new_game();
 rollback_audio(CH_MUSIC,0,true,true);rollback_capture();assert(!rollback_count());rollback_audio(CH_MUSIC,-1,false,false);
 E.game.rollback_enabled=false;rollback_capture();assert(!rollback_count());E.game.rollback_enabled=true;
 rollback_clear();E.game.rollback_supported=false;rollback_capture();assert(!rollback_count());assert(!app_rollback());
 E.game.rollback_supported=true;
 assert(app_new_game_at("random_probe"));say("Before random.");next();
 char random_text[sizeof(E.vm.say_text)];snprintf(random_text,sizeof(random_text),"%s",E.vm.say_text);
 assert(app_rollback());say("Before random.");next();say(random_text);
 assert(app_new_game_at("fixed_probe"));next();say("Fixed.");assert(!app_rollback());
 assert(app_new_game_at("python_probe"));next();pys_story_update(.016f);
 assert(!pys_rollback_safe());assert(!app_rollback());assert(!rollback_count());
 app_shutdown();audio_exit();gfx_exit();assert(!rollback_bytes());
 puts("PASS: dialogue, scene, variables, nested calls, choices, barriers, save/load, hold repeat, exhaustion and bounded history");return 0;
}
