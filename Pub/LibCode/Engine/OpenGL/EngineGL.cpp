#include <windows.h>		// For OpenGL

#include "GL/glew.h"
#include <gl/gl.h>


#include <StandardDef.h>
#include <Engine.h>
#include <Interface.h>

#include "../LibCode/Interface/OpenGL/TextureLoader/InterfaceTextureManager.h"
#include "EngineGL.h"


void	EngineInitFromInterface( void )
{
	EngineInit();

}



void	EngineDefaultState( void )
{


}

void	EngineResetBlendOp( void )
{
	// todo (blend modes are TODO in the OpenGL back-end)
}

void	EngineSetDefaultStateAlphaFunc( int nCompareFunc )
{
	// todo (DX9 only for now, see EngineDX.cpp)
}

void	EngineSceneShadowsGetLightViewProjection( ENGINEMATRIX* pxMatrixOut )
{
	// No shadow maps in the OpenGL back-end yet
	EngineMatrixIdentity( pxMatrixOut );
}

void	EngineSceneShadowsSetTexelSnap( BOOL bFlag )
{
	// No shadow maps in the OpenGL back-end yet
}

void	EngineSceneShadowsSetCascades( int nCascades, float fNearScale )
{
	// No shadow maps in the OpenGL back-end yet
}

int		EngineSceneShadowsGetCascades( void )
{
	return( 1 );
}

void	EngineSceneShadowsBeginCascade( int nCascade )
{
	// No shadow maps in the OpenGL back-end yet
}

void	EngineSceneShadowsSetCascadeBlend( float fBand )
{
	// No shadow maps in the OpenGL back-end yet
}

void	EngineSceneShadowsSetCasterFloat4( const char* szConstantName, const float* pafValues )
{
	// No shadow maps in the OpenGL back-end yet
}

void	EngineSceneShadowsRebindCasterShaders( void )
{
	// No shadow maps in the OpenGL back-end yet
}

void	EngineSetFogExtras( const float* pafHeight4, const float* pafSunColour4, const float* pafSunDir4 )
{
	// Shader fog extras are DX9-only for now
}

void	EngineSetFogSky( const ENGINEMATRIX* pxViewProj, const float* pafInfo4 )
{
	// Shader fog extras are DX9-only for now
}

void	EngineSetModelRenderReleasesSavedTexture( BOOL bFlag )
{
	// Nothing to do here (the DX9 model renderer's GetTexture leak, see ModelRenderingDX.cpp)
}

void	EngineSetRenderTargetTexture( TEXTURE_HANDLE hTexture, uint32 ulClearCol, BOOL bClear )
{
	// TODO
}

void		EngineSceneShadowsSetRenderParams( float fLightCamTargetDist, float fLightNearPlane, float fLightFarPlane, float fFOVMod )
{
	// TODO
}

TEXTURE_HANDLE	EngineCreateRenderTargetTexture( int nWidth, int nHeight, int mode, const char* szTrackingName )
{
	// TODO
	return( NOTFOUND );
}

void				EngineRestoreRenderTarget( void )
{
	// TODO

}

//--------------------------------------------------
// EngineSetBlendMode
//	Sets the type of semi-transparent blending
//--------------------------------------------------
void	EngineSetBlendMode( int nBlendMode )
{

	switch( nBlendMode )
	{
	case BLEND_MODE_SRCALPHA_ADDITIVE:
	// TODO
		break;
	case BLEND_MODE_ALPHABLEND:
	// TODO
		break;
	case BLEND_MODE_COLOUR_SUBTRACTIVE:
	// TODO
		break;
	case BLEND_MODE_COLOUR_BLEND:
	// TODO
		break;
	case BLEND_MODE_COLOUR_ADDITIVE:
	// TODO
		break;
	}
}


void	EngineEnableZWrite( BOOL bFlag )
{
	glDepthMask(GL_TRUE);
}

void	EngineEnableZTest( BOOL bFlag )
{
	glDepthFunc(GL_LEQUAL);
	glEnable(GL_DEPTH_TEST);

}

void			EngineSetShadowMultitexture( BOOL bFlag )
{
	// todo
}

void			EngineSetShadowMultitextureExplicitStage( BOOL bOn )
{
	// (no texture stages here)
}

