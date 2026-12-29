// ENEMY_AMBRA.C
// The living rocks of Ambra: they look like boulders until Otto comes near. They throw stones with both hands,
// and when they break two small rocks roll out of them.
// This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"

#define	GOLEM_HEALTH			1.6f				// 4 punches
#define	GOLEM_WAKE_DIST			1750.0f
#define	GOLEM_THROW_DIST		1400.0f
#define	GOLEM_KEEP_DIST			620.0f
#define	GOLEM_WALK_SPEED		190.0f
#define	GOLEM_TURN_SPEED		2.6f
#define	GOLEM_STAND_Y			168.0f				// middle of the body above the ground
#define	GOLEM_SLEEP_Y			72.0f
#define	GOLEM_AIM_TIME			.75f				// lifts the stone for this long
#define	GOLEM_THROW_TIME		.35f
#define	GOLEM_LEASH				PX(260)

#define	STONE_DAMAGE			.12f
#define	STONE_GRAVITY			1500.0f
#define	STONE_REACH				115.0f

#define	SMALL_DAMAGE			.10f
#define	SMALL_SPEED				560.0f
#define	SMALL_RADIUS			58.0f
#define	SMALL_LIFE				11.0f

#define	PX(p)					((p) * MAP2UNIT_VALUE)

enum { GOLEM_SLEEP, GOLEM_WALK, GOLEM_AIM, GOLEM_THROW };

#define	StateTimer				Timer
#define	WakeUp					SpecialF[0]			// 0 = a boulder, 1 = on his feet
#define	StepPhase				SpecialF[1]
#define	ThrowDelay				SpecialF[2]
#define	RedTimer				SpecialF[3]
#define	ArmAngle				SpecialF[4]

#define	Life					Timer
#define	HopPhase				SpecialF[0]

static Boolean HurtGolem(ObjNode* golem, float damage);


/******************* HELPERS *********************/

static ObjNode* MakePart(int type, const OGLPoint3D* where, float scale, float rot, int slot, uint32_t flags, void (*moveCall)(ObjNode*))
{
	NewObjectDefinitionType def =
	{
		.group		= MODEL_GROUP_LEVELSPECIFIC,
		.type		= type,
		.coord		= *where,
		.flags		= flags,
		.slot		= slot,
		.moveCall	= moveCall,
		.rot		= rot,
		.scale		= scale,
	};
	return MakeNewDisplayGroupObject(&def);
}

static Boolean OttoIsAlive(void)
{
	return gPlayerInfo.objNode && gPlayerHasLanded && !gPlayerIsDead && !gSceneCamera;
}


#pragma mark - Stones

/******************* STONE *********************/

static void BreakStone(ObjNode* stone)
{
	PlayEffect_Parms3D(EFFECT_DEBRISSMASH, &stone->Coord, NORMAL_CHANNEL_RATE * 7 / 4, .5f);
	ExplodeGeometry(stone, 260, SHARD_MODE_BOUNCE | SHARD_MODE_FROMORIGIN, 1, 1.4f);
	DeleteObject(stone);
}

static void MoveStone(ObjNode* stone)
{
	float fps = gFramesPerSecondFrac;

	GetObjectInfo(stone);
	gDelta.y -= STONE_GRAVITY * fps;
	gCoord.x += gDelta.x * fps;
	gCoord.y += gDelta.y * fps;
	gCoord.z += gDelta.z * fps;
	stone->Rot.x -= fps * 7.0f;
	UpdateObject(stone);

	if (OttoIsAlive() && gPlayerInfo.invincibilityTimer <= 0.0f)
	{
		const OGLPoint3D* o = &gPlayerInfo.objNode->Coord;
		if (CalcDistance3D(stone->Coord.x, stone->Coord.y, stone->Coord.z, o->x, o->y, o->z) < STONE_REACH)
		{
			stone->Damage = STONE_DAMAGE;
			if (PlayerGotHit(stone, 0))
			{
				float speed = SDL_max(CalcDistance(0, 0, stone->Delta.x, stone->Delta.z), 1.0f);
				gPlayerInfo.objNode->Delta.x = stone->Delta.x / speed * 600.0f;
				gPlayerInfo.objNode->Delta.z = stone->Delta.z / speed * 600.0f;
				PlayEffect3D(EFFECT_PLAYERCLANG, &stone->Coord);
			}
			BreakStone(stone);
			return;
		}
	}

	if (stone->Coord.y < GetTerrainY(stone->Coord.x, stone->Coord.z) + 24.0f)
		BreakStone(stone);
}

