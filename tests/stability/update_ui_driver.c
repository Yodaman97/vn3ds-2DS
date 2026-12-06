#include "app.h"
#include "update.h"
#include <assert.h>
Engine E;UpdateStatus UPDATE;static int checks,installs,recovers;static bool busy;
const char *update_current(void){return "v0.3.3-test";}
bool update_busy(void){return busy;}
void update_check(void){checks++;}
void update_install(void){installs++;}
void update_recover(void){recovers++;}
void update_configure(bool a,bool d){UPDATE.auto_check=a;UPDATE.development=d;}
void gfx_rect(float x,float y,float w,float h,u32 c){(void)x;(void)y;(void)w;(void)h;(void)c;}
void gfx_text(const char*s,float x,float y,float scale,u32 c){(void)s;(void)x;(void)y;(void)scale;(void)c;}
void ui_rrect(float x,float y,float w,float h,float r,u32 c){(void)r;gfx_rect(x,y,w,h,c);}
void ui_progress_bar(float x,float y,float w,float h,float p,u32 t,u32 f){(void)p;(void)f;gfx_rect(x,y,w,h,t);}
void ui_wrap(const char *s,float w,float z,char *d,size_t n){(void)w;(void)z;snprintf(d,n,"%s",s);}
int ui_count_lines(const char*s){int n=1;for(;*s;s++)if(*s=='\n')n++;return n;}
static void key(u32 k){Input i={0};i.down=k;update_screen_input(&i);}
int main(void){
 update_screen_open();assert(E.screen==SCR_UPDATE);key(KEY_A_);assert(checks==1);
 key(KEY_DOWN_);UPDATE.state=UPD_AVAILABLE;key(KEY_A_);assert(!installs);key(KEY_A_);assert(installs==1);
 key(KEY_DOWN_);key(KEY_A_);assert(UPDATE.auto_check);key(KEY_DOWN_);key(KEY_A_);assert(UPDATE.development);
 key(KEY_DOWN_);key(KEY_A_);assert(!recovers);key(KEY_A_);assert(recovers==1);
 busy=true;key(KEY_A_);assert(recovers==1);update_screen_draw(0);update_screen_draw(-1);
 UPDATE.state=UPD_DOWNLOADING;key(KEY_B_);assert(E.screen==SCR_UPDATE);
 key(KEY_DOWN_);key(KEY_A_);assert(E.screen==SCR_UPDATE);
 UPDATE.state=UPD_DONE;busy=false;key(KEY_R_);update_screen_draw(0);key(KEY_B_);assert(E.screen==SCR_GAMELIST);
 puts("PASS: update controls, confirmation, preferences, notes and busy state");
}
