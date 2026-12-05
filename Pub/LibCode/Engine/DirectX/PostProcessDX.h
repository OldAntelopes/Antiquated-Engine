#ifndef ENGINE_POST_PROCESS_DX_H
#define ENGINE_POST_PROCESS_DX_H


#ifdef __cplusplus
extern "C"
{
#endif

extern void		EnginePostProcessSetEnabled( BOOL bFlag );
extern void		EnginePostProcessSetTestMode( BOOL bFlag );

extern BOOL		EnginePostProcessStartScene( uint32 ulBackgroundCol );
extern void		EnginePostProcessEndScene( void );


extern BOOL		EnginePostProcessInitGraphics( void );
extern void		EnginePostProcessFreeGraphics( void );

extern void		EnginePostProcessSetValue( const char* szName, float fValue );

extern void		EnginePostProcessGrabScreen( int hDestTexture );

// How the last full blur ("FULLBLUR") was drawn
enum
{
	ENGINE_POSTPROCESS_FULLBLUR_NOT_DRAWN = 0,		// None drawn yet
	ENGINE_POSTPROCESS_FULLBLUR_SINGLE_PASS,
	ENGINE_POSTPROCESS_FULLBLUR_TWO_PASS,			// ("FULLBLURTWOPASS")
	ENGINE_POSTPROCESS_FULLBLUR_UNAVAILABLE,		// The blur's shader didn't load: the scene was drawn unblurred
};
extern int		EnginePostProcessGetFullBlurState( void );


#ifdef __cplusplus
}
#endif

#endif