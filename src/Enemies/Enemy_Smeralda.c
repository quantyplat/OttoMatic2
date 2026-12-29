// ENEMY: ALIENS OF SMERALDA
//   - Muscle alien: twice the health and twice the damage of a classic alien, shoots brain waves
//     from his right hand in quick bursts, punches whoever comes close
//   - Emerald dragon: guards the way to the rocket, breathes a green ray
// (The farmers are classic brain aliens with another skeleton.)
// This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"

/****************************/
/*    CONSTANTS             */
/****************************/

#define	MUSCLE_SCALE			2.35f
#define	MUSCLE_HEALTH			1.4f			// classic alien: .7
#define	MUSCLE_WAVE_DAMAGE		.16f			// classic alien: .08
#define	MUSCLE_PUNCH_DAMAGE		.2f				// classic alien's head butt: .1
#define	MUSCLE_WAKE_DIST		(IN_THRONE_HALL ? HALL_CHASE_DIST : 2600.0f)
#define	MUSCLE_SHOOT_DIST		1700.0f
#define	MUSCLE_KEEP_DIST		800.0f			// likes to shoot from here
#define	MUSCLE_PUNCH_DIST		330.0f
#define	MUSCLE_PUNCH_REACH		370.0f
#define	MUSCLE_WALK_SPEED		260.0f
#define	MUSCLE_RUN_SPEED		430.0f
#define	MUSCLE_TURN_SPEED		3.4f
#define	MUSCLE_WAVE_SPACING		.13f			// classic alien: .2
#define	MUSCLE_AIM_TIME			.35f
#define	MUSCLE_BURST_TIME		.85f
#define	MUSCLE_PUNCH_HIT_TIME	.43f			// when the fist arrives in the animation

#define	DRAGON_SCALE			3.0f
#define	DRAGON_HEALTH			5.0f			// 10 stun pulse bullets
#define	DRAGON_RAY_DAMAGE		.24f			// 3 classic brain waves
#define	DRAGON_WAKE_DIST		2700.0f
#define	DRAGON_WALK_SPEED		330.0f
#define	DRAGON_NEAR_DIST		650.0f			// steps back when closer
#define	DRAGON_FAR_DIST			1250.0f
#define	DRAGON_RAY_LENGTH		3600.0f
#define	DRAGON_RAY_WIDTH		105.0f			// what is drawn (63) and half of Otto
#define	DRAGON_RAY_START		1.15f			// seconds after he breathes in
#define	DRAGON_RAY_END			2.45f
#define	DRAGON_AIM_LOCK			.35f			// stops turning this long before the ray
#define	DRAGON_RAY_TURN_SPEED	.24f
#define	DRAGON_LEASH			2750.0f			// can't go farther than this from the middle of the arena

enum
{
	MUSCLE_ANIM_STAND,
	MUSCLE_ANIM_WALK,
	MUSCLE_ANIM_DEATH,
	MUSCLE_ANIM_SHOOT,							// (same number as the brain attack: keeps its sound)
	MUSCLE_ANIM_GETHIT,
	MUSCLE_ANIM_RUN,
	MUSCLE_ANIM_PUNCH
};

enum
{
	DRAGON_ANIM_STAND,
	DRAGON_ANIM_WALK,
	DRAGON_ANIM_BREATHE,
	DRAGON_ANIM_DEATH = 7,
	DRAGON_ANIM_ANGRY
};

#define	MUSCLE_JOINT_RIGHTHAND	16
#define	DRAGON_JOINT_HEAD		7

		// (SpecialF 0..4 belong to the shared brain alien code)

#define	StateTimer				Timer
#define	WaveTimer				SpecialF[0]
#define	SparkTimer				SpecialF[4]
#define	ShootDelay				SpecialF[5]
#define	HasPunched				Flag[0]

#define	BreathTimer				SpecialF[0]
#define	BreathDelay				SpecialF[1]
#define	RedTimer				SpecialF[2]
#define	RoarTimer				SpecialF[3]
#define	IsAwake					Flag[0]
#define	RayHasHit				Flag[1]
#define	WasHurtBadly			Flag[2]

static float	gDragonHealth;
static Boolean	gDragonIsDead;

static Boolean HurtDragon(ObjNode* dragon, float damage);


/******************* INIT *********************/