static void ThrowStone(ObjNode* golem)
{
	const ObjNode* otto = gPlayerInfo.objNode;
	OGLPoint3D from = {gCoord.x - sinf(golem->Rot.y) * 90.0f, gCoord.y + 215.0f, gCoord.z - cosf(golem->Rot.y) * 90.0f};
	float t = ClampFloat(CalcDistance(from.x, from.z, otto->Coord.x, otto->Coord.z) / 1000.0f, .45f, 1.5f);
	OGLPoint3D to = {otto->Coord.x + otto->Delta.x * t * .55f, otto->Coord.y, otto->Coord.z + otto->Delta.z * t * .55f};

	ObjNode* stone = MakePart(AMBRA_ObjType_Stone, &from, 1, golem->Rot.y, SLOT_OF_DUMB, 0, MoveStone);
	stone->Delta.x = (to.x - from.x) / t;
	stone->Delta.y = (to.y - from.y) / t + STONE_GRAVITY * t * .5f;
	stone->Delta.z = (to.z - from.z) / t;
	AttachShadowToObject(stone, SHADOW_TYPE_CIRCULAR, 5, 5, false);

	PlayEffect_Parms3D(EFFECT_THROWNSWOOSH, &from, NORMAL_CHANNEL_RATE * 2 / 3, 1.0f);
}


#pragma mark - Small rocks

/******************* SMALL ROCK *********************/

static void BreakSmallRock(ObjNode* rock)
{
	PlayEffect_Parms3D(EFFECT_DEBRISSMASH, &rock->Coord, NORMAL_CHANNEL_RATE * 3 / 2, .8f);
	MakeSparkExplosion(rock->Coord.x, rock->Coord.y, rock->Coord.z, 250, .7f, PARTICLE_SObjType_RedSpark, 0);
	ExplodeGeometry(rock, 350, SHARD_MODE_BOUNCE | SHARD_MODE_FROMORIGIN, 1, 1.1f);
	rock->CType = 0;
	DeleteObject(rock);
}

static Boolean SmallRockHitByWeapon(ObjNode* weapon, ObjNode* rock, OGLPoint3D* where, OGLVector3D* delta)
{
	(void) weapon;
	(void) where;
	(void) delta;
	BreakSmallRock(rock);
	return true;
}

static void SmallRockHitByJumpJet(ObjNode* rock)
{
	BreakSmallRock(rock);
}

