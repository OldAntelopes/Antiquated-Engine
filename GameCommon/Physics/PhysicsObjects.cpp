
#include "StandardDef.h"
#include "Engine.h"
#include "Rendering.h"

#include "../../Pub/LibCode/Engine/ModelRendering.h"		// Cheeky
#include "../../Pub/LibCode/Engine/ModelMaterialData.h"	// (each material's physics surface, chunk 0x22)

#include "btBulletWorldImporter.h"
#include "PhysicsWorld.h"
#include "PhysicsInternal.h"
#include "PhysicsObjects.h"  


class PhysicsObject
{
public:
	PhysicsObject()
	{
		mpRigidBody = NULL;
		mnHandleID = 0;
		mpNext = NULL;
		mpCollisionShape =  NULL;
		mpTriangleMesh = NULL;
		mpbTriSurfaces = NULL;
	}

	btCollisionShape*	mpCollisionShape;
	btRigidBody*		mpRigidBody;
	int					mnHandleID;
	PhysicsObject*		mpNext;
	btTriangleMesh*		mpTriangleMesh;		// the triangles a btBvhTriangleMeshShape refers to (PhysicsObjectAddStaticModelMesh)
	BYTE*				mpbTriSurfaces;		// each of those triangles' physics surface (ATMFormat.md chunk 0x22), or NULL if the model says none
};


PhysicsObject*		mspPhysicsObjects = NULL;
int					msnNextPhysicsObjectHandle = 100;

PhysicsObject*		PhysicsObjectFind( int hPhysicsObject )
{
PhysicsObject*		pList =	mspPhysicsObjects;

	while( pList )
	{
		if ( pList->mnHandleID == hPhysicsObject )
		{
			return( pList );
		}
		pList = pList->mpNext;
	}
	return( NULL );
}

PhysicsObject*		PhysicsObjectCreateNew( void )
{
PhysicsObject*		pPhysicsObject = new PhysicsObject;

	pPhysicsObject->mnHandleID = msnNextPhysicsObjectHandle;
	msnNextPhysicsObjectHandle++;
	pPhysicsObject->mpNext = mspPhysicsObjects;
	mspPhysicsObjects = pPhysicsObject;

	return( pPhysicsObject );
}

#define USE_BTBVHTRIANGLEMESH_FOR_LANDSCAPE

#ifdef USE_BTBVHTRIANGLEMESH_FOR_LANDSCAPE

btTriangleMesh mHeightfieldTriMesh;

int		PhysicsObjectAddHeightfield( int nHeightfieldWidth, int nHeightfieldHeight, float* pfHeightfield , float fGridScale, float fHeightScale )
{
	if ( mpDynamicsWorld )
	{
	PhysicsObject*		pPhysicsObject = PhysicsObjectCreateNew();
	btDefaultMotionState* pGroundMotionState;
	btBvhTriangleMeshShape*		pTerrainShape;
	btVector3	vecHeightfieldPos( 0.0f, 0.0f, 0.0f );
	int		nLoopX;
	int		nLoopY;
	VECT	xPos1;
	VECT	xPos2;
	VECT	xPos3;
	VECT	xPos4;

		for ( nLoopY = 0; nLoopY < nHeightfieldHeight - 1; nLoopY++ )
		{
			for ( nLoopX = 0; nLoopX < nHeightfieldWidth - 1; nLoopX++ )
			{
				xPos1.x = (FLOAT)( nLoopX * fGridScale );
				xPos1.y = (FLOAT)( nLoopY * fGridScale );
				xPos1.z = pfHeightfield[ (nLoopY * nHeightfieldWidth) + nLoopX ];

				xPos2.x = (FLOAT)( (nLoopX + 1) * fGridScale );
				xPos2.y = (FLOAT)( nLoopY * fGridScale );
				xPos2.z = pfHeightfield[ (nLoopY * nHeightfieldWidth) + nLoopX + 1 ];

				xPos3.x = (FLOAT)( nLoopX * fGridScale );
				xPos3.y = (FLOAT)( (nLoopY + 1) * fGridScale );
				xPos3.z = pfHeightfield[ ((nLoopY+1) * nHeightfieldWidth) + nLoopX ];

				xPos4.x = (FLOAT)( (nLoopX + 1) * fGridScale );
				xPos4.y = (FLOAT)( (nLoopY + 1) * fGridScale );
				xPos4.z = pfHeightfield[ ((nLoopY+1) * nHeightfieldWidth) + (nLoopX+1) ];

				mHeightfieldTriMesh.addTriangle(btVector3(xPos1.x, xPos1.y, xPos1.z), btVector3(xPos3.x, xPos3.y, xPos3.z), btVector3( xPos2.x, xPos2.y, xPos2.z), false );
				mHeightfieldTriMesh.addTriangle(btVector3(xPos3.x, xPos3.y, xPos3.z), btVector3(xPos4.x, xPos4.y, xPos4.z), btVector3( xPos2.x, xPos2.y, xPos2.z), false );
			}
		}
		
		pTerrainShape = new btBvhTriangleMeshShape(&mHeightfieldTriMesh, false);
		pPhysicsObject->mpCollisionShape = pTerrainShape;

		btTriangleInfoMap* pTriangleInfoMap = new btTriangleInfoMap();
		//now you can adjust some thresholds in triangleInfoMap  if needed.
		//btGenerateInternalEdgeInfo fills in the btTriangleInfoMap and stores it as a user pointer of trimeshShape (trimeshShape->setUserPointer(triangleInfoMap))
		btGenerateInternalEdgeInfo(pTerrainShape,pTriangleInfoMap);

		pGroundMotionState = new btDefaultMotionState(btTransform(btQuaternion(0, 0, 0, 1), vecHeightfieldPos));
		btRigidBody::btRigidBodyConstructionInfo   groundRigidBodyCI(0, pGroundMotionState, pPhysicsObject->mpCollisionShape, btVector3(0, 0, 0));
		groundRigidBodyCI.m_restitution = 0.1f;

		pPhysicsObject->mpRigidBody = new btRigidBody(groundRigidBodyCI);

		int		f = pPhysicsObject->mpRigidBody->getCollisionFlags();
		pPhysicsObject->mpRigidBody->setCollisionFlags( f | btCollisionObject::CF_DISABLE_VISUALIZE_OBJECT | btCollisionObject::CF_CUSTOM_MATERIAL_CALLBACK );
//		pPhysicsObject->mpRigidBody->setCollisionFlags( f | btCollisionObject::CF_CUSTOM_MATERIAL_CALLBACK );

		mpDynamicsWorld->addRigidBody( pPhysicsObject->mpRigidBody, COLLISION_FILTER_LANDSCAPE, COLLISION_FILTER_LOCAL_VEHICLE | COLLISION_FILTER_REMOTE_VEHICLE | COLLISION_FILTER_REMOTE_PREDICTION_VEHICLE |	COLLISION_FILTER_WEAPON_RAY | COLLISION_FILTER_PHYSICS_OBJECTS );

		return( pPhysicsObject->mnHandleID );
	}
	return( NOTFOUND );
}
#else

