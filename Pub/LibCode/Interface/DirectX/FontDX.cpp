
#include "InterfaceInternalsDX.h"

#include <stdio.h>

#include <StandardDef.h>
#include <Interface.h>
#include <Engine.h>

#include "../Common/InterfaceInstance.h"
#include "../Common/Overlays/Overlays.h"
#include "../Common/Font/FontCommon.h"
#include "FontDX.h"



void	CFontDef::SetTextureAsCurrent( InterfaceInstance* pInstance )
{
	pInstance->SetTextureAsCurrentDirect( mpTexture );
}

void	CFontDef::FreeTexture( InterfaceInstance* pInterface )
{
	if ( mhTexture != NOTFOUND )
	{
		// todo - FIX THIS.. NEEDS TO know the interface instance
		pInterface->ReleaseTexture( mhTexture );
		mhTexture = NOTFOUND;
	}
#ifdef TUD9
	if ( mpTexture != NULL )
	{
		mpTexture->Release();
		mpTexture = NULL;
	}
#endif
	FreeTrueTypeSpare();		// (a TrueType font's previous bake: a device reset needs it gone too)
}

///--------------------------------------------------------------
//CFontDef::LoadTexture
// Loads the texture file specified using SetTextureFileName
// The image is expected to be a greyscale. This load function uses the brightness
// of the image to generate an alpha map used for blending the font
//---------------------------------------------------------------
void	CFontDef::LoadTexture( InterfaceInstance* pInterfaceInstance  )
{
LPGRAPHICSTEXTURE pxTempTexture;
LPGRAPHICSTEXTURE pxFinalTexture;
D3DLOCKED_RECT	xLockedRectDest;
D3DLOCKED_RECT	xLockedRectSrc;
D3DSURFACE_DESC		xSurface;
byte*		pbDestination;
byte*		pbSrc;
ushort*		puwSrc;
uint32*		pulDest;
ushort*		puwDest;
byte*		pbDest;
int			nX;
int			nY;
int			nWidth;
int			nHeight;
byte		bR, bG, bB;
int			nAlpha;
int			nFormat;

	// A TrueType font has no image file: make its texture again from the font (FontTrueType.cpp)
	if ( mbIsTrueType )
	{
		BakeTrueType( pInterfaceInstance, mfTrueTypeBakedScaleX, mfTrueTypeBakedScaleY );
		return;
	}

	if ( 0 )	// dont use alpha textures
	{
		mpTexture = pInterfaceInstance->mpInterfaceInternals->LoadTextureDX( m_szTextureFilename, 0, 0, TRUE );
		mpTexture->GetLevelDesc( 0, &xSurface );

		m_TextureSizeY = xSurface.Height;
		m_TextureSizeX = xSurface.Width;
	}
	else
	{
		pxTempTexture =  pInterfaceInstance->mpInterfaceInternals->LoadTextureDX( m_szTextureFilename, 0, 0xFF, TRUE );
		if ( pxTempTexture == NULL ) return;
		
		pxTempTexture->GetLevelDesc( 0, &xSurface );
		if ( xSurface.Format != D3DFMT_A1R5G5B5 )
		{
			PANIC_IF(TRUE,"Format error in font loadtexture");
		}

		nWidth = xSurface.Width;
		nHeight = xSurface.Height;
		m_TextureSizeY = nHeight;
		m_TextureSizeX = nWidth;
		nFormat = D3DFMT_A8R8G8B8;
		pInterfaceInstance->mpInterfaceInternals->CreateTexture( nWidth, nHeight, 1, 0, FORMAT_A8R8G8B8, &mpTexture, TRUE );
		if ( mpTexture == NULL )
		{
			nFormat = D3DFMT_A8R3G3B2;
			pInterfaceInstance->mpInterfaceInternals->CreateTexture( nWidth, nHeight, 1, 0, FORMAT_A8R3G3B2, &mpTexture, TRUE );
		
			if ( mpTexture == NULL )
			{
				nFormat = D3DFMT_A4R4G4B4;
				pInterfaceInstance->mpInterfaceInternals->CreateTexture( nWidth, nHeight, 1, 0, FORMAT_A4R4G4B4, &mpTexture, TRUE );
			
				if ( mpTexture == NULL )
				{
					nFormat = D3DFMT_A8;
					pInterfaceInstance->mpInterfaceInternals->CreateTexture( nWidth, nHeight, 1, 0, FORMAT_A8, &mpTexture, TRUE );
			
					if ( mpTexture == NULL )
					{
						PANIC_IF( TRUE, "Error Code #4315 - Alphablended font texture cannot be created. Please report this to the bug report forums." );
						mpTexture = pxTempTexture;
					}
				}
			}
		}

		mpTexture->GetLevelDesc( 0, &xSurface );
		m_TextureSizeY = xSurface.Height;
		m_TextureSizeX = xSurface.Width;
//		PANIC_IF( m_TextureSizeX != 256, "Generated Font width not 256" );
//		PANIC_IF( m_TextureSizeX != nWidth, "Texture width mismatch in font load" );

		pxTempTexture->LockRect( 0, &xLockedRectSrc, NULL, 0 );//&xDestRect, 0 );
		mpTexture->LockRect( 0, &xLockedRectDest, NULL, 0 );//&xDestRect, 0 );

		if ( ( xLockedRectDest.pBits != NULL ) &&
			 ( xLockedRectSrc.pBits != NULL ) )
		{	
			pbSrc = (byte*)( xLockedRectSrc.pBits );
			pbDestination = (byte*)( xLockedRectDest.pBits );

			for ( nY = 0; nY < nHeight; nY++ )
			{
				puwSrc = (ushort*)( pbSrc );
				pulDest = (uint32*)( pbDestination );
				puwDest = (ushort*)( pbDestination );
				pbDest = pbDestination;
				for ( nX = 0; nX < nWidth; nX++ )
				{
					bR = ( ( *(puwSrc) ) >> 10 ) & 0x1F;
					bG = ( ( *(puwSrc) ) >> 5 ) & 0x1F;
					bB = ( ( *(puwSrc) ) ) & 0x1F;

					bR <<= 3;
					bG <<= 3;
					bB <<= 3;

					nAlpha = (bR + bG + bB) / 3;
					bR = 0xFF;
					bG = 0xFF;
					bB = 0xFF;
					switch( nFormat )
					{
					case D3DFMT_A8R8G8B8:
						*(pulDest) = (nAlpha << 24) | (bR << 16 ) | (bG << 8) | (bB);
						break;
					case D3DFMT_A8:
						*(pbDest) = (byte)(nAlpha);
						break;
					case D3DFMT_A4R4G4B4:
						*(puwDest) = ((nAlpha>>4) << 12) | ((bR>>4) << 8 ) | ((bG>>4) << 4) | (bB>>4);
						break;
					case D3DFMT_A8R3G3B2:
						*(puwDest) = (nAlpha << 8) | ((bR>>5) << 5 ) | ((bG>>5) << 2) | (bB>>6);
						break;
					}

					puwSrc++;
					pulDest++;
					puwDest++;
					pbDest++;

				} // FOR X < width

				pbDestination += xLockedRectDest.Pitch;
				pbSrc += xLockedRectSrc.Pitch;		
			}

			pxTempTexture->UnlockRect( 0 );
			mpTexture->UnlockRect( 0);
		}
		pxTempTexture->Release();

		pInterfaceInstance->mpInterfaceInternals->CreateTexture( m_TextureSizeX, m_TextureSizeY, 1, 0,(eInterfaceTextureFormat)nFormat, &pxFinalTexture, FALSE );
			
		IDirect3DSurface9*		pSourceSurface = NULL;
		IDirect3DSurface9*		pDestSurface = NULL;
			
		mpTexture->GetSurfaceLevel( 0, &pSourceSurface );
		pxFinalTexture->GetSurfaceLevel(0, &pDestSurface );
		
		// TODO
		pInterfaceInstance->mpInterfaceInternals->mpInterfaceD3DDevice->UpdateSurface( pSourceSurface, NULL, pDestSurface, NULL );

		mpTexture->Release();
		mpTexture = pxFinalTexture;

	}
}



