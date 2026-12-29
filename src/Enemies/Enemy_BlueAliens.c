// ENEMY: BLUE ALIENS
// The planet Zaffira's variations on the brain alien:
//   - Jumper: four legs, leaps at the player and lands with a small explosion
//   - Flyer:  hovers around the player, swoops down, shoots aimed brain waves
//   - Squad:  15 classic aliens that beam in together in a 5 x 3 block
// They share the brain alien's weapon handlers, "got hit" and "death" behavior, so their
// skeletons keep animations 0 (stand), 2 (death) and 4 (got hit) at the same indices.
// This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"

/****************************/
/*    CONSTANTS             */
/****************************/

#define	BLUEALIEN_SCALE			1.7f
#define	BLUEALIEN_HEALTH		.7f

#define	JUMPER_WAKE_DIST		(IN_THRONE_HALL ? HALL_CHASE_DIST : 2200.0f)
#define	JUMPER_LEAP_DIST		1250.0f			// starts a leap when closer than this
#define	JUMPER_WALK_SPEED		330.0f
#define	JUMPER_CROUCH_TIME		.55f			// warning before the leap
#define	JUMPER_GRAVITY			3400.0f
#define	JUMPER_BLAST_RADIUS		330.0f
#define	JUMPER_BLAST_DAMAGE		.15f

#define	FLYER_WAKE_DIST			(IN_THRONE_HALL ? HALL_CHASE_DIST : 2600.0f)
#define	FLYER_ALTITUDE			330.0f
#define	FLYER_ORBIT_DIST		750.0f
#define	FLYER_SPEED				520.0f
#define	FLYER_SWOOP_SPEED		1150.0f
#define	FLYER_AIM_TIME			.45f			// warning before the swoop
#define	FLYER_SWOOP_DAMAGE		.12f

#define	SQUAD_COLUMNS			5
#define	SQUAD_ROWS				3
#define	SQUAD_SPACING			330.0f
#define	SQUAD_WAKE_DIST			4100.0f
#define	SQUAD_BREAK_DIST		1150.0f			// the block breaks up when this close to the player
#define	SQUAD_MARCH_SPEED		300.0f
#define	SQUAD_MAX_MARCH_TIME	14.0f

enum
{
	JUMPER_ANIM_STAND,
	JUMPER_ANIM_WALK,
	JUMPER_ANIM_DEATH,
	JUMPER_ANIM_CROUCH,
	JUMPER_ANIM_GETHIT,
	JUMPER_ANIM_LEAP,
	JUMPER_ANIM_LAND
};

enum
{
	FLYER_ANIM_HOVER,
	FLYER_ANIM_HOVER2,
	FLYER_ANIM_DEATH,
	FLYER_ANIM_BRAINATTACK,
	FLYER_ANIM_GETHIT,
	FLYER_ANIM_DIVE,
	FLYER_ANIM_DIVE2
};

		// (SpecialF 0..4 belong to the shared brain alien code)

#define	StateTimer				Timer
#define	OrbitAngle				SpecialF[5]
#define	OrbitSpin				Flag[0]
#define	SwoopHit				Flag[1]
#define	SquadSlot				Special[0]

/*********************/
/*    VARIABLES      */
/*********************/

static ObjNode	*gSquad[SQUAD_COLUMNS * SQUAD_ROWS];
static Boolean	gSquadHasArrived;
static Boolean	gSquadHasBroken;
static int		gSquadLeft;


/******************* INIT BLUE ALIENS *********************/

void InitBlueAliens(void)
{
	SDL_memset(gSquad, 0, sizeof(gSquad));
	gSquadHasArrived = false;
	gSquadHasBroken = false;
	gSquadLeft = SQUAD_COLUMNS * SQUAD_ROWS;
}

Boolean IsAlienSquadDefeated(void)
{
	return gSquadHasArrived && gSquadLeft <= 0;
}


/******************* MAKE BLUE ALIEN *********************/

