#include "rollback.h"
#include "app.h"
#include "minigame.h"
#include "video.h"

typedef struct { s32 res; bool loop; } Sound;
typedef struct Snapshot {
    struct Snapshot *prev, *next;
    size_t charge;
    u32 crc, step, order;
    int sprites;
    bool camera;
    u8 window;
    u64 history;
    HistEntry last_history;
    Sound sound[CH_COUNT];
    VM vm;
    Sprite scene[];
} Snapshot;
static Snapshot *first, *last;
static size_t used;
static int count;
static bool enabled = true, suspended;
static unsigned queued;
static Sound sound[CH_COUNT];
static const char *reason = "No earlier dialogue is available";

static void release(Snapshot *s, bool values)
{
    if (values) {
        for (int i=0;i<s->vm.sp;i++) value_free(&s->vm.stack[i]);
        if (s->vm.vars) {
            for (u32 i=0;i<s->vm.g->nvars;i++) value_free(&s->vm.vars[i]);
            free(s->vm.vars);
        }
    }
    free(s);
}
static void discard_first(void)
{
    Snapshot *s=first;
    first=s->next; if (first) first->prev=NULL; else last=NULL;
    used-=s->charge; count--; release(s,true);
}
void rollback_clear(void)
{
    while (first) discard_first();
    reason="No earlier dialogue is available";
}
void rollback_reset(void)
{
    rollback_clear(); enabled=true; suspended=false; queued=0;
    for(int i=0;i<CH_COUNT;i++) sound[i]=(Sound){-1,false};
}
void rollback_control(int mode, bool value)
{
    rollback_clear();
    if(mode==1) suspended=value;
    if(mode==2) enabled=value;
    reason="The game restricted rollback here";
}
void rollback_audio(u8 ch,s32 res,bool loop,bool queue)
{
    if(ch>=CH_COUNT) return;
    sound[ch]=(Sound){res,loop};
    if(queue) {queued|=1u<<ch;rollback_clear();}
    else queued&=~(1u<<ch);
}
static bool allowed(void)
{
    if(!E.loaded || !E.game.rollback_supported) reason="Reconvert this game to enable safe rollback";
    else if(!E.game.rollback_enabled || !enabled || suspended) reason="Rollback is disabled by this game";
    else if(!pys_rollback_safe()) reason="Rollback is unavailable after Python screens run";
    else if(queued) reason="Rollback is unavailable during queued audio";
    else {
        for(int i=0;i<E.stage.n;i++) {
            s32 n=E.stage.s[i].image;
            if(n<0 || (u32)n>=E.game.nimages) continue;
            const ImageDef *im=&E.game.images[n];
            bool movie=im->flags&IMG_VIDEO;
            for(int j=0;j<im->nlayers;j++) movie|=im->layers[j].anim==ANIM_VIDEO;
            if(movie) {reason="Rollback is unavailable during a movie";return false;}
        }
        return true;
    }
    return false;
}
static size_t value_charge(const Value *v)
{
    return v->type==VAL_STR ? strlen(v->str?v->str:"")+1+32 : 0;
}
static bool copy_value(Value *to,const Value *from)
{
    *to=*from;to->str=NULL;
    if(from->type==VAL_STR) {to->str=strdup(from->str?from->str:"");return to->str!=NULL;}
    return true;
}
void rollback_capture(void)
{
    if(!allowed()) {const char *why=reason;rollback_clear();reason=why;return;}
    VM *v=&E.vm;
    if(v->state!=VM_SAY && v->state!=VM_MENU) return;
    if(E.tr.active || v->sp<0 || v->sp>VM_STACK || E.stage.n<0 || E.stage.n>MAX_SPRITES) return;
    size_t base=sizeof(Snapshot)+(E.stage.n+(E.stage.has_camera?1:0))*sizeof(Sprite);
    size_t bytes=base+32+(v->g->nvars+1)*sizeof(Value)+32;
    for(u32 i=0;i<v->g->nvars && bytes<=ROLLBACK_STEP_MAX;i++) bytes+=value_charge(&v->vars[i]);
    for(int i=0;i<v->sp && bytes<=ROLLBACK_STEP_MAX;i++) bytes+=value_charge(&v->stack[i]);
    if(bytes>ROLLBACK_STEP_MAX) {rollback_clear();reason="This game state exceeds the rollback budget";return;}
    while(first && (used+bytes>ROLLBACK_HISTORY_BUDGET || count>=ROLLBACK_STEPS)) discard_first();
    Snapshot *s=calloc(1,base);
    if(!s) goto oom;
    s->vm=*v;
    memset(s->vm.stack,0,sizeof(s->vm.stack));
    s->vm.vars=calloc(v->g->nvars+1,sizeof(Value));
    if(!s->vm.vars) {release(s,true);goto oom;}
    bool ok=true;
    for(u32 i=0;i<v->g->nvars && ok;i++) ok=copy_value(&s->vm.vars[i],&v->vars[i]);
    for(int i=0;i<v->sp && ok;i++) ok=copy_value(&s->vm.stack[i],&v->stack[i]);
    if(!ok) {release(s,true);goto oom;}
    s->charge=bytes;s->crc=E.game.crc;s->step=E.story_step;s->window=E.window_mode;
    s->sprites=E.stage.n;s->order=E.stage.next_order;s->camera=E.stage.has_camera;
    memcpy(s->scene,E.stage.s,E.stage.n*sizeof(Sprite));
    if(s->camera) s->scene[s->sprites]=E.stage.camera;
    memcpy(s->sound,sound,sizeof(sound));
    s->sound[CH_MUSIC]=(Sound){E.music_res,E.music_loop};
    /* Ended one-shot channels must not be resurrected just because an old play
     * command is still recorded. Music intent is kept during deferred changes. */
    for(int ch=1;ch<CH_COUNT;ch++) if(!audio_playing(ch)) s->sound[ch].res=-1;
    s->history=ui_hist_checkpoint();
    if(E.hist_n) s->last_history=E.hist[E.hist_n-1];
    s->prev=last;if(last)last->next=s;else first=s;last=s;
    count++;used+=bytes;return;
oom:
    rollback_clear();reason="Insufficient memory for rollback; play can continue";
    LOG("memory: rollback capture failed");
}
bool rollback_restore(void)
{
    if(!allowed()) {const char *why=reason;rollback_clear();reason=why;return false;}
    Snapshot *s=last;
    if(!s) return false;
    if(s->crc!=E.game.crc || s->vm.g!=&E.game) {rollback_clear();return false;}
    last=s->prev;if(last)last->next=NULL;else first=NULL;
    used-=s->charge;count--;
    talk_end();
    vm_free(&E.vm);
    E.vm=s->vm; /* Transfer ownership: restoring requires no new allocations. */
    stage_clear(&E.stage);E.stage.n=s->sprites;E.stage.next_order=s->order;
    memcpy(E.stage.s,s->scene,s->sprites*sizeof(Sprite));
    E.stage.has_camera=s->camera;if(s->camera)E.stage.camera=s->scene[s->sprites];
    E.committed=E.stage;E.tr.active=false;E.punch_x=E.punch_y=0;
    E.story_step=s->step;E.window_mode=s->window;
    E.skip=E.skip_toggle=E.auto_mode=E.hide_ui=false;E.overlay=OV_NONE;
    E.menu_sel=0;E.voice_pending=false;
    ui_hist_restore(s->history,&s->last_history);
    video_close_all();
    for(int ch=0;ch<CH_COUNT;ch++) eng_stop(ch,0);
    for(int ch=0;ch<CH_COUNT;ch++) if(s->sound[ch].res>=0)
        eng_play(ch,s->sound[ch].res,s->sound[ch].loop?1:0,0,0);
    memcpy(sound,s->sound,sizeof(sound));
    E.voice_pending=false;
    release(s,false);reason="No earlier dialogue is available";
    return true;
}
const char *rollback_reason(void){return reason;}
size_t rollback_bytes(void){return used;}
int rollback_count(void){return count;}
