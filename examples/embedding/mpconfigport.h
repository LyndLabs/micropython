/*
 * mpconfigport.h - Edge AI Foundation Badge MicroPython embed configuration.
 *
 * Pinned MicroPython: v1.28.0 (ports/embed). See
 * docs/spec/micropython_integration_spec_v1.md.
 *
 * M0 scope: minimal embed config - core VM + compiler + GC only, no
 * filesystem, no extra modules, no badge module. This file is OURS and
 * lives in-tree (it is the input to the embed codegen and the compile);
 * later phases grow it (vfs, asyncio, the common stdlib set, etc.) as the
 * spec phases land. Keep it portable: nothing here may assume badge
 * hardware - the core stays project-agnostic (spec sec 4.9).
 */
#ifndef EDGE_AI_MICROPYTHON_MPCONFIGPORT_H
#define EDGE_AI_MICROPYTHON_MPCONFIGPORT_H

/* Define NDEBUG here (not via a compile flag): the embed port's embed_util.c
 * defines __assert_func under `#ifndef NDEBUG`, which collides with ESP-IDF's
 * libc at link. A -DNDEBUG compile flag does NOT reach the compile under
 * PlatformIO's codemodel build path, but this header is #included by every
 * MicroPython source (via mpconfig.h) before that guard is evaluated, so the
 * define always lands. It also makes MicroPython's internal asserts no-ops,
 * which is fine for vendored code. (Harmless on the idf.py build path too.) */
#ifndef NDEBUG
#define NDEBUG
#endif

/* Common MicroPython embed-port configuration (provided by ports/embed). */
#include <port/mpconfigport_common.h>

/* CORE_FEATURES - the standard MicroPython baseline. The embed port's common
   config starts at ROM_LEVEL_MINIMUM (all optional features off); MINIMUM is
   too bare for user scripting - it compiles out `%` string formatting, slicing
   (`a[0:2]` is a SyntaxError), set / enumerate / min / max / reversed /
   property, type.__name__, and the filesystem `import` statement. CORE_FEATURES
   turns all of those on (plus const-folding and the GC alloc threshold) and is
   what the spec's "core only" footprint actually means. EXTRA / EVERYTHING
   features (memoryview, frozenset, str.center/partition/splitlines, help) stay
   off. Some explicit enables below are now CORE defaults; they are kept and
   pinned for documentation (and the values they need, e.g. SYS_PLATFORM). */
#define MICROPY_CONFIG_ROM_LEVEL                (MICROPY_CONFIG_ROM_LEVEL_CORE_FEATURES)

#define MICROPY_ENABLE_COMPILER                 (1)
#define MICROPY_ENABLE_GC                       (1)
#define MICROPY_PY_GC                           (1)

/* M1: the REPL. Pin the REPL helpers, the KeyboardInterrupt exception, and the
   `sys` module (their upstream sources - shared/runtime/pyexec.c,
   shared/readline/readline.c, shared/runtime/interrupt_char.c - are vendored by
   tools/mp_regen.sh). */
#define MICROPY_PY_SYS                          (1)  /* import sys; sys.implementation */
/* sys.platform / sys.implementation._machine. mpconfig.h has no default for
   this (each port supplies it); without it modsys.c fails to compile. */
#define MICROPY_PY_SYS_PLATFORM                 "badge"
#define MICROPY_HELPER_REPL                     (1)  /* py/repl.c: continue/auto-complete */
#define MICROPY_REPL_AUTO_INDENT                (1)  /* auto-indent compound statements */
#define MICROPY_KBD_EXCEPTION                   (1)  /* Ctrl-C -> KeyboardInterrupt */

/* readline emits VT100 escapes for in-line cursor editing. It defines the
   cursor-move/erase helpers itself under this flag (using mp_hal_stdout_tx_strn,
   which the transport seam provides) but calls them unconditionally, so it must
   be 1 - any real terminal and mpremote handle the escapes. The raw/cooked
   stdio mode switch is a host-terminal concept we do not need (the device is
   always "raw"); leaving it off compiles out the mp_hal_stdio_mode_* calls. */
#define MICROPY_HAL_HAS_VT100                   (1)
#define MICROPY_HAL_HAS_STDIO_MODE_SWITCH       (0)

/* readline stores its history through MP_STATE_PORT(readline_hist). The embed
   common config does not define MP_STATE_PORT; every upstream port maps it to
   MP_STATE_VM (port root pointers live in the VM state), so do the same. */
#define MP_STATE_PORT                           MP_STATE_VM