void InitSmeraldaEnemies(void)
{
	gDragonHealth = DRAGON_HEALTH;
	gDragonIsDead = false;
}

Boolean IsDragonDefeated(void)
{
	return gDragonIsDead;
}

static Boolean CanSeePlayer(void)
{
	return gPlayerHasLanded
		&& !gPlayerIsDead
		&& !SeeIfLineSegmentHitsAnything(&gCoord, &gPlayerInfo.coord, nil, CTYPE_FENCE|CTYPE_BLOCKRAYS);
}


#pragma mark - Muscle alien

/******************* SHOOT FROM THE RIGHT HAND *********************/

static void ShootHandWave(ObjNode* alien)
{
	static const OGLPoint3D palm = {0, -22, -14};
	OGLPoint3D from;

	FindCoordOnJoint(alien, MUSCLE_JOINT_RIGHTHAND, &palm, &from);

	ObjNode* wave = MakeBrainWave(alien, &from, MUSCLE_WAVE_DAMAGE, true);
	wave->Scale.x = wave->Scale.y = wave->Scale.z = .42f;
	wave->ColorFilter = (OGLColorRGBA) {.45f, 1, .5f, .999f};

	MakeSparkExplosion(from.x, from.y, from.z, 130, .5f, PARTICLE_SObjType_GreenSpark, 0);
}


/******************* THE PUNCH ARRIVES *********************/

static void LandPunch(ObjNode* alien, float distance, float angle)
{
	if (gPlayerIsDead || distance > MUSCLE_PUNCH_REACH || angle > .9f
		|| fabsf(gPlayerInfo.coord.y - gCoord.y) > 260.0f || gPlayerInfo.invincibilityTimer > 0.0f)
		return;

	alien->Damage = MUSCLE_PUNCH_DAMAGE;
	if (PlayerGotHit(alien, 0))
	{
		PlayEffect3D(EFFECT_PUNCHHIT, &gPlayerInfo.coord);
		MakeSparkExplosion(gPlayerInfo.coord.x, gPlayerInfo.coord.y + 40, gPlayerInfo.coord.z, 300, 1, PARTICLE_SObjType_GreenSpark, 0);
		if (gPlayerInfo.objNode)
		{
			gPlayerInfo.objNode->Delta.x *= 1.4f;
			gPlayerInfo.objNode->Delta.z *= 1.4f;
		}
	}
}


/******************* MOVE MUSCLE ALIEN *********************/

static void SetMuscleAnim(ObjNode* alien, int anim, float speed)
{
	if (alien->Skeleton->AnimNum != anim)
		MorphToSkeletonAnim(alien->Skeleton, anim, 6);
	alien->Skeleton->AnimSpeed = speed;
}

