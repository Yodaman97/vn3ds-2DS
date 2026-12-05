#include "update.h"
#include <assert.h>

int main(void) {
    /* This links without platform, filesystem, socket or thread stubs. Any
     * attempt to restore those dependencies fails this regression build. */
    const char *versions[] = {"dev", "v0.3.1", "v0.3.2", "v0.4.0"};
    for (unsigned i = 0; i < sizeof(versions) / sizeof(versions[0]); i++) {
        update_version_override = versions[i];
        for (int j = 0; j < 1000; j++) update_poll();
        update_stop();
        assert(UPDATE.state == UPD_IDLE);
        assert(!UPDATE.latest[0] && !UPDATE.error[0]);
        assert(UPDATE.done == 0 && UPDATE.total == 0);
    }
    assert(update_compare("v0.3.2", "v0.3.1") == 1);
    puts("Updater: inert for development, tagged and overridden versions");
}