void	EngineEnableTextureAddressClamp( int nFlag )
{
	// TODO
}

void	EngineSetColourMode( int nTexLayer, int nColourMode )
{
	// TODO
}

void	EngineResetColourMode( void )
{

}

void	EngineEnableWireframe( int nFlag )
{
	// TODO

}


void	EngineSetWorldMatrix( const ENGINEMATRIX* pxWorldMatrix )
{
	// todo

}

void	EngineEnableCulling( int flag )
{
	glFrontFace(GL_CCW);
	glCullFace(GL_BACK);
	glEnable(GL_CULL_FACE);
}

void	EngineEnableSpecular( int flag )
{
	// TODO
}

void	EngineEnableBlend( int nFlag )
{
// TODO
}

extern int	TexturedOverlayCreate( int nLayer, TEXTURE_HANDLE hTexture );

int				EngineTextureCreateInterfaceOverlay( int nLayer, TEXTURE_HANDLE hTexture )
{
	if ( hTexture >= 0 )
	{
		return( TexturedOverlayCreate( nLayer, hTexture ) );
	}
	else
	{
		return( NOTFOUND );
	}
}

void	EngineSetZBias( int Value )
{
// TODO

}

void	EngineSetShadeMode( int nFlag )
{

}

BOOL	EngineTextureIsFullyLoaded( TEXTURE_HANDLE nTexHandle )
{
	return( TRUE );
}

TEXTURE_HANDLE	EngineLoadTexture( const char* szFilename, int nMode, int* pnErrorFlag )
{
	return( (TEXTURE_HANDLE)( InterfaceLoadTexture( szFilename, 0 ) ) );
}


void	EngineReleaseTexture( TEXTURE_HANDLE* pnHandle )
{
	if ( *pnHandle > 0 )
	{ 
		InterfaceReleaseTexture( *pnHandle );
		*pnHandle = 0;
	}
}

void EngineSetStandardMaterial( void )
{
	// todo
}

void	EngineSetTexture( int nTex, TEXTURE_HANDLE nTexHandle )
{
	InterfaceSetTextureAsCurrent( nTexHandle );
}

void	EngineGetRayForScreenCoord( int nScreenX, int nScreenY, VECT* pxRayStart, VECT* pxRayDir )
{
	// todo
}

void	EngineSetMaterial( ENGINEMATERIAL* pxMaterial )
{
	// todo
}

void		EngineSetMaterialColourSource( BOOL bFlag )
{
	// todo

}

void		EngineActivateLight( int nLightNum, ENGINE_LIGHT* pLight )
{
	// todo
}

void	EngineSetLightSlotTracking( BOOL bFlag )
{
	// todo
}

void	EngineSetMaxPointLights( int nMax )
{
	// todo
}

void	EngineEnableLighting( int nFlag )
{
	// todo

}


TEXTURE_HANDLE	EngineLoadTextureFromFileInMem( byte* pbMem, int nMipMode, int* pnErrorFlag, int nMemSize, const char* szOptionalFilename )
{
	return( (TEXTURE_HANDLE)InterfaceGetTextureFromFileInMem( "temp.jpg", pbMem, nMemSize, 0 ) );
}

void	EngineSetLoadTextureFromFileInMemUsesDefaultPool( BOOL bFlag )
{
	// Nothing to do here (D3D9Ex only, see TextureManagerDX.cpp)
}

void	EngineSetCreateTextureUsesDefaultPool( BOOL bFlag )
{
	// Nothing to do here (D3D9Ex only, see TextureManagerDX.cpp)
}

void	EngineSetLoadTextureFromMemUsesDefaultPool( BOOL bFlag )
{
	// Nothing to do here (D3D9Ex only, see TextureManagerDX.cpp)
}


void				EngineSetPixelShader( LPGRAPHICSPIXELSHADER, const char* szShaderName )
{

}

void				EngineSetVertexShader( LPGRAPHICSVERTEXSHADER, const char* szShaderName )
{

}

void	EngineEnableFog( int nFlag )
{
	// todo

}

void	EngineEnableAlphaTest( int nFlag )
{
	// todo

}

void	EngineSetVertexFormat( int nVertexFormat )
{
	
}