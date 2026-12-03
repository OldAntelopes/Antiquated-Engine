#ifndef GAMECOMMON_PHYSICS_SCENE_H
#define GAMECOMMON_PHYSICS_SCENE_H

//----------------------------------------------------------------------
// PhysicsScene
//   Small self-contained Bullet worlds, each with its own gravity and
//   fixed step, made and stepped by the caller. Separate from
//   PhysicsWorld (the one global world the vehicles use), which this
//   doesn't touch. Made for The Universal's Catapults (a castle of
//   mortared bricks), but nothing in it is game-specific.
//
//   - Scenes and bodies are int handles; NOTFOUND means none.
//   - Bodies are numbered 0, 1, 2... in the order they're added, so a
//     caller's own array index can be the body handle.
//   - A static body (mass 0 to Bullet) can later be made dynamic with
//     PhysicsSceneSetDynamic, up to the scene's cap on dynamic bodies.
//   - Contacts and their impulses are those of the most recent step,
//     so step one at a time when they matter.
//   - A scene is deterministic for the same inputs in the same build:
//     same bodies in the same order, same steps, same result.
//----------------------------------------------------------------------

#ifdef __cplusplus
extern "C"
{
#endif

typedef int		PHYSICS_SCENE;

enum
{
	PHYSICS_SCENE_SHAPE_BOX = 0,
	PHYSICS_SCENE_SHAPE_SPHERE = 1,
};

typedef struct
{
	int		nShape;				// PHYSICS_SCENE_SHAPE_*
	VECT	xPos;				// centre
	float	afQuat[4];			// orientation x,y,z,w (0,0,0,1 is unrotated; all zero is taken as unrotated)
	VECT	xHalfExtents;		// box
	float	fRadius;			// sphere
	float	fMass;				// mass when dynamic (kg); a static body keeps it for PhysicsSceneSetDynamic
	BOOL	bDynamic;			// start dynamic (counts against the cap) rather than static
	float	fFriction;			// 0 takes Bullet's default (0.5)
	float	fRestitution;		// 0 to 1
	float	fRollingFriction;	// 0 for none; a sphere wants some so it stops rolling
	float	fLinearDamping;
	float	fAngularDamping;
	VECT	xLinearVel;			// starting velocity, for a body that starts dynamic
	VECT	xAngularVel;
	BOOL	bNoSleep;			// never goes to sleep
} PHYSICS_SCENE_BODY_DESC;

typedef struct
{
	int		nBodyA;				// lower body handle; NOTFOUND never appears here
	int		nBodyB;
	float	fImpulse;			// sum of the impulses applied at this pair's contact points in the last step (N s)
	VECT	xPoint;				// the contact point that took the most impulse (on B)
	VECT	xNormal;			// its normal, pointing from B towards A
} PHYSICS_SCENE_CONTACT;

extern void				PhysicsSceneBodyDescInit( PHYSICS_SCENE_BODY_DESC* pxDesc );

extern PHYSICS_SCENE	PhysicsSceneCreate( const VECT* pxGravity, float fFixedStep, int nMaxBodies );
extern void				PhysicsSceneFree( PHYSICS_SCENE hScene );

extern void				PhysicsSceneSetDynamicCap( PHYSICS_SCENE hScene, int nMaxDynamic );		// default: no cap
extern int				PhysicsSceneGetNumDynamic( PHYSICS_SCENE hScene );
extern void				PhysicsSceneSetSleepThresholds( PHYSICS_SCENE hScene, float fLinear, float fAngular );	// for bodies made after; Bullet's own are 0.8, 1.0

extern int				PhysicsSceneAddBody( PHYSICS_SCENE hScene, const PHYSICS_SCENE_BODY_DESC* pxDesc );
extern int				PhysicsSceneGetNumBodies( PHYSICS_SCENE hScene );

// Static to dynamic (breaking a brick's mortar). FALSE if the cap is reached or the body's mass is 0; TRUE if already dynamic
extern BOOL				PhysicsSceneSetDynamic( PHYSICS_SCENE hScene, int nBody );
extern BOOL				PhysicsSceneIsDynamic( PHYSICS_SCENE hScene, int nBody );
// Dynamic to static, frozen where it is now (it keeps its mass for a later PhysicsSceneSetDynamic). TRUE if it's now static
extern BOOL				PhysicsSceneSetStatic( PHYSICS_SCENE hScene, int nBody );
extern BOOL				PhysicsSceneIsAsleep( PHYSICS_SCENE hScene, int nBody );		// a static body counts as asleep
extern int				PhysicsSceneGetNumAwake( PHYSICS_SCENE hScene );				// dynamic bodies not asleep

extern void				PhysicsSceneSetVelocity( PHYSICS_SCENE hScene, int nBody, const VECT* pxLinear, const VECT* pxAngular );	// either may be NULL
extern void				PhysicsSceneGetVelocity( PHYSICS_SCENE hScene, int nBody, VECT* pxLinear, VECT* pxAngular );
extern void				PhysicsSceneGetTransform( PHYSICS_SCENE hScene, int nBody, VECT* pxPos, float* pfQuat );	// pfQuat: 4 floats x,y,z,w, or NULL
extern void				PhysicsSceneGetMatrix( PHYSICS_SCENE hScene, int nBody, float* pfMatrix );		// 16 floats, row-major with the position in 12-14 (D3DX's layout)

extern void				PhysicsSceneStep( PHYSICS_SCENE hScene, int nSteps );
extern int				PhysicsSceneGetStepCount( PHYSICS_SCENE hScene );

// The last step's touching pairs (with any impulse), at most nMax; returns how many were written
extern int				PhysicsSceneGetContacts( PHYSICS_SCENE hScene, PHYSICS_SCENE_CONTACT* pxOut, int nMax );

#ifdef __cplusplus
}
#endif

#endif