int		PhysicsObjectAddHeightfield( int nHeightfieldWidth, int nHeightfieldHeight, float* pfHeightfield , float fGridScale, float fHeightScale )
{
	if ( mpDynamicsWorld )
	{
	PhysicsObject*		pPhysicsObject = PhysicsObjectCreateNew();
	btDefaultMotionState* pGroundMotionState;
	btHeightfieldTerrainShape*		pTerrainShape;
	btVector3	vecHeightfieldPos;

		vecHeightfieldPos.setX( (nHeightfieldWidth-1) * fGridScale * 0.5f );
		vecHeightfieldPos.setY( (nHeightfieldHeight-1) * fGridScale * 0.5f );
		vecHeightfieldPos.setZ( 0.0f );

		// TODO - 0.85f = mfLandscapeHeightScale
		float	fCharHeightScaleMod = 0.0f;		// Note this param is ignored by btHeightfieldTerrainShape when using PHY_FLOAT
		// -256, 256 = min and max height...
		pPhysicsObject->mpCollisionShape = new btHeightfieldTerrainShape( nHeightfieldWidth, nHeightfieldHeight, pfHeightfield, fCharHeightScaleMod, -256.0f, 256.0f, 2, PHY_FLOAT, true );
		pTerrainShape = (btHeightfieldTerrainShape*)( pPhysicsObject->mpCollisionShape );
		pTerrainShape->setLocalScaling( btVector3( fGridScale, fGridScale, fHeightScale ) );
	//	pTerrainShape->setUseDiamondSubdivision( true );
	//	pTerrainShape->setUseZigzagSubdivision( true );

		pGroundMotionState = new btDefaultMotionState(btTransform(btQuaternion(0, 0, 0, 1), vecHeightfieldPos));
		btRigidBody::btRigidBodyConstructionInfo   groundRigidBodyCI(0, pGroundMotionState, pPhysicsObject->mpCollisionShape, btVector3(0, 0, 0));
		groundRigidBodyCI.m_restitution = 0.1f;

		pPhysicsObject->mpRigidBody = new btRigidBody(groundRigidBodyCI);

		int		f = pPhysicsObject->mpRigidBody->getCollisionFlags();
		pPhysicsObject->mpRigidBody->setCollisionFlags( f | btCollisionObject::CF_DISABLE_VISUALIZE_OBJECT | btCollisionObject::CF_CUSTOM_MATERIAL_CALLBACK );
//		pPhysicsObject->mpRigidBody->setCollisionFlags( f | btCollisionObject::CF_CUSTOM_MATERIAL_CALLBACK );

		mpDynamicsWorld->addRigidBody( pPhysicsObject->mpRigidBody, COLLISION_FILTER_LANDSCAPE, COLLISION_FILTER_LOCAL_VEHICLE | COLLISION_FILTER_REMOTE_VEHICLE | COLLISION_FILTER_REMOTE_PREDICTION_VEHICLE |	COLLISION_FILTER_WEAPON_RAY | COLLISION_FILTER_PHYSICS_OBJECTS );

		return( pPhysicsObject->mnHandleID );
	}
	return( NOTFOUND );
}
#endif


int		PhysicsObjectAddPrimitive( int type, const VECT* pxPos, const VECT* pxRot, const VECT* pxSize, float fMass, float fLinearFriction )
{
PhysicsObject*		pPhysicsObject = PhysicsObjectCreateNew();
btDefaultMotionState* pMotionState;
btVector3	inertia(0, 0, 0);
btQuaternion	rotationQuat( pxRot->x, pxRot->y, pxRot->z );

	if ( mpDynamicsWorld == NULL ) return NOTFOUND;

	pMotionState = new btDefaultMotionState(btTransform(rotationQuat, btVector3(pxPos->x, pxPos->y, pxPos->z)));

	switch( type )
	{
	case 0:		// sphere
	default:
        pPhysicsObject->mpCollisionShape = new btSphereShape( pxSize->x );

		break;
	case 1:		// plane
		pPhysicsObject->mpCollisionShape = new btStaticPlaneShape(btVector3(0, 0, 1), 1);
		break;
	case 2:		// box
		pPhysicsObject->mpCollisionShape = new btBoxShape( btVector3( pxSize->x * 0.5f, pxSize->y * 0.5f, pxSize->z * 0.5f ) );
		break;
	}

	pPhysicsObject->mpCollisionShape->calculateLocalInertia(fMass, inertia);

	btRigidBody::btRigidBodyConstructionInfo   rigidBodyCI( fMass, pMotionState, pPhysicsObject->mpCollisionShape, inertia);
	rigidBodyCI.m_restitution = 0.0f;
	rigidBodyCI.m_friction = fLinearFriction;
	rigidBodyCI.m_rollingFriction = 0.2f;
	rigidBodyCI.m_angularDamping = 0.1f;
	pPhysicsObject->mpRigidBody = new btRigidBody(rigidBodyCI);

	ushort		uwCollidesWith = COLLISION_FILTER_LANDSCAPE | COLLISION_FILTER_STATIC_OBJECT | COLLISION_FILTER_PHYSICS_OBJECTS;
	mpDynamicsWorld->addRigidBody( pPhysicsObject->mpRigidBody, COLLISION_FILTER_PHYSICS_OBJECTS, uwCollidesWith );

	return( pPhysicsObject->mnHandleID );
}


int		PhysicsObjectAddConvexHull( VECT* pxPointsList, int nNumPoints, float fMass )
{
PhysicsObject*		pPhysicsObject = PhysicsObjectCreateNew();
btDefaultMotionState* pMotionState;
btVector3	inertia(0, 0, 0);

	pMotionState = new btDefaultMotionState(btTransform( btQuaternion(0.0f,0.0f,0.0f), btVector3(0.0f,0.0f,0.0f)));

	pPhysicsObject->mpCollisionShape = new btConvexHullShape( (btScalar*)pxPointsList, nNumPoints, sizeof( VECT ) );

	pPhysicsObject->mpCollisionShape->calculateLocalInertia(fMass, inertia);

	btRigidBody::btRigidBodyConstructionInfo   rigidBodyCI( fMass, pMotionState, pPhysicsObject->mpCollisionShape, inertia);

	pPhysicsObject->mpRigidBody = new btRigidBody(rigidBodyCI);

	mpDynamicsWorld->addRigidBody( pPhysicsObject->mpRigidBody, COLLISION_FILTER_STATIC_OBJECT, COLLISION_FILTER_LOCAL_VEHICLE | COLLISION_FILTER_REMOTE_VEHICLE | COLLISION_FILTER_REMOTE_PREDICTION_VEHICLE |	COLLISION_FILTER_WEAPON_RAY );

	return( pPhysicsObject->mnHandleID );
}


