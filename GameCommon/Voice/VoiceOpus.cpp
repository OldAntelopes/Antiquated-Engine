#include <string.h>

#include <opus/opus.h>

#include "Voice.h"

//----------------------------------------------------------------------
// VoiceOpus.cpp - Opus packets (see Voice.h). From MitVoice's
// MitVoiceOpus.cpp: VOIP mode, VOICE_RATE mono, ~24 kbps, 20 ms frames,
// with a spare low-rate copy of the frame before in each (in-band FEC).
//
//   A packet: [ sequence, 16 bits, low byte first ][ one Opus frame ].
//   Only frames that are sent get a number, so a gap in the numbers is a
//   packet lost on the way, never a pause: the one just before is rebuilt
//   from this one's spare copy, up to 3 before that guessed (Opus's
//   concealment), and older ones are just missing.
//
//   The encoder is only used by the mic's thread; the decoders only by the
//   receiver's. They share nothing.
//----------------------------------------------------------------------

#define BITRATE				24000
#define LOSS_PERCENT		10			// tells the encoder how much spare copy to keep
#define MAX_CONCEALED		3			// frames guessed for a longer loss; any more are just missing

typedef struct
{
	uint64_t		ullWho;				// 0 = free
	OpusDecoder*	pDecoder;
	uint16_t		uwLast;
	bool			bHaveLast;
} VOICE_OPUS_SPEAKER;

static OpusEncoder*			mspVoiceOpusEncoder = NULL;
static uint16_t				msuwVoiceOpusSeq = 0;
static VOICE_OPUS_SPEAKER	msaxVoiceOpusSpeakers[ VOICE_MAX_SPEAKERS ];
static int					msnVoiceOpusNextSlot = 0;		// the slot given up when all are taken (round and round)
static VOICE_OPUS_COUNTS	msxVoiceOpusCounts;

/***************************************************************************
 * Function    : VoiceOpusInit
 * Returns     : false if Opus wouldn't start
 * Description : Makes my encoder, once
 ***************************************************************************/
bool	VoiceOpusInit( void )
{
int		nError = 0;

	if ( mspVoiceOpusEncoder != NULL )
	{
		return( true );
	}
	mspVoiceOpusEncoder = opus_encoder_create( VOICE_RATE, 1, OPUS_APPLICATION_VOIP, &nError );
	if ( ( mspVoiceOpusEncoder == NULL ) || ( nError != OPUS_OK ) )
	{
		mspVoiceOpusEncoder = NULL;
		return( false );
	}
	opus_encoder_ctl( mspVoiceOpusEncoder, OPUS_SET_BITRATE( BITRATE ) );
	opus_encoder_ctl( mspVoiceOpusEncoder, OPUS_SET_SIGNAL( OPUS_SIGNAL_VOICE ) );
	opus_encoder_ctl( mspVoiceOpusEncoder, OPUS_SET_INBAND_FEC( 1 ) );
	opus_encoder_ctl( mspVoiceOpusEncoder, OPUS_SET_PACKET_LOSS_PERC( LOSS_PERCENT ) );
	return( true );
}

/***************************************************************************
 * Function    : VoiceOpusEncode
 * Params      : pFrame - VOICE_FRAME_SAMPLES of mic
 * Returns     : the Opus bytes written to pOut (no sequence number), 0 on failure
 ***************************************************************************/
int		VoiceOpusEncode( const int16_t* pFrame, uint8_t* pOut, int nMax )
{
int		nBytes;

	if ( mspVoiceOpusEncoder == NULL )
	{
		return( 0 );
	}
	nBytes = opus_encode( mspVoiceOpusEncoder, pFrame, VOICE_FRAME_SAMPLES, pOut, nMax );
	return( ( nBytes > 0 ) ? nBytes : 0 );
}

/***************************************************************************
 * Function    : VoiceOpusPacket
 * Returns     : the packet's bytes (the next sequence number, then the Opus frame), 0 if it won't fit
 ***************************************************************************/
int		VoiceOpusPacket( const uint8_t* pOpus, int nOpus, uint8_t* pOut, int nMax )
{
	if ( ( nOpus <= 0 ) || ( nOpus + 2 > nMax ) )
	{
		return( 0 );
	}
	pOut[0] = (uint8_t)( msuwVoiceOpusSeq & 0xFF );
	pOut[1] = (uint8_t)( msuwVoiceOpusSeq >> 8 );
	memcpy( pOut + 2, pOpus, (size_t)nOpus );
	msuwVoiceOpusSeq++;
	return( nOpus + 2 );
}

// Their decoder: theirs already, a free one, or someone else's taken round and round (reset first)
static VOICE_OPUS_SPEAKER*	VoiceOpusSpeaker( uint64_t ullWho )
{
VOICE_OPUS_SPEAKER*	pSpeaker = NULL;
int		nError = 0;
int		nLoop;

	for ( nLoop = 0; nLoop < VOICE_MAX_SPEAKERS; nLoop++ )
	{
		if ( msaxVoiceOpusSpeakers[ nLoop ].ullWho == ullWho )
		{
			return( &msaxVoiceOpusSpeakers[ nLoop ] );
		}
		if ( ( pSpeaker == NULL ) && ( msaxVoiceOpusSpeakers[ nLoop ].ullWho == 0 ) )
		{
			pSpeaker = &msaxVoiceOpusSpeakers[ nLoop ];
		}
	}
	if ( pSpeaker == NULL )
	{
		pSpeaker = &msaxVoiceOpusSpeakers[ msnVoiceOpusNextSlot ];
		msnVoiceOpusNextSlot = ( msnVoiceOpusNextSlot + 1 ) % VOICE_MAX_SPEAKERS;
	}
	if ( pSpeaker->pDecoder == NULL )
	{
		pSpeaker->pDecoder = opus_decoder_create( VOICE_RATE, 1, &nError );
		if ( ( pSpeaker->pDecoder == NULL ) || ( nError != OPUS_OK ) )
		{
			pSpeaker->pDecoder = NULL;
			return( NULL );
		}
	}
	else
	{
		opus_decoder_ctl( pSpeaker->pDecoder, OPUS_RESET_STATE );		// someone else's: start clean
	}
	pSpeaker->ullWho = ullWho;
	pSpeaker->bHaveLast = false;
	return( pSpeaker );
}

