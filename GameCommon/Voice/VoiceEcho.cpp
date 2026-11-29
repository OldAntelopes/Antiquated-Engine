#include <math.h>
#include <string.h>

#include <mutex>

#include <speex/speex_echo.h>
#include <speex/speex_preprocess.h>

#include "Voice.h"

//----------------------------------------------------------------------
// VoiceEcho.cpp - echo cancelling (see Voice.h). From MitVoice's
// MitVoiceEcho.cpp: SpeexDSP's canceller, then its preprocessor (what echo
// is left, and noise).
//
//   The reference is what we're about to play - the voice mix, handed in
//   as the audio thread pulls it (VoiceEchoReference) - queued until the
//   mic's thread takes a frame of it for each mic frame. The canceller
//   learns how the room delays and colours it on the way to the mic (up to
//   VOICE_ECHO_TAIL_MS) and takes its estimate out.
//
//   It can only cancel what it has already been given, so the reference
//   must be taken no later than its echo reaches the mic. Pulled ahead of
//   playing and taken as the mic delivers, it normally is, by the sound
//   card's buffering plus the room. What's waiting must stay small: if it
//   builds up (a mic stall, two clocks), the reference is late - so past
//   VOICE_ECHO_WAITING_MAX_MS the oldest is dropped, down to half that, and
//   the canceller learns the new delay. With nothing waiting, the mic frame
//   goes through against silence, and is counted.
//
//   The reference is taken under mslVoiceEcho (the caller's audio thread
//   may hold its mix lock while handing it in, so the mic's thread never
//   needs the mix's lock). The canceller itself is only used on the mic's
//   thread. std::mutex rather than GameCommon\Util\Mutex, which is a spin
//   flag and not safe between threads.
//----------------------------------------------------------------------

#define TAIL_SAMPLES		( VOICE_RATE * VOICE_ECHO_TAIL_MS / 1000 )
#define RING_SAMPLES		VOICE_RATE							// 1 s of reference at most
#define WAITING_MAX			( VOICE_RATE * VOICE_ECHO_WAITING_MAX_MS / 1000 )
#define LOUD_REFERENCE		300									// RMS: playing something worth measuring the echo of
#define NOISE_SUPPRESS_DB	-15
#define ECHO_SUPPRESS_DB	-40									// what's left of the echo, while nobody here talks...
#define ECHO_ACTIVE_DB		-15									// ...and while they do (keeps their voice)

static std::mutex				mslVoiceEcho;
static SpeexEchoState*			mspVoiceEchoState = NULL;
static SpeexPreprocessState*	mspVoiceEchoPreprocess = NULL;

// Under mslVoiceEcho
static bool					msbVoiceEchoActive = false;
static int16_t				msaVoiceEchoRing[ RING_SAMPLES ];
static int					msnVoiceEchoRead = 0;
static int					msnVoiceEchoWaiting = 0;
static VOICE_ECHO_COUNTS	msxVoiceEchoCounts;
static double				msdVoiceEchoLoudIn = 0.0;				// mic and output energy, where the reference was loud
static double				msdVoiceEchoLoudOut = 0.0;

static void		VoiceEchoClearCounts( void )
{
	memset( &msxVoiceEchoCounts, 0, sizeof( msxVoiceEchoCounts ) );
	msxVoiceEchoCounts.nLeastWaitingMs = -1;
	msdVoiceEchoLoudIn = 0.0;
	msdVoiceEchoLoudOut = 0.0;
}

/***************************************************************************
 * Function    : VoiceEchoStart
 * Returns     : false if SpeexDSP wouldn't start
 * Description : A fresh canceller (the room may have changed), nothing waiting; the reference is
 *               taken from now. Not while VoiceEchoProcess runs
 ***************************************************************************/
