// OPALE: THE HALL OF THE SON (LEVEL 8)
// The ship leaves Otto beside the shuttle of the Son of the Giant Brain. He enters the hall, the door closes, five waves of
// enemies arrive with the lightning, then the Son himself comes down (Enemy_SonBoss.c). If Otto dies, the wave he was fighting
// starts again, not the ones he has already beaten.
// The ground is laid out by tools/make_throne.py after the plan in tools/throne_plan.py, the models are in
// tools/make_storm_models.py. This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"

#define	PX(p)				((p) * MAP2UNIT_VALUE)
#define	DEGREES(a)			((a) * (PI / 180.0f))

		/* THE PLAN: same numbers as in tools/throne_plan.py */

#define	CX					PX(768)
#define	CZ					PX(640)
#define	START_X				PX(768)
#define	START_Z				PX(1330)
#define	SHUTTLE_X			PX(905)
#define	SHUTTLE_Z			PX(1290)
#define	HALL_RADIUS			3500.0f
#define	HALF_DOOR			420.0f
#define	DOOR_HEIGHT			620.0f
#define	COLUMN_RADIUS		2350.0f							// distance from the centre
#define	NUM_COLUMNS			8

#define	DOOR_Z				(CZ + HALL_RADIUS)
#define	CEILING				1900.0f
#define	BALCONY_Z			(CZ - HALL_RADIUS + 430.0f)
#define	BALCONY_Y			640.0f

enum { KIND_CLUSTER, KIND_SPIRES, KIND_MONOLITH, KIND_BANNER };		// parm[0] of map item 118

		/* THE WAVES */

#define	NUM_WAVES			5
#define	WAVE_PAUSE			3.0f
#define	SPAWN_INTERVAL		.3f
#define	SPAWN_WARNING		.7f								// a ring on the floor, then the lightning brings one

enum
{
	FOE_NONE, FOE_ALIEN, FOE_JUMPER, FOE_FLYER, FOE_MUSCLE, FOE_ELITE,
	FOE_ONION, FOE_CORN, FOE_TOMATO, FOE_MUTANT, FOE_MUTANTROBOT, FOE_CLOWN, FOE_STRONGMAN, FOE_ICECUBE, FOE_FLAMESTER, FOE_MANTIS
};

static const Byte kWaves[NUM_WAVES][16] =
{
	{FOE_ALIEN, FOE_ALIEN, FOE_ALIEN, FOE_ALIEN, FOE_ALIEN},
	{FOE_ALIEN, FOE_JUMPER, FOE_ALIEN, FOE_FLYER, FOE_ALIEN, FOE_ALIEN, FOE_JUMPER, FOE_ALIEN, FOE_FLYER},
	{FOE_ALIEN, FOE_MUSCLE, FOE_ALIEN, FOE_MUSCLE, FOE_ALIEN, FOE_ALIEN, FOE_MUSCLE, FOE_ALIEN, FOE_MUSCLE},
	{FOE_ONION, FOE_TOMATO, FOE_CORN, FOE_MUTANT, FOE_MUTANTROBOT, FOE_CLOWN, FOE_STRONGMAN, FOE_ICECUBE, FOE_FLAMESTER, FOE_MANTIS},
	{FOE_ELITE, FOE_ELITE, FOE_ELITE, FOE_ELITE, FOE_ELITE, FOE_ELITE, FOE_ELITE, FOE_ELITE, FOE_ELITE, FOE_ELITE, FOE_ELITE, FOE_ELITE, FOE_ELITE, FOE_ELITE, FOE_ELITE},
};
static const Byte kMostAtOnce[NUM_WAVES] = {5, 9, 9, 10, 8};		// the others come as these fall

enum { STEP_OUTSIDE, STEP_WAVES, STEP_BOSS, STEP_WON };
enum { SCENE_NONE, SCENE_ARRIVAL, SCENE_WELCOME, SCENE_CHALLENGE, SCENE_VICTORY, SCENE_FADE, SCENE_LEAVE };

static Boolean		gBuilt;
static int			gStep, gScene, gScenePage;
static float		gSceneClock;
static ObjNode*		gLeaf;
static Boolean		gDoorOpen;
static ObjNode*		gFader;

