#ifndef PHYSICS_VEHICLE_H
#define PHYSICS_VEHICLE_H

#include "PhysicsInternal.h"

class PhysicsVehicleRaycaster;

// One wheel's tyre against its grip, for effects such as tyre smoke (PhysicsVehicle::GetWheelSlip). Bullet's raycast
// wheels don't spin on their own (they roll at the ground speed), so wheelspin and locking come from what the engine and
// brakes ask of the tyre, and a slide from the sideways speed at the contact
typedef struct
{
	BOOL	bInContact;
	VECT	xContactPos;		// world, where the tyre meets the ground
	float	fSkid;				// how far the tyre's friction circle is exceeded: 0 within it, 0.5 = asked for 1.5 times what it can give (Bullet's m_skidInfo)
	float	fSideSpeed;			// m/s: how fast the contact moves along the axle (sideways to the wheel); near 0 while the tyre holds
	float	fRollSpeed;			// m/s: how fast the contact moves along the way the wheel points
	float	fDriveUse;			// driven wheels: the engine force asked of the tyre (before traction control) over what it can carry (load x friction): 1 = all its grip, more = wheelspin
	float	fBrakeUse;			// the brake asked of the tyre over what it can carry: 1 = all its grip, more = locking (0 while the engine drives it)
} PHYSICS_WHEEL_SLIP;


class PhysicsVehicleSetup
{
	friend class PhysicsVehicle;
	friend class PhysicsVehicleControllerComponent;
public:
	PhysicsVehicleSetup()
	{
		mfMass = 1800.0f;
		mfEnginePowerRating = 1.0f;
		mfSuspensionStiffness = 40.0f;
		mfSuspensionDampingFactor = 0.2f;
		mfSuspensionMaxTravel = 200.0f;
		mfFrictionSlip = 8.0f;
		mfRollInfluence = 0.3f;
		mfSuspensionRestLength = 0.4f;
		mfCentreOfMassOffsetZ = 0.0f;
		mfSteeringSpeed = 0.2f;
		// Added for The Universal's tuning. These defaults do what the code did before they existed.
		mfBrakeForce = 200.0f;
		mfDragCoefficient = 0.0f;
		mfRollingResistance = 0.0f;
		mfCentreOfMassHeight = 0.0f;
		mfSteeringMaxAngle = A30;
		mfSteeringReturnSpeed = 2.0f;
		mfSteeringFadeMPH = 0.0f;
		mfReverseMaxMPH = 0.0f;
		mfMaxSuspensionForce = 6000.0f;
		mfGroundNormalSmoothing = 0.0f;
		mfTopSpeedMPH = 0.0f;
		mfTractionLimit = 0.0f;
		mfCentreOfMassForward = 0.0f;
		mfFrontBrakeShare = 0.0f;
		mfSteeringGripLimit = 0.0f;
		mfRearGripScale = 1.0f;
		mfStabilityAssist = 0.0f;
		mfDownforce = 0.0f;
		mfSteeringRampTime = 0.0f;
		ClearWheelGeometry();
	}

