
#include "EngineDX.h"

#include <StandardDef.h>
#include <Engine.h>
#include <Interface.h>

//#include "../../Universal/GameCode/FrontEnd/Screens/FEVideoOptions.h"		// TEMP - for debug indicators

#include "TextureManagerDX.h"
#include "ShaderLoaderDX.h"
#include "PostProcessDX.h"

LPGRAPHICSPIXELSHADER			mpHighPassPixelShader = NULL;
LPGRAPHICSPIXELSHADER			mpBlurHPixelShader = NULL;
LPGRAPHICSPIXELSHADER			mpBlurVPixelShader = NULL;
LPGRAPHICSPIXELSHADER			mpBlurFullPixelShader = NULL;
LPGRAPHICSPIXELSHADER			mpBasicPixelShader = NULL;
LPGRAPHICSVERTEXSHADER			mpBasicVertexShader = NULL;

LPGRAPHICSCONSTANTBUFFER		mpHighPassPSConstantTable = NULL;
LPGRAPHICSCONSTANTBUFFER		mpBlurHPSConstantTable = NULL;
LPGRAPHICSCONSTANTBUFFER		mpBlurVPSConstantTable = NULL;
LPGRAPHICSCONSTANTBUFFER		mpBlurFullPSConstantTable = NULL;
LPGRAPHICSCONSTANTBUFFER		mpBasicVSConstantTable = NULL;
LPGRAPHICSCONSTANTBUFFER		mpBasicPSConstantTable = NULL;



BOOL				mboPostProcessShowDebugBlurPassOutput = FALSE;
BOOL				mboPostProcessEnabled = TRUE;
BOOL				mboPostProcessTestModeEnabled = FALSE;
BOOL				mboBloomPassEnabled = TRUE;
TEXTURE_HANDLE		mhPostProcessRenderTarget = NOTFOUND;
TEXTURE_HANDLE		mhPostProcessSmallRenderTarget = NOTFOUND;
TEXTURE_HANDLE		mhPostProcessSmallBlurRenderTarget = NOTFOUND;
int					mhPostProcessOutputVertexBuffer = NOTFOUND;
int					mhPostProcessSmallQuadVertexBuffer = NOTFOUND;
int					mhPostProcessOutputAlphaVertexBuffer = NOTFOUND;
int					mnBlurQualityMod = 1;
int		mnSmallTargetW = 256;
int		mnSmallTargetH = 256;
float	mfHighpassThreshold = 0.3f;
float	mfFullBlurAmount = 0.0f;
int					mhPostProcessGrabScreenTexture = NOTFOUND;
float	msfPostProcessDefaultBloomValue = 0.5f;

// The full blur ("FULLBLUR"). Both switches are off unless an app asks, which leaves the post-process as it always was
static BOOL						msbPostProcessFullBlurTwoPass = FALSE;		// "FULLBLURTWOPASS": BlurFull.psh built as BLUR_PASS_H and BLUR_PASS_V
static BOOL						msbPostProcessExplicitState = FALSE;		// "EXPLICITSTATE": the screen quads' matrices set here each frame
static BOOL						msbPostProcessFullBlurTwoPassLoaded = FALSE;	// (tried, whether or not it worked)
static LPGRAPHICSPIXELSHADER	mspBlurFullHPixelShader = NULL;
static LPGRAPHICSPIXELSHADER	mspBlurFullVPixelShader = NULL;
static LPGRAPHICSCONSTANTBUFFER	mspBlurFullHPSConstantTable = NULL;
static LPGRAPHICSCONSTANTBUFFER	mspBlurFullVPSConstantTable = NULL;
static int						msnPostProcessFullBlurState = ENGINE_POSTPROCESS_FULLBLUR_NOT_DRAWN;
static BOOL						msbPostProcessFullBlurNoShader = FALSE;		// "FULLBLURNOSHADER": draw as if the blur's shaders hadn't loaded

int	EngineCreateVertexBufferQuad( int width, int height, uint32 ulCol, const char* szTrackingName )
{
int			nVertexBufferHandle;
ENGINEBUFFERVERTEX		vertices[6];
ENGINEBUFFERVERTEX*		pxVertexBuffer = &vertices[0];
ENGINEBUFFERVERTEX*		pxBaseVertex = pxVertexBuffer;
int			nLoop;

	memset( vertices, 0, sizeof(ENGINEBUFFERVERTEX) * 6 );

	/** First tri **/
	pxVertexBuffer->position.x = 0.0f;
	pxVertexBuffer->position.y = 0.0f;
	pxVertexBuffer->position.z = 0.1f;
	pxVertexBuffer->normal.z = 1.0f;
	pxVertexBuffer->tu = 0.0f;
	pxVertexBuffer->tv = 0.0f;
	pxVertexBuffer->color    = ulCol;
	pxVertexBuffer++;
	pxVertexBuffer->position.x = (float)( width ) - 1.0f;
	pxVertexBuffer->position.y = 0.0f;
	pxVertexBuffer->position.z = 0.1f;
	pxVertexBuffer->normal.z = 1.0f;
	pxVertexBuffer->tu = 1.0f;
	pxVertexBuffer->tv = 0.0f;
	pxVertexBuffer->color    = ulCol;
	pxVertexBuffer++;
	pxVertexBuffer->position.x = 0.0f;
	pxVertexBuffer->position.y = (float)( height ) - 1.0f;
	pxVertexBuffer->position.z = 0.1f;
	pxVertexBuffer->normal.z = 1.0f;
	pxVertexBuffer->tu = 0.0f;
	pxVertexBuffer->tv = 1.0f;
	pxVertexBuffer->color    = ulCol;
	pxVertexBuffer++;

	// 2ND TRI
	pxVertexBuffer->position.x = (float)( width ) - 1.0f;
	pxVertexBuffer->position.y = 0.0f;
	pxVertexBuffer->position.z = 0.1f;
	pxVertexBuffer->normal.z = 1.0f;
	pxVertexBuffer->color    = ulCol;
	pxVertexBuffer->tu = 1.0f;
	pxVertexBuffer->tv = 0.0f;
	pxVertexBuffer++;
	pxVertexBuffer->position.x = (float)( width ) - 1.0f;
	pxVertexBuffer->position.y = (float)( height ) - 1.0f;
	pxVertexBuffer->position.z = 0.1f;
	pxVertexBuffer->normal.z = 1.0f;
	pxVertexBuffer->color    = ulCol;
	pxVertexBuffer->tu = 1.0f;
	pxVertexBuffer->tv = 1.0f;
	pxVertexBuffer++;
	pxVertexBuffer->position.x = 0.0f;
	pxVertexBuffer->position.y = (float)( height ) - 1.0f;
	pxVertexBuffer->position.z = 0.1f;
	pxVertexBuffer->normal.z = 1.0f;
	pxVertexBuffer->color    = ulCol;
	pxVertexBuffer->tu = 0.0f;
	pxVertexBuffer->tv = 1.0f;
	pxVertexBuffer++;

	nVertexBufferHandle = EngineCreateVertexBuffer( 6, 0, szTrackingName );
	EngineVertexBufferLock( nVertexBufferHandle, TRUE );

	for ( nLoop = 0; nLoop < 6; nLoop++ )
	{
		EngineVertexBufferAdd( nVertexBufferHandle, &vertices[nLoop] );
	}

	EngineVertexBufferUnlock( nVertexBufferHandle );

	return( nVertexBufferHandle );


}