static void MoveMuscleAlien(ObjNode* alien)
{
	float fps = gFramesPerSecondFrac;

	if (TrackTerrainItem(alien))
	{
		DeleteEnemy(alien);
		return;
	}

	GetObjectInfo(alien);

	float distance = CalcDistance(gCoord.x, gCoord.z, gPlayerInfo.coord.x, gPlayerInfo.coord.z);
	int anim = alien->Skeleton->AnimNum;

	switch (anim)
	{
		case MUSCLE_ANIM_DEATH:
			MoveBrainAlien_Death(alien);
			return;

		case MUSCLE_ANIM_GETHIT:
			MoveBrainAlien_GotHit(alien);
			return;
	}

	float angle = TurnObjectTowardTarget(alien, &gCoord, gPlayerInfo.coord.x, gPlayerInfo.coord.z, MUSCLE_TURN_SPEED, false);
	Boolean onGround = (alien->StatusBits & STATUS_BIT_ONGROUND) != 0;

	alien->StateTimer += fps;

	switch (anim)
	{
				/* ONE QUICK BURST FROM THE RIGHT HAND */

		case MUSCLE_ANIM_SHOOT:
			ApplyFrictionToDeltas(3000, &gDelta);
			if (alien->StateTimer > MUSCLE_AIM_TIME)
			{
				alien->WaveTimer -= fps;
				if (alien->WaveTimer <= 0.0f)
				{
					alien->WaveTimer += MUSCLE_WAVE_SPACING;
					ShootHandWave(alien);
				}
			}
			if (alien->StateTimer > MUSCLE_AIM_TIME + MUSCLE_BURST_TIME)
			{
				alien->ShootDelay = .8f + RandomFloat() * .6f;
				SetMuscleAnim(alien, MUSCLE_ANIM_STAND, 1);
			}
			break;

				/* PUNCH */

		case MUSCLE_ANIM_PUNCH:
			ApplyFrictionToDeltas(3000, &gDelta);
			if (!alien->HasPunched && alien->StateTimer > MUSCLE_PUNCH_HIT_TIME)
			{
				alien->HasPunched = true;
				LandPunch(alien, distance, angle);
			}
			if (alien->Skeleton->AnimHasStopped)
			{
				alien->ShootDelay = SDL_max(alien->ShootDelay, .4f);
				SetMuscleAnim(alien, MUSCLE_ANIM_STAND, 1);
			}
			break;

				/* LOOK FOR TROUBLE */

		default:
			alien->ShootDelay -= fps;

			if (distance < MUSCLE_WAKE_DIST && distance > MUSCLE_KEEP_DIST)
			{
				Boolean run = distance > MUSCLE_SHOOT_DIST;
				float speed = run ? MUSCLE_RUN_SPEED : MUSCLE_WALK_SPEED;
				SetMuscleAnim(alien, run ? MUSCLE_ANIM_RUN : MUSCLE_ANIM_WALK, speed * (run ? .0024f : .0065f));
				gDelta.x = -sinf(alien->Rot.y) * speed;
				gDelta.z = -cosf(alien->Rot.y) * speed;
			}
			else
			{
				SetMuscleAnim(alien, MUSCLE_ANIM_STAND, 1);
				if (onGround)
					ApplyFrictionToDeltas(2500, &gDelta);
			}

			if (gPlayerInfo.invincibilityTimer <= 0.0f && onGround && distance < MUSCLE_SHOOT_DIST && CanSeePlayer())
			{
				if (distance < MUSCLE_PUNCH_DIST && angle < PI/4)
				{
					alien->StateTimer = 0;
					alien->HasPunched = false;
					SetMuscleAnim(alien, MUSCLE_ANIM_PUNCH, 1);
					PlayEffect_Parms3D(EFFECT_HEADSWOOSH, &gCoord, NORMAL_CHANNEL_RATE * 4 / 5, 1.2f);
				}
				else if (alien->ShootDelay <= 0.0f && angle < PI/6)
				{
					alien->StateTimer = 0;
					alien->WaveTimer = 0;
					SetMuscleAnim(alien, MUSCLE_ANIM_SHOOT, 1);
				}
			}
			break;
	}

	gDelta.y -= ENEMY_GRAVITY * fps;
	MoveEnemy(alien);

			/* DON'T WALK INTO THE LAKE */

	float waterY;
	if (GetWaterY(gCoord.x, gCoord.z, &waterY) && !GetWaterY(alien->OldCoord.x, alien->OldCoord.z, &waterY))
	{
		gCoord.x = alien->OldCoord.x;
		gCoord.z = alien->OldCoord.z;
		gDelta.x = gDelta.z = 0;
	}

	if (DoEnemyCollisionDetect(alien, DEFAULT_ENEMY_COLLISION_CTYPES, false))
		return;

	UpdateBrainAlien(alien);
}

static Boolean AddMuscleAlien(TerrainItemEntryType* itemPtr, float x, float z)
{
	ObjNode* alien = MakeEnemySkeleton(SKELETON_TYPE_MUSCLEALIEN, x, z, MUSCLE_SCALE, RandomFloat() * PI2, MoveMuscleAlien);

	alien->TerrainItemPtr	= itemPtr;
	alien->Health			= MUSCLE_HEALTH;
	alien->Damage			= MUSCLE_PUNCH_DAMAGE;
	alien->Kind				= ENEMY_KIND_MUSCLEALIEN;
	alien->ShootDelay		= .3f + RandomFloat();

	CreateCollisionBoxFromBoundingBox(alien, .8f, 1);
	CalcNewTargetOffsets(alien, 50);
	SetBrainAlienWeaponHandlers(alien);
	AttachShadowToObject(alien, SHADOW_TYPE_CIRCULAR, 13, 13, false);			// (no glow: it would hide his muscles)

	gNumEnemies++;
	gNumEnemyOfKind[ENEMY_KIND_MUSCLEALIEN]++;
	return true;
}


#pragma mark - Farmer alien

