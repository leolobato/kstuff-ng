# kstuff-ng, Playden build

This is a build of [EchoStretch/kstuff-ng](https://github.com/EchoStretch/kstuff-ng) made for
[Playden](https://github.com/leolobato/playden-ps5). It is **not** an official kstuff-ng release. Report problems with
this build to Playden, not to the kstuff-ng authors.

The launch notification says `Welcome To Kstuff NG 1.01-playden.N` and `Playden build, not an official release`, so you
can tell which payload is loaded.

## What it adds

Upstream kstuff-ng 1.01 (`df68024`) plus two kekcalls:

- **kekcall 8: raw syscalls as SIGSYS, per process.** Some copy protection (Denuvo) issues x86-64 `syscall`
  instructions straight from game code. The PS5 kernel ends a process that does that. A process that calls kekcall 8
  from libkernel gets `SIGSYS` for those syscalls instead, and its own handler can serve them. Only the calling process
  changes. Playden's runtime kit asks for it at the start of each game. Other processes, and payloads that never call
  kekcall 8, behave as on upstream kstuff-ng.

- **kekcall 9: identify the Playden build.** Read-only: it returns `0x504c4459` ("PLDY") in the upper 32 bits, the
  upstream version in bits 31–16 (`0x0101` = 1.01) and the Playden build number N in bits 15–0 (see
  `include/playden-build.h`). Playden calls it to tell players whether this payload is loaded. On a kstuff without it the
  call is a plain `getppid` and returns a process ID.

A runtime kit that asks for kekcall 8 also works on stock kstuff-ng or kstuff-lite: they treat the call as a plain
`getppid`, and games that do not need it run as before.

## Versions

`<upstream version>-playden.<N>`, for example `1.01-playden.1`. Releases on this repository carry `kstuff.elf` and
its SHA-256.

## Building

As upstream: `make` with `PS5_PAYLOAD_SDK` set to the [PS5 Payload SDK](https://github.com/ps5-payload-dev/sdk).

## Credits and license

kstuff-ng is by EchoStretch, Drakmor, ArkSama and Fuuko, based on sleirsgoevy's ps5-kstuff. GPL-3.0, see `LICENSE`.