/***************************************************************************
 * Function    : PhysicsObjectAddStaticModelMesh
 * Params      : nModelHandle - the model as drawn; its collision sub-model is used if it has one
 *				 pxPos - where the model's origin is in the world
 *				 fZRot - its turn about z, radians, as the model is drawn
 * Returns     : the physics object handle, or NOTFOUND
 * Description : A static triangle mesh, so concave shapes (an arch, a courtyard, a ramp's open side) are as modelled.
 *				 Reads the mesh's CPU copy of its triangles (EngineMesh::GetCollisionTris), not the vertex buffer
 ***************************************************************************/
/***************************************************************************
 * Function    : PhysicsObjectMakeTriSurfaces
 * Params      : pxModelData - the sub-model physics reads; nNumTris - its triangles, in the mesh's order
 * Returns     : One physics surface per triangle (ATMFormat.md chunk 0x22), malloc'd, or NULL when no material says one
 *				 (every model before chunk 0x22), so nothing changes for them
 ***************************************************************************/
static BYTE*	PhysicsObjectMakeTriSurfaces( MODEL_RENDER_DATA* pxModelData, int nNumTris )
{
ModelMaterialData*	pMaterial;
DWORD*	pulAttributes = NULL;
BYTE	abSurface[256];
BYTE*	pbSurfaces;
BOOL	bAny = FALSE;
int		nLoop;

	memset( abSurface, 0, sizeof( abSurface ) );
	for ( pMaterial = pxModelData->pMaterialData; pMaterial; pMaterial = pMaterial->GetNext() )
	{
		if ( ( pMaterial->GetPhysicsSurface() > 0 ) && ( pMaterial->GetAttrib() >= 0 ) && ( pMaterial->GetAttrib() < 256 ) )
		{
			abSurface[ pMaterial->GetAttrib() ] = (BYTE)pMaterial->GetPhysicsSurface();
			bAny = TRUE;
		}
	}
	if ( ( bAny == FALSE ) || ( nNumTris <= 0 ) ) return( NULL );

	pxModelData->pxBaseMesh->LockAttributeBuffer( kLock_ReadOnly, (BYTE**)&pulAttributes );
	if ( pulAttributes == NULL ) return( NULL );
	pbSurfaces = (BYTE*)malloc( nNumTris );
	if ( pbSurfaces )
	{
		for ( nLoop = 0; nLoop < nNumTris; nLoop++ )
		{
			pbSurfaces[nLoop] = ( pulAttributes[nLoop] < 256 ) ? abSurface[ pulAttributes[nLoop] ] : 0;
		}
	}
	pxModelData->pxBaseMesh->UnlockAttributeBuffer();
	return( pbSurfaces );
}

int		PhysicsObjectAddStaticModelMesh( int nModelHandle, const VECT* pxPos, float fZRot )
{
MODEL_RENDER_DATA*		pxModelData;
const ENGINEMESH_COLLISION_TRIS*	pxTris;
PhysicsObject*		pPhysicsObject;
btTriangleMesh*		pTriangleMesh;
btDefaultMotionState* pMotionState;
btQuaternion	rotationQuat( btVector3( 0.0f, 0.0f, 1.0f ), fZRot );
int				nLoop;

	if ( ( mpDynamicsWorld == NULL ) || ( nModelHandle == NOTFOUND ) ) return( NOTFOUND );

	pxModelData = &maxModelRenderData[ nModelHandle ];
	if ( pxModelData->xCollisionAttachData.nModelHandle != NOTFOUND )
	{
		pxModelData = &maxModelRenderData[ pxModelData->xCollisionAttachData.nModelHandle ];
	}
	if ( pxModelData->pxBaseMesh == NULL ) return( NOTFOUND );

	pxTris = pxModelData->pxBaseMesh->GetCollisionTris( pxModelData->xStats.nNumIndices );
	if ( ( pxTris == NULL ) || ( pxTris->nNumTris <= 0 ) ) return( NOTFOUND );

	// No vertex welding (addTriangle's last argument FALSE): btTriangleMesh welds with a linear search per vertex, which
	// stalled the client for over a minute on a 41k-triangle racetrack. The BVH shape collides the same either way
	pTriangleMesh = new btTriangleMesh();
	for ( nLoop = 0; nLoop < pxTris->nNumTris; nLoop++ )
	{
	const VECT*		pxV = pxTris->pxVerts + ( nLoop * 3 );

		pTriangleMesh->addTriangle( btVector3( pxV[0].x, pxV[0].y, pxV[0].z ), btVector3( pxV[1].x, pxV[1].y, pxV[1].z ), btVector3( pxV[2].x, pxV[2].y, pxV[2].z ), false );
	}

	pPhysicsObject = PhysicsObjectCreateNew();
	pPhysicsObject->mpTriangleMesh = pTriangleMesh;
	pPhysicsObject->mpbTriSurfaces = PhysicsObjectMakeTriSurfaces( pxModelData, pxTris->nNumTris );
	pPhysicsObject->mpCollisionShape = new btBvhTriangleMeshShape( pTriangleMesh, true );

	pMotionState = new btDefaultMotionState( btTransform( rotationQuat, btVector3( pxPos->x, pxPos->y, pxPos->z ) ) );

	btRigidBody::btRigidBodyConstructionInfo   rigidBodyCI( 0.0f, pMotionState, pPhysicsObject->mpCollisionShape, btVector3( 0, 0, 0 ) );
	rigidBodyCI.m_restitution = 0.0f;
	pPhysicsObject->mpRigidBody = new btRigidBody( rigidBodyCI );
	// So a ray's hit can find the triangles' surfaces (PhysicsWorldGetSurfaceBelow)
	if ( pPhysicsObject->mpbTriSurfaces ) pPhysicsObject->mpRigidBody->setUserPointer( pPhysicsObject );

	mpDynamicsWorld->addRigidBody( pPhysicsObject->mpRigidBody, COLLISION_FILTER_STATIC_OBJECT, COLLISION_FILTER_LOCAL_VEHICLE | COLLISION_FILTER_REMOTE_VEHICLE | COLLISION_FILTER_REMOTE_PREDICTION_VEHICLE | COLLISION_FILTER_WEAPON_RAY | COLLISION_FILTER_PHYSICS_OBJECTS );

	return( pPhysicsObject->mnHandleID );
}