static Boolean AddFarmerAlien(TerrainItemEntryType* itemPtr, float x, float z)
{
	ObjNode* alien = MakeBrainAlienOfType(SKELETON_TYPE_FARMERALIEN, x, z);
	alien->TerrainItemPtr = itemPtr;
	alien->Rot.y = RandomFloat() * PI2;
	return true;
}


#pragma mark - Dragon

/******************* THE RAY *********************/
//
// Lives as long as the breath. It comes out of the mouth, straight ahead, tilted toward the player.
//

static void AimDragonRay(ObjNode* dragon, ObjNode* ray)
{
	static const OGLPoint3D mouth = {0, -26, -62};
	OGLPoint3D from;
	float flicker = 1.0f + .25f * sinf(dragon->BreathTimer * 60.0f);

	FindCoordOnJoint(dragon, DRAGON_JOINT_HEAD, &mouth, &from);

	float ahead = SDL_max(CalcDistance(from.x, from.z, gPlayerInfo.coord.x, gPlayerInfo.coord.z), 200.0f);
	OGLVector3D aim = {-sinf(dragon->Rot.y) * ahead, gPlayerInfo.coord.y - from.y, -cosf(dragon->Rot.y) * ahead};
	aim.y = SDL_min(aim.y, ahead * .5f);
	OGLVector3D_Normalize(&aim, &aim);

			/* IT STOPS AT THE GROUND */

	float length = 0;
	while (length < DRAGON_RAY_LENGTH)
	{
		length += 60.0f;
		float x = from.x + aim.x * length, z = from.z + aim.z * length;
		if (from.y + aim.y * length < GetTerrainY(x, z))
			break;
	}

	OGLPoint3D end = {from.x + aim.x * length, from.y + aim.y * length, from.z + aim.z * length};

	ray->Coord = from;
	ray->Rot.y = dragon->Rot.y;
	ray->Rot.x = asinf(aim.y);
	ray->Scale = (OGLVector3D) {2.1f * flicker, 2.1f * flicker, length * .01f};
	UpdateObjectTransforms(ray);

			/* SPARKS WHERE IT ENDS */

	dragon->SparkTimer -= gFramesPerSecondFrac;
	if (dragon->SparkTimer <= 0.0f)
	{
		dragon->SparkTimer = .09f;
		MakeSparkExplosion(end.x, end.y + 10, end.z, 280, .8f, PARTICLE_SObjType_GreenSpark, 0);
		MakePuff(&end, 25, PARTICLE_SObjType_GreenFumes, GL_SRC_ALPHA, GL_ONE, 1.2f);
	}

			/* DOES IT TOUCH THE PLAYER? */

	if (dragon->RayHasHit || gPlayerIsDead || gPlayerInfo.invincibilityTimer > 0.0f)
		return;

			/* (HIS WHOLE BODY COUNTS, FROM FEET TO HEAD: WHAT LOOKS LIKE A HIT MUST BE A HIT) */

	float gap = DRAGON_RAY_LENGTH;
	for (int i = 0; i <= 4; i++)
	{
		const ObjNode* otto = gPlayerInfo.objNode;
		OGLPoint3D body = gPlayerInfo.coord;
		body.y += otto->BBox.min.y + (otto->BBox.max.y - otto->BBox.min.y) * i * .25f;

		OGLVector3D v = {body.x - from.x, body.y - from.y, body.z - from.z};
		float t = ClampFloat(v.x * aim.x + v.y * aim.y + v.z * aim.z, 0, length);	// (OGLVector3D_Dot is only for unit vectors)
		gap = SDL_min(gap, CalcDistance3D(from.x + aim.x * t, from.y + aim.y * t, from.z + aim.z * t, body.x, body.y, body.z));
	}

	if (gap < DRAGON_RAY_WIDTH)
	{
		ray->Damage = DRAGON_RAY_DAMAGE;
		if (PlayerGotHit(ray, 0))
		{
			dragon->RayHasHit = true;									// one breath hurts only once
			MakeSparkExplosion(gPlayerInfo.coord.x, gPlayerInfo.coord.y, gPlayerInfo.coord.z, 350, 1, PARTICLE_SObjType_GreenSpark, 0);
			PlayEffect3D(EFFECT_ACIDSIZZLE, &gPlayerInfo.coord);
		}
	}
}