	BOOL	IsDifferent( const PhysicsVehicleSetup* pOtherSetup)
	{
		if ( ( pOtherSetup->mfMass != mfMass ) ||
			( pOtherSetup->mfEnginePowerRating != mfEnginePowerRating ) ||
			( pOtherSetup->mfSuspensionStiffness != mfSuspensionStiffness ) ||
			( pOtherSetup->mfSuspensionDampingFactor != mfSuspensionDampingFactor ) ||
			( pOtherSetup->mfSuspensionMaxTravel != mfSuspensionMaxTravel ) ||
			( pOtherSetup->mfFrictionSlip != mfFrictionSlip ) ||
			( pOtherSetup->mfRollInfluence != mfRollInfluence ) ||
			( pOtherSetup->mfSteeringSpeed != mfSteeringSpeed ) ||
			( pOtherSetup->mfCentreOfMassOffsetZ != mfCentreOfMassOffsetZ ) ||
			( pOtherSetup->mfSuspensionRestLength != mfSuspensionRestLength ) ||
			( pOtherSetup->mfBrakeForce != mfBrakeForce ) ||
			( pOtherSetup->mfDragCoefficient != mfDragCoefficient ) ||
			( pOtherSetup->mfRollingResistance != mfRollingResistance ) ||
			( pOtherSetup->mfCentreOfMassHeight != mfCentreOfMassHeight ) ||
			( pOtherSetup->mfSteeringMaxAngle != mfSteeringMaxAngle ) ||
			( pOtherSetup->mfSteeringReturnSpeed != mfSteeringReturnSpeed ) ||
			( pOtherSetup->mfSteeringFadeMPH != mfSteeringFadeMPH ) ||
			( pOtherSetup->mfReverseMaxMPH != mfReverseMaxMPH ) ||
			( pOtherSetup->mfMaxSuspensionForce != mfMaxSuspensionForce ) ||
			( pOtherSetup->mfGroundNormalSmoothing != mfGroundNormalSmoothing ) ||
			( pOtherSetup->mfTopSpeedMPH != mfTopSpeedMPH ) ||
			( pOtherSetup->mfTractionLimit != mfTractionLimit ) ||
			( pOtherSetup->mfCentreOfMassForward != mfCentreOfMassForward ) ||
			( pOtherSetup->mfFrontBrakeShare != mfFrontBrakeShare ) ||
			( pOtherSetup->mfSteeringGripLimit != mfSteeringGripLimit ) ||
			( pOtherSetup->mfRearGripScale != mfRearGripScale ) ||
			( pOtherSetup->mfStabilityAssist != mfStabilityAssist ) ||
			( pOtherSetup->mfDownforce != mfDownforce ) ||
			( pOtherSetup->mfSteeringRampTime != mfSteeringRampTime ) ||
			( IsWheelGeometryDifferent( pOtherSetup ) ) )
		{
			return( TRUE );
		}
		return( FALSE );
	}

	BOOL	IsWheelGeometryDifferent( const PhysicsVehicleSetup* pOtherSetup ) const
	{
	int		nLoop;

		if ( pOtherSetup->mbWheelGeometrySet != mbWheelGeometrySet ) return( TRUE );
		if ( mbWheelGeometrySet == FALSE ) return( FALSE );
		for ( nLoop = 0; nLoop < 4; nLoop++ )
		{
			if ( ( pOtherSetup->maxWheelPos[nLoop].x != maxWheelPos[nLoop].x ) ||
				 ( pOtherSetup->maxWheelPos[nLoop].y != maxWheelPos[nLoop].y ) ||
				 ( pOtherSetup->maxWheelPos[nLoop].z != maxWheelPos[nLoop].z ) ||
				 ( pOtherSetup->mafWheelRadius[nLoop] != mafWheelRadius[nLoop] ) )
			{
				return( TRUE );
			}
		}
		return( FALSE );
	}

	void	SetMass( float fMass );
	void	SetEnginePower( float fPowerRating );
	void	SetSuspensionStiffness( float fSuspensionStiffness );
	void	SetSuspensionDampingFactor( float fSuspensionDamping );
	void	SetSuspensionMaxTravel( float mfSuspensionMaxTravel );
	void	SetFrictionSlip( float fFrictionSlip );
	void	SetRollInfluence( float mfRollInfluence );
	void	SetSuspensionRestLength( float fSuspensionRestLength );
	void	SetCentreOfMassOffset( float fCentreOfMassOffsetZ );
	void	SetSteeringSpeed( float fSteeringSpeed );

