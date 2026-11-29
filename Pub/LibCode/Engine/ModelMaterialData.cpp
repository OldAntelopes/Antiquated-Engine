

#ifdef USING_OPENGL

#endif

#ifdef ENGINEDX		// ---- DirectX
#include "DirectX/EngineDX.h"
#include "DirectX/ShaderLoaderDX.h"
#endif
#ifdef IW_SDK

#endif

#include <stdio.h>
#include <StandardDef.h>
#include <Engine.h>
#include <Rendering.h>
#include "Interface.h"

#include "ModelRendering.h"
#include "ModelMaterialData.h"

#ifdef ENGINEDX
#include "DirectX/ShadowMapDX.h"

LPGRAPHICSPIXELSHADER			mpNormalMapRenderPixelShader = NULL; 
LPGRAPHICSVERTEXSHADER			mpNormalMapRenderVertexShader = NULL; 
LPGRAPHICSCONSTANTBUFFER		mpNormalMapRenderConstantTable = NULL; 
LPGRAPHICSCONSTANTBUFFER		mpNormalMapRenderPSConstantTable = NULL; 
#endif

MATERIAL_COLOUR		mxModelMaterialShaderDiffuse = { 1.0f, 1.0f, 1.0f, 1.0f };
MATERIAL_COLOUR		mxModelMaterialShaderAmbient = { 1.0f, 1.0f, 1.0f, 1.0f };
MATERIAL_COLOUR		mxModelMaterialShaderSpecular = { 1.0f, 1.0f, 1.0f, 1.0f };
MATERIAL_COLOUR		mxModelMaterialShaderEmissive = { 1.0f, 1.0f, 1.0f, 1.0f };
float				mModelMaterialShaderSpecularPower = 0.0f;

float	mfShadowEpsilon = 0.00005f;

BOOL		mbModelMaterialsHasLoadedShaders = FALSE;

D3DXVECTOR4		mxEmssiveVecValue( 0.0f, 0.0f, 0.0f, 0.0f );

// Added to every material's emissive in the model shader while the app has set it (EngineSetModelEmissiveBoost). 0 unless
// an app sets it, which leaves the shader's emissive exactly as the material has it
static MATERIAL_COLOUR	msxModelMaterialEmissiveBoost = { 0.0f, 0.0f, 0.0f, 0.0f };

//----------------------------------------------------------------------------------------------------
// Pixel shader variants of the model material shader (opt-in, ModelMaterialsAddPixelShaderVariant; Elemental doesn't use
// them). An app can compile its ATMMaterial.psh again with a preprocessor define (The Universal: a landscape-only build) and
// select it round some draws. The selected variant takes ATMMaterial's place everywhere in this file:
// ModelMaterialsActivateNormalShader binds it and every constant goes to its registers. Each variant has its own register
// layout, so on a switch the engine's constants (lights, fog, shadows, material, the flags) and the last value of every
// float4 the app set through ModelMaterialsShaderSetFloat4 are sent again to the newly bound one. Variant 0 is ATMMaterial.
#define	MAX_MODEL_PS_VARIANTS			4
#define	MAX_MODEL_PS_FLOAT4_CACHE		128

typedef struct
{
	char						szDefine[32];
	char						szLabel[32];
#ifdef ENGINEDX
	LPGRAPHICSPIXELSHADER		pShader;
	LPGRAPHICSCONSTANTBUFFER	pConstantTable;
#endif
} MODEL_PS_VARIANT;

typedef struct
{
	char		szName[48];
	float		afValue[4];
} MODEL_PS_FLOAT4;

static MODEL_PS_VARIANT	msaxModelPSVariants[MAX_MODEL_PS_VARIANTS];		// [0] holds ATMMaterial's while another is selected
static int				msnNumModelPSVariants = 0;						// 0 until an app adds one: the feature is off
static int				msnModelPSVariantSelected = 0;
static BOOL				msbModelPSVariantNeedsResend = FALSE;			// selected while not bound: resend when next activated
static MODEL_PS_FLOAT4	msaxModelPSFloat4Cache[MAX_MODEL_PS_FLOAT4_CACHE];
static int				msnModelPSFloat4CacheUsed = 0;
static BOOL				msbModelPSLastFlags[3] = { TRUE, FALSE, FALSE };	// last activation's diffuse, normal, specular map flags
static int				msnModelPSLastLighting = -1;					// -1 = never set
static int				msnModelPSLastOverlay = -1;

static void		ModelMaterialsSetPixelShaderConstants( BOOL bHasDiffuseMap, BOOL bHasNormalMap, BOOL bHasSpecularMap );
static void		ModelMaterialsBindSelectedShaders( void );
static void		ModelMaterialsResendVariantState( void );

//----------------------------------------------------------------------------------------------------

/***************************************************************************
 * Function    : ModelMaterialShaderUploadEmissive
 * Description : Sends the current material's emissive, plus any boost, to the model shader
 ***************************************************************************/
static void	ModelMaterialShaderUploadEmissive( void )
{
#ifdef ENGINEDX
#ifdef TUD9
	if ( mpNormalMapRenderPSConstantTable )
	{
	D3DXHANDLE		handle = mpNormalMapRenderPSConstantTable->GetConstantByName(NULL, "gMaterialEmissive");
	MATERIAL_COLOUR	xEmissive = mxModelMaterialShaderEmissive;

		if ( handle )
		{
			xEmissive.fRed += msxModelMaterialEmissiveBoost.fRed;
			xEmissive.fGreen += msxModelMaterialEmissiveBoost.fGreen;
			xEmissive.fBlue += msxModelMaterialEmissiveBoost.fBlue;
			mpNormalMapRenderPSConstantTable->SetFloatArray( mpEngineDevice, handle, (float*)&xEmissive, 4 );
		}
	}
#endif
#endif
}

/***************************************************************************
 * Function    : EngineSetModelEmissiveBoost
 * Description : Opt-in: adds this colour to the emissive of everything the model shader draws from now on, until it's set
 *				 back to 0. For highlighting one model: set it, draw, clear it. Takes effect straight away, so a model with no
 *				 materials of its own (drawn with whatever material was last set) gets it too
 ***************************************************************************/
void	EngineSetModelEmissiveBoost( float fRed, float fGreen, float fBlue )
{
	if ( ( fRed != msxModelMaterialEmissiveBoost.fRed ) ||
		 ( fGreen != msxModelMaterialEmissiveBoost.fGreen ) ||
		 ( fBlue != msxModelMaterialEmissiveBoost.fBlue ) )
	{
		msxModelMaterialEmissiveBoost.fRed = fRed;
		msxModelMaterialEmissiveBoost.fGreen = fGreen;
		msxModelMaterialEmissiveBoost.fBlue = fBlue;
		ModelMaterialShaderUploadEmissive();
	}
}

/***************************************************************************
 * Function    : EngineResendModelMaterial
 * Description : See Engine.h. Uploads the cached material colours again, whether or not they've changed
 ***************************************************************************/
void	EngineResendModelMaterial( void )
{
#ifdef ENGINEDX
#ifdef TUD9
	if ( mpNormalMapRenderPSConstantTable )
	{
	D3DXHANDLE handle;

		handle = mpNormalMapRenderPSConstantTable->GetConstantByName( NULL, "gMaterialDiffuse" );
		if ( handle ) mpNormalMapRenderPSConstantTable->SetFloatArray( mpEngineDevice, handle, (float*)&mxModelMaterialShaderDiffuse, 4 );
		handle = mpNormalMapRenderPSConstantTable->GetConstantByName( NULL, "gMaterialSpecular" );
		if ( handle ) mpNormalMapRenderPSConstantTable->SetFloatArray( mpEngineDevice, handle, (float*)&mxModelMaterialShaderSpecular, 4 );
		handle = mpNormalMapRenderPSConstantTable->GetConstantByName( NULL, "gMaterialAmbient" );
		if ( handle ) mpNormalMapRenderPSConstantTable->SetFloatArray( mpEngineDevice, handle, (float*)&mxModelMaterialShaderAmbient, 4 );
		ModelMaterialShaderUploadEmissive();
		handle = mpNormalMapRenderPSConstantTable->GetConstantByName( NULL, "gMaterialSpecularPower" );
		if ( handle ) mpNormalMapRenderPSConstantTable->SetFloat( mpEngineDevice, handle, mModelMaterialShaderSpecularPower );
	}
#endif
#endif
}

void		ModelMaterialShaderSetMaterialProperties( MATERIAL_COLOUR* pxDiffuse, MATERIAL_COLOUR* pxAmbient, MATERIAL_COLOUR* pxSpecular, MATERIAL_COLOUR* pxEmissive, float fSpecularPower )
{
	if ( ( pxDiffuse->fRed != mxModelMaterialShaderDiffuse.fRed ) ||
		 ( pxDiffuse->fGreen != mxModelMaterialShaderDiffuse.fGreen ) ||
		 ( pxDiffuse->fBlue != mxModelMaterialShaderDiffuse.fBlue ) ||
		 ( pxDiffuse->fAlpha != mxModelMaterialShaderDiffuse.fAlpha ) ||
		 ( pxAmbient->fRed != mxModelMaterialShaderAmbient.fRed ) ||
		 ( pxAmbient->fGreen != mxModelMaterialShaderAmbient.fGreen ) ||
		 ( pxAmbient->fBlue != mxModelMaterialShaderAmbient.fBlue ) ||
		 ( pxSpecular->fRed != mxModelMaterialShaderSpecular.fRed ) ||
		 ( pxSpecular->fGreen != mxModelMaterialShaderSpecular.fGreen ) ||
		 ( pxSpecular->fBlue != mxModelMaterialShaderSpecular.fBlue ) ||
		 ( pxEmissive->fRed != mxModelMaterialShaderEmissive.fRed ) ||
		 ( pxEmissive->fGreen != mxModelMaterialShaderEmissive.fGreen ) ||
		 ( pxEmissive->fBlue != mxModelMaterialShaderEmissive.fBlue ) ||
		 ( fSpecularPower != mModelMaterialShaderSpecularPower ) )
	{
		mxModelMaterialShaderDiffuse = *pxDiffuse;
		mxModelMaterialShaderAmbient = *pxAmbient;
		mxModelMaterialShaderSpecular = *pxSpecular;
		mxModelMaterialShaderEmissive = *pxEmissive;

		mxModelMaterialShaderEmissive.fAlpha = 1.0f;
		mxModelMaterialShaderAmbient.fAlpha = 1.0f;
		
		mModelMaterialShaderSpecularPower = fSpecularPower;
#ifdef ENGINEDX
#ifdef TUD9
		D3DXHANDLE handle; 

		if ( mpNormalMapRenderPSConstantTable)
		{
			handle = mpNormalMapRenderPSConstantTable->GetConstantByName(NULL, "gMaterialDiffuse");
			if ( handle )
			{
				mpNormalMapRenderPSConstantTable->SetFloatArray( mpEngineDevice, handle, (float*)&mxModelMaterialShaderDiffuse, 4 );
			}

			handle = mpNormalMapRenderPSConstantTable->GetConstantByName(NULL, "gMaterialSpecular");
			if ( handle )
			{
				mpNormalMapRenderPSConstantTable->SetFloatArray( mpEngineDevice, handle, (float*)&mxModelMaterialShaderSpecular, 4 );
			}

			handle = mpNormalMapRenderPSConstantTable->GetConstantByName(NULL, "gMaterialAmbient");
			if ( handle )
			{
				mpNormalMapRenderPSConstantTable->SetFloatArray( mpEngineDevice, handle, (float*)&mxModelMaterialShaderAmbient, 4 );
			}

			ModelMaterialShaderUploadEmissive();		// (plus any boost the app has set)

			handle = mpNormalMapRenderPSConstantTable->GetConstantByName(NULL, "gMaterialSpecularPower");
			if ( handle )
			{
				mpNormalMapRenderPSConstantTable->SetFloat( mpEngineDevice, handle, mModelMaterialShaderSpecularPower );
			}
		
		}
#endif
#endif
	}
}


void		ModelMaterialsFreeShader( void )
{
#ifdef ENGINEDX
#ifdef TUD9
int		nLoop;

	// Variants first (their defines are kept, so ModelMaterialsLoadShader builds them again), with ATMMaterial's own back in place
	if ( msnNumModelPSVariants > 0 )
	{
		ModelMaterialsSelectPixelShaderVariant( 0 );
		for ( nLoop = 1; nLoop < msnNumModelPSVariants; nLoop++ )
		{
			SAFE_RELEASE( msaxModelPSVariants[nLoop].pConstantTable );
			SAFE_RELEASE( msaxModelPSVariants[nLoop].pShader );
		}
	}
	SAFE_RELEASE( mpNormalMapRenderConstantTable );
	SAFE_RELEASE( mpNormalMapRenderPSConstantTable );
#endif
	SAFE_RELEASE( mpNormalMapRenderPixelShader );
	SAFE_RELEASE( mpNormalMapRenderVertexShader );
#endif 
	mbModelMaterialsHasLoadedShaders = FALSE;
}


void		ModelMaterialsLoadShader( void )
{
	if ( !mbModelMaterialsHasLoadedShaders )
	{
		mbModelMaterialsHasLoadedShaders = TRUE;

#ifdef ENGINEDX
		if ( mpEngineDevice )
		{
#ifdef TUD11
			mpNormalMapRenderVertexShader = EngineLoadVertexShader( "ATMMaterial", NULL, 0 );
			mpNormalMapRenderPixelShader = EngineLoadPixelShader( "ATMMaterial", NULL, 0 );
#else
			mpNormalMapRenderVertexShader = EngineLoadVertexShader( "ATMMaterial", &mpNormalMapRenderConstantTable, 0 );
			mpNormalMapRenderPixelShader = EngineLoadPixelShader( "ATMMaterial", &mpNormalMapRenderPSConstantTable, 0 );
			if ( msnNumModelPSVariants > 0 )
			{
			int		nLoop;

				for ( nLoop = 1; nLoop < msnNumModelPSVariants; nLoop++ )
				{
					msaxModelPSVariants[nLoop].pShader = EngineLoadPixelShaderWithDefine( "ATMMaterial", msaxModelPSVariants[nLoop].szDefine, &msaxModelPSVariants[nLoop].pConstantTable );
				}
			}
#endif
		}
#endif
	}
}

