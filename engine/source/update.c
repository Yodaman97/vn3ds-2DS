/* VN3DS-2DS v0.3.2: self-updates are deliberately unavailable.
 * Keep the public API so callers and save/game behavior remain compatible.
 * There is no updater thread, config reader, network request or executable
 * replacement path, even in version-tagged builds. An independent updater
 * belongs to v0.3.3 and must be reviewed before this policy changes.
 * The upstream implementation remains available in Git history. */
#include "update.h"
#include <ctype.h>

UpdateStatus UPDATE;
const char *update_version_override;

void update_poll(void) {}
void update_stop(void) {}

int update_compare(const char *a, const char *b)
{
    int va[3] = {0}, vb[3] = {0};
    if (*a == 'v')
        a++;
    if (*b == 'v')
        b++;
    if (!isdigit((unsigned char)*a) || !isdigit((unsigned char)*b))
        return -1;
    sscanf(a, "%d.%d.%d", &va[0], &va[1], &va[2]);
    sscanf(b, "%d.%d.%d", &vb[0], &vb[1], &vb[2]);
    for (int i = 0; i < 3; i++)
        if (va[i] != vb[i])
            return va[i] > vb[i] ? 1 : 0;
    return 0;
}
