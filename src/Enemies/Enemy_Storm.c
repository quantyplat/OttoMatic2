// ENEMY_STORM.C
// The inhabitants of the crystal storm: the prism that shoots a ray, the urchin that rolls and bursts, the jellyfish that
// discharges on who is under it. (The electric alien is a brain alien: see StormAlienDied in Storm.c.)
// This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"

#define	PRISM_HEALTH		1.6f
#define	PRISM_RANGE			1900.0f
#define	PRISM_HEAD_Y		245.0f
#define	PRISM_CHARGE_TIME	1.25f							// a thin line follows Otto...
#define	PRISM_LOCK_TIME		.40f							// ...and stops this long before the shot
#define	PRISM_FIRE_TIME		.35f
#define	PRISM_REST_TIME		1.7f
#define	PRISM_DAMAGE		.16f

#define	URCHIN_WAKE_DIST	1350.0f
#define	URCHIN_SPEED		560.0f
#define	URCHIN_RADIUS		62.0f
#define	URCHIN_DAMAGE		.13f
#define	URCHIN_LIFE			14.0f

#define	JELLY_HEALTH		.8f
#define	JELLY_WAKE_DIST		1700.0f
#define	JELLY_SPEED			270.0f
#define	JELLY_HEIGHT		340.0f
#define	JELLY_AIM_TIME		.85f							// the ring on the ground
#define	JELLY_FIRE_TIME		.35f
#define	JELLY_REST_TIME		1.3f
#define	JELLY_RADIUS		150.0f
#define	JELLY_DAMAGE		.14f

enum { STATE_IDLE, STATE_AIM, STATE_FIRE, STATE_REST };

#define	StateTimer			Timer
#define	RedTimer			SpecialF[0]
#define	Wobble				SpecialF[1]
#define	Life				SpecialF[2]
#define	HasHit				Flag[0]
#define	Awake				Flag[1]
#define	Target				SpecialF[3]						// 3..5: a point


/******************* HELPERS *********************/

static ObjNode* MakeStormEnemy(TerrainItemEntryType* itemPtr, int type, float x, float y, float z, uint32_t flags, void (*moveCall)(ObjNode*), Boolean (*hurt)(ObjNode*, float))
{
	ObjNode* enemy = MakeLevelPiece(type, x, y, z, RandomFloat() * PI2, 1, ENEMY_SLOT, flags | gAutoFadeStatusBits, moveCall);

	enemy->TerrainItemPtr	= itemPtr;
	enemy->InitCoord		= enemy->Coord;
	enemy->Kind				= ENEMY_KIND_STORM;
	enemy->EffectChannel	= -1;
	enemy->CType			= CTYPE_ENEMY | CTYPE_AUTOTARGETWEAPON | CTYPE_AUTOTARGETJUMP;
	enemy->CBits			= CBITS_ALLSOLID;
	enemy->HurtCallback		= hurt;
	gNumEnemies++;
	gNumEnemyOfKind[ENEMY_KIND_STORM]++;
	return enemy;
}

static Boolean HitByWeapon(ObjNode* weapon, ObjNode* enemy, OGLPoint3D* where, OGLVector3D* delta)
{
	(void) where;
	(void) delta;
	enemy->HurtCallback(enemy, weapon ? weapon->Damage : 2.5f);				// (no weapon: it's the supernova)
	return true;
}

static Boolean GotPunched(ObjNode* weapon, ObjNode* enemy, OGLPoint3D* where, OGLVector3D* delta)
{
	(void) weapon;
	(void) where;
	(void) delta;
	enemy->HurtCallback(enemy, .5f);
	return true;
}

static void HitByJumpJet(ObjNode* enemy)
{
	enemy->HurtCallback(enemy, 1.0f);
}

static void SetHandlers(ObjNode* enemy)
{
	for (int i = 0; i < NUM_WEAPON_TYPES; i++)
		enemy->HitByWeaponHandler[i] = HitByWeapon;
	enemy->HitByWeaponHandler[WEAPON_TYPE_FIST] = GotPunched;
	enemy->HitByJumpJetHandler = HitByJumpJet;
}