static ObjNode* MakeBlueAlien(int skeletonType, int kind, float x, float z, float scale, void (*moveCall)(ObjNode*))
{
	ObjNode* alien = MakeEnemySkeleton(skeletonType, x, z, scale, RandomFloat() * PI2, moveCall);

	SetSkeletonAnim(alien->Skeleton, 0);

	alien->Health	= BLUEALIEN_HEALTH;
	alien->Damage	= .1f;
	alien->Kind		= kind;

	CreateCollisionBoxFromBoundingBox(alien, 1, 1);
	CalcNewTargetOffsets(alien, 50);

	alien->HitByWeaponHandler[WEAPON_TYPE_STUNPULSE]	= BrainAlienHitByWeapon;
	alien->HitByWeaponHandler[WEAPON_TYPE_FREEZE]		= BrainAlienHitByWeapon;
	alien->HitByWeaponHandler[WEAPON_TYPE_SUPERNOVA]	= BrainAlienHitBySuperNova;
	alien->HitByWeaponHandler[WEAPON_TYPE_FIST]			= BrainAlienGotPunched;
	alien->HitByWeaponHandler[WEAPON_TYPE_FLAME]		= BrainAlienHitByWeapon;
	alien->HitByWeaponHandler[WEAPON_TYPE_FLARE]		= BrainAlienHitByWeapon;
	alien->HitByWeaponHandler[WEAPON_TYPE_DART]			= BrainAlienHitByWeapon;
	alien->HitByJumpJetHandler							= BrainAlienHitByJumpJet;
	alien->HurtCallback									= HurtBrainAlien;

	AttachShadowToObject(alien, SHADOW_TYPE_CIRCULAR, 8, 8, false);
	CreateBrainAlienGlow(alien);

	gNumEnemies++;
	gNumEnemyOfKind[kind]++;

	return alien;
}

static float DistToPlayer(void)
{
	return CalcDistance(gCoord.x, gCoord.z, gPlayerInfo.coord.x, gPlayerInfo.coord.z);
}

static Boolean CanSeePlayer(void)
{
	return gPlayerHasLanded
		&& !gPlayerIsDead
		&& !SeeIfLineSegmentHitsAnything(&gCoord, &gPlayerInfo.coord, nil, CTYPE_FENCE|CTYPE_BLOCKRAYS);
}


#pragma mark - Jumper

/******************* JUMPER BLAST *********************/

static void MakeJumperBlast(ObjNode *alien)
{
	OGLPoint3D where = {gCoord.x, GetTerrainY(gCoord.x, gCoord.z), gCoord.z};

			/* SPARKS */

	MakeSparkExplosion(where.x, where.y + 30, where.z, 420, 1.0f, PARTICLE_SObjType_BlueSpark, 0);

			/* RING THAT SHOWS HOW FAR THE BLAST REACHES */

	const float ringTime = .35f;

	NewParticleGroupDefType groupDef =
	{
		.type				= PARTICLE_TYPE_FALLINGSPARKS,
		.flags				= PARTICLE_FLAGS_DONTCHECKGROUND,
		.baseScale			= 45,
		.decayRate			= 0,
		.fadeRate			= 1.0f / ringTime,
		.particleTextureNum	= PARTICLE_SObjType_BlueGlint,
		.srcBlend			= GL_SRC_ALPHA,
		.dstBlend			= GL_ONE,
	};

	int group = NewParticleGroup(&groupDef);
	const int numRingParticles = 32;

	for (int i = 0; group != -1 && i < numRingParticles; i++)
	{
		float r = PI2 * i / numRingParticles;
		float speed = (JUMPER_BLAST_RADIUS - 60) / ringTime;
		OGLPoint3D p = {where.x - sinf(r) * 60, where.y + 25, where.z - cosf(r) * 60};
		OGLVector3D d = {-sinf(r) * speed, 40, -cosf(r) * speed};

		NewParticleDefType particleDef =
		{
			.groupNum	= group,
			.where		= &p,
			.delta		= &d,
			.scale		= 1,
			.alpha		= FULL_ALPHA,
		};
		if (AddParticleToGroup(&particleDef))
			break;
	}

			/* SHAKE THE GROUND */

	DeformationType wave =
	{
		.type				= DEFORMATION_TYPE_RADIALWAVE,
		.amplitude			= 45,
		.speed				= 1500,
		.origin				= {where.x, where.z},
		.oneOverWaveLength	= 1.0f / 200.0f,
		.radialWidth		= 250,
		.decayRate			= 70,
	};
	NewSuperTileDeformation(&wave);

	PlayEffect_Parms3D(EFFECT_FLAREEXPLODE, &gCoord, NORMAL_CHANNEL_RATE, .9f);

			/* HURT THE PLAYER IF NEAR */

	ObjNode* player = gPlayerInfo.objNode;
	float feet = gPlayerInfo.coord.y + player->BottomOff;
	float distance = CalcDistance3D(where.x, where.y, where.z, gPlayerInfo.coord.x, feet, gPlayerInfo.coord.z);

	if (distance < JUMPER_BLAST_RADIUS && !gPlayerIsDead)
	{
		if (PlayerGotHit(nil, JUMPER_BLAST_DAMAGE) && !gPlayerIsDead)
		{
			float dx = gPlayerInfo.coord.x - where.x;			// push away from the blast
			float dz = gPlayerInfo.coord.z - where.z;
			float length = sqrtf(dx * dx + dz * dz);
			if (length < 20.0f)									// no clear direction: throw forward, where the alien was heading
			{
				dx = -sinf(alien->Rot.y);
				dz = -cosf(alien->Rot.y);
				length = 1.0f;
			}
			player->Delta.x = dx / length * 900.0f;
			player->Delta.z = dz / length * 900.0f;
		}
	}
}