/***************************************************************************
 * Function    : ModelMaterialsAddPixelShaderVariant
 * Description : Opt-in (see above). Builds the app's ATMMaterial.psh again with szDefine set to 1, as another variant of the
 *				 model material pixel shader, named szLabel (draw probes show it). Returns its number for
 *				 ModelMaterialsSelectPixelShaderVariant (1 up), or NOTFOUND if it didn't compile or there's no room.
 *				 Adding the same define again returns the one already made.
 ***************************************************************************/
int		ModelMaterialsAddPixelShaderVariant( const char* szDefine, const char* szLabel )
{
#ifdef TUD9
int		nLoop;
int		nNew;

	if ( ( szDefine == NULL ) || ( szDefine[0] == 0 ) ) return( NOTFOUND );
	if ( !mbModelMaterialsHasLoadedShaders )
	{
		ModelMaterialsLoadShader();
	}
	if ( ( mpEngineDevice == NULL ) || ( mpNormalMapRenderPixelShader == NULL ) ) return( NOTFOUND );

	for ( nLoop = 1; nLoop < msnNumModelPSVariants; nLoop++ )
	{
		if ( strcmp( msaxModelPSVariants[nLoop].szDefine, szDefine ) == 0 )
		{
			return( ( msaxModelPSVariants[nLoop].pShader != NULL ) ? nLoop : NOTFOUND );
		}
	}
	if ( msnNumModelPSVariants == 0 )
	{
		memset( msaxModelPSVariants, 0, sizeof( msaxModelPSVariants ) );
		strcpy( msaxModelPSVariants[0].szLabel, "ATMMaterial" );
		msnNumModelPSVariants = 1;
	}
	if ( msnNumModelPSVariants >= MAX_MODEL_PS_VARIANTS ) return( NOTFOUND );

	nNew = msnNumModelPSVariants;
	strncpy( msaxModelPSVariants[nNew].szDefine, szDefine, sizeof( msaxModelPSVariants[nNew].szDefine ) - 1 );
	strncpy( msaxModelPSVariants[nNew].szLabel, ( szLabel != NULL ) ? szLabel : szDefine, sizeof( msaxModelPSVariants[nNew].szLabel ) - 1 );
	msaxModelPSVariants[nNew].pShader = EngineLoadPixelShaderWithDefine( "ATMMaterial", szDefine, &msaxModelPSVariants[nNew].pConstantTable );
	msnNumModelPSVariants++;
	return( ( msaxModelPSVariants[nNew].pShader != NULL ) ? nNew : NOTFOUND );
#else
	return( NOTFOUND );
#endif
}

int		ModelMaterialsGetPixelShaderVariant( void )
{
	return( msnModelPSVariantSelected );
}

/***************************************************************************
 * Function    : ModelMaterialsSelectPixelShaderVariant
 * Description : Makes variant nVariant (0 = ATMMaterial) the model material pixel shader from now on. If the one it
 *				 replaces is bound, the new one is bound straight away and given the current state; otherwise that
 *				 happens when ModelMaterialsActivateNormalShader next binds it. A variant that failed to build is ignored.
 ***************************************************************************/
void	ModelMaterialsSelectPixelShaderVariant( int nVariant )
{
#ifdef TUD9
LPGRAPHICSPIXELSHADER	pCurrentShader = NULL;
BOOL					bWasBound = FALSE;

	if ( ( nVariant < 0 ) || ( nVariant >= msnNumModelPSVariants ) || ( nVariant == msnModelPSVariantSelected ) ) return;
	if ( ( nVariant > 0 ) && ( msaxModelPSVariants[nVariant].pShader == NULL ) ) return;

	if ( ( mpEngineDevice ) && ( mpNormalMapRenderPixelShader != NULL ) )
	{
		mpEngineDevice->GetPixelShader( &pCurrentShader );
		bWasBound = ( pCurrentShader == mpNormalMapRenderPixelShader ) ? TRUE : FALSE;
		if ( pCurrentShader != NULL )
		{
			pCurrentShader->Release();
		}
	}

	// Put the current one back in its slot and take the new one's
	msaxModelPSVariants[msnModelPSVariantSelected].pShader = mpNormalMapRenderPixelShader;
	msaxModelPSVariants[msnModelPSVariantSelected].pConstantTable = mpNormalMapRenderPSConstantTable;
	mpNormalMapRenderPixelShader = msaxModelPSVariants[nVariant].pShader;
	mpNormalMapRenderPSConstantTable = msaxModelPSVariants[nVariant].pConstantTable;
	msaxModelPSVariants[nVariant].pShader = NULL;
	msaxModelPSVariants[nVariant].pConstantTable = NULL;
	msnModelPSVariantSelected = nVariant;

	if ( bWasBound )
	{
		ModelMaterialsSetPixelShaderConstants( msbModelPSLastFlags[0], msbModelPSLastFlags[1], msbModelPSLastFlags[2] );
		EngineSetPixelShader( mpNormalMapRenderPixelShader, msaxModelPSVariants[nVariant].szLabel );
		ModelMaterialsResendVariantState();
		msbModelPSVariantNeedsResend = FALSE;
	}
	else
	{
		msbModelPSVariantNeedsResend = TRUE;
	}
#endif
}

/***************************************************************************
 * Function    : ModelMaterialsResendVariantState
 * Description : After a switch of variant: what ModelMaterialsSetPixelShaderConstants doesn't send. The material (cached
 *				 by ModelMaterialShaderSetMaterialProperties, so sent only on a change), the lighting and overlay flags,
 *				 and every float4 the app has set
 ***************************************************************************/
static void	ModelMaterialsResendVariantState( void )
{
#ifdef TUD9
D3DXHANDLE	handle;
int			nLoop;

	if ( mpNormalMapRenderPSConstantTable == NULL ) return;

	handle = mpNormalMapRenderPSConstantTable->GetConstantByName( NULL, "gMaterialSpecular" );
	if ( handle )
	{
		mpNormalMapRenderPSConstantTable->SetFloatArray( mpEngineDevice, handle, (float*)&mxModelMaterialShaderSpecular, 4 );
	}
	handle = mpNormalMapRenderPSConstantTable->GetConstantByName( NULL, "gMaterialSpecularPower" );
	if ( handle )
	{
		mpNormalMapRenderPSConstantTable->SetFloat( mpEngineDevice, handle, mModelMaterialShaderSpecularPower );
	}
	ModelMaterialShaderUploadEmissive();
	if ( msnModelPSLastLighting >= 0 )
	{
		ModelMaterialsEnableLighting( msnModelPSLastLighting );
	}
	if ( msnModelPSLastOverlay >= 0 )
	{
		ModelMaterialsShaderEnableOverlay( msnModelPSLastOverlay );
	}
	for ( nLoop = 0; nLoop < msnModelPSFloat4CacheUsed; nLoop++ )
	{
		handle = mpNormalMapRenderPSConstantTable->GetConstantByName( NULL, msaxModelPSFloat4Cache[nLoop].szName );
		if ( handle )
		{
			mpNormalMapRenderPSConstantTable->SetFloatArray( mpEngineDevice, handle, msaxModelPSFloat4Cache[nLoop].afValue, 4 );
		}
	}
#endif
}

void		EngineReloadShaders( void )
{
	ModelMaterialsFreeShader();
	ModelMaterialsLoadShader();

#ifdef TUD9
	EngineShadowMapReleaseShaders();
	EngineShadowMapLoadShaders();
#endif
}

void		ModelMaterialsDeactivateNormalShader( void )
{
	EngineSetShadowMultitexture( FALSE );
	EngineSetTexture( 2, NOTFOUND );
	EngineSetTexture( 3, NOTFOUND );
#ifdef ENGINEDX
	EngineSetVertexShader(NULL, NULL );
	EngineSetPixelShader(NULL, NULL );
#endif
}

void		ModelMaterialsNormalShaderUpdateZBias( float fZBias )
{
#ifdef TUD9
	if ( mpNormalMapRenderConstantTable )
	{
	D3DXHANDLE handle; 
		handle = mpNormalMapRenderConstantTable->GetConstantByName(NULL, "gZBias");
		if ( handle )
		{
			mpNormalMapRenderConstantTable->SetFloat( mpEngineDevice, handle, fZBias );
		}
	}
#endif
}

void		ModelMaterialsNormalShaderUpdateWorldTransform( const ENGINEMATRIX* pMatWorld )
{
#ifdef TUD9
	if ( mpNormalMapRenderConstantTable )
	{
	D3DXHANDLE handle; 
		handle = mpNormalMapRenderConstantTable->GetConstantByName(NULL, "gMatWorld");
		if ( handle )
		{
			if ( pMatWorld )
			{
				mpNormalMapRenderConstantTable->SetMatrix(mpEngineDevice, handle, (D3DXMATRIX*)pMatWorld );		
			}
			else
			{
			D3DXMATRIX Identity; 
				D3DXMatrixIdentity(&Identity);
				mpNormalMapRenderConstantTable->SetMatrix(mpEngineDevice, handle, (D3DXMATRIX*)&Identity );		
			}
		}
	}
#endif
}


void		EngineSceneShadowsSetShaderEpsilon( float fVal )
{
	mfShadowEpsilon = fVal;
}

float		EngineSceneShadowsGetShaderEpsilon( void )
{
	return( mfShadowEpsilon );
}

void		ModelMaterialsEnableLighting( BOOL bLightingEnable )
{
	msnModelPSLastLighting = bLightingEnable ? 1 : 0;
#ifdef ENGINEDX
	if ( mpNormalMapRenderPSConstantTable )
	{
	D3DXHANDLE handle; 

		handle = mpNormalMapRenderPSConstantTable->GetConstantByName(NULL, "gLightingEnabled");
		if ( handle )
		{
			mpNormalMapRenderPSConstantTable->SetBool(mpEngineDevice, handle, bLightingEnable );		
		}
	}
#endif
}

// Public (ModelMaterialData.h): set a float4 constant by name on the model material pixel shader, if it declares one
void		ModelMaterialsShaderSetFloat4( const char* szConstantName, const float* pafValues )
{
	// With variants in use, remember it, so a variant selected later gets it too (whether or not this one declares it)
	if ( msnNumModelPSVariants > 0 )
	{
	int		nLoop;

		for ( nLoop = 0; nLoop < msnModelPSFloat4CacheUsed; nLoop++ )
		{
			if ( strcmp( msaxModelPSFloat4Cache[nLoop].szName, szConstantName ) == 0 ) break;
		}
		if ( ( nLoop == msnModelPSFloat4CacheUsed ) &&
			 ( msnModelPSFloat4CacheUsed < MAX_MODEL_PS_FLOAT4_CACHE ) &&
			 ( strlen( szConstantName ) < sizeof( msaxModelPSFloat4Cache[0].szName ) ) )
		{
			strcpy( msaxModelPSFloat4Cache[nLoop].szName, szConstantName );
			msnModelPSFloat4CacheUsed++;
		}
		if ( nLoop < msnModelPSFloat4CacheUsed )
		{
			memcpy( msaxModelPSFloat4Cache[nLoop].afValue, pafValues, sizeof( float ) * 4 );
		}
	}
	if ( mpNormalMapRenderPSConstantTable )
	{
	D3DXHANDLE handle = mpNormalMapRenderPSConstantTable->GetConstantByName( NULL, szConstantName );

		if ( handle )
		{
			mpNormalMapRenderPSConstantTable->SetFloatArray( mpEngineDevice, handle, pafValues, 4 );
		}
	}
}

// Public (ModelMaterialData.h): set a float4 constant by name on the model material vertex shader, if it declares one
void		ModelMaterialsVertexShaderSetFloat4( const char* szConstantName, const float* pafValues )
{
	if ( mpNormalMapRenderConstantTable )
	{
	D3DXHANDLE handle = mpNormalMapRenderConstantTable->GetConstantByName( NULL, szConstantName );

		if ( handle )
		{
			mpNormalMapRenderConstantTable->SetFloatArray( mpEngineDevice, handle, pafValues, 4 );
		}
	}
}
void		ModelMaterialsShaderEnableOverlay( BOOL bHasOverlay )
{
	msnModelPSLastOverlay = bHasOverlay ? 1 : 0;
	if ( mpNormalMapRenderPSConstantTable )
	{
	D3DXHANDLE handle; 

		if ( bHasOverlay == TRUE )
		{
			handle = mpNormalMapRenderPSConstantTable->GetConstantByName(NULL, "gHasNormalMap");
			if ( handle )
			{
				mpNormalMapRenderPSConstantTable->SetFloat( mpEngineDevice, handle, 0.0f );
			}

			handle = mpNormalMapRenderPSConstantTable->GetConstantByName(NULL, "gHasOverlay");
			if ( handle )
			{
				mpNormalMapRenderPSConstantTable->SetFloat( mpEngineDevice, handle, 1.0f );
			}
		}
		else
		{
			handle = mpNormalMapRenderPSConstantTable->GetConstantByName(NULL, "gHasOverlay");
			if ( handle )
			{
				mpNormalMapRenderPSConstantTable->SetFloat( mpEngineDevice, handle, 0.0f );
			}
		}
	}
}