	// Brake impulse per wheel per 1/60s physics step (rear wheels). Default 200.
	void	SetBrakeForce( float fBrakeForce ) { mfBrakeForce = fBrakeForce; }
	// Air drag: force (N) = fDrag * speed (m/s) squared, against the velocity. Default 0 (none).
	void	SetDragCoefficient( float fDrag ) { mfDragCoefficient = fDrag; }
	// Rolling resistance as a deceleration in m/s/s while moving. Default 0 (none).
	void	SetRollingResistance( float fRollingResistance ) { mfRollingResistance = fRollingResistance; }
	// Real centre of mass height above the ground (m), at rest. Moves the chassis shape and wheels down relative to the
	// rigid body, so the body (its centre of mass) sits this high. Positions reported stay at ground level. Default 0.
	// (mfCentreOfMassOffsetZ only moves the start height: Bullet's motion state offset doesn't move the mass.)
	void	SetCentreOfMassHeight( float fHeight ) { mfCentreOfMassHeight = fHeight; }
	// Steering lock (radians), the speed the wheel returns to the middle (rad/s), and the speed (mph) at which the
	// lock has halved (0 = full lock at any speed). Defaults A30, 2.0, 0.
	void	SetSteeringLimits( float fMaxAngle, float fReturnSpeed, float fFadeMPH ) { mfSteeringMaxAngle = fMaxAngle; mfSteeringReturnSpeed = fReturnSpeed; mfSteeringFadeMPH = fFadeMPH; }

	// The engine stops pushing backwards above this speed in mph (0 = no limit, the default)
	void	SetReverseMaxSpeed( float fMPH ) { mfReverseMaxMPH = fMPH; }
	float	GetReverseMaxSpeed( void ) const { return( mfReverseMaxMPH ); }

	// The most force (N) one wheel's suspension can push with. Bullet's default, 6000, is nearly used up by a heavy
	// vehicle's own weight (1800 kg puts 4400 N on each wheel), so the outside springs give way in a corner and it rolls.
	void	SetMaxSuspensionForce( float fForce ) { mfMaxSuspensionForce = fForce; }
	float	GetMaxSuspensionForce( void ) const { return( mfMaxSuspensionForce ); }
	// Wheel rays that hit the landscape take its slope from heights this far (m) either side of the hit, instead of the
	// hit triangle's own normal, which jumps at every triangle edge and kicks the suspension. 0 = off (the default).
	void	SetGroundNormalSmoothing( float fDistance ) { mfGroundNormalSmoothing = fDistance; }
	float	GetGroundNormalSmoothing( void ) const { return( mfGroundNormalSmoothing ); }
	// Wheel centres in the vehicle's own space (x right, y forward, z up from the ground under it) and radii, e.g. from
	// the model, in the vehicle's wheel order (0, 1 front, 2, 3 rear). Unset = the built-in layout (the default).
	void	SetWheelGeometry( int nWheelNum, const VECT* pxCentre, float fRadius )
	{
		if ( ( nWheelNum >= 0 ) && ( nWheelNum < 4 ) )
		{
			maxWheelPos[nWheelNum] = *pxCentre;
			mafWheelRadius[nWheelNum] = fRadius;
			mbWheelGeometrySet = TRUE;
		}
	}
	void	ClearWheelGeometry( void )
	{
	int		nLoop;

		mbWheelGeometrySet = FALSE;
		for ( nLoop = 0; nLoop < 4; nLoop++ )
		{
			maxWheelPos[nLoop].x = maxWheelPos[nLoop].y = maxWheelPos[nLoop].z = 0.0f;
			mafWheelRadius[nLoop] = 0.0f;
		}
	}
	BOOL	HasWheelGeometry( void ) const { return( mbWheelGeometrySet ); }
	// Top speed on the flat, mph: the drag is worked out so full throttle in the top gear only just holds it, and the
	// drag coefficient is ignored. 0 = use the drag coefficient (the default)
	void	SetTopSpeed( float fMPH ) { mfTopSpeedMPH = fMPH; }
	float	GetTopSpeed( void ) const { return( mfTopSpeedMPH ); }
	// Traction control: each driven wheel's engine force is held to this fraction of what its tyre can carry (its load
	// times the friction slip), so it never spins up and some grip is always left for cornering. 0 = off (the default)
	void	SetTractionLimit( float fFraction ) { mfTractionLimit = fFraction; }
	float	GetTractionLimit( void ) const { return( mfTractionLimit ); }
	// The centre of mass this far forward (m, negative = back) of the vehicle's origin (the model's), as
	// SetCentreOfMassHeight does for height: it sets the weight on each axle. Positions reported stay at the origin.
	// Default 0 (at the origin, as before)
	void	SetCentreOfMassForward( float fForward ) { mfCentreOfMassForward = fForward; }
	float	GetCentreOfMassForward( void ) const { return( mfCentreOfMassForward ); }
	// The share of the braking on the front wheels, 0-1, the total unchanged. Default 0: the rear wheels only, as before
	// (with little weight on the rear, braking into a corner locked them and spun the vehicle)
	void	SetFrontBrakeShare( float fShare ) { mfFrontBrakeShare = fShare; }
	float	GetFrontBrakeShare( void ) const { return( mfFrontBrakeShare ); }
	// The steering lock is held to the angle that asks for this fraction of the tyres' grip (friction slip x g sideways)
	// at the current speed, from the wheelbase (angle = atan( wheelbase x g x slip x this / speed squared )), so at speed
	// the wheel can't be turned further than the tyres can follow. 0 = off (the default)
	void	SetSteeringGripLimit( float fFraction ) { mfSteeringGripLimit = fFraction; }
	float	GetSteeringGripLimit( void ) const { return( mfSteeringGripLimit ); }
	// The rear tyres' friction slip as a multiple of the front's: above 1 the rear holds on longer, so the vehicle
	// understeers rather than spins. Default 1 (all wheels the same, as before)
	void	SetRearGripScale( float fScale ) { mfRearGripScale = fScale; }
	float	GetRearGripScale( void ) const { return( mfRearGripScale ); }
	// Stability assist, 0-1: a yaw torque takes this share of any spin faster than the steering asks for (oversteer)
	// away within about a fifth of a second. It never adds turn (understeer is left alone). 0 = off (the default)
	void	SetStabilityAssist( float fStrength ) { mfStabilityAssist = fStrength; }
	float	GetStabilityAssist( void ) const { return( mfStabilityAssist ); }
	// Downforce: newtons per (m/s) squared, pushing the body down along its own up, which loads the tyres at speed.
	// 0 = none (the default)
	void	SetDownforce( float fDownforce ) { mfDownforce = fDownforce; }
	float	GetDownforce( void ) const { return( mfDownforce ); }
	// Steering away from the middle turns the wheel no faster than the current lock (after the speed fade and grip
	// limit) in this many seconds, so where the lock is small (at speed) a tap is a small correction, not the whole
	// lock at once. The steering speed still caps it. 0 = off (the default)
	void	SetSteeringRampTime( float fSeconds ) { mfSteeringRampTime = fSeconds; }
	float	GetSteeringRampTime( void ) const { return( mfSteeringRampTime ); }

