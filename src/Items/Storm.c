// OPALE: THE CRYSTAL STORM (LEVEL 7)
// Otto looks for the Son of the Giant Brain in the land of the crystals. Traps: spikes, electric arcs, the electric lake,
// thunderbolts (the rods attract them), the electric floor, the gate with three capacitors and the discharge that only the
// bubble can cross. The level is laid out by tools/make_storm.py, the models are in tools/make_storm_models.py, the enemies
// in Enemy_Storm.c. This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"

#define	PX(p)				((p) * MAP2UNIT_VALUE)			// map pixels to world units
#define	BYTE_ANGLE(b)		((b) * (PI2 / 256.0f))

enum	// parm[0] of map item 117: same order as in tools/make_storm.py
{
	KIND_CLUSTER, KIND_SPIRES, KIND_FLOWERS, KIND_MONOLITH, KIND_ROD, KIND_SPIKES, KIND_ARC, KIND_PRISM, KIND_URCHIN, KIND_JELLY, KIND_VOLT,
	KIND_CAPACITOR, KIND_GATEWAY, KIND_PLATE, KIND_SLAB, KIND_CAMP, KIND_PAD, KIND_CURTAIN, KIND_LANDING, KIND_BANNER, KIND_DESK, KIND_LAIR
};

		/* THE PLAN: same numbers as in tools/make_storm.py */

#define	START_X				PX(380)
#define	START_Z				PX(2520)
#define	LAKE_X				PX(2380)
#define	LAKE_Z				PX(1965)
#define	LAKE_RADIUS			PX(158)
#define	PLAIN_X				PX(2310)
#define	PLAIN_Z				PX(1400)
#define	PLAIN_RADIUS		PX(285)
#define	STATION_X			PX(880)
#define	STATION_Z			PX(1230)
#define	STATION_RADIUS		PX(255)
#define	CAMP_X				PX(2340)
#define	CAMP_Z				PX(440)
#define	PAD_X				PX(2560)
#define	PAD_Z				PX(940)

static const OGLPoint3D kCurtain[2] = {{PX(2479), 0, PX(669)}, {PX(2521), 0, PX(763)}};	// along the road

#define	SPIKES_PERIOD		3.0f
#define	SPIKES_WARNING		.55f
#define	SPIKES_UP_TIME		.85f
#define	SPIKES_DEPTH		250.0f
#define	SPIKES_DAMAGE		.12f

#define	ARC_PERIOD			3.0f
#define	ARC_ON_TIME			1.45f
#define	ARC_WARNING			.4f
#define	ARC_DAMAGE			.14f

#define	PLATE_STEP_TIME		1.7f
#define	PLATE_WARNING		.65f							// they glow before the current comes
#define	PLATE_DAMAGE		.11f
#define	PLATE_HALF			108.0f

#define	LAKE_DAMAGE			.2f
#define	SLAB_HEIGHT			65.0f							// above the water

#define	STRIKE_DAMAGE		.18f
#define	STRIKE_RADIUS		190.0f
#define	STRIKE_WARNING		1.15f
#define	ROD_REACH			430.0f							// near a rod Otto is safe

#define	CURTAIN_HALF_WIDTH	PX(66)
#define	CURTAIN_DAMAGE		.13f

#define	NUM_CAPACITORS		3
#define	CAPACITOR_HEALTH	2.2f

#define	Phase				SpecialF[0]
#define	RedTimer			SpecialF[1]
#define	Period				SpecialF[2]
#define	Which				Special[0]
#define	Column				Special[1]

enum { SCENE_NONE, SCENE_ARRIVAL, SCENE_CAMP, SCENE_LEAVE, SCENE_OVER };

static Boolean		gStarted;
static int			gScene;
static float		gSceneClock;
static int			gScenePage;
static float		gStormTime;
static float		gPlayTime;								// since Otto can move

static Boolean		gCapacitorBroken[NUM_CAPACITORS];
static int			gCapacitorsLeft;
static ObjNode*		gEmitter;
static float		gStrikeTimer, gFarStrikeTimer;
static Boolean		gFellInLake;
static int			gCurtainSide;							// where he was before going in: -1 the camp, 1 beyond
static Boolean		gCrossing;								// with the bubble
static OGLPoint2D	gLastFirmPlace;

static Boolean		gSawSpikes, gSawArcs, gSawRods, gSawStation, gSawFloor, gSawCurtain, gSawLake;
static OGLPoint2D	gRods[16];
static int			gNumRods;


/******************* HELPERS *********************/

static ObjNode* MakePiece(int type, float x, float z, float rot, float scale, uint32_t flags, void (*moveCall)(ObjNode*))
{
	return MakeLevelPiece(type, x, GetTerrainY(x, z), z, rot, scale, 66, flags | gAutoFadeStatusBits, moveCall);
}

//
// For what stands beside the point of its item: the level is loaded in squares, and if a post is in the square next to the one of
// the item, TrackTerrainItem would delete it as soon as it is made, and nothing would make it again.
//

static Boolean IsItemOutOfRange(const ObjNode* obj)
{
	return SeeIfCoordsOutOfRange(obj->TerrainItemPtr->x, obj->TerrainItemPtr->y);
}

static float OttoHeight(void)									// of his feet above the ground
{
	const ObjNode* otto = gPlayerInfo.objNode;
	return otto->Coord.y + otto->BottomOff - GetTerrainY(otto->Coord.x, otto->Coord.z);
}

static float OttoDistance(float x, float z)
{
	return CalcDistance(x, z, gPlayerInfo.coord.x, gPlayerInfo.coord.z);
}

static float PhaseClock(float period, float phase)				// 0..period
{
	float t = fmodf(gStormTime + phase * period, period);
	return t < 0.0f ? t + period : t;
}


#pragma mark - Traps

/******************* SPIKES *********************/

