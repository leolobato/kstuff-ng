#pragma once

/* The Playden build of kstuff-ng: the upstream version, then -playden.N. */
#define KSTUFF_PLAYDEN_VERSION "1.01-playden.1"

/* kekcall 9 answers this identity and changes nothing. A kstuff without it answers ENOSYS, so the call becomes a
 * plain getppid and returns a process ID, which never has this magic in its upper half.
 *   bits 63..32  KSTUFF_PLAYDEN_MAGIC ("PLDY")
 *   bits 31..16  upstream version, 0x0101 = 1.01
 *   bits 15..0   Playden build number N */
#define KSTUFF_PLAYDEN_KEKCALL 9
#define KSTUFF_PLAYDEN_MAGIC 0x504c4459ull
#define KSTUFF_PLAYDEN_UPSTREAM 0x0101ull
#define KSTUFF_PLAYDEN_BUILD 1ull
#define KSTUFF_PLAYDEN_IDENTITY \
    ((KSTUFF_PLAYDEN_MAGIC << 32) | (KSTUFF_PLAYDEN_UPSTREAM << 16) | KSTUFF_PLAYDEN_BUILD)
