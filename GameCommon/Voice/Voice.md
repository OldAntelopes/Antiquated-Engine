Voice (GameCommon\Voice)
------------------------

The pure core of voice chat: a jitter buffer and mix for up to 8 speakers, silence detection (VAD), Opus
packets and SpeexDSP echo cancelling. No audio device, network or UI: the app records and plays the
audio with its own library, moves the packets, and passes the time in. `Voice.h` is the interface and
says which thread may call what.

| File | What |
|---|---|
| `Voice.h` | The interface (`VOICE_CORE_VERSION` 1) |
| `VoiceMix.cpp` | Per-speaker rings, the jitter buffer (start at ~170 ms in hand, skip steady extra delay every 2 s), the mix at a volume up to 200%, diagnostics |
| `VoiceVad.cpp` | Loudness against a noise floor that follows the room; 300 ms hangover |
| `VoiceOpus.cpp` | One encoder (VOIP, 48 kHz mono, 24 kbps, 20 ms, in-band FEC); a decoder per speaker; 16-bit sequence numbers; a lost frame rebuilt (FEC) or guessed (up to 3); late packets dropped |
| `VoiceEcho.cpp` | SpeexDSP's canceller (250 ms tail) and preprocessor against a reference queued as the app pulls its mix; trims a reference that builds up past 150 ms. Uses `std::mutex` |

**Using it:** add the four `.cpp` files to the app's project, and link `Pub\Libs\OpusD.lib` / `Opus.lib`
and `SpeexDspD.lib` / `SpeexDsp.lib` (or reference `Pub\Projects\Opus.vcxproj` and `SpeexDsp.vcxproj`;
both are in `Pub\Libraries.sln`). Headers come from `Pub\Include\opus` and `Pub\Include\speex`, so only
`Pub\Include` needs to be on the include path. Win32 only so far; the code itself is portable C++.

**Tests:** none in Antiquated. The Universal runs all 74 of MitVoice's checks in its UniTests
(`Universal\Tests\UniTests\VoiceCoreTests.cpp`, `UniTestsD.exe --only "Voice core"`).

**Users:** The Universal (voice groups, `Universal\Docs\VoiceGroups.md`, from stage V2). Elemental doesn't
compile it.

Where it came from
------------------

Promoted from Mitgames' `Shared\MitVoice` (interface version 1, as of 3 Nov 2026: echo cancelling, 74
tests), the pure files only: `MitVoiceMix.cpp`, `MitVoiceVad.cpp`, `MitVoiceOpus.cpp`, `MitVoiceEcho.cpp`.
Its Steam voice, miniaudio mic and raylib stream stay in Mitgames. Behaviour is the same; the changes are
names and style:

| MitVoice | Here |
|---|---|
| `MitVoiceMix*`, `MitVoiceVad*`, `MitVoiceOpus*`, `MitVoiceEcho*` | `VoiceMix*`, `VoiceVad*`, `VoiceOpus*`, `VoiceEcho*` |
| `MitVoiceOpusTheirCounts( MITVOICE_MIC_COUNTS* )` (fills only `nTheir*`) | `VoiceOpusCounts( VOICE_OPUS_COUNTS* )` (`nPackets`, `nLost`, `nRecovered`, `nConcealed`, `nLate`, `nUndecoded`) |
| `MITVOICE_*` constants, `MITVOICE_SPEAKER_STATS`, `MITVOICE_ECHO_COUNTS` | `VOICE_*`, `VOICE_SPEAKER_STATS`, `VOICE_ECHO_COUNTS` |
| `MITVOICE_PACKET_BYTES`, the Steam/device functions | Not here |
| Opus and SpeexDSP fetched by CMake | Vendored: `Pub\LibCode\Opus` (1.5.2), `Pub\LibCode\SpeexDsp` (1.2.1) |
| Opus built with SSE/AVX paths (x64) | Plain C (Win32): the same bitstream, slightly different floating-point detail |

Mitgames can switch to this copy when convenient (Universal\Docs\VoiceGroups.md, D1). Until then the two
drift: a fix in one should be made in the other, and this table kept current.
