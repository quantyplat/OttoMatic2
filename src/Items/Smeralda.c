// SMERALDA
// The green planet: alien crops, the mountain where emeralds roll down, the wall behind the dragon.
// This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"

#define	PX(n)				((n) * 14.0625f)			// map pixels to world units

#define	SwayPhase			SpecialF[0]
#define	SwayPower			SpecialF[1]
#define	FullSize			SpecialF[2]

#define	RoadPos				SpecialF[0]					// how far up the road
#define	Lane				SpecialF[1]					// how far from the middle of the road
#define	Speed				SpecialF[2]
#define	HopPhase			SpecialF[3]
#define	Radius				SpecialF[4]
#define	StopAt				SpecialF[5]

#define	ROCK_DAMAGE			.15f
#define	ROCK_HOP			95.0f
#define	ROAD_POINTS			5

static const OGLPoint2D gClimb[ROAD_POINTS] =			// CLIMB in tools/make_smeralda.py
{
	{PX(450), PX(1262)}, {PX(330), PX(1050)}, {PX(565), PX(895)}, {PX(380), PX(700)}, {PX(440), PX(560)}
};
static float	gRoadLength;
static float	gRockTimer;
static ObjNode*	gBarrier;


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


#pragma mark - Crops

/******************* MOVE PLANT *********************/
//
// They sway and breathe a little; they shake when somebody passes by.
//

static void MovePlant(ObjNode* plant)
{
	if (TrackTerrainItem(plant))
	{
		DeleteObject(plant);
		return;
	}

	if (plant->StatusBits & STATUS_BIT_ISCULLED)
		return;

	float fps = gFramesPerSecondFrac;
	float distance = CalcDistance(plant->Coord.x, plant->Coord.z, gPlayerInfo.coord.x, gPlayerInfo.coord.z);
	float wanted = distance < 330.0f ? 1.0f : .22f;

	plant->SwayPower += (wanted - plant->SwayPower) * SDL_min(fps * 4.0f, 1.0f);
	plant->SwayPhase += fps * (1.3f + 7.0f * (plant->SwayPower - .2f));

	float w = plant->SwayPower * .11f;
	plant->Rot.x = sinf(plant->SwayPhase) * w;
	plant->Rot.z = cosf(plant->SwayPhase * .8f) * w;
	if (plant->Type == SMERALDA_ObjType_Watermelon || plant->Type == SMERALDA_ObjType_Eggplant)
	{
		float s = 1.0f + .06f * sinf(plant->SwayPhase * 1.6f);
		plant->Scale.y = plant->FullSize * s;
		plant->Scale.x = plant->Scale.z = plant->FullSize * (2.0f - s);
	}
	UpdateObjectTransforms(plant);
}

static Boolean AddPlantOrProp(TerrainItemEntryType* itemPtr, float x, float z)
{
	int type = itemPtr->parm[0];
	float scale = itemPtr->parm[1] * .1f;
	float rot = itemPtr->parm[2] * (PI2 / 256.0f);
	Boolean isPlant = type <= SMERALDA_ObjType_Carrot;
	Boolean leaves = isPlant || type == SMERALDA_ObjType_Wheat;
	float halfWidth = 0, top = 300;

	ObjNode* thing = MakeThing(type, x, GetTerrainY(x, z) - (leaves ? 4 : 10) * scale, z, scale, rot, 65,
			gAutoFadeStatusBits | (leaves ? STATUS_BIT_KEEPBACKFACES | STATUS_BIT_CLIPALPHA : 0), isPlant ? MovePlant : MoveStaticObject);
	thing->TerrainItemPtr = itemPtr;
	thing->FullSize = scale;
	thing->SwayPhase = rot * 3.0f;

	switch (type)
	{
		case SMERALDA_ObjType_Tomato:
		case SMERALDA_ObjType_Eggplant:		halfWidth = 36;		break;
		case SMERALDA_ObjType_Banana:		halfWidth = 40;		break;
		case SMERALDA_ObjType_Carrot:		halfWidth = 62;		break;
		case SMERALDA_ObjType_Watermelon:	halfWidth = 84;		top = 160;	break;
		case SMERALDA_ObjType_Scarecrow:	halfWidth = 40;		break;
		case SMERALDA_ObjType_Boulder:		halfWidth = 82;		top = 80;	break;
		case SMERALDA_ObjType_Crystals:		halfWidth = 55;		top = 170;	break;
		case SMERALDA_ObjType_Barn:			halfWidth = 340;	top = 650;	break;
	}

	if (halfWidth > 0)
	{
		float w = halfWidth * scale;
		thing->CType = CTYPE_MISC;
		thing->CBits = CBITS_ALLSOLID;
		SetObjectCollisionBounds(thing, top * scale, -100, -w, w, w, -w);
	}

	if (type == SMERALDA_ObjType_Barn)
	{
		thing->CType |= CTYPE_BLOCKCAMERA | CTYPE_BLOCKRAYS;
		SetObjectCollisionBounds(thing, top * scale, -100, -345 * scale, 345 * scale, 430 * scale, -430 * scale);

		ObjNode* silo = MakeThing(SMERALDA_ObjType_Boulder, x + 540 * scale, thing->Coord.y, z - 120 * scale, 1, 0, 65, STATUS_BIT_HIDDEN, nil);
		silo->CType = CTYPE_MISC | CTYPE_BLOCKCAMERA;					// just something solid where the silo stands
		silo->CBits = CBITS_ALLSOLID;
		SetObjectCollisionBounds(silo, 700 * scale, -100, -130 * scale, 130 * scale, 130 * scale, -130 * scale);
		thing->ChainNode = silo;
	}
	else if (isPlant)
		AttachShadowToObject(thing, SHADOW_TYPE_CIRCULAR, 4 * scale, 4 * scale, false);

	return true;
}


