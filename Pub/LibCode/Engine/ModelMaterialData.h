#ifndef MODEL_MATERIALDATA_H
#define MODEL_MATERIALDATA_H

#include "ModelRendering.h"

typedef struct
{
	float	fRed;
	float	fGreen;
	float	fBlue;
	float	fAlpha;
} MATERIAL_COLOUR;				// Needs to match ENGINEMATERIAL_COLOUR

enum eTEX_CHANNELS
{
	DIFFUSEMAP,
	NORMALMAP,
	SPECULARMAP,

	MAX_NUM_TEX_CHANNELS
};

class ModelMaterialData
{
public:
	enum eBLEND_TYPES
	{
		NONE,
		ALPHABLEND,
		ADDITIVE_ALPHA,
		SUBTRACTIVE_ALPHA,
		COLOURBLEND,
		ADDITIVE_COLOUR,
		SUBTRACTIVE_COLOUR,
		ALPHABLEND_NOCUTOFF,

		NUM_BLEND_TYPES
	};

	enum eCOLOUR_CHANNELS
	{
		DIFFUSE,
		SPECULAR,
		EMISSIVE,
		AMBIENT,

		NUM_COLOUR_CHANNELS,
	};


	enum		// results from Apply
	{
		NO_CHANGES = 0,
		BLEND_RENDER_STATES_CHANGED = 0x1,
		MATERIAL_CHANGED = 0x2,
		SPECULAR_ACTIVATED = 0x4,
		NORMALMAP_ACTIVATED = 0x8,
		SPECULARMAP_ACTIVATED = 0x10,
		DOUBLESIDED_ACTIVATED = 0x20,
		RELIEF_ACTIVATED = 0x40,
		SURFACE_ACTIVATED = 0x80,		// a reflective or glass surface: call ModelMaterialsEndSurface after the draw
		SKIP_DRAW = 0x100,				// don't draw this material in this pass (glass in a shadow pass)
	};

	// Surface types (ATMFormat.md, chunk 0x21)
	enum eSURFACE_TYPES
	{
		SURFACE_NONE,
		SURFACE_PAINT,
		SURFACE_METAL,
		SURFACE_GLASS,

		NUM_SURFACE_TYPES
	};

	typedef struct
	{
		char*			mszFilename;
		TEXTURE_HANDLE	mhTexture;
		int				m_nSizeOfSourceData;
		byte*			m_pSourceData;
		bool			m_bAllowOverrideTexture;
		bool			m_bEmbeddedTexture;

	} TEXCHANNEL;

	ModelMaterialData();
	~ModelMaterialData();

	void	LoadTextureFilename( int texNum, const char* szFilename );
	void	LoadTextureFromMem( int texNum, byte* pbMem, int nMemSize, const char* szOriginalFilename = NULL );

	void	SetAttrib( int nAttrib ) { m_nAttrib = nAttrib; }
	int		GetAttrib( void ) { return( m_nAttrib ); }

	bool	IsDoubledSided( void ) { return( m_bDoubleSided ); }
	void	SetDoubleSided( bool bFlag ) { m_bDoubleSided = bFlag; }

	void	SetNext( ModelMaterialData* pNext ) { m_pNext = pNext; }
	ModelMaterialData*		GetNext( void ) { return( m_pNext ); }

	int		Apply( void );

	void			SetFilename( int texnum, const char* szFilename );
	const char*		GetFilename( int texnum ) { return( m_aTexChannels[texnum].mszFilename ); }
	void			RemoveTexture( int texNum );

	bool			IsEmbeddedTexture( int texnum ) { return( m_aTexChannels[texnum].m_bEmbeddedTexture ); }
	void			SetIsEmbeddedTexture( int texnum, bool bFlag ) { m_aTexChannels[texnum].m_bEmbeddedTexture = bFlag; }

	void			SetSourceData( int texchannel, byte* pbData, int nDataSize );
	byte*			GetSourceData( int texchannel, int* pnSize );

	MATERIAL_COLOUR	GetColour( eCOLOUR_CHANNELS );
	void			SetColour( eCOLOUR_CHANNELS, const MATERIAL_COLOUR* pCol );

	float			GetSpecularPower() { return( m_specularPower ); }
	void			SetSpecularPower( float fVal ) { m_specularPower = fVal; }

