/*
 * wapp_paths.h -- checks on a path a picker handed back (fs.picked).
 *
 * wpath_whole_storage(path): true for a folder that is everything on the
 * machine, private files included: the file system's top, a phone's own
 * storage (/storage/emulated/0, /sdcard), /data, or a person's whole home
 * (/home/<name>, /Users/<name>). A memory card and any folder below those
 * are fine. Any wapp that shares what a picker returns refuses those.
 *
 * Header-only, no libc: every function is static inline.
 */
#ifndef WAPP_PATHS_H
#define WAPP_PATHS_H

static inline int wpath__eq(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

static inline int wpath__starts(const char *s, const char *p)
{
    while (*p) if (*s++ != *p++) return 0;
    return 1;
}

static inline int wpath_whole_storage(const char *path)
{
    char p[1024];
    unsigned n = 0;
    while (path[n] && n < sizeof p - 1) { p[n] = path[n]; n++; }
    p[n] = 0;
    while (n > 1 && p[n - 1] == '/') p[--n] = 0;
    static const char *const tops[] = {"/", "/storage/emulated/0", "/storage/emulated", "/sdcard",
                                       "/storage/self/primary", "/data", "/home", "/root", "/Users", 0};
    for (int i = 0; tops[i]; i++) if (wpath__eq(p, tops[i])) return 1;
    if (wpath__starts(p, "/home/") || wpath__starts(p, "/Users/")) {
        const char *q = p + (p[1] == 'h' ? 6 : 7);
        while (*q && *q != '/') q++;
        if (!*q) return 1;
    }
    return 0;
}

#endif
