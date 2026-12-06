#include "diagnostics.h"
#include "app.h"
#include "update.h"
#include <malloc.h>
#ifdef __3DS__
#include <3ds.h>
#endif
void memory_note(const char *event)
{
    unsigned long long used = 0, free_linear = 0;
#ifdef __3DS__
    struct mallinfo m = mallinfo(); used = (unsigned)m.uordblks;
    free_linear = linearSpaceFree();
#elif defined(__GLIBC__)
    struct mallinfo2 m = mallinfo2(); used = m.uordblks;
#endif
    LOG("memory: %s version=%s heap_used=%llu linear_free=%llu game=%s pc=%u vm=%d script_bytes=%u",
        event, VN3DS_VERSION, used, free_linear, E.loaded ? E.game.id : "none",
        (unsigned)E.vm.pc, E.vm.state, (unsigned)E.game.size);
}
