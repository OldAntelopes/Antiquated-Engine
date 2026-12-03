//----------------------------------------------------------------------
// PhysicsScene
//   Small self-contained Bullet worlds made and stepped by the caller.
//   See PhysicsScene.h. Doesn't touch PhysicsWorld's global world.
//----------------------------------------------------------------------

#include "StandardDef.h"

#include <btBulletDynamicsCommon.h>

#include "PhysicsScene.h"

#define		PHYSICS_SCENE_MAX_SCENES		8

class PhysicsSceneData
{
public:
	PhysicsSceneData()
	{
		mpCollisionConfig = NULL;
		mpDispatcher = NULL;
		mpBroadphase = NULL;
		mpSolver = NULL;
		mpWorld = NULL;
		mppBodies = NULL;
		mpfMass = NULL;
		mnNumBodies = 0;
		mnMaxBodies = 0;
		mnNumDynamic = 0;
		mnMaxDynamic = 0x7FFFFFFF;
		mfFixedStep = 1.0f / 60.0f;
		mnStepCount = 0;
		mfSleepLinear = 0.8f;
		mfSleepAngular = 1.0f;
	}

	btDefaultCollisionConfiguration*		mpCollisionConfig;
	btCollisionDispatcher*					mpDispatcher;
	btBroadphaseInterface*					mpBroadphase;
	btSequentialImpulseConstraintSolver*	mpSolver;
	btDiscreteDynamicsWorld*				mpWorld;

	btRigidBody**		mppBodies;
	float*				mpfMass;
	int					mnNumBodies;
	int					mnMaxBodies;
	int					mnNumDynamic;
	int					mnMaxDynamic;
	float				mfFixedStep;
	int					mnStepCount;
	float				mfSleepLinear;
	float				mfSleepAngular;
};

static PhysicsSceneData*		mspScenes[PHYSICS_SCENE_MAX_SCENES] = { NULL };

//----------------------------------------------------------------------
// PhysicsSceneGet
//----------------------------------------------------------------------
static PhysicsSceneData*		PhysicsSceneGet( PHYSICS_SCENE hScene )
{
	if ( ( hScene < 0 ) ||
		 ( hScene >= PHYSICS_SCENE_MAX_SCENES ) )
	{
		return( NULL );
	}
	return( mspScenes[hScene] );
}

//----------------------------------------------------------------------
// PhysicsSceneGetBody
//----------------------------------------------------------------------
static btRigidBody*		PhysicsSceneGetBody( PHYSICS_SCENE hScene, int nBody )
{
PhysicsSceneData*		pScene = PhysicsSceneGet( hScene );

	if ( ( pScene == NULL ) ||
		 ( nBody < 0 ) ||
		 ( nBody >= pScene->mnNumBodies ) )
	{
		return( NULL );
	}
	return( pScene->mppBodies[nBody] );
}

//----------------------------------------------------------------------
// PhysicsSceneBodyDescInit
//   Fills a body description with sensible defaults: a static unit box at the origin
//----------------------------------------------------------------------
void		PhysicsSceneBodyDescInit( PHYSICS_SCENE_BODY_DESC* pxDesc )
{
	memset( pxDesc, 0, sizeof( PHYSICS_SCENE_BODY_DESC ) );
	pxDesc->nShape = PHYSICS_SCENE_SHAPE_BOX;
	pxDesc->afQuat[3] = 1.0f;
	pxDesc->xHalfExtents.x = 0.5f;
	pxDesc->xHalfExtents.y = 0.5f;
	pxDesc->xHalfExtents.z = 0.5f;
	pxDesc->fRadius = 0.5f;
	pxDesc->fMass = 1.0f;
	pxDesc->fFriction = 0.5f;
}