#pragma mark - Rolling emeralds

/******************* WHERE IS IT ON THE ROAD *********************/

static void GetRoadPoint(float s, OGLPoint2D* p)
{
	s = ClampFloat(s, 0, gRoadLength);
	for (int i = 0; i < ROAD_POINTS - 1; i++)
	{
		float dx = gClimb[i+1].x - gClimb[i].x, dy = gClimb[i+1].y - gClimb[i].y;
		float length = sqrtf(dx * dx + dy * dy);
		if (s <= length || i == ROAD_POINTS - 2)
		{
			float t = SDL_min(s / length, 1.0f);
			p->x = gClimb[i].x + dx * t;
			p->y = gClimb[i].y + dy * t;
			return;
		}
		s -= length;
	}
}

static float FindRoadPos(float x, float z, float* outDistance, float* outLane)
{
	float best = 1e9f, pos = 0, run = 0;

	for (int i = 0; i < ROAD_POINTS - 1; i++)
	{
		float dx = gClimb[i+1].x - gClimb[i].x, dy = gClimb[i+1].y - gClimb[i].y;
		float length = sqrtf(dx * dx + dy * dy);
		float t = ClampFloat(((x - gClimb[i].x) * dx + (z - gClimb[i].y) * dy) / (length * length), 0, 1);
		float ox = x - gClimb[i].x - dx * t, oz = z - gClimb[i].y - dy * t;
		float d = sqrtf(ox * ox + oz * oz);
		if (d < best)
		{
			best = d;
			pos = run + t * length;
			*outLane = (ox * -dy + oz * dx) / length;
		}
		run += length;
	}
	*outDistance = best;
	return pos;
}


/******************* ROLLING ROCK *********************/

static void ShatterRock(ObjNode* rock)
{
	PlayEffect_Parms3D(EFFECT_SHATTER, &rock->Coord, NORMAL_CHANNEL_RATE * 4 / 5, 1.2f);
	MakeSparkExplosion(rock->Coord.x, rock->Coord.y, rock->Coord.z, 300, .8f, PARTICLE_SObjType_GreenSpark, 0);
	ExplodeGeometry(rock, 420, SHARD_MODE_BOUNCE | SHARD_MODE_FROMORIGIN, 1, .9f);
	rock->CType = 0;
	DeleteObject(rock);
}

static Boolean RockHitByWeapon(ObjNode* weapon, ObjNode* rock, OGLPoint3D* where, OGLVector3D* delta)
{
	(void) weapon;
	(void) where;
	(void) delta;
	ShatterRock(rock);
	return true;
}