/***************************************************************************
 * Function    : VoiceOpusDecode
 * Params      : ullFrom - who sent it (not 0); pData, nBytes - their packet
 *               pOut, nMax - room for this frame and up to 4 lost ones before it
 * Returns     : samples made: the lost frames before it (rebuilt or guessed), then this one.
 *               0 for a packet that's late, a repeat or too short
 ***************************************************************************/
int		VoiceOpusDecode( uint64_t ullFrom, const uint8_t* pData, int nBytes, int16_t* pOut, int nMax )
{
VOICE_OPUS_SPEAKER*	pSpeaker;
uint16_t	uwSeq;
uint16_t	uwAhead;
int		nLost = 0;
int		nMade = 0;
int		nGot;
int		nLoop;

	if ( ( ullFrom == 0 ) || ( nBytes < 3 ) || ( ( pSpeaker = VoiceOpusSpeaker( ullFrom ) ) == NULL ) )
	{
		msxVoiceOpusCounts.nUndecoded++;
		return( 0 );
	}
	uwSeq = (uint16_t)( pData[0] | ( pData[1] << 8 ) );
	if ( pSpeaker->bHaveLast )
	{
		uwAhead = (uint16_t)( uwSeq - pSpeaker->uwLast );
		if ( ( uwAhead == 0 ) || ( uwAhead >= 0x8000 ) )
		{
			msxVoiceOpusCounts.nLate++;				// a later one's been played: too late for this
			return( 0 );
		}
		nLost = uwAhead - 1;
	}
	pSpeaker->uwLast = uwSeq;
	pSpeaker->bHaveLast = true;
	msxVoiceOpusCounts.nPackets++;

	if ( nLost > 0 )
	{
		msxVoiceOpusCounts.nLost += nLost;
		for ( nLoop = 0; ( nLoop < nLost - 1 ) && ( nLoop < MAX_CONCEALED ) && ( nMade + VOICE_FRAME_SAMPLES <= nMax ); nLoop++ )
		{
			nGot = opus_decode( pSpeaker->pDecoder, NULL, 0, pOut + nMade, VOICE_FRAME_SAMPLES, 0 );
			if ( nGot > 0 )
			{
				nMade += nGot;
				msxVoiceOpusCounts.nConcealed++;
			}
		}
		if ( nMade + VOICE_FRAME_SAMPLES <= nMax )
		{
			nGot = opus_decode( pSpeaker->pDecoder, pData + 2, nBytes - 2, pOut + nMade, VOICE_FRAME_SAMPLES, 1 );
			if ( nGot > 0 )
			{
				nMade += nGot;
				msxVoiceOpusCounts.nRecovered++;
			}
		}
	}
	if ( nMade + VOICE_FRAME_SAMPLES > nMax )
	{
		return( nMade );
	}
	nGot = opus_decode( pSpeaker->pDecoder, pData + 2, nBytes - 2, pOut + nMade, nMax - nMade, 0 );
	if ( nGot <= 0 )
	{
		msxVoiceOpusCounts.nUndecoded++;
		return( nMade );
	}
	return( nMade + nGot );
}

/***************************************************************************
 * Function    : VoiceOpusForget
 * Description : Frees their decoder's slot (the decoder is kept for whoever's next)
 ***************************************************************************/
void	VoiceOpusForget( uint64_t ullFrom )
{
int		nLoop;

	for ( nLoop = 0; nLoop < VOICE_MAX_SPEAKERS; nLoop++ )
	{
		if ( ( ullFrom != 0 ) && ( msaxVoiceOpusSpeakers[ nLoop ].ullWho == ullFrom ) )
		{
			msaxVoiceOpusSpeakers[ nLoop ].ullWho = 0;
			msaxVoiceOpusSpeakers[ nLoop ].bHaveLast = false;
		}
	}
}

/***************************************************************************
 * Function    : VoiceOpusReset
 * Description : Forgets every speaker and the counts. My sequence number goes on
 ***************************************************************************/
void	VoiceOpusReset( void )
{
int		nLoop;

	for ( nLoop = 0; nLoop < VOICE_MAX_SPEAKERS; nLoop++ )
	{
		msaxVoiceOpusSpeakers[ nLoop ].ullWho = 0;
		msaxVoiceOpusSpeakers[ nLoop ].bHaveLast = false;
	}
	memset( &msxVoiceOpusCounts, 0, sizeof( msxVoiceOpusCounts ) );
}

/***************************************************************************
 * Function    : VoiceOpusCounts
 * Description : What's been decoded since the last reset; bReset counts afresh
 ***************************************************************************/
void	VoiceOpusCounts( VOICE_OPUS_COUNTS* pOut, bool bReset )
{
	*pOut = msxVoiceOpusCounts;
	if ( bReset )
	{
		memset( &msxVoiceOpusCounts, 0, sizeof( msxVoiceOpusCounts ) );
	}
}