//----------------------------------------------------------------------
// PhysicsSceneCreate
//   Returns NOTFOUND if every scene slot is in use
//----------------------------------------------------------------------
PHYSICS_SCENE	PhysicsSceneCreate( const VECT* pxGravity, float fFixedStep, int nMaxBodies )
{
PhysicsSceneData*		pScene;
int						nLoop;

	if ( nMaxBodies <= 0 )
	{
		return( NOTFOUND );
	}

	for ( nLoop = 0; nLoop < PHYSICS_SCENE_MAX_SCENES; nLoop++ )
	{
		if ( mspScenes[nLoop] == NULL )
		{
			break;
		}
	}
	if ( nLoop == PHYSICS_SCENE_MAX_SCENES )
	{
		return( NOTFOUND );
	}

	pScene = new PhysicsSceneData;
	pScene->mpCollisionConfig = new btDefaultCollisionConfiguration();
	pScene->mpDispatcher = new btCollisionDispatcher( pScene->mpCollisionConfig );
	pScene->mpBroadphase = new btDbvtBroadphase();
	pScene->mpSolver = new btSequentialImpulseConstraintSolver();
	pScene->mpWorld = new btDiscreteDynamicsWorld( pScene->mpDispatcher, pScene->mpBroadphase, pScene->mpSolver, pScene->mpCollisionConfig );
	pScene->mpWorld->setGravity( btVector3( pxGravity->x, pxGravity->y, pxGravity->z ) );

	pScene->mnMaxBodies = nMaxBodies;
	pScene->mppBodies = new btRigidBody*[nMaxBodies];
	pScene->mpfMass = new float[nMaxBodies];
	if ( fFixedStep > 0.0f )
	{
		pScene->mfFixedStep = fFixedStep;
	}

	mspScenes[nLoop] = pScene;
	return( nLoop );
}

//----------------------------------------------------------------------
// PhysicsSceneFree
//----------------------------------------------------------------------
void		PhysicsSceneFree( PHYSICS_SCENE hScene )
{
PhysicsSceneData*		pScene = PhysicsSceneGet( hScene );
int						nLoop;

	if ( pScene == NULL )
	{
		return;
	}

	for ( nLoop = pScene->mnNumBodies - 1; nLoop >= 0; nLoop-- )
	{
	btRigidBody*		pBody = pScene->mppBodies[nLoop];

		pScene->mpWorld->removeRigidBody( pBody );
		delete pBody->getCollisionShape();
		delete pBody;
	}

	delete pScene->mpWorld;
	delete pScene->mpSolver;
	delete pScene->mpBroadphase;
	delete pScene->mpDispatcher;
	delete pScene->mpCollisionConfig;
	delete [] pScene->mppBodies;
	delete [] pScene->mpfMass;
	delete pScene;
	mspScenes[hScene] = NULL;
}

//----------------------------------------------------------------------
// PhysicsSceneSetDynamicCap
//----------------------------------------------------------------------
void		PhysicsSceneSetDynamicCap( PHYSICS_SCENE hScene, int nMaxDynamic )
{
PhysicsSceneData*		pScene = PhysicsSceneGet( hScene );

	if ( pScene )
	{
		pScene->mnMaxDynamic = ( nMaxDynamic < 0 ) ? 0x7FFFFFFF : nMaxDynamic;
	}
}

//----------------------------------------------------------------------
// PhysicsSceneGetNumDynamic
//----------------------------------------------------------------------
int		PhysicsSceneGetNumDynamic( PHYSICS_SCENE hScene )
{
PhysicsSceneData*		pScene = PhysicsSceneGet( hScene );

	return( pScene ? pScene->mnNumDynamic : 0 );
}

//----------------------------------------------------------------------
// PhysicsSceneSetSleepThresholds
//----------------------------------------------------------------------
void		PhysicsSceneSetSleepThresholds( PHYSICS_SCENE hScene, float fLinear, float fAngular )
{
PhysicsSceneData*		pScene = PhysicsSceneGet( hScene );

	if ( pScene )
	{
		pScene->mfSleepLinear = fLinear;
		pScene->mfSleepAngular = fAngular;
	}
}