	void			SetBlendType( eBLEND_TYPES type ) { m_BlendType = type; }
	eBLEND_TYPES	GetBlendType( void ) { return( m_BlendType ); }

	bool			HasActiveMaterialProperties( void ) { return( m_bMaterialPropertiesActive ); }
	void			SetActiveMaterialProperties( bool bFlag ) { m_bMaterialPropertiesActive = bFlag; }

	// The active material properties only apply at night (EngineGameInterface::IsDaytime). For lit windows and lamps.
	bool			IsMaterialPropertiesNightOnly( void ) { return( m_bMaterialPropertiesNightOnly ); }
	void			SetMaterialPropertiesNightOnly( bool bFlag ) { m_bMaterialPropertiesNightOnly = bFlag; }

	// Lit by a state channel (ATMFormat.md, chunk 0x20; EngineSetModelMaterialChannel). 0 = no channel
	int				GetChannel( void ) { return( m_nChannel ); }
	MATERIAL_COLOUR	GetChannelEmissive( void ) { return( m_xChannelEmissive ); }
	void			SetChannel( int nChannel, float fRed, float fGreen, float fBlue );

	// A height map for parallax and surface lighting (ATMFormat.md, chunk 0x1F; EngineSetModelRelief)
	void			LoadReliefFromMem( byte* pbMem, int nMemSize, float fDepth, int nTextureWidth, int nTextureHeight );
	bool			HasRelief( void ) { return( m_hReliefTexture != NOTFOUND ); }
	float			GetReliefDepth( void ) { return( m_fReliefDepth ); }
	int				GetReliefTextureWidth( void ) { return( m_nReliefTextureWidth ); }
	int				GetReliefTextureHeight( void ) { return( m_nReliefTextureHeight ); }
	// Tools keep the file data, so they can save it again
	void			SetReliefSource( byte* pbMem, int nMemSize );

	// What the ground is for vehicles on this material's faces (ATMFormat.md, chunk 0x22: 1 tarmac, 3 grass, 4 gravel...). 0 = not said
	void			SetPhysicsSurface( int nSurface ) { m_nPhysicsSurface = nSurface; }
	int				GetPhysicsSurface( void ) { return( m_nPhysicsSurface ); }

	// A reflective or glass surface (ATMFormat.md, chunk 0x21; EngineSetModelSurfaces). Type 0 = an ordinary material
	void			SetSurface( int nType, float fFacing, float fEdge, float fBlur, float fTintRed, float fTintGreen, float fTintBlue, float fOpacity );
	int				GetSurfaceType( void ) { return( m_nSurfaceType ); }
	// Facing, edge, blur, tint R, G, B, opacity
	const float*	GetSurfaceParams( void ) { return( m_afSurface ); }
	// Glass draws late and casts no shadow, but only while the app has surfaces on: otherwise it's an ordinary material
	bool			IsActiveGlass( void );
	byte*			GetReliefSource( int* pnSize ) { *pnSize = m_nReliefSourceSize; return( m_pReliefSource ); }

	TEXTURE_HANDLE	GetTexture( int texnum ) { return( m_aTexChannels[texnum].mhTexture ); }

	int				GetCloneTextureMaterialIndex( int texnum ) { return( m_nCloneTextureMaterial ); }
	void			CloneTextureFromMaterial( int texnum, ModelMaterialData* pSource );

	void			SetMaterialName( const char* szMaterialName );
	const char*		GetMaterialName( void ) { return( m_szMaterialName ); }

private:
	bool			m_bMaterialPropertiesActive;
	bool			m_bMaterialPropertiesNightOnly;

	int				m_nChannel;
	MATERIAL_COLOUR	m_xChannelEmissive;

	ModelMaterialData*		m_pNext;
	int		m_nAttrib;
	eBLEND_TYPES		m_BlendType;

	char*			m_szMaterialName;

	TEXCHANNEL		m_aTexChannels[MAX_NUM_TEX_CHANNELS];

	int				m_nCloneTextureMaterial;

	MATERIAL_COLOUR		m_aColours[NUM_COLOUR_CHANNELS];
	float				m_specularPower;
	bool				m_bDoubleSided;

	int					m_nSurfaceType;
	float				m_afSurface[7];
	int					m_nPhysicsSurface;

