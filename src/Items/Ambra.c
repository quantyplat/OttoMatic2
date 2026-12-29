// AMBRA: THE SHATTERED PLANET
// The dome and its gap, the zones of the caterpillars and of the meteors, the bomb and the escape.
// The level is laid out by tools/make_ambra.py. The living rocks are in Enemy_Ambra.c, the movies in Cinema.c.
// This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"

#define	PX(p)				((p) * MAP2UNIT_VALUE)			// map pixels to world units

		/* THE PLAN: same numbers as in tools/make_ambra.py and tools/make_ambra_models.py */

#define	DOME_X				PX(1024)
#define	DOME_Z				PX(900)
#define	DOME_RADIUS			PX(800)
#define	GATE_Z				PX(1700)
#define	GATE_HALF_WIDTH		860.0f
#define	HOLE_HALF_WIDTH		150.0f
#define	ZONE_HALF_WIDTH		PX(135)

static const OGLPoint2D kWormRoad[3]	= {{PX(990), PX(1500)}, {PX(730), PX(1400)}, {PX(530), PX(1210)}};
static const OGLPoint2D kMeteorRoad[3]	= {{PX(390), PX(950)}, {PX(450), PX(660)}, {PX(660), PX(420)}};

enum	// parm[0] of map item 115
{
	KIND_CRAG, KIND_SPIRE, KIND_BUTTON, KIND_PANEL, KIND_BOMB, KIND_GOLEM, KIND_FLOATING, KIND_DOME
};

		/* CATERPILLARS */

#define	WORM_DAMAGE			.15f
#define	WORM_WARNING		.72f							// the ground trembles for this long
#define	WORM_UP_TIME		.20f
#define	WORM_STAY_TIME		.55f
#define	WORM_DOWN_TIME		.45f
#define	WORM_LENGTH			560.0f
#define	WORM_REACH			108.0f							// hurts within this distance from the hole
#define	WORM_SEGMENTS		9
#define	WORM_SPACING		58.0f
#define	WORM_SCALE			1.25f

		/* METEORS */

#define	METEOR_DAMAGE		.18f
#define	METEOR_FALL_TIME	1.35f
#define	METEOR_BLAST		215.0f
#define	METEOR_INTERVAL		.36f

		/* BOMB */

#define	BOMB_TRIGGER_DIST	900.0f
#define	BOMB_SCENE_TIME		4.2f
#define	COUNTDOWN_SECONDS	AMBRA_COUNTDOWN

#define	Clock				Timer
#define	WormLean			SpecialF[0]
#define	WormHasHit			Flag[0]
#define	WormIsOut			Flag[1]
#define	FallFrom			SpecialF						// 0..2: where the meteor comes from
#define	MeteorTime			SpecialF[3]
#define	MeteorSmoke			SpecialF[4]
#define	Harmless			Flag[0]
#define	BobPhase			SpecialF[0]
#define	BaseY				SpecialF[1]

enum { BOMB_ASLEEP, BOMB_SCENE, BOMB_TICKING, BOMB_LEFT_BEHIND };

static ObjNode*		gDomeOut;
static ObjNode*		gDomeIn;
static ObjNode*		gPlug;
static ObjNode*		gWall;
static Boolean		gGapIsOpen;
static float		gPlugFade;
static float		gWormTimer;
static int			gWormCount;
static float		gMeteorTimer;
static int			gBombMode;
static float		gBombTimer;
static float		gCountdown;
static int			gShownSeconds;
static Boolean		gOttoWasDead;
static ObjNode*		gCountdownObjects[2];					// warning, seconds


/******************* HELPERS *********************/

static ObjNode* MakeThing(int type, float x, float y, float z, float scale, float rot, int slot, uint32_t flags, void (*moveCall)(ObjNode*))
{
	NewObjectDefinitionType def =
	{
		.group		= MODEL_GROUP_LEVELSPECIFIC,
		.type		= type,
		.coord		= {x, y, z},
		.flags		= flags,
		.slot		= slot,
		.moveCall	= moveCall,
		.rot		= rot,
		.scale		= scale,
	};
	return MakeNewDisplayGroupObject(&def);
}

static Boolean OttoIsPlayingHere(void)
{
	return gPlayerInfo.objNode && gPlayerInfo.objNode->Skeleton && gPlayerHasLanded && !gPlayerIsDead && !gSceneCamera;
}

static float OttoFeetY(void)
{
	return gPlayerInfo.objNode->Coord.y + gPlayerInfo.objNode->BottomOff;
}

static float DistanceToRoad(const OGLPoint2D* road, float x, float z)
{
	float best = 1e9f;

	for (int i = 0; i < 2; i++)
	{
		float dx = road[i+1].x - road[i].x, dz = road[i+1].y - road[i].y;
		float t = ClampFloat(((x - road[i].x) * dx + (z - road[i].y) * dz) / (dx * dx + dz * dz), 0, 1);
		best = SDL_min(best, CalcDistance(x, z, road[i].x + dx * t, road[i].y + dz * t));
	}
	return best;
}

static void PushOtto(ObjNode* from, float force)			// away from something
{
	ObjNode* otto = gPlayerInfo.objNode;
	OGLVector2D d = {otto->Coord.x - from->Coord.x, otto->Coord.z - from->Coord.z};

	if (fabsf(d.x) + fabsf(d.y) < 1.0f)
		d = (OGLVector2D) {sinf(otto->Rot.y), cosf(otto->Rot.y)};
	OGLVector2D_Normalize(&d, &d);
	otto->Delta.x = d.x * force;
	otto->Delta.z = d.y * force;
}