// A ray's nearest hit, keeping which triangle of a mesh shape it hit
struct PhysicsSurfaceRayCallback : public btCollisionWorld::ClosestRayResultCallback
{
	PhysicsSurfaceRayCallback( const btVector3& xFrom, const btVector3& xTo ) : btCollisionWorld::ClosestRayResultCallback( xFrom, xTo ), mnTriangle( -1 ) {}

	virtual btScalar	addSingleResult( btCollisionWorld::LocalRayResult& rayResult, bool normalInWorldSpace )
	{
		mnTriangle = ( rayResult.m_localShapeInfo ) ? rayResult.m_localShapeInfo->m_triangleIndex : -1;
		return( btCollisionWorld::ClosestRayResultCallback::addSingleResult( rayResult, normalInWorldSpace ) );
	}
	int		mnTriangle;
};

/***************************************************************************
 * Function    : PhysicsWorldGetSurfaceBelow
 * Params      : pxPos - a point on or near the ground (a wheel's contact); fAbove, fBelow - how far up and down to look, m
 * Returns     : The physics surface of the nearest landscape or static model face along that line (ATMFormat.md chunk 0x22:
 *				 1 tarmac, 3 grass, 4 gravel...), 0 if it hit something that doesn't say, -1 if it hit nothing
 * Description : One ray, so call it a few times a frame (once per wheel), not per triangle
 ***************************************************************************/
int		PhysicsWorldGetSurfaceBelow( const VECT* pxPos, float fAbove, float fBelow )
{
btVector3	xFrom( pxPos->x, pxPos->y, pxPos->z + fAbove );
btVector3	xTo( pxPos->x, pxPos->y, pxPos->z - fBelow );

	if ( mpDynamicsWorld == NULL ) return( -1 );
	{
	PhysicsSurfaceRayCallback	rayCallback( xFrom, xTo );
	const PhysicsObject*		pObject;

		rayCallback.m_collisionFilterMask = COLLISION_FILTER_LANDSCAPE | COLLISION_FILTER_STATIC_OBJECT;
		rayCallback.m_collisionFilterGroup = COLLISION_FILTER_WEAPON_RAY;
		mpDynamicsWorld->rayTest( xFrom, xTo, rayCallback );
		if ( rayCallback.hasHit() == false ) return( -1 );

		pObject = (const PhysicsObject*)( rayCallback.m_collisionObject->getUserPointer() );
		if ( ( pObject == NULL ) || ( pObject->mpbTriSurfaces == NULL ) ||
			 ( pObject->mpTriangleMesh == NULL ) ||
			 ( rayCallback.mnTriangle < 0 ) || ( rayCallback.mnTriangle >= pObject->mpTriangleMesh->getNumTriangles() ) )
		{
			return( 0 );
		}
		return( pObject->mpbTriSurfaces[ rayCallback.mnTriangle ] );
	}
}

/***************************************************************************
 * Function    : PhysicsObjectAddStaticBox
 * Params      : pxCentre - the box's middle; pxSize - its full size; fZRot - its turn about z, radians
 * Returns     : the physics object handle, or NOTFOUND
 * Description : A static box in the static object group, so vehicles and their wheel rays hit it
 *				 (PhysicsObjectAddPrimitive's boxes are dynamic objects' group, which vehicles don't collide with)
 ***************************************************************************/
int		PhysicsObjectAddStaticBox( const VECT* pxCentre, const VECT* pxSize, float fZRot )
{
PhysicsObject*		pPhysicsObject;
btDefaultMotionState* pMotionState;
btQuaternion	rotationQuat( btVector3( 0.0f, 0.0f, 1.0f ), fZRot );

	if ( mpDynamicsWorld == NULL ) return( NOTFOUND );

	pPhysicsObject = PhysicsObjectCreateNew();
	pPhysicsObject->mpCollisionShape = new btBoxShape( btVector3( pxSize->x * 0.5f, pxSize->y * 0.5f, pxSize->z * 0.5f ) );
	pMotionState = new btDefaultMotionState( btTransform( rotationQuat, btVector3( pxCentre->x, pxCentre->y, pxCentre->z ) ) );

	btRigidBody::btRigidBodyConstructionInfo   rigidBodyCI( 0.0f, pMotionState, pPhysicsObject->mpCollisionShape, btVector3( 0, 0, 0 ) );
	rigidBodyCI.m_restitution = 0.0f;
	pPhysicsObject->mpRigidBody = new btRigidBody( rigidBodyCI );

	mpDynamicsWorld->addRigidBody( pPhysicsObject->mpRigidBody, COLLISION_FILTER_STATIC_OBJECT, COLLISION_FILTER_LOCAL_VEHICLE | COLLISION_FILTER_REMOTE_VEHICLE | COLLISION_FILTER_REMOTE_PREDICTION_VEHICLE | COLLISION_FILTER_WEAPON_RAY | COLLISION_FILTER_PHYSICS_OBJECTS );

	return( pPhysicsObject->mnHandleID );
}


int		PhysicsObjectAddMesh( int nModelHandle, VECT* pxPos, VECT* pxRot, float fMass )
{
MODEL_RENDER_DATA*		pxModelData;
PhysicsObject*		pPhysicsObject = PhysicsObjectCreateNew();
btDefaultMotionState* pMotionState;
btVector3	inertia(0, 0, 0);
CUSTOMVERTEX*	pxVertices = NULL;
btQuaternion	rotationQuat( pxRot->x, pxRot->y, pxRot->z );

	pMotionState = new btDefaultMotionState(btTransform( rotationQuat, btVector3(pxPos->x, pxPos->y, pxPos->z)));

	pxModelData = &maxModelRenderData[ nModelHandle ];
	// TODO - Triangle mesh or convex hull...
	pxModelData->pxBaseMesh->LockVertexBuffer( 0, (BYTE**)&pxVertices );
	
	pPhysicsObject->mpCollisionShape = new btConvexHullShape( (btScalar*)&pxVertices->position, pxModelData->xStats.nNumVertices, sizeof( CUSTOMVERTEX ) );

	pxModelData->pxBaseMesh->UnlockVertexBuffer();

	pPhysicsObject->mpCollisionShape->calculateLocalInertia(fMass, inertia);

	btRigidBody::btRigidBodyConstructionInfo   rigidBodyCI( fMass, pMotionState, pPhysicsObject->mpCollisionShape, inertia);

	pPhysicsObject->mpRigidBody = new btRigidBody(rigidBodyCI);

	mpDynamicsWorld->addRigidBody( pPhysicsObject->mpRigidBody, COLLISION_FILTER_STATIC_OBJECT, COLLISION_FILTER_LOCAL_VEHICLE | COLLISION_FILTER_REMOTE_VEHICLE | COLLISION_FILTER_REMOTE_PREDICTION_VEHICLE |	COLLISION_FILTER_WEAPON_RAY );

	return( pPhysicsObject->mnHandleID );
}