static void MoveSmallRock(ObjNode* rock)
{
	float fps = gFramesPerSecondFrac;
	const ObjNode* otto = gPlayerInfo.objNode;

	rock->Life += fps;
	if (rock->Life > SMALL_LIFE)
	{
		BreakSmallRock(rock);
		return;
	}

	GetObjectInfo(rock);

			/* IT ROLLS TOWARD OTTO */

	if (otto && rock->Life > .45f)
	{
		OGLVector2D d = {otto->Coord.x - gCoord.x, otto->Coord.z - gCoord.z};
		OGLVector2D_Normalize(&d, &d);
		float k = SDL_min(fps * 2.2f, 1.0f);
		gDelta.x += (d.x * SMALL_SPEED - gDelta.x) * k;
		gDelta.z += (d.y * SMALL_SPEED - gDelta.z) * k;
	}
	gDelta.y -= 1800.0f * fps;
	gCoord.x += gDelta.x * fps;
	gCoord.y += gDelta.y * fps;
	gCoord.z += gDelta.z * fps;

	HandleCollisions(rock, CTYPE_MISC | CTYPE_FENCE, -.5f);

	float floorY = GetTerrainY(gCoord.x, gCoord.z) + SMALL_RADIUS * .85f;
	if (gCoord.y < floorY)
	{
		gCoord.y = floorY;
		if (gDelta.y < -330.0f)
			PlayEffect_Parms3D(EFFECT_GIANTFOOTSTEP, &gCoord, NORMAL_CHANNEL_RATE * 2, .35f);
		gDelta.y = rock->Life > .45f ? 250.0f : SDL_max(-gDelta.y * .4f, 0);		// small hops
	}

	rock->Rot.y = CalcYAngleFromPointToPoint(rock->Rot.y, 0, 0, gDelta.x, gDelta.z);
	rock->Rot.x -= CalcDistance(0, 0, gDelta.x, gDelta.z) / SMALL_RADIUS * fps;
	UpdateObject(rock);

			/* HITS HIM */

	if (rock->Life > .3f && OttoIsAlive() && gPlayerInfo.invincibilityTimer <= 0.0f
		&& CalcDistance(rock->Coord.x, rock->Coord.z, otto->Coord.x, otto->Coord.z) < SMALL_RADIUS + 72.0f
		&& otto->Coord.y + otto->BottomOff < rock->Coord.y + SMALL_RADIUS)
	{
		rock->Damage = SMALL_DAMAGE;
		if (PlayerGotHit(rock, 0))
		{
			gPlayerInfo.objNode->Delta.x = rock->Delta.x;
			gPlayerInfo.objNode->Delta.z = rock->Delta.z;
		}
		BreakSmallRock(rock);
	}
}

static void MakeSmallRocks(const ObjNode* golem)
{
	for (int side = -1; side <= 1; side += 2)
	{
		float s = sinf(golem->Rot.y), c = cosf(golem->Rot.y);
		OGLPoint3D p = {golem->Coord.x + c * side * 95.0f, golem->Coord.y, golem->Coord.z - s * side * 95.0f};
		ObjNode* rock = MakePart(AMBRA_ObjType_SmallRock, &p, 1, golem->Rot.y, ENEMY_SLOT, STATUS_BIT_ROTXZY, MoveSmallRock);

		rock->Delta = (OGLVector3D) {c * side * 380.0f, 520.0f, -s * side * 380.0f};
		rock->CType = CTYPE_MISC | CTYPE_AUTOTARGETWEAPON | CTYPE_AUTOTARGETJUMP;
		rock->CBits = CBITS_TOUCHABLE;
		SetObjectCollisionBounds(rock, SMALL_RADIUS, -SMALL_RADIUS * .85f, -SMALL_RADIUS, SMALL_RADIUS, SMALL_RADIUS, -SMALL_RADIUS);
		for (int i = 0; i < NUM_WEAPON_TYPES; i++)
			rock->HitByWeaponHandler[i] = SmallRockHitByWeapon;
		rock->HitByJumpJetHandler = SmallRockHitByJumpJet;
		AttachShadowToObject(rock, SHADOW_TYPE_CIRCULAR, 5, 5, false);
	}
}


#pragma mark - Living rock

/******************* PLACE THE LIMBS *********************/
//
// The stones of the body float around the boulder. ChainNode: left arm, right arm, left foot, right foot, stone in the hands
//