static int			gWave;									// 0..4
static int			gNextFoe;								// in kWaves
static float		gSpawnTimer, gPauseTimer;
static int			gFoesLeft;								// to be seen on the screen
static int			gFoesInHall;
static float		gQuietTimer;
static float		gWonTimer;
static Boolean		gWasDead;
static struct { Byte foe; float x, z, timer; } gComing[8];
static ObjNode*		gStatus;								// text under the infobar
static int			gShownStatus;

static TerrainItemEntryType	gFakeItem;						// the enemies of the first game want one


/******************* HELPERS *********************/

static float FromCentre(float x, float z)
{
	return CalcDistance(CX, CZ, x, z);
}

static Boolean IsInHall(float x, float z)
{
	return FromCentre(x, z) < HALL_RADIUS - 60.0f;
}

void KeepInHall(float* x, float* z, float margin)
{
	float d = FromCentre(*x, *z), most = HALL_RADIUS - margin;
	if (d > most)
	{
		*x = CX + (*x - CX) / d * most;
		*z = CZ + (*z - CZ) / d * most;
	}
}

static float DistanceToColumns(float x, float z)
{
	float best = 1e9f;
	for (int i = 0; i < NUM_COLUMNS; i++)
	{
		float a = DEGREES(22.5f + 45.0f * i);
		best = SDL_min(best, CalcDistance(x, z, CX + COLUMN_RADIUS * cosf(a), CZ + COLUMN_RADIUS * sinf(a)));
	}
	return best;
}


#pragma mark - Building

static void MoveLeaf(ObjNode* leaf)
{
	float goal = leaf->InitCoord.y + (gDoorOpen ? DOOR_HEIGHT + 40.0f : 0.0f), step = gFramesPerSecondFrac * 900.0f;
	float before = leaf->Coord.y;

	if (before < goal)
		leaf->Coord.y = SDL_min(before + step, goal);
	else if (before > goal)
	{
		leaf->Coord.y = SDL_max(before - step * 1.6f, goal);
		if (leaf->Coord.y == goal)
		{
			PlayEffect_Parms3D(EFFECT_DOORCLANKCLOSE, &leaf->Coord, NORMAL_CHANNEL_RATE * 3 / 4, 2.0f);
			Rumble(.5f, 250);
		}
	}
	UpdateObjectTransforms(leaf);
	leaf->CType = leaf->Coord.y > leaf->InitCoord.y + 300.0f ? 0 : CTYPE_MISC | CTYPE_BLOCKRAYS;
	CalcObjectBoxFromNode(leaf);
}

static void Build(void)
{
	const uint32_t fixed = STATUS_BIT_DONTCULL;
	float y = GetTerrainY(CX, CZ);

	MakeLevelPiece(THRONE_ObjType_Hall, CX, y, CZ, 0, 1, 60, fixed, nil);
	MakeLevelPiece(THRONE_ObjType_Outside, CX, y, CZ, 0, 1, 60, fixed, nil);
	for (int i = 0; i < NUM_COLUMNS; i++)
	{
		float a = DEGREES(22.5f + 45.0f * i);
		ObjNode* c = MakeLevelPiece(THRONE_ObjType_Column, CX + COLUMN_RADIUS * cosf(a), y, CZ + COLUMN_RADIUS * sinf(a), a, 1, 62, 0, nil);
		MakePieceSolid(c, 115, 115, 1500);
		c->CType |= CTYPE_BLOCKRAYS;
	}
	MakeLevelPiece(THRONE_ObjType_Balcony, CX, y + BALCONY_Y, BALCONY_Z, 0, 1, 61, fixed, nil);

	gLeaf = MakeLevelPiece(THRONE_ObjType_Leaf, CX, y, DOOR_Z, 0, 1, 64, fixed, MoveLeaf);
	gLeaf->InitCoord = gLeaf->Coord;
	MakePieceSolid(gLeaf, HALF_DOOR + 60.0f, 70, 1400);

	float ground = GetTerrainY(SHUTTLE_X, SHUTTLE_Z);
	ObjNode* shuttle = MakeLevelPiece(THRONE_ObjType_Shuttle, SHUTTLE_X, ground + 125.0f, SHUTTLE_Z, .55f, 5, 62, 0, nil);
	MakePieceSolid(shuttle, 190, 220, 260);

	MakeSonBoss(CX, y + BALCONY_Y + 30.0f, BALCONY_Z + 40.0f);
}