/******************* START JUMPER LEAP *********************/
//
// Aims at where the player is NOW: whoever keeps moving is safe.
//

static void StartJumperLeap(ObjNode *alien)
{
	float dx = gPlayerInfo.coord.x - gCoord.x;
	float dz = gPlayerInfo.coord.z - gCoord.z;
	float distance = sqrtf(dx * dx + dz * dz);

	if (distance > JUMPER_LEAP_DIST * 1.2f)						// player ran away: do not leap further than this
	{
		float shorten = JUMPER_LEAP_DIST * 1.2f / distance;
		dx *= shorten;
		dz *= shorten;
		distance *= shorten;
	}

	float flightTime = .8f + distance * .00025f;
	float rise = GetTerrainY(gCoord.x + dx, gCoord.z + dz) - GetTerrainY(gCoord.x, gCoord.z);

	gDelta.x = dx / flightTime;
	gDelta.z = dz / flightTime;
	gDelta.y = rise / flightTime + JUMPER_GRAVITY * flightTime * .5f;

	alien->StatusBits &= ~STATUS_BIT_ONGROUND;
	alien->StateTimer = 0;
	MorphToSkeletonAnim(alien->Skeleton, JUMPER_ANIM_LEAP, 8);
	PlayEffect_Parms3D(EFFECT_JUMP, &gCoord, NORMAL_CHANNEL_RATE * 3 / 4, 1.0f);
}


/******************* MOVE JUMPER *********************/