static void Shatter(ObjNode* enemy, float force, int atoms)
{
	OGLPoint3D p = enemy->Coord;

	PlayEffect_Parms3D(EFFECT_SHATTER, &p, NORMAL_CHANNEL_RATE, 1.0f);
	MakeSparkExplosion(p.x, p.y, p.z, force, 1.0f, PARTICLE_SObjType_BlueSpark, 0);
	ExplodeGeometry(enemy, force, SHARD_MODE_BOUNCE | SHARD_MODE_FROMORIGIN, 1, .8f);
	if (atoms)
		SpewAtoms(&p, 0, 1, atoms, false);
	enemy->TerrainItemPtr = nil;											// never comes back
	enemy->CType = 0;
	DeleteEnemy(enemy);
}

static void ShowWound(ObjNode* enemy)
{
	enemy->RedTimer = SDL_max(enemy->RedTimer - gFramesPerSecondFrac * 3.0f, 0.0f);
	enemy->ColorFilter.g = enemy->ColorFilter.b = 1.0f - .65f * enemy->RedTimer;
}

static void SetState(ObjNode* enemy, int state)
{
	enemy->Mode = state;
	enemy->StateTimer = 0;
	enemy->HasHit = false;
}


#pragma mark - Prism

static Boolean HurtPrism(ObjNode* prism, float damage)
{
	prism->Health -= damage;
	prism->RedTimer = 1;
	if (prism->Health <= .01f)
	{
		Shatter(prism, 480, 2);
		return true;
	}
	PlayEffect_Parms3D(EFFECT_SHATTER, &prism->Coord, NORMAL_CHANNEL_RATE * 3 / 2, .5f);
	return false;
}

static Boolean PrismSeesOtto(const ObjNode* prism)
{
	OGLPoint3D a = prism->Coord, b = gPlayerInfo.coord;
	return !SeeIfLineSegmentHitsAnything(&a, &b, nil, CTYPE_FENCE | CTYPE_BLOCKRAYS);
}

static void MovePrism(ObjNode* prism)									// the head; ChainNode = foot
{
	float fps = gFramesPerSecondFrac;

	if (TrackTerrainItem(prism))
	{
		DeleteEnemy(prism);
		return;
	}

	ShowWound(prism);
	prism->StateTimer += fps;
	prism->Wobble += fps;
	prism->ChainNode->ColorFilter = prism->ColorFilter;

	const OGLPoint3D* o = &gPlayerInfo.coord;
	float distance = CalcDistance(prism->Coord.x, prism->Coord.z, o->x, o->z);
	float spin = 1.2f;
	OGLPoint3D from = prism->Coord;
	OGLPoint3D* target = (OGLPoint3D*) &prism->Target;

	switch (prism->Mode)
	{
		case STATE_IDLE:
			if (OttoCanBeZapped() && distance < PRISM_RANGE && prism->StateTimer > .3f && PrismSeesOtto(prism))
			{
				SetState(prism, STATE_AIM);
				PlayEffect_Parms3D(EFFECT_WEAPONWHIR, &from, NORMAL_CHANNEL_RATE * 3 / 2, .9f);
			}
			break;

		case STATE_AIM:
		{
			spin = 1.2f + 14.0f * prism->StateTimer;
			if (prism->StateTimer < PRISM_CHARGE_TIME - PRISM_LOCK_TIME)
			{
				float d = SDL_max(distance, 1.0f), k = 2300.0f / d;		// the ray goes past him
				*target = (OGLPoint3D) {from.x + (o->x - from.x) * k, from.y + (o->y - from.y) * k, from.z + (o->z - from.z) * k};
			}
			OGLColorRGBA c = kBoltPink;
			c.a = .5f + .5f * sinf(prism->StateTimer * 40.0f);
			AddBolt(&from, target, prism->StateTimer < PRISM_CHARGE_TIME - PRISM_LOCK_TIME ? 5 : 11, &c);
			if (prism->StateTimer > PRISM_CHARGE_TIME)
			{
				SetState(prism, STATE_FIRE);
				PlayEffect_Parms3D(EFFECT_ZAP, &from, NORMAL_CHANNEL_RATE * 5 / 4, 1.1f);
			}
			break;
		}

		case STATE_FIRE:
			AddBolt(&from, target, 60, &kBoltPink);
			AddBolt(&from, target, 30, &kBoltCyan);
			if (!prism->HasHit && DistanceToSegment(o->x, o->z, &from, target) < 70.0f)
			{
				float t = ClampFloat(distance / 2300.0f, 0, 1);
				if (fabsf(from.y + (target->y - from.y) * t - o->y) < 130.0f)
					prism->HasHit = ZapOtto(from.x, from.z, PRISM_DAMAGE, 700);
			}
			if (prism->StateTimer > PRISM_FIRE_TIME)
				SetState(prism, STATE_REST);
			break;

		case STATE_REST:
			if (prism->StateTimer > PRISM_REST_TIME)
				SetState(prism, STATE_IDLE);
			break;
	}

	prism->Rot.y += spin * fps;
	prism->Coord.y = prism->InitCoord.y + sinf(prism->Wobble * 2.0f) * 10.0f;
	UpdateObjectTransforms(prism);
	CalcObjectBoxFromNode(prism);
}