Boolean AddThroneItem(TerrainItemEntryType* itemPtr, long x, long z)
{
	static const struct { Byte type; float radius, height; } kPieces[] =
	{
		[KIND_CLUSTER]	= {THRONE_ObjType_Cluster,	85, 260},
		[KIND_SPIRES]	= {THRONE_ObjType_Spires,	80, 480},
		[KIND_MONOLITH]	= {THRONE_ObjType_Monolith,	150, 850},
		[KIND_BANNER]	= {THRONE_ObjType_Banner,	24, 460},
	};
	int kind = itemPtr->parm[0];
	float scale = itemPtr->parm[1] ? itemPtr->parm[1] * .1f : 1.0f;

	GAME_ASSERT(kind < (int) SDL_arraysize(kPieces));
	ObjNode* obj = MakeLevelPiece(kPieces[kind].type, x, GetTerrainY(x, z) - 12.0f * scale, z, itemPtr->parm[2] * (PI2 / 256.0f), scale, 66,
			gAutoFadeStatusBits | (kind == KIND_BANNER ? STATUS_BIT_KEEPBACKFACES : 0), nil);
	obj->TerrainItemPtr = itemPtr;
	MakePieceSolid(obj, kPieces[kind].radius * scale, kPieces[kind].radius * scale, kPieces[kind].height * scale);
	return true;
}


/******************* CAMERA *********************/
//
// It stays on the same side of the wall as Otto.
//

void KeepCameraInThrone(OGLPoint3D* from)
{
	const OGLPoint3D* o = &gPlayerInfo.coord;

	if (gSceneCamera || gStep == STEP_OUTSIDE)
		return;
	if (IsInHall(o->x, o->z))
	{
		float y = GetTerrainY(CX, CZ);
		KeepInHall(&from->x, &from->z, 90);
		float close = CalcDistance(from->x, from->z, o->x, o->z);
		if (close < 420.0f)										// his back is against the wall: look from above
			from->y += (420.0f - close) * .8f;
		from->y = SDL_min(from->y, y + CEILING - 200.0f);
		for (int i = 0; i < NUM_COLUMNS; i++)					// nor in a column
		{
			float a = DEGREES(22.5f + 45.0f * i), x = CX + COLUMN_RADIUS * cosf(a), z = CZ + COLUMN_RADIUS * sinf(a);
			float d = CalcDistance(x, z, from->x, from->z);
			if (d < 190.0f && d > 1.0f)
			{
				from->x = x + (from->x - x) / d * 190.0f;
				from->z = z + (from->z - z) / d * 190.0f;
			}
		}
	}
}


#pragma mark - Status

static void UpdateStatus(void)
{
	char text[128];
	int status = 0;

	if (gScene == SCENE_NONE && gStep == STEP_WAVES)
		status = 1000 * (gWave + 1) + gFoesLeft;
	else if (gScene == SCENE_NONE && gStep == STEP_BOSS && GetSonBoss())
		status = 100000 + (int) ceilf(GetSonBossHealth() * 100.0f);

	if (status == gShownStatus)
		return;
	gShownStatus = status;

	if (gStatus)
		DeleteObject(gStatus);
	gStatus = nil;
	if (!status)
		return;

	if (gStep == STEP_WAVES)
		SDL_snprintf(text, sizeof(text), "%s %d/%d - %s %d", Localize(STR_WAVE), gWave + 1, NUM_WAVES, Localize(STR_ENEMIES_LEFT), gFoesLeft);
	else
		SDL_snprintf(text, sizeof(text), "%s %d%%", Localize(STR_THE_SON), status - 100000);

	NewObjectDefinitionType def = { .coord = {0, -146, 0}, .scale = .55f, .slot = SPRITE_SLOT + 11 };
	gStatus = TextMesh_New(text, kTextMeshAlignCenter, &def);
	gStatus->ColorFilter = (OGLColorRGBA) {1, .9f, .55f, 1};
}


#pragma mark - Waves