	float	GetMass( void ) const { return( mfMass ); }
	float	GetEnginePower( void ) const { return( mfEnginePowerRating ); }
	float	GetSuspensionStiffness( void ) const { return( mfSuspensionStiffness ); }
	float	GetSuspensionDampingFactor( void ) const { return( mfSuspensionDampingFactor ); }
	float	GetSuspensionMaxTravel( void ) const { return( mfSuspensionMaxTravel ); }
	float	GetFrictionSlip( void ) const { return( mfFrictionSlip ); }
	float	GetRollInfluence( void ) const { return( mfRollInfluence ); }
	float	GetSuspensionRestLength( void ) const { return( mfSuspensionRestLength ); }
	float	GetSteeringSpeed( void ) const { return( mfSteeringSpeed ); }
	float	GetBrakeForce( void ) const { return( mfBrakeForce ); }
	float	GetDragCoefficient( void ) const { return( mfDragCoefficient ); }
	float	GetRollingResistance( void ) const { return( mfRollingResistance ); }
	float	GetCentreOfMassHeight( void ) const { return( mfCentreOfMassHeight ); }
	float	GetSteeringMaxAngle( void ) const { return( mfSteeringMaxAngle ); }
	float	GetSteeringReturnSpeed( void ) const { return( mfSteeringReturnSpeed ); }
	float	GetSteeringFadeMPH( void ) const { return( mfSteeringFadeMPH ); }
protected:
	