void		PhysicsObjectRemove( int hPhysicsObject )
{
PhysicsObject*		pObject = PhysicsObjectFind( hPhysicsObject );

	if ( pObject )
	{
		mpDynamicsWorld->removeRigidBody( pObject->mpRigidBody );
	}
}

/***************************************************************************
 * Function    : PhysicsObjectAddGroundPatch
 * Description : See PhysicsObjects.h. Two triangles per grid square, wound as the landscape's are
 ***************************************************************************/
int		PhysicsObjectAddGroundPatch( int nVertsX, int nVertsY, const float* pfHeights, float fOriginX, float fOriginY, float fSpacing )
{
PhysicsObject*		pPhysicsObject;
btTriangleMesh*		pTriangleMesh;
btDefaultMotionState* pMotionState;
int		nLoopX;
int		nLoopY;

	if ( ( mpDynamicsWorld == NULL ) || ( pfHeights == NULL ) || ( nVertsX < 2 ) || ( nVertsY < 2 ) || ( fSpacing <= 0.0f ) ) return( NOTFOUND );

	pTriangleMesh = new btTriangleMesh();
	for ( nLoopY = 0; nLoopY < nVertsY - 1; nLoopY++ )
	{
		for ( nLoopX = 0; nLoopX < nVertsX - 1; nLoopX++ )
		{
		float	fX0 = fOriginX + ( nLoopX * fSpacing );
		float	fY0 = fOriginY + ( nLoopY * fSpacing );
		btVector3	xV1( fX0, fY0, pfHeights[ ( nLoopY * nVertsX ) + nLoopX ] );
		btVector3	xV2( fX0 + fSpacing, fY0, pfHeights[ ( nLoopY * nVertsX ) + nLoopX + 1 ] );
		btVector3	xV3( fX0, fY0 + fSpacing, pfHeights[ ( ( nLoopY + 1 ) * nVertsX ) + nLoopX ] );
		btVector3	xV4( fX0 + fSpacing, fY0 + fSpacing, pfHeights[ ( ( nLoopY + 1 ) * nVertsX ) + nLoopX + 1 ] );

			pTriangleMesh->addTriangle( xV1, xV3, xV2, false );
			pTriangleMesh->addTriangle( xV3, xV4, xV2, false );
		}
	}

	pPhysicsObject = PhysicsObjectCreateNew();
	pPhysicsObject->mpTriangleMesh = pTriangleMesh;
	pPhysicsObject->mpCollisionShape = new btBvhTriangleMeshShape( pTriangleMesh, true );
	// The internal-edge fix, as the landscape has, so the chassis doesn't catch on the seams between triangles
	btGenerateInternalEdgeInfo( (btBvhTriangleMeshShape*)pPhysicsObject->mpCollisionShape, new btTriangleInfoMap() );

	pMotionState = new btDefaultMotionState( btTransform( btQuaternion( 0, 0, 0, 1 ), btVector3( 0.0f, 0.0f, 0.0f ) ) );

	btRigidBody::btRigidBodyConstructionInfo   rigidBodyCI( 0.0f, pMotionState, pPhysicsObject->mpCollisionShape, btVector3( 0, 0, 0 ) );
	rigidBodyCI.m_restitution = 0.1f;		// as the landscape's
	pPhysicsObject->mpRigidBody = new btRigidBody( rigidBodyCI );
	pPhysicsObject->mpRigidBody->setCollisionFlags( pPhysicsObject->mpRigidBody->getCollisionFlags() | btCollisionObject::CF_CUSTOM_MATERIAL_CALLBACK );

	mpDynamicsWorld->addRigidBody( pPhysicsObject->mpRigidBody, COLLISION_FILTER_GROUND_PATCH, COLLISION_FILTER_LOCAL_VEHICLE );

	return( pPhysicsObject->mnHandleID );
}

/***************************************************************************
 * Function    : PhysicsObjectDelete
 * Description : See PhysicsObjects.h
 ***************************************************************************/
void		PhysicsObjectDelete( int hPhysicsObject )
{
PhysicsObject*		pObject = PhysicsObjectFind( hPhysicsObject );
PhysicsObject*		pList;

	if ( pObject == NULL ) return;

	// Off the list
	if ( mspPhysicsObjects == pObject )
	{
		mspPhysicsObjects = pObject->mpNext;
	}
	else
	{
		pList = mspPhysicsObjects;
		while ( ( pList ) && ( pList->mpNext != pObject ) )
		{
			pList = pList->mpNext;
		}
		if ( pList ) pList->mpNext = pObject->mpNext;
	}

	if ( pObject->mpRigidBody )
	{
		if ( mpDynamicsWorld ) mpDynamicsWorld->removeRigidBody( pObject->mpRigidBody );
		delete pObject->mpRigidBody->getMotionState();
		delete pObject->mpRigidBody;
	}
	if ( ( pObject->mpCollisionShape ) && ( pObject->mpCollisionShape->getShapeType() == TRIANGLE_MESH_SHAPE_PROXYTYPE ) )
	{
		delete ( (btBvhTriangleMeshShape*)pObject->mpCollisionShape )->getTriangleInfoMap();
	}
	delete pObject->mpCollisionShape;
	delete pObject->mpTriangleMesh;
	free( pObject->mpbTriSurfaces );
	delete pObject;
}

BOOL		PhysicsObjectSetVelocity( int hPhysicsObject, const VECT* pxVel )
{
PhysicsObject*		pObject = PhysicsObjectFind( hPhysicsObject );

	if ( pObject )
	{
	btVector3		xVel;
	
		xVel = *( (btVector3*)( pxVel ) );
		pObject->mpRigidBody->setLinearVelocity( xVel );
		return( TRUE );
	}
	return( FALSE );
}