// The flamester only fears the freeze gun and the mantis only a giant Otto, and here Otto has neither: in this hall his weapons
// hurt them as they hurt the others. (The fire still feeds the flamester.)
static Boolean ToughFoeHitByWeapon(ObjNode* weapon, ObjNode* foe, OGLPoint3D* where, OGLVector3D* delta)
{
	(void) where;
	(void) delta;
	float r = gPlayerInfo.objNode->Rot.y;

	foe->Delta.x = -sinf(r) * 600.0f;
	foe->Delta.z = -cosf(r) * 600.0f;
	foe->HurtCallback(foe, weapon ? .2f : 1.0f);				// (no weapon = supernova)
	return true;
}

static void SoftenToughFoes(void)
{
	for (ObjNode* n = gFirstNodePtr; n; n = n->NextNode)
		if (n->CType != INVALID_NODE_FLAG && (n->CType & CTYPE_ENEMY) && (n->Kind == ENEMY_KIND_FLAMESTER || n->Kind == ENEMY_KIND_MANTIS))
			for (int w = 0; w < NUM_WEAPON_TYPES; w++)
				if (w != WEAPON_TYPE_FREEZE && w != WEAPON_TYPE_FLAME && w != WEAPON_TYPE_FLARE)
					n->HitByWeaponHandler[w] = ToughFoeHitByWeapon;
}

static void MakeFoe(int foe, float x, float z)
{
	static Boolean (*const kAdd[])(TerrainItemEntryType*, long, long) =
	{
		[FOE_JUMPER] = AddEnemy_JumperAlien, [FOE_FLYER] = AddEnemy_FlyerAlien,
		[FOE_ONION] = AddEnemy_Onion, [FOE_CORN] = AddEnemy_Corn, [FOE_TOMATO] = AddEnemy_Tomato, [FOE_MUTANT] = AddEnemy_Mutant,
		[FOE_MUTANTROBOT] = AddEnemy_MutantRobot, [FOE_CLOWN] = AddEnemy_Clown, [FOE_STRONGMAN] = AddEnemy_StrongMan,
		[FOE_ICECUBE] = AddEnemy_IceCube, [FOE_FLAMESTER] = AddEnemy_Flamester, [FOE_MANTIS] = AddEnemy_Mantis,
	};
	float toOtto = CalcYAngleFromPointToPoint(0, x, z, gPlayerInfo.coord.x, gPlayerInfo.coord.z);

	SDL_memset(&gFakeItem, 0, sizeof(gFakeItem));
	gFakeItem.x = x;
	gFakeItem.y = z;
	gFakeItem.parm[3] = 1;										// always add

	switch (foe)
	{
		case FOE_ALIEN:
			MakeBrainAlien(x, z)->Rot.y = toOtto;
			break;

		case FOE_ELITE:
			MakeEliteBrainAlien(x, z, toOtto);
			break;

		case FOE_MUSCLE:
			gFakeItem.parm[0] = SMERALDA_KIND_MUSCLE;
			AddSmeraldaEnemy(&gFakeItem, x, z);
			break;

		default:
			kAdd[foe](&gFakeItem, x, z);
			SoftenToughFoes();
	}
}

static void PickPlace(float* x, float* z)
{
	const OGLPoint3D* o = &gPlayerInfo.coord;

	for (int i = 0; i < 60; i++)
	{
		float a = RandomFloat() * PI2, d = sqrtf(RandomFloat()) * (HALL_RADIUS - 600.0f);
		*x = CX + sinf(a) * d;
		*z = CZ + cosf(a) * d;
		float far_ = CalcDistance(*x, *z, o->x, o->z);
		if (far_ < 900.0f || far_ > 3200.0f || DistanceToColumns(*x, *z) < 330.0f)
			continue;
		Boolean taken = false;
		for (int j = 0; j < (int) SDL_arraysize(gComing); j++)
			taken |= gComing[j].foe && CalcDistance(*x, *z, gComing[j].x, gComing[j].z) < 300.0f;
		if (!taken)
			return;
	}
}

static Boolean Call(int foe)
{
	for (int i = 0; i < (int) SDL_arraysize(gComing); i++)
		if (!gComing[i].foe)
		{
			PickPlace(&gComing[i].x, &gComing[i].z);
			gComing[i].foe = foe;
			gComing[i].timer = SPAWN_WARNING;
			MakeStrike(gComing[i].x, gComing[i].z, SPAWN_WARNING, 130, 0);
			return true;
		}
	return false;
}

