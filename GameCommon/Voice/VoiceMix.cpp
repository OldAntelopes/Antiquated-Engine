#include <string.h>

#include "Voice.h"

//----------------------------------------------------------------------
// VoiceMix.cpp - the jitter buffer and mix (see Voice.h). From MitVoice's
// MitVoiceMix.cpp, which Almagest's voice playback became.
//
//   Each speaker's decoded speech is queued in their own ring. Playing a
//   speaker starts only once a little has built up (the target), so
//   network jitter doesn't chop words into pieces. Speech can arrive in
//   lumps (Steam's voice: up to ~0.5 s at once); each time a ring runs dry
//   we play a little silence, and those moments would add up to seconds of
//   delay - so every 2 s, if a ring never fell below the target in that
//   time, the excess is real delay and is skipped. A lump arriving is not
//   delay: just before it, the ring was low. (Almagest found all this with
//   its voice loopback.)
//
//   The mix adds everyone together, held at full scale. Nothing here locks:
//   the caller holds one lock round every call.
//----------------------------------------------------------------------

#define RING_SAMPLES		( VOICE_RATE * VOICE_RING_SECONDS )		// enough at the highest rate
#define SKIP_CHECK_SECONDS	2.0

typedef struct
{
	uint64_t	ullWho;							// 0 = a free slot
	int16_t		aRing[ RING_SAMPLES ];
	int			nRead;
	int			nCount;
	bool		bPlaying;
	int			nLow;							// the lowest the ring fell while playing, since dLowSince
	double		dLowSince;
	double		dLastHeard;
	bool		bRanDry;						// the pull ran dry; the next tick notes when
	bool		bGapOpen;						// ran dry at dDryAt, not started again yet
	double		dDryAt;

	// Diagnostics, since the last VoiceMixSpeakerStats( reset )
	int			nPackets;
	int			nMostQueued;
	int			nDryOuts;
	int			nShortGaps;
	double		dShortGaps;
	double		dLongestGap;
	int			nSkips;
	int			nSkipped;
	int			nLost;
} VOICE_MIX_SPEAKER;

static VOICE_MIX_SPEAKER	msaxVoiceMixSpeakers[ VOICE_MAX_SPEAKERS ];
static int					msnVoiceMixRate = VOICE_RATE;
static int					msnVoiceMixSkips = 0;
static int					msnVoiceMixVolume = 10;			// tenths: 10 as heard, 20 twice as loud; kept through resets

static VOICE_MIX_SPEAKER*	VoiceMixFind( uint64_t ullWho )
{
int		nLoop;

	for ( nLoop = 0; nLoop < VOICE_MAX_SPEAKERS; nLoop++ )
	{
		if ( msaxVoiceMixSpeakers[ nLoop ].ullWho == ullWho )
		{
			return( &msaxVoiceMixSpeakers[ nLoop ] );
		}
	}
	return( NULL );
}

static void		VoiceMixClearCounts( VOICE_MIX_SPEAKER* pSpeaker )
{
	pSpeaker->nPackets = 0;
	pSpeaker->nMostQueued = pSpeaker->nCount;
	pSpeaker->nDryOuts = 0;
	pSpeaker->nShortGaps = 0;
	pSpeaker->dShortGaps = 0.0;
	pSpeaker->dLongestGap = 0.0;
	pSpeaker->nSkips = 0;
	pSpeaker->nSkipped = 0;
	pSpeaker->nLost = 0;
}

// Their slot, or a free one (or the one heard from longest ago, if all are taken)
static VOICE_MIX_SPEAKER*	VoiceMixSlot( uint64_t ullWho, double dNow )
{
VOICE_MIX_SPEAKER*	pSpeaker;
VOICE_MIX_SPEAKER*	pOldest = &msaxVoiceMixSpeakers[0];
int		nLoop;

	pSpeaker = VoiceMixFind( ullWho );
	if ( pSpeaker != NULL )
	{
		return( pSpeaker );
	}
	for ( nLoop = 0; nLoop < VOICE_MAX_SPEAKERS; nLoop++ )
	{
		pSpeaker = &msaxVoiceMixSpeakers[ nLoop ];
		if ( pSpeaker->ullWho == 0 )
		{
			break;
		}
		if ( pSpeaker->dLastHeard < pOldest->dLastHeard )
		{
			pOldest = pSpeaker;
		}
		pSpeaker = NULL;
	}
	if ( pSpeaker == NULL )
	{
		pSpeaker = pOldest;
	}
	pSpeaker->ullWho = ullWho;
	pSpeaker->nRead = 0;
	pSpeaker->nCount = 0;
	pSpeaker->bPlaying = false;
	pSpeaker->nLow = RING_SAMPLES;
	pSpeaker->dLowSince = dNow;
	pSpeaker->dLastHeard = -10.0;
	pSpeaker->bRanDry = false;
	pSpeaker->bGapOpen = false;
	VoiceMixClearCounts( pSpeaker );
	return( pSpeaker );
}

