#ifndef UNIVERSAL_INTERFACE_H
#define UNIVERSAL_INTERFACE_H

#define INTERFACE_API

#ifdef __cplusplus
extern "C"				// All interfaces use a C-linkage
{
#endif
	
#ifndef BASETYPES
#ifndef MIT_TYPES
typedef unsigned short			ushort;
typedef unsigned long			uint32;
typedef unsigned char			uchar;
typedef unsigned int			uint;
#endif
#endif
	
#ifndef TEXTURE_HANDLE
#define		TEXTURE_HANDLE		int
#endif

/**********************************************
 *****   Universal Interface Library     ******
 **********************************************
 **                                          **
 **	This library includes all the basic      **
 ** initialisation calls to create and		 **
 ** render to a graphics window in the early **
 ** 21st century.							 **
 **											 **
 ** It includes 2d drawing					 **
 ** functions for the rendering of text,     **
 ** untextured rectangles, and textured		 **
 ** rectangles & triangles and etc		     **
 **											 **
 **  Made by Mit : 2000 - 2010 ish			 **
 **		           http://theuniversal.net	 **
 **********************************************/

//-------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

//------------------------------------------------------------
//**********           Main Functions				  ********
//		These are the main group of things you'll probably  --
//      use most often.										--
//------------------------------------------------------------

/*****************************************************
 ***** Interface - Initialisation Functions    *******
 *****************************************************/

extern INTERFACE_API void	InterfaceInitWindow( const char* pcWindowTitle, void* pWinClass, BOOL bAllowResize  );

// Opt-in (default off): keep the maximise box on the standard window style (SetWindowStyle type 0, which every
// windowed device init re-applies). The app decides what maximise does, e.g. go full screen on WM_SYSCOMMAND SC_MAXIMIZE.
// Applies at once if the window exists and is windowed. Win32 only.
extern INTERFACE_API void	InterfaceSetWindowMaximiseBox( BOOL bOn );

// First initialisation call - intialises the display device (e.g. Direct3d)
extern INTERFACE_API void	InterfaceInitDisplayDevice( BOOL boMinRenderPageSize, int nBackBufferMinW = 0, int nBackBufferMinH = 0 );


extern INTERFACE_API void	InterfaceSetInitialSize( BOOL bFullscreen, int windowedWidth, int windowedHeight, BOOL bSmallFlag );

// Second intialisation call - initialises this library (and loads up core textures)
extern INTERFACE_API void	InterfaceInit( BOOL bUseDefaultFont );

extern INTERFACE_API void	InterfaceFreeAllD3D( void );
extern INTERFACE_API void	InterfaceFree( void );

extern BOOL					InterfaceIsOversized( void );

extern INTERFACE_API void	InterfaceChangeDisplay( BOOL bFullScreen, int nMonitorNum );

/***************************************************
 ******  Interface - Main Update Functions  ********
 ***************************************************/
extern INTERFACE_API int	InterfaceNewFrame( uint32 ulClearCol );

extern INTERFACE_API void	InterfaceBeginRender( void );
extern INTERFACE_API void	InterfaceDraw( void );
extern INTERFACE_API void	InterfaceDrawUI( float fScreenAngleZ );
extern INTERFACE_API void	InterfaceDrawNoMatrix( void );

extern INTERFACE_API void	InterfaceEndRender( void );
extern INTERFACE_API BOOL	InterfaceIsInRender( void );

extern INTERFACE_API void	InterfacePresent( void );

/********************************************************************
 ******  Interface - The good stuff for drawing 2d things   *********
 ********************************************************************/

// ------------  Rendering untextured stuff - rectangles, boxes, lines etc
extern INTERFACE_API void	InterfaceRect( int nLayer, int nX, int nY, int nWidth, int nHeight, uint32 ulCol );
extern INTERFACE_API void	InterfaceOutlineBox( int nLayer, int nX, int nY, int nWidth, int nHeight, uint32 ulCol );
extern INTERFACE_API void	InterfaceShadedBox( int nLayer, int nX, int nY, int nWidth, int nHeight, int nStyle );
extern INTERFACE_API void	InterfaceShadedRect( int nLayer, int nX, int nY, int nWidth, int nHeight, uint32 ulColTL, uint32 ulColTR,uint32 ulColBL, uint32 ulColBR );
extern INTERFACE_API void	InterfaceLine( int nLayer, int nX1, int nY1, int nX2, int nY2, uint32 ulCol1, uint32 ulCol2 );
extern INTERFACE_API void	InterfaceTri( int nLayer, int nX1, int nY1, int nX2, int nY2, int nX3, int nY3, uint32 ulCol1, uint32 ulCol2, uint32 ulCol3 );
extern INTERFACE_API void	InterfaceOverlaysAdditive( BOOL );

// ------------  Fading everything drawn from here on (rects, lines, tris, text, textured rects and sprites; DX9)
// Multiplies the alpha of each colour as it is added, until set back. 1, the default, draws as before. 0-1
extern INTERFACE_API void	InterfaceSetAlphaScale( float fScale );
extern INTERFACE_API float	InterfaceGetAlphaScale( void );
// A colour with the current alpha scale applied (unchanged at 1): for app code that builds its own vertices
extern INTERFACE_API uint32	InterfaceAlphaScaleCol( uint32 ulCol );

// ------------- Font drawing
extern INTERFACE_API void	InterfaceText( int nLayer, int nX, int nY, const char* szString, uint32 ulCol, int font );
extern INTERFACE_API void	InterfaceTextRight( int nLayer, int nX, int nY, const char* szString, uint32 ulCol, int font );
extern INTERFACE_API void	InterfaceTextCenter( int nLayer, int nX1, int nX2, int nY, const char* szString, uint32 ulCol, int font );
extern INTERFACE_API void	InterfaceTextCentre( int nLayer, int nX1, int nY, const char* szString, uint32 ulCol, int font );

extern INTERFACE_API void	InterfaceTextScaled( int nLayer, int nX, int nY, const char* szString, uint32 ulCol, int font, float fSize );

//extern INTERFACE_API void	InterfaceTextCentre( int nLayer, int nX, int nY, const char* szString, uint32 ulCol, int font );

extern INTERFACE_API const char*	InterfaceTextLimitWidth( int nLayer, int nX, int nY, const char* szString, int ulCol, int font, int nMaxWidth );
extern INTERFACE_API const char* InterfaceTextLimitWidthCentred( int nLayer, int nX, int nY, const char* szString, int ulCol, int nFont, int nMaxWidth );

extern INTERFACE_API int	InterfaceTextBox( int nLayer, int nX, int nY, const char* szString, int ulCol, int font, int nMaxWidth, BOOL bLeftAlign );
extern INTERFACE_API int	InterfaceTextRect( int nLayer, int nX, int nY, const char* szString, int ulCol, int font, int nMaxWidth, int nMaxHeight );
extern INTERFACE_API int	InterfaceTextRectGetUsedWidth( const char* szString, int font, int nMaxWidth );
extern INTERFACE_API int	InterfaceTextBoxMaxHeight(int nLayer, int nX, int nY, const char* szString, int ulCol, int font, int nMaxWidth, int nMaxHeight, BOOL bLeftAlign);
extern INTERFACE_API int	InterfaceFormattedTextBox( int nLayer, int nX, int nY, int W, int H, int ulCol, int font, const char* szString );		// Text here can contain basic HTML tags

extern INTERFACE_API int	InterfaceTextGetWidth( const char* pcString, int nFont );
extern INTERFACE_API int	InterfaceTextGetHeight( const char* pcString, int nFont );
// The top and bottom of the glyphs a string draws with the current font flags, in 2D units down from the nY it's
// drawn at (no drop shadow). For centring text on its ink: "H" gives the cap height and the baseline. A bitmap font
// that isn't bottom aligned only knows its char cells, so that gives the cell. FALSE if the string draws nothing
extern INTERFACE_API BOOL	InterfaceTextGetGlyphExtent( const char* szString, int nFont, float* pfTop, float* pfBottom );
// Alternative versions that let you format string too
extern INTERFACE_API void	InterfaceTxt( int nLayer, int nX, int nY, uint32 ulCol, int font, const char* szString, ... );
extern INTERFACE_API void	InterfaceTxtRight( int nLayer, int nX, int nY, uint32 ulCol, int font, const char* szString, ... );
extern INTERFACE_API void	InterfaceTxtCentre( int nLayer, int nX1, int nY, uint32 ulCol, int font, const char* szString, ... );

enum
{
	FONT_FLAG_UNDERLINED = 0x1,
	FONT_FLAG_BOLD = 0x2,
	FONT_FLAG_ITALIC = 0x4,
	FONT_FLAG_SMALL = 0x8,
	FONT_FLAG_LARGE = 0x10,
	FONT_FLAG_DROP_SHADOW = 0x20,
	FONT_FLAG_GIANT = 0x40,
	FONT_FLAG_MASSIVE = 0x80,
	FONT_FLAG_ENORMOUS = 0x100,
	FONT_FLAG_TINY = 0x200,
};

extern INTERFACE_API void	InterfaceSetFontFlags( int nFlag);
extern INTERFACE_API void	InterfaceSetFontSize( int nFont, int nSize );
extern INTERFACE_API void	InterfaceSetFontGlobalScale( float fScale );
extern int		InterfaceTextGetHeightUsed( const char* szString, int nFont, int width );

// ------------- Texture loading 
extern INTERFACE_API int	InterfaceLoadTextureAsync(const char* szFilename, int nFlags);
extern INTERFACE_API int	InterfaceLoadTexture( const char* szFilename, int nFlags );
extern INTERFACE_API int	InterfaceLoadTextureFromArchive( const char* szFilename, int nFlags, int nArchiveHandle );
extern INTERFACE_API int	InterfaceCreateBlankTexture( int nWidth, int nHeight, int Mode);
extern INTERFACE_API int	InterfaceGetTexture( const char* szFilename, int nFlags );
extern INTERFACE_API int	InterfaceGetTextureAsync(const char* szFilename, int nFlags);
// nFlags: 0x1 = no reduce/mip filtering; INTERFACE_TEXTURE_FROM_MEM_READABLE = load it so InterfaceLockTexture can read
// the pixels (DX9: the system-memory pool; the D3D9Ex default pool can't be locked). Only for reading, not for drawing
#define INTERFACE_TEXTURE_FROM_MEM_READABLE		0x2
extern INTERFACE_API int	InterfaceGetTextureFromFileInMem( const char* szFilename, unsigned char* pbMem, int nMemSize, int nFlags );
extern INTERFACE_API int	InterfaceGetTextureSize( int nTextureHandle, int* pnW, int* pnH );
extern INTERFACE_API BYTE*	InterfaceLockTexture( int nTextureHandle, int* pnPitch, int* pnFormat, int nFlags );
extern INTERFACE_API void	InterfaceUnlockTexture( int nTextureHandle );
extern INTERFACE_API void	InterfaceExportTexture( int nTextureHandle, const char* szOutputFilename, int nMode );
extern INTERFACE_API void	InterfaceReleaseTexture( int nTextureHandle );

extern INTERFACE_API void	InterfaceTextureGetColourAtPoint( byte* pbLockedTextureData, int nPitch, int nFormat, int x, int y, float* pfRed, float* pfGreen, float* pfBlue, float* pfAlpha );

extern void			InterfaceSetRenderBufferSize(int nWidth, int nHeight);

#define SAFE_RELEASE_TEXTURE(p)      { if(p != NOTFOUND) { InterfaceReleaseTexture(p); p=NOTFOUND; } }

// ------------- Textured overlays - Textures need to loaded once (see above), but each frame a new
// -------------	 				 overlay needs to be created for any textures that you intend to use.
extern INTERFACE_API int	InterfaceCreateNewTexturedOverlay( int nLayer, int nTextureHandle );
extern INTERFACE_API int	InterfaceCreateUntexturedOverlay( int nLayer );

typedef enum
{
	RENDER_TYPE_NORMAL = 0,
	RENDER_TYPE_ADDITIVE,
	RENDER_TYPE_COLORBLEND,
	RENDER_TYPE_LAYER2,
	RENDER_TYPE_ALPHATEST,
	RENDER_TYPE_SUBTRACTIVE,
	RENDER_TYPE_ALPHA_SUBTRACTIVE,
	RENDER_TYPE_ADDITIVE_NOCLAMP,
	RENDER_TYPE_NORMAL_NOCLAMP,
	RENDER_TYPE_NEGATIVE,
	
} INTF_RENDER_TYPES;

extern INTERFACE_API void	InterfaceOverlayRenderType( int nOverlayNum, INTF_RENDER_TYPES nRenderType );

// ------------- Textured overlay drawing functions - to draw sprites, rectangles and triangles
extern INTERFACE_API void	InterfaceSprite( int nOverlayNum, int nX, int nY, float fTexGrid, int nTexGridNum, uint32 ulCol, float fRotation, float fScale );
extern INTERFACE_API void	InterfaceTexturedRect( int nOverlayNum, int nX, int nY, int nWidth, int nHeight, uint32 ulCol = 0xFFFFFFFF, float fU = 0.0f, float fV = 0.0f, float fU2 = 1.0f, float fV2 = 1.0f );
extern INTERFACE_API void	InterfaceTexturedTri( int nOverlayNum, int* pnScreenCoords, float* pfTextureCoords, uint32 ulCol );
extern INTERFACE_API void	InterfaceTexturedRectShaded( int nOverlayNum, int nX, int nY, int nWidth, int nHeight, uint32 ulCol, uint32 ulCol2, float fU, float fV, float fU2, float fV2 );

typedef int			IMAGEHANDLE;

// -------------- Images  
//    (For jpegs etc specifically when you want to keep the image size exact and unmodified by it being loaded as a texture)
extern INTERFACE_API IMAGEHANDLE		InterfaceLoadImage( const char* szFilename, unsigned int uFlags );
extern INTERFACE_API IMAGEHANDLE		InterfaceLoadImageFromArchive( const char* szFilename, unsigned int uFlags, int nArchiveHandle );
extern INTERFACE_API IMAGEHANDLE		InterfaceLoadImageEx( const char* szFilename, int scaleToX, int scaleToY, unsigned int uFlags );
extern INTERFACE_API void				InterfaceGetImageSize( IMAGEHANDLE, int* pnW, int* pnH );
extern INTERFACE_API void				InterfaceDrawImage( int layer, IMAGEHANDLE, int X, int Y, int width, int height, unsigned int uFlags );
extern INTERFACE_API void				InterfaceReleaseImage( IMAGEHANDLE );


//-------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

// For handling multiple interface devices
typedef int		INTERFACE_DEVICE_HANDLE;

extern INTERFACE_API INTERFACE_DEVICE_HANDLE	InterfaceAdditionalDisplayDevice( HWND hWindow );
extern INTERFACE_API void	InterfaceSwitchDevice( INTERFACE_DEVICE_HANDLE hNewDevice );

extern int					InterfaceGetNumMonitors();
extern void					InterfaceGetMonitorDimensions( int nMonitorNum, int* pnOutW, int* pnOutH );

//-------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

//------------------------------------------------------------
//**********           Secondary Functions			  ********
//	The following bits are various lil helper functions,    --
//  screen init stuff, and other miscellaneous bits n pieces -
//  You probably don't need to know about these unless	    --
//  you're using the lib for somethin a bit funky			--
//------------------------------------------------------------
//------------------------------------------------------------

extern INTERFACE_API int ChopTextWidth( char* pcString, int nWidth, int nFont );

/********************************************************
 *********	  General Utility Functions       ***********
 **													   **
 ********************************************************/
extern INTERFACE_API uint32 InterfaceGetARGBForColour(uint32 ulCol);
extern INTERFACE_API ushort		ReadZAtScreenCoord( int nX, int nY );
extern INTERFACE_API ushort		GetZDepthFromWorldCoord( MVECT* pxWorldCoord );
extern INTERFACE_API FLOAT	GetDifferenceBetweenAngles( FLOAT fAngle1, FLOAT fAngle2 );
extern INTERFACE_API float	GetViewRotationFromVector( const MVECT* pxVect );

/**********************************************
 ******  Interface Info Functions  ************
 **********************************************/
extern INTERFACE_API int InterfaceGetWidth( void );
extern INTERFACE_API int InterfaceGetHeight( void );

extern INTERFACE_API int InterfaceGetCentreX( void );		// Just doing my bit for the olde english spelling 
extern INTERFACE_API int InterfaceGetCentreY( void );

// UI scale. InterfaceGetWidth/Height (and the centre calls) report the 2D coordinate space: the back buffer's size divided by
// the UI scale. All 2D drawing uses that space, so it comes out bigger with no change to the code that draws it. Default 1.0,
// where nothing changes. Code that needs actual pixels (render targets, shader pixel sizes, 3D aspect) uses
// InterfaceGetRenderWidth/Height. The app must convert the mouse to the 2D space.
extern INTERFACE_API int	InterfaceGetRenderWidth( void );
extern INTERFACE_API int	InterfaceGetRenderHeight( void );
extern INTERFACE_API void	InterfaceSetUIScale( float fScale );
extern INTERFACE_API float	InterfaceGetUIScale( void );


extern INTERFACE_API BOOL InterfaceIsFullscreen ( void );
extern INTERFACE_API BOOL InterfaceIsSmall ( void );
extern INTERFACE_API BOOL InterfaceDoesNeedChanging ( void );
extern INTERFACE_API void	InterfaceSetWindowHasChanged( BOOL bFlag );

// DX9: what to do when a display change (resize, device lost) finds the window on another monitor, which D3D9 counts as another
// adapter even on the same graphics card. FALSE, the default, releases and recreates the device there, which frees every
// engine resource. TRUE keeps the device and resets it like any resize: D3D9Ex presents a windowed device on any monitor
enum
{
	INTERFACE_DEVICE_CHANGE_NONE = 0,		// No display change handled yet
	INTERFACE_DEVICE_CHANGE_RESET,			// Reset on the adapter it was made on
	INTERFACE_DEVICE_CHANGE_RESET_KEPT,		// Reset, kept across a move to another adapter (InterfaceSetKeepDeviceOnMonitorChange)
	INTERFACE_DEVICE_CHANGE_RECREATED,		// Released and made again on another adapter: resources made on the old one are gone
};
extern INTERFACE_API void	InterfaceSetKeepDeviceOnMonitorChange( BOOL bKeep );
// The kind of the last display change (INTERFACE_DEVICE_CHANGE_*), the adapter the device was made on, and the one the window was on
extern INTERFACE_API int	InterfaceGetLastDeviceChange( int* pnDeviceAdapter, int* pnWindowAdapter );

extern INTERFACE_API int InterfaceGetWindowWidth( void );
extern INTERFACE_API int InterfaceGetWindowHeight( void );

extern INTERFACE_API void InterfaceSetWindowPosition( int nLeft, int nTop );
extern INTERFACE_API int InterfaceGetWindowPositionX( void );
extern INTERFACE_API int InterfaceGetWindowPositionY( void );
extern INTERFACE_API void InterfaceSetWindowSize( BOOL boFullScreen, int nWidth, int nHeight, BOOL boAdjust );
extern INTERFACE_API void InterfaceInitSmall( void );

extern INTERFACE_API void InterfaceSetInitialSmall( BOOL );

extern INTERFACE_API float	InterfaceGetFPS( void );
extern INTERFACE_API void	InterfaceSetMaximumFrontBufferWidth( int nMaxWidth );


extern INTERFACE_API void	InterfaceSetTextureAsCurrent( int nTextureHandle );
extern INTERFACE_API void	InterfaceSetTextureAsCurrentDirect( void* pTexture );


extern uint32		InterfaceColourDarkenLinear( uint32 ulCol, uint32 ulDarkenAmount );
extern uint32		InterfaceColourLightenLinear( uint32 ulCol, uint32 ulLightenAmount );



/**********************************************************
 ***** Secondary font stuff                         *******
 *****											    *******
 **********************************************************/

typedef struct
{
	float	u;
	float	v;
	float	w;
	float	h;

	float	originX;
	float	originY;
	float	advance;

} FONT_UVCHAR;

extern INTERFACE_API BOOL	InterfaceFontLookupChar( int nFontNum, char cChar, FONT_UVCHAR* pOut );
extern INTERFACE_API BOOL	InterfaceFontSetAsCurrentTexture( int nFontNum );
extern INTERFACE_API BOOL	InterfaceFontLoad( int nFontNum, const char* pcImageFileName, const char* pcLayoutFile, uint32 ulFlags );
extern INTERFACE_API BOOL	InterfaceFontIsLoaded( int nFontNum );
extern INTERFACE_API BOOL	InterfaceFontSetFixedOffsets( int nFontNum, int nPosOffsetX, int nPosOffsetY, int nOccupyWidthReduction, int nOccupyHeightReduction );
extern INTERFACE_API void	InterfaceFontFree( int nFontNum );

//-------------------------------------------------------------
// TrueType fonts (opt-in)
//   InterfaceFontLoadTrueType puts a .ttf into a font slot instead of a bitmap font. Its glyphs are
//   rasterised for the real pixel size of the 2D space (InterfaceSetUIScale) and again whenever that
//   changes, so text stays sharp at any UI scale. Layout metrics (advances, line height) are whole 2D
//   units worked out once from the font file, so InterfaceTextGetWidth / GetHeight give the same answer
//   at every scale. Fonts loaded with InterfaceFontLoad are unaffected.
//   Covers bytes 32-126 and 163 (pound), like the bitmap fonts, plus any the fallback bitmap font has.
//   DX9 only: elsewhere it returns FALSE.
//   If the load fails, whatever was in the slot before is left there.
typedef struct
{
	float	fPixelHeight;		// Size: ascent minus descent, in 2D units
	int		nCellHeight;		// Line cell in 2D units. InterfaceTextGetHeight gives this + 1, as with a bitmap font. 0 = from the font
	float	fBaselineY;			// Baseline down from the top of the cell, 2D units. 0 = font centred in the cell
	float	fLetterSpacing;		// Added to every advance before it's rounded to a whole unit (can be negative)
	int		nSpaceAdvance;		// Advance of a space in 2D units. 0 = from the font
	const char*	szFallbackImage;	// A bitmap font (the files InterfaceFontLoad takes) that fills in chars the TrueType font hasn't got,
	const char*	szFallbackLayout;	// such as icons, scaled up to the same cell. NULL for none

} INTERFACE_TRUETYPE_PARAMS;

extern INTERFACE_API BOOL	InterfaceFontLoadTrueType( int nFontNum, const char* szTTFFilename, const INTERFACE_TRUETYPE_PARAMS* pxParams );
extern INTERFACE_API BOOL	InterfaceFontIsTrueType( int nFontNum );
// How far the outlines of a string's chars reach above and below the baseline, in 2D units at normal size,
// from the font file (so the same at every UI scale). FALSE if the slot isn't TrueType or no char has an outline
extern INTERFACE_API BOOL	InterfaceFontGetTrueTypeInkExtent( int nFontNum, const char* szString, float* pfAboveBaseline, float* pfBelowBaseline );

/**********************************************************
 ***** Fancy stuff			                        *******
 *****											    *******
 **********************************************************/

extern INTERFACE_API void	InterfaceSetDrawRegion( int nX, int nY, int nWidth, int nHeight );
extern INTERFACE_API int	InterfaceGetDrawRegionWidth( void );
extern INTERFACE_API int	InterfaceGetDrawRegionHeight( void );

typedef enum
{
	INTF_LINES_ALPHA = 0,
	INTF_TEXTURE_FILTERING,
	INTF_FULLSCREEN,
	INTF_NO_RENDER,
	INTF_TEXTURERECT_LIMIT,
//	INTF_ANISOTROPIC,

} INTF_DRAW_PARAM;

extern INTERFACE_API void	InterfaceSetGlobalParam( INTF_DRAW_PARAM nParam, int nState );

/**********************************************************
 ***** Canvas						                *******
 *****  (never really pursued this yet)			    *******
 **********************************************************/

#ifdef __cplusplus
extern void		CanvasText( int nLayer, float fX, float fY, const char* szText, uint32 ulCol, int nFont = 0, float fMaxWidth = 0.0f, float fScale = 1.0f );
#endif

/**********************************************************
 ***** Odds n ends					                *******
 *****											    *******
 **********************************************************/

extern INTERFACE_API BOOL		InterfaceWaitingForMessageBox( void );

enum
{
	MAX_ANISTROPY,
};

int		InterfaceGetDeviceCaps( int Type );

typedef void(*InterfaceDrawCallback)( void );
typedef int(*InterfaceControllerIconCallback)( int mode, int nActionNum, int nSize );

extern void	InterfaceSetDrawCallback( InterfaceDrawCallback fnOnDrawCallback );
extern void	InterfaceSetControllerIconFunction( InterfaceControllerIconCallback fnControllerIconCallback );

//-----------------------------------------------------------------------------------------------------------------------------------



//-----------------------------------------------------------------------------------------------------------------------------------

//-----------------------------------------------------
//-----------------------------------------------------
//-----   Legacy / Deprecated Stuff
//
//
// The things below should probably be changed or removed 
// ----------------------------------------------------


/**********************************************************
 ***** Interface Secondary Initialisation Functions *******
 *****  For those times when you want to get dirty  *******
 **********************************************************/
#ifdef WINUSERAPI	// Only include this if winuser.h has been previously included
extern INTERFACE_API HWND				InterfaceGetWindow( void );
extern INTERFACE_API void				InterfaceSetWindow( HWND hwndMain );
#endif


//-----------------------------------------------------------------------------------------------------------------------------------

extern INTERFACE_API void	InterfaceSetVRMode( BOOL bVRModeActive );

/*******************************************************
 ************	   Jpeg  Functions     *****************
 **													  **
 **   For loading and displaying Jpeg image files     **
 *******************************************************/
extern INTERFACE_API void	ShowJpeg ( int nX, int nY, int nWidth, int nHeight, int nFlags );
extern INTERFACE_API void	LoadJpeg ( const char* szFilename );
extern INTERFACE_API void	FreeJpeg ( void );

extern INTERFACE_API void	ShowJpegCentered( int nX, int nY, int nWidth, int nHeight, int nFlags );
extern INTERFACE_API void	JpegGetDrawPoint( int* pnX, int *pnY );
extern INTERFACE_API void	ClearBufferedJpegs( void );


#ifndef SERVER
extern void		PanicImpl( const char* szErrorString );

// Optional extra line for every PanicImpl dialog (e.g. who launched the process), shown under the message. NULL or ""
// for none, the default. The text is copied.
extern void		InterfaceSetPanicContext( const char* szContext );

#define		PANIC_IF(a,b)		if( a ) PanicImpl( b );
#endif


/********************************************************
 ************** Other Functions  ************************
 **													   **
 ** Various old misc stuff that probably should be	   **
 **  avoided										   **
 ********************************************************/
extern INTERFACE_API void InterfaceTextureLoadError( int nRet, const char* szFilename );
extern INTERFACE_API int GetStringWidth( const char* pcString, int nFont );
extern INTERFACE_API int GetStringHeight( const char* pcString, int nFont );
extern INTERFACE_API void InterfaceEnableTextureFiltering( BOOL bFlag );


// Old version of the texture overlay sys that used explicit references to direct3d textures
#ifdef DIRECT3D_VERSION
extern INTERFACE_API int	CreateTexturedOverlay( LPDIRECT3DTEXTURE9 );
extern INTERFACE_API IDirect3DTexture9* InterfaceLoadTextureDX( const char* szFilename, int, int , BOOL );
#endif


#ifdef OLD_FUNCTION_COMPAT
#define		AddFontString(a,b,c,d)					InterfaceText( 0,a,b,c,d, 0 )
#define		AddBox(a,b,c,d)							InterfaceOutlineBox( 0,a,b,c,d, 0xC0000000 )
#define		AddFontStringRight(a,b,c,d)				InterfaceTextRight(0,a,b,c,d,0)
#define		AddFontStringCenter(a,b,c,d,e)			InterfaceTextCenter(0,b,c,a,d,e,0)
#define		AddFontStringCenterLayer(a,b,c,d,e,f)	InterfaceTextCenter(f,b,c,a,d,e,0)
#define		AddFontStringLayer(a,b,c,d,e)			InterfaceText( e,a,b,c,d, 0 )
#endif

//-----------------------------------------------------------
enum // Preset colour enums for font draw
{
	COL_SYS_SPECIAL = 1,
	COL_PLAYER_ANNOUNCE,
	COL_TEAM,
	COL_PUBLIC,
	COL_PRIVATE,
	COL_SYSOP,
	COL_SERVER_MESSAGE,
	COL_SERVER_MESSAGE_2,
	COL_WARNING,
	COL_PLAYER_LABEL,
	COL_PLAYER_LIST,
	COL_FONT_BLACK,
	COL_COMMS_SPECIAL,
	COL_SYS_SPECIAL_FADED,
	COL_COMMS_SPECIAL_TRANS,
	COL_PLAYER_LIST_FADED,
	COL_DISABLED,
	COL_TRANSACTION,
	COL_WHITE,
	COL_SYSMESSAGE_GOOD,
	COL_CHAT,
	COL_CHAT2,
	COL_BARTER,
	COL_PUBLIC_DROP_SHADOW,
	COL_CHATGROUP_DROP_SHADOW,
	COL_SYSMSG_DROP_SHADOW,
	COL_FONT2,
	COL_F2_COMMS_SPECIAL,
	COL_F2_SYS_SPECIAL,
	COL_F2_WHITE,
	COL_F2_PUBLIC,
	COL_F2_BLACK,
	COL_F2_CARDSRED,
	COL_F2_SPARE2,
	COL_F2_SPARE3,
	COL_F2_SPARE4,
	COL_F2_SPARE5,
	COL_F2_SPARE6,
	COL_FONT3,
	COL_F3_COMMS_SPECIAL,
	COL_F3_SYS_SPECIAL,
	COL_F3_WHITE,
	COL_F3_PUBLIC,
	COL_F3_BLACK,
	COL_F3_TEAM,
	COL_F3_INFO1,
	COL_F3_INFO2,
	COL_F3_INFO3,
	COL_F3_WARNING,
	COL_F3_SPARE2,
	COL_F3_SPARE3,
	COL_FONT4,
	COL_F4_COMMS_SPECIAL,
	COL_F4_SYS_SPECIAL,
	COL_F4_WHITE,
	COL_F4_PUBLIC,
	COL_F4_BLACK,
	COL_F4_TEAM,
	COL_F4_INFO1,
	COL_F4_INFO2,
	COL_F4_INFO3,
	COL_F4_WARNING,
};
//-------------

#ifdef __cplusplus
}
#endif