static void MoveRock(ObjNode* rock)
{
	float fps = gFramesPerSecondFrac;
	OGLPoint2D a, b;

	GetObjectInfo(rock);

	rock->Speed = SDL_min(rock->Speed + 260.0f * fps, 980.0f);
	rock->RoadPos -= rock->Speed * fps;
	if (rock->RoadPos < rock->StopAt)
	{
		ShatterRock(rock);
		return;
	}

			/* ALONG THE ROAD, CUTTING THE CORNERS */

	GetRoadPoint(rock->RoadPos - 260.0f, &a);
	GetRoadPoint(rock->RoadPos + 260.0f, &b);
	float dx = b.x - a.x, dz = b.y - a.y;
	float length = SDL_max(sqrtf(dx * dx + dz * dz), 1.0f);
	dx /= length;
	dz /= length;
	gCoord.x = (a.x + b.x) * .5f - dz * rock->Lane;
	gCoord.z = (a.y + b.y) * .5f + dx * rock->Lane;

			/* HOP */

	rock->HopPhase += fps * 5.2f;
	if (rock->HopPhase > PI)
	{
		rock->HopPhase -= PI;
		PlayEffect_Parms3D(EFFECT_GIANTFOOTSTEP, &gCoord, NORMAL_CHANNEL_RATE * 3 / 2, .7f);
	}
	float r = rock->Radius;
	gCoord.y = GetTerrainY(gCoord.x, gCoord.z) + r * .9f + sinf(rock->HopPhase) * ROCK_HOP;

			/* ROLL DOWNHILL */

	rock->Rot.y = CalcYAngleFromPointToPoint(0, b.x, b.y, a.x, a.y);
	rock->Rot.x -= rock->Speed / r * fps;

	if (rock->Scale.x < r * .01f)
		rock->Scale.x = rock->Scale.y = rock->Scale.z = SDL_min(rock->Scale.x + fps * 3.0f, r * .01f);

	UpdateObject(rock);

			/* HIT OTTO? */

	ObjNode* otto = gPlayerInfo.objNode;
	if (!otto || gPlayerIsDead || gPlayerInfo.invincibilityTimer > 0.0f)
		return;

	if (CalcDistance(gCoord.x, gCoord.z, otto->Coord.x, otto->Coord.z) < r + 32.0f && fabsf(gCoord.y - otto->Coord.y) < r + 75.0f)
	{
		rock->Damage = ROCK_DAMAGE;
		if (PlayerGotHit(rock, 0))
		{
			otto->Delta.x = -dx * 800.0f;
			otto->Delta.z = -dz * 800.0f;
			ShatterRock(rock);
		}
	}
}

static void DropRock(float ottoPos, float ottoLane)
{
	float r = 125.0f + RandomFloat() * 60.0f;
	float room = PX(62) - r - 30.0f;
	float pos = SDL_min(ottoPos + 3300.0f, gRoadLength);
	OGLPoint2D p;

	if (pos - ottoPos < 900.0f)								// too close: that wouldn't be fair
		return;

	GetRoadPoint(pos, &p);
	ObjNode* rock = MakeThing(SMERALDA_ObjType_Boulder, p.x, GetTerrainY(p.x, p.y) + 300, p.y, .05f, 0, ENEMY_SLOT, STATUS_BIT_ROTXZY, MoveRock);
	rock->RoadPos	= pos;
	rock->Lane		= (MyRandomLong() & 1) ? ClampFloat(ottoLane, -room, room) : RandomFloat2() * room;
	rock->Speed		= 520;
	rock->Radius	= r;
	rock->HopPhase	= RandomFloat() * PI;
	rock->StopAt	= SDL_max(ottoPos - 1500.0f, 150.0f);

	rock->CType		= CTYPE_MISC | CTYPE_AUTOTARGETWEAPON;
	rock->CBits		= CBITS_TOUCHABLE;
	SetObjectCollisionBounds(rock, r, -r, -r, r, r, -r);
	for (int i = 0; i < NUM_WEAPON_TYPES; i++)
		rock->HitByWeaponHandler[i] = RockHitByWeapon;
	AttachShadowToObject(rock, SHADOW_TYPE_CIRCULAR, r * .09f, r * .09f, false);
}

static void UpdateRockfall(void)
{
	float distance, lane = 0;
	float pos = FindRoadPos(gPlayerInfo.coord.x, gPlayerInfo.coord.z, &distance, &lane);

	if (!gPlayerHasLanded || gPlayerIsDead || distance > PX(66) || pos < 350.0f || pos > gRoadLength - 900.0f)
		return;

	gRockTimer -= gFramesPerSecondFrac;
	if (gRockTimer <= 0.0f)
	{
		gRockTimer = 1.35f + RandomFloat() * .7f;
		DropRock(pos, lane);
	}
}


#pragma mark - Emerald wall

/******************* EMERALD WALL *********************/

static void MoveBarrier(ObjNode* wall)
{
	if (TrackTerrainItem(wall))
	{
		gBarrier = nil;
		DeleteObject(wall);
	}
}