static void PlaceLimbs(ObjNode* golem)
{
	float s = sinf(golem->Rot.y), c = cosf(golem->Rot.y);
	float up = golem->WakeUp;
	float groundY = golem->Coord.y - GOLEM_SLEEP_Y - (GOLEM_STAND_Y - GOLEM_SLEEP_Y) * up;
	int i = 0;

	for (ObjNode* part = golem->ChainNode; part; part = part->ChainNode, i++)
	{
		float side = (i & 1) ? 1.0f : -1.0f;
		float swing = sinf(golem->StepPhase) * side;
		float x, y, z;

		if (i < 2)												// arms
		{
			x = side * (145.0f - (1.0f - up) * 70.0f);
			y = golem->Coord.y + 34.0f + sinf(golem->StepPhase * .5f + side) * 5.0f;
			z = 0;
			part->Rot.x = golem->ArmAngle + swing * .35f * (1.0f - SDL_min(golem->ArmAngle, 1.0f));
			part->Scale.x = part->Scale.y = part->Scale.z = .1f + .9f * up;
		}
		else if (i < 4)											// feet
		{
			x = side * 58.0f;
			y = groundY + SDL_max(cosf(golem->StepPhase) * side, 0) * 30.0f * SDL_min(golem->Speed3D * .01f, 1.0f);
			z = swing * -42.0f * SDL_min(golem->Speed3D * .01f, 1.0f);
			part->Scale.x = part->Scale.y = part->Scale.z = .1f + .9f * up;
		}
		else													// stone over his head
		{
			float a = golem->ArmAngle;
			x = 0;
			y = golem->Coord.y + 34.0f - cosf(a) * 190.0f;
			z = -sinf(a) * 190.0f;
			if (golem->Mode == GOLEM_AIM && a > 1.2f)
				part->StatusBits &= ~STATUS_BIT_HIDDEN;
			else
				part->StatusBits |= STATUS_BIT_HIDDEN;
		}

		part->Rot.y = golem->Rot.y;
		part->Coord = (OGLPoint3D) {golem->Coord.x + x * c + z * s, y, golem->Coord.z - x * s + z * c};
		part->ColorFilter = golem->ColorFilter;
		UpdateObjectTransforms(part);
	}
}


/******************* MOVE *********************/

static void SetGolemBounds(ObjNode* golem)
{
	float bottom = GOLEM_SLEEP_Y + (GOLEM_STAND_Y - GOLEM_SLEEP_Y) * golem->WakeUp;
	SetObjectCollisionBounds(golem, 130, -bottom, -125, 125, 125, -125);
}