/***************************************************************************
 * Function    : VoiceMixTarget
 * Returns     : samples a speaker needs in hand before playing starts
 * Description : ~170 ms: a chunk at the rate it was tuned at (24 kHz, ~43 ms) plus 125 ms. The chunk
 *               part is a time, so 48 kHz waits as long as 24 kHz did
 ***************************************************************************/
int		VoiceMixTarget( void )
{
	return( ( VOICE_CHUNK_SAMPLES * msnVoiceMixRate ) / VOICE_TUNED_RATE + msnVoiceMixRate / 8 );
}

/***************************************************************************
 * Function    : VoiceMixReset
 * Params      : nRate - samples a second (1..VOICE_RATE; anything else is VOICE_RATE)
 * Description : Forgets every speaker and the skip count. The volume is kept
 ***************************************************************************/
void	VoiceMixReset( int nRate )
{
	memset( msaxVoiceMixSpeakers, 0, sizeof( msaxVoiceMixSpeakers ) );
	msnVoiceMixRate = ( ( nRate > 0 ) && ( nRate <= VOICE_RATE ) ) ? nRate : VOICE_RATE;
	msnVoiceMixSkips = 0;
}

/***************************************************************************
 * Function    : VoiceMixQueue
 * Description : Queues decoded speech from ullWho at VOICE_GAIN
 ***************************************************************************/
void	VoiceMixQueue( uint64_t ullWho, const int16_t* pSamples, int nCount, double dNow )
{
	VoiceMixQueueGain( ullWho, pSamples, nCount, dNow, VOICE_GAIN );
}

/***************************************************************************
 * Function    : VoiceMixQueueGain
 * Params      : ullWho - the speaker (0 is taken as 1: 0 marks a free slot)
 *               nGain  - multiplied in, then held at full scale
 * Description : Queues decoded speech in the speaker's ring. A full ring loses its oldest
 ***************************************************************************/
void	VoiceMixQueueGain( uint64_t ullWho, const int16_t* pSamples, int nCount, double dNow, int nGain )
{
VOICE_MIX_SPEAKER*	pSpeaker;
int		nRingSize = msnVoiceMixRate * VOICE_RING_SECONDS;
int		nLoop;
int		nSample;

	if ( ( ullWho == 0 ) && ( nCount > 0 ) )
	{
		ullWho = 1;								// 0 marks a free slot; loopback uses 1
	}
	pSpeaker = VoiceMixSlot( ullWho, dNow );
	pSpeaker->dLastHeard = dNow;
	pSpeaker->nPackets++;
	for ( nLoop = 0; nLoop < nCount; nLoop++ )
	{
		if ( pSpeaker->nCount == nRingSize )
		{
			pSpeaker->nRead = ( pSpeaker->nRead + 1 ) % nRingSize;		// fallen behind: lose the oldest
			pSpeaker->nCount--;
			pSpeaker->nLost++;
		}
		nSample = pSamples[ nLoop ] * nGain;
		nSample = ( nSample > 32767 ) ? 32767 : ( ( nSample < -32768 ) ? -32768 : nSample );
		pSpeaker->aRing[ ( pSpeaker->nRead + pSpeaker->nCount ) % nRingSize ] = (int16_t)nSample;
		pSpeaker->nCount++;
	}
	if ( pSpeaker->nCount > pSpeaker->nMostQueued )
	{
		pSpeaker->nMostQueued = pSpeaker->nCount;
	}
}

/***************************************************************************
 * Function    : VoiceMixTick
 * Description : The jitter buffers: starts a speaker once there's enough, skips steady extra
 *               delay, notes gaps. Call before every pull
 ***************************************************************************/
