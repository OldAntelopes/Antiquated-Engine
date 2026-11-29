#include <math.h>

#include "Voice.h"

//----------------------------------------------------------------------
// VoiceVad.cpp - silence detection (see Voice.h). From MitVoice's
// MitVoiceVad.cpp. Steam's voice sent nothing between words; the talking
// lights and the jitter buffer (dry-outs, restarts, skips) expect that.
//
//   Each frame's loudness (RMS) against a noise floor that follows the
//   room: down quickly (a quiet moment between syllables shows the room),
//   up slowly (a fan turning on is noise once it's been there a few
//   seconds). Speech is well above the floor and above a level a mic's
//   hiss never reaches. After speech, VOICE_VAD_HANGOVER frames more are
//   sent so the ends of words aren't clipped.
//
//   Simple on purpose: SpeexDSP's preprocessor has its own, which can
//   replace this if it proves better.
//----------------------------------------------------------------------

#define FLOOR_LOWEST		30			// RMS: a floor never below this (a dead-quiet mic would make every click speech)
#define SPEECH_LOWEST		200			// RMS (about -44 dBFS): quieter is never speech
#define SPEECH_OVER_FLOOR	3			// speech is at least this many times the floor (about +10 dB)
#define FLOOR_DOWN			8			// the floor moves 1/8 of the way down to a quieter frame...
#define FLOOR_UP			512			// ...and 1/512 of the way up (about 10 s at 50 frames a second; a steady noise stops being speech in ~3 s)
#define FLOOR_LEARN_FRAMES	25			// the first 0.5 s, it moves up as fast as down: a mic often starts with a moment of nothing

static int		msnVoiceVadFloor = -1;			// -1: not known yet (the first frame sets it)
static int		msnVoiceVadFrames = 0;
static int		msnVoiceVadHangover = 0;
static bool		msbVoiceVadSpeech = false;

/***************************************************************************
 * Function    : VoiceVadReset
 * Description : Forgets the room: the next frame starts the noise floor again
 ***************************************************************************/
void	VoiceVadReset( void )
{
	msnVoiceVadFloor = -1;
	msnVoiceVadFrames = 0;
	msnVoiceVadHangover = 0;
	msbVoiceVadSpeech = false;
}

/***************************************************************************
 * Function    : VoiceVadFrame
 * Params      : pFrame, nCount - one frame of mic samples
 * Returns     : true if this frame should be sent (speech, or the hangover after it)
 ***************************************************************************/
bool	VoiceVadFrame( const int16_t* pFrame, int nCount )
{
double	dSum = 0.0;
int		nRms;
int		nLoop;

	if ( nCount <= 0 )
	{
		return( false );
	}
	for ( nLoop = 0; nLoop < nCount; nLoop++ )
	{
		dSum += (double)pFrame[ nLoop ] * (double)pFrame[ nLoop ];
	}
	nRms = (int)sqrt( dSum / nCount );

	if ( msnVoiceVadFloor < 0 )
	{
		msnVoiceVadFloor = nRms;
	}
	else if ( nRms < msnVoiceVadFloor )
	{
		msnVoiceVadFloor += ( nRms - msnVoiceVadFloor ) / FLOOR_DOWN;
	}
	else if ( msnVoiceVadFrames < FLOOR_LEARN_FRAMES )
	{
		msnVoiceVadFloor += ( nRms - msnVoiceVadFloor ) / FLOOR_DOWN;
	}
	else
	{
		msnVoiceVadFloor += ( nRms - msnVoiceVadFloor + FLOOR_UP - 1 ) / FLOOR_UP;		// rounded up, so it moves at all
	}
	msnVoiceVadFrames++;
	if ( msnVoiceVadFloor < FLOOR_LOWEST )
	{
		msnVoiceVadFloor = FLOOR_LOWEST;
	}

	msbVoiceVadSpeech = ( nRms >= SPEECH_LOWEST ) && ( nRms >= msnVoiceVadFloor * SPEECH_OVER_FLOOR );
	if ( msbVoiceVadSpeech )
	{
		msnVoiceVadHangover = VOICE_VAD_HANGOVER;
		return( true );
	}
	if ( msnVoiceVadHangover > 0 )
	{
		msnVoiceVadHangover--;
		return( true );
	}
	return( false );
}

bool	VoiceVadSpeech( void )
{
	return( msbVoiceVadSpeech );
}

int		VoiceVadFloor( void )
{
	return( msnVoiceVadFloor );
}