static void MoveGolem(ObjNode* golem)
{
	float fps = gFramesPerSecondFrac;
	const ObjNode* otto = gPlayerInfo.objNode;

	if (TrackTerrainItem(golem))
	{
		DeleteEnemy(golem);
		return;
	}

	GetObjectInfo(golem);
	golem->StateTimer += fps;
	golem->ThrowDelay -= fps;

	float distance = CalcDistance(gCoord.x, gCoord.z, gPlayerInfo.coord.x, gPlayerInfo.coord.z);
	float arms = 0, speed = 0;

	switch (golem->Mode)
	{
		case GOLEM_SLEEP:
			if (OttoIsAlive() && distance < GOLEM_WAKE_DIST)
			{
				golem->Mode = GOLEM_WALK;
				golem->StateTimer = 0;
				golem->ThrowDelay = 1.3f + RandomFloat() * .8f;
				PlayEffect_Parms3D(EFFECT_MANHOLEROLL, &gCoord, NORMAL_CHANNEL_RATE * 2 / 3, 1.5f);
				OGLPoint3D p = {gCoord.x, gCoord.y - 30.0f, gCoord.z};
				MakePuff(&p, 45, PARTICLE_SObjType_GreySmoke, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, 1.2f);
			}
			break;

		case GOLEM_WALK:
			golem->WakeUp = SDL_min(golem->WakeUp + fps * 1.6f, 1.0f);
			SetGolemBounds(golem);
			TurnObjectTowardTarget(golem, &gCoord, gPlayerInfo.coord.x, gPlayerInfo.coord.z, GOLEM_TURN_SPEED, false);
			if (golem->WakeUp >= 1.0f && distance > GOLEM_KEEP_DIST && distance < 3200.0f
				&& CalcDistance(golem->InitCoord.x, golem->InitCoord.z, gPlayerInfo.coord.x, gPlayerInfo.coord.z) < GOLEM_LEASH)
				speed = GOLEM_WALK_SPEED;
			if (golem->WakeUp >= 1.0f && golem->ThrowDelay <= 0.0f && distance < GOLEM_THROW_DIST && OttoIsAlive())
			{
				golem->Mode = GOLEM_AIM;
				golem->StateTimer = 0;
			}
			break;

		case GOLEM_AIM:
			arms = 2.9f;
			TurnObjectTowardTarget(golem, &gCoord, gPlayerInfo.coord.x, gPlayerInfo.coord.z, GOLEM_TURN_SPEED, false);
			if (golem->StateTimer > GOLEM_AIM_TIME)
			{
				golem->Mode = GOLEM_THROW;
				golem->StateTimer = 0;
				if (otto)
					ThrowStone(golem);
			}
			break;

		case GOLEM_THROW:
			arms = .9f;
			if (golem->StateTimer > GOLEM_THROW_TIME)
			{
				golem->Mode = GOLEM_WALK;
				golem->StateTimer = 0;
				golem->ThrowDelay = 1.2f + RandomFloat() * .9f;
			}
			break;
	}

	golem->ArmAngle += (arms - golem->ArmAngle) * SDL_min(fps * (golem->Mode == GOLEM_THROW ? 18.0f : 7.0f), 1.0f);

			/* WALK */

	float k = SDL_min(fps * 6.0f, 1.0f);
	gDelta.x += (-sinf(golem->Rot.y) * speed - gDelta.x) * k;
	gDelta.z += (-cosf(golem->Rot.y) * speed - gDelta.z) * k;
	gDelta.y -= 3000.0f * fps;
	if (golem->Mode == GOLEM_SLEEP)
		gDelta.x = gDelta.z = 0;

	float before = golem->StepPhase;
	golem->StepPhase += fps * (1.5f + speed * .035f);
	if (speed > 0.0f && (int) (before / PI) != (int) (golem->StepPhase / PI))
		PlayEffect_Parms3D(EFFECT_GIANTFOOTSTEP, &gCoord, NORMAL_CHANNEL_RATE, .5f);

	MoveEnemy(golem);
	if (DoEnemyCollisionDetect(golem, DEFAULT_ENEMY_COLLISION_CTYPES, false))
		return;

			/* A BLOW TURNS HIM RED */

	golem->RedTimer = SDL_max(golem->RedTimer - fps * 2.5f, 0.0f);
	golem->ColorFilter.g = golem->ColorFilter.b = 1.0f - .65f * golem->RedTimer;
	golem->Rot.z = sinf(golem->RedTimer * 30.0f) * golem->RedTimer * .12f + sinf(golem->StepPhase) * (speed > 0 ? .05f : .015f) * golem->WakeUp;

	UpdateEnemy(golem);
	PlaceLimbs(golem);
}


/******************* HURT *********************/

static void KillGolem(ObjNode* golem)
{
	OGLPoint3D p = golem->Coord;

	PlayEffect_Parms3D(EFFECT_DEBRISSMASH, &p, NORMAL_CHANNEL_RATE * 4 / 5, 1.6f);
	PlayEffect_Parms3D(EFFECT_SHATTER, &p, NORMAL_CHANNEL_RATE * 2 / 3, 1.0f);
	MakePuff(&p, 60, PARTICLE_SObjType_GreySmoke, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, 1.0f);
	MakeSparkExplosion(p.x, p.y, p.z, 480, 1.1f, PARTICLE_SObjType_RedSpark, 0);
	ExplodeGeometry(golem, 480, SHARD_MODE_BOUNCE | SHARD_MODE_FROMORIGIN, 1, .8f);
	SpewAtoms(&p, 1, 1, 0, false);
	MakeSmallRocks(golem);

	golem->TerrainItemPtr = nil;											// never comes back
	DeleteEnemy(golem);
}