static void StopDragonRay(ObjNode* dragon)
{
	if (dragon->ChainNode)
	{
		DeleteObject(dragon->ChainNode);
		dragon->ChainNode = nil;
	}
	StopAChannel(&dragon->EffectChannel);
}


/******************* MOVE DRAGON *********************/

static void RoarDragon(ObjNode* dragon)
{
	StopDragonRay(dragon);
	MorphToSkeletonAnim(dragon->Skeleton, DRAGON_ANIM_ANGRY, 4);
	dragon->RoarTimer = 1.9f;
	PlayEffect_Parms3D(EFFECT_LIZARDROAR, &dragon->Coord, NORMAL_CHANNEL_RATE * 3 / 4, 2.0f);
	Rumble(.5f, 500);
}

static void MoveDragon(ObjNode* dragon)
{
	float fps = gFramesPerSecondFrac;
	int anim = dragon->Skeleton->AnimNum;

	if (TrackTerrainItem(dragon))
	{
		StopDragonRay(dragon);
		DeleteEnemy(dragon);
		return;
	}

	GetObjectInfo(dragon);

	float distance = CalcDistance(gCoord.x, gCoord.z, gPlayerInfo.coord.x, gPlayerInfo.coord.z);
	Boolean playerIsHere = gPlayerHasLanded && !gPlayerIsDead
			&& CalcDistance(dragon->InitCoord.x, dragon->InitCoord.z, gPlayerInfo.coord.x, gPlayerInfo.coord.z) < DRAGON_LEASH + 1400.0f;

			/* REDDENS WHEN HIT */

	dragon->RedTimer = SDL_max(dragon->RedTimer - fps, 0.0f);
	dragon->ColorFilter.g = dragon->ColorFilter.b = 1.0f - .65f * SDL_min(dragon->RedTimer * 6.0f, 1.0f);

	switch (anim)
	{
		case DRAGON_ANIM_DEATH:
			ApplyFrictionToDeltas(1500, &gDelta);
			break;

		case DRAGON_ANIM_ANGRY:
			ApplyFrictionToDeltas(3000, &gDelta);
			TurnObjectTowardTarget(dragon, &gCoord, gPlayerInfo.coord.x, gPlayerInfo.coord.z, 1.0f, false);
			dragon->RoarTimer -= fps;
			if (dragon->RoarTimer <= 0.0f)
				MorphToSkeletonAnim(dragon->Skeleton, DRAGON_ANIM_STAND, 4);
			break;

				/* BREATHE */

		case DRAGON_ANIM_BREATHE:
		{
			ApplyFrictionToDeltas(3000, &gDelta);
			dragon->BreathTimer += fps;
			Boolean shooting = dragon->BreathTimer > DRAGON_RAY_START && dragon->BreathTimer < DRAGON_RAY_END;

					/* HE STOPS AIMING JUST BEFORE HE SHOOTS, THEN TURNS SLOWLY: RUN AROUND HIM! */

			TurnObjectTowardTarget(dragon, &gCoord, gPlayerInfo.coord.x, gPlayerInfo.coord.z, shooting ? DRAGON_RAY_TURN_SPEED : dragon->BreathTimer < DRAGON_RAY_START - DRAGON_AIM_LOCK ? 1.3f : 0, false);

			if (shooting)
			{
				if (!dragon->ChainNode)
				{
					NewObjectDefinitionType def =
					{
						.group	= MODEL_GROUP_LEVELSPECIFIC,
						.type	= SMERALDA_ObjType_Beam,
						.coord	= gCoord,
						.flags	= STATUS_BIT_GLOW | STATUS_BIT_NOLIGHTING | STATUS_BIT_NOZWRITES | STATUS_BIT_KEEPBACKFACES | STATUS_BIT_NOFOG | STATUS_BIT_DONTCULL | STATUS_BIT_ROTXZY,
						.slot	= SLOT_OF_DUMB + 30,
						.scale	= 1,
					};
					dragon->ChainNode = MakeNewDisplayGroupObject(&def);
					dragon->ChainNode->ColorFilter.a = .8f;
				}
				if (dragon->EffectChannel == -1)
					dragon->EffectChannel = PlayEffect_Parms3D(EFFECT_FIREBREATH, &gCoord, NORMAL_CHANNEL_RATE * 5 / 4, 1.6f);
				else
					Update3DSoundChannel(EFFECT_FIREBREATH, &dragon->EffectChannel, &gCoord);
			}
			else
				StopDragonRay(dragon);

			if (dragon->BreathTimer > DRAGON_RAY_END && dragon->Skeleton->AnimHasStopped)
			{
				dragon->BreathDelay = dragon->WasHurtBadly ? .8f : 1.5f;
				MorphToSkeletonAnim(dragon->Skeleton, DRAGON_ANIM_STAND, 3);
			}
			break;
		}

				/* STAND & WALK */

		default:
		{
			if (!playerIsHere || (!dragon->IsAwake && distance > DRAGON_WAKE_DIST))
			{
				ApplyFrictionToDeltas(2500, &gDelta);
				if (anim != DRAGON_ANIM_STAND)
					MorphToSkeletonAnim(dragon->Skeleton, DRAGON_ANIM_STAND, 4);
				break;
			}

			if (!dragon->IsAwake)
			{
				dragon->IsAwake = true;
				RoarDragon(dragon);
				break;
			}

			float angle = TurnObjectTowardTarget(dragon, &gCoord, gPlayerInfo.coord.x, gPlayerInfo.coord.z, 1.7f, false);
			float speed = distance > DRAGON_FAR_DIST ? DRAGON_WALK_SPEED : distance < DRAGON_NEAR_DIST ? -DRAGON_WALK_SPEED * .8f : 0;

			if (speed != 0.0f)
			{
				if (anim != DRAGON_ANIM_WALK)
					MorphToSkeletonAnim(dragon->Skeleton, DRAGON_ANIM_WALK, 4);
				dragon->Skeleton->AnimSpeed = 1.3f;
				gDelta.x = -sinf(dragon->Rot.y) * speed;
				gDelta.z = -cosf(dragon->Rot.y) * speed;
			}
			else
			{
				if (anim != DRAGON_ANIM_STAND)
					MorphToSkeletonAnim(dragon->Skeleton, DRAGON_ANIM_STAND, 4);
				ApplyFrictionToDeltas(2500, &gDelta);
			}

			dragon->BreathDelay -= fps;
			if (dragon->BreathDelay <= 0.0f && angle < .5f && distance < DRAGON_RAY_LENGTH * .8f)
			{
				dragon->BreathTimer = 0;
				dragon->RayHasHit = false;
				MorphToSkeletonAnim(dragon->Skeleton, DRAGON_ANIM_BREATHE, 3);
				dragon->Skeleton->AnimSpeed = .72f;
				PlayEffect_Parms3D(EFFECT_LIZARDINHALE, &gCoord, NORMAL_CHANNEL_RATE, 1.8f);
			}
			break;
		}
	}

	gDelta.y -= ENEMY_GRAVITY * fps;
	MoveEnemy(dragon);

			/* STAY IN THE ARENA */

	float dx = gCoord.x - dragon->InitCoord.x, dz = gCoord.z - dragon->InitCoord.z;
	float away = sqrtf(dx * dx + dz * dz);
	if (away > DRAGON_LEASH)
	{
		gCoord.x = dragon->InitCoord.x + dx * DRAGON_LEASH / away;
		gCoord.z = dragon->InitCoord.z + dz * DRAGON_LEASH / away;
	}

	if (DoEnemyCollisionDetect(dragon, anim == DRAGON_ANIM_DEATH ? DEATH_ENEMY_COLLISION_CTYPES : DEFAULT_ENEMY_COLLISION_CTYPES, false))
		return;

	UpdateEnemy(dragon);

	if (dragon->ChainNode)
		AimDragonRay(dragon, dragon->ChainNode);
}


