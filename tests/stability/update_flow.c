#include "app.h"
#include "fetch.h"
#include "net.h"
#include "update.h"
#include <assert.h>
#include <time.h>
#include <unistd.h>
Engine E; NetStatus NET; FetchStatus FETCH;
bool app_single_game;
static const char *root, *self;
const char *platform_root(void) {return root;}
const char *platform_sdmc(void) {return root;}
const char *platform_self_path(void) {return self;}
u64 platform_ms(void) {struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (u64)t.tv_sec*1000+t.tv_nsec/1000000;}
void platform_log(const char *fmt,...) {(void)fmt;}
void app_toast(const char *msg) {puts(msg);}
bool net_rx_busy(void) {return false;}
bool net_soc_acquire(void) {return true;}
void net_soc_release(void) {}
static void wait_update(void) {
    for(int i=0;i<10000&&update_busy();i++){usleep(1000);update_poll();}
    update_poll(); assert(!update_busy());
}
int main(int argc,char **argv) {
    assert(argc==3);root=argv[1];self=argv[2];snprintf(E.root,sizeof(E.root),"%s",root);
    E.screen=SCR_UPDATE;update_version_override="v0.3.3-test";
    update_poll();assert(!UPDATE.auto_check);update_configure(false,true);
    update_check();wait_update();assert(atomic_load(&UPDATE.state)==UPD_AVAILABLE);
    assert(!strcmp(UPDATE.latest,"v0.3.4-test"));assert(strstr(UPDATE.notes,"fixture"));
    update_install();wait_update();
    if(atomic_load(&UPDATE.state)!=UPD_DONE)fprintf(stderr,"%s\n",UPDATE.error);
    assert(atomic_load(&UPDATE.state)==UPD_DONE);
    update_recover();wait_update();assert(atomic_load(&UPDATE.state)==UPD_DONE);
    update_stop();puts("PASS: actual worker check/download/install/recovery lifecycle");
}