int	EnginePostProcessGenerateQuad( int width, int height, uint32 ulCol )
{
	return( EngineCreateVertexBufferQuad(width, height, ulCol, "Postprocess Rect" ) );

}


void		EnginePostProcessSetTestMode( BOOL bFlag )
{
	mboPostProcessTestModeEnabled = bFlag;
}

void		EnginePostProcessSetEnabled( BOOL bFlag )
{
	mboPostProcessEnabled = bFlag;
}


BOOL		EnginePostProcessStartScene( uint32 ulBackgroundCol )
{
BOOL	bRet = TRUE;

	if ( mboPostProcessEnabled )
	{
		if ( mhPostProcessRenderTarget == NOTFOUND )
		{
			bRet = EnginePostProcessInitGraphics();	
		}

		if ( bRet == TRUE )
		{
			EngineSetRenderTargetTexture( mhPostProcessRenderTarget, ulBackgroundCol, TRUE );
		}
		else
		{
#ifdef INCLUDE_DEBUG_INDICATORS
			FEVideoOptionsSetDebugIndicator( DEBUGIND_NO_RENDER_TARGET, 1 );
#endif
		}
	}
	return( bRet );
}

void		EnginePostProcessGrabScreen( int hDestTexture )
{
	mhPostProcessGrabScreenTexture = hDestTexture;
}

void	EngineSetOrthogonalCameraView( int width, int height )
{
ENGINEMATRIX Ortho2D;	
ENGINEMATRIX xMatrix;
	
	EngineMatrixOrtho( &Ortho2D, (float)width, (float)height );
	EngineMatrixIdentity( &xMatrix );

	// Set View to identity
	EngineSetViewMatrix( &xMatrix );

	// Set world matrix to convert Y up and center in screen
	xMatrix._22 = -1.0f;
	xMatrix._41 = (float)( -(width/2) );
	xMatrix._42 = (float)( +(height/2) );
	EngineSetWorldMatrix( &xMatrix );
	EngineSetProjectionMatrix( &Ortho2D);

}


//---------------------------------------------------------------------------------------------
// The full blur's own states. Its passes read the scene through samplers whose states nothing else here sets (a
// sampler_state block in a .psh does nothing outside an effect), so they used to get whatever the last draw of the
// scene left: the texture loader's MIRROR addressing, any filter, sRGB reads. These set what the blur needs and put
// back what was there, so the passes after it see what they always did.
//---------------------------------------------------------------------------------------------
#define		POSTPROCESS_BLUR_SAMPLER_STATES		8
#define		POSTPROCESS_BLUR_RENDER_STATES		9
#define		POSTPROCESS_BLUR_STAGES				2

static const D3DSAMPLERSTATETYPE	msaePostProcessBlurSamplerStates[POSTPROCESS_BLUR_SAMPLER_STATES] =
{
	D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV, D3DSAMP_MAGFILTER, D3DSAMP_MINFILTER,
	D3DSAMP_MIPFILTER, D3DSAMP_MIPMAPLODBIAS, D3DSAMP_MAXMIPLEVEL, D3DSAMP_SRGBTEXTURE
};
static const DWORD					msadwPostProcessBlurSamplerValues[POSTPROCESS_BLUR_SAMPLER_STATES] =
{
	D3DTADDRESS_CLAMP, D3DTADDRESS_CLAMP, D3DTEXF_LINEAR, D3DTEXF_LINEAR,
	D3DTEXF_NONE, 0, 0, FALSE
};
static const D3DRENDERSTATETYPE		msaePostProcessBlurRenderStates[POSTPROCESS_BLUR_RENDER_STATES] =
{
	D3DRS_SRGBWRITEENABLE, D3DRS_ALPHATESTENABLE, D3DRS_ALPHABLENDENABLE, D3DRS_COLORWRITEENABLE,
	// (A screen quad mustn't be depth tested, fogged, stencilled or scissored by what the scene's last draw left)
	D3DRS_ZENABLE, D3DRS_ZWRITEENABLE, D3DRS_FOGENABLE, D3DRS_STENCILENABLE, D3DRS_SCISSORTESTENABLE
};
static const DWORD					msadwPostProcessBlurRenderValues[POSTPROCESS_BLUR_RENDER_STATES] =
{
	FALSE, FALSE, FALSE, ( D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA ),
	D3DZB_FALSE, FALSE, FALSE, FALSE, FALSE
};

typedef struct
{
	DWORD					adwSampler[POSTPROCESS_BLUR_STAGES][POSTPROCESS_BLUR_SAMPLER_STATES];
	DWORD					adwRender[POSTPROCESS_BLUR_RENDER_STATES];
	IDirect3DBaseTexture9*	pxStage1Texture;
	int						nStages;

} POSTPROCESS_BLUR_SAVED_STATE;

/***************************************************************************
 * Function    : EnginePostProcessBlurStatesBegin
 * Params      : nStages - 1 = sampler 0 only, 2 = sampler 1 as well (the two-pass blur's second pass)
 * Description : Sets the samplers and render states the full blur's draws depend on, keeping what was there
 ***************************************************************************/