static void MoveSpikes(ObjNode* spikes)
{
	if (TrackTerrainItem(spikes))
	{
		DeleteObject(spikes);
		return;
	}

	float t = PhaseClock(SPIKES_PERIOD, spikes->Phase), before = spikes->Timer;
	float up = 0;
	spikes->Timer = t;

	if (t < SPIKES_WARNING)
		up = .10f + .05f * sinf(t * 60.0f);						// the tips tremble
	else if (t < SPIKES_WARNING + SPIKES_UP_TIME)
		up = SDL_min((t - SPIKES_WARNING) / .09f, 1.0f);
	else
		up = SDL_max(1.0f - (t - SPIKES_WARNING - SPIKES_UP_TIME) / .3f, 0.0f);

	spikes->Coord.y = spikes->InitCoord.y - SPIKES_DEPTH * (1.0f - up);
	UpdateObjectTransforms(spikes);

	float distance = OttoDistance(spikes->Coord.x, spikes->Coord.z);
	if (distance > 2500.0f)
		return;

	if (t >= SPIKES_WARNING && before < SPIKES_WARNING)
	{
		OGLPoint3D p = {spikes->Coord.x, spikes->InitCoord.y + 20.0f, spikes->Coord.z};
		if (spikes->Column == 0)
			PlayEffect_Parms3D(EFFECT_SHATTER, &p, NORMAL_CHANNEL_RATE * 5 / 4, .28f);
		MakeSparkExplosion(p.x, p.y, p.z, 160, .5f, PARTICLE_SObjType_BlueSpark, 12);
	}
	if (up > .5f && distance < 100.0f && OttoCanBeZapped() && OttoHeight() < 190.0f * up)
	{
		ZapOtto(spikes->Coord.x, spikes->Coord.z, SPIKES_DAMAGE, 500);
		gPlayerInfo.objNode->Delta.y = 700;
	}
}


/******************* ELECTRIC ARCS *********************/

static void MoveArc(ObjNode* pylon)
{
	if (IsItemOutOfRange(pylon))
	{
		DeleteObject(pylon);									// (and the other one)
		return;
	}

	const ObjNode* other = pylon->ChainNode;
	float distance = OttoDistance((pylon->Coord.x + other->Coord.x) * .5f, (pylon->Coord.z + other->Coord.z) * .5f);
	if (distance > 7000.0f)
		return;

	float t = PhaseClock(ARC_PERIOD, pylon->Phase), before = pylon->Timer;
	pylon->Timer = t;
	OGLPoint3D a = {pylon->Coord.x, pylon->Coord.y + 356.0f, pylon->Coord.z}, b = {other->Coord.x, other->Coord.y + 356.0f, other->Coord.z};

	if (t > ARC_PERIOD - ARC_WARNING)							// short sparks from the balls
	{
		OGLPoint3D p = {a.x + RandomFloat2() * 160.0f, a.y + RandomFloat2() * 130.0f, a.z + RandomFloat2() * 160.0f};
		OGLPoint3D q = {b.x + RandomFloat2() * 160.0f, b.y + RandomFloat2() * 130.0f, b.z + RandomFloat2() * 160.0f};
		AddBolt(&a, &p, 10, &kBoltCyan);
		AddBolt(&b, &q, 10, &kBoltCyan);
		return;
	}
	if (t > ARC_ON_TIME)
		return;

	if (before > t && distance < 2600.0f)
		PlayEffect_Parms3D(EFFECT_ZAP, &a, NORMAL_CHANNEL_RATE * 4 / 5, .5f);

	AddBolt(&a, &b, 34, &kBoltCyan);
	AddBolt(&a, &b, 20, &kBoltPink);
	for (int i = 0; i < 3; i++)
	{
		OGLPoint3D p = a, q = b;
		p.y -= 90.0f + i * 105.0f;
		q.y -= 90.0f + i * 105.0f;
		AddBolt(&p, &q, 24, &kBoltCyan);
	}

	if (OttoCanBeZapped() && OttoHeight() < 380.0f && DistanceToSegment(gPlayerInfo.coord.x, gPlayerInfo.coord.z, &a, &b) < 60.0f)
	{
		OGLPoint3D old = gPlayerInfo.objNode->OldCoord;			// he goes back where he came from
		const OGLVector3D* v = &gPlayerInfo.objNode->Delta;
		ZapOtto(old.x + v->x, old.z + v->z, ARC_DAMAGE, 750);
	}
}


/******************* ELECTRIC FLOOR *********************/
//
// Two plates out of five are live, and they change at every step.
//

static Boolean IsPlateLive(const ObjNode* plate, int step)
{
	int n = (plate->Column * 2 + plate->Which + step * 2) % 5;
	return n < 2;
}

static void MovePlate(ObjNode* plate)
{
	if (TrackTerrainItem(plate))
	{
		DeleteObject(plate);
		return;
	}

	float distance = OttoDistance(plate->Coord.x, plate->Coord.z);
	if (distance > 6500.0f)
		return;

	int step = (int) (gStormTime / PLATE_STEP_TIME);
	float t = gStormTime - step * PLATE_STEP_TIME;
	Boolean live = IsPlateLive(plate, step);
	OGLPoint3D top = {plate->Coord.x, plate->Coord.y + 9.0f, plate->Coord.z};

	if (live && t < PLATE_WARNING)
	{
		OGLColorRGBA c = {1, .75f, .25f, .22f + .22f * sinf(t * 28.0f)};
		AddGlowSquare(&top, PLATE_HALF * .92f, plate->Rot.y, &c);
	}
	else if (live)
	{
		OGLColorRGBA c = {.25f, .7f, 1, .75f};
		AddGlowSquare(&top, PLATE_HALF * .92f, plate->Rot.y, &c);
		if (distance < 2200.0f && MyRandomLong() % 5 == 0)
		{
			OGLPoint3D a = {top.x + RandomFloat2() * 90.0f, top.y, top.z + RandomFloat2() * 90.0f};
			OGLPoint3D b = {top.x + RandomFloat2() * 90.0f, top.y + 30.0f + RandomFloat() * 80.0f, top.z + RandomFloat2() * 90.0f};
			AddBolt(&a, &b, 10, &kBoltCyan);
		}
		if (OttoCanBeZapped() && OttoHeight() < 40.0f && distance < 150.0f)
		{
			float dx = gPlayerInfo.coord.x - plate->Coord.x, dz = gPlayerInfo.coord.z - plate->Coord.z;
			float s = sinf(plate->Rot.y), c2 = cosf(plate->Rot.y);
			if (fabsf(dx * c2 - dz * s) < PLATE_HALF && fabsf(dx * s + dz * c2) < PLATE_HALF)
				ZapOtto(plate->Coord.x, plate->Coord.z, PLATE_DAMAGE, 250);
		}
	}
}