BOOL		PhysicsObjectOverridePositionAndOrientation( int hPhysicsObject, const VECT* pxPos, const ENGINEQUATERNION* pQuat )
{
PhysicsObject*		pObject = PhysicsObjectFind( hPhysicsObject );

	if ( pObject )
	{
	btTransform trans;
	btQuaternion	xQuat;
	btVector3		xPos;
	btVector3		xVel;

		xVel.setValue( 0.0f, 0.0f, 0.0f );

		pObject->mpRigidBody->getMotionState()->getWorldTransform( trans );

		xQuat.setValue( pQuat->x, pQuat->y, pQuat->z, pQuat->w );
		xPos.setValue( pxPos->x, pxPos->y, pxPos->z );

		trans.setRotation( xQuat );
		trans.setOrigin( xPos );

//		pObject->mpRigidBody->proceedToTransform( trans );	
//		xNewMotionState.setWorldTransform( trans );
		
		pObject->mpRigidBody->setCenterOfMassTransform(trans);
//		pObject->mpRigidBody->getMotionState()->setWorldTransform( trans );
		pObject->mpRigidBody->setLinearVelocity( xVel );
		return( TRUE );
	}
	return( FALSE );
}


BOOL		PhysicsObjectApplyLinearForce( int hPhysicsObject, const VECT* pxForce )
{
PhysicsObject*		pObject = PhysicsObjectFind( hPhysicsObject );

	if ( pObject )
	{
	btVector3		xForce;

		xForce.setValue( pxForce->x, pxForce->y, pxForce->z );
		pObject->mpRigidBody->applyCentralForce( xForce );
		pObject->mpRigidBody->activate( true );
		return( TRUE );
	}
	return( FALSE );
}

BOOL		PhysicsObjectApplyAngularForce( int hPhysicsObject, const VECT* pxForce )
{
PhysicsObject*		pObject = PhysicsObjectFind( hPhysicsObject );

	if ( pObject )
	{
	btVector3		xForce;

		xForce.setValue( pxForce->x, pxForce->y, pxForce->z );
		pObject->mpRigidBody->applyTorque( xForce );
		pObject->mpRigidBody->activate( true );
		return( TRUE );
	}
	return( FALSE );
}

BOOL		PhysicsObjectGetLinearVelocity( int hPhysicsObject, VECT* pxOut )
{
PhysicsObject*		pObject = PhysicsObjectFind( hPhysicsObject );

	if ( pObject )
	{
	btVector3	vecVel = pObject->mpRigidBody->getLinearVelocity();

		pxOut->x = vecVel.getX();
		pxOut->y = vecVel.getY();
		pxOut->z = vecVel.getZ();
		return( TRUE );
	}
	return( FALSE );
}

BOOL		PhysicsObjectGetTransform( int hPhysicsObject, PhysicsObjectTransform* pxOut )
{
PhysicsObject*		pObject = PhysicsObjectFind( hPhysicsObject );

	if ( pObject )
	{
	btTransform trans;
	btQuaternion	xQuat;

		pObject->mpRigidBody->getMotionState()->getWorldTransform(trans);
	
		pxOut->mxPosition = *( (VECT*)&trans.getOrigin() );
		xQuat = trans.getRotation();
		pxOut->mxQuatRotation = *( (ENGINEQUATERNION*)&xQuat );
		return( TRUE );
	}
	return( FALSE );
}


unsigned int	mhPhysicsBVHGenerationThread = 0;
PhysicsObject*	mpLandscapePhysicsObject = NULL;
char*			mszPhysicsLandscapeOutputFilename = NULL;
BOOL			mboLandscapeCacheLoadDidError = FALSE;

BOOL		PhysicsLandscapeCacheLoadDidError( void )
{
	return( mboLandscapeCacheLoadDidError );
}

void		PhysicsGenerateLandscapeTrimesh( int nHeightfieldWidth, int nHeightfieldHeight, float* pfHeightfield, float fGridScale, float fHeightScale )
{
int		nLoopX;
int		nLoopY;
VECT	xPos1;
VECT	xPos2;
VECT	xPos3;
VECT	xPos4;

	for ( nLoopY = 0; nLoopY < nHeightfieldHeight - 1; nLoopY++ )
	{
		for ( nLoopX = 0; nLoopX < nHeightfieldWidth - 1; nLoopX++ )
		{
			xPos1.x = (FLOAT)( nLoopX * fGridScale );
			xPos1.y = (FLOAT)( nLoopY * fGridScale );
			xPos1.z = pfHeightfield[ (nLoopY * nHeightfieldWidth) + nLoopX ];

			xPos2.x = (FLOAT)( (nLoopX + 1) * fGridScale );
			xPos2.y = (FLOAT)( nLoopY * fGridScale );
			xPos2.z = pfHeightfield[ (nLoopY * nHeightfieldWidth) + nLoopX + 1 ];

			xPos3.x = (FLOAT)( nLoopX * fGridScale );
			xPos3.y = (FLOAT)( (nLoopY + 1) * fGridScale );
			xPos3.z = pfHeightfield[ ((nLoopY+1) * nHeightfieldWidth) + nLoopX ];

			xPos4.x = (FLOAT)( (nLoopX + 1) * fGridScale );
			xPos4.y = (FLOAT)( (nLoopY + 1) * fGridScale );
			xPos4.z = pfHeightfield[ ((nLoopY+1) * nHeightfieldWidth) + (nLoopX+1) ];

			mHeightfieldTriMesh.addTriangle(btVector3(xPos1.x, xPos1.y, xPos1.z), btVector3(xPos3.x, xPos3.y, xPos3.z), btVector3( xPos2.x, xPos2.y, xPos2.z), false );
			mHeightfieldTriMesh.addTriangle(btVector3(xPos3.x, xPos3.y, xPos3.z), btVector3(xPos4.x, xPos4.y, xPos4.z), btVector3( xPos2.x, xPos2.y, xPos2.z), false );
		}
	}
}