/******************* HURT DRAGON *********************/

static void KillDragon(ObjNode* dragon)
{
	OGLPoint3D where = {dragon->Coord.x, dragon->Coord.y, dragon->Coord.z};

	StopDragonRay(dragon);
	gDragonIsDead = true;

	dragon->CType = CTYPE_MISC;
	dragon->CBits = 0;
	dragon->BottomOff = -23.0f * DRAGON_SCALE;							// lies on his belly
	for (int i = 0; i < NUM_WEAPON_TYPES; i++)
		dragon->HitByWeaponHandler[i] = nil;
	dragon->HitByJumpJetHandler = nil;
	dragon->HurtCallback = nil;
	dragon->TerrainItemPtr = nil;										// dont ever come back

	MorphToSkeletonAnim(dragon->Skeleton, DRAGON_ANIM_DEATH, 4);
	PlayEffect_Parms3D(EFFECT_LIZARDROAR, &dragon->Coord, NORMAL_CHANNEL_RATE / 2, 2.0f);
	SpewAtoms(&where, 3, 3, 6, false);
	MakeSparkExplosion(where.x, where.y + 100, where.z, 700, 1.4f, PARTICLE_SObjType_GreenSpark, 0);
	DragonWasDefeated();
}

static Boolean HurtDragon(ObjNode* dragon, float damage)
{
	if (gDragonIsDead)
		return false;

	dragon->Health -= damage;
	gDragonHealth = dragon->Health;										// he doesn't recover if Otto goes away
	dragon->RedTimer = .35f;
	dragon->IsAwake = true;

	if (dragon->Health <= .001f)
	{
		KillDragon(dragon);
		return true;
	}

	if (!dragon->WasHurtBadly && dragon->Health < DRAGON_HEALTH * .5f)		// from now on he breathes more often
	{
		dragon->WasHurtBadly = true;
		RoarDragon(dragon);
	}
	else
		PlayEffect_Parms3D(EFFECT_LIZARDROAR, &dragon->Coord, NORMAL_CHANNEL_RATE * 3 / 2, .7f);

	return false;
}

