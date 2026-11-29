Opus 1.5.2 (vendored)
---------------------

The Opus audio codec, from https://downloads.xiph.org/releases/opus/opus-1.5.2.tar.gz
(SHA-256 65c1d2f78b9f2fb20082c38cbe47c951ad5839345876e46941612ee87f9a7ce1). BSD licence: `COPYING`.
Read-only: don't edit these files; update by replacing them from a newer release.

Used by `GameCommon\Voice` (Voice.md). Built by `Pub\Projects\Opus.vcxproj` into `Pub\Libs\OpusD.lib` / `Opus.lib`
(Win32, /MTd and /MT, warnings off), in `Pub\Libraries.sln`.

What was kept from the release: `celt`, `silk`, `silk\float` and `src` (the `.c` and `.h` files), `COPYING`, `AUTHORS`,
`README`. The public headers (`include\*.h`) are in `Pub\Include\opus`.

Left out: `dnn` (deep PLC, DRED, OSCE: off by default), the fixed-point build, the ARM, MIPS and x86 SIMD
paths, tests, demos, docs and the build systems. The library is plain C, floating point, as CMake builds it without
SIMD. Defines (in the project): `OPUS_BUILD USE_ALLOCA HAVE_LRINT HAVE_LRINTF DISABLE_DEBUG_FLOAT ENABLE_HARDENING
PACKAGE_VERSION="1.5.2" comb_filter=opus_celt_comb_filter` (the last renames CELT's one global that clashes with the old Speex in
The Universal's client). The source list is CMake's for this configuration (every `.c` kept here).