#pragma mark - The dome

/******************* DOME *********************/
//
// From outside it's where it is. From inside its farther side would be beyond the yon plane, so a smaller copy
// is drawn around the camera: it looks the same.
//

static Boolean CameraIsInDome(void)
{
	const OGLPoint3D* c = &gGameViewInfoPtr->cameraPlacement.cameraLocation;
	return CalcDistance(c->x, c->z, DOME_X, DOME_Z) < DOME_RADIUS;
}

static void MoveDome(ObjNode* dome)
{
	Boolean inside = CameraIsInDome();
	float pulse = .5f + .5f * sinf(dome->Clock * 1.1f);

	dome->Clock += gFramesPerSecondFrac;

	if (dome == gDomeIn)
	{
		const OGLPoint3D* c = &gGameViewInfoPtr->cameraPlacement.cameraLocation;
		float farthest = CalcDistance(c->x, c->z, DOME_X, DOME_Z) + DOME_RADIUS;
		float k = SDL_min(gGameViewInfoPtr->yon * .96f / farthest, 1.0f);
		dome->Coord.x = c->x + (DOME_X - c->x) * k;
		dome->Coord.y = c->y + (dome->InitCoord.y - c->y) * k;
		dome->Coord.z = c->z + (DOME_Z - c->z) * k;
		dome->Scale.x = dome->Scale.y = dome->Scale.z = k * DOME_RADIUS * .01f;
		dome->ColorFilter.a = .40f + .10f * pulse;
		UpdateObjectTransforms(dome);
	}
	else
		dome->ColorFilter.a = .62f + .14f * pulse;

	if ((dome == gDomeIn) == inside)
		dome->StatusBits &= ~STATUS_BIT_HIDDEN;
	else
		dome->StatusBits |= STATUS_BIT_HIDDEN;
}

static void MakeDomes(void)
{
	float y = GetTerrainY(DOME_X, GATE_Z);
	uint32_t flags = STATUS_BIT_GLOW | STATUS_BIT_NOLIGHTING | STATUS_BIT_NOZWRITES | STATUS_BIT_KEEPBACKFACES | STATUS_BIT_NOFOG | STATUS_BIT_DONTCULL;

	gDomeOut = MakeThing(AMBRA_ObjType_Dome, DOME_X, y, DOME_Z, DOME_RADIUS * .01f, 0, SLOT_OF_DUMB + 40, flags, MoveDome);
	gDomeIn = MakeThing(AMBRA_ObjType_Dome, DOME_X, y, DOME_Z, DOME_RADIUS * .01f, 0, TERRAIN_SLOT + 2, flags, MoveDome);
	gDomeIn->StatusBits |= STATUS_BIT_HIDDEN;
}


/******************* THE PANEL WITH THE OPENING *********************/

static void SetWallBoxes(ObjNode* wall)
{
	int n = 0;
	float y = wall->Coord.y;

	for (int side = -1; side <= 1; side++)
	{
		if (side == 0 && gGapIsOpen)
			continue;
		float left = side < 0 ? -GATE_HALF_WIDTH : side > 0 ? HOLE_HALF_WIDTH : -HOLE_HALF_WIDTH;
		float right = side < 0 ? -HOLE_HALF_WIDTH : side > 0 ? GATE_HALF_WIDTH : HOLE_HALF_WIDTH;
		wall->CollisionBoxes[n] = (CollisionBoxType) {.left = DOME_X + left, .right = DOME_X + right, .front = GATE_Z + 40, .back = GATE_Z - 40, .top = y + 6000, .bottom = y - 500};
		wall->OldCollisionBoxes[n] = wall->CollisionBoxes[n];
		n++;
	}
	wall->NumCollisionBoxes = n;
}

static void MovePanel(ObjNode* panel)
{
	panel->Clock += gFramesPerSecondFrac;
	panel->ColorFilter.a = .68f + .12f * sinf(panel->Clock * 2.6f);

	if (!gPlug)
		return;

	gPlug->ColorFilter.a = panel->ColorFilter.a;
	if (gGapIsOpen)
	{
		gPlugFade += gFramesPerSecondFrac * .8f;
		gPlug->ColorFilter.a = SDL_max(.95f - gPlugFade, .0f) * (.6f + .4f * sinf(gPlugFade * 60.0f));
		if (gPlugFade >= 1.0f)
		{
			DeleteObject(gPlug);
			gPlug = nil;
		}
	}
}

static void MakePanel(void)
{
	uint32_t flags = STATUS_BIT_GLOW | STATUS_BIT_NOLIGHTING | STATUS_BIT_NOZWRITES | STATUS_BIT_KEEPBACKFACES | STATUS_BIT_NOFOG | STATUS_BIT_DONTCULL;
	float y = GetTerrainY(DOME_X, GATE_Z);

	ObjNode* panel = MakeThing(AMBRA_ObjType_Panel, DOME_X, y, GATE_Z, 1, 0, SLOT_OF_DUMB + 41, flags, MovePanel);
	gPlug = MakeThing(AMBRA_ObjType_Plug, DOME_X, y, GATE_Z, 1, 0, SLOT_OF_DUMB + 42, flags, nil);

	gDomeOut->ChainNode = panel;

			/* WHAT STOPS OTTO: AN OBJECT ON ITS OWN, BECAUSE NOTHING FROM SLOT_OF_DUMB ON IS EVER HIT */

	NewObjectDefinitionType wallDef = { .genre = EVENT_GENRE, .coord = panel->Coord, .slot = 66, .scale = 1 };
	gWall = MakeNewObject(&wallDef);
	gWall->CType = CTYPE_MISC | CTYPE_IMPENETRABLE | CTYPE_BLOCKCAMERA;
	gWall->CBits = CBITS_ALLSOLID;
	SetObjectCollisionBounds(gWall, 100, -100, -100, 100, 100, -100);
	SetWallBoxes(gWall);
}

