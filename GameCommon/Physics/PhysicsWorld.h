#ifndef GAMECOMMON_PHYSICS_WORLD_H
#define GAMECOMMON_PHYSICS_WORLD_H

#ifdef __cplusplus
extern "C"
{
#endif

enum
{
	COLLISION_FILTER_LANDSCAPE = 0x1,
	COLLISION_FILTER_STATIC_OBJECT = 0x2,
	COLLISION_FILTER_LOCAL_VEHICLE = 0x4,
	COLLISION_FILTER_REMOTE_VEHICLE = 0x8,
	COLLISION_FILTER_REMOTE_PREDICTION_VEHICLE = 0x10,
	COLLISION_FILTER_WEAPON_RAY = 0x20,
	COLLISION_FILTER_PHYSICS_OBJECTS = 0x40,
	COLLISION_FILTER_GROUND_PATCH = 0x80,		// PhysicsObjectAddGroundPatch: touches only the local vehicle's chassis
};


extern BOOL		PhysicsWorldIsEnabled( void );
extern int		PhysicsWorldGetGeneration( void );		// 0 before the first PhysicsWorldInit, +1 each one after
extern void		PhysicsWorldSetEnabled( BOOL bFlag );

extern void		PhysicsWorldInit( void );

extern void		PhysicsWorldUpdate( float fDelta );

extern void		PhysicsWorldRender( void );

extern BOOL		PhysicsWorldRayTest( const VECT* pxRayStart, const VECT* pxRayEnd, VECT* pxCollisionPoint );


extern void		PhysicsWorldShutdown( void );

extern void		PhysicsWorldEnableDebugRender( BOOL bFlag );
extern BOOL		PhysicsWorldIsDebugRenderEnabled( void );

#ifdef __cplusplus
}
#endif

#endif