static void MoveJumper(ObjNode *alien)
{
	float fps = gFramesPerSecondFrac;
	uint32_t collision = DEFAULT_ENEMY_COLLISION_CTYPES;

	if (TrackTerrainItem(alien))
	{
		DeleteEnemy(alien);
		return;
	}

	GetObjectInfo(alien);

	float distance = DistToPlayer();
	int anim = alien->Skeleton->AnimNum;

	switch (anim)
	{
		case JUMPER_ANIM_DEATH:
			MoveBrainAlien_Death(alien);
			return;

		case JUMPER_ANIM_GETHIT:
			alien->StateTimer = .5f + RandomFloat();
			MoveBrainAlien_GotHit(alien);
			return;

		case JUMPER_ANIM_STAND:
		case JUMPER_ANIM_WALK:
			alien->StateTimer -= fps;
			TurnObjectTowardTarget(alien, &gCoord, gPlayerInfo.coord.x, gPlayerInfo.coord.z, 4.0f, false);

			if (distance < JUMPER_WAKE_DIST && distance > JUMPER_LEAP_DIST * .7f)
			{
				if (anim != JUMPER_ANIM_WALK)
					MorphToSkeletonAnim(alien->Skeleton, JUMPER_ANIM_WALK, 5);
				alien->Skeleton->AnimSpeed = 1.4f;
				gDelta.x = -sinf(alien->Rot.y) * JUMPER_WALK_SPEED;
				gDelta.z = -cosf(alien->Rot.y) * JUMPER_WALK_SPEED;
			}
			else
			{
				if (anim != JUMPER_ANIM_STAND)
					MorphToSkeletonAnim(alien->Skeleton, JUMPER_ANIM_STAND, 5);
				ApplyFrictionToDeltas(2500, &gDelta);
			}

			if (alien->StateTimer <= 0.0f && distance < JUMPER_LEAP_DIST
				&& (alien->StatusBits & STATUS_BIT_ONGROUND) && CanSeePlayer())
			{
				alien->StateTimer = JUMPER_CROUCH_TIME;
				MorphToSkeletonAnim(alien->Skeleton, JUMPER_ANIM_CROUCH, 6);
				PlayEffect_Parms3D(EFFECT_SERVO, &gCoord, NORMAL_CHANNEL_RATE * 3 / 2, 1.0f);
			}
			gDelta.y -= ENEMY_GRAVITY * fps;
			break;

		case JUMPER_ANIM_CROUCH:
			ApplyFrictionToDeltas(3000, &gDelta);
			TurnObjectTowardTarget(alien, &gCoord, gPlayerInfo.coord.x, gPlayerInfo.coord.z, 6.0f, false);
			gDelta.y -= ENEMY_GRAVITY * fps;
			alien->StateTimer -= fps;
			if (alien->StateTimer <= 0.0f)
				StartJumperLeap(alien);
			break;

		case JUMPER_ANIM_LEAP:
			gDelta.y -= JUMPER_GRAVITY * fps;
			alien->StateTimer += fps;
			collision = CTYPE_MISC | CTYPE_FENCE;				// flies over other aliens, does not bump into the player
			break;

		case JUMPER_ANIM_LAND:
			gDelta.x = gDelta.z = 0;
			gDelta.y -= ENEMY_GRAVITY * fps;
			if (alien->Skeleton->AnimHasStopped)
			{
				alien->StateTimer = .5f + RandomFloat() * .9f;
				MorphToSkeletonAnim(alien->Skeleton, JUMPER_ANIM_STAND, 4);
			}
			break;
	}

	MoveEnemy(alien);

	if (DoEnemyCollisionDetect(alien, collision, false))
		return;

	if (anim == JUMPER_ANIM_LEAP && alien->StateTimer > .1f && (alien->StatusBits & STATUS_BIT_ONGROUND))
	{
		gDelta.x = gDelta.z = 0;
		MorphToSkeletonAnim(alien->Skeleton, JUMPER_ANIM_LAND, 9);
		MakeJumperBlast(alien);
	}

	UpdateBrainAlien(alien);
}


/******************* ADD JUMPER *********************/

Boolean AddEnemy_JumperAlien(TerrainItemEntryType *itemPtr, long x, long z)
{
	if (gNumEnemies >= gMaxEnemies)
		return false;

	ObjNode* alien = MakeBlueAlien(SKELETON_TYPE_JUMPERALIEN, ENEMY_KIND_JUMPERALIEN, x, z, BLUEALIEN_SCALE, MoveJumper);
	alien->TerrainItemPtr = itemPtr;
	alien->StateTimer = .3f + RandomFloat() * 1.2f;
	return true;
}


#pragma mark - Flyer

/******************* STEER FLYER *********************/
//
// Eases the velocity toward a speed vector.
//

static void SteerFlyer(float vx, float vy, float vz, float agility)
{
	float t = agility * gFramesPerSecondFrac;
	if (t > 1.0f)
		t = 1.0f;
	gDelta.x += (vx - gDelta.x) * t;
	gDelta.y += (vy - gDelta.y) * t;
	gDelta.z += (vz - gDelta.z) * t;
}

static void EndFlyerAttack(ObjNode *alien)
{
	alien->StateTimer = 1.6f + RandomFloat() * 2.0f;
	MorphToSkeletonAnim(alien->Skeleton, FLYER_ANIM_HOVER, 4);
}


/******************* MOVE FLYER *********************/