	TEXTURE_HANDLE		m_hReliefTexture;
	float				m_fReliefDepth;
	int					m_nReliefTextureWidth;
	int					m_nReliefTextureHeight;
	byte*				m_pReliefSource;
	int					m_nReliefSourceSize;
};

extern ModelMaterialData*		FindMaterialFromHandle( int nModelHandle, int nAttrib );
extern ModelMaterialData*		FindMaterial( MODEL_RENDER_DATA* pModel, int nAttrib );
extern ModelMaterialData*		FindMaterialByMaterialName( MODEL_RENDER_DATA* pModel, const char* szMaterialName );
extern ModelMaterialData*	ModelAddNewMaterialData( MODEL_RENDER_DATA* pModel, const char* acTexture );
extern ModelMaterialData*	ModelCreateDefaultMaterialsData( MODEL_RENDER_DATA* pModel, const char* acTexture );
extern void		ModelMaterialsLoadShader( void );
extern void		ModelMaterialsFreeShader( void );

extern void		ModelMaterialsDeactivateNormalShader( void );
extern void		ModelMaterialsActivateNormalShader( BOOL bHasDiffuseMap, BOOL bHasNormalMap, BOOL bHasSpecularMap );
extern void		ModelMaterialsNormalShaderUpdateWorldTransform( const ENGINEMATRIX* pMatWorld );
extern void		ModelMaterialsNormalShaderUpdateZBias( float fZBias );
extern void		ModelMaterialsShaderEnableOverlay( BOOL bHasOverlay );
// Sets a float4 constant by name on the model material pixel shader, if the shader declares it (otherwise nothing
// happens). For app-specific additions to an app's own ATMMaterial.psh, e.g. The Universal's landscape materials.
extern void		ModelMaterialsShaderSetFloat4( const char* szConstantName, const float* pafValues );
// The same for the model material vertex shader (ATMMaterial.vsh), e.g. The Universal's tree wind sway.
extern void		ModelMaterialsVertexShaderSetFloat4( const char* szConstantName, const float* pafValues );

extern void		ModelMaterialShaderSetMaterialProperties( MATERIAL_COLOUR* pxDiffuse, MATERIAL_COLOUR* pxAmbient, MATERIAL_COLOUR* pxSpecular, MATERIAL_COLOUR* pxEmissive, float fSpecularPower );
extern void		ModelMaterialsEnableLighting( BOOL bLightingEnable );
// Puts things back after a draw with a relief material (Apply returned RELIEF_ACTIVATED)
extern void		ModelMaterialsEndRelief( void );
// Puts things back after a draw with a reflective or glass surface (Apply returned SURFACE_ACTIVATED)
extern void		ModelMaterialsEndSurface( void );
// TRUE while the app has reflective and glass surfaces on (EngineSetModelSurfaces)
extern BOOL		ModelMaterialsSurfacesEnabled( void );

// Pixel shader variants of the model material shader (opt-in; nothing changes until an app adds one). A variant is the app's
// ATMMaterial.psh compiled again with szDefine set to 1 (e.g. The Universal's landscape-only build), labelled szLabel for draw
// probes. Add returns its number (1 up), or NOTFOUND. Selecting one makes it the model material pixel shader from then on:
// ModelMaterialsActivateNormalShader binds it, and every constant set goes to it. On a switch the engine's constants and the
// last value of every float4 set through ModelMaterialsShaderSetFloat4 are sent to the new one, so the variants needn't share
// a register layout. 0 is ATMMaterial itself. Variants are rebuilt by EngineReloadShaders, which leaves 0 selected.
extern int		ModelMaterialsAddPixelShaderVariant( const char* szDefine, const char* szLabel );
extern void		ModelMaterialsSelectPixelShaderVariant( int nVariant );
extern int		ModelMaterialsGetPixelShaderVariant( void );

#ifdef TOOL
extern void	ModelDeleteAllMaterials( int nModelHandle );
extern void	ModelCreateDefaultMaterials( int nModelHandle, const char* acTexture );
extern void	ModelAddNewMaterial( int nModelHandle, const char* acTexture );


extern void	ModelMaterialOptimiseTextureClones( MODEL_RENDER_DATA* pModel);
extern void	MaterialBrowserRemoveDiffuseTexture( void );

#endif

#endif // #ifndef MODEL_MATERIALDATA_H