void	PhysicsGenerateLandscapeBVH( void )
{ 
PhysicsObject*		pPhysicsObject;
btDefaultMotionState* pGroundMotionState;
btBvhTriangleMeshShape*		pTerrainShape;
btVector3	vecHeightfieldPos( 0.0f, 0.0f, 0.0f );
char		acOutputFilename[256];

	mpLandscapePhysicsObject = PhysicsObjectCreateNew();
	pPhysicsObject = mpLandscapePhysicsObject;
	pTerrainShape = new btBvhTriangleMeshShape(&mHeightfieldTriMesh, false);
	pPhysicsObject->mpCollisionShape = pTerrainShape;

	btTriangleInfoMap* pTriangleInfoMap = new btTriangleInfoMap();
	//now you can adjust some thresholds in triangleInfoMap  if needed.
	//btGenerateInternalEdgeInfo fills in the btTriangleInfoMap and stores it as a user pointer of trimeshShape (trimeshShape->setUserPointer(triangleInfoMap))
	btGenerateInternalEdgeInfo(pTerrainShape,pTriangleInfoMap);

	if ( mszPhysicsLandscapeOutputFilename )
	{
	btDefaultSerializer* pSerializer = new btDefaultSerializer();
	FILE* file;

		// start the serialization and serialize the trimeshShape
		pSerializer->startSerialization();
		pTerrainShape->serializeSingleShape(pSerializer);
		pSerializer->finishSerialization();

		strcpy( acOutputFilename, mszPhysicsLandscapeOutputFilename );
		strcat( acOutputFilename, ".bvh" );
		// create a file and write the serialized content to file
		file = fopen(	acOutputFilename,"wb");
		fwrite(pSerializer->getBufferPointer(),pSerializer->getCurrentBufferSize(),1, file);
		fclose(file);

		delete pSerializer;
	}

	pGroundMotionState = new btDefaultMotionState(btTransform(btQuaternion(0, 0, 0, 1), vecHeightfieldPos));
	btRigidBody::btRigidBodyConstructionInfo   groundRigidBodyCI(0, pGroundMotionState, pPhysicsObject->mpCollisionShape, btVector3(0, 0, 0));
	groundRigidBodyCI.m_restitution = 0.1f;

	pPhysicsObject->mpRigidBody = new btRigidBody(groundRigidBodyCI);

	int		f = pPhysicsObject->mpRigidBody->getCollisionFlags();
	pPhysicsObject->mpRigidBody->setCollisionFlags( f | btCollisionObject::CF_DISABLE_VISUALIZE_OBJECT | btCollisionObject::CF_CUSTOM_MATERIAL_CALLBACK );
//	pPhysicsObject->mpRigidBody->setCollisionFlags( f | btCollisionObject::CF_CUSTOM_MATERIAL_CALLBACK );

	mpDynamicsWorld->addRigidBody( pPhysicsObject->mpRigidBody, COLLISION_FILTER_LANDSCAPE, COLLISION_FILTER_LOCAL_VEHICLE | COLLISION_FILTER_REMOTE_VEHICLE | COLLISION_FILTER_REMOTE_PREDICTION_VEHICLE |	COLLISION_FILTER_WEAPON_RAY | COLLISION_FILTER_PHYSICS_OBJECTS );


}

long WINAPI PhysicsLoadCachedBVHThread(long lParam)
{ 
PhysicsObject*		pPhysicsObject;
btBulletWorldImporter import(0);//don't store info into the world
char		acFilename[256];
btBvhTriangleMeshShape*		pTerrainShape;

	mboLandscapeCacheLoadDidError = FALSE;
	strcpy( acFilename, mszPhysicsLandscapeOutputFilename );
	strcat( acFilename, ".bvh" );
	
	if (import.loadFile(acFilename))
	{
	int numShp = import.getNumCollisionShapes();
			
		if ( numShp == 1 )
		{
		btDefaultMotionState* pGroundMotionState;
		btVector3	vecHeightfieldPos( 0.0f, 0.0f, 0.0f );

			pTerrainShape = (btBvhTriangleMeshShape*)import.getCollisionShapeByIndex(0);

			mpLandscapePhysicsObject = PhysicsObjectCreateNew();
			pPhysicsObject = mpLandscapePhysicsObject;
			pPhysicsObject->mpCollisionShape = pTerrainShape;

			pGroundMotionState = new btDefaultMotionState(btTransform(btQuaternion(0, 0, 0, 1), vecHeightfieldPos));
			btRigidBody::btRigidBodyConstructionInfo   groundRigidBodyCI(0, pGroundMotionState, pPhysicsObject->mpCollisionShape, btVector3(0, 0, 0));
			groundRigidBodyCI.m_restitution = 0.1f;

			pPhysicsObject->mpRigidBody = new btRigidBody(groundRigidBodyCI);

			int		f = pPhysicsObject->mpRigidBody->getCollisionFlags();
			pPhysicsObject->mpRigidBody->setCollisionFlags( f | btCollisionObject::CF_DISABLE_VISUALIZE_OBJECT | btCollisionObject::CF_CUSTOM_MATERIAL_CALLBACK );
			//	pPhysicsObject->mpRigidBody->setCollisionFlags( f | btCollisionObject::CF_CUSTOM_MATERIAL_CALLBACK );

			mpDynamicsWorld->addRigidBody( pPhysicsObject->mpRigidBody, COLLISION_FILTER_LANDSCAPE, COLLISION_FILTER_LOCAL_VEHICLE | COLLISION_FILTER_REMOTE_VEHICLE | COLLISION_FILTER_REMOTE_PREDICTION_VEHICLE |	COLLISION_FILTER_WEAPON_RAY | COLLISION_FILTER_PHYSICS_OBJECTS );

			mhPhysicsBVHGenerationThread = 0;
			SysExitThread( 0 );
			return( 0 );
		}
	}

	mboLandscapeCacheLoadDidError = TRUE;

	mhPhysicsBVHGenerationThread = 0;
	SysExitThread( 0 );
	return( 0 );
}




long WINAPI PhysicsGenerateBVHThread(long lParam)
{ 
	PhysicsGenerateLandscapeBVH();

	mhPhysicsBVHGenerationThread = 0;
	SysExitThread( 0 );
	return( 0 );
}


void		PhysicsBeginLoadCachedLandscape(  const char* szFilename )
{
	mboLandscapeCacheLoadDidError = FALSE;
	if ( szFilename )
	{
		mszPhysicsLandscapeOutputFilename = (char*)( SystemMalloc( strlen( szFilename ) + 1 ) );
		strcpy( mszPhysicsLandscapeOutputFilename, szFilename );
	}

	mhPhysicsBVHGenerationThread = SysCreateThread( (fnThreadFunction)PhysicsLoadCachedBVHThread, (void*)NULL, 0, 0 );

}


void		PhysicsBeginGenerateLandscapeBVH( int nHeightfieldWidth, int nHeightfieldHeight, float* pfHeightfield, float fGridScale, float fHeightScale, const char* szFilename )
{
	mboLandscapeCacheLoadDidError = FALSE;
	PhysicsGenerateLandscapeTrimesh( nHeightfieldWidth, nHeightfieldHeight, pfHeightfield, fGridScale, fHeightScale );

	if ( szFilename )
	{
		mszPhysicsLandscapeOutputFilename = (char*)( SystemMalloc( strlen( szFilename ) + 1 ) );
		strcpy( mszPhysicsLandscapeOutputFilename, szFilename );
	}

	mhPhysicsBVHGenerationThread = SysCreateThread( (fnThreadFunction)PhysicsGenerateBVHThread, (void*)NULL, 0, 0 );

} 