void AddPrism(TerrainItemEntryType* itemPtr, float x, float z)
{
	float y = GetTerrainY(x, z);
	ObjNode* prism = MakeStormEnemy(itemPtr, STORM_ObjType_PrismHead, x, y + PRISM_HEAD_Y, z, 0, MovePrism, HurtPrism);

	prism->Health = PRISM_HEALTH;
	SetObjectCollisionBounds(prism, 90, -PRISM_HEAD_Y - 40.0f, -75, 75, 75, -75);
	SetHandlers(prism);
	prism->ChainNode = MakeLevelPiece(STORM_ObjType_Prism, x, y - 5.0f, z, 0, 1, SLOT_OF_DUMB, gAutoFadeStatusBits, nil);
}


#pragma mark - Urchin

static Boolean HurtUrchin(ObjNode* urchin, float damage)
{
	(void) damage;
	Shatter(urchin, 420, 1);
	return true;
}

static void MoveUrchin(ObjNode* urchin)
{
	float fps = gFramesPerSecondFrac;
	const ObjNode* otto = gPlayerInfo.objNode;

	if (TrackTerrainItem(urchin))
	{
		DeleteEnemy(urchin);
		return;
	}
	if (!otto)
		return;

	GetObjectInfo(urchin);
	float distance = CalcDistance(gCoord.x, gCoord.z, otto->Coord.x, otto->Coord.z);

	if (!urchin->Awake)
	{
		if (OttoIsPlaying() && distance < URCHIN_WAKE_DIST)
		{
			urchin->Awake = true;
			gDelta.y = 520;
			PlayEffect_Parms3D(EFFECT_MANHOLEROLL, &gCoord, NORMAL_CHANNEL_RATE * 3 / 2, .9f);
		}
	}
	else
	{
		urchin->Life += fps;
		if (urchin->Life > URCHIN_LIFE)
		{
			Shatter(urchin, 300, 0);
			return;
		}
		if (urchin->Life > .35f)
		{
			OGLVector2D d = {otto->Coord.x - gCoord.x, otto->Coord.z - gCoord.z};
			OGLVector2D_Normalize(&d, &d);
			float k = SDL_min(fps * 1.9f, 1.0f);						// wide turns: he can dodge it
			gDelta.x += (d.x * URCHIN_SPEED - gDelta.x) * k;
			gDelta.z += (d.y * URCHIN_SPEED - gDelta.z) * k;
		}
		if (MyRandomLong() % 6 == 0)
		{
			OGLPoint3D p = {gCoord.x + RandomFloat2() * 110.0f, gCoord.y + RandomFloat2() * 60.0f, gCoord.z + RandomFloat2() * 110.0f};
			AddBolt(&gCoord, &p, 8, &kBoltPink);
		}
	}

	gDelta.y -= 1900.0f * fps;
	gCoord.x += gDelta.x * fps;
	gCoord.y += gDelta.y * fps;
	gCoord.z += gDelta.z * fps;
	HandleCollisions(urchin, CTYPE_MISC | CTYPE_FENCE, -.5f);

	float floorY = GetTerrainY(gCoord.x, gCoord.z) + URCHIN_RADIUS * .9f;
	if (gCoord.y < floorY)
	{
		gCoord.y = floorY;
		gDelta.y = urchin->Awake ? SDL_max(-gDelta.y * .35f, 0) : 0;
	}

	float speed = CalcDistance(0, 0, gDelta.x, gDelta.z);
	if (speed > 20.0f)
	{
		urchin->Rot.y = CalcYAngleFromPointToPoint(urchin->Rot.y, 0, 0, gDelta.x, gDelta.z);
		urchin->Rot.x -= speed / URCHIN_RADIUS * fps;
	}
	UpdateObject(urchin);

	if (distance < URCHIN_RADIUS + 75.0f && fabsf(otto->Coord.y - urchin->Coord.y) < 130.0f && OttoIsPlaying())
	{
		if (IsBubbleOn())
			Shatter(urchin, 420, 1);								// it breaks on the bubble
		else if (ZapOtto(urchin->Coord.x, urchin->Coord.z, URCHIN_DAMAGE, 600))
			Shatter(urchin, 420, 0);
	}
}