/******************* THE LAKE *********************/

static void MoveSlab(ObjNode* slab)
{
	float fps = gFramesPerSecondFrac;

	GetObjectInfo(slab);
	if (slab->Which)
	{
		OGLPoint3D old = gCoord;
		gCoord.x = slab->InitCoord.x + sinf(PI2 * (gStormTime / slab->Period + slab->Phase)) * PX(16);
		if (fps > 0.0f)
			gDelta.x = (gCoord.x - old.x) / fps;
	}
	UpdateObject(slab);
}

static void AddSlab(TerrainItemEntryType* itemPtr, float x, float z)
{
	float y;
	if (!GetWaterY(x, z, &y))
		y = GetTerrainY(x, z);

	ObjNode* slab = MakeLevelPiece(STORM_ObjType_Platform, x, y + SLAB_HEIGHT, z, 0, 1.3f, PLAYER_SLOT - 20, gAutoFadeStatusBits, MoveSlab);
	slab->TerrainItemPtr = itemPtr;
	slab->Which = itemPtr->parm[1];
	slab->Phase = itemPtr->parm[2] / 256.0f;
	slab->Period = itemPtr->parm[3] ? itemPtr->parm[3] * .1f : 6.0f;
	slab->CType = CTYPE_MISC | CTYPE_MPLATFORM | CTYPE_BLOCKSHADOW;
	slab->CBits = CBITS_ALLSOLID;
	SetObjectCollisionBounds(slab, 0, -90, -177, 177, 177, -177);
}

void OttoFellInElectricLake(void)								// from the collisions of the player: dealt with later
{
	gFellInLake = true;
}

static void UpdateLake(ObjNode* otto)
{
	float distance = CalcDistance(LAKE_X, LAKE_Z, otto->Coord.x, otto->Coord.z);

			/* SPARKS ON THE WATER */

	if (OttoDistance(LAKE_X, LAKE_Z) < 7500.0f)
		for (int i = 0; i < 4; i++)
			if (MyRandomLong() % 3 == 0)
			{
				float a = RandomFloat() * PI2, d = sqrtf(RandomFloat()) * LAKE_RADIUS * .9f, b = RandomFloat() * PI2, w;
				OGLPoint3D p = {LAKE_X + sinf(a) * d, 0, LAKE_Z + cosf(a) * d};
				if (!GetWaterY(p.x, p.z, &w))
					continue;
				p.y = w + 6.0f;
				OGLPoint3D q = {p.x + sinf(b) * 380.0f, p.y + RandomFloat() * 60.0f, p.z + cosf(b) * 380.0f};
				AddBolt(&p, &q, 30, i & 1 ? &kBoltPink : &kBoltCyan);
			}

	if (gFellInLake)
	{
		gFellInLake = false;
		PlayEffect3D(EFFECT_ZAP, &otto->Coord);
		MakeSparkExplosion(otto->Coord.x, otto->Coord.y, otto->Coord.z, 500.0f, 1.3f, PARTICLE_SObjType_BlueSpark, 0);
		if (gPlayerIsDead || PlayerLoseHealth(LAKE_DAMAGE, PLAYER_DEATH_TYPE_EXPLODE))
			return;

		PlaceOttoInScene(otto, gLastFirmPlace.x, gLastFirmPlace.y, 0);
		gPlayerInfo.invincibilityTimer = 2.0f;
		otto->StatusBits &= ~STATUS_BIT_UNDERWATER;
		CalcObjectBoxFromNode(otto);
		KeepOldCollisionBoxes(otto);
		InitCamera();
		PlayEffect3D(EFFECT_PLAYERTELEPORT, &otto->Coord);
		return;
	}

			/* THE SHORE HE COMES FROM */

	if (distance > LAKE_RADIUS + 130.0f)
		gLastFirmPlace = (OGLPoint2D) {LAKE_X, LAKE_Z + (otto->Coord.z > LAKE_Z ? 1 : -1) * (LAKE_RADIUS + 260.0f)};
}


/******************* THUNDERBOLTS *********************/

static void FindRods(void)
{
	TerrainItemEntryType* items = *gMasterItemList;

	gNumRods = 0;
	for (int i = 0; i < gNumTerrainItems && gNumRods < (int) SDL_arraysize(gRods); i++)
		if (items[i].type == MAP_ITEM_STORM && items[i].parm[0] == KIND_ROD)
			gRods[gNumRods++] = (OGLPoint2D) {items[i].x, items[i].y};
}

