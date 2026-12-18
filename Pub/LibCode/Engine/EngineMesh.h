
#ifndef ENGINE_MESH_H
#define	ENGINE_MESH_H

#include "BaseMesh.h"

enum
{
	kLock_Normal = 0,
	kLock_ReadOnly,
	kLock_Discard,
};

#ifdef __cplusplus

// A copy of a mesh's triangles in ordinary memory, for CPU collision tests. Reading a mesh back through a lock is very
// slow, because its buffers are in write-combined memory (D3D9Ex meshes can't be in the managed pool).
typedef struct
{
	VECT	xBoundCentre;		// Bounding sphere of each triangle
	float	fBoundRadius;
} ENGINEMESH_TRI_BOUND;

typedef struct
{
	int						nNumTris;
	ENGINEMESH_TRI_BOUND*	pxBounds;		// nNumTris of these
	VECT*					pxVerts;		// nNumTris * 3 of these, in the mesh's index order
} ENGINEMESH_COLLISION_TRIS;

class EngineMesh
{
public:
	EngineMesh();
	~EngineMesh();

	void	Create( int nNumFaces, int nNumVertices, int nFlags );
	EngineMesh*		CreateCopy();
	void	Release( void );

	int		GetNumVertices( void );
	int		GetNumFaces( void );

	int		LockVertexBuffer( int, unsigned char** ppVertices );
	int		UnlockVertexBuffer( void );

	int		LockIndexBuffer( int, unsigned char** ppIndices );
	int		UnlockIndexBuffer( void );

	int		LockAttributeBuffer( int, unsigned char** );
	void	UnlockAttributeBuffer();

	void	DrawSubset( int );

	void	RayTest( const VECT* pRayPos, const VECT* pRayDir, BOOL* pbHit, uint32* pFaceIndex, float* pU, float* pV, float* pfDist, void* pIntersectBuffer, uint32* pulHitCount );

	void	ReorderByMaterial( fnVertexRemapCallback, void* );

	BOOL	Is32BitIndexBuffer( void );

	// The mesh's first nNumIndices/3 triangles. Built on first use, and again after anything locks the mesh to write to it
	const ENGINEMESH_COLLISION_TRIS*	GetCollisionTris( int nNumIndices );

	// The position of one vertex (an attach point). With EngineMeshSetVertexReadCache( TRUE ) the mesh remembers the last few
	// it was asked for, so a per-frame read of a wheel's or effect's attach vertex doesn't lock the vertex buffer each time;
	// forgotten when anything locks the mesh to write to it. With the cache off (the default) it is a read-only lock, as before
	void	GetVertexPosition( int nVertex, VECT* pxOut );

	// The lowest and highest vertex z, once a caller has measured them (ModelGetWheelAttachPoint's wheel radius). Get returns
	// FALSE when nothing is kept: always with the vertex read cache off, and after anything locks the mesh to write to it
	BOOL	GetCachedZRange( float* pfMinZ, float* pfMaxZ );
	void	SetCachedZRange( float fMinZ, float fMaxZ );

	//------------------------
	void	CreateFromPlatformMeshImpl( void* pDXPlatformMesh );		// TEMP!
	void*	GetPlatformMeshImpl( void );		// TEMP!
private:

	void	FreeCollisionTris( void );

	BaseMesh*	mpBaseMesh;

	ENGINEMESH_COLLISION_TRIS	mxCollisionTris;
	BOOL						mbCollisionTrisValid;

	enum { kVertexReadCacheSize = 8 };
	int							manVertexReadCacheIndex[kVertexReadCacheSize];
	VECT						maxVertexReadCachePos[kVertexReadCacheSize];
	int							mnVertexReadCacheCount;
	int							mnVertexReadCacheNext;
	BOOL						mbCachedZRangeValid;
	float						mfCachedMinZ;
	float						mfCachedMaxZ;

};

#endif // ifdef __cplusplus

//----------------------------------------------------------------------------------


#ifdef __cplusplus
extern "C"				// C-interface
{
#endif
	

void	EngineCreateMesh( int nNumFaces, int nNumVertices, EngineMesh** ppMeshEngine, int nFlags );

// Off by default. On: EngineMesh::GetVertexPosition keeps its answers, so the model renderer's per-frame attach vertex reads
// (wheels, turrets, attached effects, weapon fire points) stop locking vertex buffers the GPU still has queued, which stalls
// the CPU on some drivers (AMD's D3D9)
void	EngineMeshSetVertexReadCache( BOOL bEnable );
BOOL	EngineMeshGetVertexReadCache( void );


#ifdef __cplusplus
}
#endif


#endif