void	VoiceMixTick( double dNow )
{
VOICE_MIX_SPEAKER*	pSpeaker;
int		nRingSize = msnVoiceMixRate * VOICE_RING_SECONDS;
int		nTarget = VoiceMixTarget();
int		nLoop;
double	dGap;

	for ( nLoop = 0; nLoop < VOICE_MAX_SPEAKERS; nLoop++ )
	{
		pSpeaker = &msaxVoiceMixSpeakers[ nLoop ];
		if ( pSpeaker->ullWho == 0 )
		{
			continue;
		}
		if ( pSpeaker->bRanDry )
		{
			pSpeaker->bRanDry = false;			// the pull has no clock: the gap starts now (a tick runs before every pull)
			pSpeaker->bGapOpen = true;
			pSpeaker->dDryAt = dNow;
		}
		if ( pSpeaker->bPlaying && ( pSpeaker->nCount < pSpeaker->nLow ) )
		{
			pSpeaker->nLow = pSpeaker->nCount;
		}
		if ( dNow - pSpeaker->dLowSince >= SKIP_CHECK_SECONDS )
		{
			if ( pSpeaker->bPlaying && ( pSpeaker->nLow > nTarget ) && ( pSpeaker->nLow <= pSpeaker->nCount ) )
			{
				pSpeaker->nRead = ( pSpeaker->nRead + ( pSpeaker->nLow - nTarget ) ) % nRingSize;	// steady extra delay: skip it
				pSpeaker->nCount -= pSpeaker->nLow - nTarget;
				pSpeaker->nSkips++;
				pSpeaker->nSkipped += pSpeaker->nLow - nTarget;
				msnVoiceMixSkips++;
			}
			pSpeaker->nLow = RING_SAMPLES;
			pSpeaker->dLowSince = dNow;
		}
		if ( !pSpeaker->bPlaying && ( pSpeaker->nCount >= nTarget ) )
		{
			pSpeaker->bPlaying = true;			// enough in hand: start
			if ( pSpeaker->bGapOpen )
			{
				pSpeaker->bGapOpen = false;
				dGap = dNow - pSpeaker->dDryAt;
				if ( dGap < VOICE_SHORT_GAP_SECONDS )
				{
					pSpeaker->nShortGaps++;		// mid-speech: a packet was late
					pSpeaker->dShortGaps += dGap;
					pSpeaker->dLongestGap = ( dGap > pSpeaker->dLongestGap ) ? dGap : pSpeaker->dLongestGap;
				}
			}
		}
	}
}

/***************************************************************************
 * Function    : VoiceMixPull
 * Description : The next nCount samples, every playing speaker added together at the volume and
 *               held at full scale (silence if nobody). A speaker who runs dry stops until their
 *               ring builds up again
 ***************************************************************************/
void	VoiceMixPull( int16_t* pOut, int nCount )
{
static int32_t	sanSum[ VOICE_CHUNK_SAMPLES ];
VOICE_MIX_SPEAKER*	pSpeaker;
int		nRingSize = msnVoiceMixRate * VOICE_RING_SECONDS;
int		nDone;
int		nPart;
int		nLoop;
int		nSample;

	for ( nDone = 0; nDone < nCount; nDone += nPart )
	{
		nPart = ( nCount - nDone < VOICE_CHUNK_SAMPLES ) ? ( nCount - nDone ) : VOICE_CHUNK_SAMPLES;
		memset( sanSum, 0, sizeof( int32_t ) * (size_t)nPart );
		for ( nLoop = 0; nLoop < VOICE_MAX_SPEAKERS; nLoop++ )
		{
			pSpeaker = &msaxVoiceMixSpeakers[ nLoop ];
			if ( ( pSpeaker->ullWho == 0 ) || !pSpeaker->bPlaying )
			{
				continue;
			}
			for ( nSample = 0; ( nSample < nPart ) && ( pSpeaker->nCount > 0 ); nSample++ )
			{
				sanSum[ nSample ] += pSpeaker->aRing[ pSpeaker->nRead ];
				pSpeaker->nRead = ( pSpeaker->nRead + 1 ) % nRingSize;
				pSpeaker->nCount--;
			}
			if ( pSpeaker->nCount == 0 )
			{
				pSpeaker->bPlaying = false;		// run dry: build up again before the next word
				pSpeaker->bRanDry = true;
				pSpeaker->nDryOuts++;
			}
		}
		for ( nSample = 0; nSample < nPart; nSample++ )
		{
			sanSum[ nSample ] = ( sanSum[ nSample ] * msnVoiceMixVolume ) / 10;		// the volume, then held at full scale
			pOut[ nDone + nSample ] = (int16_t)( ( sanSum[ nSample ] > 32767 ) ? 32767 : ( ( sanSum[ nSample ] < -32768 ) ? -32768 : sanSum[ nSample ] ) );
		}
	}
}