//----------------------------------------------------------------------
// PhysicsSceneAddBody
//   Returns the body's handle (0, 1, 2... in the order added), or NOTFOUND if the scene is full
//   or a dynamic body would go past the cap
//----------------------------------------------------------------------
int		PhysicsSceneAddBody( PHYSICS_SCENE hScene, const PHYSICS_SCENE_BODY_DESC* pxDesc )
{
PhysicsSceneData*		pScene = PhysicsSceneGet( hScene );
btCollisionShape*		pShape;
btRigidBody*			pBody;
btTransform				xTransform;
btVector3				xInertia( 0.0f, 0.0f, 0.0f );
btQuaternion			xQuat( 0.0f, 0.0f, 0.0f, 1.0f );
float					fMass;
int						nBody;

	if ( ( pScene == NULL ) ||
		 ( pScene->mnNumBodies >= pScene->mnMaxBodies ) )
	{
		return( NOTFOUND );
	}
	if ( ( pxDesc->bDynamic ) &&
		 ( pScene->mnNumDynamic >= pScene->mnMaxDynamic ) )
	{
		return( NOTFOUND );
	}

	if ( pxDesc->nShape == PHYSICS_SCENE_SHAPE_SPHERE )
	{
		pShape = new btSphereShape( pxDesc->fRadius );
	}
	else
	{
		pShape = new btBoxShape( btVector3( pxDesc->xHalfExtents.x, pxDesc->xHalfExtents.y, pxDesc->xHalfExtents.z ) );
	}

	if ( ( pxDesc->afQuat[0] != 0.0f ) ||
		 ( pxDesc->afQuat[1] != 0.0f ) ||
		 ( pxDesc->afQuat[2] != 0.0f ) ||
		 ( pxDesc->afQuat[3] != 0.0f ) )
	{
		xQuat = btQuaternion( pxDesc->afQuat[0], pxDesc->afQuat[1], pxDesc->afQuat[2], pxDesc->afQuat[3] );
		xQuat.normalize();
	}
	xTransform.setIdentity();
	xTransform.setRotation( xQuat );
	xTransform.setOrigin( btVector3( pxDesc->xPos.x, pxDesc->xPos.y, pxDesc->xPos.z ) );

	fMass = 0.0f;
	if ( pxDesc->bDynamic )
	{
		fMass = pxDesc->fMass;
		pShape->calculateLocalInertia( fMass, xInertia );
	}

	btRigidBody::btRigidBodyConstructionInfo	xInfo( fMass, NULL, pShape, xInertia );

	xInfo.m_startWorldTransform = xTransform;
	xInfo.m_friction = pxDesc->fFriction;
	xInfo.m_restitution = pxDesc->fRestitution;
	xInfo.m_rollingFriction = pxDesc->fRollingFriction;
	xInfo.m_linearDamping = pxDesc->fLinearDamping;
	xInfo.m_angularDamping = pxDesc->fAngularDamping;
	xInfo.m_linearSleepingThreshold = pScene->mfSleepLinear;
	xInfo.m_angularSleepingThreshold = pScene->mfSleepAngular;
	pBody = new btRigidBody( xInfo );

	nBody = pScene->mnNumBodies;
	pBody->setUserIndex( nBody );
	if ( pxDesc->bNoSleep )
	{
		pBody->setActivationState( DISABLE_DEACTIVATION );
	}
	pScene->mpWorld->addRigidBody( pBody );

	if ( pxDesc->bDynamic )
	{
		pBody->setLinearVelocity( btVector3( pxDesc->xLinearVel.x, pxDesc->xLinearVel.y, pxDesc->xLinearVel.z ) );
		pBody->setAngularVelocity( btVector3( pxDesc->xAngularVel.x, pxDesc->xAngularVel.y, pxDesc->xAngularVel.z ) );
		pScene->mnNumDynamic++;
	}

	pScene->mppBodies[nBody] = pBody;
	pScene->mpfMass[nBody] = pxDesc->fMass;
	pScene->mnNumBodies++;
	return( nBody );
}

//----------------------------------------------------------------------
// PhysicsSceneGetNumBodies
//----------------------------------------------------------------------
int		PhysicsSceneGetNumBodies( PHYSICS_SCENE hScene )
{
PhysicsSceneData*		pScene = PhysicsSceneGet( hScene );

	return( pScene ? pScene->mnNumBodies : 0 );
}