///--------------------------------------------------------------
//CFontDef::LoadCoverageImage
// Reads a bitmap font's image into an 8-bit coverage buffer (malloc'd), the brightness
// becoming the coverage as in LoadTexture. NULL if it can't
//---------------------------------------------------------------
byte*	CFontDef::LoadCoverageImage( InterfaceInstance* pInterfaceInstance, const char* szFilename, int* pnWidth, int* pnHeight )
{
LPGRAPHICSTEXTURE	pxTexture;
D3DSURFACE_DESC		xSurface;
D3DLOCKED_RECT		xLockedRect;
byte*				pbCoverage = NULL;
ushort*				puwSrc;
int					nX;
int					nY;
int					nR;
int					nG;
int					nB;

	pxTexture = pInterfaceInstance->mpInterfaceInternals->LoadTextureDX( szFilename, 0, 0xFF, TRUE );
	if ( pxTexture == NULL )
	{
		return( NULL );
	}
	pxTexture->GetLevelDesc( 0, &xSurface );
	if ( ( xSurface.Format == D3DFMT_A1R5G5B5 ) &&
		 ( SUCCEEDED( pxTexture->LockRect( 0, &xLockedRect, NULL, D3DLOCK_READONLY ) ) ) )
	{
		pbCoverage = (byte*)malloc( xSurface.Width * xSurface.Height );
		for ( nY = 0; nY < (int)xSurface.Height; nY++ )
		{
			puwSrc = (ushort*)( (byte*)xLockedRect.pBits + ( nY * xLockedRect.Pitch ) );
			for ( nX = 0; nX < (int)xSurface.Width; nX++ )
			{
				nR = ( ( puwSrc[nX] >> 10 ) & 0x1F ) << 3;
				nG = ( ( puwSrc[nX] >> 5 ) & 0x1F ) << 3;
				nB = ( puwSrc[nX] & 0x1F ) << 3;
				pbCoverage[ ( nY * xSurface.Width ) + nX ] = (byte)( ( nR + nG + nB ) / 3 );
			}
		}
		pxTexture->UnlockRect( 0 );
		*pnWidth = xSurface.Width;
		*pnHeight = xSurface.Height;
	}
	pxTexture->Release();
	return( pbCoverage );
}