static void		EnginePostProcessBlurStatesBegin( POSTPROCESS_BLUR_SAVED_STATE* pxSaved, int nStages )
{
int		nStage;
int		nLoop;

	memset( pxSaved, 0, sizeof( POSTPROCESS_BLUR_SAVED_STATE ) );
	pxSaved->nStages = nStages;
	for ( nStage = 0; nStage < nStages; nStage++ )
	{
		for ( nLoop = 0; nLoop < POSTPROCESS_BLUR_SAMPLER_STATES; nLoop++ )
		{
			mpEngineDevice->GetSamplerState( nStage, msaePostProcessBlurSamplerStates[nLoop], &pxSaved->adwSampler[nStage][nLoop] );
			mpEngineDevice->SetSamplerState( nStage, msaePostProcessBlurSamplerStates[nLoop], msadwPostProcessBlurSamplerValues[nLoop] );
		}
	}
	for ( nLoop = 0; nLoop < POSTPROCESS_BLUR_RENDER_STATES; nLoop++ )
	{
		mpEngineDevice->GetRenderState( msaePostProcessBlurRenderStates[nLoop], &pxSaved->adwRender[nLoop] );
		mpEngineDevice->SetRenderState( msaePostProcessBlurRenderStates[nLoop], msadwPostProcessBlurRenderValues[nLoop] );
	}
	if ( nStages > 1 )
	{
		mpEngineDevice->GetTexture( 1, &pxSaved->pxStage1Texture );
	}
}

/***************************************************************************
 * Function    : EnginePostProcessBlurStatesEnd
 * Description : Puts back what EnginePostProcessBlurStatesBegin found
 ***************************************************************************/
static void		EnginePostProcessBlurStatesEnd( POSTPROCESS_BLUR_SAVED_STATE* pxSaved )
{
int		nStage;
int		nLoop;

	for ( nStage = 0; nStage < pxSaved->nStages; nStage++ )
	{
		for ( nLoop = 0; nLoop < POSTPROCESS_BLUR_SAMPLER_STATES; nLoop++ )
		{
			mpEngineDevice->SetSamplerState( nStage, msaePostProcessBlurSamplerStates[nLoop], pxSaved->adwSampler[nStage][nLoop] );
		}
	}
	for ( nLoop = 0; nLoop < POSTPROCESS_BLUR_RENDER_STATES; nLoop++ )
	{
		mpEngineDevice->SetRenderState( msaePostProcessBlurRenderStates[nLoop], pxSaved->adwRender[nLoop] );
	}
	if ( pxSaved->nStages > 1 )
	{
		// (The scene's target mustn't stay bound as a texture: the next frame draws into it)
		mpEngineDevice->SetTexture( 1, pxSaved->pxStage1Texture );
		SAFE_RELEASE( pxSaved->pxStage1Texture );
	}
}

/***************************************************************************
 * Function    : EnginePostProcessFullBlurSetConstants
 * Params      : nSourceW, nSourceH - size of the texture the pass reads, pixels
 * Description : Every named constant a BlurFull shader reads. xScreenSize used to be left to whichever shader last
 *				 wrote that register (BlurV's table, with the small target's size)
 ***************************************************************************/
static void		EnginePostProcessFullBlurSetConstants( LPGRAPHICSCONSTANTBUFFER pxConstantTable, int nSourceW, int nSourceH )
{
VECT	xSourceSize;

	if ( pxConstantTable == NULL ) return;

	xSourceSize.x = (float)( ( nSourceW > 0 ) ? nSourceW : 1 );
	xSourceSize.y = (float)( ( nSourceH > 0 ) ? nSourceH : 1 );
	xSourceSize.z = 0.0f;
	EngineShaderConstantsSetVect( pxConstantTable, "xScreenSize", &xSourceSize );
	EngineShaderConstantsSetFloat( pxConstantTable, "fBlurRange", mfFullBlurAmount );
}

/***************************************************************************
 * Function    : EnginePostProcessFullBlurLoadTwoPass
 * Description : The two-pass blur's shaders, built from BlurFull.psh the first time they're wanted (so an app that
 *				 never asks for "FULLBLURTWOPASS" compiles nothing new)
 ***************************************************************************/
static void		EnginePostProcessFullBlurLoadTwoPass( void )
{
	if ( msbPostProcessFullBlurTwoPassLoaded == TRUE ) return;
	msbPostProcessFullBlurTwoPassLoaded = TRUE;

	mspBlurFullHPixelShader = EngineLoadPixelShaderWithDefine( "BlurFull", "BLUR_PASS_H", &mspBlurFullHPSConstantTable );
	mspBlurFullVPixelShader = EngineLoadPixelShaderWithDefine( "BlurFull", "BLUR_PASS_V", &mspBlurFullVPSConstantTable );
}

static void		EnginePostProcessFullBlurSetState( int nState )
{
	if ( nState != msnPostProcessFullBlurState )
	{
		msnPostProcessFullBlurState = nState;
		SysDebugPrint( "PostProcess: full blur %s", ( nState == ENGINE_POSTPROCESS_FULLBLUR_TWO_PASS ) ? "two-pass" :
						( ( nState == ENGINE_POSTPROCESS_FULLBLUR_SINGLE_PASS ) ? "single pass" : "NOT AVAILABLE (shader didn't load): scene drawn unblurred" ) );
	}
}

/***************************************************************************
 * Function    : EnginePostProcessGetFullBlurState
 * Returns     : ENGINE_POSTPROCESS_FULLBLUR_* : how the last full blur was drawn
 ***************************************************************************/
int		EnginePostProcessGetFullBlurState( void )
{
	return( msnPostProcessFullBlurState );
}

/***************************************************************************
 * Function    : EnginePostProcessDrawFullBlur
 * Description : The scene's target onto the back buffer, blurred by mfFullBlurAmount. Nothing here depends on a
 *				 sampler state or pixel shader constant left by an earlier draw. If the blur's shader didn't load (a
 *				 GPU or driver that won't take it), the scene goes up unblurred rather than through fixed function
 *				 with whatever stage states were left.
 ***************************************************************************/