static void OpenGap(void)
{
	gGapIsOpen = true;
	gPlugFade = 0;
	SetWallBoxes(gWall);
	OGLPoint3D where = {DOME_X, gDomeOut->Coord.y + 200, GATE_Z};
	PlayEffect_Parms3D(EFFECT_LASERHIT, &where, NORMAL_CHANNEL_RATE / 2, 2.0f);
	MakeSparkExplosion(where.x, where.y, where.z, 500, 1, PARTICLE_SObjType_RedSpark, 0);
	DisplayHelpMessage(HELP_MESSAGE_GAPOPEN, 5.0f, true);
}


/******************* BUTTON *********************/

static void MoveButton(ObjNode* button)					// it's the ChainNode of the console
{
	button->Clock += gFramesPerSecondFrac;

	if (gGapIsOpen)
	{
		button->Coord.y += (button->InitCoord.y - 24.0f - button->Coord.y) * SDL_min(gFramesPerSecondFrac * 14.0f, 1.0f);
		button->ColorFilter = (OGLColorRGBA) {.5f, 1.0f, .5f, 1};
	}
	else
	{
		float g = .75f + .25f * sinf(button->Clock * 6.0f);
		button->ColorFilter = (OGLColorRGBA) {g, g, g, 1};
	}
	UpdateObjectTransforms(button);
}

static void PressButton(ObjNode* console)
{
	if (gGapIsOpen)
		return;
	PlayEffect3D(EFFECT_WEAPONCLICK, &console->Coord);
	PlayEffect3D(EFFECT_DOORCLANKOPEN, &console->Coord);
	OpenGap();
}

static Boolean ConsoleHitByWeapon(ObjNode* weapon, ObjNode* console, OGLPoint3D* where, OGLVector3D* delta)
{
	(void) weapon;
	(void) where;
	(void) delta;
	PressButton(console);
	return true;
}

static void MoveConsole(ObjNode* console)
{
	if (gGapIsOpen || !OttoIsPlayingHere())
		return;

	float d = CalcDistance(console->Coord.x, console->Coord.z, gPlayerInfo.coord.x, gPlayerInfo.coord.z);
	if (d < 175.0f)
		PressButton(console);
	else if (CalcDistance(DOME_X, GATE_Z, gPlayerInfo.coord.x, gPlayerInfo.coord.z) < 700.0f || d < 700.0f)
		DisplayHelpMessage(HELP_MESSAGE_BARRIER, 1.0f, false);
}

static void AddButton(TerrainItemEntryType* itemPtr, float x, float z)
{
	ObjNode* console = MakeThing(AMBRA_ObjType_Console, x, GetTerrainY(x, z), z, 1, 0, 65, 0, MoveConsole);
	console->TerrainItemPtr = itemPtr;
	console->CType = CTYPE_MISC;
	console->CBits = CBITS_ALLSOLID;
	SetObjectCollisionBounds(console, 150, -50, -85, 85, 85, -85);
	for (int i = 0; i < NUM_WEAPON_TYPES; i++)
		console->HitByWeaponHandler[i] = ConsoleHitByWeapon;

	ObjNode* button = MakeThing(AMBRA_ObjType_Button, x, console->Coord.y + 118, z, 1, 0, 66, STATUS_BIT_NOLIGHTING, MoveButton);
	console->ChainNode = button;
}


#pragma mark - Caterpillars

/******************* CATERPILLAR *********************/
//
// First the ground trembles, then it comes out. Its body is a row of rings along a curve; nothing can hurt it.
//

static void PlaceWorm(ObjNode* worm, float length)
{
	float x = worm->InitCoord.x, y = worm->InitCoord.y, z = worm->InitCoord.z;
	float s = sinf(worm->Rot.y), c = cosf(worm->Rot.y);
	float at = length;
	ObjNode* mound = worm->ChainNode;

	for (ObjNode* part = worm; part; part = part == worm ? mound->ChainNode : part->ChainNode)
	{
		float t = at / WORM_LENGTH;
		float lean = worm->WormLean * t * t * t;
		float slope = worm->WormLean * 3.0f * t * t / WORM_LENGTH;
		float wave = sinf(at * .013f - worm->Clock * 13.0f) * 20.0f * SDL_clamp(t * 2.0f, 0.0f, 1.0f);

		part->Coord.x = x - s * lean + c * wave;
		part->Coord.y = y + at - fabsf(lean) * .35f;
		part->Coord.z = z - c * lean - s * wave;
		part->Rot.y = worm->Rot.y;
		part->Rot.x = -atanf(slope);
		if (at < -80.0f)
			part->StatusBits |= STATUS_BIT_HIDDEN;
		else
			part->StatusBits &= ~STATUS_BIT_HIDDEN;
		UpdateObjectTransforms(part);
		at -= WORM_SPACING;
	}
}