void AddUrchin(TerrainItemEntryType* itemPtr, float x, float z)
{
	ObjNode* urchin = MakeStormEnemy(itemPtr, STORM_ObjType_Urchin, x, GetTerrainY(x, z) + URCHIN_RADIUS * .9f, z, STATUS_BIT_ROTXZY, MoveUrchin, HurtUrchin);

	urchin->Health = .4f;
	urchin->CBits = CBITS_TOUCHABLE;
	SetObjectCollisionBounds(urchin, URCHIN_RADIUS + 15.0f, -URCHIN_RADIUS, -URCHIN_RADIUS, URCHIN_RADIUS, URCHIN_RADIUS, -URCHIN_RADIUS);
	SetHandlers(urchin);
	AttachShadowToObject(urchin, SHADOW_TYPE_CIRCULAR, 6, 6, false);
}


#pragma mark - Jellyfish

static Boolean HurtJellyfish(ObjNode* jelly, float damage)
{
	jelly->Health -= damage;
	jelly->RedTimer = 1;
	if (jelly->Health <= .01f)
	{
		Shatter(jelly, 380, 2);
		return true;
	}
	PlayEffect_Parms3D(EFFECT_FREEZEPOOF, &jelly->Coord, NORMAL_CHANNEL_RATE * 3 / 2, .8f);
	return false;
}

