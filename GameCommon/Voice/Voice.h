#ifndef GAMECOMMON_VOICE_H
#define GAMECOMMON_VOICE_H

//----------------------------------------------------------------------
// Voice - the pure core of voice chat: a jitter buffer and mix for up to
// VOICE_MAX_SPEAKERS, silence detection (VAD), Opus packets and echo
// cancelling (SpeexDSP).
//
//   No device, no network, no UI: the caller records and plays the audio
//   (its own audio library), moves the packets (Steam P2P or whatever) and
//   passes the time in, so every part can be tested offline.
//
//   Promoted from Mitgames' MitVoice (Shared\MitVoice, interface version 1,
//   3 Nov 2026, its 74 tests) for The Universal's voice groups. The names
//   are MitVoice's with "Mit" dropped (MitVoiceMixPull is VoiceMixPull) -
//   GameCommon\Voice\Voice.md has the list. Same behaviour.
//
//   Needs Pub\Libs Opus[D].lib and SpeexDsp[D].lib (Pub\Projects\Opus.vcxproj,
//   SpeexDsp.vcxproj; vendored in Pub\LibCode\Opus and SpeexDsp). Add the four
//   .cpp files here to the app's project, as with any GameCommon module.
//
//   Threads:
//     VoiceMix*  isn't locked: the caller holds one lock round everything that
//                touches the mix (its audio thread pulls, its main thread queues).
//     VoiceVad*, VoiceOpusInit/Encode/Packet  one thread (the mic's).
//     VoiceOpusDecode/Forget/Reset/Counts     one thread (the receiver's).
//     VoiceEcho* lock themselves: VoiceEchoReference from any thread, the rest
//                from the mic's thread.
//
//   The caller can check the version it was built against:
//     static_assert( VOICE_CORE_VERSION == 1, "Voice core interface changed" );
//----------------------------------------------------------------------

#include <stdint.h>

#define VOICE_CORE_VERSION			1

#define VOICE_MAX_SPEAKERS			8
#define VOICE_RATE					48000		// samples a second: the mix, the mic and Opus
#define VOICE_FRAME_SAMPLES			960			// 20 ms at VOICE_RATE: one Opus frame per packet
#define VOICE_OPUS_BYTES			402			// a packet at most: a 16-bit sequence number and one Opus frame
#define VOICE_GAIN					2			// VoiceMixQueue's gain (Steam's voice is quiet: x2)
#define VOICE_OPUS_GAIN				1			// our own mic isn't: queue its decoded speech with VoiceMixQueueGain( ..., VOICE_OPUS_GAIN )
#define VOICE_VOLUME_MAX			20			// VoiceMixSetVolume: tenths, so up to 200%
#define VOICE_TALKING_SECONDS		0.3			// "is talking" for this long after their last packet
#define VOICE_RING_SECONDS			2			// queued per speaker at most (more means we've fallen behind)
#define VOICE_CHUNK_SAMPLES			1024		// the mix works in chunks of this; part of the jitter buffer's target
#define VOICE_TUNED_RATE			24000		// where the jitter buffer was tuned (Steam's rate): its target is kept the same time
#define VOICE_SHORT_GAP_SECONDS		0.5			// ran dry and started again within this: a late packet (heard as chop), not a pause
#define VOICE_VAD_HANGOVER			15			// frames still sent after the last speech (300 ms): word ends aren't clipped
#define VOICE_ECHO_TAIL_MS			250			// the longest echo the canceller learns (rooms, and Bluetooth's delay)
#define VOICE_ECHO_WAITING_MAX_MS	150			// reference waiting longer than this is late: the oldest dropped, down to half

//----------------------------------------------------------------------
// The jitter buffer and mix (VoiceMix.cpp)
//   Each speaker's decoded speech queues in their own ring. A speaker starts
//   playing once VoiceMixTarget() samples are in hand and pauses when their
//   ring runs dry; every 2 s, if a ring never fell below the target, the
//   excess is steady delay and is skipped. The mix adds everyone together at
//   the volume, held at full scale. The ninth speaker takes the slot of the
//   one heard from longest ago.
//----------------------------------------------------------------------

typedef struct
{
	uint64_t	ullWho;
	int			nPackets;				// queued
	int			nQueuedMs;				// waiting now
	int			nMostQueuedMs;			// the most waiting at once
	int			nDryOuts;				// ran dry while playing (the end of every word does)
	int			nShortGaps;				// ...and started again within VOICE_SHORT_GAP_SECONDS: chop
	int			nShortGapMs;			// those gaps added up
	int			nLongestGapMs;			// and the longest
	int			nSkips;					// steady extra delay skipped
	int			nSkippedMs;
	int			nLostMs;				// the ring was full: the oldest lost
} VOICE_SPEAKER_STATS;