static void ThrowSoil(const OGLPoint3D* where, float force)
{
	OGLPoint3D p = *where;
	MakePuff(&p, 45, PARTICLE_SObjType_GreySmoke, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, 1.1f);
	MakeSparkExplosion(p.x, p.y, p.z, force, .6f, PARTICLE_SObjType_RedSpark, 0);
}

static void MoveWorm(ObjNode* worm)
{
	float before = worm->Clock;
	float t = worm->Clock += gFramesPerSecondFrac;
	ObjNode* mound = worm->ChainNode;
	OGLPoint3D* hole = &worm->InitCoord;

	if (t > WORM_WARNING + WORM_UP_TIME + WORM_STAY_TIME + WORM_DOWN_TIME)
	{
		StopAChannelIfEffectNum(&worm->EffectChannel, EFFECT_PODWORM);	// it goes back underground, and so does its sound
		DeleteObject(worm);										// (with its parts)
		return;
	}

			/* THE GROUND TREMBLES */

	float grow = ClampFloat(t / WORM_WARNING, 0, 1) * (1.0f - ClampFloat((t - WORM_WARNING - WORM_UP_TIME - WORM_STAY_TIME) / WORM_DOWN_TIME, 0, 1));
	mound->Scale = (OGLVector3D) {.5f + .8f * grow, .1f + 1.1f * grow, .5f + .8f * grow};
	mound->Coord.x = hole->x + (t < WORM_WARNING ? RandomFloat2() * 7.0f : 0);
	mound->Coord.z = hole->z + (t < WORM_WARNING ? RandomFloat2() * 7.0f : 0);
	mound->Coord.y = hole->y - 4.0f;
	UpdateObjectTransforms(mound);

	if (t < WORM_WARNING)
	{
		if ((int) (before / .16f) != (int) (t / .16f))
		{
			OGLPoint3D p = {hole->x + RandomFloat2() * 60.0f, hole->y + 25, hole->z + RandomFloat2() * 60.0f};
			MakePuff(&p, 22, PARTICLE_SObjType_GreySmoke, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, 1.6f);
		}
		return;
	}

			/* OUT! */

	if (!worm->WormIsOut)
	{
		worm->WormIsOut = true;
		OGLPoint3D p = {hole->x, hole->y + 40, hole->z};
		ThrowSoil(&p, 330);
		StopAChannelIfEffectNum(&worm->EffectChannel, EFFECT_MANHOLEROLL);
		worm->EffectChannel = PlayEffectOnce3D(EFFECT_PODWORM, hole, NORMAL_CHANNEL_RATE * 5 / 4, 1.2f);
		PlayEffect_Parms3D(EFFECT_DEBRISSMASH, hole, NORMAL_CHANNEL_RATE * 3 / 2, .6f);
	}

	float u = t - WORM_WARNING;
	float length;
	if (u < WORM_UP_TIME)
		length = sinf(u / WORM_UP_TIME * PI/2);
	else if (u < WORM_UP_TIME + WORM_STAY_TIME)
		length = 1.0f - .05f * sinf((u - WORM_UP_TIME) * 9.0f);
	else
		length = cosf(SDL_min((u - WORM_UP_TIME - WORM_STAY_TIME) / WORM_DOWN_TIME, 1.0f) * PI/2);
	length = -100.0f + length * (WORM_LENGTH + 100.0f);
	PlaceWorm(worm, length);

			/* DOES IT HIT OTTO? */

	if (worm->WormHasHit || !OttoIsPlayingHere() || gPlayerInfo.invincibilityTimer > 0.0f || u > WORM_UP_TIME + WORM_STAY_TIME)
		return;

	if (CalcDistance(hole->x, hole->z, gPlayerInfo.coord.x, gPlayerInfo.coord.z) < WORM_REACH && OttoFeetY() < hole->y + length + 40.0f)
	{
		worm->WormHasHit = true;
		worm->Damage = WORM_DAMAGE;
		if (PlayerGotHit(worm, 0))
		{
			ObjNode* otto = gPlayerInfo.objNode;
			OGLVector2D d = {otto->Coord.x - hole->x, otto->Coord.z - hole->z};
			if (fabsf(d.x) + fabsf(d.y) < 1.0f)
				d.x = 1;
			OGLVector2D_Normalize(&d, &d);
			otto->Delta = (OGLVector3D) {d.x * 750.0f, 900.0f, d.y * 750.0f};
			PlayEffect3D(EFFECT_PLAYERCLANG, &otto->Coord);
		}
	}
}

static void MakeWorm(float x, float z)
{
	float y = GetTerrainY(x, z);
	float toward = CalcYAngleFromPointToPoint(0, x, z, gPlayerInfo.coord.x, gPlayerInfo.coord.z);

	ObjNode* worm = MakeThing(AMBRA_ObjType_WormHead, x, y, z, WORM_SCALE, toward, SLOT_OF_DUMB, STATUS_BIT_ROTXZY | STATUS_BIT_HIDDEN, MoveWorm);
	worm->InitCoord = worm->Coord;
	worm->WormLean = 110.0f + RandomFloat() * 90.0f;

	ObjNode* last = worm->ChainNode = MakeThing(AMBRA_ObjType_Mound, x, y, z, .1f, RandomFloat() * PI2, SLOT_OF_DUMB, 0, nil);
	for (int i = 0; i < WORM_SEGMENTS; i++)
	{
		float scale = WORM_SCALE * (.95f - .015f * i);
		last->ChainNode = MakeThing(AMBRA_ObjType_WormBody, x, y, z, scale, toward, SLOT_OF_DUMB, STATUS_BIT_ROTXZY | STATUS_BIT_HIDDEN, nil);
		last = last->ChainNode;
	}
	worm->EffectChannel = PlayEffect_Parms3D(EFFECT_MANHOLEROLL, &worm->Coord, NORMAL_CHANNEL_RATE * 4 / 5, .8f);
}

