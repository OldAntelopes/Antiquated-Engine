SpeexDSP 1.2.1 (vendored)
-------------------------

The Speex DSP library (echo canceller, preprocessor, resampler, jitter buffer), from
https://downloads.xiph.org/releases/speex/speexdsp-1.2.1.tar.gz
(SHA-256 8c777343e4a6399569c72abc38a95b24db56882c83dbdb6c6424a5f4aeb54d3d). BSD licence: `COPYING`.
Read-only: don't edit these files; update by replacing them from a newer release.

Used by `GameCommon\Voice` (Voice.md). Built by `Pub\Projects\SpeexDsp.vcxproj` into `Pub\Libs\SpeexDspD.lib` /
`SpeexDsp.lib` (Win32, /MTd and /MT, warnings off), in `Pub\Libraries.sln`. Only the echo canceller and preprocessor
are compiled: `mdf.c preprocess.c filterbank.c fftwrap.c smallft.c`, with `FLOATING_POINT USE_SMALLFT EXPORT=
_USE_MATH_DEFINES`. The rest of `libspeexdsp` is kept (not compiled) for later use.

What was kept from the release: `libspeexdsp` (less its `test*.c`), `COPYING`, `AUTHORS`, `README`. The public headers
(`include\speex\*.h`) are in `Pub\Include\speex`, plus `speexdsp_config_types.h`, written by hand in place of the
configure-generated one (stdint types).

Not the old Speex codec: The Universal's `libspeex.lib` (dead `VoiceComms`) is a different library and shares no
symbols with this one.