///--------------------------------------------------------------
//CFontDef::CreateTextureFromAlpha
// Makes the font's texture from an 8-bit coverage buffer (a TrueType font's glyphs):
// white, with the coverage as alpha, as LoadTexture does from a greyscale image
//---------------------------------------------------------------
BOOL	CFontDef::CreateTextureFromAlpha( InterfaceInstance* pInterfaceInstance, const byte* pbAlpha, int nWidth, int nHeight )
{
LPGRAPHICSTEXTURE	pxTempTexture = NULL;
LPGRAPHICSTEXTURE	pxFinalTexture = NULL;
D3DLOCKED_RECT		xLockedRect;
IDirect3DSurface9*	pSourceSurface = NULL;
IDirect3DSurface9*	pDestSurface = NULL;
byte*				pbDestRow;
uint32*				pulDest;
int					nX;
int					nY;

	pInterfaceInstance->mpInterfaceInternals->CreateTexture( nWidth, nHeight, 1, 0, FORMAT_A8R8G8B8, &pxTempTexture, TRUE );
	if ( pxTempTexture == NULL )
	{
		return( FALSE );
	}
	if ( FAILED( pxTempTexture->LockRect( 0, &xLockedRect, NULL, 0 ) ) )
	{
		pxTempTexture->Release();
		return( FALSE );
	}
	pbDestRow = (byte*)xLockedRect.pBits;
	for ( nY = 0; nY < nHeight; nY++ )
	{
		pulDest = (uint32*)pbDestRow;
		for ( nX = 0; nX < nWidth; nX++ )
		{
			pulDest[nX] = ( (uint32)pbAlpha[ ( nY * nWidth ) + nX ] << 24 ) | 0x00FFFFFF;
		}
		pbDestRow += xLockedRect.Pitch;
	}
	pxTempTexture->UnlockRect( 0 );

	pInterfaceInstance->mpInterfaceInternals->CreateTexture( nWidth, nHeight, 1, 0, FORMAT_A8R8G8B8, &pxFinalTexture, FALSE );
	if ( pxFinalTexture == NULL )
	{
		pxTempTexture->Release();
		return( FALSE );
	}
	pxTempTexture->GetSurfaceLevel( 0, &pSourceSurface );
	pxFinalTexture->GetSurfaceLevel( 0, &pDestSurface );
	pInterfaceInstance->mpInterfaceInternals->mpInterfaceD3DDevice->UpdateSurface( pSourceSurface, NULL, pDestSurface, NULL );
	pSourceSurface->Release();
	pDestSurface->Release();
	pxTempTexture->Release();

	mpTexture = pxFinalTexture;
	m_TextureSizeX = nWidth;
	m_TextureSizeY = nHeight;
	return( TRUE );
}