	float	mfMass;
	float	mfEnginePowerRating;
	float	mfSuspensionStiffness;
	float	mfSuspensionDampingFactor;
	float	mfSuspensionMaxTravel;
	float	mfFrictionSlip;
	float	mfRollInfluence;
	float	mfSuspensionRestLength;
	float	mfCentreOfMassOffsetZ;
	float	mfSteeringSpeed;

	float	mfBrakeForce;
	float	mfDragCoefficient;
	float	mfRollingResistance;
	float	mfCentreOfMassHeight;
	float	mfSteeringMaxAngle;
	float	mfSteeringReturnSpeed;
	float	mfSteeringFadeMPH;
	float	mfReverseMaxMPH;
	float	mfMaxSuspensionForce;
	float	mfGroundNormalSmoothing;
	float	mfTopSpeedMPH;
	BOOL	mbWheelGeometrySet;
	VECT	maxWheelPos[4];
	float	mafWheelRadius[4];
	float	mfTractionLimit;
	float	mfCentreOfMassForward;
	float	mfFrontBrakeShare;
	float	mfSteeringGripLimit;
	float	mfRearGripScale;
	float	mfStabilityAssist;
	float	mfDownforce;
	float	mfSteeringRampTime;
};



// Optional, for a game whose drawn ground differs from its physics landscape (e.g. edge-smoothed): how far (m) the
// drawn ground is above the physics landscape at a point. When set, wheel rays that hit the landscape take the drawn
// ground's height (and slope, for SetGroundNormalSmoothing) instead. NULL (the default) = the landscape as it is.
typedef float (*PhysicsGroundHeightOffsetFunc)( float fX, float fY );
extern void		PhysicsVehicleSetGroundHeightOffsetFunc( PhysicsGroundHeightOffsetFunc pfnOffset );
enum eVehicleCollisionType
{
	VEHICLECOLLISIONTYPE_LOCALVEHICLE,
	VEHICLECOLLISIONTYPE_REMOTEVEHICLE,
	VEHICLECOLLISIONTYPE_REMOTEPREDICTIONVEHICLE,
};

class PhysicsVehicle
{
public:
	PhysicsVehicle();
	~PhysicsVehicle();

	void		Initialise( const VECT* pxPos, eVehicleCollisionType collisionType, const PhysicsVehicleSetup* pSetup );
	void		ModifySettings( const PhysicsVehicleSetup* pSetup );

	PhysicsVehicleSetup* GetCurrentSetup( void );
	void		ApplyCurrentSetup( void );

	void		Update( float fDelta );

	void		SetControls( float fSteeringAngle, float fEngineAmount, float fBrakeAmount );

	void		GetPosition( VECT* pxOut );
	void		GetWheelPosition( int nWheelNum, ENGINEMATRIX* pxOut );

	void		GetOrientation( ENGINEQUATERNION* pOut );	
	void		GetLinearVelocity( VECT* pxOut );

	float		GetCurrentSpeedMPH( void );
	int			GetCurrentGear( void ) { return( mnCurrentGear ); }
	int			GetCurrentRPM( void ) { return( mnCurrentRPM ); }

	void		OverridePositionAndOrientation( const VECT* pxPos, const ENGINEQUATERNION* pQuat );
	void		OverrideVelocity( const VECT* pxVel );
	void		OverridePosition( const VECT* pxPos );
	void		OverrideOrientation( const ENGINEQUATERNION* pQuat );
	void		StopMoving( void );		// Zero linear and angular velocity (respawns)

	void		RenderDebug( void );
	void		RenderDebugLines( void );