static void MoveFlyer(ObjNode *alien)
{
	float fps = gFramesPerSecondFrac;

	if (TrackTerrainItem(alien))
	{
		DeleteEnemy(alien);
		return;
	}

	GetObjectInfo(alien);

	float ground = GetTerrainY(gCoord.x, gCoord.z);
	float altitude = gCoord.y + alien->BottomOff - ground;
	float distance = DistToPlayer();
	int anim = alien->Skeleton->AnimNum;

	switch (anim)
	{
				/* SHOT DOWN: DROPS TO THE GROUND, THEN TAKES OFF AGAIN (OR NOT) */

		case FLYER_ANIM_DEATH:
			MoveBrainAlien_Death(alien);
			return;

		case FLYER_ANIM_GETHIT:
			alien->StateTimer = 1.5f + RandomFloat();
			MoveBrainAlien_GotHit(alien);
			return;

				/* CIRCLE AROUND THE PLAYER */

		default:
		{
			float wanted = FLYER_ALTITUDE + sinf(alien->OrbitAngle * 3.0f) * 50.0f;
			float vx = 0, vz = 0;

			alien->OrbitAngle += fps * .7f * (alien->OrbitSpin ? 1 : -1);
			TurnObjectTowardTarget(alien, &gCoord, gPlayerInfo.coord.x, gPlayerInfo.coord.z, 4.0f, false);

			if (distance < FLYER_WAKE_DIST && gPlayerHasLanded)
			{
				float dx = gPlayerInfo.coord.x + sinf(alien->OrbitAngle) * FLYER_ORBIT_DIST - gCoord.x;
				float dz = gPlayerInfo.coord.z + cosf(alien->OrbitAngle) * FLYER_ORBIT_DIST - gCoord.z;
				float length = sqrtf(dx * dx + dz * dz) + 1.0f;
				float speed = SDL_min(length * 1.5f, FLYER_SPEED);
				vx = dx / length * speed;
				vz = dz / length * speed;

				alien->StateTimer -= fps;
				if (alien->StateTimer <= 0.0f && altitude > FLYER_ALTITUDE * .6f && distance < 1400.0f && CanSeePlayer())
				{
					if (RandomFloat() < .6f)
					{
						alien->StateTimer = FLYER_AIM_TIME;
						alien->SwoopHit = false;
						MorphToSkeletonAnim(alien->Skeleton, FLYER_ANIM_DIVE, 5);
						PlayEffect_Parms3D(EFFECT_THROWNSWOOSH, &gCoord, NORMAL_CHANNEL_RATE * 3 / 4, 1.5f);
					}
					else
					{
						alien->StateTimer = 1.3f;
						alien->SpecialF[0] = .35f;				// time to first wave
						MorphToSkeletonAnim(alien->Skeleton, FLYER_ANIM_BRAINATTACK, 5);
					}
				}
			}
			SteerFlyer(vx, (wanted - altitude) * 2.5f, vz, 3.0f);
			break;
		}

				/* SHOOT AIMED BRAIN WAVES */

		case FLYER_ANIM_BRAINATTACK:
			TurnObjectTowardTarget(alien, &gCoord, gPlayerInfo.coord.x, gPlayerInfo.coord.z, 5.0f, false);
			SteerFlyer(0, (FLYER_ALTITUDE - altitude) * 2.0f, 0, 5.0f);

			alien->SpecialF[0] -= fps;
			if (alien->SpecialF[0] <= 0.0f)
			{
				alien->SpecialF[0] += .24f;
				ShootBrainWave(alien);
			}

			alien->StateTimer -= fps;
			if (alien->StateTimer <= 0.0f)
				EndFlyerAttack(alien);
			break;

				/* SWOOP */

		case FLYER_ANIM_DIVE:
		{
			Boolean wasAiming = alien->StateTimer > 0.0f;
			alien->StateTimer -= fps;

			if (alien->StateTimer > 0.0f)						// back off a little: this is the player's warning
			{
				float r = alien->Rot.y;
				TurnObjectTowardTarget(alien, &gCoord, gPlayerInfo.coord.x, gPlayerInfo.coord.z, 8.0f, false);
				SteerFlyer(sinf(r) * 160.0f, 160.0f, cosf(r) * 160.0f, 6.0f);
			}
			else if (wasAiming)									// lock on to where the player is now
			{
				float dx = gPlayerInfo.coord.x - gCoord.x;
				float dy = gPlayerInfo.coord.y - gCoord.y;
				float dz = gPlayerInfo.coord.z - gCoord.z;
				float length = sqrtf(dx * dx + dy * dy + dz * dz) + 1.0f;
				gDelta.x = dx / length * FLYER_SWOOP_SPEED;
				gDelta.y = dy / length * FLYER_SWOOP_SPEED;
				gDelta.z = dz / length * FLYER_SWOOP_SPEED;
				alien->Rot.y = CalcYAngleFromPointToPoint(alien->Rot.y, gCoord.x, gCoord.z, gPlayerInfo.coord.x, gPlayerInfo.coord.z);
			}
			else
			{
				if (altitude < 70.0f && gDelta.y < 0.0f)		// skim the ground
					gDelta.y = 0;

				if (!alien->SwoopHit && !gPlayerIsDead
					&& CalcDistance3D(gCoord.x, gCoord.y, gCoord.z, gPlayerInfo.coord.x, gPlayerInfo.coord.y, gPlayerInfo.coord.z) < 150.0f)
				{
					alien->SwoopHit = true;
					alien->Damage = FLYER_SWOOP_DAMAGE;
					if (PlayerGotHit(alien, 0))
						PlayEffect3D(EFFECT_HEADTHUD, &gCoord);
				}

				if (alien->StateTimer < -1.3f)
					EndFlyerAttack(alien);
			}
			break;
		}
	}

	MoveEnemy(alien);

			/* DOES NOT BUMP INTO THE PLAYER WHILE SWOOPING */

	uint32_t collision = DEFAULT_ENEMY_COLLISION_CTYPES;
	if (anim == FLYER_ANIM_DIVE)
		collision &= ~(CTYPE_PLAYER | CTYPE_ENEMY);

	if (DoEnemyCollisionDetect(alien, collision, false))
		return;

	UpdateBrainAlien(alien);
}