bool	VoiceEchoStart( void )
{
int		nRate = VOICE_RATE;
int		nOn = 1;
int		nDb;

	if ( mspVoiceEchoState == NULL )
	{
		mspVoiceEchoState = speex_echo_state_init( VOICE_FRAME_SAMPLES, TAIL_SAMPLES );
		if ( mspVoiceEchoState == NULL )
		{
			return( false );
		}
		speex_echo_ctl( mspVoiceEchoState, SPEEX_ECHO_SET_SAMPLING_RATE, &nRate );
	}
	else
	{
		speex_echo_state_reset( mspVoiceEchoState );
	}
	if ( mspVoiceEchoPreprocess != NULL )
	{
		speex_preprocess_state_destroy( mspVoiceEchoPreprocess );	// it has no reset
	}
	mspVoiceEchoPreprocess = speex_preprocess_state_init( VOICE_FRAME_SAMPLES, VOICE_RATE );
	if ( mspVoiceEchoPreprocess == NULL )
	{
		return( false );
	}
	speex_preprocess_ctl( mspVoiceEchoPreprocess, SPEEX_PREPROCESS_SET_ECHO_STATE, mspVoiceEchoState );
	speex_preprocess_ctl( mspVoiceEchoPreprocess, SPEEX_PREPROCESS_SET_DENOISE, &nOn );
	nDb = NOISE_SUPPRESS_DB;
	speex_preprocess_ctl( mspVoiceEchoPreprocess, SPEEX_PREPROCESS_SET_NOISE_SUPPRESS, &nDb );
	nDb = ECHO_SUPPRESS_DB;
	speex_preprocess_ctl( mspVoiceEchoPreprocess, SPEEX_PREPROCESS_SET_ECHO_SUPPRESS, &nDb );
	nDb = ECHO_ACTIVE_DB;
	speex_preprocess_ctl( mspVoiceEchoPreprocess, SPEEX_PREPROCESS_SET_ECHO_SUPPRESS_ACTIVE, &nDb );

	std::lock_guard<std::mutex>	xLock( mslVoiceEcho );
	msnVoiceEchoRead = 0;
	msnVoiceEchoWaiting = 0;
	VoiceEchoClearCounts();
	msbVoiceEchoActive = true;
	return( true );
}

/***************************************************************************
 * Function    : VoiceEchoStop
 * Description : The reference is ignored again, and what's waiting dropped
 ***************************************************************************/
void	VoiceEchoStop( void )
{
std::lock_guard<std::mutex>	xLock( mslVoiceEcho );

	msbVoiceEchoActive = false;
	msnVoiceEchoWaiting = 0;
}

/***************************************************************************
 * Function    : VoiceEchoReference
 * Description : What we're about to play, queued for the mic's thread. Any thread
 ***************************************************************************/
void	VoiceEchoReference( const int16_t* pSamples, int nCount )
{
std::lock_guard<std::mutex>	xLock( mslVoiceEcho );
int		nLoop;

	if ( !msbVoiceEchoActive )
	{
		return;
	}
	for ( nLoop = 0; nLoop < nCount; nLoop++ )
	{
		if ( msnVoiceEchoWaiting == RING_SAMPLES )
		{
			msnVoiceEchoRead = ( msnVoiceEchoRead + 1 ) % RING_SAMPLES;		// the mic's stopped taking: the oldest goes
			msnVoiceEchoWaiting--;
		}
		msaVoiceEchoRing[ ( msnVoiceEchoRead + msnVoiceEchoWaiting ) % RING_SAMPLES ] = pSamples[ nLoop ];
		msnVoiceEchoWaiting++;
	}
}

static double	VoiceEchoEnergy( const int16_t* pSamples, int nCount )
{
double	dSum = 0.0;
int		nLoop;

	for ( nLoop = 0; nLoop < nCount; nLoop++ )
	{
		dSum += (double)pSamples[ nLoop ] * pSamples[ nLoop ];
	}
	return( dSum );
}

/***************************************************************************
 * Function    : VoiceEchoProcess
 * Params      : pFrame - VOICE_FRAME_SAMPLES of mic, changed in place
 * Description : Takes a frame of the reference and runs the canceller and preprocessor on the mic
 *               frame. Does nothing before VoiceEchoStart or after VoiceEchoStop. One thread
 ***************************************************************************/