//----------------------------------------------------------------------
// PhysicsSceneSetDynamic
//   Turns a static body into a dynamic one with the mass it was given, at rest.
//   FALSE if the scene's dynamic cap is reached or its mass is 0
//----------------------------------------------------------------------
BOOL		PhysicsSceneSetDynamic( PHYSICS_SCENE hScene, int nBody )
{
PhysicsSceneData*		pScene = PhysicsSceneGet( hScene );
btRigidBody*			pBody = PhysicsSceneGetBody( hScene, nBody );
btVector3				xInertia( 0.0f, 0.0f, 0.0f );
float					fMass;

	if ( pBody == NULL )
	{
		return( FALSE );
	}
	if ( !pBody->isStaticObject() )
	{
		return( TRUE );
	}
	fMass = pScene->mpfMass[nBody];
	if ( ( fMass <= 0.0f ) ||
		 ( pScene->mnNumDynamic >= pScene->mnMaxDynamic ) )
	{
		return( FALSE );
	}

	// Out of the world and back in, so the broadphase files it with the moving bodies
	pScene->mpWorld->removeRigidBody( pBody );
	pBody->getCollisionShape()->calculateLocalInertia( fMass, xInertia );
	pBody->setMassProps( fMass, xInertia );
	pBody->updateInertiaTensor();
	pBody->setLinearVelocity( btVector3( 0.0f, 0.0f, 0.0f ) );
	pBody->setAngularVelocity( btVector3( 0.0f, 0.0f, 0.0f ) );
	pScene->mpWorld->addRigidBody( pBody );
	if ( pBody->getActivationState() != DISABLE_DEACTIVATION )
	{
		pBody->forceActivationState( ACTIVE_TAG );
	}
	pBody->setDeactivationTime( 0.0f );
	pScene->mnNumDynamic++;
	return( TRUE );
}

//----------------------------------------------------------------------
// PhysicsSceneSetStatic
//   Freezes a dynamic body where it is, as a static one
//----------------------------------------------------------------------
BOOL		PhysicsSceneSetStatic( PHYSICS_SCENE hScene, int nBody )
{
PhysicsSceneData*		pScene = PhysicsSceneGet( hScene );
btRigidBody*			pBody = PhysicsSceneGetBody( hScene, nBody );

	if ( pBody == NULL )
	{
		return( FALSE );
	}
	if ( pBody->isStaticObject() )
	{
		return( TRUE );
	}
	pScene->mpWorld->removeRigidBody( pBody );
	pBody->setLinearVelocity( btVector3( 0.0f, 0.0f, 0.0f ) );
	pBody->setAngularVelocity( btVector3( 0.0f, 0.0f, 0.0f ) );
	pBody->setMassProps( 0.0f, btVector3( 0.0f, 0.0f, 0.0f ) );
	pBody->updateInertiaTensor();
	pScene->mpWorld->addRigidBody( pBody );
	pScene->mnNumDynamic--;
	return( TRUE );
}

//----------------------------------------------------------------------
// PhysicsSceneIsDynamic
//----------------------------------------------------------------------
BOOL		PhysicsSceneIsDynamic( PHYSICS_SCENE hScene, int nBody )
{
btRigidBody*		pBody = PhysicsSceneGetBody( hScene, nBody );

	return( ( pBody != NULL ) && ( !pBody->isStaticObject() ) );
}

//----------------------------------------------------------------------
// PhysicsSceneIsAsleep
//----------------------------------------------------------------------
BOOL		PhysicsSceneIsAsleep( PHYSICS_SCENE hScene, int nBody )
{
btRigidBody*		pBody = PhysicsSceneGetBody( hScene, nBody );

	if ( ( pBody == NULL ) ||
		 ( pBody->isStaticObject() ) )
	{
		return( TRUE );
	}
	return( !pBody->isActive() );
}

//----------------------------------------------------------------------
// PhysicsSceneGetNumAwake
//----------------------------------------------------------------------
int		PhysicsSceneGetNumAwake( PHYSICS_SCENE hScene )
{
PhysicsSceneData*		pScene = PhysicsSceneGet( hScene );
int						nLoop;
int						nAwake = 0;

	if ( pScene == NULL )
	{
		return( 0 );
	}
	for ( nLoop = 0; nLoop < pScene->mnNumBodies; nLoop++ )
	{
	btRigidBody*		pBody = pScene->mppBodies[nLoop];

		if ( ( !pBody->isStaticObject() ) &&
			 ( pBody->isActive() ) )
		{
			nAwake++;
		}
	}
	return( nAwake );
}