extern void		VoiceMixReset( int nRate );				// forget everyone; samples a second (up to VOICE_RATE). The volume is kept
extern void		VoiceMixQueue( uint64_t ullWho, const int16_t* pSamples, int nCount, double dNow );					// x VOICE_GAIN, held at full scale
extern void		VoiceMixQueueGain( uint64_t ullWho, const int16_t* pSamples, int nCount, double dNow, int nGain );	// x nGain
extern void		VoiceMixTick( double dNow );				// the jitter buffers: start once there's enough, skip steady extra delay. Before every pull
extern void		VoiceMixPull( int16_t* pOut, int nCount );	// the next nCount samples, everyone mixed (silence if nobody)
extern bool		VoiceMixTalking( uint64_t ullWho, double dNow );
extern void		VoiceMixForget( uint64_t ullWho );			// muted or gone: stop mid-word, free their slot
extern int		VoiceMixQueued( uint64_t ullWho );			// samples waiting (-1 if they've no slot)
extern int		VoiceMixSkips( void );						// times a buffer skipped ahead, since the reset
extern void		VoiceMixSetVolume( int nTenths );			// 0..VOICE_VOLUME_MAX: 10 as heard, 20 twice as loud
extern int		VoiceMixVolume( void );
extern int		VoiceMixTarget( void );					// samples in hand before a speaker starts playing
extern int		VoiceMixSpeakerStats( VOICE_SPEAKER_STATS* pOut, int nMax, bool bReset );	// the speakers with slots; bReset counts afresh

//----------------------------------------------------------------------
// Silence detection (VoiceVad.cpp)
//   A frame is speech when it's well above the noise floor, which follows
//   the room. Speech, and VOICE_VAD_HANGOVER frames after it, are sent; the
//   rest isn't, so the talking lights and the jitter buffer see silence as
//   nothing arriving.
//----------------------------------------------------------------------

extern void		VoiceVadReset( void );
extern bool		VoiceVadFrame( const int16_t* pFrame, int nCount );		// true: send this frame
extern bool		VoiceVadSpeech( void );					// the last frame was speech itself (not the hangover)
extern int		VoiceVadFloor( void );						// the noise floor (RMS)

//----------------------------------------------------------------------
// Opus packets (VoiceOpus.cpp): VOIP, VOICE_RATE mono, 24 kbps, 20 ms
// frames, in-band FEC.
//   A packet: [ sequence, 16 bits, low byte first ][ one Opus frame ].
//   Only frames that are sent get a number, so a gap is a loss, never a
//   pause: the frame just before is rebuilt from this one's spare copy
//   (FEC), up to 3 before that are guessed (concealment), older are missing.
//----------------------------------------------------------------------

typedef struct
{
	int			nPackets;				// theirs, decoded in order
	int			nLost;					// frames missing between their packets
	int			nRecovered;				// ...rebuilt from the next packet's spare copy (FEC)
	int			nConcealed;				// ...or guessed (Opus's concealment)
	int			nLate;					// arrived after a later one, or twice: dropped
	int			nUndecoded;				// too short, or Opus couldn't
} VOICE_OPUS_COUNTS;

// Mine: one encoder. Encode every frame (its state stays continuous); number only the ones sent
extern bool		VoiceOpusInit( void );						// false if Opus wouldn't start
extern int		VoiceOpusEncode( const int16_t* pFrame, uint8_t* pOut, int nMax );		// VOICE_FRAME_SAMPLES in; Opus bytes out (no sequence), 0 on failure
extern int		VoiceOpusPacket( const uint8_t* pOpus, int nOpus, uint8_t* pOut, int nMax );	// the next sequence number in front; 0 if it won't fit

// Theirs: a decoder each (VOICE_MAX_SPEAKERS). Returns the samples made: this frame, plus the
// lost ones before it (FEC for the one just before, concealment before that, up to 3 frames)
extern int		VoiceOpusDecode( uint64_t ullFrom, const uint8_t* pData, int nBytes, int16_t* pOut, int nMax );
extern void		VoiceOpusForget( uint64_t ullFrom );
extern void		VoiceOpusReset( void );					// forget everyone (theirs; my sequence goes on) and the counts
extern void		VoiceOpusCounts( VOICE_OPUS_COUNTS* pOut, bool bReset );

//----------------------------------------------------------------------
// Echo cancelling (VoiceEcho.cpp): SpeexDSP's canceller and preprocessor
// (what echo is left, and noise) on each mic frame, against a reference -
// what we're about to play, handed in as the audio thread pulls it.
//----------------------------------------------------------------------

typedef struct
{
	int			nFrames;				// mic frames through the canceller
	int			nNoReferenceMs;			// ...against silence, the reference not there yet
	int			nTrims;					// the reference built up and the oldest was dropped
	int			nTrimmedMs;
	int			nWaitingMs;				// reference waiting now (after the last frame took its share)...
	int			nLeastWaitingMs;		// ...and the least and most since the reset
	int			nMostWaitingMs;
	int			nLoudMs;				// frames where the reference was loud (the echo was worth measuring)...
	int			nRemovedDb;				// ...and how much quieter the mic came out in them (rough: the near voice counts too)
} VOICE_ECHO_COUNTS;

extern bool		VoiceEchoStart( void );					// a fresh canceller, nothing waiting; the reference is taken from now. Not while VoiceEchoProcess runs
extern void		VoiceEchoStop( void );						// the reference is ignored again
extern void		VoiceEchoReference( const int16_t* pSamples, int nCount );	// about to play (any thread)
extern void		VoiceEchoProcess( int16_t* pFrame );		// VOICE_FRAME_SAMPLES of mic, in place: echo and noise taken out. One thread
extern void		VoiceEchoCounts( VOICE_ECHO_COUNTS* pOut, bool bReset );

#endif
