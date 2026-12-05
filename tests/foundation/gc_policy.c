/* Exercise the real PocketPy implementation and its internal adaptive policy. */
#include "pocketpy.c"
#include <assert.h>

int main(void) {
    py_initialize();
    ManagedHeap *heap = &pk_current_vm->heap;
    assert(PK_GC_MIN_THRESHOLD == 2000);
    assert(heap->gc_threshold == 2000);
    /* Keep reachable nested objects alive while allocating temporary garbage.
     * Inspect the real heap after collection, without reimplementing its
     * adaptation formula in the test. */
    const char *script =
        "import gc\n"
        "import pkpy\n"
        "keep = [[i, str(i)] for i in range(200)]\n"
        "for batch in range(30):\n"
        "    for i in range(3000):\n"
        "        temporary = [str(i), [i, i + 1]]\n"
        "    assert keep[199][0] == 199\n"
        "    assert keep[199][1] == '199'\n";
    if (!py_exec(script, "<gc-regression>", EXEC_MODE, NULL)) {
        py_printexc();
        return 1;
    }
    assert(heap->gc_threshold >= 1000 && heap->gc_threshold <= 16000);
    /* Force collections while every object is reachable, then with garbage,
     * and check the policy clamps both extremes without losing the roots. */
    heap->gc_threshold = 16000;
    for (int i = 0; i < 3; i++) heap->freed_ma[i] = 1;
    heap->gc_counter = 16000;
    ManagedHeap__collect_hint(heap);
    assert(heap->gc_threshold == 16000);
    heap->gc_threshold = 1000;
    for (int i = 0; i < 3; i++) heap->freed_ma[i] = 100000;
    heap->gc_counter = 1000;
    ManagedHeap__collect_hint(heap);
    assert(heap->gc_threshold == 1000);
    assert(py_exec("assert keep[199] == [199, '199']\n", "<roots>", EXEC_MODE, NULL));
    py_finalize();
    puts("GC policy: initial 2000, adaptive 1000..16000, reachable objects survived churn");
    return 0;
}