/******************* ADD FLYER *********************/

Boolean AddEnemy_FlyerAlien(TerrainItemEntryType *itemPtr, long x, long z)
{
	if (gNumEnemies >= gMaxEnemies)
		return false;

	ObjNode* alien = MakeBlueAlien(SKELETON_TYPE_FLYERALIEN, ENEMY_KIND_FLYERALIEN, x, z, BLUEALIEN_SCALE, MoveFlyer);
	alien->TerrainItemPtr = itemPtr;
	alien->Coord.y += FLYER_ALTITUDE;
	alien->OldCoord = alien->Coord;
	alien->StateTimer = 1.0f + RandomFloat() * 2.0f;
	alien->OrbitAngle = RandomFloat() * PI2;
	alien->OrbitSpin = MyRandomLong() & 1;
	UpdateObjectTransforms(alien);
	return true;
}


#pragma mark - Squad

/******************* SQUAD MEMBER DIED *********************/

void AlienSquadMemberDied(ObjNode *alien)
{
	if (gSquad[alien->SquadSlot] != alien)						// already counted
		return;

	gSquad[alien->SquadSlot] = nil;
	gSquadHasBroken = true;
	gSquadLeft--;

	if (gSquadLeft == 0)
		DisplayHelpMessage(HELP_MESSAGE_SQUADDEFEATED, 6.0f, true);
}


/******************* PLACE SQUAD MEMBER *********************/

static void GetSquadSlotCoord(const ObjNode *leader, int slot, float *x, float *z)
{
	float right = (slot % SQUAD_COLUMNS - (SQUAD_COLUMNS - 1) * .5f) * SQUAD_SPACING;
	float back = (slot / SQUAD_COLUMNS - (SQUAD_ROWS - 1) * .5f) * SQUAD_SPACING;
	float s = sinf(leader->Rot.y), c = cosf(leader->Rot.y);

	*x = leader->Coord.x + right * c + back * s;
	*z = leader->Coord.z - right * s + back * c;
}

static void MoveSquadMember_Marching(ObjNode *alien)
{
	ObjNode* leader = alien->ChainHead;							// the invisible controller
	float x, z;

	if (gSquadHasBroken || leader == nil)
	{
		alien->ChainHead = nil;
		alien->MoveCall = MoveBrainAlien;
		alien->SpecialF[2] = .5f + RandomFloat() * 4.0f;		// spread out the brain waves
		if (alien->Skeleton->AnimNum == 1)
			MorphToSkeletonAnim(alien->Skeleton, 5, 4);			// walk -> run
		return;
	}

	GetObjectInfo(alien);

	if (alien->ColorFilter.a < 1.0f)							// beaming in
	{
		alien->ColorFilter.a = SDL_min(alien->ColorFilter.a + gFramesPerSecondFrac * 1.2f, 1.0f);
	}

	GetSquadSlotCoord(leader, alien->SquadSlot, &x, &z);
	gCoord.x = x;
	gCoord.z = z;
	gCoord.y = GetTerrainY(x, z) - alien->BottomOff;
	gDelta.x = gDelta.y = gDelta.z = 0;
	alien->Rot.y = leader->Rot.y;

	if (leader->Timer > 1.2f && alien->Skeleton->AnimNum == 0)
	{
		MorphToSkeletonAnim(alien->Skeleton, 1, 6);				// everybody starts walking on the same frame
		alien->Skeleton->AnimSpeed = SQUAD_MARCH_SPEED * .01f;
	}

	UpdateBrainAlien(alien);
}


