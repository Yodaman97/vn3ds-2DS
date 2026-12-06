#include "update_core.h"
#include "update_http.h"
#include <assert.h>
#include <stdatomic.h>
int main(int argc, char **argv) {
    if (argc < 3) return 2;
    char error[128] = "", body[4096], sha[65]; u64 size;
    if (!strcmp(argv[1], "https")) {
        atomic_bool cancel = false; atomic_ullong done = 0;
        bool ok = update_https(argv[2], argc > 3 ? argv[3] : NULL, body, sizeof(body), 4095,
                               &cancel, &done, error, sizeof(error));
        if (ok) printf("OK %llu\n%s", (unsigned long long)atomic_load(&done), argc > 3 ? "" : body);
        else printf("FAIL %s\n", error);
        return ok ? 0 : 1;
    }
    if (!strcmp(argv[1], "manifest")) {
        FILE *f = fopen(argv[2], "rb"); assert(f); size_t n=fread(body,1,sizeof(body)-1,f); body[n]=0; fclose(f);
        UpdateManifest m; return update_manifest(body, argv[3], &m) ? 0 : 1;
    }
    if (!strcmp(argv[1], "validate")) return update_valid_executable(argv[2], NULL, 0, true) ? 0 : 1;
    if (!strcmp(argv[1], "recover")) {
        bool ok = update_recover_file(argv[2], atoi(argv[3]), error, sizeof(error));
        puts(error); return ok ? 0 : 1;
    }
    if (!strcmp(argv[1], "install")) {
        UpdateManifest m = {0};
        assert(update_hash_file(argv[3], sha, &size));
        strcpy(m.sha, argc > 5 ? argv[5] : sha); m.size = size;
        bool ok = update_install_file(argv[2], argv[3], &m, strtoull(argv[4],NULL,10), error, sizeof(error));
        puts(error); return ok ? 0 : 1;
    }
    return 2;
}