static Boolean DragonHitByWeapon(ObjNode* weapon, ObjNode* dragon, OGLPoint3D* where, OGLVector3D* delta)
{
	(void) where;
	(void) delta;
	HurtDragon(dragon, weapon ? weapon->Damage : 2.5f);					// (no weapon: it's the supernova)
	return true;
}

static Boolean DragonGotPunched(ObjNode* weapon, ObjNode* dragon, OGLPoint3D* where, OGLVector3D* delta)
{
	(void) weapon;
	(void) where;
	(void) delta;
	HurtDragon(dragon, .4f);
	return true;
}

static void DragonHitByJumpJet(ObjNode* dragon)
{
	HurtDragon(dragon, 1.0f);
}

static Boolean AddDragon(TerrainItemEntryType* itemPtr, float x, float z)
{
	if (gDragonIsDead)
		return true;

	ObjNode* dragon = MakeEnemySkeleton(SKELETON_TYPE_EMERALDDRAGON, x, z, DRAGON_SCALE, -.4f, MoveDragon);

	dragon->TerrainItemPtr	= itemPtr;
	dragon->InitCoord		= dragon->Coord;
	dragon->Health			= gDragonHealth;
	dragon->WasHurtBadly	= gDragonHealth < DRAGON_HEALTH * .5f;
	dragon->Damage			= .1f;
	dragon->Kind			= ENEMY_KIND_EMERALDDRAGON;
	dragon->BreathDelay		= .3f;
	dragon->EffectChannel	= -1;

	SetObjectCollisionBounds(dragon, 260, dragon->BBox.min.y, -260, 260, 260, -260);
	CalcNewTargetOffsets(dragon, 60);

	for (int i = 0; i < NUM_WEAPON_TYPES; i++)
		dragon->HitByWeaponHandler[i] = DragonHitByWeapon;
	dragon->HitByWeaponHandler[WEAPON_TYPE_FIST] = DragonGotPunched;
	dragon->HitByJumpJetHandler = DragonHitByJumpJet;
	dragon->HurtCallback = HurtDragon;

	AttachShadowToObject(dragon, SHADOW_TYPE_CIRCULAR, 26, 40, false);

	gNumEnemies++;
	gNumEnemyOfKind[ENEMY_KIND_EMERALDDRAGON]++;
	return true;
}


/******************* ADD *********************/

Boolean AddSmeraldaEnemy(TerrainItemEntryType* itemPtr, float x, float z)
{
	if (gNumEnemies >= gMaxEnemies)
		return false;

	switch (itemPtr->parm[0])
	{
		case SMERALDA_KIND_FARMER:		return AddFarmerAlien(itemPtr, x, z);
		case SMERALDA_KIND_MUSCLE:		return AddMuscleAlien(itemPtr, x, z);
		case SMERALDA_KIND_DRAGON:		return AddDragon(itemPtr, x, z);
	}
	return true;
}