//----------------------------------------------------------------------
// PhysicsSceneSetVelocity
//----------------------------------------------------------------------
void		PhysicsSceneSetVelocity( PHYSICS_SCENE hScene, int nBody, const VECT* pxLinear, const VECT* pxAngular )
{
btRigidBody*		pBody = PhysicsSceneGetBody( hScene, nBody );

	if ( ( pBody == NULL ) ||
		 ( pBody->isStaticObject() ) )
	{
		return;
	}
	if ( pxLinear )
	{
		pBody->setLinearVelocity( btVector3( pxLinear->x, pxLinear->y, pxLinear->z ) );
	}
	if ( pxAngular )
	{
		pBody->setAngularVelocity( btVector3( pxAngular->x, pxAngular->y, pxAngular->z ) );
	}
	pBody->activate( true );
}

//----------------------------------------------------------------------
// PhysicsSceneGetVelocity
//----------------------------------------------------------------------
void		PhysicsSceneGetVelocity( PHYSICS_SCENE hScene, int nBody, VECT* pxLinear, VECT* pxAngular )
{
btRigidBody*		pBody = PhysicsSceneGetBody( hScene, nBody );
btVector3			xLin( 0.0f, 0.0f, 0.0f );
btVector3			xAng( 0.0f, 0.0f, 0.0f );

	if ( pBody )
	{
		xLin = pBody->getLinearVelocity();
		xAng = pBody->getAngularVelocity();
	}
	if ( pxLinear )
	{
		pxLinear->x = xLin.getX();
		pxLinear->y = xLin.getY();
		pxLinear->z = xLin.getZ();
	}
	if ( pxAngular )
	{
		pxAngular->x = xAng.getX();
		pxAngular->y = xAng.getY();
		pxAngular->z = xAng.getZ();
	}
}

//----------------------------------------------------------------------
// PhysicsSceneGetTransform
//----------------------------------------------------------------------
void		PhysicsSceneGetTransform( PHYSICS_SCENE hScene, int nBody, VECT* pxPos, float* pfQuat )
{
btRigidBody*		pBody = PhysicsSceneGetBody( hScene, nBody );

	if ( pBody == NULL )
	{
		if ( pxPos )
		{
			pxPos->x = pxPos->y = pxPos->z = 0.0f;
		}
		if ( pfQuat )
		{
			pfQuat[0] = pfQuat[1] = pfQuat[2] = 0.0f;
			pfQuat[3] = 1.0f;
		}
		return;
	}

	const btTransform&	xTransform = pBody->getWorldTransform();

	if ( pxPos )
	{
		pxPos->x = xTransform.getOrigin().getX();
		pxPos->y = xTransform.getOrigin().getY();
		pxPos->z = xTransform.getOrigin().getZ();
	}
	if ( pfQuat )
	{
	btQuaternion		xQuat = xTransform.getRotation();

		pfQuat[0] = xQuat.getX();
		pfQuat[1] = xQuat.getY();
		pfQuat[2] = xQuat.getZ();
		pfQuat[3] = xQuat.getW();
	}
}

//----------------------------------------------------------------------
// PhysicsSceneGetMatrix
//   Row-major, rows are the body's axes then its position: the layout of a D3DXMATRIX
//----------------------------------------------------------------------
void		PhysicsSceneGetMatrix( PHYSICS_SCENE hScene, int nBody, float* pfMatrix )
{
btRigidBody*		pBody = PhysicsSceneGetBody( hScene, nBody );
btTransform			xTransform;

	if ( pBody )
	{
		xTransform = pBody->getWorldTransform();
	}
	else
	{
		xTransform.setIdentity();
	}
	// Bullet's getOpenGLMatrix is column-major, which is D3DX's row-major with the translation in 12-14
	xTransform.getOpenGLMatrix( pfMatrix );
}