/******************* MOVE SQUAD CONTROLLER *********************/

static void MoveAlienSquad(ObjNode *leader)
{
	float fps = gFramesPerSecondFrac;
	float distance = CalcDistance(leader->Coord.x, leader->Coord.z, gPlayerInfo.coord.x, gPlayerInfo.coord.z);

			/* WAIT FOR THE PLAYER */

	if (!gSquadHasArrived)
	{
		if (TrackTerrainItem(leader))
		{
			DeleteObject(leader);
			return;
		}

		if (distance > SQUAD_WAKE_DIST || !gPlayerHasLanded || gPlayerIsDead)
			return;

		gSquadHasArrived = true;
		leader->TerrainItemPtr = nil;							// happens only once
		leader->Timer = 0;
		leader->Rot.y = CalcYAngleFromPointToPoint(0, leader->Coord.x, leader->Coord.z, gPlayerInfo.coord.x, gPlayerInfo.coord.z);

		for (int i = 0; i < SQUAD_COLUMNS * SQUAD_ROWS; i++)
		{
			float x, z;
			GetSquadSlotCoord(leader, i, &x, &z);

			ObjNode* alien = MakeBlueAlien(SKELETON_TYPE_BRAINALIEN, ENEMY_KIND_SQUADALIEN, x, z, BLUEALIEN_SCALE, MoveSquadMember_Marching);
			alien->Rot.y = leader->Rot.y;
			alien->ColorFilter.a = .05f;
			alien->SquadSlot = i;
			alien->ChainHead = leader;
			gSquad[i] = alien;

			MakeSparkExplosion(x, alien->Coord.y, z, 250, .8f, PARTICLE_SObjType_BlueSpark, 40);
		}

		PlayEffect3D(EFFECT_TELEPORTHUMAN, &leader->Coord);
		DisplayHelpMessage(HELP_MESSAGE_SQUAD, 5.0f, true);
		return;
	}

			/* MARCH TOWARD THE PLAYER */

	leader->Timer += fps;

	if (leader->Timer > 1.2f)
	{
		OGLPoint3D coord = leader->Coord;
		TurnObjectTowardTarget(leader, &coord, gPlayerInfo.coord.x, gPlayerInfo.coord.z, .35f, false);
		leader->Coord.x -= sinf(leader->Rot.y) * SQUAD_MARCH_SPEED * fps;
		leader->Coord.z -= cosf(leader->Rot.y) * SQUAD_MARCH_SPEED * fps;
	}

			/* SEE IF CHARGE: PLAYER IS NEAR, OR SOMEBODY GOT HIT, OR WALKED TOO LONG */

	if (distance < SQUAD_BREAK_DIST || leader->Timer > SQUAD_MAX_MARCH_TIME)
		gSquadHasBroken = true;

	for (int i = 0; i < SQUAD_COLUMNS * SQUAD_ROWS; i++)
	{
		if (gSquad[i] && gSquad[i]->Health < BLUEALIEN_HEALTH)
			gSquadHasBroken = true;
	}

	if (gSquadHasBroken)
	{
		for (int i = 0; i < SQUAD_COLUMNS * SQUAD_ROWS; i++)
		{
			if (gSquad[i])
			{
				gSquad[i]->ChainHead = nil;
				gSquad[i]->ColorFilter.a = 1;
			}
		}
		DeleteObject(leader);
	}
}


/******************* ADD SQUAD *********************/

Boolean AddAlienSquad(TerrainItemEntryType *itemPtr, long x, long z)
{
	if (gSquadHasArrived)
		return false;

	NewObjectDefinitionType def =
	{
		.genre		= EVENT_GENRE,
		.coord		= {x, GetTerrainY(x, z), z},
		.slot		= ENEMY_SLOT - 1,							// moves before the aliens
		.moveCall	= MoveAlienSquad,
		.scale		= 1,
	};
	ObjNode* leader = MakeNewObject(&def);
	leader->TerrainItemPtr = itemPtr;
	return true;
}