static void		EnginePostProcessDrawFullBlur( void )
{
POSTPROCESS_BLUR_SAVED_STATE	xSaved;
int		nFullW = InterfaceGetRenderWidth();
int		nFullH = InterfaceGetRenderHeight();

	if ( msbPostProcessFullBlurTwoPass == TRUE )
	{
		EnginePostProcessFullBlurLoadTwoPass();
	}

	if ( ( msbPostProcessFullBlurTwoPass == TRUE ) &&
		 ( msbPostProcessFullBlurNoShader == FALSE ) &&
		 ( mspBlurFullHPixelShader != NULL ) &&
		 ( mspBlurFullVPixelShader != NULL ) &&
		 ( mhPostProcessSmallRenderTarget != NOTFOUND ) )
	{
		// Pass 1: the scene blurred along x into the small target (free here: the bloom's highpass has been read out
		// of it by the vertical blur, and its horizontal blur writes it afresh afterwards)
		EnginePostProcessBlurStatesBegin( &xSaved, 2 );
		EngineSetOrthogonalCameraView( mnSmallTargetW, mnSmallTargetH );
		EngineSetRenderTargetTexture( mhPostProcessSmallRenderTarget, 0, TRUE );
		EngineSetTextureNoDebugOverride( 0, mhPostProcessRenderTarget );
		EngineSetPixelShader( mspBlurFullHPixelShader, "BlurFullH" );
		EnginePostProcessFullBlurSetConstants( mspBlurFullHPSConstantTable, nFullW, nFullH );
		EngineVertexBufferRender( mhPostProcessSmallQuadVertexBuffer, TRIANGLE_LIST );
		EngineRestoreRenderTarget();

		// Pass 2: that blurred along y onto the back buffer, over the scene itself (sampler 1) where BlurFull.psh's
		// panel gate says so
		EngineSetOrthogonalCameraView( nFullW, nFullH );
		EngineSetTextureNoDebugOverride( 0, mhPostProcessSmallRenderTarget );
		mpEngineDevice->SetTexture( 1, EngineGetTextureDirectDX( mhPostProcessRenderTarget ) );
		EngineSetPixelShader( mspBlurFullVPixelShader, "BlurFullV" );
		EnginePostProcessFullBlurSetConstants( mspBlurFullVPSConstantTable, mnSmallTargetW, mnSmallTargetH );
		EngineVertexBufferRender( mhPostProcessOutputVertexBuffer, TRIANGLE_LIST );
		EnginePostProcessBlurStatesEnd( &xSaved );
		EnginePostProcessFullBlurSetState( ENGINE_POSTPROCESS_FULLBLUR_TWO_PASS );
	}
	else if ( ( mpBlurFullPixelShader != NULL ) && ( msbPostProcessFullBlurNoShader == FALSE ) )
	{
		// The single pass
		EnginePostProcessBlurStatesBegin( &xSaved, 1 );
		EngineSetOrthogonalCameraView( nFullW, nFullH );
		EngineSetPixelShader( mpBlurFullPixelShader, "BlurFull" );
		EnginePostProcessFullBlurSetConstants( mpBlurFullPSConstantTable, nFullW, nFullH );
		EngineSetTextureNoDebugOverride( 0, mhPostProcessRenderTarget );
		EngineVertexBufferRender( mhPostProcessOutputVertexBuffer, TRIANGLE_LIST );
		EnginePostProcessBlurStatesEnd( &xSaved );
		EnginePostProcessFullBlurSetState( ENGINE_POSTPROCESS_FULLBLUR_SINGLE_PASS );
	}
	else
	{
		// No blur shader: the scene as it is, through the copy shader (or, without that either, fixed function with
		// the stage states set here)
		EnginePostProcessBlurStatesBegin( &xSaved, 1 );
		EngineSetOrthogonalCameraView( nFullW, nFullH );
		EngineSetPixelShader( mpBasicPixelShader, "Basic" );
		if ( mpBasicPixelShader == NULL )
		{
			EngineResetColourMode();
			EngineSetColourMode( 0, COLOUR_MODE_TEXTURE_MODULATE );
		}
		EngineSetTextureNoDebugOverride( 0, mhPostProcessRenderTarget );
		EngineVertexBufferRender( mhPostProcessOutputVertexBuffer, TRIANGLE_LIST );
		EnginePostProcessBlurStatesEnd( &xSaved );
		EnginePostProcessFullBlurSetState( ENGINE_POSTPROCESS_FULLBLUR_UNAVAILABLE );
	}

	// The bloom's horizontal blur, drawn next, reads its xScreenSize from the same register the blur's shaders use
	if ( mpBlurHPSConstantTable )
	{
	VECT	xSmallSize;

		xSmallSize.x = (float)mnSmallTargetW;
		xSmallSize.y = (float)mnSmallTargetH;
		xSmallSize.z = 0.0f;
		EngineShaderConstantsSetVect( mpBlurHPSConstantTable, "xScreenSize", &xSmallSize );
	}
}