//--------------------------------------------------------------------------------------------------



/***************************************************************************
 * Function    : DrawFontBufferDX
 ***************************************************************************/
void FontSystem::DrawFontBufferDX( void )
{
int				nDrawHowMany;

	nDrawHowMany = (mnFontVertexIndex / 3);

	if ( nDrawHowMany > 0 )
	{
		mpxCurrentFontVertexBuffer->Unlock();
	
		if ( FontSetAsCurrentTexture( mnCurrentRenderFont ) == TRUE )
		{
			mpInterfaceD3DDevice->SetTextureStageState( 0, D3DTSS_COLOROP,   D3DTOP_MODULATE);
			mpInterfaceD3DDevice->SetTextureStageState( 0, D3DTSS_COLORARG1, D3DTA_TEXTURE );
			mpInterfaceD3DDevice->SetTextureStageState( 0, D3DTSS_COLORARG2, D3DTA_DIFFUSE );
			mpInterfaceD3DDevice->SetTextureStageState( 0, D3DTSS_ALPHAOP,   D3DTOP_MODULATE);
			mpInterfaceD3DDevice->SetTextureStageState( 0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE );
			mpInterfaceD3DDevice->SetTextureStageState( 0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE );
			mpInterfaceD3DDevice->SetRenderState( D3DRS_ALPHATESTENABLE, 1 );
			mpInterfaceD3DDevice->SetRenderState( D3DRS_ALPHABLENDENABLE, TRUE );
			mpInterfaceD3DDevice->SetRenderState( D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
			mpInterfaceD3DDevice->SetRenderState( D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);

			//  Duplicating the state changes here so the engine knows whats what
			//		((TODO) Should probably work out a cleaner way of handling this for multiple devices)
			if ( mpInterfaceD3DDevice == EngineGetDXDevice() )
			{
				EngineSetColourMode( 0, COLOUR_MODE_TEXTURE_MODULATE );
				EngineEnableAlphaTest( 1 );
				EngineEnableBlend( TRUE );
			}
		}
		else
		{
			FontSetAsCurrentTexture( mnCurrentRenderFont );
			mpInterfaceD3DDevice->SetTextureStageState( 0, D3DTSS_COLOROP,   D3DTOP_MODULATE );
			mpInterfaceD3DDevice->SetTextureStageState( 0, D3DTSS_COLORARG1, D3DTA_TEXTURE );
			mpInterfaceD3DDevice->SetTextureStageState( 0, D3DTSS_COLORARG2, D3DTA_DIFFUSE );
			mpInterfaceD3DDevice->SetTextureStageState( 0, D3DTSS_ALPHAOP,   D3DTOP_SELECTARG1);
			mpInterfaceD3DDevice->SetTextureStageState( 0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE );
			EngineResetColourMode();
			mpInterfaceD3DDevice->SetRenderState( D3DRS_ALPHATESTENABLE, 1 );
			mpInterfaceD3DDevice->SetRenderState( D3DRS_ALPHABLENDENABLE, TRUE );
			mpInterfaceD3DDevice->SetRenderState( D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
			mpInterfaceD3DDevice->SetRenderState( D3DRS_DESTBLEND, D3DBLEND_INVSRCCOLOR);

			//  Duplicating the state changes here so the engine knows whats what
			//		((TODO) Should probably work out a cleaner way of handling this for multiple devices)
			if ( mpInterfaceD3DDevice == EngineGetDXDevice() )
			{			
				EngineEnableAlphaTest( 0 );
				EngineEnableBlend( TRUE );
			}
		}

		if ( mpInterfaceInstance->mpFontSystem->IsFontFilteringOn( mnCurrentRenderFont ) == TRUE )
		{
			mpInterfaceInstance->EnableTextureFiltering( TRUE );
//			InterfaceSetGlobalParam( INTF_TEXTURE_FILTERING, 2 );
		}
		else
		{
			mpInterfaceInstance->EnableTextureFiltering( FALSE );
//			InterfaceSetGlobalParam( INTF_TEXTURE_FILTERING, 0 );
		}

		mpInterfaceInstance->mpInterfaceInternals->SetStreamSource( 0, mpxCurrentFontVertexBuffer, 0, sizeof(FLATVERTEX) );
		mpInterfaceD3DDevice->DrawPrimitive( D3DPT_TRIANGLELIST, 0, nDrawHowMany );

/*		if ( mpxCurrentFontVertexBuffer == mpxFontVertexBuffer1 )
		{
			mpxCurrentFontVertexBuffer = mpxFontVertexBuffer2;
		}
		else
		{
			mpxCurrentFontVertexBuffer = mpxFontVertexBuffer1;
		}
*/
		if( FAILED( mpxCurrentFontVertexBuffer->Lock( 0, 0, (VERTEX_LOCKTYPE)&mpFontVertices, D3DLOCK_DISCARD ) ) )
		{
			PANIC_IF(TRUE,"Font vertex buffer lock failed" );
		}
	}

	mnFontVertexIndex = 0;
}



void FontSystem::InitialiseFontBuffersDX( void )
{
	if ( mpxFontVertexBuffer1 == NULL )
	{
		if( FAILED( mpInterfaceInstance->mpInterfaceInternals->CreateVertexBuffer( SIZE_OF_FONT_VERTEX_BUFFER * sizeof(FLATVERTEX),
													  D3DUSAGE_WRITEONLY|D3DUSAGE_DYNAMIC, D3DFVF_FLATVERTEX,
													  &mpxFontVertexBuffer1 ) ) )
		{
//			PANIC_IF( TRUE, "Couldnt create font Vertex buffer");
			return;
		}
	}
	mpxCurrentFontVertexBuffer = mpxFontVertexBuffer1;
}



void FontSystem::StringRenderBegin( void )
{
	mpInterfaceInstance->EnableTextureFiltering( FALSE );
//	InterfaceSetGlobalParam( INTF_TEXTURE_FILTERING, 2 );
	mpInterfaceD3DDevice->SetFVF( D3DFVF_FLATVERTEX );
	mpInterfaceD3DDevice->SetRenderState( D3DRS_LIGHTING, FALSE );
	mpInterfaceD3DDevice->SetRenderState( D3DRS_FOGENABLE, 0 );//nFlag );
	mpInterfaceD3DDevice->SetRenderState( D3DRS_CULLMODE, D3DCULL_NONE );
    mpInterfaceD3DDevice->SetRenderState( D3DRS_ZENABLE, FALSE );
    mpInterfaceD3DDevice->SetRenderState( D3DRS_ZWRITEENABLE, FALSE );
	
	//  Duplicating the state changes here so the engine knows whats what
	//		((TODO) Should probably work out a cleaner way of handling this for multiple devices)
	if ( mpInterfaceD3DDevice == EngineGetDXDevice() )
	{			
		EngineSetVertexFormat( VERTEX_FORMAT_FLATVERTEX );
		EngineEnableLighting( FALSE );
		EngineEnableFog( FALSE );
		EngineEnableCulling( 0 );
		EngineEnableZTest( FALSE );
		EngineEnableZWrite( FALSE );
	}

	if( FAILED( mpxCurrentFontVertexBuffer->Lock( 0, 0, (VERTEX_LOCKTYPE)&mpFontVertices, D3DLOCK_DISCARD ) ) )
	{
		PANIC_IF(TRUE,"Font vertex buffer lock failed" );
        return;
	}
}


/***************************************************************************
 * Function    : RenderStrings
 * Params      : Layer
 * Description : Whacks out primitives for all the text added during the rendering frame
 ***************************************************************************/
void FontSystem::RenderStrings( int nLayer )
{
int		nLoop;
RECT	xRect;
uint32	ulCol;
int		nFont;
int		nFlag;
float	fTextScale;
bool	bHasBegunStringRender = false;
bool	bHasStringsInThisLayer = false;

	if ( !mpxCurrentFontVertexBuffer ) return;

	UpdateTrueTypeFonts();

	xRect.right = 0;
	xRect.bottom = 0;

	for ( mnCurrentRenderFont = 0; 	mnCurrentRenderFont < MAX_FONTS_IN_GAME; mnCurrentRenderFont++ )
	{
		if ( ( mnCurrentRenderFont >= 8 ) && ( mpFontDefs[mnCurrentRenderFont] == NULL ) ) continue;		// (fonts 8 up are only for apps that load them)
		bHasStringsInThisLayer = false;

		for ( nLoop = 0; nLoop < mnPosInTextBuffer; nLoop++ )
		{
			if ( maxTextBuffer[ nLoop ].nLayer == nLayer )
			{
				fTextScale = 0.0f;
				nFont = maxTextBuffer[ nLoop ].bFont;
				if ( nFont == mnCurrentRenderFont )
				{
					bHasStringsInThisLayer = true;
					if ( bHasBegunStringRender == false )
					{
						StringRenderBegin();
						bHasBegunStringRender = true;
					}
					ulCol = InterfaceGetARGBForColour( maxTextBuffer[ nLoop ].nCol );
					if ( maxTextBuffer[ nLoop ].bAlphaFade != 0 )		// added under InterfaceSetAlphaScale
					{
						ulCol = ( ulCol & 0x00FFFFFF ) | ( ( ( ( ulCol >> 24 ) * ( 255 - maxTextBuffer[ nLoop ].bAlphaFade ) ) / 255 ) << 24 );
					}

					fTextScale = maxTextBuffer[nLoop].fScale;
					if ( ( maxTextBuffer[ nLoop ].nAlign == ALIGN_LEFT ) ||
						 ( maxTextBuffer[ nLoop ].nAlign == ALIGN_SCALED ) )
					{
						xRect.left = maxTextBuffer[ nLoop ].nX;
						xRect.top = maxTextBuffer[ nLoop ].nY;	
					}
					else
					{	
						xRect.left		= maxTextBuffer[nLoop].xAlignRect.left;
						xRect.right		= maxTextBuffer[nLoop].xAlignRect.right;
						xRect.top		= maxTextBuffer[nLoop].xAlignRect.top;	
						xRect.bottom	= maxTextBuffer[nLoop].xAlignRect.top + 10;	
					}
					nFlag = maxTextBuffer[nLoop].wFlag;
					switch ( maxTextBuffer[ nLoop ].nCol )
					{
					case COL_PUBLIC_DROP_SHADOW:
					case COL_CHATGROUP_DROP_SHADOW:
					case COL_SYSMSG_DROP_SHADOW:
					case COL_WARNING:
						nFlag |= FONT_FLAG_DROP_SHADOW;
						break;
					default:
						break;
					}
					mnCurrentFontFlags = nFlag;
					FontDrawText( maxTextBuffer[ nLoop ].acString, &xRect, maxTextBuffer[ nLoop ].nAlign, ulCol, nFont, nFlag, fTextScale  );
					if ( nFlag & FONT_FLAG_UNDERLINED )
					{
					int		nWidth = GetStringWidth( maxTextBuffer[ nLoop ].acString, nFont );
					int		nHeight = GetStringHeight( maxTextBuffer[ nLoop ].acString, nFont );
						InterfaceLine( nLayer, xRect.left, xRect.top + nHeight, xRect.left + nWidth, xRect.top + nHeight, ulCol, ulCol );
					}
					mnCurrentFontFlags = 0;
				}
			}
		}

		if ( bHasStringsInThisLayer )
		{
			DrawFontBufferDX();
		}
	}

	if ( bHasBegunStringRender )
	{
		mpxCurrentFontVertexBuffer->Unlock();
		mpInterfaceInstance->EnableTextureFiltering( FALSE );
//		InterfaceSetGlobalParam( INTF_TEXTURE_FILTERING, 0 );
	}

}



/***************************************************************************
 * Function    : FreeResources
 ***************************************************************************/
void FontSystem::FreeResources( BOOL bFreeEverything )
{
    if( mpxFontVertexBuffer1 != NULL )
	{
        mpxFontVertexBuffer1->Release();
		mpxFontVertexBuffer1 = NULL;
	}

    if( mpxFontVertexBuffer2 != NULL )
	{
        mpxFontVertexBuffer2->Release();
		mpxFontVertexBuffer2 = NULL;
	}
	mpxCurrentFontVertexBuffer = NULL;

	if ( bFreeEverything )
	{
		FontDefFreeAll();
	}

}