void SummonElites(int count)									// for the Son
{
	if (gFoesInHall < 2)
		while (count--)
			Call(FOE_ELITE);
}

static void UpdateComing(void)
{
	for (int i = 0; i < (int) SDL_arraysize(gComing); i++)
		if (gComing[i].foe && (gComing[i].timer -= gFramesPerSecondFrac) <= 0.0f)
		{
			MakeFoe(gComing[i].foe, gComing[i].x, gComing[i].z);
			gComing[i].foe = FOE_NONE;
		}
}

static void CountFoes(void)
{
	gFoesInHall = 0;
	for (ObjNode* n = gFirstNodePtr; n; n = n->NextNode)
		if (n->CType != INVALID_NODE_FLAG && (n->CType & CTYPE_ENEMY))
			gFoesInHall++;
	for (int i = 0; i < (int) SDL_arraysize(gComing); i++)
		if (gComing[i].foe)
			gFoesInHall++;
}

static void ClearHall(void)										// Otto died
{
	for (ObjNode *n = gFirstNodePtr, *next; n; n = next)
	{
		next = n->NextNode;
		if (n->CType != INVALID_NODE_FLAG && (n->CType & CTYPE_ENEMY))
		{
			n->TerrainItemPtr = nil;
			DeleteEnemy(n);
		}
	}
	SDL_memset(gComing, 0, sizeof(gComing));
}

static void StartWave(int wave)
{
	gWave = wave;
	gNextFoe = 0;
	gSpawnTimer = 0;
	gQuietTimer = 0;
	gPauseTimer = WAVE_PAUSE;
}

static void UpdateWaves(void)
{
	float fps = gFramesPerSecondFrac;
	int total = 0;

	while (total < 16 && kWaves[gWave][total])
		total++;
	gFoesLeft = total - gNextFoe + gFoesInHall;

	if (gPauseTimer > 0.0f)
	{
		gPauseTimer -= fps;
		if (gPauseTimer <= 0.0f)
			DisplayHelpMessage(HELP_MESSAGE_WAVE1 + gWave, 5.0f, true);
		return;
	}

	gSpawnTimer -= fps;
	if (gNextFoe < total)
	{
		if (gSpawnTimer <= 0.0f && gFoesInHall < kMostAtOnce[gWave] && Call(kWaves[gWave][gNextFoe]))
		{
			gNextFoe++;
			gSpawnTimer = SPAWN_INTERVAL;
		}
		return;
	}

			/* IS IT OVER? */

	gQuietTimer = gFoesInHall ? 0 : gQuietTimer + fps;
	if (gQuietTimer < .8f)
		return;

	PlayEffect_Parms(EFFECT_NEWLIFE, FULL_CHANNEL_VOLUME, FULL_CHANNEL_VOLUME, NORMAL_CHANNEL_RATE);
	if (gWave + 1 < NUM_WAVES)
	{
		StartWave(gWave + 1);
		return;
	}
	gStep = STEP_BOSS;
	gScene = SCENE_CHALLENGE;
	gScenePage = -1;
	gSceneClock = 0;
}


#pragma mark - Scenes

static void LookAtSon(void)
{
	float y = GetTerrainY(CX, CZ);
	SceneCamera((OGLPoint3D) {CX - 330, y + BALCONY_Y + 60, BALCONY_Z + 1150}, (OGLPoint3D) {CX, y + BALCONY_Y + 150, BALCONY_Z});
}

static void LookAtOtto(const ObjNode* otto)
{
	float s = sinf(otto->Rot.y), c = cosf(otto->Rot.y), y = otto->Coord.y;		// from the front
	SceneCamera((OGLPoint3D) {otto->Coord.x - s * 480.0f - c * 190.0f, y + 130, otto->Coord.z - c * 480.0f + s * 190.0f}, (OGLPoint3D) {otto->Coord.x, y + 80, otto->Coord.z});
}

static void NextStep(ObjNode* otto, int scene)
{
	FinishScene(otto);
	gScene = scene;
	gScenePage = -1;
	gSceneClock = 0;
}