#ifdef DIRECT3D_VERSION		// Only include this if directX has been previously included
#include "../LibCode/Interface/DirectX/InterfaceTypesDX.h"

#ifdef __cplusplus
extern "C"				// All interfaces use a C-linkage
{
#endif


//extern INTERFACE_API LPGRAPHICSDEVICE	InterfaceInitD3D( BOOL boMinRenderPageSize );		// replaced by InterfaceInitDisplayDevice
extern INTERFACE_API LPGRAPHICSDEVICE	InterfaceGetD3DDevice( void );
extern INTERFACE_API LPGRAPHICS		InterfaceGetD3D( void );
extern void	InterfaceGetLastUsedD3DPP( D3DPRESENT_PARAMETERS* pPP );

#ifdef __cplusplus
}
#endif

#endif		// ifdef DIRECT3D_VERSION

class InterfaceInstance;

extern InterfaceInstance* 		InterfaceInstanceMain();


/*
 **********************************************
 **                                          **
 ** You are welcome to distribute, use,      **
 ** abuse, tinker with, criticise, point &   **
 ** laugh at anything to do with this        **
 ** library. 
 **                                          **
 ** Feedback, comments, etc etc to..         **
 **   OldAntelopes on github				 **
 **                                          **
 **********************************************
*/
#endif
