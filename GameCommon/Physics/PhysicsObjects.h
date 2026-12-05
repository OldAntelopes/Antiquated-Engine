#ifndef PHYSICS_OBJECTS_H
#define PHYSICS_OBJECTS_H

#include "Engine.h"

#ifdef __cplusplus
extern "C"
{
#endif


//-------------------------------------------------

extern int		PhysicsObjectAddPrimitive( int type, const VECT* pxPos, const VECT* pxRot, const VECT* pxSize, float fMass, float fLinearFriction );

extern int		PhysicsObjectAddMesh( int nModelHandle, VECT* pxPos, VECT* pxRot, float fMass );

extern int		PhysicsObjectAddConvexHull( VECT* pxPointsList, int nNumPoints, float fMass );

// A static, concave triangle mesh of a model as placed in the world: its collision sub-model if it has one (else the
// drawn mesh), turned fZRot radians about z. For buildings and scenery a vehicle drives over, into and through
// (ramps, arches). NOTFOUND if there's no physics world or the model has no triangles
extern int		PhysicsObjectAddStaticModelMesh( int nModelHandle, const VECT* pxPos, float fZRot );

// A static box that vehicles collide with (scenery: walls, fences). pxCentre is its middle, pxSize its full size
// before it's turned fZRot radians about z
extern int		PhysicsObjectAddStaticBox( const VECT* pxCentre, const VECT* pxSize, float fZRot );

// What the ground is made of where a model's faces say (ATMFormat.md, chunk 0x22). The same numbers in every app
enum
{
	PHYSICS_SURFACE_UNSAID = 0,
	PHYSICS_SURFACE_TARMAC,
	PHYSICS_SURFACE_KERB,
	PHYSICS_SURFACE_GRASS,
	PHYSICS_SURFACE_GRAVEL,
	PHYSICS_SURFACE_SAND,
	PHYSICS_SURFACE_DIRT,
	PHYSICS_SURFACE_CONCRETE,
	PHYSICS_SURFACE_SNOW,
	PHYSICS_SURFACE_ICE,
	PHYSICS_SURFACE_WATER,
	PHYSICS_NUM_SURFACES
};

// The surface of the nearest landscape or static model face on the line from fAbove over pxPos to fBelow under it: a
// PHYSICS_SURFACE_ value from a PhysicsObjectAddStaticModelMesh model whose materials say (0 for the landscape and every other
// face), or -1 if the line hits nothing. One ray
extern int		PhysicsWorldGetSurfaceBelow( const VECT* pxPos, float fAbove, float fBelow );

//----------------------------------------------------------

extern void		PhysicsObjectRemove( int hPhysicsObject );

// A static patch of ground as a grid of heights: nVertsX by nVertsY points fSpacing apart, the first at (fOriginX, fOriginY),
// pfHeights row by row (x varies fastest). It's in its own group (COLLISION_FILTER_GROUND_PATCH) and touches only the local
// vehicle's chassis and wheel rays: not other vehicles, physics objects or weapon rays. For an app whose drawn ground
// differs from the landscape's triangles near the camera: a patch of the drawn ground under the car, with the chassis taken
// off the landscape (PhysicsVehicle::SetChassisLandscapeCollision). NOTFOUND if there's no physics world or the grid is too small
extern int		PhysicsObjectAddGroundPatch( int nVertsX, int nVertsY, const float* pfHeights, float fOriginX, float fOriginY, float fSpacing );

// Takes an object out of the world and frees it and everything it owns (PhysicsObjectRemove leaves it allocated).
// Only for an object made in the current physics world (PhysicsWorldGetGeneration): after a re-init, forget the handle
extern void		PhysicsObjectDelete( int hPhysicsObject );

//----------------------------------------------------------

extern void		PhysicsBeginLoadCachedLandscape(  const char* szFilename );
extern void		PhysicsBeginGenerateLandscapeBVH( int nHeightfieldWidth, int nHeightfieldHeight, float* pfHeightfield, float fGridScale, float fHeightScale, const char* szFilename );
extern BOOL		PhysicsLandscapeGenerationInProgress( void );
extern BOOL		PhysicsLandscapeGenerationComplete( void );
extern void		PhysicsLandscapeGenerationCancel( void );
extern BOOL		PhysicsLandscapeCacheLoadDidError( void );

//----------------------------------------------------------

extern int		PhysicsObjectAddHeightfield( int nHeightfieldWidth, int nHeightfieldHeight, float* pfHeightfield, float fGridScale, float fHeightScale );


#ifdef __cplusplus
}
#endif


#ifdef __cplusplus

class PhysicsObjectTransform
{
public:
	VECT				mxPosition;
	ENGINEQUATERNION	mxQuatRotation;
};

extern BOOL		PhysicsObjectGetTransform( int hPhysicsObject, PhysicsObjectTransform* pxOut );
extern BOOL		PhysicsObjectGetLinearVelocity( int hPhysicsObject, VECT* pxOut );

extern BOOL		PhysicsObjectSetVelocity( int hPhysicsObject, const VECT* pxVel );

extern BOOL		PhysicsObjectOverridePositionAndOrientation( int hPhysicsObject, const VECT* pxPos, const ENGINEQUATERNION* pxOrientation );

extern BOOL		PhysicsObjectApplyLinearForce( int hPhysicsObject, const VECT* pxForce );
extern BOOL		PhysicsObjectApplyAngularForce( int hPhysicsObject, const VECT* pxForce );

// A box standing in for a vehicle simulated somewhere else (another player's car, placed from network messages). It
// touches only the local vehicle's chassis: not its wheel rays, the landscape, scenery or other physics objects. It's
// dynamic with no gravity and no turning of its own, and PhysicsObjectDriveProxy steers it to where it should be each
// frame, so a contact shares momentum as two real bodies of these masses would and the box is pushed off its place
// for a moment, rather than being an unstoppable moving wall. pxSize is its full size; fMass in kg
extern int		PhysicsObjectAddVehicleProxyBox( const VECT* pxSize, float fMass, float fRestitution, float fFriction );
// Each frame before the step: turns the proxy to pxQuat and sets its velocity to pxTargetVel plus the gap to pxTargetPos
// closed over fFollowTime seconds, the correction capped at fMaxCorrectSpeed m/s. Further off than fSnapDist it jumps
// there. pxTargetPos is the box's centre
extern BOOL		PhysicsObjectDriveProxy( int hPhysicsObject, const VECT* pxTargetPos, const ENGINEQUATERNION* pxQuat, const VECT* pxTargetVel,
										 float fFollowTime, float fMaxCorrectSpeed, float fSnapDist );
// FALSE: the object stays in the world but nothing bounces off it (Bullet's CF_NO_CONTACT_RESPONSE)
extern BOOL		PhysicsObjectSetContactResponse( int hPhysicsObject, BOOL bOn );

#endif
#endif