static void UpdateScenes(ObjNode* otto)
{
	static const LocStrID kWelcome[] = {STR_THRONE_SON_1, STR_THRONE_SON_2, STR_THRONE_OTTO_1};
	static const LocStrID kChallenge[] = {STR_THRONE_SON_3, STR_THRONE_OTTO_2};
	static const LocStrID kVictory[] = {STR_THRONE_OTTO_3, STR_THRONE_OTTO_4};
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
				y = otto->Coord.y;								// Otto, and the shuttle behind him
				SceneCamera((OGLPoint3D) {START_X - 420, y + 190, START_Z + 330}, (OGLPoint3D) {START_X + 420, y + 60, START_Z - 160});
				ShowSceneText(STR_THRONE_ARRIVAL);
			}
			HoldOttoInScene(otto, SHUTTLE_X, SHUTTLE_Z);
			if (IsScenePageOver(gSceneClock, 10))
			{
				otto->Rot.y = 0;
				NextStep(otto, SCENE_NONE);
				DisplayHelpMessage(HELP_MESSAGE_HALL, 7.0f, true);
			}
			break;

		case SCENE_NONE:
			if (gStep == STEP_OUTSIDE && OttoIsPlaying())
			{
				if (!gDoorOpen && otto->Coord.z < DOOR_Z + 1000.0f)
				{
					gDoorOpen = true;
					PlayEffect_Parms3D(EFFECT_DOORCLANKOPEN, &gLeaf->Coord, NORMAL_CHANNEL_RATE * 3 / 4, 2.0f);
				}
				if (otto->Coord.z < DOOR_Z - 520.0f && (otto->StatusBits & STATUS_BIT_ONGROUND))
				{
					gDoorOpen = false;
					gStep = STEP_WAVES;
					gScene = SCENE_WELCOME;
					gScenePage = -1;
					gSceneClock = 0;
				}
			}
			else if (gStep == STEP_WON && OttoIsPlaying() && (gWonTimer += gFramesPerSecondFrac) > 3.0f && (otto->StatusBits & STATUS_BIT_ONGROUND))
			{
				gScene = SCENE_VICTORY;
				gScenePage = -1;
				gSceneClock = 0;
			}
			break;

		case SCENE_WELCOME:
			if (gScenePage < 0)
			{
				if (gSceneClock < .1f)
					break;
				BeginScene(otto);
				gBestCheckpointNum = 99;						// from now on he starts again from here
				gBestCheckpointCoord = (OGLPoint2D) {CX, DOOR_Z - 650.0f};
				gBestCheckpointAim = 0;
				gScenePage = 0;
				gSceneClock = 0;
				LookAtSon();
				ShowSceneText(kWelcome[0]);
				PlayEffect_Parms3D(EFFECT_BRAINPAIN, &GetSonBoss()->Coord, NORMAL_CHANNEL_RATE * 3 / 2, 1.0f);
			}
			HoldOttoInScene(otto, CX, CZ);
			if (!IsScenePageOver(gSceneClock, 12))
				break;
			gSceneClock = 0;
			if (++gScenePage < (int) SDL_arraysize(kWelcome))
			{
				if (gScenePage == 2)
					LookAtOtto(otto);
				ShowSceneText(kWelcome[gScenePage]);
				break;
			}
			NextStep(otto, SCENE_NONE);
			StartWave(0);
			gPauseTimer = 1;
			PlaySong(SONG_BRAINBOSS, 0);
			break;

		case SCENE_CHALLENGE:
			if (gScenePage < 0)
			{
				if (!OttoIsPlaying() || !(otto->StatusBits & STATUS_BIT_ONGROUND))
					break;
				BeginScene(otto);
				gScenePage = 0;
				gSceneClock = 0;
				LookAtSon();
				ShowSceneText(kChallenge[0]);
				PlayEffect_Parms3D(EFFECT_BRAINPAIN, &GetSonBoss()->Coord, NORMAL_CHANNEL_RATE, 1.5f);
			}
			HoldOttoInScene(otto, CX, BALCONY_Z);
			if (!IsScenePageOver(gSceneClock, 12))
				break;
			gSceneClock = 0;
			if (++gScenePage < (int) SDL_arraysize(kChallenge))
			{
				LookAtOtto(otto);
				ShowSceneText(kChallenge[gScenePage]);
				break;
			}
			NextStep(otto, SCENE_NONE);
			StartSonBossFight();
			DisplayHelpMessage(HELP_MESSAGE_SONBOSS, 8.0f, true);
			break;

		case SCENE_VICTORY:
			if (gScenePage < 0)
			{
				BeginScene(otto);
				gScenePage = 0;
				gSceneClock = 0;
				LookAtOtto(otto);
				ShowSceneText(kVictory[0]);
			}
			HoldOttoInScene(otto, otto->Coord.x - sinf(otto->Rot.y) * 500.0f, otto->Coord.z - cosf(otto->Rot.y) * 500.0f);
			if (!IsScenePageOver(gSceneClock, 12))
				break;
			gSceneClock = 0;
			if (++gScenePage < (int) SDL_arraysize(kVictory))
			{
				ShowSceneText(kVictory[gScenePage]);
				break;
			}
			HideSceneText();
			gScene = SCENE_FADE;
			gFader = MakeFadeEvent(false, 1.5f);
			break;

		case SCENE_FADE:										// back to the open air
			HoldOttoInScene(otto, otto->Coord.x - sinf(otto->Rot.y) * 500.0f, otto->Coord.z - cosf(otto->Rot.y) * 500.0f);
			if (gGammaFadeFrac > 0.0f)
				break;
			DeleteObject(gFader);
			gFader = nil;
			MakeFadeEvent(true, 1.5f);
			StartEnvoyScene(otto);
			gScene = SCENE_LEAVE;
			break;

		case SCENE_LEAVE:
			MoveEnvoyScene(otto);
			break;
	}
}