static void UpdateThunderbolts(ObjNode* otto)
{
	float fps = gFramesPerSecondFrac;

	gFarStrikeTimer -= fps;
	if (gFarStrikeTimer <= 0.0f)								// far away, for the show
	{
		float a = otto->Rot.y + PI + RandomFloat2() * 1.1f, d = 4500.0f + RandomFloat() * 3500.0f;
		gFarStrikeTimer = 1.6f + RandomFloat() * 3.0f;
		float x = otto->Coord.x + sinf(a) * d, z = otto->Coord.z + cosf(a) * d;
		if (x > 1500.0f && z > 1500.0f && x < gTerrainUnitWidth - 1500.0f && z < gTerrainUnitDepth - 1500.0f)
			MakeStrike(x, z, 0, 250, 0);
	}

	if (!OttoIsPlaying() || CalcDistance(PLAIN_X, PLAIN_Z, otto->Coord.x, otto->Coord.z) > PLAIN_RADIUS)
	{
		gStrikeTimer = .8f;
		return;
	}

	gStrikeTimer -= fps;
	if (gStrikeTimer > 0.0f)
		return;
	gStrikeTimer = .85f + RandomFloat() * .45f;

	float ahead = (MyRandomLong() & 3) ? STRIKE_WARNING * .85f : 0;		// where he is going
	float x = otto->Coord.x + otto->Delta.x * ahead + RandomFloat2() * 60.0f;
	float z = otto->Coord.z + otto->Delta.z * ahead + RandomFloat2() * 60.0f;

	for (int i = 0; i < gNumRods; i++)							// a rod takes it for him
		if (CalcDistance(x, z, gRods[i].x, gRods[i].y) < ROD_REACH || CalcDistance(otto->Coord.x, otto->Coord.z, gRods[i].x, gRods[i].y) < ROD_REACH * .7f)
		{
			OGLPoint3D top = {gRods[i].x, GetTerrainY(gRods[i].x, gRods[i].y) + 880.0f, gRods[i].y};
			MakeSparkExplosion(top.x, top.y, top.z, 300, .8f, PARTICLE_SObjType_BlueSpark, 40);
			MakeStrike(gRods[i].x, gRods[i].y, 0, 100, 0);
			return;
		}
	MakeStrike(x, z, STRIKE_WARNING, STRIKE_RADIUS, STRIKE_DAMAGE);
}


/******************* CAPACITORS AND GATE *********************/

static Boolean HurtCapacitor(ObjNode* capacitor, float damage)
{
	capacitor->Health -= damage;
	capacitor->RedTimer = 1;
	OGLPoint3D p = {capacitor->Coord.x, capacitor->Coord.y + 220.0f, capacitor->Coord.z};

	if (capacitor->Health > .01f)
	{
		PlayEffect_Parms3D(EFFECT_SHATTER, &p, NORMAL_CHANNEL_RATE * 3 / 2, .5f);
		MakeSparkExplosion(p.x, p.y, p.z, 260, .8f, PARTICLE_SObjType_BlueSpark, 0);
		return false;
	}

	gCapacitorBroken[capacitor->Which] = true;
	gCapacitorsLeft--;
	MakePiece(STORM_ObjType_Wreck, capacitor->Coord.x, capacitor->Coord.z, capacitor->Rot.y, 1, 0, nil);
	MakeSparkExplosion(p.x, p.y, p.z, 700, 1.4f, PARTICLE_SObjType_BlueSpark, 0);
	MakePuff(&p, 80, PARTICLE_SObjType_GreySmoke, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, .8f);
	PlayEffect_Parms3D(EFFECT_MINEEXPLODE, &p, NORMAL_CHANNEL_RATE, 1.5f);
	PlayEffect_Parms3D(EFFECT_SHATTER, &p, NORMAL_CHANNEL_RATE * 3 / 4, 1.5f);
	MakeShockRing(p.x, p.z, 950, 620, .12f, &kBoltCyan);
	ExplodeGeometry(capacitor, 500, SHARD_MODE_BOUNCE | SHARD_MODE_FROMORIGIN, 1, .7f);
	Rumble(.6f, 400);
	DisplayHelpMessage(gCapacitorsLeft ? HELP_MESSAGE_CAPACITOR : HELP_MESSAGE_GATEOFF, 5.0f, true);
	capacitor->TerrainItemPtr = nil;
	DeleteObject(capacitor);
	return true;
}

static Boolean CapacitorHitByWeapon(ObjNode* weapon, ObjNode* capacitor, OGLPoint3D* where, OGLVector3D* delta)
{
	(void) where;
	(void) delta;
	HurtCapacitor(capacitor, weapon ? weapon->Damage : 2.5f);
	return true;
}

static Boolean CapacitorPunched(ObjNode* weapon, ObjNode* capacitor, OGLPoint3D* where, OGLVector3D* delta)
{
	(void) weapon;
	(void) where;
	(void) delta;
	HurtCapacitor(capacitor, .5f);
	return true;
}

static void MoveCapacitor(ObjNode* capacitor)
{
	if (TrackTerrainItem(capacitor))
	{
		DeleteObject(capacitor);
		return;
	}
	capacitor->RedTimer = SDL_max(capacitor->RedTimer - gFramesPerSecondFrac * 3.0f, 0.0f);
	capacitor->ColorFilter.g = capacitor->ColorFilter.b = 1.0f - .6f * capacitor->RedTimer;

	if (OttoDistance(capacitor->Coord.x, capacitor->Coord.z) > 5000.0f)
		return;
	OGLPoint3D p = capacitor->Coord;
	for (int i = 0; i < 2; i++)
	{
		float a = RandomFloat() * PI2;
		OGLPoint3D q = {p.x + sinf(a) * 118.0f, p.y + 90.0f + RandomFloat() * 300.0f, p.z + cosf(a) * 118.0f};
		OGLPoint3D c = {p.x, p.y + 120.0f + RandomFloat() * 240.0f, p.z};
		AddBolt(&c, &q, 13, &kBoltCyan);
	}
}