void		ModelMaterialsActivateNormalShader( BOOL bHasDiffuseMap, BOOL bHasNormalMap, BOOL bHasSpecularMap )
{
#ifdef TUD9
D3DXHANDLE handle; 
D3DXMATRIX matWorld, matView, matProj;
D3DXMATRIX	matLightViewProj;

	if ( !mbModelMaterialsHasLoadedShaders )
	{
		ModelMaterialsLoadShader();
	}

	if ( mpNormalMapRenderConstantTable )
	{
		mpEngineDevice->GetTransform(D3DTS_WORLD, &matWorld);
		mpEngineDevice->GetTransform(D3DTS_VIEW, &matView);
		mpEngineDevice->GetTransform(D3DTS_PROJECTION, &matProj);

		// -------- vsh constants
		handle = mpNormalMapRenderConstantTable->GetConstantByName(NULL, "gMatWorld");
		if ( handle )
		{
			mpNormalMapRenderConstantTable->SetMatrix(mpEngineDevice, handle, &matWorld);		
		}

		handle = mpNormalMapRenderConstantTable->GetConstantByName(NULL, "gMatView");
		if ( handle )
		{
			mpNormalMapRenderConstantTable->SetMatrix(mpEngineDevice, handle, &matView);		
		}
		
		
		handle = mpNormalMapRenderConstantTable->GetConstantByName(NULL, "gMatLightViewProj");
		if ( handle )
		{
		ENGINEMATRIX		xMatrix;
			
			EngineShadowMapGetLightViewProjMatrix( &xMatrix );

			mpNormalMapRenderConstantTable->SetMatrix( mpEngineDevice, handle, (D3DXMATRIX*) &xMatrix );

			matLightViewProj = * ( (D3DXMATRIX*) &xMatrix );
		}

		handle = mpNormalMapRenderConstantTable->GetConstantByName(NULL, "gMatProj");
		if ( handle )
		{
			mpNormalMapRenderConstantTable->SetMatrix(mpEngineDevice, handle, &matProj);		
		}
		handle = mpNormalMapRenderConstantTable->GetConstantByName(NULL, "gEyePosition");
		if ( handle )
		{
		VECT	xEyePosition = *EngineCameraGetPos();
			mpNormalMapRenderConstantTable->SetFloatArray( mpEngineDevice, handle, (float*)&xEyePosition, 3 );
		}

		// -------- psh constants
		msbModelPSLastFlags[0] = bHasDiffuseMap;
		msbModelPSLastFlags[1] = bHasNormalMap;
		msbModelPSLastFlags[2] = bHasSpecularMap;
		ModelMaterialsSetPixelShaderConstants( bHasDiffuseMap, bHasNormalMap, bHasSpecularMap );
		ModelMaterialsBindSelectedShaders();
	}
#endif // tud9
}

/***************************************************************************
 * Function    : ModelMaterialsBindSelectedShaders
 * Description : The end of ModelMaterialsActivateNormalShader: binds the shaders (the selected pixel shader variant, normally
 *				 ATMMaterial), and gives a newly selected variant the state it missed
 ***************************************************************************/
static void	ModelMaterialsBindSelectedShaders( void )
{
#ifdef TUD9
	EngineShadersStandardVertexDeclaration(0);

	mpEngineDevice->SetVertexShader(mpNormalMapRenderVertexShader);
	if ( msnNumModelPSVariants == 0 )
	{
		EngineSetPixelShader(mpNormalMapRenderPixelShader, "ATMMaterial");
	}
	else
	{
		EngineSetPixelShader( mpNormalMapRenderPixelShader, msaxModelPSVariants[msnModelPSVariantSelected].szLabel );
		if ( msbModelPSVariantNeedsResend )
		{
			msbModelPSVariantNeedsResend = FALSE;
			ModelMaterialsResendVariantState();
		}
	}
#endif
}

/***************************************************************************
 * Function    : ModelMaterialsSetPixelShaderConstants
 * Description : The engine's own constants on the model material pixel shader: lights, fog, light colours and direction,
 *				 the material's diffuse and ambient, camera, shadow map, and which maps the material has
 ***************************************************************************/
static void	ModelMaterialsSetPixelShaderConstants( BOOL bHasDiffuseMap, BOOL bHasNormalMap, BOOL bHasSpecularMap )
{
#ifdef TUD9
D3DXHANDLE handle;

	{
		// float4 AmbientColor;
		// --float AmbientIntensity;

		// -- float3 LightDirection;
		// float4 DiffuseColor;
		// --float DiffuseIntensity;

		// float4 SpecularColor;
		// -- float3 EyePosition;
		if ( mpNormalMapRenderPSConstantTable )
		{
		ENGINE_LIGHT		xPrimaryLight;

			PixelShaderSetPointLights( mpNormalMapRenderPSConstantTable );
			PixelShaderSetFog( mpNormalMapRenderPSConstantTable );

			EngineGetPrimaryLight( &xPrimaryLight );
			handle = mpNormalMapRenderPSConstantTable->GetConstantByName(NULL, "gLightDirection");
			if ( handle )
			{
			VECT	xLightDirection;

				xLightDirection = xPrimaryLight.Direction;
				VectNormalize( &xLightDirection );
				mpNormalMapRenderPSConstantTable->SetFloatArray( mpEngineDevice, handle, (float*)&xLightDirection, 3 );
			}

			handle = mpNormalMapRenderPSConstantTable->GetConstantByName(NULL, "gMaterialDiffuse");
			if ( handle )
			{
				mpNormalMapRenderPSConstantTable->SetFloatArray( mpEngineDevice, handle, (float*)&mxModelMaterialShaderDiffuse, 4 );
			}
			handle = mpNormalMapRenderPSConstantTable->GetConstantByName(NULL, "gMaterialAmbient");
			if ( handle )
			{
				mpNormalMapRenderPSConstantTable->SetFloatArray( mpEngineDevice, handle, (float*)&mxModelMaterialShaderAmbient, 4 );
			}

			handle = mpNormalMapRenderPSConstantTable->GetConstantByName(NULL, "xCamPos");
			if ( handle )
			{
			VECT*		pxCamPos = EngineCameraGetPos();
				mpNormalMapRenderPSConstantTable->SetFloatArray( mpEngineDevice, handle, (float*)pxCamPos, 3 );
			}

			handle = mpNormalMapRenderPSConstantTable->GetConstantByName(NULL, "gShadowStrength");
			if ( handle )
			{
			float		fShadowStrength = (float)(EngineShadowMapGetStrength() );
				mpNormalMapRenderPSConstantTable->SetFloat( mpEngineDevice, handle, fShadowStrength );
			}

			handle = mpNormalMapRenderPSConstantTable->GetConstantByName(NULL, "gShadowMapSize");
			if ( handle )
			{
			float		fShadowMapSize = (float)(EngineShadowMapGetSize() );
				mpNormalMapRenderPSConstantTable->SetFloat( mpEngineDevice, handle, fShadowMapSize );
			}
			
			handle = mpNormalMapRenderPSConstantTable->GetConstantByName(NULL, "gShadowEpsilon");
			if ( handle )
			{
			float		fShadowEpsilon = mfShadowEpsilon;
				mpNormalMapRenderPSConstantTable->SetFloat( mpEngineDevice, handle, fShadowEpsilon );
			}

			// Shadow cascades (EngineSceneShadowsSetCascades); only shaders that declare it use it
			handle = mpNormalMapRenderPSConstantTable->GetConstantByName(NULL, "gShadowCascadeInfo");
			if ( handle )
			{
			float		afCascadeInfo[4];
				EngineShadowMapGetCascadeInfo( afCascadeInfo );
				mpNormalMapRenderPSConstantTable->SetFloatArray( mpEngineDevice, handle, afCascadeInfo, 4 );
			}
		
			handle = mpNormalMapRenderPSConstantTable->GetConstantByName(NULL, "gHasNormalMap");
			if ( handle )
			{
			float		fNormalMap = 0.0f;
				if ( bHasNormalMap )
				{
					fNormalMap = 1.0f;
				}
				mpNormalMapRenderPSConstantTable->SetFloat( mpEngineDevice, handle, fNormalMap );
			}

			handle = mpNormalMapRenderPSConstantTable->GetConstantByName(NULL, "gHasSpecularMap");
			if ( handle )
			{
			float		fSpecularMap = 0.0f;
				if ( bHasSpecularMap )
				{
					fSpecularMap = 1.0f;
				}
				mpNormalMapRenderPSConstantTable->SetFloat( mpEngineDevice, handle, fSpecularMap );
			}

			handle = mpNormalMapRenderPSConstantTable->GetConstantByName(NULL, "gHasDiffuseMap");
			if ( handle )
			{
			float		fDiffuseMap = 0.0f;
				
				if ( bHasDiffuseMap )
				{
					fDiffuseMap = 1.0f;
				}
				mpNormalMapRenderPSConstantTable->SetFloat( mpEngineDevice, handle, fDiffuseMap );
			}
			
			handle = mpNormalMapRenderPSConstantTable->GetConstantByName(NULL, "gAmbientColor");
			if ( handle )
			{
			float	afColourRGBA[4];

				afColourRGBA[0] = xPrimaryLight.Ambient.r;
				afColourRGBA[1] = xPrimaryLight.Ambient.g;
				afColourRGBA[2] = xPrimaryLight.Ambient.b;
				afColourRGBA[3] = 1.0f;
				mpNormalMapRenderPSConstantTable->SetFloatArray( mpEngineDevice, handle, afColourRGBA, 4 );
			}

			handle = mpNormalMapRenderPSConstantTable->GetConstantByName(NULL, "gDiffuseColor");
			if ( handle )
			{
			float	afColourRGBA[4];

				afColourRGBA[0] = xPrimaryLight.Diffuse.r;
				afColourRGBA[1] = xPrimaryLight.Diffuse.g;
				afColourRGBA[2] = xPrimaryLight.Diffuse.b;
				afColourRGBA[3] = 1.0f;
				mpNormalMapRenderPSConstantTable->SetFloatArray( mpEngineDevice, handle, afColourRGBA, 4 );
			}

			handle = mpNormalMapRenderPSConstantTable->GetConstantByName(NULL, "gSpecularColor");
			if ( handle )
			{
			float	afColourRGBA[4];

				afColourRGBA[0] = xPrimaryLight.Specular.r;
				afColourRGBA[1] = xPrimaryLight.Specular.g;
				afColourRGBA[2] = xPrimaryLight.Specular.b;
				afColourRGBA[3] = 1.0f;
				mpNormalMapRenderPSConstantTable->SetFloatArray( mpEngineDevice, handle, afColourRGBA, 4 );
			}

			handle = mpNormalMapRenderPSConstantTable->GetConstantByName(NULL, "gDiffuseIntensity");
			if ( handle )
			{
			float		fDiffuseIntensity = 1.0f;
				mpNormalMapRenderPSConstantTable->SetFloat( mpEngineDevice, handle, fDiffuseIntensity );
			}
		}
	}
#endif // tud9
}

ModelMaterialData::ModelMaterialData()
{
int		loop;

	for ( loop = 0; loop < MAX_NUM_TEX_CHANNELS; loop++ )
	{
		m_aTexChannels[loop].mszFilename = NULL;
		m_aTexChannels[loop].mhTexture = NOTFOUND;
		m_aTexChannels[loop].m_nSizeOfSourceData = 0;
		m_aTexChannels[loop].m_pSourceData = NULL;
		m_aTexChannels[loop].m_bAllowOverrideTexture = true;
		m_aTexChannels[loop].m_bEmbeddedTexture = false;
	}

	m_szMaterialName = NULL;

	m_BlendType = NONE;
	m_bDoubleSided = false;
	m_bMaterialPropertiesActive = false;
	m_bMaterialPropertiesNightOnly = false;
	m_nChannel = 0;
	m_xChannelEmissive.fRed = m_xChannelEmissive.fGreen = m_xChannelEmissive.fBlue = m_xChannelEmissive.fAlpha = 0.0f;
	m_nSurfaceType = SURFACE_NONE;
	m_nPhysicsSurface = 0;
	for ( loop = 0; loop < 7; loop++ )
	{
		m_afSurface[loop] = 0.0f;
	}
	m_hReliefTexture = NOTFOUND;
	m_fReliefDepth = 0.0f;
	m_nReliefTextureWidth = 0;
	m_nReliefTextureHeight = 0;
	m_pReliefSource = NULL;
	m_nReliefSourceSize = 0;
	m_nCloneTextureMaterial = NOTFOUND;

	for ( loop = 0; loop < NUM_COLOUR_CHANNELS; loop++ )
	{
		m_aColours[loop].fRed = m_aColours[loop].fGreen = m_aColours[loop].fBlue = m_aColours[loop].fAlpha = 0.0f;
	}

	m_aColours[DIFFUSE].fRed = m_aColours[DIFFUSE].fGreen = m_aColours[DIFFUSE].fBlue = m_aColours[DIFFUSE].fAlpha = 1.0f;
	m_aColours[AMBIENT].fRed = m_aColours[AMBIENT].fGreen = m_aColours[AMBIENT].fBlue = m_aColours[AMBIENT].fAlpha = 1.0f;
	m_aColours[SPECULAR].fAlpha = 1.0f;
	m_aColours[EMISSIVE].fAlpha = 1.0f;
	m_specularPower = 0.0f;
	m_pNext = NULL;
}

ModelMaterialData::~ModelMaterialData()
{
int		loop;

	for ( loop = 0; loop < MAX_NUM_TEX_CHANNELS; loop++ )
	{
		if ( m_aTexChannels[loop].mszFilename )
		{
			SystemFree( m_aTexChannels[loop].mszFilename );
			m_aTexChannels[loop].mszFilename = NULL;
		}

		if ( m_aTexChannels[loop].mhTexture != NOTFOUND )
		{
			EngineReleaseTexture( &m_aTexChannels[loop].mhTexture );
		}

		if ( m_aTexChannels[loop].m_pSourceData != NULL )
		{
			SystemFree( m_aTexChannels[loop].m_pSourceData );
			m_aTexChannels[loop].m_pSourceData = NULL;
		}
	}

	if ( m_hReliefTexture != NOTFOUND )
	{
		EngineReleaseTexture( &m_hReliefTexture );
	}
	if ( m_pReliefSource != NULL )
	{
		SystemFree( m_pReliefSource );
		m_pReliefSource = NULL;
	}
}

void	ModelMaterialData::LoadReliefFromMem( byte* pbMem, int nMemSize, float fDepth, int nTextureWidth, int nTextureHeight )
{
	if ( m_hReliefTexture != NOTFOUND )
	{
		EngineReleaseTexture( &m_hReliefTexture );
	}
	m_hReliefTexture = EngineLoadTextureFromFileInMem( pbMem, 0, NULL, nMemSize, NULL );
	m_fReliefDepth = fDepth;
	m_nReliefTextureWidth = nTextureWidth;
	m_nReliefTextureHeight = nTextureHeight;
}