static void UpdateWorms(void)
{
	const OGLPoint3D* o = &gPlayerInfo.coord;

	if (!OttoIsPlayingHere() || DistanceToRoad(kWormRoad, o->x, o->z) > ZONE_HALF_WIDTH)
	{
		gWormTimer = .9f;
		return;
	}

	gWormTimer -= gFramesPerSecondFrac;
	if (gWormTimer > 0.0f)
		return;
	gWormTimer = .62f + RandomFloat() * .28f;

			/* ONE WHERE HE WILL BE IF HE GOES STRAIGHT ON, ONE UNDER HIS FEET... */

	const OGLVector3D* v = &gPlayerInfo.objNode->Delta;
	float ahead = (gWormCount++ % 3 != 2) ? WORM_WARNING + WORM_UP_TIME * .5f : 0;
	float x = o->x + v->x * ahead, z = o->z + v->z * ahead;

	if (DistanceToRoad(kWormRoad, x, z) > ZONE_HALF_WIDTH - 60.0f)		// not inside the rocks
	{
		x = o->x;
		z = o->z;
	}
	MakeWorm(x, z);
}


#pragma mark - Meteors

/******************* METEOR *********************/

static void LandMeteor(ObjNode* meteor)
{
	OGLPoint3D p = {gCoord.x, GetTerrainY(gCoord.x, gCoord.z) + 30.0f, gCoord.z};
	float distance = CalcDistance3D(p.x, p.y, p.z, gPlayerInfo.coord.x, gPlayerInfo.coord.y - 60.0f, gPlayerInfo.coord.z);

	MakeSparkExplosion(p.x, p.y, p.z, 520, 1.1f, PARTICLE_SObjType_RedSpark, 0);
	MakePuff(&p, 70, PARTICLE_SObjType_GreySmoke, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, .9f);
	MakePuff(&p, 60, PARTICLE_SObjType_RedFumes, GL_SRC_ALPHA, GL_ONE, 1.4f);
	PlayEffect_Parms3D(EFFECT_MINEEXPLODE, &p, NORMAL_CHANNEL_RATE * (3 + (MyRandomLong() & 1)) / 4, meteor->Harmless ? .4f : .9f);
	meteor->Coord = p;
	UpdateObjectTransforms(meteor);
	ExplodeGeometry(meteor, 500, SHARD_MODE_BOUNCE | SHARD_MODE_FROMORIGIN, 1, .9f);
	if (distance < 1200.0f)
		Rumble(.35f, 180);

	if (!meteor->Harmless && OttoIsPlayingHere() && distance < METEOR_BLAST)
	{
		meteor->Damage = METEOR_DAMAGE;
		if (PlayerGotHit(meteor, 0))
			PushOtto(meteor, 850);
	}
	DeleteObject(meteor);
}

static void MoveMeteor(ObjNode* meteor)
{
	float fps = gFramesPerSecondFrac;
	ObjNode* marker = meteor->ChainNode;

	meteor->MeteorTime += fps;
	float t = meteor->MeteorTime / METEOR_FALL_TIME;

	GetObjectInfo(meteor);
	gCoord.x = meteor->InitCoord.x + meteor->FallFrom[0] * (1.0f - t);
	gCoord.y = meteor->InitCoord.y + meteor->FallFrom[1] * (1.0f - t);
	gCoord.z = meteor->InitCoord.z + meteor->FallFrom[2] * (1.0f - t);

	if (t >= 1.0f)
	{
		gCoord.x = meteor->InitCoord.x;
		gCoord.z = meteor->InitCoord.z;
		LandMeteor(meteor);
		return;
	}

	meteor->Rot.x += fps * 5.0f;
	meteor->Rot.z += fps * 3.0f;
	UpdateObject(meteor);

	if (marker)												// the ring closes on the point where it falls
	{
		float s = METEOR_BLAST * .01f * (1.0f + .7f * (1.0f - t));
		marker->Scale.x = marker->Scale.y = marker->Scale.z = s;
		marker->ColorFilter.a = SDL_min(t * 3.0f, 1.0f) * (.75f + .25f * sinf(t * 40.0f));
		RotateOnTerrain(marker, 14, nil);
		SetObjectTransformMatrix(marker);
	}

			/* FIRE TRAIL */

	meteor->MeteorSmoke -= fps;
	if (meteor->MeteorSmoke <= 0.0f)
	{
		meteor->MeteorSmoke = .05f;
		MakePuff(&gCoord, 34, PARTICLE_SObjType_Fire, GL_SRC_ALPHA, GL_ONE, 2.2f);
	}
}