void	VoiceEchoProcess( int16_t* pFrame )
{
int16_t	aReference[ VOICE_FRAME_SAMPLES ];
int16_t	aOut[ VOICE_FRAME_SAMPLES ];
double	dIn;
bool	bLoud;
int		nTake;
int		nLoop;

	if ( ( mspVoiceEchoState == NULL ) || ( mspVoiceEchoPreprocess == NULL ) )
	{
		return;
	}
	{
		std::lock_guard<std::mutex>	xLock( mslVoiceEcho );
		int		nWaitingMs;

		if ( !msbVoiceEchoActive )
		{
			return;
		}
		if ( msnVoiceEchoWaiting > WAITING_MAX )
		{
			msxVoiceEchoCounts.nTrims++;
			msxVoiceEchoCounts.nTrimmedMs += ( ( msnVoiceEchoWaiting - WAITING_MAX / 2 ) * 1000 ) / VOICE_RATE;
			msnVoiceEchoRead = ( msnVoiceEchoRead + msnVoiceEchoWaiting - WAITING_MAX / 2 ) % RING_SAMPLES;	// built up: the reference is late, drop the oldest
			msnVoiceEchoWaiting = WAITING_MAX / 2;
		}
		nTake = ( msnVoiceEchoWaiting < VOICE_FRAME_SAMPLES ) ? msnVoiceEchoWaiting : VOICE_FRAME_SAMPLES;
		for ( nLoop = 0; nLoop < nTake; nLoop++ )
		{
			aReference[ nLoop ] = msaVoiceEchoRing[ msnVoiceEchoRead ];
			msnVoiceEchoRead = ( msnVoiceEchoRead + 1 ) % RING_SAMPLES;
		}
		msnVoiceEchoWaiting -= nTake;
		memset( aReference + nTake, 0, sizeof( int16_t ) * (size_t)( VOICE_FRAME_SAMPLES - nTake ) );
		msxVoiceEchoCounts.nFrames++;
		msxVoiceEchoCounts.nNoReferenceMs += ( ( VOICE_FRAME_SAMPLES - nTake ) * 1000 ) / VOICE_RATE;
		nWaitingMs = ( msnVoiceEchoWaiting * 1000 ) / VOICE_RATE;
		msxVoiceEchoCounts.nWaitingMs = nWaitingMs;
		msxVoiceEchoCounts.nMostWaitingMs = ( nWaitingMs > msxVoiceEchoCounts.nMostWaitingMs ) ? nWaitingMs : msxVoiceEchoCounts.nMostWaitingMs;
		if ( ( msxVoiceEchoCounts.nLeastWaitingMs < 0 ) || ( nWaitingMs < msxVoiceEchoCounts.nLeastWaitingMs ) )
		{
			msxVoiceEchoCounts.nLeastWaitingMs = nWaitingMs;
		}
	}

	dIn = VoiceEchoEnergy( pFrame, VOICE_FRAME_SAMPLES );
	bLoud = VoiceEchoEnergy( aReference, VOICE_FRAME_SAMPLES ) > (double)LOUD_REFERENCE * LOUD_REFERENCE * VOICE_FRAME_SAMPLES;
	speex_echo_cancellation( mspVoiceEchoState, pFrame, aReference, aOut );
	speex_preprocess_run( mspVoiceEchoPreprocess, aOut );
	memcpy( pFrame, aOut, sizeof( aOut ) );

	if ( bLoud )
	{
		std::lock_guard<std::mutex>	xLock( mslVoiceEcho );
		msdVoiceEchoLoudIn += dIn;
		msdVoiceEchoLoudOut += VoiceEchoEnergy( pFrame, VOICE_FRAME_SAMPLES );
		msxVoiceEchoCounts.nLoudMs += ( VOICE_FRAME_SAMPLES * 1000 ) / VOICE_RATE;
	}
}

/***************************************************************************
 * Function    : VoiceEchoCounts
 * Description : The canceller's counts since the last reset; bReset counts afresh (keeping what's
 *               waiting now)
 ***************************************************************************/
void	VoiceEchoCounts( VOICE_ECHO_COUNTS* pOut, bool bReset )
{
std::lock_guard<std::mutex>	xLock( mslVoiceEcho );

	*pOut = msxVoiceEchoCounts;
	pOut->nRemovedDb = ( ( msdVoiceEchoLoudIn > 0.0 ) && ( msdVoiceEchoLoudOut > 0.0 ) ) ? (int)( 10.0 * log10( msdVoiceEchoLoudIn / msdVoiceEchoLoudOut ) + 0.5 ) :
					   ( ( msdVoiceEchoLoudIn > 0.0 ) ? 99 : 0 );
	if ( pOut->nLeastWaitingMs < 0 )
	{
		pOut->nLeastWaitingMs = 0;
	}
	if ( bReset )
	{
		VoiceEchoClearCounts();
		msxVoiceEchoCounts.nWaitingMs = pOut->nWaitingMs;
	}
}