void	ModelMaterialData::SetReliefSource( byte* pbMem, int nMemSize )
{
	if ( m_pReliefSource != NULL )
	{
		SystemFree( m_pReliefSource );
	}
	m_pReliefSource = (byte*)( SystemMalloc( nMemSize ) );
	m_nReliefSourceSize = nMemSize;
	memcpy( m_pReliefSource, pbMem, nMemSize );
}

//----------------------------------------------------------------------------------------------------
// Relief on model materials (opt-in, EngineSetModelRelief). It needs the app's ATMMaterial pixel shader to have the
// relief path: The Universal's does. It shares gLandRelief and sampler s6 with that shader's landscape relief, with
// gLandRelief.w = 2 saying it's a model, gLandReliefEdge = fade start, fade end, then texel sizes.

static BOOL		msbModelReliefEnabled = FALSE;
static float	msfModelReliefDepthScale = 1.0f;
static float	msfModelReliefMaxSteps = 16.0f;
static float	msfModelReliefNormalStrength = 1.0f;
static float	msfModelReliefFadeStart = 40.0f;
static float	msfModelReliefFadeEnd = 90.0f;

void	EngineSetModelRelief( BOOL bEnable, float fDepthScale, float fMaxSteps, float fNormalStrength, float fFadeStart, float fFadeEnd )
{
	msbModelReliefEnabled = bEnable;
	msfModelReliefDepthScale = fDepthScale;
	msfModelReliefMaxSteps = fMaxSteps;
	msfModelReliefNormalStrength = fNormalStrength;
	msfModelReliefFadeStart = fFadeStart;
	msfModelReliefFadeEnd = fFadeEnd;
}

//----------------------------------------------------------------------------------------------------
// State channels (ATMFormat.md, chunk 0x20). A material tagged with a channel gets its lit colour while the app has set
// that channel's strength above 0. The strengths belong to the draw, not the model, so clones sharing these materials can
// differ: the app sets them before drawing a model and clears them after. All 0 unless an app sets them.

static float	msafModelMaterialChannels[MODEL_MATERIAL_NUM_CHANNELS] = { 0.0f };
static BOOL		msabModelMaterialChannelHasColour[MODEL_MATERIAL_NUM_CHANNELS] = { FALSE };
static MATERIAL_COLOUR	msaxModelMaterialChannelColours[MODEL_MATERIAL_NUM_CHANNELS];

void	EngineSetModelMaterialChannel( int nChannel, float fStrength )
{
	if ( ( nChannel >= 1 ) && ( nChannel <= MODEL_MATERIAL_NUM_CHANNELS ) )
	{
		msafModelMaterialChannels[nChannel - 1] = fStrength;
		msabModelMaterialChannelHasColour[nChannel - 1] = FALSE;
	}
}

void	EngineSetModelMaterialChannelColour( int nChannel, float fStrength, float fRed, float fGreen, float fBlue )
{
	if ( ( nChannel >= 1 ) && ( nChannel <= MODEL_MATERIAL_NUM_CHANNELS ) )
	{
		msafModelMaterialChannels[nChannel - 1] = fStrength;
		msabModelMaterialChannelHasColour[nChannel - 1] = TRUE;
		msaxModelMaterialChannelColours[nChannel - 1].fRed = fRed;
		msaxModelMaterialChannelColours[nChannel - 1].fGreen = fGreen;
		msaxModelMaterialChannelColours[nChannel - 1].fBlue = fBlue;
		msaxModelMaterialChannelColours[nChannel - 1].fAlpha = 1.0f;
	}
}

void	EngineClearModelMaterialChannels( void )
{
int		nLoop;

	for ( nLoop = 0; nLoop < MODEL_MATERIAL_NUM_CHANNELS; nLoop++ )
	{
		msafModelMaterialChannels[nLoop] = 0.0f;
		msabModelMaterialChannelHasColour[nLoop] = FALSE;
	}
}

void	ModelMaterialData::SetChannel( int nChannel, float fRed, float fGreen, float fBlue )
{
	if ( ( nChannel >= 1 ) && ( nChannel <= MODEL_MATERIAL_NUM_CHANNELS ) )
	{
		m_nChannel = nChannel;
		m_xChannelEmissive.fRed = fRed;
		m_xChannelEmissive.fGreen = fGreen;
		m_xChannelEmissive.fBlue = fBlue;
		m_xChannelEmissive.fAlpha = 1.0f;
	}
}

/***************************************************************************
 * Function    : ModelGetMaterialChannelLamps
 * Params      : pxPositions, pxNormals - nMax of each, filled in with the middle and the facing of each lamp, in model space,
 *				 after any scale or rotation the model was loaded with. A front face has cross( b - a, c - a ) along its normal
 * Returns     : How many lamps. A lamp is a set of the channel's faces touching at a corner
 * Description : Reads the mesh, so call it once per model and keep the answer, not per frame
 ***************************************************************************/
int		ModelGetMaterialChannelLamps( int nModelHandle, int nChannel, VECT* pxPositions, VECT* pxNormals, int nMax )
{
#define		MAX_LAMP_FACES		64
MODEL_RENDER_DATA*		pxModelData;
ModelMaterialData*		pMaterial;
const ENGINEMESH_COLLISION_TRIS*	pxTris;
DWORD*	pulAttributes = NULL;
int		anFaces[MAX_LAMP_FACES];
int		anGroup[MAX_LAMP_FACES];
int		nNumFaces = 0;
int		nNumLamps = 0;
int		nFace;
int		nOther;
int		nCorner;
int		nOtherCorner;
int		nLoop;
BOOL	bAnyMaterial = FALSE;
BOOL	abHasChannel[256];

	if ( nModelHandle == NOTFOUND ) return( 0 );
	pxModelData = &maxModelRenderData[ nModelHandle ];
	if ( pxModelData->pxBaseMesh == NULL ) return( 0 );

	memset( abHasChannel, 0, sizeof( abHasChannel ) );
	pMaterial = pxModelData->pMaterialData;
	while ( pMaterial )
	{
		if ( ( pMaterial->GetChannel() == nChannel ) &&
			 ( pMaterial->GetAttrib() >= 0 ) &&
			 ( pMaterial->GetAttrib() < 256 ) )
		{
			abHasChannel[ pMaterial->GetAttrib() ] = TRUE;
			bAnyMaterial = TRUE;
		}
		pMaterial = pMaterial->GetNext();
	}
	if ( bAnyMaterial == FALSE ) return( 0 );

	pxTris = pxModelData->pxBaseMesh->GetCollisionTris( pxModelData->xStats.nNumIndices );
	if ( pxTris == NULL ) return( 0 );

	pxModelData->pxBaseMesh->LockAttributeBuffer( kLock_ReadOnly, (BYTE**)&pulAttributes );
	if ( pulAttributes == NULL ) return( 0 );
	for ( nFace = 0; ( nFace < pxTris->nNumTris ) && ( nNumFaces < MAX_LAMP_FACES ); nFace++ )
	{
		if ( ( pulAttributes[nFace] < 256 ) &&
			 ( abHasChannel[ pulAttributes[nFace] ] ) )
		{
			anFaces[nNumFaces] = nFace;
			anGroup[nNumFaces] = nNumFaces;
			nNumFaces++;
		}
	}
	pxModelData->pxBaseMesh->UnlockAttributeBuffer();

	// Faces with a corner in the same place are the same lamp
	for ( nFace = 0; nFace < nNumFaces; nFace++ )
	{
		for ( nOther = 0; nOther < nFace; nOther++ )
		{
		BOOL	bTouching = FALSE;

			for ( nCorner = 0; nCorner < 3; nCorner++ )
			{
				for ( nOtherCorner = 0; nOtherCorner < 3; nOtherCorner++ )
				{
					if ( VectDist( &pxTris->pxVerts[ (anFaces[nFace]*3) + nCorner ], &pxTris->pxVerts[ (anFaces[nOther]*3) + nOtherCorner ] ) < 0.001f )
					{
						bTouching = TRUE;
					}
				}
			}
			if ( ( bTouching ) && ( anGroup[nFace] != anGroup[nOther] ) )
			{
			int		nOldGroup = anGroup[nFace];

				for ( nLoop = 0; nLoop < nNumFaces; nLoop++ )
				{
					if ( anGroup[nLoop] == nOldGroup ) anGroup[nLoop] = anGroup[nOther];
				}
			}
		}
	}

	for ( nLoop = 0; ( nLoop < nNumFaces ) && ( nNumLamps < nMax ); nLoop++ )
	{
		if ( anGroup[nLoop] == nLoop )		// (Each group is named after its first face)
		{
		VECT	xSum = { 0.0f, 0.0f, 0.0f };
		VECT	xNormal = { 0.0f, 0.0f, 0.0f };
		int		nCorners = 0;

			for ( nFace = 0; nFace < nNumFaces; nFace++ )
			{
				if ( anGroup[nFace] == nLoop )
				{
				const VECT*		pxCorners = &pxTris->pxVerts[ anFaces[nFace]*3 ];
				VECT	xEdge1;
				VECT	xEdge2;
				VECT	xCross;

					for ( nCorner = 0; nCorner < 3; nCorner++ )
					{
						xSum.x += pxCorners[nCorner].x;
						xSum.y += pxCorners[nCorner].y;
						xSum.z += pxCorners[nCorner].z;
						nCorners++;
					}
					VectSub( &xEdge1, &pxCorners[1], &pxCorners[0] );
					VectSub( &xEdge2, &pxCorners[2], &pxCorners[0] );
					VectCross( &xCross, &xEdge1, &xEdge2 );
					xNormal.x += xCross.x;
					xNormal.y += xCross.y;
					xNormal.z += xCross.z;
				}
			}
			VectNormalize( &xNormal );
			pxPositions[nNumLamps].x = xSum.x / nCorners;
			pxPositions[nNumLamps].y = xSum.y / nCorners;
			pxPositions[nNumLamps].z = xSum.z / nCorners;
			pxNormals[nNumLamps] = xNormal;
			nNumLamps++;
		}
	}
	return( nNumLamps );
}

/***************************************************************************
 * Function    : ModelGetTriangles
 * Params      : ppxVerts - set to the triangles' corners, three VECTs each, in model space
 * Returns     : How many triangles (0, with *ppxVerts NULL, if there's no mesh or it couldn't be read)
 * Description : The mesh's copy in ordinary memory (EngineMesh::GetCollisionTris). The first call reads the mesh, so call it
 *				 once per model and keep what you work out, not per frame. Added for The Universal's contact shadows.
 ***************************************************************************/
int		ModelGetTriangles( int nModelHandle, const VECT** ppxVerts )
{
MODEL_RENDER_DATA*		pxModelData;
const ENGINEMESH_COLLISION_TRIS*	pxTris;

	*ppxVerts = NULL;
	if ( ( nModelHandle < 0 ) || ( nModelHandle >= MAX_MODELS_LOADED ) ) return( 0 );
	pxModelData = &maxModelRenderData[ nModelHandle ];
	if ( pxModelData->pxBaseMesh == NULL ) return( 0 );

	pxTris = pxModelData->pxBaseMesh->GetCollisionTris( pxModelData->xStats.nNumIndices );
	if ( ( pxTris == NULL ) || ( pxTris->pxVerts == NULL ) ) return( 0 );
	*ppxVerts = pxTris->pxVerts;
	return( pxTris->nNumTris );
}

//----------------------------------------------------------------------------------------------------
// Reflective and glass surfaces (opt-in, EngineSetModelSurfaces; ATMFormat.md chunk 0x21). They need the app's ATMMaterial
// pixel shader to have the surface path. The engine sets, for each surface draw:
//   gSurface:     x = type (1 paint, 2 metal, 3 glass), y = reflection facing, z = reflection at the edge, w = blur as a mip level
//   gSurfaceTint: rgb = tint, a = opacity (glass)
//   gSurfaceEnv:  x = 1 when an environment cube is bound, y = blur 0-1, z = the cube's last mip level, w = 7531 (the gate)
// and binds the cube to the shader's envCubeSampler (whichever register the shader gives it). gSurface goes back to 0 after the
// draw, so the shader takes the ordinary path everywhere else. Elemental's shader has none of these, and its models have no
// surfaces, so nothing changes there.
static BOOL		msbModelSurfacesEnabled = FALSE;
static float	msafModelSurfaceTune[4] = { 1.0f, 400.0f, 1.5f, 1.0f };		// gSurfaceTune (EngineSetModelSurfaceTuning)

#ifdef TUD9
typedef struct
{
	IDirect3DCubeTexture9*	pCube;
	int						nSize;
	int						nLevels;		// mip levels the shader can use (an autogen target reports 1 but has them all)
	BOOL					bTarget;		// made by EngineCreateEnvCubeTarget: drawn into, not locked
	BOOL					bAutoMips;
} ENGINE_ENV_CUBE;

// While a face of a target cube is being drawn: what the device had before
static IDirect3DSurface9*	mspEnvCubeSavedTarget = NULL;
static IDirect3DSurface9*	mspEnvCubeSavedDepth = NULL;
static IDirect3DSurface9*	mspEnvCubeFaceSurface = NULL;
static D3DVIEWPORT9			msxEnvCubeSavedViewport;

static ENGINE_ENV_CUBE	msaxEnvCubes[ENGINE_MAX_ENV_CUBES];
static int				msnModelEnvCube = NOTFOUND;

// Glass changes these render states, so it puts them back afterwards
static const D3DRENDERSTATETYPE	msaxSurfaceGlassStates[] = { D3DRS_ALPHABLENDENABLE, D3DRS_SRCBLEND, D3DRS_DESTBLEND, D3DRS_BLENDOP,
															 D3DRS_ALPHATESTENABLE, D3DRS_ZWRITEENABLE, D3DRS_SEPARATEALPHABLENDENABLE };