/***************************************************************************
 * Function    : VoiceMixSetVolume
 * Params      : nTenths - 0..VOICE_VOLUME_MAX (held to that range)
 ***************************************************************************/
void	VoiceMixSetVolume( int nTenths )
{
	msnVoiceMixVolume = ( nTenths < 0 ) ? 0 : ( ( nTenths > VOICE_VOLUME_MAX ) ? VOICE_VOLUME_MAX : nTenths );
}

int		VoiceMixVolume( void )
{
	return( msnVoiceMixVolume );
}

/***************************************************************************
 * Function    : VoiceMixTalking
 * Returns     : true if ullWho was heard in the last VOICE_TALKING_SECONDS
 ***************************************************************************/
bool	VoiceMixTalking( uint64_t ullWho, double dNow )
{
VOICE_MIX_SPEAKER*	pSpeaker = VoiceMixFind( ullWho );

	return( ( ullWho != 0 ) && ( pSpeaker != NULL ) && ( dNow - pSpeaker->dLastHeard < VOICE_TALKING_SECONDS ) );
}

/***************************************************************************
 * Function    : VoiceMixForget
 * Description : Muted or gone: stops them mid-word and frees their slot
 ***************************************************************************/
void	VoiceMixForget( uint64_t ullWho )
{
VOICE_MIX_SPEAKER*	pSpeaker = VoiceMixFind( ullWho );

	if ( ( ullWho != 0 ) && ( pSpeaker != NULL ) )
	{
		pSpeaker->ullWho = 0;
		pSpeaker->nCount = 0;
		pSpeaker->bPlaying = false;
	}
}

/***************************************************************************
 * Function    : VoiceMixQueued
 * Returns     : samples waiting for ullWho, -1 if they've no slot
 ***************************************************************************/
int		VoiceMixQueued( uint64_t ullWho )
{
VOICE_MIX_SPEAKER*	pSpeaker = VoiceMixFind( ( ullWho == 0 ) ? 1 : ullWho );

	return( ( pSpeaker != NULL ) ? pSpeaker->nCount : -1 );
}

int		VoiceMixSkips( void )
{
	return( msnVoiceMixSkips );
}

static int		VoiceMixMs( int nSamples )
{
	return( ( nSamples * 1000 ) / msnVoiceMixRate );
}

/***************************************************************************
 * Function    : VoiceMixSpeakerStats
 * Params      : pOut, nMax - where to put them; bReset - count afresh after (what's queued stays)
 * Returns     : the speakers with slots written
 * Description : Diagnostics per speaker since the last reset, for a log every few seconds
 ***************************************************************************/
int		VoiceMixSpeakerStats( VOICE_SPEAKER_STATS* pOut, int nMax, bool bReset )
{
VOICE_MIX_SPEAKER*		pSpeaker;
VOICE_SPEAKER_STATS*	pStats;
int		nFound = 0;
int		nLoop;

	for ( nLoop = 0; nLoop < VOICE_MAX_SPEAKERS; nLoop++ )
	{
		pSpeaker = &msaxVoiceMixSpeakers[ nLoop ];
		if ( pSpeaker->ullWho == 0 )
		{
			continue;
		}
		if ( nFound < nMax )
		{
			pStats = &pOut[ nFound++ ];
			pStats->ullWho = pSpeaker->ullWho;
			pStats->nPackets = pSpeaker->nPackets;
			pStats->nQueuedMs = VoiceMixMs( pSpeaker->nCount );
			pStats->nMostQueuedMs = VoiceMixMs( pSpeaker->nMostQueued );
			pStats->nDryOuts = pSpeaker->nDryOuts;
			pStats->nShortGaps = pSpeaker->nShortGaps;
			pStats->nShortGapMs = (int)( pSpeaker->dShortGaps * 1000.0 + 0.5 );
			pStats->nLongestGapMs = (int)( pSpeaker->dLongestGap * 1000.0 + 0.5 );
			pStats->nSkips = pSpeaker->nSkips;
			pStats->nSkippedMs = VoiceMixMs( pSpeaker->nSkipped );
			pStats->nLostMs = VoiceMixMs( pSpeaker->nLost );
		}
		if ( bReset )
		{
			VoiceMixClearCounts( pSpeaker );
		}
	}
	return( nFound );
}