	// For tuning logs: per wheel, whether it touches the ground, its suspension length (m) and whether it's sliding.
	int			GetNumWheelsOnGround( void );
	float		GetWheelSuspensionLength( int nWheelNum );
	BOOL		IsWheelSliding( int nWheelNum );
	float		GetEngineForce( void ) { return( mfVehicleEngineForce ); }
	float		GetBrakeForceApplied( void ) { return( mfVehicleBrakeForce ); }
	// The controls as last set: accelerator -1 (full reverse) to 1, brake 0 to 1
	float		GetAcceleratorAmount( void ) { return( mfVehicleAcceleratorAmount ); }
	float		GetBrakeAmount( void ) { return( mfVehicleBrakeAmount ); }
	// The front wheels' steering angle as last set (radians), for telemetry
	float		GetSteeringAngle( void ) { return( mfVehicleSteering ); }
	// For effects (tyre smoke): how one wheel's tyre is using its grip, as of the last physics step. FALSE for a bad
	// wheel number. See PHYSICS_WHEEL_SLIP
	BOOL		GetWheelSlip( int nWheelNum, PHYSICS_WHEEL_SLIP* pxOut );
	// Front axle to rear axle (m), from the wheel mounts
	float		GetWheelbase( void );
	// Telemetry: the yaw rate (rad/s) the stability assist took away in the last update (0 when off or not needed)
	float		GetStabilityAssistCorrection( void ) { return( mfAssistCorrection ); }
	// What the ground under one wheel does to it, for surfaces such as grass and gravel (the app decides from
	// PhysicsWorldGetSurfaceBelow). fGripScale multiplies the tyre's friction slip (1 = as set up); fDrag is a
	// deceleration in m/s/s on the wheel's quarter of the mass, against the way the car moves, pushed where the wheel
	// touches (so one side in gravel pulls that way). Defaults 1 and 0: nothing changes until the app calls it
	void		SetWheelSurfaceEffect( int nWheelNum, float fGripScale, float fDrag );
	// Whether the chassis collides with the landscape (TRUE, the default). An app that puts a ground patch under the car
	// (PhysicsObjectAddGroundPatch) turns it off while the patch is there, and back on when it takes the patch away.
	// The wheel rays always see the landscape
	void		SetChassisLandscapeCollision( BOOL bOn );
	BOOL		GetChassisLandscapeCollision( void );

private:
	void		ApplyGeometry( void );
	void		ApplyDragForces( void );
	void		ApplyStabilityAssist( float fDelta );
	float		GetEngineForceAtMPH( float fSpeed );
	float		GetDragCoefficientInUse( void );

	void		CreateVehicle( const VECT* pxPos, eVehicleCollisionType collisionType, const PhysicsVehicleSetup* pSetup );
	void		UpdateEngine( float fDelta );
	void		SetAllWheelSettings( const PhysicsVehicleSetup* pSetup );

	btRigidBody*	localCreateRigidBody(btScalar mass, const btTransform& startTransform, btCollisionShape* shape, eVehicleCollisionType collisionType, float fCOMOffset);

	btRaycastVehicle*				m_pRaycastVehicle;
//	btDefaultVehicleRaycaster*		m_pVehicleRaycaster;
	PhysicsVehicleRaycaster*		m_pVehicleRaycaster;

	btAlignedObjectArray<btCollisionShape*> m_apCollisionShapes;
	
	btRigidBody*		m_pCarChassisRigidBody;
	btCollisionShape*	m_pFrontWheelShape;
	btCollisionShape*	m_pRearWheelShape;

	float				mfVehicleSteering;
	float				mfVehicleBrakeForce;
	float				mfVehicleEngineForce;

	float				mfVehicleAcceleratorAmount;
	float				mfVehicleBrakeAmount;

	int					mnCurrentGear;
	int					mnCurrentRPM;

	PhysicsVehicleSetup		mPhysicsVehicleSetup;

	btCompoundShape*	m_pChassisCompoundShape;
	float				mfChassisShapeHeight;		// Height of the chassis box centre above the ground at rest
	float				mafWheelRadius[4];
	VECT				maxDefaultWheelPos[4];		// The built-in layout's wheel centres, for a setup that gives none
	float				mafDefaultWheelRadius[4];
	float				mafDriveUse[4];				// Driven wheels: the engine force asked of the tyre over its grip, before traction control (GetWheelSlip)
	float				mfAssistCorrection;			// GetStabilityAssistCorrection
	float				mafSurfaceGrip[4];			// SetWheelSurfaceEffect: friction slip multiplier, 1 by default
	float				mafSurfaceDrag[4];			// SetWheelSurfaceEffect: m/s/s on the wheel's quarter of the mass, 0 by default
};








#endif