static void AddCapacitor(TerrainItemEntryType* itemPtr, float x, float z)
{
	int which = itemPtr->parm[1];
	if (gCapacitorBroken[which])
	{
		MakePiece(STORM_ObjType_Wreck, x, z, 0, 1, 0, nil)->TerrainItemPtr = itemPtr;
		return;
	}
	ObjNode* capacitor = MakePiece(STORM_ObjType_Capacitor, x, z, 0, 1, 0, MoveCapacitor);
	capacitor->TerrainItemPtr = itemPtr;
	capacitor->Which = which;
	capacitor->Health = CAPACITOR_HEALTH;
	MakePieceSolid(capacitor, 125, 125, 440);
	capacitor->CType |= CTYPE_AUTOTARGETWEAPON;
	capacitor->WeaponAutoTargetOff.y = 180;
	for (int i = 0; i < NUM_WEAPON_TYPES; i++)
		capacitor->HitByWeaponHandler[i] = CapacitorHitByWeapon;
	capacitor->HitByWeaponHandler[WEAPON_TYPE_FIST] = CapacitorPunched;
	capacitor->HurtCallback = HurtCapacitor;
}

static void MoveGateway(ObjNode* post)
{
	if (IsItemOutOfRange(post))
	{
		DeleteObject(post);
		return;
	}

	ObjNode* wall = post->ChainNode;
	const ObjNode* other = wall->ChainNode;

	if (gCapacitorsLeft <= 0)
	{
		wall->CType = 0;
		return;
	}
	if (OttoDistance(wall->Coord.x, wall->Coord.z) > 6500.0f)
		return;
	for (int i = 0; i < 7; i++)
	{
		OGLPoint3D a = {post->Coord.x, post->Coord.y + 60.0f + i * 110.0f, post->Coord.z}, b = {other->Coord.x, other->Coord.y + 60.0f + i * 110.0f, other->Coord.z};
		AddBolt(&a, &b, 34, i & 1 ? &kBoltPink : &kBoltCyan);
	}
	if (OttoCanBeZapped() && DistanceToSegment(gPlayerInfo.coord.x, gPlayerInfo.coord.z, &post->Coord, &other->Coord) < 150.0f)
		ZapOtto(wall->Coord.x, wall->Coord.z - 200.0f, .06f, 800);
}

static void AddGateway(TerrainItemEntryType* itemPtr, float x, float z)
{
	float rot = BYTE_ANGLE(itemPtr->parm[2]), dx = cosf(rot) * PX(64), dz = -sinf(rot) * PX(64);

	ObjNode* post = MakePiece(STORM_ObjType_GatePost, x - dx, z - dz, rot, 1, 0, MoveGateway);
	post->TerrainItemPtr = itemPtr;
	MakePieceSolid(post, 90, 90, 900);

	ObjNode* wall = post->ChainNode = MakeLevelPiece(STORM_ObjType_GatePost, x, GetTerrainY(x, z), z, 0, 1, 67, STATUS_BIT_HIDDEN, nil);
	MakePieceSolid(wall, fabsf(dx) + 60.0f, 70, 3000);
	ObjNode* other = wall->ChainNode = MakeLevelPiece(STORM_ObjType_GatePost, x + dx, GetTerrainY(x + dx, z + dz), z + dz, rot, 1, 68, gAutoFadeStatusBits, nil);
	MakePieceSolid(other, 90, 90, 900);
}


/******************* THE DISCHARGE *********************/
//
// It never stops: only the bubble can cross it.
//

static void MoveCurtain(ObjNode* curtain)
{
	if (TrackTerrainItem(curtain))
	{
		DeleteObject(curtain);
		return;
	}
	if (OttoDistance(curtain->Coord.x, curtain->Coord.z) > 6500.0f)
		return;

	const OGLPoint3D *a = &kCurtain[0], *b = &kCurtain[1];
	float length = CalcDistance(a->x, a->z, b->x, b->z);
	float ux = (b->x - a->x) / length, uz = (b->z - a->z) / length;

	for (int i = 0; i < 18; i++)								// from posts to posts, and from the ground
	{
		float t = (i / 2 + .5f) / 9.0f * length, s = (i & 1) ? 1.0f : -1.0f;
		OGLPoint3D p = {a->x + ux * t - uz * s * CURTAIN_HALF_WIDTH, 0, a->z + uz * t + ux * s * CURTAIN_HALF_WIDTH};
		float t2 = t + RandomFloat2() * 180.0f, w = RandomFloat2() * CURTAIN_HALF_WIDTH * .8f;
		OGLPoint3D q = {a->x + ux * t2 - uz * w, 0, a->z + uz * t2 + ux * w};
		p.y = GetTerrainY(p.x, p.z) + 120.0f + RandomFloat() * 500.0f;
		q.y = GetTerrainY(q.x, q.z);
		AddBolt(&p, &q, 30, i % 3 ? &kBoltCyan : &kBoltPink);
	}

			/* WHO IS INSIDE WITHOUT THE BUBBLE IS THROWN OUT */

	ObjNode* otto = gPlayerInfo.objNode;
	if (!otto || gSceneCamera || gPlayerIsDead)
		return;
	float x = otto->Coord.x, z = otto->Coord.z;
	float along = (x - a->x) * ux + (z - a->z) * uz;
	if (along < 0.0f || along > length || fabsf((x - a->x) * -uz + (z - a->z) * ux) > CURTAIN_HALF_WIDTH + 200.0f)
	{
		gCurtainSide = along < length * .5f ? -1 : 1;
		gCrossing = false;
		return;
	}
	if (IsBubbleOn())
	{
		gCrossing = true;
		return;
	}
	if (gCrossing)												// it ended too soon: towards the nearest end
		gCurtainSide = along < length * .5f ? -1 : 1;

	ZapOtto(x - ux * gCurtainSide * 100.0f, z - uz * gCurtainSide * 100.0f, CURTAIN_DAMAGE, 1100);
	otto->Coord.x += ux * gCurtainSide * 1700.0f * gFramesPerSecondFrac;
	otto->Coord.z += uz * gCurtainSide * 1700.0f * gFramesPerSecondFrac;
	gPlayerInfo.coord = otto->Coord;
}