void		EnginePostProcessDoBloomPass( void )
{
	// *** This stage copies the renderTarget the game has being rendering to into a smaller buffer with a high-pass filter on it (to pick out just the brightest bits)
	// Render the back frame to the blur target with a highpass threshold applied
	EngineSetOrthogonalCameraView( mnSmallTargetW, mnSmallTargetH );
	EngineSetRenderTargetTexture( mhPostProcessSmallRenderTarget, 0, TRUE );       // Render target is now smallRender
	EngineSetTextureNoDebugOverride( 0, mhPostProcessRenderTarget );
	EngineSetPixelShader(mpHighPassPixelShader, "HighPass" );
	EngineVertexBufferRender( mhPostProcessSmallQuadVertexBuffer, TRIANGLE_LIST );
	EngineRestoreRenderTarget();    // Render target is now back buffer

	// Now do the blur pass (vertical)
	EngineSetRenderTargetTexture( mhPostProcessSmallBlurRenderTarget, 0, TRUE );  // Render target is now smallBlur
	EngineSetTextureNoDebugOverride( 0, mhPostProcessSmallRenderTarget );
	EngineSetPixelShader( mpBlurVPixelShader, "BlurV" );
	EngineVertexBufferRender( mhPostProcessSmallQuadVertexBuffer, TRIANGLE_LIST );
	EngineRestoreRenderTarget();		// Render target is now back buffer

	// If the FullBlur process is active (Set using .. )
	if ( mfFullBlurAmount > 0.0f )
	{
		EnginePostProcessDrawFullBlur();
	}
	// if not showing the debug output
	else if ( !mboPostProcessShowDebugBlurPassOutput )
	{
		// *** This renders the post-process render target onto the backbuffer
		// "EXPLICITSTATE": through the copy shader with its states set here, not through fixed function with the depth
		// test, fog and stage states the scene's last draw left (which drivers don't all treat alike)
		POSTPROCESS_BLUR_SAVED_STATE	xSaved;
		BOOL	bExplicit = ( ( msbPostProcessExplicitState == TRUE ) && ( mpBasicPixelShader != NULL ) ) ? TRUE : FALSE;

		if ( bExplicit == TRUE )
		{
			EnginePostProcessBlurStatesBegin( &xSaved, 1 );
		}
		EngineSetOrthogonalCameraView( InterfaceGetRenderWidth(), InterfaceGetRenderHeight() );
		if ( bExplicit == TRUE )
		{
			EngineSetPixelShader( mpBasicPixelShader, "Basic" );
		}
		else
		{
			EngineSetPixelShader( NULL, NULL );
		}
		EngineSetTextureNoDebugOverride( 0, mhPostProcessRenderTarget );
		if ( EngineVertexBufferRender( mhPostProcessOutputVertexBuffer, TRIANGLE_LIST ) == FALSE )
		{
#ifdef INCLUDE_DEBUG_INDICATORS
			FEVideoOptionsSetDebugIndicator( DEBUGIND_VERTEXBUFFER_RENDERFAIL, 1 );
#endif
		}
		if ( bExplicit == TRUE )
		{
			EnginePostProcessBlurStatesEnd( &xSaved );
		}
	}

	// Complete the blur process (Horizontal blur)
	// *** This stage performs a horizontal blur on the filter target
	EngineSetOrthogonalCameraView( mnSmallTargetW, mnSmallTargetH );
	EngineSetRenderTargetTexture( mhPostProcessSmallRenderTarget, 0, TRUE );
	EngineSetTextureNoDebugOverride( 0, mhPostProcessSmallBlurRenderTarget );
	EngineSetPixelShader(mpBlurHPixelShader, "BlurH" );
	EngineVertexBufferRender( mhPostProcessSmallQuadVertexBuffer, TRIANGLE_LIST );
	EngineRestoreRenderTarget();

	EngineSetOrthogonalCameraView( InterfaceGetRenderWidth(), InterfaceGetRenderHeight() );
	EngineSetPixelShader(mpBasicPixelShader, "Basic");
	if ( mboPostProcessShowDebugBlurPassOutput )
	{
		// *** This stage renders the filtered blur view over the whole backbuffer 
		// Render the blur output  to the backbuffer
		EngineSetTextureNoDebugOverride( 0, mhPostProcessSmallRenderTarget );
		EngineVertexBufferRender( mhPostProcessOutputVertexBuffer, TRIANGLE_LIST );
	}
	else
	{
		// *** This stage renders a filtered blur view over the whole backbuffer using additive alpha
		EngineSetTextureFiltering( 3 );
		// Render the smaller quad over the top with some alpha
		EngineSetTextureNoDebugOverride( 0, mhPostProcessSmallRenderTarget );
		EngineEnableBlend( TRUE );
		EngineSetBlendMode( BLEND_MODE_SRCALPHA_ADDITIVE );
		EngineVertexBufferRender( mhPostProcessOutputAlphaVertexBuffer, TRIANGLE_LIST );
		EngineSetTextureFiltering( 1 );
	}
}


void		EnginePostProcessSetConstants( void )
{
VECT	xScreenSize;
int		nDebugIndicators = 0;

	xScreenSize.x = (float)mnSmallTargetW;
	xScreenSize.y = (float)mnSmallTargetH;
	xScreenSize.z = 0.0f;

	if ( mpHighPassPSConstantTable )
	{
		EngineShaderConstantsSetFloat( mpHighPassPSConstantTable, "gxThreshold", mfHighpassThreshold );
	}
	else
	{
		nDebugIndicators |= 0x1;
	}

	if ( mpBlurHPSConstantTable )
	{
		EngineShaderConstantsSetVect( mpBlurHPSConstantTable, "xScreenSize", &xScreenSize );
	}
	else
	{
		nDebugIndicators |= 0x2;
	}

	if ( mpBlurVPSConstantTable )
	{
		EngineShaderConstantsSetVect( mpBlurVPSConstantTable, "xScreenSize", &xScreenSize );
	}
	else
	{
		nDebugIndicators |= 0x4;
	}

	if ( mpBlurVPSConstantTable ) 
	{
		EngineShaderConstantsSetVect( mpBlurVPSConstantTable, "xScreenSize", &xScreenSize );
	}
	else
	{
		nDebugIndicators |= 0x8;
	}
	if ( mpBasicVSConstantTable )
	{
	D3DXMATRIX matWorld, matView, matProj;

		// The device still holds what the last InterfaceDraw set. With a UI scale that's the 2D space, not the size of the
		// screen quads, which would then come out zoomed. "EXPLICITSTATE" sets them every frame, so the quads don't
		// depend on a 2D draw having come last
		if ( ( InterfaceGetUIScale() != 1.0f ) || ( msbPostProcessExplicitState == TRUE ) )
		{
			EngineSetOrthogonalCameraView( InterfaceGetRenderWidth(), InterfaceGetRenderHeight() );
		}
		mpEngineDevice->GetTransform(D3DTS_WORLD, &matWorld);
		mpEngineDevice->GetTransform(D3DTS_VIEW, &matView);
		mpEngineDevice->GetTransform(D3DTS_PROJECTION, &matProj);

		EngineShaderConstantsSetMatrix( mpBasicVSConstantTable, "gMatWorld", &matWorld );
		EngineShaderConstantsSetMatrix( mpBasicVSConstantTable, "gMatView", &matView );
		EngineShaderConstantsSetMatrix( mpBasicVSConstantTable, "gMatProj", &matProj );
	}
	else
	{
		nDebugIndicators |= 0x10;
	}
#ifdef INCLUDE_DEBUG_INDICATORS
	FEVideoOptionsSetDebugIndicator( DEBUGIND_MISSING_CONSTANT_TABLES, nDebugIndicators );
#endif
}