static void MakeMeteor(float x, float z, Boolean harmless)
{
	float a = RandomFloat() * PI2;
	float y = GetTerrainY(x, z);

	ObjNode* meteor = MakeThing(AMBRA_ObjType_Meteor, x, y, z, harmless ? 1.5f : .95f + RandomFloat() * .3f, RandomFloat() * PI2, SLOT_OF_DUMB, STATUS_BIT_NOFOG, MoveMeteor);
	meteor->InitCoord = (OGLPoint3D) {x, y, z};
	meteor->FallFrom[0] = sinf(a) * 1400.0f;
	meteor->FallFrom[1] = 4200.0f;
	meteor->FallFrom[2] = cosf(a) * 1400.0f;
	meteor->Harmless = harmless;
	meteor->Coord.x += meteor->FallFrom[0];
	meteor->Coord.y += meteor->FallFrom[1];
	meteor->Coord.z += meteor->FallFrom[2];
	UpdateObjectTransforms(meteor);

	if (!harmless)
	{
		ObjNode* marker = MakeThing(AMBRA_ObjType_Marker, x, y + 14, z, 1, 0, SLOT_OF_DUMB + 20,
				STATUS_BIT_GLOW | STATUS_BIT_NOLIGHTING | STATUS_BIT_NOZWRITES | STATUS_BIT_KEEPBACKFACES | STATUS_BIT_NOFOG, nil);
		marker->ColorFilter.a = 0;
		meteor->ChainNode = marker;
	}
}

static void UpdateMeteors(void)
{
	const OGLPoint3D* o = &gPlayerInfo.coord;
	Boolean here = DistanceToRoad(kMeteorRoad, o->x, o->z) < ZONE_HALF_WIDTH + 60.0f;

	if (!OttoIsPlayingHere() || (!here && gBombMode != BOMB_TICKING))
	{
		gMeteorTimer = .6f;
		return;
	}

	gMeteorTimer -= gFramesPerSecondFrac;
	if (gMeteorTimer > 0.0f)
		return;

	if (!here)													// the asteroid is falling apart: only to look at
	{
		float a = gPlayerInfo.objNode->Rot.y + PI + RandomFloat2() * 1.2f, d = 2600.0f + RandomFloat() * 3500.0f;
		gMeteorTimer = .7f + RandomFloat() * .8f;
		MakeMeteor(o->x + sinf(a) * d, o->z + cosf(a) * d, true);
		return;
	}

	gMeteorTimer = METEOR_INTERVAL * (.7f + RandomFloat() * .6f);

	float x, z;
	int tries = 0;
	do
	{
		const OGLVector3D* v = &gPlayerInfo.objNode->Delta;
		float lead = METEOR_FALL_TIME * RandomFloat() * 1.1f, spread = 200.0f + RandomFloat() * 900.0f, a = RandomFloat() * PI2;
		if (MyRandomLong() % 3 == 0)							// some are aimed at him
			spread = RandomFloat() * 160.0f;
		x = o->x + v->x * lead + sinf(a) * spread;
		z = o->z + v->z * lead + cosf(a) * spread;
	} while (DistanceToRoad(kMeteorRoad, x, z) > ZONE_HALF_WIDTH - 40.0f && ++tries < 8);
	if (tries < 8)
		MakeMeteor(x, z, false);
}


#pragma mark - The bomb

/******************* COUNTDOWN ON THE SCREEN *********************/

static void HideCountdown(void)
{
	for (int i = 0; i < (int) SDL_arraysize(gCountdownObjects); i++)
	{
		if (gCountdownObjects[i])
			DeleteObject(gCountdownObjects[i]);
		gCountdownObjects[i] = nil;
	}
}

static void ShowCountdown(void)
{
	HideCountdown();
	gShownSeconds = -1;

	NewObjectDefinitionType def = { .coord = {0, -146, 0}, .scale = .55f, .slot = SPRITE_SLOT + 11 };
	gCountdownObjects[0] = TextMesh_New(Localize(STR_BOMB_WARNING), kTextMeshAlignCenter, &def);
	gCountdownObjects[0]->ColorFilter = (OGLColorRGBA) {1, .86f, .5f, 1};

	def.coord.y = -124;
	def.scale = 1.1f;
	gCountdownObjects[1] = TextMesh_New("00", kTextMeshAlignCenter, &def);
}

static void UpdateCountdownText(void)
{
	int seconds = (int) ceilf(SDL_max(gCountdown, 0.0f));

	if (seconds == gShownSeconds || !gCountdownObjects[1])
		return;

	char text[16];
	gShownSeconds = seconds;
	SDL_snprintf(text, sizeof(text), "%d", seconds);
	TextMesh_Update(text, kTextMeshAlignCenter, gCountdownObjects[1]);
	gCountdownObjects[1]->ColorFilter = seconds <= 15 ? (OGLColorRGBA) {1, .3f, .2f, 1} : (OGLColorRGBA) {1, 1, 1, 1};

	PlayEffect_Parms(EFFECT_WEAPONCLICK, FULL_CHANNEL_VOLUME, FULL_CHANNEL_VOLUME, seconds <= 15 ? NORMAL_CHANNEL_RATE * 2 : NORMAL_CHANNEL_RATE);
	if (seconds <= 10)
		PlayEffectOnce(EFFECT_HEALTHWARNING, FULL_CHANNEL_VOLUME / 2, NORMAL_CHANNEL_RATE);
}


/******************* THE BOMB *********************/

Boolean IsAmbraBombTicking(void)
{
	return gBombMode >= BOMB_TICKING;
}

