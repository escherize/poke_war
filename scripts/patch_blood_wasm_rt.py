#!/usr/bin/env python3
"""
Adapts Blood's freestanding wasm32-unknown-unknown runtime IR (0021-rt.ll)
for linking with Emscripten's libc + dlmalloc + raylib WebGL/Audio runtime.

Replaces freestanding libc stubs with external declarations so Emscripten's
real libc owns memory, stdio, and pthreads, and routes blood_alloc/blood_free
through posix_memalign/free.
"""
import re
import sys

LIBC_SYMS = {
    "malloc", "free", "posix_memalign", "calloc", "realloc",
    "memcpy", "memmove", "memset", "strlen", "memcmp", "memchr", "strcmp",
    "fma", "fmaf", "fmod", "fmodf",
    "clock_gettime", "mmap", "mprotect", "munmap", "madvise",
    "dlsym", "getenv", "__errno_location",
    "printf", "dprintf", "fflush", "putchar", "write", "dup2",
    "snprintf", "strtoll", "strtoull", "strtod", "_exit",
    "pthread_create", "pthread_join", "pthread_detach",
    "pthread_attr_init", "pthread_attr_setstacksize", "pthread_attr_setguardsize", "pthread_attr_destroy",
    "pthread_mutex_init", "pthread_mutex_lock", "pthread_mutex_unlock", "pthread_mutex_destroy",
    "getpid", "sched_yield", "sysconf", "sched_getaffinity",
}

def main():
    if len(sys.argv) != 2:
        sys.exit("usage: patch_blood_wasm_rt.py <path/to/0021-rt.ll>")
    path = sys.argv[1]
    with open(path, "r") as f:
        lines = f.readlines()

    out = []
    i = 0
    while i < len(lines):
        line = lines[i]
        m = re.match(r'^define\s+.*?@([A-Za-z0-9_.$]+)\s*\((.*)\)\s*(.*?)\{\s*$', line)
        if m:
            name = m.group(1)
            if name in LIBC_SYMS:
                raw_header = line[:line.rfind('{')].strip()
                raw_header = re.sub(r'^define\s+(?:private\s+|internal\s+|hidden\s+|dso_local\s+)*', 'declare ', raw_header)
                raw_header = re.sub(r'\s+#\d+$', '', raw_header)
                raw_header = re.sub(r'\s+%[A-Za-z0-9_.$]+', '', raw_header)
                out.append(raw_header + '\n')
                i += 1
                while i < len(lines) and not lines[i].startswith('}'):
                    i += 1
                i += 1
                continue
            elif name == "blood_alloc":
                out.append(
                    'define hidden ptr @blood_alloc(i32 %size, i32 %align) #0 {\n'
                    'entry:\n'
                    '  %slot = alloca ptr, align 4\n'
                    '  store ptr null, ptr %slot, align 4\n'
                    '  %al = call i32 @llvm.umax.i32(i32 %align, i32 16)\n'
                    '  %sz = call i32 @llvm.umax.i32(i32 %size, i32 1)\n'
                    '  %rc = call i32 @posix_memalign(ptr %slot, i32 %al, i32 %sz)\n'
                    '  %p = load ptr, ptr %slot, align 4\n'
                    '  %ok = icmp eq i32 %rc, 0\n'
                    '  %res = select i1 %ok, ptr %p, ptr null\n'
                    '  ret ptr %res\n'
                    '}\n'
                )
                i += 1
                while i < len(lines) and not lines[i].startswith('}'):
                    i += 1
                i += 1
                continue
            elif name == "blood_free":
                out.append(
                    'define hidden void @blood_free(ptr %p, i32 %size) #0 {\n'
                    'entry:\n'
                    '  tail call void @free(ptr %p)\n'
                    '  ret void\n'
                    '}\n'
                )
                i += 1
                while i < len(lines) and not lines[i].startswith('}'):
                    i += 1
                i += 1
                continue
        out.append(line)
        i += 1

    with open(path, "w") as f:
        f.writelines(out)

if __name__ == "__main__":
    main()