void	EnginePostProcessEndSceneTestMode( void )
{
	EngineRestoreRenderTarget();  // Render target is now back buffer
	EngineDefaultState();
	EngineSetVertexShader(mpBasicVertexShader, "Basic");
	EngineSetPixelShader(mpBasicPixelShader, "Basic");
	EngineSetStandardMaterial();
	EngineEnableLighting( FALSE );
	EngineSetColourMode( 0, COLOUR_MODE_TEXTURE_MODULATE );
	EngineSetBlendMode( BLEND_MODE_ALPHABLEND );
	EngineEnableCulling( 0 );
	EnginePostProcessSetConstants();
	EngineShadersStandardVertexDeclaration(0);
	EngineEnableBlend( FALSE );
	EngineEnableFog( 0 );
	EngineEnableTextureAddressClamp( 1 );
	EngineSetOrthogonalCameraView( InterfaceGetRenderWidth(), InterfaceGetRenderHeight() );
	EngineSetPixelShader( NULL, NULL );
	EngineSetTextureNoDebugOverride( 0, mhPostProcessRenderTarget );
	if ( EngineVertexBufferRender( mhPostProcessOutputVertexBuffer, TRIANGLE_LIST ) == FALSE )
	{
#ifdef INCLUDE_DEBUG_INDICATORS
		FEVideoOptionsSetDebugIndicator( DEBUGIND_VERTEXBUFFER_RENDERFAIL, 1 );
#endif
	}

	EngineDefaultState();
	EngineSetVertexShader(NULL, NULL);
	EngineSetPixelShader(NULL, NULL);
	EngineEnableBlend( TRUE );
	EngineSetBlendMode( BLEND_MODE_ALPHABLEND );
	EngineEnableLighting( TRUE );
	mpEngineDevice->SetVertexDeclaration( NULL );

}

void		EnginePostProcessEndScene( void )
{
	if ( mboPostProcessEnabled )
	{
		if ( mboPostProcessTestModeEnabled == TRUE )
		{
			EnginePostProcessEndSceneTestMode();
			return;
		}

		// If we've got the textures turned off, we shouldnt do blurring
		if ( msbEngineNoTexturesOverride ) 
		{
			EngineRestoreRenderTarget();
			EngineDefaultState();
			EngineEnableLighting( FALSE );
			EngineSetColourMode( 0, COLOUR_MODE_TEXTURE_MODULATE );
			EngineSetBlendMode( BLEND_MODE_ALPHABLEND );
			EngineEnableCulling( 0 );
			EnginePostProcessSetConstants();
			EngineShadersStandardVertexDeclaration(0);
			EngineEnableBlend( FALSE );
			EngineEnableFog( 0 );

			EngineSetOrthogonalCameraView( InterfaceGetRenderWidth(), InterfaceGetRenderHeight() );
			EngineSetPixelShader(NULL, NULL);
			EngineSetTextureNoDebugOverride( 0, mhPostProcessRenderTarget );
			EngineVertexBufferRender( mhPostProcessOutputVertexBuffer, TRIANGLE_LIST );
		}
		else
		{
		int		nPostProcessOverlay = NOTFOUND;

			EngineRestoreRenderTarget();  // Render target is now back buffer
			if ( mhPostProcessGrabScreenTexture != NOTFOUND )
			{
				EngineSetRenderTargetTexture( mhPostProcessGrabScreenTexture, 0, TRUE );
			}
			EngineDefaultState();
			EngineSetVertexShader(mpBasicVertexShader, "Basic");
			EngineSetPixelShader(mpBasicPixelShader, "Basic");
			EngineSetStandardMaterial();
			EngineEnableLighting( FALSE );
			EngineSetColourMode( 0, COLOUR_MODE_TEXTURE_MODULATE );
			EngineSetBlendMode( BLEND_MODE_ALPHABLEND );
			EngineEnableCulling( 0 );
			EnginePostProcessSetConstants();
			EngineShadersStandardVertexDeclaration(0);
			EngineEnableBlend( FALSE );
			EngineEnableFog( 0 );
			EngineEnableTextureAddressClamp( 1 );

			if ( mboBloomPassEnabled == TRUE )
			{
				EnginePostProcessDoBloomPass();
			}
			else
			{
				// ** This stage copies the game output directly onto the main back buffer
				POSTPROCESS_BLUR_SAVED_STATE	xSaved;

				if ( msbPostProcessExplicitState == TRUE )
				{
					EnginePostProcessBlurStatesBegin( &xSaved, 1 );
				}
				EngineSetOrthogonalCameraView( InterfaceGetRenderWidth(), InterfaceGetRenderHeight() );
				EngineSetPixelShader(mpBasicPixelShader, "Basic");
				EngineSetTextureNoDebugOverride( 0, mhPostProcessRenderTarget );
				if ( EngineVertexBufferRender( mhPostProcessOutputVertexBuffer, TRIANGLE_LIST ) == FALSE )
				{
#ifdef INCLUDE_DEBUG_INDICATORS
					FEVideoOptionsSetDebugIndicator( DEBUGIND_VERTEXBUFFER_RENDERFAIL, 1 );
#endif
				}
				if ( msbPostProcessExplicitState == TRUE )
				{
					EnginePostProcessBlurStatesEnd( &xSaved );
				}
			}

			if ( mhPostProcessGrabScreenTexture != NOTFOUND )
			{
				EngineRestoreRenderTarget();  // Render target is now back buffer
				EngineSetOrthogonalCameraView( InterfaceGetRenderWidth(), InterfaceGetRenderHeight() );
				EngineSetPixelShader(mpBasicPixelShader, "Basic");
				EngineEnableBlend( FALSE );
				EngineSetTextureNoDebugOverride( 0, mhPostProcessGrabScreenTexture );
				// Copy texture copy to back buffer
				EngineVertexBufferRender( mhPostProcessOutputVertexBuffer, TRIANGLE_LIST );
				mhPostProcessGrabScreenTexture = NOTFOUND;
			}
			EngineDefaultState();
			EngineSetVertexShader(NULL, NULL);
			EngineSetPixelShader(NULL, NULL);
			EngineEnableBlend( TRUE );
			EngineSetBlendMode( BLEND_MODE_ALPHABLEND );
			EngineEnableLighting( TRUE );
			mpEngineDevice->SetVertexDeclaration( NULL );
		}

		//if ( InterfaceGetDrawRegionWidth() != 0 )
//		{
//			InterfaceSetDrawRegion( 0, 0, InterfaceGetDrawRegionWidth(), InterfaceGetDrawRegionHeight() );
//		}
	}
	else
	{
		EngineDefaultState();
		EngineSetVertexShader(NULL, NULL);
		EngineSetPixelShader(NULL, NULL);
		EngineEnableBlend( TRUE );
		EngineSetBlendMode( BLEND_MODE_ALPHABLEND );
		EngineEnableLighting( TRUE );
		mpEngineDevice->SetVertexDeclaration( NULL );
	}
	
}