#define	NUM_SURFACE_GLASS_STATES	( sizeof( msaxSurfaceGlassStates ) / sizeof( msaxSurfaceGlassStates[0] ) )
static DWORD			msaulSurfaceGlassSaved[NUM_SURFACE_GLASS_STATES];
static BOOL				msbSurfaceGlassActive = FALSE;

// The cube's sampler: its register in the shader, and the states it had before, put back after the draw
static const D3DSAMPLERSTATETYPE	msaxSurfaceSamplerStates[] = { D3DSAMP_ADDRESSU, D3DSAMP_ADDRESSV, D3DSAMP_ADDRESSW,
																   D3DSAMP_MINFILTER, D3DSAMP_MAGFILTER, D3DSAMP_MIPFILTER };
#define	NUM_SURFACE_SAMPLER_STATES	( sizeof( msaxSurfaceSamplerStates ) / sizeof( msaxSurfaceSamplerStates[0] ) )
static DWORD			msaulSurfaceSamplerSaved[NUM_SURFACE_SAMPLER_STATES];
static int				msnSurfaceSamplerBound = NOTFOUND;
static LPGRAPHICSCONSTANTBUFFER	mspSurfaceSamplerTable = NULL;		// the constant table msnSurfaceSamplerIndex was read from
static int				msnSurfaceSamplerIndex = NOTFOUND;
static BOOL				msbSurfaceActive = FALSE;

static int	ModelMaterialsSurfaceSamplerIndex( void )
{
	if ( mspSurfaceSamplerTable != mpNormalMapRenderPSConstantTable )
	{
		mspSurfaceSamplerTable = mpNormalMapRenderPSConstantTable;
		msnSurfaceSamplerIndex = NOTFOUND;
		if ( mpNormalMapRenderPSConstantTable )
		{
		D3DXHANDLE	handle = mpNormalMapRenderPSConstantTable->GetConstantByName( NULL, "envCubeSampler" );

			if ( handle )
			{
				msnSurfaceSamplerIndex = (int)( mpNormalMapRenderPSConstantTable->GetSamplerIndex( handle ) );
			}
		}
	}
	return( msnSurfaceSamplerIndex );
}

// Sets up a surface draw. FALSE if the model shader isn't the one bound (fixed-function passes), and nothing changed
static BOOL	ModelMaterialsBeginSurface( int nType, const float* pafSurface )
{
LPGRAPHICSPIXELSHADER	pCurrentShader = NULL;
BOOL	bUsingModelShader;
float	afSurface[4];
float	afTint[4];
float	afEnv[4];
int		nSampler;
int		nLoop;

	if ( mpNormalMapRenderPixelShader == NULL )
	{
		return( FALSE );
	}
	mpEngineDevice->GetPixelShader( &pCurrentShader );
	bUsingModelShader = ( pCurrentShader == mpNormalMapRenderPixelShader ) ? TRUE : FALSE;
	if ( pCurrentShader != NULL )
	{
		pCurrentShader->Release();
	}
	if ( !bUsingModelShader )
	{
		return( FALSE );
	}

	afEnv[0] = 0.0f;
	afEnv[1] = pafSurface[2];
	afEnv[2] = 0.0f;
	afEnv[3] = 7531.0f;		// the shader's gate: registers are shared, so a stale gSurface alone can't switch a draw onto this path
	nSampler = ModelMaterialsSurfaceSamplerIndex();
	if ( ( nSampler >= 0 ) &&
		 ( msnModelEnvCube >= 0 ) &&
		 ( msaxEnvCubes[msnModelEnvCube].pCube != NULL ) )
	{
		for ( nLoop = 0; nLoop < (int)NUM_SURFACE_SAMPLER_STATES; nLoop++ )
		{
			mpEngineDevice->GetSamplerState( nSampler, msaxSurfaceSamplerStates[nLoop], &msaulSurfaceSamplerSaved[nLoop] );
		}
		mpEngineDevice->SetTexture( nSampler, msaxEnvCubes[msnModelEnvCube].pCube );
		mpEngineDevice->SetSamplerState( nSampler, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP );
		mpEngineDevice->SetSamplerState( nSampler, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP );
		mpEngineDevice->SetSamplerState( nSampler, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP );
		mpEngineDevice->SetSamplerState( nSampler, D3DSAMP_MINFILTER, D3DTEXF_LINEAR );
		mpEngineDevice->SetSamplerState( nSampler, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR );
		mpEngineDevice->SetSamplerState( nSampler, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR );
		msnSurfaceSamplerBound = nSampler;
		afEnv[0] = 1.0f;
		afEnv[2] = (float)( msaxEnvCubes[msnModelEnvCube].nLevels - 1 );
	}

	afSurface[0] = (float)nType;
	afSurface[1] = pafSurface[0];
	afSurface[2] = pafSurface[1];
	afSurface[3] = pafSurface[2] * afEnv[2];
	afTint[0] = pafSurface[3];
	afTint[1] = pafSurface[4];
	afTint[2] = pafSurface[5];
	afTint[3] = pafSurface[6];
	ModelMaterialsShaderSetFloat4( "gSurface", afSurface );
	ModelMaterialsShaderSetFloat4( "gSurfaceTint", afTint );
	ModelMaterialsShaderSetFloat4( "gSurfaceEnv", afEnv );
	ModelMaterialsShaderSetFloat4( "gSurfaceTune", msafModelSurfaceTune );

	if ( nType == ModelMaterialData::SURFACE_GLASS )
	{
		// Premultiplied: the shader's colour already holds its own share, and alpha is how much of what's behind it hides
		for ( nLoop = 0; nLoop < (int)NUM_SURFACE_GLASS_STATES; nLoop++ )
		{
			mpEngineDevice->GetRenderState( msaxSurfaceGlassStates[nLoop], &msaulSurfaceGlassSaved[nLoop] );
		}
		mpEngineDevice->SetRenderState( D3DRS_ALPHABLENDENABLE, TRUE );
		mpEngineDevice->SetRenderState( D3DRS_SRCBLEND, D3DBLEND_ONE );
		mpEngineDevice->SetRenderState( D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA );
		mpEngineDevice->SetRenderState( D3DRS_BLENDOP, D3DBLENDOP_ADD );
		mpEngineDevice->SetRenderState( D3DRS_SEPARATEALPHABLENDENABLE, FALSE );
		mpEngineDevice->SetRenderState( D3DRS_ALPHATESTENABLE, FALSE );
		mpEngineDevice->SetRenderState( D3DRS_ZWRITEENABLE, TRUE );
		msbSurfaceGlassActive = TRUE;
	}
	msbSurfaceActive = TRUE;
	return( TRUE );
}
#endif // TUD9