static void StartBombScene(ObjNode* bomb)
{
	ObjNode* otto = gPlayerInfo.objNode;

	gBombMode = BOMB_SCENE;
	gBombTimer = 0;
	gHideInfobar = true;
	gSceneCamera = true;
	otto->StatusBits |= STATUS_BIT_NOMOVE;
	SetPlayerStandAnim(otto, 6);
	MyFlushEvents();

	OGLVector2D d = {otto->Coord.x - bomb->Coord.x, otto->Coord.z - bomb->Coord.z};
	OGLVector2D_Normalize(&d, &d);
	gSceneCameraFrom = (OGLPoint3D) {bomb->Coord.x + d.x * 1450.0f + d.y * 420.0f, bomb->Coord.y + 460.0f, bomb->Coord.z + d.y * 1450.0f - d.x * 420.0f};
	gSceneCameraTo = (OGLPoint3D) {bomb->Coord.x + d.x * 150.0f, bomb->Coord.y + 270.0f, bomb->Coord.z + d.y * 150.0f};

			/* IF HE DIES, HE TRIES AGAIN FROM HERE */

	gBestCheckpointNum = 99;
	gBestCheckpointCoord = (OGLPoint2D) {bomb->Coord.x + PX(120), bomb->Coord.z + PX(8)};
	gBestCheckpointAim = -PI/2;

	PlayEffectOnce3D(EFFECT_TELEPORTERDRONE, &bomb->Coord, NORMAL_CHANNEL_RATE * 3 / 2, 2.0f);
}

static void EndBombScene(void)
{
	gBombMode = BOMB_TICKING;
	gCountdown = COUNTDOWN_SECONDS;
	gHideInfobar = false;
	gSceneCamera = false;
	gPlayerInfo.objNode->StatusBits &= ~STATUS_BIT_NOMOVE;
	MyFlushEvents();
	ShowCountdown();
	UpdateCountdownText();
	PlaySong(SONG_BRAINBOSS, 0);
}

static void ExplodeBomb(ObjNode* bomb)
{
	HideCountdown();
	MakeWhiteFlash();
	MakeSparkExplosion(bomb->Coord.x, bomb->Coord.y + 300, bomb->Coord.z, 1500, 3, PARTICLE_SObjType_RedSpark, 0);
	PlayEffect_Parms(EFFECT_MINEEXPLODE, FULL_CHANNEL_VOLUME * 2, FULL_CHANNEL_VOLUME * 2, NORMAL_CHANNEL_RATE / 2);
	Rumble(1.0f, 900);
	gPlayerInfo.invincibilityTimer = 0;
	KillPlayer(PLAYER_DEATH_TYPE_EXPLODE);
}

static void MoveBomb(ObjNode* bomb)
{
	float fps = gFramesPerSecondFrac;
	ObjNode* otto = gPlayerInfo.objNode;
	ObjNode* beam = bomb->ChainNode;

	bomb->Clock += fps;

	switch (gBombMode)
	{
		case BOMB_ASLEEP:
			if (OttoIsPlayingHere() && (otto->StatusBits & STATUS_BIT_ONGROUND) && !(otto->StatusBits & STATUS_BIT_NOMOVE)
				&& CalcDistance(bomb->Coord.x, bomb->Coord.z, otto->Coord.x, otto->Coord.z) < BOMB_TRIGGER_DIST)
				StartBombScene(bomb);
			break;

		case BOMB_SCENE:
			GetObjectInfo(otto);
			gDelta = (OGLVector3D) {0, 0, 0};
			TurnObjectTowardTarget(otto, &gCoord, bomb->Coord.x, bomb->Coord.z, 6, false);
			gPlayerInfo.invincibilityTimer = 1;
			UpdatePlayer_Robot(otto);

			{
				float before = gBombTimer;
				gBombTimer += fps;
				if (before < 1.6f && gBombTimer >= 1.6f)					// it wakes up
				{
					PlayEffectOnce(EFFECT_HEALTHWARNING, FULL_CHANNEL_VOLUME, NORMAL_CHANNEL_RATE);
					PlayEffect_Parms3D(EFFECT_DOORCLANKCLOSE, &bomb->Coord, NORMAL_CHANNEL_RATE / 2, 2.0f);
					MakeSparkExplosion(bomb->Coord.x, bomb->Coord.y + 280, bomb->Coord.z, 600, 1.4f, PARTICLE_SObjType_RedSpark, 0);
					Rumble(.6f, 500);
				}
			}
			if (gBombTimer > BOMB_SCENE_TIME)
				EndBombScene();
			break;

		case BOMB_TICKING:
			if (gPlayerIsDead)
			{
				gOttoWasDead = true;
				HideCountdown();
				break;
			}
			if (!gPlayerHasLanded)											// he is going up the ramp
			{
				gBombMode = BOMB_LEFT_BEHIND;
				HideCountdown();
				break;
			}
			if (gOttoWasDead)												// new life: from the beginning
			{
				gOttoWasDead = false;
				gCountdown = COUNTDOWN_SECONDS;
				ShowCountdown();
			}
			gCountdown -= fps;
			UpdateCountdownText();
			if (gCountdown <= 0.0f)
				ExplodeBomb(bomb);
			break;
	}

			/* LIGHT */

	Boolean awake = gBombMode > BOMB_SCENE || (gBombMode == BOMB_SCENE && gBombTimer > 1.6f);
	float blink = .5f + .5f * sinf(bomb->Clock * (awake ? 14.0f : 2.0f));
	beam->Scale.x = beam->Scale.z = awake ? 1.0f + .5f * blink : .9f + .12f * blink;
	beam->ColorFilter = awake ? (OGLColorRGBA) {1, .35f + .3f * blink, .2f, .95f} : (OGLColorRGBA) {1, 1, 1, .85f};
	UpdateObjectTransforms(beam);
	bomb->ColorFilter.g = bomb->ColorFilter.b = awake ? .45f + .55f * blink : 1.0f;
}