void	EnginePostProcessCreateVertexBuffers( void )
{
uint32		ulCol;

	if ( EngineIsVRMode() )
	{
		if ( EngineHasOculus() )
		{
			InterfaceSetDrawRegion( 0, 0, 960, 1080 );
		}
		else
		{
			InterfaceSetDrawRegion( 0, 0, 0, 0 );
			InterfaceSetDrawRegion( 0, 0, InterfaceGetRenderWidth()/2, InterfaceGetRenderHeight() );
		}
	}
	mhPostProcessOutputVertexBuffer = EnginePostProcessGenerateQuad( InterfaceGetRenderWidth(), InterfaceGetRenderHeight(), 0xFFFFFFFF );
	if ( mhPostProcessOutputVertexBuffer == NOTFOUND )
	{
#ifdef INCLUDE_DEBUG_INDICATORS
		FEVideoOptionsSetDebugIndicator( DEBUGIND_VERTEXBUFFER_CREATEFAIL, 1 );
#endif
	}
	mhPostProcessSmallQuadVertexBuffer = EnginePostProcessGenerateQuad( mnSmallTargetW, mnSmallTargetH, 0xFFFFFFFF ); 
	if ( mhPostProcessSmallQuadVertexBuffer == NOTFOUND )
	{
#ifdef INCLUDE_DEBUG_INDICATORS
		FEVideoOptionsSetDebugIndicator( DEBUGIND_VERTEXBUFFER_CREATEFAIL, 2 );
#endif
	}
	ulCol = GetColWithModifiedAlpha( 0xffffffff, msfPostProcessDefaultBloomValue );
	mhPostProcessOutputAlphaVertexBuffer = EnginePostProcessGenerateQuad( InterfaceGetRenderWidth(), InterfaceGetRenderHeight(), ulCol );
	if ( mhPostProcessOutputAlphaVertexBuffer == NOTFOUND )
	{
#ifdef INCLUDE_DEBUG_INDICATORS
		FEVideoOptionsSetDebugIndicator( DEBUGIND_VERTEXBUFFER_CREATEFAIL, 4 );
#endif
	}
	InterfaceSetDrawRegion( 0, 0, 0, 0 );

}

BOOL		EnginePostProcessInitGraphics( void )
{
	if ( mhPostProcessRenderTarget == NOTFOUND )
	{
		mnSmallTargetW = InterfaceGetRenderWidth() / mnBlurQualityMod;
		mnSmallTargetH = InterfaceGetRenderHeight() / mnBlurQualityMod;

		mhPostProcessRenderTarget = EngineCreateRenderTargetTexture( InterfaceGetRenderWidth(), InterfaceGetRenderHeight(), 1, "PostProcess" );	
		if ( mhPostProcessRenderTarget == NOTFOUND )
		{
			mboPostProcessEnabled = FALSE;
			return( FALSE );		
		}
		mhPostProcessSmallRenderTarget = EngineCreateRenderTargetTexture( mnSmallTargetW, mnSmallTargetH, 1, "PostProcess Small" );
		mhPostProcessSmallBlurRenderTarget = EngineCreateRenderTargetTexture( mnSmallTargetW, mnSmallTargetH, 1, "PostProcess Blur" );

		EnginePostProcessCreateVertexBuffers();

		mpHighPassPixelShader = EngineLoadPixelShader( "Highpass", &mpHighPassPSConstantTable, 0 );
		mpBlurHPixelShader = EngineLoadPixelShader( "BlurH", &mpBlurHPSConstantTable, 0 );
		mpBlurVPixelShader = EngineLoadPixelShader( "BlurV", &mpBlurVPSConstantTable, 0 );
		mpBasicVertexShader = EngineLoadVertexShader("Basic", &mpBasicVSConstantTable, 0 );
		mpBasicPixelShader = EngineLoadPixelShader( "Basic", &mpBasicPSConstantTable, 0 );
		mpBlurFullPixelShader = EngineLoadPixelShader( "BlurFull", &mpBlurFullPSConstantTable, 0 );
		if ( mpHighPassPixelShader == NULL )
		{
			mboPostProcessEnabled = FALSE;
			return( FALSE );
		}
	}
	return( TRUE );
}