static void MoveJellyfish(ObjNode* jelly)
{
	float fps = gFramesPerSecondFrac;

	if (TrackTerrainItem(jelly))
	{
		DeleteEnemy(jelly);
		return;
	}

	ShowWound(jelly);
	jelly->StateTimer += fps;
	jelly->Wobble += fps * (jelly->Mode == STATE_AIM ? 9.0f : 3.0f);
	GetObjectInfo(jelly);

	const OGLPoint3D* o = &gPlayerInfo.coord;
	float distance = CalcDistance(gCoord.x, gCoord.z, o->x, o->z);
	float groundY = GetTerrainY(gCoord.x, gCoord.z);
	float goalX = 0, goalZ = 0;

	switch (jelly->Mode)
	{
		case STATE_IDLE:
		case STATE_REST:
			if (OttoIsPlaying() && distance < JELLY_WAKE_DIST && CalcDistance(jelly->InitCoord.x, jelly->InitCoord.z, o->x, o->z) < 2600.0f)
			{
				goalX = (o->x - gCoord.x) / SDL_max(distance, 1.0f) * JELLY_SPEED;
				goalZ = (o->z - gCoord.z) / SDL_max(distance, 1.0f) * JELLY_SPEED;
				if (distance < 130.0f && jelly->StateTimer > JELLY_REST_TIME)
				{
					SetState(jelly, STATE_AIM);
					PlayEffect_Parms3D(EFFECT_WEAPONWHIR, &gCoord, NORMAL_CHANNEL_RATE * 2, .7f);
				}
			}
			break;

		case STATE_AIM:
		{
			float t = jelly->StateTimer / JELLY_AIM_TIME;
			OGLColorRGBA c = kBoltPink;
			c.a = .4f + .4f * t;
			AddGlowRing(gCoord.x, gCoord.z, JELLY_RADIUS * (1.5f - .5f * t), 24, &c);
			if (jelly->StateTimer > JELLY_AIM_TIME)
			{
				SetState(jelly, STATE_FIRE);
				PlayEffect_Parms3D(EFFECT_ZAP, &gCoord, NORMAL_CHANNEL_RATE * 3 / 2, .9f);
			}
			break;
		}

		case STATE_FIRE:
			for (int i = 0; i < 4; i++)
			{
				float a = RandomFloat() * PI2, d = RandomFloat() * JELLY_RADIUS;
				OGLPoint3D q = {gCoord.x + sinf(a) * d, groundY, gCoord.z + cosf(a) * d};
				AddBolt(&gCoord, &q, 28, i & 1 ? &kBoltPink : &kBoltCyan);
			}
			if (!jelly->HasHit && distance < JELLY_RADIUS + 20.0f && o->y < gCoord.y)
				jelly->HasHit = ZapOtto(gCoord.x, gCoord.z, JELLY_DAMAGE, 500);
			if (jelly->StateTimer > JELLY_FIRE_TIME)
				SetState(jelly, STATE_REST);
			break;
	}

	float k = SDL_min(fps * 3.0f, 1.0f);
	gDelta.x += (goalX - gDelta.x) * k;
	gDelta.z += (goalZ - gDelta.z) * k;
	gDelta.y = 0;
	gCoord.x += gDelta.x * fps;
	gCoord.z += gDelta.z * fps;
	float wantY = GetTerrainY(gCoord.x, gCoord.z) + JELLY_HEIGHT + sinf(jelly->Wobble) * 22.0f;
	gCoord.y += (wantY - gCoord.y) * SDL_min(fps * 4.0f, 1.0f);
	HandleCollisions(jelly, CTYPE_FENCE, 0);

	float s = 1.0f + .1f * sinf(jelly->Wobble);							// it swims
	jelly->Scale = (OGLVector3D) {1.15f * s, 1.15f * (2.0f - s), 1.15f * s};
	jelly->Rot.y += fps * .5f;
	UpdateObject(jelly);

	ObjNode* tentacles = jelly->ChainNode;
	tentacles->Coord = jelly->Coord;
	tentacles->Rot = jelly->Rot;
	tentacles->Scale = (OGLVector3D) {1.15f / s, 1.15f * s, 1.15f / s};
	tentacles->ColorFilter = jelly->ColorFilter;
	UpdateObjectTransforms(tentacles);
}

void AddJellyfish(TerrainItemEntryType* itemPtr, float x, float z)
{
	ObjNode* jelly = MakeStormEnemy(itemPtr, STORM_ObjType_Jelly, x, GetTerrainY(x, z) + JELLY_HEIGHT, z, STATUS_BIT_KEEPBACKFACES, MoveJellyfish, HurtJellyfish);

	jelly->Health = JELLY_HEALTH;
	jelly->Wobble = RandomFloat() * PI2;
	jelly->CBits = CBITS_TOUCHABLE;
	SetObjectCollisionBounds(jelly, 80, -120, -95, 95, 95, -95);
	SetHandlers(jelly);
	jelly->ChainNode = MakeLevelPiece(STORM_ObjType_Tentacles, x, jelly->Coord.y, z, 0, 1, SLOT_OF_DUMB, STATUS_BIT_KEEPBACKFACES | gAutoFadeStatusBits, nil);
	AttachShadowToObject(jelly, SHADOW_TYPE_CIRCULAR, 8, 8, false);
}
