
#include <stdio.h>

#include <StandardDef.h>
#include <Interface.h>

#include "InterfaceTextureList.h"
#include "InterfaceUtil.h"

BOOL	mboZBufferLockable = TRUE;
static float	msfInterfaceAlphaScale = 1.0f;		// InterfaceSetAlphaScale: 1 draws as before

/***************************************************************************
 * Function    : InterfaceSetAlphaScale
 * Description : Fades everything added from now on by fScale (0-1), until set back to 1
 ***************************************************************************/
INTERFACE_API void InterfaceSetAlphaScale( float fScale )
{
	if ( fScale < 0.0f ) fScale = 0.0f;
	if ( fScale > 1.0f ) fScale = 1.0f;
	msfInterfaceAlphaScale = fScale;
}

INTERFACE_API float InterfaceGetAlphaScale( void )
{
	return( msfInterfaceAlphaScale );
}

/***************************************************************************
 * Function    : InterfaceAlphaScaleCol
 * Description : ulCol (ARGB) with its alpha scaled by the current alpha scale; unchanged at 1
 ***************************************************************************/
INTERFACE_API uint32 InterfaceAlphaScaleCol( uint32 ulCol )
{
uint32	ulAlpha;

	if ( msfInterfaceAlphaScale >= 1.0f ) return( ulCol );
	ulAlpha = (uint32)( (float)( ( ulCol >> 24 ) & 0xFF ) * msfInterfaceAlphaScale );
	return( ( ulCol & 0x00FFFFFF ) | ( ulAlpha << 24 ) );
}

INTERFACE_API BOOL InterfaceIsZBufferLockable( void )
{
	return( mboZBufferLockable);
}

INTERFACE_API void InterfaceSetZBufferLockable( BOOL boFlag )
{
	mboZBufferLockable = boFlag;
}


uint32		ColourPack( int R, int G, int B, int A )
{
uint32	ulCol;

	ulCol = (R << 16) | (G << 8 ) | B | (A << 24);
	return( ulCol );
}

void		ColourUnpack( uint32 ulCol, int* pulRed, int* pulGreen, int* pulBlue, int* pulAlpha )
{
	*pulRed = ( ulCol >> 16 ) & 0xFF;
	*pulGreen = ( ulCol >> 8 ) & 0xFF;
	*pulBlue = ulCol & 0xFF;
	*pulAlpha = ( ulCol >> 24 ) & 0xFF;

}

uint32		InterfaceColourLightenLinear( uint32 ulCol, uint32 ulLightenAmount )
{
int		nR, nG, nB, nA;
uint32		ulOut;

	ColourUnpack( ulCol, &nR, &nG, &nB, &nA );
	nR += ulLightenAmount;
	if ( nR > 255 ) nR = 255;
	nG += ulLightenAmount;
	if ( nG > 255 ) nG = 255;
	nB += ulLightenAmount;
	if ( nB > 255 ) nB = 255;

	ulOut = ColourPack( nR, nG, nB, nA );
	return( ulOut );
}

uint32		InterfaceColourDarkenLinear( uint32 ulCol, uint32 ulDarkenAmount )
{
int		nR, nG, nB, nA;
uint32		ulOut;

	ColourUnpack( ulCol, &nR, &nG, &nB, &nA );
	nR -= ulDarkenAmount;
	if ( nR < 0 ) nR = 0;
	nG -= ulDarkenAmount;
	if ( nG < 0 ) nG = 0;
	nB -= ulDarkenAmount;
	if ( nB < 0 ) nB = 0;

	ulOut = ColourPack( nR, nG, nB, nA );
	return( ulOut );
}

void		InterfaceUnpackCol( unsigned int ulARGBCol, float* pfRed, float* pfGreen, float* pfBlue, float* pfAlpha )
{
	*pfAlpha = (float)( ulARGBCol >> 24 ) / 255.0f;
	*pfRed = (float)( (ulARGBCol >> 16 ) & 0xff ) / 255.0f;
	*pfGreen = (float)( (ulARGBCol >> 8 ) & 0xff ) / 255.0f;
	*pfBlue = (float)( ulARGBCol & 0xff ) / 255.0f;
}


INTERFACE_API int	InterfaceLoadTexture( const char* szFilename, int nFlags )
{
	return( InterfaceGetTexture( szFilename, nFlags ) );
}

INTERFACE_API int	InterfaceLoadTextureAsync(const char* szFilename, int nFlags)
{
	return(InterfaceGetTextureAsync(szFilename, nFlags));
}


INTERFACE_API int	InterfaceLoadTextureFromArchive( const char* szFilename, int nFlags, int nArchiveHandle, BOOL bAsync)
{
	return( InterfaceGetTextureInternal( szFilename, nFlags, nArchiveHandle, bAsync) );
}

// The (C-linkage) version declared in Interface.h
INTERFACE_API int	InterfaceLoadTextureFromArchive( const char* szFilename, int nFlags, int nArchiveHandle )
{
	return( InterfaceGetTextureInternal( szFilename, nFlags, nArchiveHandle, FALSE ) );
}