//----------------------------------------------------------------------
// PhysicsSceneStep
//   nSteps fixed steps of the scene's step length
//----------------------------------------------------------------------
void		PhysicsSceneStep( PHYSICS_SCENE hScene, int nSteps )
{
PhysicsSceneData*		pScene = PhysicsSceneGet( hScene );
int						nLoop;

	if ( pScene == NULL )
	{
		return;
	}
	for ( nLoop = 0; nLoop < nSteps; nLoop++ )
	{
		// maxSubSteps 0: exactly one step of this length, no interpolation
		pScene->mpWorld->stepSimulation( pScene->mfFixedStep, 0 );
		pScene->mnStepCount++;
	}
}

//----------------------------------------------------------------------
// PhysicsSceneGetStepCount
//----------------------------------------------------------------------
int		PhysicsSceneGetStepCount( PHYSICS_SCENE hScene )
{
PhysicsSceneData*		pScene = PhysicsSceneGet( hScene );

	return( pScene ? pScene->mnStepCount : 0 );
}

//----------------------------------------------------------------------
// PhysicsSceneGetContacts
//   One entry per touching pair from the last step, with the summed impulse of its points
//----------------------------------------------------------------------
int		PhysicsSceneGetContacts( PHYSICS_SCENE hScene, PHYSICS_SCENE_CONTACT* pxOut, int nMax )
{
PhysicsSceneData*		pScene = PhysicsSceneGet( hScene );
btDispatcher*			pDispatcher;
int						nManifolds;
int						nLoop;
int						nOut = 0;

	if ( ( pScene == NULL ) ||
		 ( pxOut == NULL ) )
	{
		return( 0 );
	}

	pDispatcher = pScene->mpWorld->getDispatcher();
	nManifolds = pDispatcher->getNumManifolds();
	for ( nLoop = 0; nLoop < nManifolds; nLoop++ )
	{
	btPersistentManifold*	pManifold = pDispatcher->getManifoldByIndexInternal( nLoop );
	const btCollisionObject*	pObjA = pManifold->getBody0();
	const btCollisionObject*	pObjB = pManifold->getBody1();
	int						nPoints = pManifold->getNumContacts();
	int						nPoint;
	int						nBest = NOTFOUND;
	float					fBest = -1.0f;
	float					fSum = 0.0f;
	BOOL					bSwap;

		if ( nOut >= nMax )
		{
			break;
		}

		for ( nPoint = 0; nPoint < nPoints; nPoint++ )
		{
		const btManifoldPoint&	xPoint = pManifold->getContactPoint( nPoint );

			if ( xPoint.getDistance() > 0.01f )
			{
				continue;
			}
			fSum += xPoint.getAppliedImpulse();
			if ( xPoint.getAppliedImpulse() > fBest )
			{
				fBest = xPoint.getAppliedImpulse();
				nBest = nPoint;
			}
		}
		if ( nBest == NOTFOUND )
		{
			continue;
		}

		const btManifoldPoint&	xBest = pManifold->getContactPoint( nBest );
		PHYSICS_SCENE_CONTACT*	pxContact = &pxOut[nOut];
		btVector3				xNormal = xBest.m_normalWorldOnB;
		btVector3				xPos = xBest.getPositionWorldOnB();

		// Lower handle first; Bullet's normal points from B towards A, so flip it with the pair
		bSwap = ( pObjA->getUserIndex() > pObjB->getUserIndex() ) ? TRUE : FALSE;
		if ( bSwap )
		{
			pxContact->nBodyA = pObjB->getUserIndex();
			pxContact->nBodyB = pObjA->getUserIndex();
			xNormal = -xNormal;
			xPos = xBest.getPositionWorldOnA();
		}
		else
		{
			pxContact->nBodyA = pObjA->getUserIndex();
			pxContact->nBodyB = pObjB->getUserIndex();
		}
		pxContact->fImpulse = fSum;
		pxContact->xPoint.x = xPos.getX();
		pxContact->xPoint.y = xPos.getY();
		pxContact->xPoint.z = xPos.getZ();
		pxContact->xNormal.x = xNormal.getX();
		pxContact->xNormal.y = xNormal.getY();
		pxContact->xNormal.z = xNormal.getZ();
		nOut++;
	}
	return( nOut );
}