static void AddCurtain(TerrainItemEntryType* itemPtr, float x, float z)
{
	const OGLPoint3D *a = &kCurtain[0], *b = &kCurtain[1];
	float length = CalcDistance(a->x, a->z, b->x, b->z), ux = (b->x - a->x) / length, uz = (b->z - a->z) / length;

	ObjNode* curtain = MakeLevelPiece(STORM_ObjType_GatePost, x, GetTerrainY(x, z), z, 0, 1, 66, STATUS_BIT_HIDDEN, MoveCurtain);
	curtain->TerrainItemPtr = itemPtr;

	ObjNode* last = curtain;
	for (int i = 0; i < 6; i++)
	{
		float t = (i / 2) * .5f * length, s = (i & 1) ? CURTAIN_HALF_WIDTH : -CURTAIN_HALF_WIDTH;
		float px = a->x + ux * t - uz * s, pz = a->z + uz * t + ux * s;
		last->ChainNode = MakeLevelPiece(STORM_ObjType_GatePost, px, GetTerrainY(px, pz), pz, i, .85f, 67 + i, gAutoFadeStatusBits, nil);
		last = last->ChainNode;
		MakePieceSolid(last, 75, 75, 760);
	}
}


#pragma mark - The bubble

static void MoveEmitter(ObjNode* dais)
{
	ObjNode* emitter = dais->ChainNode;
	if (!emitter)
		return;
	if (OwnsBubble())
	{
		dais->ChainNode = nil;
		gEmitter = nil;
		DeleteObject(emitter);
		return;
	}
	emitter->Timer += gFramesPerSecondFrac;
	emitter->Rot.y += gFramesPerSecondFrac * 1.6f;
	emitter->Coord.y = dais->Coord.y + 190.0f + sinf(emitter->Timer * 2.2f) * 14.0f;
	UpdateObjectTransforms(emitter);

	OGLColorRGBA c = kBoltCyan;
	c.a = .5f + .3f * sinf(emitter->Timer * 3.0f);
	AddGlowRing(dais->Coord.x, dais->Coord.z, 230.0f + 25.0f * sinf(emitter->Timer * 3.0f), 28, &c);
}

static void AddCamp(TerrainItemEntryType* itemPtr, float x, float z)
{
	ObjNode* dais = MakePiece(STORM_ObjType_Dais, x, z, 0, 1, 0, MoveEmitter);
	dais->TerrainItemPtr = itemPtr;
	MakePieceSolid(dais, 110, 110, 90);
	if (!OwnsBubble())
	{
		gEmitter = dais->ChainNode = MakeLevelPiece(STORM_ObjType_Emitter, x, dais->Coord.y + 190.0f, z, 0, 1.7f, 67, STATUS_BIT_ROTXZY, nil);
		gEmitter->Rot.x = .3f;
	}
}


#pragma mark - Items

/******************* ADD STORM ITEM *********************/
//
// parm[0] = KIND_*, for the scenery parm[1] = scale * 10 (0 = 1), parm[2] = rotation / 256
//

static void AddScenery(TerrainItemEntryType* itemPtr, float x, float z)
{
	static const struct { Byte type; float radius, height; } kPieces[] =
	{
		[KIND_CLUSTER]	= {STORM_ObjType_Cluster,	85, 260},
		[KIND_SPIRES]	= {STORM_ObjType_Spires,	80, 480},
		[KIND_FLOWERS]	= {STORM_ObjType_Flowers,	0, 0},
		[KIND_MONOLITH]	= {STORM_ObjType_Monolith,	150, 850},
		[KIND_ROD]		= {STORM_ObjType_Rod,		50, 880},
		[KIND_BANNER]	= {STORM_ObjType_Banner,	24, 460},
		[KIND_DESK]		= {STORM_ObjType_Desk,		125, 240},
	};
	int kind = itemPtr->parm[0];
	float scale = itemPtr->parm[1] && kind != KIND_ROD ? itemPtr->parm[1] * .1f : 1.0f;

	ObjNode* obj = MakePiece(kPieces[kind].type, x, z, BYTE_ANGLE(itemPtr->parm[2]), scale, kind == KIND_BANNER ? STATUS_BIT_KEEPBACKFACES : 0, nil);
	obj->TerrainItemPtr = itemPtr;
	obj->Coord.y -= 12.0f * scale;
	UpdateObjectTransforms(obj);
	if (kPieces[kind].radius > 0.0f)
		MakePieceSolid(obj, kPieces[kind].radius * scale, kPieces[kind].radius * scale, kPieces[kind].height * scale);
}