static void MakeBomb(float x, float z)
{
	ObjNode* bomb = MakeThing(AMBRA_ObjType_Bomb, x, GetTerrainY(x, z), z, 1.15f, 0, 66, STATUS_BIT_DONTCULL, MoveBomb);
	bomb->CType = CTYPE_MISC;
	bomb->CBits = CBITS_ALLSOLID;
	SetObjectCollisionBounds(bomb, 480, -50, -240, 240, 240, -240);

	ObjNode* beam = MakeThing(AMBRA_ObjType_Beam, x, bomb->Coord.y + 470, z, 1, 0, SLOT_OF_DUMB + 30,
			STATUS_BIT_GLOW | STATUS_BIT_NOLIGHTING | STATUS_BIT_NOZWRITES | STATUS_BIT_KEEPBACKFACES | STATUS_BIT_NOFOG | STATUS_BIT_DONTCULL, nil);
	beam->Scale.y = DOME_RADIUS * .01f;							// up to the top of the dome
	bomb->ChainNode = beam;
}


#pragma mark - Rocks

static void MoveFloating(ObjNode* rock)
{
	rock->BobPhase += gFramesPerSecondFrac * .3f;
	rock->Coord.y = rock->BaseY + sinf(rock->BobPhase) * 90.0f;
	rock->Rot.x += gFramesPerSecondFrac * .06f;
	rock->Rot.y += gFramesPerSecondFrac * .09f;
	UpdateObjectTransforms(rock);

	if (TrackTerrainItem(rock))
		DeleteObject(rock);
}

static void AddBoulder(TerrainItemEntryType* itemPtr, float x, float z)
{
	int kind = itemPtr->parm[0];
	float scale = itemPtr->parm[1] * .1f;
	float rot = itemPtr->parm[2] * (PI2 / 256.0f);

	if (kind == KIND_FLOATING)									// adrift in space
	{
		ObjNode* rock = MakeThing(AMBRA_ObjType_Crag, x, itemPtr->parm[2] * 100.0f, z, scale, 0, 65, gAutoFadeStatusBits, MoveFloating);
		rock->TerrainItemPtr = itemPtr;
		rock->BaseY = rock->Coord.y;
		rock->BobPhase = x;
		return;
	}

	ObjNode* rock = MakeThing(kind == KIND_SPIRE ? AMBRA_ObjType_Spire : AMBRA_ObjType_Crag, x, GetTerrainY(x, z) + (kind == KIND_CRAG ? 20.0f * scale : 0), z, scale, rot, 65,
			gAutoFadeStatusBits, MoveStaticObject);
	float w = (kind == KIND_SPIRE ? 95.0f : 82.0f) * scale;
	rock->TerrainItemPtr = itemPtr;
	rock->CType = CTYPE_MISC;
	rock->CBits = CBITS_ALLSOLID;
	SetObjectCollisionBounds(rock, (kind == KIND_SPIRE ? 290.0f : 80.0f) * scale, -100, -w, w, w, -w);
}


#pragma mark -

/******************* ADD AMBRA ITEM *********************/
//
// parm[0] = KIND_*, parm[1] = scale * 10, parm[2] = angle (256 = full turn) or altitude / 100
// The dome, the gap and the bomb are made once, in UpdateAmbra: they are always there.
//

Boolean AddAmbraItem(TerrainItemEntryType* itemPtr, long x, long z)
{
	switch (itemPtr->parm[0])
	{
		case KIND_CRAG:
		case KIND_SPIRE:
		case KIND_FLOATING:
			AddBoulder(itemPtr, x, z);
			break;

		case KIND_BUTTON:
			AddButton(itemPtr, x, z);
			break;

		case KIND_GOLEM:
			return AddGolem(itemPtr, x, z);

		case KIND_PANEL:
		case KIND_BOMB:
		case KIND_DOME:
			break;

		default:
			DoFatalAlert("AddAmbraItem: bad kind");
	}
	return true;
}


/******************* INIT & UPDATE *********************/

void InitAmbra(void)
{
	InitZaffira();														// drifting particles
	gGapIsOpen = false;
	gPlug = nil;
	gWormTimer = 1;
	gWormCount = 0;
	gMeteorTimer = 1;
	gBombMode = BOMB_ASLEEP;
	gBombTimer = 0;
	gCountdown = 0;
	gOttoWasDead = false;
	SDL_memset(gCountdownObjects, 0, sizeof(gCountdownObjects));
	gDomeOut = gDomeIn = nil;
}

void UpdateAmbra(void)
{
	float fps = gFramesPerSecondFrac;

	if (!gDomeOut)														// (the terrain wasn't ready in InitAmbra)
	{
		MakeDomes();
		MakePanel();
		MakeBomb(DOME_X, DOME_Z);
	}

	MO_Geometry_OffserUVs(MODEL_GROUP_LEVELSPECIFIC, AMBRA_ObjType_Beam, 0, fps * .15f, fps * 1.4f);

	if (!gPlayerInfo.objNode || !gPlayerInfo.objNode->Skeleton)
		return;

	DriftParticles(PARTICLE_SObjType_RedGlint, -100000);
	UpdateWorms();
	UpdateMeteors();
}