static void ShatterBarrier(void)
{
	ObjNode* wall = gBarrier;
	gBarrier = nil;

	if (!wall)
		return;

	for (int i = 0; i < wall->NumCollisionBoxes; i++)
	{
		CollisionBoxType* box = &wall->CollisionBoxes[i];
		MakeSparkExplosion((box->left + box->right) * .5f, wall->Coord.y + 200, (box->front + box->back) * .5f, 450, 1, PARTICLE_SObjType_GreenSpark, 0);
	}
	PlayEffect_Parms3D(EFFECT_SHATTER, &wall->Coord, NORMAL_CHANNEL_RATE * 2 / 3, 2.5f);
	ExplodeGeometry(wall, 700, SHARD_MODE_BOUNCE | SHARD_MODE_FROMORIGIN, 1, .5f);
	wall->TerrainItemPtr = nil;
	DeleteObject(wall);
}

static Boolean AddBarrier(TerrainItemEntryType* itemPtr, float x, float z)
{
	if (IsDragonDefeated())
		return true;

	float scale = itemPtr->parm[1] * .1f;
	float rot = itemPtr->parm[2] * (PI2 / 256.0f);
	ObjNode* wall = MakeThing(SMERALDA_ObjType_Barrier, x, GetTerrainY(x, z), z, scale, rot, 65, gAutoFadeStatusBits, MoveBarrier);

	wall->TerrainItemPtr = itemPtr;
	wall->CType = CTYPE_MISC | CTYPE_IMPENETRABLE | CTYPE_BLOCKCAMERA;
	wall->CBits = CBITS_ALLSOLID;

			/* IT STANDS ACROSS A DIAGONAL PASS: A ROW OF BOXES */

	SetObjectCollisionBounds(wall, 100, -100, -100, 100, 100, -100);
	wall->NumCollisionBoxes = MAX_COLLISION_BOXES;
	for (int i = 0; i < MAX_COLLISION_BOXES; i++)
	{
		float along = (i - (MAX_COLLISION_BOXES - 1) * .5f) * 1500.0f * scale / MAX_COLLISION_BOXES;
		float cx = x + cosf(rot) * along, cz = z - sinf(rot) * along, w = 95.0f * scale;
		wall->CollisionBoxes[i] = (CollisionBoxType) {.left = cx - w, .right = cx + w, .front = cz + w, .back = cz - w, .top = wall->Coord.y + 4000, .bottom = wall->Coord.y - 500};
		wall->OldCollisionBoxes[i] = wall->CollisionBoxes[i];
	}

	gBarrier = wall;
	return true;
}

void DragonWasDefeated(void)
{
	ShatterBarrier();
	DisplayHelpMessage(HELP_MESSAGE_DRAGONDEFEATED, 6.0f, true);
}


#pragma mark -

/******************* ADD SMERALDA ITEM *********************/
//
// parm[0] = SMERALDA_ObjType_* (scenery) or SMERALDA_KIND_* (enemies)
// parm[1] = scale * 10
// parm[2] = angle, 256 = full turn
//

Boolean AddSmeraldaItem(TerrainItemEntryType* itemPtr, long x, long z)
{
	int kind = itemPtr->parm[0];

	if (kind >= SMERALDA_KIND_FARMER)
		return AddSmeraldaEnemy(itemPtr, x, z);
	if (kind == SMERALDA_ObjType_Barrier)
		return AddBarrier(itemPtr, x, z);
	if (kind < SMERALDA_ObjType_Tomato || kind >= SMERALDA_ObjType_Beam)
		DoFatalAlert("AddSmeraldaItem: bad kind");
	return AddPlantOrProp(itemPtr, x, z);
}


/******************* INIT & UPDATE *********************/

void InitSmeralda(void)
{
	InitZaffira();														// drifting particles
	InitSmeraldaEnemies();
	gBarrier = nil;
	gRockTimer = 1;
	gRoadLength = 0;
	for (int i = 0; i < ROAD_POINTS - 1; i++)
		gRoadLength += CalcDistance(gClimb[i].x, gClimb[i].y, gClimb[i+1].x, gClimb[i+1].y);
}

void UpdateSmeralda(void)
{
	MO_Geometry_OffserUVs(MODEL_GROUP_LEVELSPECIFIC, SMERALDA_ObjType_Beam, 0, gFramesPerSecondFrac * .6f, -gFramesPerSecondFrac * 3.0f);

	if (!gPlayerInfo.objNode || !gPlayerInfo.objNode->Skeleton)
		return;

	DriftParticles(PARTICLE_SObjType_GreenGlint, -100000);
	UpdateRockfall();
}