Boolean AddStormItem(TerrainItemEntryType* itemPtr, long x, long z)
{
	ObjNode* obj;

	switch (itemPtr->parm[0])
	{
		case KIND_CLUSTER:
		case KIND_SPIRES:
		case KIND_FLOWERS:
		case KIND_MONOLITH:
		case KIND_ROD:
		case KIND_BANNER:
		case KIND_DESK:
			AddScenery(itemPtr, x, z);
			break;

		case KIND_SPIKES:
			obj = MakePiece(STORM_ObjType_Spikes, x, z, (x + z) % 6, 1, 0, MoveSpikes);
			obj->TerrainItemPtr = itemPtr;
			obj->InitCoord = obj->Coord;
			obj->Phase = itemPtr->parm[1] / -256.0f;
			obj->Column = itemPtr->parm[2];						// one of each row is heard
			break;

		case KIND_ARC:
		{
			float rot = BYTE_ANGLE(itemPtr->parm[2]), dx = cosf(rot) * PX(itemPtr->parm[3]), dz = -sinf(rot) * PX(itemPtr->parm[3]);
			obj = MakePiece(STORM_ObjType_Pylon, x - dx, z - dz, 0, 1, 0, MoveArc);
			obj->TerrainItemPtr = itemPtr;
			obj->Phase = itemPtr->parm[1] / 256.0f;
			MakePieceSolid(obj, 48, 48, 380);
			obj->ChainNode = MakeLevelPiece(STORM_ObjType_Pylon, x + dx, GetTerrainY(x + dx, z + dz), z + dz, 0, 1, 67, gAutoFadeStatusBits, nil);
			MakePieceSolid(obj->ChainNode, 48, 48, 380);
			break;
		}

		case KIND_PLATE:
			obj = MakePiece(STORM_ObjType_Plate, x, z, BYTE_ANGLE(itemPtr->parm[3]), 1, 0, MovePlate);
			obj->TerrainItemPtr = itemPtr;
			obj->Which = itemPtr->parm[1];
			obj->Column = itemPtr->parm[2];
			break;

		case KIND_VOLT:
			if (gNumEnemies >= gMaxEnemies)
				return false;
			obj = MakeBrainAlienOfType(SKELETON_TYPE_VOLTALIEN, x, z);
			obj->TerrainItemPtr = itemPtr;
			obj->Health = 1.1f;
			break;

		case KIND_PRISM:		AddPrism(itemPtr, x, z);		break;
		case KIND_URCHIN:		AddUrchin(itemPtr, x, z);		break;
		case KIND_JELLY:		AddJellyfish(itemPtr, x, z);	break;
		case KIND_CAPACITOR:	AddCapacitor(itemPtr, x, z);	break;
		case KIND_GATEWAY:		AddGateway(itemPtr, x, z);		break;
		case KIND_SLAB:			AddSlab(itemPtr, x, z);			break;
		case KIND_CAMP:			AddCamp(itemPtr, x, z);			break;
		case KIND_CURTAIN:		AddCurtain(itemPtr, x, z);		break;

		case KIND_PAD:											// painted on the ground
		case KIND_LANDING:
		case KIND_LAIR:
			break;

		default:
			DoFatalAlert("AddStormItem: bad kind");
	}
	return true;
}


/******************* THE ELECTRIC ALIENS *********************/

void StormAlienDied(ObjNode* alien)								// from KillBrainAlien
{
	if (alien->Type != SKELETON_TYPE_VOLTALIEN || alien->CType == CTYPE_MISC)
		return;
	MakeShockRing(alien->Coord.x, alien->Coord.z, 620, 480, .1f, &kBoltGold);
}

static void SparkVoltAliens(void)
{
	for (ObjNode* n = gFirstNodePtr; n; n = n->NextNode)
	{
		if (n->Genre != SKELETON_GENRE || n->Type != SKELETON_TYPE_VOLTALIEN || !(n->CType & CTYPE_ENEMY) || (n->StatusBits & STATUS_BIT_ISCULLED) || MyRandomLong() % 3)
			continue;
		OGLPoint3D a = {n->Coord.x + RandomFloat2() * 60.0f, n->Coord.y + 160.0f + RandomFloat() * 60.0f, n->Coord.z + RandomFloat2() * 60.0f};
		OGLPoint3D b = {n->Coord.x + RandomFloat2() * 90.0f, n->Coord.y + RandomFloat() * 140.0f, n->Coord.z + RandomFloat2() * 90.0f};
		AddBolt(&a, &b, 9, &kBoltGold);
	}
}


#pragma mark - Scenes

static void UpdateScenes(ObjNode* otto)
{
	static const LocStrID kCampPages[] = {STR_STORM_CAMP_1, STR_STORM_CAMP_2, STR_STORM_CAMP_3};
	float y;

	gSceneClock += gFramesPerSecondFrac;

	switch (gScene)
	{
		case SCENE_ARRIVAL:
			if (gScenePage < 0)
			{
				if (!MoveShipDrop(otto))
					break;
				gScenePage = 0;
				gSceneClock = 0;
				y = otto->Coord.y;
				SceneCamera((OGLPoint3D) {START_X - 190, y + 130, START_Z - 480}, (OGLPoint3D) {START_X + 20, y + 80, START_Z});
				ShowSceneText(STR_STORM_ARRIVAL);
			}
			HoldOttoInScene(otto, START_X, START_Z - 900.0f);
			if (IsScenePageOver(gSceneClock, 9))
			{
				FinishScene(otto);
				gScene = SCENE_NONE;
			}
			break;

		case SCENE_NONE:
			if (!OttoIsPlaying())
				break;
			if (!OwnsBubble() && OttoDistance(CAMP_X, CAMP_Z) < 290.0f)
			{
				gScene = SCENE_CAMP;
				gScenePage = 0;
				gSceneClock = 0;
				BeginScene(otto);
				gBestCheckpointCoord = (OGLPoint2D) {CAMP_X, CAMP_Z + 330.0f};
				gBestCheckpointNum = 99;
				gBestCheckpointAim = PI;
				y = GetTerrainY(CAMP_X, CAMP_Z);
				PlaceOttoInScene(otto, CAMP_X, CAMP_Z + 300.0f, 0);
				SceneCamera((OGLPoint3D) {CAMP_X + 480, y + 330, CAMP_Z + 820}, (OGLPoint3D) {CAMP_X - 30, y + 160, CAMP_Z});
				ShowSceneText(kCampPages[0]);
			}
			else if (OwnsBubble() && OttoDistance(PAD_X, PAD_Z) < 230.0f && (otto->StatusBits & STATUS_BIT_ONGROUND) && !IsBubbleOn())
			{
				gScene = SCENE_LEAVE;
				gScenePage = 0;
				gSceneClock = 0;
				BeginScene(otto);
				y = otto->Coord.y;
				PlaceOttoInScene(otto, PAD_X, PAD_Z, PI);
				SceneCamera((OGLPoint3D) {PAD_X - 190, y + 130, PAD_Z + 480}, (OGLPoint3D) {PAD_X + 20, y + 80, PAD_Z});
				ShowSceneText(STR_STORM_LEAVE);
			}
			break;

		case SCENE_CAMP:
			HoldOttoInScene(otto, CAMP_X, CAMP_Z);
			if (!IsScenePageOver(gSceneClock, 12))
				break;
			gSceneClock = 0;
			if (++gScenePage == 1)								// he looks at the thing on the pedestal
			{
				y = GetTerrainY(CAMP_X, CAMP_Z);
				SceneCamera((OGLPoint3D) {CAMP_X - 230, y + 260, CAMP_Z + 430}, (OGLPoint3D) {CAMP_X, y + 185, CAMP_Z});
			}
			if (gScenePage < (int) SDL_arraysize(kCampPages))
			{
				ShowSceneText(kCampPages[gScenePage]);
				break;
			}
			GiveBubble();
			PlayEffect_Parms(EFFECT_NEWLIFE, FULL_CHANNEL_VOLUME, FULL_CHANNEL_VOLUME, NORMAL_CHANNEL_RATE);
			otto->Rot.y = PI;									// towards the way out
			FinishScene(otto);
			gScene = SCENE_NONE;
			DisplayHelpMessage(HELP_MESSAGE_BUBBLE, 12.0f, true);
			break;

		case SCENE_LEAVE:
			if (gScenePage == 0)
			{
				HoldOttoInScene(otto, PAD_X, PAD_Z + 900.0f);
				if (IsScenePageOver(gSceneClock, 10))
				{
					HideSceneText();
					gScenePage = 1;
					StartShipPickup(otto, PAD_X, PAD_Z, STORM_ObjType_Ship, STORM_ObjType_ShipBeam);
				}
			}
			else if (MoveShipPickup(otto))
			{
				gScene = SCENE_OVER;
				gLevelCompleted = true;
				gLevelCompletedCoolDownTimer = 0;
			}
			break;
	}
}