void	ModelMaterialsEndSurface( void )
{
#ifdef TUD9
static const float	safOff[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
int		nLoop;

	if ( !msbSurfaceActive )
	{
		return;
	}
	ModelMaterialsShaderSetFloat4( "gSurface", safOff );
	ModelMaterialsShaderSetFloat4( "gSurfaceEnv", safOff );
	if ( msnSurfaceSamplerBound >= 0 )
	{
		mpEngineDevice->SetTexture( msnSurfaceSamplerBound, NULL );
		for ( nLoop = 0; nLoop < (int)NUM_SURFACE_SAMPLER_STATES; nLoop++ )
		{
			mpEngineDevice->SetSamplerState( msnSurfaceSamplerBound, msaxSurfaceSamplerStates[nLoop], msaulSurfaceSamplerSaved[nLoop] );
		}
		msnSurfaceSamplerBound = NOTFOUND;
	}
	if ( msbSurfaceGlassActive )
	{
		for ( nLoop = 0; nLoop < (int)NUM_SURFACE_GLASS_STATES; nLoop++ )
		{
			mpEngineDevice->SetRenderState( msaxSurfaceGlassStates[nLoop], msaulSurfaceGlassSaved[nLoop] );
		}
		msbSurfaceGlassActive = FALSE;
	}
	msbSurfaceActive = FALSE;
#endif
}

BOOL	ModelMaterialsSurfacesEnabled( void )
{
	return( msbModelSurfacesEnabled );
}

#ifdef TUD9
static LPGRAPHICSPIXELSHADER			mspStoredPixelShader = NULL;
static LPGRAPHICSVERTEXSHADER			mspStoredVertexShader = NULL;
static IDirect3DVertexDeclaration9*		mspStoredVertexDecl = NULL;
static DWORD							msulStoredFVF = 0;
static BOOL								msbShaderStateStored = FALSE;
#endif

/***************************************************************************
 * Function    : EngineStoreShaderState
 * Description : Keeps the bound shaders, vertex declaration and FVF for EngineRestoreShaderState (one level)
 ***************************************************************************/
void	EngineStoreShaderState( void )
{
#ifdef TUD9
	if ( mpEngineDevice == NULL )
	{
		return;
	}
	if ( msbShaderStateStored )
	{
		// Unmatched store: drop the older one
		SAFE_RELEASE( mspStoredPixelShader );
		SAFE_RELEASE( mspStoredVertexShader );
		SAFE_RELEASE( mspStoredVertexDecl );
	}
	mpEngineDevice->GetPixelShader( &mspStoredPixelShader );
	mpEngineDevice->GetVertexShader( &mspStoredVertexShader );
	mpEngineDevice->GetVertexDeclaration( &mspStoredVertexDecl );
	mpEngineDevice->GetFVF( &msulStoredFVF );
	msbShaderStateStored = TRUE;
#endif
}

/***************************************************************************
 * Function    : EngineRestoreShaderState
 * Description : Puts back what EngineStoreShaderState kept. Nothing if it wasn't called
 ***************************************************************************/
void	EngineRestoreShaderState( void )
{
#ifdef TUD9
	if ( ( mpEngineDevice == NULL ) || ( !msbShaderStateStored ) )
	{
		return;
	}
	mpEngineDevice->SetPixelShader( mspStoredPixelShader );
	mpEngineDevice->SetVertexShader( mspStoredVertexShader );
	// Setting a declaration replaces the FVF and the other way round: whichever was in use goes back last
	if ( msulStoredFVF != 0 )
	{
		mpEngineDevice->SetFVF( msulStoredFVF );
	}
	else if ( mspStoredVertexDecl != NULL )
	{
		mpEngineDevice->SetVertexDeclaration( mspStoredVertexDecl );
	}
	SAFE_RELEASE( mspStoredPixelShader );
	SAFE_RELEASE( mspStoredVertexShader );
	SAFE_RELEASE( mspStoredVertexDecl );
	msbShaderStateStored = FALSE;
#endif
}

void	EngineSetModelSurfaces( BOOL bEnable )
{
	msbModelSurfacesEnabled = bEnable;
}

void	EngineSetModelSurfaceTuning( float fReflect, float fSunSharpness, float fSunStrength, float fGlassOpacity )
{
	msafModelSurfaceTune[0] = fReflect;
	msafModelSurfaceTune[1] = fSunSharpness;
	msafModelSurfaceTune[2] = fSunStrength;
	msafModelSurfaceTune[3] = fGlassOpacity;
}

void	ModelMaterialData::SetSurface( int nType, float fFacing, float fEdge, float fBlur, float fTintRed, float fTintGreen, float fTintBlue, float fOpacity )
{
	if ( ( nType < SURFACE_NONE ) || ( nType >= NUM_SURFACE_TYPES ) )
	{
		nType = SURFACE_NONE;
	}
	m_nSurfaceType = nType;
	m_afSurface[0] = fFacing;
	m_afSurface[1] = fEdge;
	m_afSurface[2] = fBlur;
	m_afSurface[3] = fTintRed;
	m_afSurface[4] = fTintGreen;
	m_afSurface[5] = fTintBlue;
	m_afSurface[6] = fOpacity;
}

bool	ModelMaterialData::IsActiveGlass( void )
{
	return( ( m_nSurfaceType == SURFACE_GLASS ) && ( msbModelSurfacesEnabled ) );
}

void	ModelSetMaterialSurface( int nModelHandle, int nMaterialNum, int nType, float fFacing, float fEdge, float fBlur, float fTintRed, float fTintGreen, float fTintBlue, float fOpacity )
{
ModelMaterialData*	pMaterial = FindMaterialFromHandle( nModelHandle, nMaterialNum );

	if ( pMaterial )
	{
		pMaterial->SetSurface( nType, fFacing, fEdge, fBlur, fTintRed, fTintGreen, fTintBlue, fOpacity );
	}
}

int		EngineCreateEnvCube( int nSize )
{
#ifdef TUD9
IDirect3DCubeTexture9*	pCube = NULL;
int		nLoop;
int		nLevels = 1;
HRESULT	hr;

	if ( ( mpEngineDevice == NULL ) || ( nSize < 4 ) || ( nSize > 512 ) || ( ( nSize & ( nSize - 1 ) ) != 0 ) )
	{
		return( NOTFOUND );
	}
	for ( nLoop = 0; nLoop < ENGINE_MAX_ENV_CUBES; nLoop++ )
	{
		if ( msaxEnvCubes[nLoop].pCube == NULL ) break;
	}
	if ( nLoop == ENGINE_MAX_ENV_CUBES )
	{
		return( NOTFOUND );
	}
	while ( ( nSize >> nLevels ) > 0 )
	{
		nLevels++;
	}
	// Never D3DPOOL_MANAGED: the device is D3D9Ex (BuildAndRun.md 4.4 in The Universal)
	hr = mpEngineDevice->CreateCubeTexture( nSize, nLevels, D3DUSAGE_DYNAMIC, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &pCube, NULL );
	if ( FAILED( hr ) || ( pCube == NULL ) )
	{
		return( NOTFOUND );
	}
	msaxEnvCubes[nLoop].pCube = pCube;
	msaxEnvCubes[nLoop].nSize = nSize;
	msaxEnvCubes[nLoop].nLevels = (int)pCube->GetLevelCount();
	msaxEnvCubes[nLoop].bTarget = FALSE;
	msaxEnvCubes[nLoop].bAutoMips = FALSE;
	return( nLoop );
#else
	return( NOTFOUND );
#endif
}

int		EngineCreateEnvCubeTarget( int nSize )
{
#ifdef TUD9
IDirect3DCubeTexture9*	pCube = NULL;
int		nLoop;
int		nLevels = 1;
HRESULT	hr;
BOOL	bAutoMips = TRUE;

	if ( ( mpEngineDevice == NULL ) || ( nSize < 4 ) || ( nSize > 1024 ) || ( ( nSize & ( nSize - 1 ) ) != 0 ) )
	{
		return( NOTFOUND );
	}
	for ( nLoop = 0; nLoop < ENGINE_MAX_ENV_CUBES; nLoop++ )
	{
		if ( msaxEnvCubes[nLoop].pCube == NULL ) break;
	}
	if ( nLoop == ENGINE_MAX_ENV_CUBES )
	{
		return( NOTFOUND );
	}
	while ( ( nSize >> nLevels ) > 0 )
	{
		nLevels++;
	}
	hr = mpEngineDevice->CreateCubeTexture( nSize, 0, D3DUSAGE_RENDERTARGET | D3DUSAGE_AUTOGENMIPMAP, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &pCube, NULL );
	if ( ( hr == D3DOK_NOAUTOGEN ) || FAILED( hr ) || ( pCube == NULL ) )
	{
		// No automatic mips on this device: one level, so blur has nothing to pick from
		if ( pCube != NULL )
		{
			pCube->Release();
			pCube = NULL;
		}
		bAutoMips = FALSE;
		nLevels = 1;
		hr = mpEngineDevice->CreateCubeTexture( nSize, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &pCube, NULL );
		if ( FAILED( hr ) || ( pCube == NULL ) )
		{
			return( NOTFOUND );
		}
	}
	if ( bAutoMips )
	{
		pCube->SetAutoGenFilterType( D3DTEXF_LINEAR );
	}
	msaxEnvCubes[nLoop].pCube = pCube;
	msaxEnvCubes[nLoop].nSize = nSize;
	msaxEnvCubes[nLoop].nLevels = nLevels;
	msaxEnvCubes[nLoop].bTarget = TRUE;
	msaxEnvCubes[nLoop].bAutoMips = bAutoMips;
	return( nLoop );
#else
	return( NOTFOUND );
#endif
}

BOOL	EngineEnvCubeBeginFace( int nHandle, int nFace )
{
#ifdef TUD9
D3DVIEWPORT9	xViewport;

	if ( ( nHandle < 0 ) || ( nHandle >= ENGINE_MAX_ENV_CUBES ) || ( nFace < 0 ) || ( nFace > 5 ) ||
		 ( msaxEnvCubes[nHandle].pCube == NULL ) || ( msaxEnvCubes[nHandle].bTarget == FALSE ) ||
		 ( mspEnvCubeFaceSurface != NULL ) )
	{
		return( FALSE );
	}
	if ( FAILED( msaxEnvCubes[nHandle].pCube->GetCubeMapSurface( (D3DCUBEMAP_FACES)nFace, 0, &mspEnvCubeFaceSurface ) ) )
	{
		mspEnvCubeFaceSurface = NULL;
		return( FALSE );
	}
	mpEngineDevice->GetViewport( &msxEnvCubeSavedViewport );
	mpEngineDevice->GetRenderTarget( 0, &mspEnvCubeSavedTarget );
	mpEngineDevice->GetDepthStencilSurface( &mspEnvCubeSavedDepth );
	mpEngineDevice->SetRenderTarget( 0, mspEnvCubeFaceSurface );
	mpEngineDevice->SetDepthStencilSurface( NULL );
	xViewport.X = 0;
	xViewport.Y = 0;
	xViewport.Width = msaxEnvCubes[nHandle].nSize;
	xViewport.Height = msaxEnvCubes[nHandle].nSize;
	xViewport.MinZ = 0.0f;
	xViewport.MaxZ = 1.0f;
	mpEngineDevice->SetViewport( &xViewport );
	return( TRUE );
#else
	return( FALSE );
#endif
}

void	EngineEnvCubeEndFace( int nHandle )
{
#ifdef TUD9
	if ( mspEnvCubeFaceSurface == NULL )
	{
		return;
	}
	mpEngineDevice->SetRenderTarget( 0, mspEnvCubeSavedTarget );
	mpEngineDevice->SetDepthStencilSurface( mspEnvCubeSavedDepth );
	mpEngineDevice->SetViewport( &msxEnvCubeSavedViewport );
	if ( mspEnvCubeSavedTarget != NULL )
	{
		mspEnvCubeSavedTarget->Release();
		mspEnvCubeSavedTarget = NULL;
	}
	if ( mspEnvCubeSavedDepth != NULL )
	{
		mspEnvCubeSavedDepth->Release();
		mspEnvCubeSavedDepth = NULL;
	}
	mspEnvCubeFaceSurface->Release();
	mspEnvCubeFaceSurface = NULL;
	if ( ( nHandle >= 0 ) && ( nHandle < ENGINE_MAX_ENV_CUBES ) &&
		 ( msaxEnvCubes[nHandle].pCube != NULL ) && ( msaxEnvCubes[nHandle].bAutoMips ) )
	{
		msaxEnvCubes[nHandle].pCube->GenerateMipSubLevels();
	}
#endif
}

#ifdef TUD9
// The depth buffer EngineEnvCubeBeginSceneFace draws with: one, the size of the last cube it was asked for
static IDirect3DSurface9*	mspEnvCubeSceneDepth = NULL;
static int					msnEnvCubeSceneDepthSize = 0;
#endif

BOOL	EngineEnvCubeBeginSceneFace( int nHandle, int nFace, uint32 ulClearCol )
{
#ifdef TUD9
int		nSize;

	if ( ( nHandle < 0 ) || ( nHandle >= ENGINE_MAX_ENV_CUBES ) || ( msaxEnvCubes[nHandle].pCube == NULL ) )
	{
		return( FALSE );
	}
	nSize = msaxEnvCubes[nHandle].nSize;
	if ( ( mspEnvCubeSceneDepth != NULL ) && ( msnEnvCubeSceneDepthSize != nSize ) )
	{
		mspEnvCubeSceneDepth->Release();
		mspEnvCubeSceneDepth = NULL;
	}
	if ( mspEnvCubeSceneDepth == NULL )
	{
		if ( FAILED( mpEngineDevice->CreateDepthStencilSurface( nSize, nSize, D3DFMT_D24S8, D3DMULTISAMPLE_NONE, 0, TRUE, &mspEnvCubeSceneDepth, NULL ) ) )
		{
			mspEnvCubeSceneDepth = NULL;
			if ( FAILED( mpEngineDevice->CreateDepthStencilSurface( nSize, nSize, D3DFMT_D16, D3DMULTISAMPLE_NONE, 0, TRUE, &mspEnvCubeSceneDepth, NULL ) ) )
			{
				mspEnvCubeSceneDepth = NULL;
				return( FALSE );
			}
		}
		msnEnvCubeSceneDepthSize = nSize;
	}
	if ( EngineEnvCubeBeginFace( nHandle, nFace ) == FALSE )
	{
		return( FALSE );
	}
	mpEngineDevice->SetDepthStencilSurface( mspEnvCubeSceneDepth );
	// (No stencil clear: the D16 fallback has none, and clearing one it lacks fails the whole Clear)
	mpEngineDevice->Clear( 0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, ulClearCol, 1.0f, 0 );
	return( TRUE );
#else
	return( FALSE );
#endif
}

void	EngineEnvCubeFreeSceneDepth( void )
{
#ifdef TUD9
	if ( mspEnvCubeSceneDepth != NULL )
	{
		mspEnvCubeSceneDepth->Release();
		mspEnvCubeSceneDepth = NULL;
	}
	msnEnvCubeSceneDepthSize = 0;
#endif
}

BOOL	EngineUpdateEnvCube( int nHandle, const uint32* pulFaces )
{
#ifdef TUD9
ENGINE_ENV_CUBE*	pxCube;
uint32*		pulLevel;
uint32*		pulNext;
int		nFace;
int		nLevel;
int		nSize;
int		nX;
int		nY;
int		nChannel;

	if ( ( nHandle < 0 ) || ( nHandle >= ENGINE_MAX_ENV_CUBES ) || ( pulFaces == NULL ) )
	{
		return( FALSE );
	}
	pxCube = &msaxEnvCubes[nHandle];
	if ( ( pxCube->pCube == NULL ) || ( pxCube->bTarget ) )
	{
		return( FALSE );
	}
	pulLevel = (uint32*)( SystemMalloc( pxCube->nSize * pxCube->nSize * sizeof( uint32 ) ) );
	pulNext = (uint32*)( SystemMalloc( pxCube->nSize * pxCube->nSize * sizeof( uint32 ) ) );
	if ( ( pulLevel == NULL ) || ( pulNext == NULL ) )
	{
		if ( pulLevel ) SystemFree( pulLevel );
		if ( pulNext ) SystemFree( pulNext );
		return( FALSE );
	}

	for ( nFace = 0; nFace < 6; nFace++ )
	{
		nSize = pxCube->nSize;
		memcpy( pulLevel, pulFaces + ( nFace * nSize * nSize ), nSize * nSize * sizeof( uint32 ) );
		for ( nLevel = 0; nLevel < pxCube->nLevels; nLevel++ )
		{
		D3DLOCKED_RECT	xLocked;

			// No D3DLOCK_DISCARD: on a dynamic cube it discards the whole texture, so every face and level written before this one
			// is lost (seen: only one cube face kept its colours). Updates are rare, so the stall doesn't matter
			if ( SUCCEEDED( pxCube->pCube->LockRect( (D3DCUBEMAP_FACES)nFace, nLevel, &xLocked, NULL, 0 ) ) )
			{
				for ( nY = 0; nY < nSize; nY++ )
				{
					memcpy( (byte*)( xLocked.pBits ) + ( nY * xLocked.Pitch ), pulLevel + ( nY * nSize ), nSize * sizeof( uint32 ) );
				}
				pxCube->pCube->UnlockRect( (D3DCUBEMAP_FACES)nFace, nLevel );
			}
			// The next level: a box filter of this one (each face on its own; the seams don't show at these sizes)
			if ( nSize > 1 )
			{
			int		nHalf = nSize / 2;

				for ( nY = 0; nY < nHalf; nY++ )
				{
					for ( nX = 0; nX < nHalf; nX++ )
					{
					uint32	aul[4];
					uint32	ulOut = 0;

						aul[0] = pulLevel[( ( nY * 2 ) * nSize ) + ( nX * 2 )];
						aul[1] = pulLevel[( ( nY * 2 ) * nSize ) + ( nX * 2 ) + 1];
						aul[2] = pulLevel[( ( ( nY * 2 ) + 1 ) * nSize ) + ( nX * 2 )];
						aul[3] = pulLevel[( ( ( nY * 2 ) + 1 ) * nSize ) + ( nX * 2 ) + 1];
						for ( nChannel = 0; nChannel < 32; nChannel += 8 )
						{
						uint32	ulSum = ( ( aul[0] >> nChannel ) & 0xFF ) + ( ( aul[1] >> nChannel ) & 0xFF ) +
										( ( aul[2] >> nChannel ) & 0xFF ) + ( ( aul[3] >> nChannel ) & 0xFF );

							ulOut |= ( ( ( ulSum + 2 ) / 4 ) & 0xFF ) << nChannel;
						}
						pulNext[( nY * nHalf ) + nX] = ulOut;
					}
				}
				memcpy( pulLevel, pulNext, nHalf * nHalf * sizeof( uint32 ) );
				nSize = nHalf;
			}
		}
	}
	SystemFree( pulLevel );
	SystemFree( pulNext );
	return( TRUE );
#else
	return( FALSE );
#endif
}

void	EngineReleaseEnvCube( int* pnHandle )
{
#ifdef TUD9
	if ( ( pnHandle != NULL ) &&
		 ( *pnHandle >= 0 ) &&
		 ( *pnHandle < ENGINE_MAX_ENV_CUBES ) )
	{
		if ( msnModelEnvCube == *pnHandle )
		{
			msnModelEnvCube = NOTFOUND;
		}
		if ( msaxEnvCubes[*pnHandle].pCube != NULL )
		{
			msaxEnvCubes[*pnHandle].pCube->Release();
			msaxEnvCubes[*pnHandle].pCube = NULL;
		}
		*pnHandle = NOTFOUND;
	}
#else
	if ( pnHandle ) *pnHandle = NOTFOUND;
#endif
}

void	EngineSetModelEnvCube( int nHandle )
{
#ifdef TUD9
	if ( ( nHandle < 0 ) || ( nHandle >= ENGINE_MAX_ENV_CUBES ) || ( msaxEnvCubes[nHandle].pCube == NULL ) )
	{
		nHandle = NOTFOUND;
	}
	msnModelEnvCube = nHandle;
#endif
}

void	ModelMaterialsEndRelief( void )
{
#ifdef TUD9
static const float	safOff[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

	ModelMaterialsShaderSetFloat4( "gLandRelief", safOff );
	EngineSetTexture( 6, NOTFOUND );
#endif
}

int		ModelMaterialData::Apply( void )
{
int	ret = NO_CHANGES;

	if ( ( m_aTexChannels[DIFFUSEMAP].mhTexture != NOTFOUND ) ||
		 ( m_aTexChannels[DIFFUSEMAP].m_bAllowOverrideTexture == FALSE ) )
	{
		EngineSetTexture( 0, m_aTexChannels[DIFFUSEMAP].mhTexture );
	}

#ifdef TUD9

	// If this is the shadowmap first pass, we only care about the main diffuse texture
	if ( ModelRenderingIsShadowPass() == TRUE )
	{
		// Glass casts no shadow (only while surfaces are on: otherwise it's an ordinary material)
		if ( IsActiveGlass() )
		{
			return( ret | SKIP_DRAW );
		}
		// Opt-in: a double-sided material casts from both sides (leaf cards and fronds facing away from the light).
		// The caller turns culling back on when it sees DOUBLESIDED_ACTIVATED
		if ( ( m_bDoubleSided ) && ( ModelRenderingIsShadowPassDoubleSided() == TRUE ) )
		{
			EngineEnableCulling( 0 );
			ret |= DOUBLESIDED_ACTIVATED;
		}
		return ret;
	}

	// Relief, only when this draw is using the shader that has it (the reflection pass's statics are fixed function)
	if ( ( m_hReliefTexture != NOTFOUND ) &&
		 ( msbModelReliefEnabled ) &&
		 ( m_fReliefDepth > 0.0f ) &&
		 ( m_nReliefTextureWidth > 0 ) &&
		 ( m_nReliefTextureHeight > 0 ) &&
		 ( mpNormalMapRenderPixelShader != NULL ) )
	{
	LPGRAPHICSPIXELSHADER	pCurrentShader = NULL;

		mpEngineDevice->GetPixelShader( &pCurrentShader );
		if ( pCurrentShader == mpNormalMapRenderPixelShader )
		{
		float	afRelief[4];
		float	afReliefEdge[4];

			afRelief[0] = m_fReliefDepth * msfModelReliefDepthScale;
			afRelief[1] = msfModelReliefMaxSteps;
			afRelief[2] = msfModelReliefNormalStrength;
			afRelief[3] = 2.0f;
			afReliefEdge[0] = msfModelReliefFadeStart;
			afReliefEdge[1] = msfModelReliefFadeEnd;
			afReliefEdge[2] = 1.0f / (float)m_nReliefTextureWidth;
			afReliefEdge[3] = 1.0f / (float)m_nReliefTextureHeight;
			EngineSetTexture( 6, m_hReliefTexture );
			mpEngineDevice->SetSamplerState( 6, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP );
			mpEngineDevice->SetSamplerState( 6, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP );
			mpEngineDevice->SetSamplerState( 6, D3DSAMP_MINFILTER, D3DTEXF_LINEAR );
			mpEngineDevice->SetSamplerState( 6, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR );
			mpEngineDevice->SetSamplerState( 6, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR );
			ModelMaterialsShaderSetFloat4( "gLandRelief", afRelief );
			ModelMaterialsShaderSetFloat4( "gLandReliefEdge", afReliefEdge );
			ret |= RELIEF_ACTIVATED;
		}
		if ( pCurrentShader != NULL )
		{
			pCurrentShader->Release();
		}
	}

	// Probably not needed?
//	EngineSetShadowMultitexture( TRUE );

	//  Set normal map texture if present and activate shader system
	if ( m_aTexChannels[NORMALMAP].mhTexture != NOTFOUND )
	{
		EngineSetTexture( 2, m_aTexChannels[NORMALMAP].mhTexture );
		if ( m_aTexChannels[SPECULARMAP].mhTexture != NOTFOUND )
		{
			mpEngineDevice->SetTextureStageState( 2, D3DTSS_COLOROP,   D3DTOP_SELECTARG1 );
			mpEngineDevice->SetTextureStageState( 2, D3DTSS_COLORARG1, D3DTA_TEXTURE );
			mpEngineDevice->SetTextureStageState( 2, D3DTSS_ALPHAOP,   D3DTOP_SELECTARG1 );
			mpEngineDevice->SetTextureStageState( 2, D3DTSS_ALPHAARG1, D3DTA_TEXTURE );

			EngineSetTexture( 3, m_aTexChannels[SPECULARMAP].mhTexture );
			ModelMaterialsActivateNormalShader(TRUE, TRUE, TRUE);
		}
		else
		{
			ModelMaterialsActivateNormalShader(TRUE, TRUE, FALSE);
		}
		ret |= NORMALMAP_ACTIVATED;
		EngineEnableSpecular(TRUE);
		ret |= SPECULAR_ACTIVATED;		
	}
	else if ( m_aTexChannels[SPECULARMAP].mhTexture != NOTFOUND )
	{
		mpEngineDevice->SetTextureStageState( 2, D3DTSS_COLOROP,   D3DTOP_SELECTARG1 );
		mpEngineDevice->SetTextureStageState( 2, D3DTSS_COLORARG1, D3DTA_TEXTURE );
		mpEngineDevice->SetTextureStageState( 2, D3DTSS_ALPHAOP,   D3DTOP_SELECTARG1 );
		mpEngineDevice->SetTextureStageState( 2, D3DTSS_ALPHAARG1, D3DTA_TEXTURE );

		EngineSetTexture( 3, m_aTexChannels[SPECULARMAP].mhTexture );
		ModelMaterialsActivateNormalShader( TRUE, FALSE, TRUE );
		EngineEnableSpecular(TRUE);
//		ret |= NORMALMAP_ACTIVATED;
		ret |= SPECULAR_ACTIVATED;		
	}
	else
	{
//		EngineSceneShadowsStartRender( TRUE, FALSE, FALSE );
	}
#endif // tud9

	if ( m_bDoubleSided )
	{
		EngineEnableCulling( 0 );
		ret |= DOUBLESIDED_ACTIVATED;		
	}
	else
	{
		EngineEnableCulling( 1 );
	}
	
	float	fChannelStrength = ( m_nChannel > 0 ) ? msafModelMaterialChannels[m_nChannel - 1] : 0.0f;
	float	fNightStrength = 1.0f;

	if ( ( m_bMaterialPropertiesActive ) &&
		 ( m_bMaterialPropertiesNightOnly ) )
	{
#ifdef TUD9
	ENGINEMATRIX	xWorld;
	VECT			xOrigin;

		// The model's origin (the world matrix is already set for this draw), so each lamp can switch at its own moment
		EngineGetWorldMatrix( &xWorld );
		xOrigin.x = xWorld._41;
		xOrigin.y = xWorld._42;
		xOrigin.z = xWorld._43;
		fNightStrength = EngineGetGameInterface()->GetNightLightStrength( &xOrigin );
#else
		fNightStrength = EngineGetGameInterface()->IsDaytime() ? 0.0f : 1.0f;
#endif
	}

	if ( ( fChannelStrength > 0.0f ) ||
		 ( ( m_bMaterialPropertiesActive ) &&
		   ( ( m_bMaterialPropertiesNightOnly == false ) || ( fNightStrength > 0.0f ) ) ) )
	{
		if ( m_BlendType != NONE )
		{
	#ifdef USING_OPENGL
			// TODO 
	#endif

	#ifdef TUD9
			switch( m_BlendType )
			{
			case ALPHABLEND_NOCUTOFF:
				EngineEnableBlend( TRUE );
				mpEngineDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
				mpEngineDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
				mpEngineDevice->SetRenderState( D3DRS_ALPHAREF, 1 );
				break;
			case ALPHABLEND:
				EngineEnableBlend( TRUE );
				mpEngineDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
				mpEngineDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
				mpEngineDevice->SetRenderState( D3DRS_ALPHAREF, 0x80 );
	//			EngineEnableZWrite( FALSE );
				break;
			case ADDITIVE_ALPHA:
				EngineEnableBlend( TRUE );
				mpEngineDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
				mpEngineDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
	//			EngineEnableZWrite( FALSE );
				break;
			case SUBTRACTIVE_ALPHA:
				EngineEnableBlend( TRUE );
				mpEngineDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ZERO);
				mpEngineDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
				break;
			case COLOURBLEND:
				EngineEnableBlend( TRUE );
				mpEngineDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCCOLOR);
				mpEngineDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCCOLOR);
				break;
			case ADDITIVE_COLOUR:
				EngineEnableBlend( TRUE );
				mpEngineDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCCOLOR);
				mpEngineDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
	//			EngineEnableZTest( FALSE );
				break;
			case SUBTRACTIVE_COLOUR:
				EngineEnableBlend( TRUE );
				mpEngineDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ZERO);
				mpEngineDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCCOLOR);
				break;
			}
	#endif
			ret |= BLEND_RENDER_STATES_CHANGED;
		}
		else
		{
			if ( EngineGetMaterialBlendOverride() == FALSE )
			{
				EngineEnableBlend( FALSE );
			}
		}