static Boolean HurtGolem(ObjNode* golem, float damage)
{
	if (golem->Mode == GOLEM_SLEEP)
	{
		golem->Mode = GOLEM_WALK;
		golem->ThrowDelay = .8f;
	}

	golem->Health -= damage;
	golem->RedTimer = 1;
	if (golem->Health <= .01f)
	{
		KillGolem(golem);
		return true;
	}

	OGLPoint3D p = {golem->Coord.x, golem->Coord.y + 40.0f, golem->Coord.z};
	PlayEffect_Parms3D(EFFECT_DEBRISSMASH, &p, NORMAL_CHANNEL_RATE * 5 / 4, .8f);
	MakeSparkExplosion(p.x, p.y, p.z, 260, .8f, PARTICLE_SObjType_RedSpark, 0);
	return false;
}

static Boolean GolemHitByWeapon(ObjNode* weapon, ObjNode* golem, OGLPoint3D* where, OGLVector3D* delta)
{
	(void) where;
	(void) delta;
	HurtGolem(golem, weapon ? weapon->Damage : 2.5f);						// (no weapon: it's the supernova)
	return true;
}

static Boolean GolemGotPunched(ObjNode* weapon, ObjNode* golem, OGLPoint3D* where, OGLVector3D* delta)
{
	(void) weapon;
	(void) where;
	(void) delta;
	golem->Delta.x = -sinf(gPlayerInfo.objNode->Rot.y) * 420.0f;
	golem->Delta.z = -cosf(gPlayerInfo.objNode->Rot.y) * 420.0f;
	HurtGolem(golem, .4f);
	return true;
}

static void GolemHitByJumpJet(ObjNode* golem)
{
	HurtGolem(golem, 1.0f);
}


/******************* ADD *********************/

Boolean AddGolem(TerrainItemEntryType* itemPtr, float x, float z)
{
	if (gNumEnemies >= gMaxEnemies)
		return false;

	OGLPoint3D p = {x, GetTerrainY(x, z) + GOLEM_SLEEP_Y, z};
	ObjNode* golem = MakePart(AMBRA_ObjType_GolemBody, &p, 1, RandomFloat() * PI2, ENEMY_SLOT, gAutoFadeStatusBits, MoveGolem);

	golem->TerrainItemPtr	= itemPtr;
	golem->InitCoord		= golem->Coord;
	golem->Kind				= ENEMY_KIND_GOLEM;
	golem->Mode				= GOLEM_SLEEP;
	golem->Health			= GOLEM_HEALTH;
	golem->Damage			= .1f;
	golem->EffectChannel	= -1;
	golem->CType			= CTYPE_ENEMY | CTYPE_BLOCKCAMERA | CTYPE_AUTOTARGETWEAPON | CTYPE_AUTOTARGETJUMP;
	golem->CBits			= CBITS_ALLSOLID;
	SetGolemBounds(golem);

	for (int i = 0; i < NUM_WEAPON_TYPES; i++)
		golem->HitByWeaponHandler[i] = GolemHitByWeapon;
	golem->HitByWeaponHandler[WEAPON_TYPE_FIST] = GolemGotPunched;
	golem->HitByJumpJetHandler = GolemHitByJumpJet;
	golem->HurtCallback = HurtGolem;

	static const Byte kParts[5] = {AMBRA_ObjType_GolemArm, AMBRA_ObjType_GolemArm, AMBRA_ObjType_GolemFoot, AMBRA_ObjType_GolemFoot, AMBRA_ObjType_Stone};
	ObjNode* last = golem;
	for (int i = 0; i < 5; i++)
	{
		last->ChainNode = MakePart(kParts[i], &p, 1, 0, SLOT_OF_DUMB, STATUS_BIT_ROTXZY | gAutoFadeStatusBits, nil);
		last = last->ChainNode;
	}
	PlaceLimbs(golem);

	AttachShadowToObject(golem, SHADOW_TYPE_CIRCULAR, 13, 13, false);

	gNumEnemies++;
	gNumEnemyOfKind[ENEMY_KIND_GOLEM]++;
	return true;
}