/******************* ADVICE, THE FIRST TIME *********************/

static void Advise(Boolean* seen, Boolean here, int message)
{
	if (*seen || !here)
		return;
	*seen = true;
	DisplayHelpMessage(message, 7.0f, true);
}

static void UpdateAdvice(void)
{
	if (!OttoIsPlaying())
		return;
	Advise(&gSawSpikes, OttoDistance(PX(690), PX(1900)) < 550.0f, HELP_MESSAGE_SPIKES);
	Advise(&gSawArcs, OttoDistance(PX(1560), PX(2343)) < 600.0f, HELP_MESSAGE_ARCS);
	Advise(&gSawLake, OttoDistance(PX(2380), PX(2190)) < 800.0f, HELP_MESSAGE_ELECTRICLAKE);
	Advise(&gSawRods, OttoDistance(PLAIN_X, PLAIN_Z) < PLAIN_RADIUS + 100.0f, HELP_MESSAGE_RODS);
	Advise(&gSawStation, OttoDistance(STATION_X, STATION_Z) < STATION_RADIUS, HELP_MESSAGE_CAPACITORS);
	Advise(&gSawFloor, OttoDistance(PX(930), PX(565)) < 700.0f, HELP_MESSAGE_ELECTRICFLOOR);
	Advise(&gSawCurtain, !OwnsBubble() && OttoDistance(kCurtain[0].x, kCurtain[0].z) < 750.0f, HELP_MESSAGE_CURTAIN);
}


/******************* CAN THE SAUCER GO AFTER THEM? *********************/
//
// The saucers wait until Otto has a fair chance: not while he comes down from the ship, nor for a while after that, and whoever
// stands behind the electric arcs is safe until he has crossed the last one.
//

#define	SAUCER_GRACE_TIME	10.0f
#define	LAST_ARC_X			PX(2068)						// (see make_storm.py)

Boolean CanStormSaucerChase(const ObjNode* who)
{
	if (!OttoIsPlaying())
		return false;
	if (gPlayTime < SAUCER_GRACE_TIME)
		return false;
	if (who->Coord.x > LAST_ARC_X && who->Coord.x < PX(2290) && who->Coord.z > PX(2200) && gPlayerInfo.coord.x < LAST_ARC_X + 100.0f)
		return false;
	return true;
}


#pragma mark -

/******************* INIT & UPDATE *********************/

void InitStorm(void)
{
	gStarted = false;
	gScene = SCENE_NONE;
	gSceneClock = 0;
	gScenePage = -1;
	gStormTime = 0;
	gPlayTime = 0;
	gEmitter = nil;
	gCapacitorsLeft = NUM_CAPACITORS;
	SDL_memset(gCapacitorBroken, 0, sizeof(gCapacitorBroken));
	gStrikeTimer = gFarStrikeTimer = 1;
	gFellInLake = false;
	gCurtainSide = -1;
	gCrossing = false;
	gLastFirmPlace = (OGLPoint2D) {LAKE_X, LAKE_Z + LAKE_RADIUS + 260.0f};
	gSawSpikes = gSawArcs = gSawRods = gSawStation = gSawFloor = gSawCurtain = gSawLake = false;
	InitElectricity();
	InitShipScenes();
}

void UpdateStorm(void)
{
	ObjNode* otto = gPlayerInfo.objNode;

	gStormTime += gFramesPerSecondFrac;
	if (!otto || !otto->Skeleton)
		return;

	if (!gStarted)
	{
		gStarted = true;
		FindRods();
		gScene = SCENE_ARRIVAL;
		StartShipDrop(otto, START_X, START_Z, STORM_ObjType_Ship, STORM_ObjType_ShipBeam);
	}

	DriftParticles(PARTICLE_SObjType_BlueGlint, otto->Coord.y);
	UpdateLake(otto);
	UpdateThunderbolts(otto);
	SparkVoltAliens();
	UpdateScenes(otto);
	UpdateShipScenes();
	if (OttoIsPlaying())
		gPlayTime += gFramesPerSecondFrac;
	UpdateAdvice();
}