#ifdef USING_OPENGL
		// TODO 
#endif

#ifdef TUD9
	ENGINEMATERIAL xDXMaterial;
		// Set the RGBA for diffuse reflection.
		xDXMaterial.Diffuse.r = m_aColours[DIFFUSE].fRed;
		xDXMaterial.Diffuse.g = m_aColours[DIFFUSE].fGreen;
		xDXMaterial.Diffuse.b = m_aColours[DIFFUSE].fBlue;
		xDXMaterial.Diffuse.a = m_aColours[DIFFUSE].fAlpha;
		
		// Set the RGBA for ambient reflection.
		xDXMaterial.Ambient.r = m_aColours[AMBIENT].fRed;
		xDXMaterial.Ambient.g = m_aColours[AMBIENT].fGreen;
		xDXMaterial.Ambient.b = m_aColours[AMBIENT].fBlue;
		xDXMaterial.Ambient.a = m_aColours[AMBIENT].fAlpha;
		
		// Set the color and sharpness of specular highlights.
		xDXMaterial.Specular.r = m_aColours[SPECULAR].fRed;
		xDXMaterial.Specular.g = m_aColours[SPECULAR].fGreen;
		xDXMaterial.Specular.b = m_aColours[SPECULAR].fBlue;
		xDXMaterial.Specular.a = m_aColours[SPECULAR].fAlpha;
		if ( ( xDXMaterial.Specular.r == 0.0f ) &&
			 ( xDXMaterial.Specular.g == 0.0f ) &&
			 ( xDXMaterial.Specular.b == 0.0f ) )
		{
			xDXMaterial.Power = 0.0f;
		}
		else
		{
			xDXMaterial.Power = m_specularPower;
		}
		
		// Set the RGBA for emissive color.
		xDXMaterial.Emissive.r = m_aColours[EMISSIVE].fRed;
		xDXMaterial.Emissive.g = m_aColours[EMISSIVE].fGreen;
		xDXMaterial.Emissive.b = m_aColours[EMISSIVE].fBlue;
		xDXMaterial.Emissive.a = m_aColours[EMISSIVE].fAlpha;

		if ( fChannelStrength > 0.0f )
		{
			const MATERIAL_COLOUR*	pxLit = msabModelMaterialChannelHasColour[m_nChannel - 1] ? &msaxModelMaterialChannelColours[m_nChannel - 1] : &m_xChannelEmissive;

			xDXMaterial.Emissive.r = pxLit->fRed * fChannelStrength;
			xDXMaterial.Emissive.g = pxLit->fGreen * fChannelStrength;
			xDXMaterial.Emissive.b = pxLit->fBlue * fChannelStrength;
			xDXMaterial.Emissive.a = 1.0f;
		}
		else if ( fNightStrength < 1.0f )
		{
		float	fOff = 1.0f - fNightStrength;

			// A night-only material part way on (warming up, flickering): its glow scaled down, and its diffuse and ambient
			// part way back to the plain white faces it draws as when off
			xDXMaterial.Emissive.r *= fNightStrength;
			xDXMaterial.Emissive.g *= fNightStrength;
			xDXMaterial.Emissive.b *= fNightStrength;
			xDXMaterial.Diffuse.r += ( 1.0f - xDXMaterial.Diffuse.r ) * fOff;
			xDXMaterial.Diffuse.g += ( 1.0f - xDXMaterial.Diffuse.g ) * fOff;
			xDXMaterial.Diffuse.b += ( 1.0f - xDXMaterial.Diffuse.b ) * fOff;
			xDXMaterial.Ambient.r += ( 1.0f - xDXMaterial.Ambient.r ) * fOff;
			xDXMaterial.Ambient.g += ( 1.0f - xDXMaterial.Ambient.g ) * fOff;
			xDXMaterial.Ambient.b += ( 1.0f - xDXMaterial.Ambient.b ) * fOff;
		}

		EngineSetMaterial(&xDXMaterial);
		ret |= MATERIAL_CHANGED;

		if ( ( xDXMaterial.Specular.r > 0.0f ) ||
			 ( xDXMaterial.Specular.g > 0.0f ) ||
			 ( xDXMaterial.Specular.b > 0.0f ) )
		{
			EngineEnableSpecular(TRUE);
			ret |= SPECULAR_ACTIVATED;		
		}

		mpEngineDevice->SetRenderState(	D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_MATERIAL );
		mpEngineDevice->SetRenderState(	D3DRS_SPECULARMATERIALSOURCE, D3DMCS_MATERIAL );
#endif

	}

#ifdef TUD9
	// Reflective and glass surfaces (chunk 0x21), only while the app has them on and this draw is using the model shader
	if ( ( m_nSurfaceType != SURFACE_NONE ) &&
		 ( msbModelSurfacesEnabled ) )
	{
		if ( ModelMaterialsBeginSurface( m_nSurfaceType, m_afSurface ) == TRUE )
		{
			ret |= SURFACE_ACTIVATED;
		}
	}
#endif
	return( ret );
}

byte*	ModelMaterialData::GetSourceData( int texnum, int* pnSize )
{
	*pnSize = m_aTexChannels[texnum].m_nSizeOfSourceData;
	return( m_aTexChannels[texnum].m_pSourceData );
}

void	ModelMaterialData::SetSourceData(int texnum, byte* pbData, int nDataSize )
{
	m_aTexChannels[texnum].m_pSourceData = (byte*)( SystemMalloc( nDataSize ) );
	m_aTexChannels[texnum].m_nSizeOfSourceData = nDataSize;
	memcpy( m_aTexChannels[texnum].m_pSourceData, pbData, nDataSize );
}


void	ModelMaterialData::SetFilename( int texnum, const char* szFilename )
{
	SAFE_FREE( m_aTexChannels[texnum].mszFilename );
	m_aTexChannels[texnum].mszFilename = (char*)( SystemMalloc( strlen(szFilename) + 1 ) );
	strcpy( m_aTexChannels[texnum].mszFilename, szFilename );
}

void	ModelMaterialData::LoadTextureFilename( int texnum, const char* szFilename )
{
	// if not a clone
	if ( m_nCloneTextureMaterial == NOTFOUND )
	{
		if ( m_aTexChannels[texnum].mhTexture != NOTFOUND )
		{
			EngineReleaseTexture( &m_aTexChannels[texnum].mhTexture );
		}
	}
	else		// If was a clone, clear the clone status
	{
		m_nCloneTextureMaterial = NOTFOUND;
	}

	if ( szFilename )
	{
		m_aTexChannels[texnum].mhTexture = EngineLoadTexture( szFilename, 0 );
		m_aTexChannels[texnum].mszFilename = (char*)( SystemMalloc( strlen(szFilename) + 1 ) );
		strcpy( m_aTexChannels[texnum].mszFilename, szFilename );
	}
}