BOOL		PhysicsLandscapeGenerationInProgress( void )
{
	if ( mhPhysicsBVHGenerationThread != 0 )
	{
		return( TRUE );
	}
	return( FALSE );
}

BOOL		PhysicsLandscapeGenerationComplete( void )
{
	if ( PhysicsWorldIsEnabled() == FALSE )
	{
		return( TRUE );
	}
	else if ( ( mhPhysicsBVHGenerationThread == 0 ) &&
			  ( mpLandscapePhysicsObject != NULL ) )
	{
		return( TRUE );
	}
	return( FALSE );
}

extern void		PhysicsLandscapeGenerationCancel( void );


/***************************************************************************
 * Function    : PhysicsObjectAddVehicleProxyBox
 * Params      : pxSize - full size; fMass - kg; fRestitution, fFriction - its contact properties
 * Returns     : the physics object handle, or NOTFOUND
 * Description : A box for a vehicle simulated elsewhere (PhysicsObjects.h). In the physics objects' group, which the
 *				 local vehicle's chassis collides with but its wheel rays don't, and it collides only with the local
 *				 vehicle, so nothing else in the world sees it
 ***************************************************************************/
int		PhysicsObjectAddVehicleProxyBox( const VECT* pxSize, float fMass, float fRestitution, float fFriction )
{
PhysicsObject*		pPhysicsObject;
btDefaultMotionState* pMotionState;
btVector3	inertia( 0, 0, 0 );

	if ( mpDynamicsWorld == NULL ) return( NOTFOUND );
	if ( fMass < 1.0f ) fMass = 1.0f;

	pPhysicsObject = PhysicsObjectCreateNew();
	pPhysicsObject->mpCollisionShape = new btBoxShape( btVector3( pxSize->x * 0.5f, pxSize->y * 0.5f, pxSize->z * 0.5f ) );
	pPhysicsObject->mpCollisionShape->calculateLocalInertia( fMass, inertia );
	pMotionState = new btDefaultMotionState( btTransform( btQuaternion( 0.0f, 0.0f, 0.0f, 1.0f ), btVector3( 0.0f, 0.0f, -10000.0f ) ) );

	btRigidBody::btRigidBodyConstructionInfo   rigidBodyCI( fMass, pMotionState, pPhysicsObject->mpCollisionShape, inertia );
	rigidBodyCI.m_restitution = fRestitution;
	rigidBodyCI.m_friction = fFriction;
	pPhysicsObject->mpRigidBody = new btRigidBody( rigidBodyCI );
	pPhysicsObject->mpRigidBody->setFlags( pPhysicsObject->mpRigidBody->getFlags() | BT_DISABLE_WORLD_GRAVITY );
	pPhysicsObject->mpRigidBody->setGravity( btVector3( 0.0f, 0.0f, 0.0f ) );
	pPhysicsObject->mpRigidBody->setAngularFactor( 0.0f );
	pPhysicsObject->mpRigidBody->setActivationState( DISABLE_DEACTIVATION );

	mpDynamicsWorld->addRigidBody( pPhysicsObject->mpRigidBody, COLLISION_FILTER_PHYSICS_OBJECTS, COLLISION_FILTER_LOCAL_VEHICLE );

	return( pPhysicsObject->mnHandleID );
}

/***************************************************************************
 * Function    : PhysicsObjectDriveProxy
 * Description : Steers a PhysicsObjectAddVehicleProxyBox towards where its vehicle is (PhysicsObjects.h)
 ***************************************************************************/
BOOL		PhysicsObjectDriveProxy( int hPhysicsObject, const VECT* pxTargetPos, const ENGINEQUATERNION* pxQuat, const VECT* pxTargetVel,
									 float fFollowTime, float fMaxCorrectSpeed, float fSnapDist )
{
PhysicsObject*		pObject = PhysicsObjectFind( hPhysicsObject );
btTransform		trans;
btVector3		xGap;
btVector3		xVel;
btScalar		fGap;

	if ( ( pObject == NULL ) || ( pObject->mpRigidBody == NULL ) ) return( FALSE );

	trans = pObject->mpRigidBody->getCenterOfMassTransform();
	xGap.setValue( pxTargetPos->x - trans.getOrigin().getX(), pxTargetPos->y - trans.getOrigin().getY(), pxTargetPos->z - trans.getOrigin().getZ() );
	fGap = xGap.length();
	trans.setRotation( btQuaternion( pxQuat->x, pxQuat->y, pxQuat->z, pxQuat->w ) );
	xVel.setValue( pxTargetVel->x, pxTargetVel->y, pxTargetVel->z );

	if ( fGap > fSnapDist )
	{
		trans.setOrigin( btVector3( pxTargetPos->x, pxTargetPos->y, pxTargetPos->z ) );
	}
	else if ( fGap > 0.0001f )
	{
	btScalar	fCorrect;

		if ( fFollowTime < 0.001f ) fFollowTime = 0.001f;
		fCorrect = fGap / fFollowTime;
		if ( fCorrect > fMaxCorrectSpeed ) fCorrect = fMaxCorrectSpeed;
		xVel += xGap * ( fCorrect / fGap );
	}
	pObject->mpRigidBody->setCenterOfMassTransform( trans );
	pObject->mpRigidBody->getMotionState()->setWorldTransform( trans );
	pObject->mpRigidBody->setLinearVelocity( xVel );
	pObject->mpRigidBody->setAngularVelocity( btVector3( 0.0f, 0.0f, 0.0f ) );
	pObject->mpRigidBody->activate( true );
	return( TRUE );
}

/***************************************************************************
 * Function    : PhysicsObjectSetContactResponse
 * Description : TRUE: things bounce off the object as usual; FALSE: it stays in the world but is passed through
 ***************************************************************************/
BOOL		PhysicsObjectSetContactResponse( int hPhysicsObject, BOOL bOn )
{
PhysicsObject*		pObject = PhysicsObjectFind( hPhysicsObject );
int				nFlags;

	if ( ( pObject == NULL ) || ( pObject->mpRigidBody == NULL ) ) return( FALSE );

	nFlags = pObject->mpRigidBody->getCollisionFlags();
	if ( bOn )
	{
		nFlags &= ~btCollisionObject::CF_NO_CONTACT_RESPONSE;
	}
	else
	{
		nFlags |= btCollisionObject::CF_NO_CONTACT_RESPONSE;
	}
	pObject->mpRigidBody->setCollisionFlags( nFlags );
	return( TRUE );
}