#pragma mark -

/******************* INIT & UPDATE *********************/

void InitThrone(void)
{
	gBuilt = false;
	gStep = STEP_OUTSIDE;
	gScene = SCENE_NONE;
	gScenePage = -1;
	gSceneClock = 0;
	gLeaf = gFader = gStatus = nil;
	gDoorOpen = gWasDead = false;
	gWave = gNextFoe = gFoesInHall = gFoesLeft = 0;
	gShownStatus = 0;
	gWonTimer = 0;
	SDL_memset(gComing, 0, sizeof(gComing));
	InitElectricity();
	InitShipScenes();
	InitBlueAliens();
}

void UpdateThrone(void)
{
	ObjNode* otto = gPlayerInfo.objNode;

	if (!otto || !otto->Skeleton)
		return;

	if (!gBuilt)
	{
		gBuilt = true;
		Build();
		gScene = SCENE_ARRIVAL;
		StartShipDrop(otto, START_X, START_Z, THRONE_ObjType_Ship, THRONE_ObjType_ShipBeam);
	}

	Boolean inside = IsInHall(otto->Coord.x, otto->Coord.z);
	if (!inside)
		DriftParticles(PARTICLE_SObjType_BlueGlint, otto->Coord.y);
	else if (otto->Coord.y > GetTerrainY(CX, CZ) + CEILING - 300.0f)		// keep him under the dome
	{
		otto->Coord.y = gPlayerInfo.coord.y = GetTerrainY(CX, CZ) + CEILING - 300.0f;
		otto->Delta.y = SDL_min(otto->Delta.y, 0.0f);
		UpdateObjectTransforms(otto);
	}

			/* HE DIED, HE COMES BACK */

	if (gPlayerIsDead)
		gWasDead = true;
	else if (gWasDead)
	{
		gWasDead = false;
		if (gStep == STEP_WAVES)
		{
			ClearHall();
			StartWave(gWave);
		}
		else if (gStep == STEP_BOSS && GetSonBoss())
		{
			ClearHall();
			ResetSonBoss();
			gScene = SCENE_NONE;
			StartSonBossFight();
		}
	}

	UpdateComing();
	CountFoes();
	if (gScene == SCENE_NONE && !gPlayerIsDead)
	{
		if (gStep == STEP_WAVES)
			UpdateWaves();
		else if (gStep == STEP_BOSS && IsSonBossDead())
		{
			gStep = STEP_WON;
			ClearHall();
			PlaySong(SONG_SAUCER, 0);
		}
	}
	UpdateScenes(otto);
	UpdateShipScenes();
	UpdateStatus();
}