void	ModelMaterialData::RemoveTexture( int texnum )
{
	if ( m_nCloneTextureMaterial == NOTFOUND )
	{		
		if ( m_aTexChannels[texnum].mhTexture != NOTFOUND )
		{
			EngineReleaseTexture( &m_aTexChannels[texnum].mhTexture );
		}
	}
	else		// If was a clone, clear the clone status
	{
		m_nCloneTextureMaterial = NOTFOUND;
	}
	SystemFree( m_aTexChannels[texnum].mszFilename );
	m_aTexChannels[texnum].mszFilename = NULL;
	SetIsEmbeddedTexture( texnum, FALSE );
}

void	ModelMaterialData::LoadTextureFromMem( int texnum, byte* pbMem, int nMemSize, const char* szOriginalFilename )
{
	// if not a clone
	if ( m_nCloneTextureMaterial == NOTFOUND )
	{
		if ( m_aTexChannels[texnum].mhTexture != NOTFOUND )
		{
			EngineReleaseTexture( &m_aTexChannels[texnum].mhTexture );
		}
	}
	else		// If was a clone, clear the clone status
	{
		m_nCloneTextureMaterial = NOTFOUND;
	}

	m_aTexChannels[texnum].mhTexture = EngineLoadTextureFromFileInMem( pbMem, 0, NULL, nMemSize, szOriginalFilename );
	if ( szOriginalFilename )
	{
		m_aTexChannels[texnum].mszFilename = (char*)( SystemMalloc( strlen(szOriginalFilename) + 1 ) );
		strcpy( m_aTexChannels[texnum].mszFilename, szOriginalFilename );
	}
}

void	ModelMaterialData::SetMaterialName( const char* szMaterialName )
{
	SAFE_FREE( m_szMaterialName );

	if ( szMaterialName )
	{
		m_szMaterialName = (char*)( SystemMalloc( strlen(szMaterialName) + 1 ) );
		strcpy( m_szMaterialName, szMaterialName );
	}
}

void	ModelMaterialData::CloneTextureFromMaterial( int texnum, ModelMaterialData* pSource )
{
	// If not already a clone
	if ( m_nCloneTextureMaterial == NOTFOUND )
	{
		if ( m_aTexChannels[texnum].mhTexture != NOTFOUND )
		{
			EngineReleaseTexture( &m_aTexChannels[texnum].mhTexture );
		}
	}

	if ( pSource )
	{
		m_aTexChannels[texnum].mhTexture = pSource->m_aTexChannels[texnum].mhTexture;
		m_nCloneTextureMaterial = pSource->m_nAttrib;
	}
	else
	{
		m_aTexChannels[texnum].mhTexture = NOTFOUND;
		m_nCloneTextureMaterial = NOTFOUND;
	}

}


MATERIAL_COLOUR		ModelMaterialData::GetColour( eCOLOUR_CHANNELS channel )
{
	return( m_aColours[ channel ] );
}

void	ModelMaterialData::SetColour( eCOLOUR_CHANNELS channel, const MATERIAL_COLOUR* pCol )
{
	m_aColours[ channel ] = *pCol;
}


ModelMaterialData*		FindMaterial( MODEL_RENDER_DATA* pxModelData, int nAttrib )
{
ModelMaterialData*		pMaterial = pxModelData->pMaterialData;

	if ( pMaterial )
	{
		if ( ( pMaterial->GetNext() == NULL ) &&
			 ( pMaterial->HasActiveMaterialProperties() == FALSE ) &&
			 ( pMaterial->HasRelief() == false ) )
		{
			return( NULL );
		}

		while ( pMaterial )
		{
			if ( pMaterial->GetAttrib() == nAttrib )
			{
				return( pMaterial );
			}
			pMaterial = pMaterial->GetNext();
		}
	}
	return( NULL );
}

ModelMaterialData*		FindMaterialByMaterialName( MODEL_RENDER_DATA* pxModelData, const char* szMaterialName )
{
ModelMaterialData*		pMaterial;

	pMaterial = pxModelData->pMaterialData;

	while ( pMaterial )
	{
		if ( stricmp( pMaterial->GetMaterialName(), szMaterialName ) == 0 )
		{
			return( pMaterial );
		}
		pMaterial = pMaterial->GetNext();
	}
	return( NULL );
}

ModelMaterialData*		FindMaterialFromHandle( int nModelHandle, int nAttrib )
{
MODEL_RENDER_DATA*		pxModelData;

	if ( nModelHandle == NOTFOUND ) return( NULL );
	pxModelData = &maxModelRenderData[ nModelHandle ];

	return( FindMaterial( pxModelData, nAttrib ) );
}

void	ModelDeleteAllMaterials( int nModelHandle )
{
MODEL_RENDER_DATA* pxModelData;
ModelMaterialData*	pMaterialData = NULL;
ModelMaterialData*	pNext = NULL;
DWORD*			pxAttributes;
int				nIndexLoop;
int				nNumFaces;

	if ( nModelHandle == NOTFOUND ) return;
	pxModelData = &maxModelRenderData[ nModelHandle ];

	pMaterialData = pxModelData->pMaterialData;
	
	while ( pMaterialData )
	{
		pNext = pMaterialData->GetNext();

		delete pMaterialData;

		pMaterialData = pNext;
	}
	pxModelData->pMaterialData = NULL;
	pxModelData->xStats.nNumMaterials = 0;

	pxModelData->pxBaseMesh->LockAttributeBuffer( kLock_ReadOnly, (BYTE**)( &pxAttributes ) );
	nNumFaces = pxModelData->xStats.nNumIndices / 3;

	for( nIndexLoop = 0; nIndexLoop < nNumFaces; nIndexLoop++ )
	{
		*pxAttributes++ = 0;
	}
	pxModelData->pxBaseMesh->UnlockAttributeBuffer();

}

//-------------------------------------
ModelMaterialData*	ModelCreateDefaultMaterialsData( MODEL_RENDER_DATA* pxModelData, const char* acTexture )
{
	if ( !pxModelData->pMaterialData )
	{
	ModelMaterialData*	pMaterialData;
	MATERIAL_COLOUR		xCol;

		pMaterialData = new ModelMaterialData;

		pMaterialData->SetAttrib( 0 );
		xCol.fAlpha = 1.0f;
		xCol.fRed = 1.0f;
		xCol.fGreen = 1.0f;
		xCol.fBlue = 1.0f;
		pMaterialData->SetColour( ModelMaterialData::DIFFUSE, &xCol );
		pMaterialData->SetColour( ModelMaterialData::AMBIENT, &xCol );
		xCol.fRed = 0.5f;
		xCol.fGreen = 0.5f;
		xCol.fBlue = 0.5f;
		pMaterialData->SetColour( ModelMaterialData::SPECULAR, &xCol );
		xCol.fRed = 0.0f;
		xCol.fGreen = 0.0f;
		xCol.fBlue = 0.0f;
		pMaterialData->SetColour( ModelMaterialData::EMISSIVE, &xCol );

		pMaterialData->LoadTextureFilename( 0, acTexture );

		// Add to the modeldata linked list of materials
		pMaterialData->SetNext(pxModelData->pMaterialData);
		pxModelData->pMaterialData = pMaterialData;

		pxModelData->xStats.nNumMaterials = 1;
		return( pMaterialData );
	}
	return( NULL );

}

void	ModelCreateDefaultMaterials( int nModelHandle, const char* acTexture )
{
MODEL_RENDER_DATA* pxModelData;

	if ( nModelHandle == NOTFOUND ) return;
	pxModelData = &maxModelRenderData[ nModelHandle ];

	ModelCreateDefaultMaterialsData(pxModelData, acTexture );

}

ModelMaterialData*	ModelAddNewMaterialData( MODEL_RENDER_DATA* pxModelData, const char* acTexture )
{
	if ( !pxModelData->pMaterialData )
	{
		return( ModelCreateDefaultMaterialsData( pxModelData, acTexture ) );
	}
	else
	{
	ModelMaterialData*	pMaterialData;
	int		nMax = 0;

		// Find the highest materialID currently in use
		pMaterialData = pxModelData->pMaterialData;
		while ( pMaterialData )
		{
			if ( pMaterialData->GetAttrib() > nMax )
			{
				nMax = pMaterialData->GetAttrib();
			}
			pMaterialData = pMaterialData->GetNext();
		}

		pMaterialData = new ModelMaterialData;

		pMaterialData->SetAttrib( nMax + 1 );
		pMaterialData->LoadTextureFilename( 0, acTexture );

		// Add to the modeldata linked list of materials
		pMaterialData->SetNext(pxModelData->pMaterialData);
		pxModelData->pMaterialData = pMaterialData;

		pxModelData->xStats.nNumMaterials++;
		return( pMaterialData );
	}
}

void	ModelAddNewMaterial( int nModelHandle, const char* acTexture )
{
MODEL_RENDER_DATA* pxModelData;

	if ( nModelHandle == NOTFOUND ) return;
	pxModelData = &maxModelRenderData[ nModelHandle ];

	ModelAddNewMaterialData( pxModelData, acTexture );
}


BOOL	ModelMaterialOptimiseCompareTextureData( byte* pbThisData, int nThisSize, byte* pbSourceData, int nSourceSize )
{
int		nLoop;

	if ( nThisSize != nSourceSize ) return( FALSE );

	for ( nLoop = 0; nLoop < nThisSize; nLoop++ )
	{
		if ( *pbThisData != *pbSourceData )
		{
			return( FALSE );
		}
		pbThisData++;
		pbSourceData++;
	}
	return( true );
}



void	ModelMaterialCountEmbeddedTextures( MODEL_RENDER_DATA* pModel )
{
int		nCount = 0;
int		nNumMaterials = pModel->xStats.nNumMaterials;
ModelMaterialData*			pThisMaterial = NULL;
int		nLoop;
int		texchanloop;

	// Loop through all the materials starting at the second
	for ( nLoop = 0; nLoop < nNumMaterials; nLoop++ )
	{
		pThisMaterial = FindMaterial( pModel, nLoop );
		if ( pThisMaterial )
		{
			for ( texchanloop = 0; texchanloop < MAX_NUM_TEX_CHANNELS; texchanloop++ )
			{
				if ( pThisMaterial->IsEmbeddedTexture(texchanloop) )
				{	
					nCount++;
				}
			}
		}
	}

	pModel->xStats.nNumEmbeddedTextures = nCount;
}


void	ModelMaterialOptimiseTextureClones( MODEL_RENDER_DATA* pModel )
{
int		nNumMaterials = pModel->xStats.nNumMaterials;
ModelMaterialData*			pThisMaterial = NULL;
ModelMaterialData*			pSourceMaterial = NULL;
byte*		pbThisMaterialData = NULL;
int			nThisMaterialDataSize = 0;
byte*		pbSourceMaterialData = NULL;
int			nSourceMaterialDataSize = 0;

	// No point doing anything if just 1 material
	if ( nNumMaterials > 1 )
	{
	int		Loop1;
	int		Loop2;

		// Loop through all the materials starting at the second
		for ( Loop1 = 1; Loop1 < nNumMaterials; Loop1++ )
		{
			pThisMaterial = FindMaterial( pModel, Loop1 );
			if ( pThisMaterial )
			{
				// Ignore if this is already a clone
				if ( pThisMaterial->GetCloneTextureMaterialIndex(0) == NOTFOUND )
				{
					// Get the texture data for the 'this' material
					if ( pThisMaterial->IsEmbeddedTexture(0) )
					{
						pbThisMaterialData = pThisMaterial->GetSourceData( DIFFUSEMAP, &nThisMaterialDataSize );
					}
						
					// Loop through all the earlier materials
					for ( Loop2 = 0; Loop2 < Loop1; Loop2++ )
					{
						pSourceMaterial = FindMaterial( pModel, Loop2 );

						// Ignore if this is already a clone
						if ( ( pSourceMaterial ) &&
							 ( pSourceMaterial->GetCloneTextureMaterialIndex(DIFFUSEMAP) == NOTFOUND ) )
						{
						char	acString[256];

							// Get the texture data for the 'source' material
							if ( pSourceMaterial->IsEmbeddedTexture(DIFFUSEMAP) )
							{
								pbSourceMaterialData = pSourceMaterial->GetSourceData( DIFFUSEMAP, &nSourceMaterialDataSize );

								// Now compare the two..
								if ( ModelMaterialOptimiseCompareTextureData( pbThisMaterialData, nThisMaterialDataSize, pbSourceMaterialData, nSourceMaterialDataSize ) == TRUE )
								{
									// Data matches..
									// If good.. get rid of the 'this' texture data and identify it as a clone of 'source'
									sprintf( acString, "Clone found - Material %d with %d\n", Loop1, Loop2 );
									pThisMaterial->CloneTextureFromMaterial( DIFFUSEMAP, pSourceMaterial );
								}
								else
								{
									sprintf( acString, "No material-texture match found - creating a new one (%d)\n", Loop1 );	
								}
							}
							else
							{
							const char*		szSourceFileName = pSourceMaterial->GetFilename(DIFFUSEMAP );

								if ( ( szSourceFileName ) &&
									 ( szSourceFileName[0] != 0 ) )
								{
								const char*		szThisFileName = pThisMaterial->GetFilename(DIFFUSEMAP);

									if ( ( szThisFileName ) &&
										 ( szThisFileName[0] != 0 ) )
									{
										if ( stricmp( szSourceFileName, szThisFileName ) == 0 )
										{
											sprintf( acString, "Clone found - Material %d with %d\n", Loop1, Loop2 );
											pThisMaterial->CloneTextureFromMaterial( DIFFUSEMAP, pSourceMaterial );
										}
									}
								}


							}
						}
	
					}
				}
			}	
		}
	}

	ModelMaterialCountEmbeddedTextures( pModel );
}