void		EnginePostProcessFreeGraphics( void )
{
	EngineReleaseTexture( &mhPostProcessRenderTarget );
	EngineReleaseTexture( &mhPostProcessSmallRenderTarget );
	EngineReleaseTexture( &mhPostProcessSmallBlurRenderTarget );
	EngineVertexBufferFree( mhPostProcessOutputVertexBuffer );
	EngineVertexBufferFree( mhPostProcessSmallQuadVertexBuffer );
	EngineVertexBufferFree( mhPostProcessOutputAlphaVertexBuffer );
	
	mhPostProcessOutputVertexBuffer = NOTFOUND;
	mhPostProcessSmallQuadVertexBuffer = NOTFOUND;
	mhPostProcessOutputAlphaVertexBuffer = NOTFOUND;

	EngineReleaseConstantBuffer( &mpHighPassPSConstantTable );
	EngineReleaseConstantBuffer( &mpBlurHPSConstantTable );
	EngineReleaseConstantBuffer( &mpBlurVPSConstantTable );
	EngineReleaseConstantBuffer( &mpBasicVSConstantTable );
	EngineReleaseConstantBuffer( &mpBasicPSConstantTable );
	EngineReleaseConstantBuffer( &mpBlurFullPSConstantTable );
	if ( mspBlurFullHPSConstantTable ) EngineReleaseConstantBuffer( &mspBlurFullHPSConstantTable );
	if ( mspBlurFullVPSConstantTable ) EngineReleaseConstantBuffer( &mspBlurFullVPSConstantTable );
	SAFE_RELEASE( mspBlurFullHPixelShader );
	mspBlurFullHPixelShader = NULL;
	SAFE_RELEASE( mspBlurFullVPixelShader );
	mspBlurFullVPixelShader = NULL;
	msbPostProcessFullBlurTwoPassLoaded = FALSE;		// (built again when next wanted)


	SAFE_RELEASE( mpHighPassPixelShader );
	mpHighPassPixelShader = NULL;
	SAFE_RELEASE( mpBlurHPixelShader )
	mpBlurHPixelShader = NULL;
	SAFE_RELEASE( mpBlurVPixelShader )
	mpBlurVPixelShader = NULL;
	SAFE_RELEASE( mpBlurFullPixelShader )
	mpBlurFullPixelShader = NULL;
	SAFE_RELEASE( mpBasicVertexShader )
	mpBasicVertexShader = NULL;
	SAFE_RELEASE( mpBasicPixelShader )
	mpBasicPixelShader = NULL;

}


void		EnginePostProcessSetValue( const char* szName, float fValue )
{
	if ( stricmp( szName, "BLOOM" ) == 0 )
	{
		if ( mhPostProcessOutputAlphaVertexBuffer != NOTFOUND )
		{
		uint32		ulCol;

			if ( fValue < 0.0f ) fValue = 0.0f;
			if ( fValue > 1.0f ) fValue = 1.0f;
			// Kept, so a RELOAD (device reset) rebuilds the quad at this value rather than the start-up default
			msfPostProcessDefaultBloomValue = fValue;
			ulCol = (uint32)( fValue * 255.0f );
			ulCol <<= 24;
			ulCol |= 0xFFFFFF;

			if ( EngineIsVRMode() ) 
			{
				if ( EngineHasOculus() )
				{
					InterfaceSetDrawRegion( 0, 0, 960, 1080 );
				}
				else
				{	InterfaceSetDrawRegion( 0, 0, 0, 0 );
					InterfaceSetDrawRegion( 0, 0, InterfaceGetRenderWidth()/2, InterfaceGetRenderHeight() );
				}
			}
			EngineVertexBufferFree( mhPostProcessOutputAlphaVertexBuffer );
			mhPostProcessOutputAlphaVertexBuffer = EnginePostProcessGenerateQuad( InterfaceGetRenderWidth(), InterfaceGetRenderHeight(), ulCol );
			InterfaceSetDrawRegion( 0, 0, 0, 0 );
		}
		else
		{
			msfPostProcessDefaultBloomValue = fValue;
		}

	}
	else if ( stricmp( szName, "FULLBLUR" ) == 0 )
	{
		mfFullBlurAmount = fValue;
		if ( mfFullBlurAmount >= 50.0f )
		{
			mfFullBlurAmount = 50.0f;
		}
	}
	else if ( stricmp( szName, "FULLBLURTWOPASS" ) == 0 )
	{
		// Opt-in: the full blur as two passes with fixed sample counts. Needs a BlurFull.psh with BLUR_PASS_H and
		// BLUR_PASS_V in it; 0 (the default) is the single pass
		msbPostProcessFullBlurTwoPass = ( fValue != 0.0f ) ? TRUE : FALSE;
	}
	else if ( stricmp( szName, "EXPLICITSTATE" ) == 0 )
	{
		// Opt-in: the screen quads' matrices are set each frame rather than read as the last 2D draw left them
		msbPostProcessExplicitState = ( fValue != 0.0f ) ? TRUE : FALSE;
	}
	else if ( stricmp( szName, "FULLBLURNOSHADER" ) == 0 )
	{
		// For testing what a GPU that won't take the blur's shaders shows: the full blur draws its unblurred fallback
		msbPostProcessFullBlurNoShader = ( fValue != 0.0f ) ? TRUE : FALSE;
	}
	else if ( stricmp( szName, "BLOOMTHRESHOLD" ) == 0 )
	{
		mfHighpassThreshold = fValue;
		if ( mfHighpassThreshold > 1.0f )
		{
			mfHighpassThreshold = 0.99f;
		}
	}
	else if ( stricmp( szName, "SHOWBLOOM") == 0 )
	{
		if ( fValue == 0.0f )
		{	
			mboBloomPassEnabled = FALSE;
		}
		else
		{
			mboBloomPassEnabled = TRUE;
		}
  	}
	else if ( stricmp( szName, "SHOWBLURPASS" ) == 0 )
	{
		if ( fValue == 0.0f )
		{
			mboPostProcessShowDebugBlurPassOutput = FALSE;
		}
		else
		{
			mboPostProcessShowDebugBlurPassOutput = TRUE;
		}
	}
	else if ( stricmp( szName, "BLURQUALITY" ) == 0 )
	{
	int	nOldValue = mnBlurQualityMod;

		if ( fValue <= 0.0f )
		{
			mnBlurQualityMod = 1;
		}
		else if ( fValue <= 1.0f )
		{
			mnBlurQualityMod = 4;
		}
		else if ( fValue <= 2.0f )
		{
			mnBlurQualityMod = 3;
		}
		else if ( fValue <= 3.0f )
		{
			mnBlurQualityMod = 2;
		}
		else 
		{
			mnBlurQualityMod = 1;
		}

		if ( mnBlurQualityMod != nOldValue )
		{
			EnginePostProcessFreeGraphics();
			EnginePostProcessInitGraphics();
		}
	}
	else if ( stricmp( szName, "POSTPROCESS" ) == 0 )
	{
		if ( fValue == 0.0f )
		{
			mboPostProcessEnabled = FALSE;
		}
		else
		{
			mboPostProcessEnabled = TRUE;
		}
	}
	else if ( stricmp( szName, "RELOAD" ) == 0 )
	{
		EnginePostProcessFreeGraphics();
		EnginePostProcessInitGraphics();
	}
}