/* M2: filesystem. ESP-IDF's FatFs is the ONE filesystem: the C firmware mounts
   the badge's `vfs` flash partition with esp_vfs_fat (IDF fatfs + wear
   levelling) at a newlib path, and MicroPython reaches the SAME mount through
   the POSIX VFS - os/open call newlib open()/opendir(), which ESP-IDF routes to
   that fatfs. So C stays in charge of the volume and both C and Python share it,
   with a single FatFs in the image (MicroPython's own oofatfs is NOT vendored -
   two FatFs would clash at link). The VFS layer + os module + vfs_posix are
   vendored via tools/mp_regen.sh, scanned for qstrs via tools/mp_embed_fs.mk. */
#define MICROPY_VFS                             (1)
#define MICROPY_PY_VFS                          (1)  /* the `vfs` module: mount / VfsPosix */
#define MICROPY_VFS_POSIX                       (1)  /* FS via the C/newlib POSIX API */
#define MICROPY_READER_VFS                      (1)  /* the reader that loads .py from the VFS */
/* The `import` statement only searches the filesystem when this is on (a CORE
   default, pinned here because it is load-bearing). Without it `import mod`
   consults only builtin/frozen modules and never calls mp_import_stat -
   open()/os work but `import` off the FS silently fails; direct
   mp_import_stat callers like pyexec_file_if_exists (boot.py/main.py auto-run)
   work regardless, which is why it was easy to miss. Modules also need
   absolute sys.path entries (set in mp_embed_vfs.c) since ESP-IDF newlib has
   no cwd. Needed for user modules and M5 frozen shadowing. */
#define MICROPY_ENABLE_EXTERNAL_IMPORT          (1)
#define MICROPY_PY_OS                           (1)  /* os.listdir / mkdir / ... */
#define MICROPY_PY_IO                           (1)  /* open() file objects */
#define MICROPY_ENABLE_FINALISER                (1)  /* close files on GC */
#define MICROPY_PY_BUILTINS_BYTEARRAY           (1)  /* general buffers */

/* M3: the `time` module (time.sleep / sleep_ms / ticks_ms / ticks_us /
   ticks_diff). Off below BASIC_FEATURES; modtime.c needs only our mp_hal
   ticks/delay (no port include file, no epoch - the gmtime/localtime/time()
   family stays off). Vendored by tools/mp_regen.sh, scanned by
   tools/mp_embed_fs.mk. */
#define MICROPY_PY_TIME                         (1)

/* vfs_posix.c retries EINTR'd POSIX syscalls through this port macro (normally
   supplied by a port's mphalport.h). We are single-threaded (no GIL), so just
   retry on EINTR after servicing pending exceptions (e.g. KeyboardInterrupt).
   It must declare `err` - the call sites reference it in their raise clause.
   Expanded only inside vfs_posix.c, which includes <errno.h> + py/runtime.h. */
#define MP_HAL_RETRY_SYSCALL(ret, syscall, raise_clause) \
    {                                                    \
        for (;;) {                                       \
            ret = syscall;                               \
            if (ret == -1) {                             \
                int err = errno;                         \
                if (err == EINTR) {                      \
                    mp_handle_pending(true);             \
                    continue;                            \
                }                                        \
                raise_clause;                            \
            }                                            \
            break;                                       \
        }                                                \
    }

/* Xtensa (ESP32-S3) has no register-grab in the generic gc helper, so use
   the setjmp-based fallback for the GC's conservative register/stack scan.
   (The host build's native arch had direct support; the device does not.) */
#define MICROPY_GCREGS_SETJMP                   (1)

/* Enable the C-stack depth check so deep Python recursion raises a clean
   RuntimeError instead of overflowing the mp_vm FreeRTOS task stack and
   corrupting memory. mp_embed.c sets the limit from the task stack size.
   Required by the isolation invariant: Python must never crash the system. */
#define MICROPY_STACK_CHECK                     (1)

/* Use the PORTABLE setjmp-based NLR instead of the Xtensa assembly NLR.
   On-device, the arch NLR delivered a corrupt nlr.ret_val for a raised
   exception (its object pointer was garbage -> LoadProhibited reading
   exc->type / corrupt-type on PSRAM). setjmp/longjmp (newlib) correctly
   saves+restores the Xtensa windowed registers, which the bare embed build's
   assembly path was mishandling. */
#define MICROPY_NLR_SETJMP                      (1)

#endif /* EDGE_AI_MICROPYTHON_MPCONFIGPORT_H */
