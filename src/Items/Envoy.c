// THE PRESIDENT (END OF LEVEL 8)
// The Son is beaten: a civil ship lands beside the hall and the president of the people Otto calls "the Brains" thanks him,
// tells him about the monster and gives his rocket the core that opens hyperspace. Then he leaves for the Earth.
// Models: tools/make_president.py. Called by Throne.c. This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"

#define	PX(p)				((p) * MAP2UNIT_VALUE)

		/* tools/make_throne.py KEEPS THESE PLACES FREE */

#define	SHIP_X				PX(768)
#define	SHIP_Z				PX(1440)
#define	SHIP_SCALE			1.3f
#define	SHIP_FLOOR			(200.0f * SHIP_SCALE)			// its feet are this far below its origin
#define	ROCKET_X			PX(668)
#define	ROCKET_Z			PX(1368)
#define	OTTO_X				PX(768)
#define	OTTO_Z				PX(1330)
#define	HER_X				PX(768)
#define	HER_Z				PX(1362)
#define	HER_SCALE			1.55f

#define	LANDING_TIME		4.5f
#define	WALK_TIME			2.6f
#define	ROCKET_TIME			3.0f
#define	CORE_TIME			3.4f

enum { STEP_LANDING, STEP_WALK, STEP_TALK, STEP_ROCKET, STEP_CORE, STEP_DOOR, STEP_LEAVE };
enum { SHOT_HER, SHOT_OTTO, SHOT_BOTH, SHOT_ROCKET };

static int			gStep, gPage;
static float		gClock, gSparkTimer;
static ObjNode		*gCivilShip, *gHer, *gRocket, *gCore, *gRocketBeam;
static float		gCoreScale;

static const struct { LocStrID text; Byte shot; } kTalk[] =
{
	{STR_ENVOY_1,	SHOT_HER},
	{STR_ENVOY_2,	SHOT_OTTO},
	{STR_ENVOY_3,	SHOT_HER},
	{STR_ENVOY_4,	SHOT_BOTH},
	{STR_ENVOY_5,	SHOT_HER},
	{STR_ENVOY_6,	SHOT_OTTO},
	{STR_ENVOY_7,	SHOT_HER},
	{STR_ENVOY_8,	SHOT_OTTO},
	{STR_ENVOY_9,	SHOT_HER},									// then the rocket arrives
	{STR_ENVOY_10,	SHOT_HER},
	{STR_ENVOY_11,	SHOT_BOTH},
	{STR_ENVOY_12,	SHOT_HER},
	{STR_ENVOY_13,	SHOT_OTTO},
};
#define	ROCKET_PAGE			9


static void NextEnvoyStep(int step)
{
	gStep = step;
	gClock = 0;
}

static void TakeShot(int shot, const ObjNode* otto)
{
	float y = GetTerrainY(OTTO_X, OTTO_Z);

	switch (shot)
	{
		case SHOT_HER:
			SceneCamera((OGLPoint3D) {HER_X + 115, y + 235, HER_Z - 330}, (OGLPoint3D) {HER_X - 15, y + 165, HER_Z});
			break;

		case SHOT_OTTO:
			SceneCamera((OGLPoint3D) {OTTO_X + 300, otto->Coord.y + 130, OTTO_Z + 330}, (OGLPoint3D) {OTTO_X, otto->Coord.y + 60, OTTO_Z});
			break;

		case SHOT_BOTH:
			SceneCamera((OGLPoint3D) {OTTO_X + 720, y + 230, (OTTO_Z + HER_Z) / 2 - 130}, (OGLPoint3D) {OTTO_X, y + 120, (OTTO_Z + HER_Z) / 2});
			break;

		case SHOT_ROCKET:
			SceneCamera((OGLPoint3D) {ROCKET_X + 1050, y + 260, ROCKET_Z - 700}, (OGLPoint3D) {ROCKET_X, y + 520, ROCKET_Z});
			break;
	}
}

static void PlaceHer(float z, int anim, float speed)
{
	gHer->Coord.x = HER_X;
	gHer->Coord.z = z;
	gHer->Coord.y = GetTerrainY(HER_X, z) - gHer->BottomOff;
	float foot = SHIP_Z - PX(43);								// on the ramp
	if (z > foot)
		gHer->Coord.y += (z - foot) * .5f;
	if (gHer->Skeleton->AnimNum != anim)
		MorphToSkeletonAnim(gHer->Skeleton, anim, 5);
	gHer->Skeleton->AnimSpeed = speed;
	UpdateObjectTransforms(gHer);
	UpdateShadow(gHer);
}

static void MoveCore(ObjNode* core)
{
	core->Rot.y += gFramesPerSecondFrac * 2.4f;
	core->Rot.x = .25f * sinf(core->Timer += gFramesPerSecondFrac * 2.0f);
	if (gRocket && core->Flag[0])								// fixed around the rocket
		core->Coord = (OGLPoint3D) {gRocket->Coord.x, gRocket->Coord.y + core->SpecialF[0], gRocket->Coord.z};
	UpdateObjectTransforms(core);
}


/******************* START & UPDATE *********************/

void StartEnvoyScene(ObjNode* otto)								// the screen is dark
{
	static TerrainItemEntryType rocketItem;
	float y;

	gRocket = gCore = gRocketBeam = nil;
	gPage = -1;
	NextEnvoyStep(STEP_LANDING);
	if (!gSceneCamera)
		BeginScene(otto);
	PlaceOttoInScene(otto, OTTO_X, OTTO_Z, PI);
	gPlayerInfo.holdingGun = false;
	DoPlayerTerrainUpdate(OTTO_X, OTTO_Z);

			/* NOTHING UNDER THE SHIPS */

	for (ObjNode* n = gFirstNodePtr; n; n = n->NextNode)
		if (n->TerrainItemPtr && n->Genre != SKELETON_GENRE
			&& (CalcDistance(n->Coord.x, n->Coord.z, SHIP_X, SHIP_Z) < 760.0f || CalcDistance(n->Coord.x, n->Coord.z, ROCKET_X, ROCKET_Z) < 420.0f))
			n->StatusBits |= STATUS_BIT_HIDDEN;

	NewObjectDefinitionType def =
	{
		.group		= MODEL_GROUP_CLASSICS,
		.type		= CLASSIC_ObjType_CivilShip,
		.coord		= {SHIP_X, 9000, SHIP_Z},
		.flags		= STATUS_BIT_DONTCULL | STATUS_BIT_NOFOG,
		.slot		= 62,
		.rot		= PI,										// the ramp towards Otto
		.scale		= SHIP_SCALE,
	};
	gCivilShip = MakeNewDisplayGroupObject(&def);

	NewObjectDefinitionType her =
	{
		.type		= SKELETON_TYPE_PRESIDENTALIEN,
		.animNum	= 1,
		.coord		= {HER_X, 0, SHIP_Z},
		.flags		= STATUS_BIT_DONTCULL | STATUS_BIT_HIDDEN,
		.slot		= 210,
		.rot		= 0,										// she looks north
		.scale		= HER_SCALE,
	};
	gHer = MakeNewSkeletonObject(&her);
	gHer->BottomOff = -67.0f * HER_SCALE;						// soles of tools/make_president.py
	AttachShadowToObject(gHer, GLOBAL_SObjType_Shadow_Circular, 6, 6, false);

			/* HIS ROCKET, FOR LATER */

	SDL_memset(&rocketItem, 0, sizeof(rocketItem));
	rocketItem.x = ROCKET_X;
	rocketItem.y = ROCKET_Z;
	AddExitRocket(&rocketItem, ROCKET_X, ROCKET_Z);
	gRocket = gExitRocket;
	gRocket->Mode = ROCKET_MODE_HELD;
	gRocket->Rot.y = CalcYAngleFromPointToPoint(0, OTTO_X, OTTO_Z, ROCKET_X, ROCKET_Z);		// the ramp towards Otto
	gRocket->ChainNode->Rot.y = gRocket->Rot.y;
	gRocket->InitCoord = gRocket->Coord;
	gRocket->Coord.y += 9000.0f;
	UpdateObjectTransforms(gRocket);
	PlaceRocketDoor(gRocket);

	y = GetTerrainY(OTTO_X, OTTO_Z);
	SceneCamera((OGLPoint3D) {OTTO_X - 330, y + 170, OTTO_Z - 620}, (OGLPoint3D) {OTTO_X + 90, y + 420, OTTO_Z + 300});
}

static void DescribeSparks(const OGLPoint3D* p, float scale)
{
	gSparkTimer -= gFramesPerSecondFrac;
	if (gSparkTimer <= 0.0f)
	{
		gSparkTimer = .22f;
		MakeSparkExplosion(p->x, p->y, p->z, 260.0f * scale, .8f, PARTICLE_SObjType_BlueSpark, 14);
	}
}

void MoveEnvoyScene(ObjNode* otto)								// ends the level by itself
{
	float fps = gFramesPerSecondFrac;
	float ground = GetTerrainY(SHIP_X, SHIP_Z);

	gClock += fps;

	switch (gStep)
	{
		case STEP_LANDING:
		{
			float t = SDL_min(gClock / LANDING_TIME, 1.0f), up = (1.0f - t) * (1.0f - t);
			gCivilShip->Coord.y = ground + SHIP_FLOOR + 5200.0f * up;
			gCivilShip->Coord.x = SHIP_X + 1500.0f * up * (1.0f - t);
			gCivilShip->Rot.y = PI + 5.0f * up;
			UpdateObjectTransforms(gCivilShip);
			if (gCivilShip->EffectChannel == -1)
				gCivilShip->EffectChannel = PlayEffect_Parms3D(EFFECT_SAUCER, &gCivilShip->Coord, NORMAL_CHANNEL_RATE * 5 / 4, .5f);
			else
				Update3DSoundChannel(EFFECT_SAUCER, &gCivilShip->EffectChannel, &gCivilShip->Coord);
			HoldOttoInScene(otto, SHIP_X, SHIP_Z);
			gSceneCameraTo.y = ground + 220.0f + 1500.0f * up;
			if (t >= 1.0f)
			{
				StopAChannelIfEffectNum(&gCivilShip->EffectChannel, EFFECT_SAUCER);
				PlayEffect_Parms3D(EFFECT_ROCKETLANDED, &gCivilShip->Coord, NORMAL_CHANNEL_RATE * 5 / 4, 1);
				gHer->StatusBits &= ~STATUS_BIT_HIDDEN;
				NextEnvoyStep(STEP_WALK);
			}
			break;
		}

		case STEP_WALK:											// she comes down the ramp
		{
			float t = SDL_min(gClock / WALK_TIME, 1.0f), from = SHIP_Z - PX(20);
			PlaceHer(from + (HER_Z - from) * t, 1, 1.0f);
			HoldOttoInScene(otto, SHIP_X, SHIP_Z);
			if (t >= 1.0f)
			{
				PlaceHer(HER_Z, 0, 1);
				NextEnvoyStep(STEP_TALK);
			}
			break;
		}

		case STEP_TALK:
			PlaceHer(HER_Z, 0, 1);
			HoldOttoInScene(otto, HER_X, HER_Z);
			if (gPage >= 0 && !IsScenePageOver(gClock, 14))
				break;
			gClock = 0;
			gPage++;
			if (gPage == ROCKET_PAGE && gRocket->Coord.y > gRocket->InitCoord.y + 1.0f)
			{
				gPage--;
				HideSceneText();
				TakeShot(SHOT_ROCKET, otto);
				gRocketBeam = MakeLevelPiece(THRONE_ObjType_ShipBeam, ROCKET_X, gRocket->InitCoord.y, ROCKET_Z, 0, 3.4f, SLOT_OF_DUMB + 30,
						STATUS_BIT_DONTCULL | STATUS_BIT_GLOW | STATUS_BIT_NOLIGHTING | STATUS_BIT_NOZWRITES | STATUS_BIT_KEEPBACKFACES | STATUS_BIT_NOFOG, nil);
				gRocketBeam->Scale.y = 60;
				gRocketBeam->ColorFilter = (OGLColorRGBA) {.6f, .9f, 1, .5f};
				UpdateObjectTransforms(gRocketBeam);
				PlayEffect_Parms(EFFECT_TELEPORTHUMAN, FULL_CHANNEL_VOLUME, FULL_CHANNEL_VOLUME, NORMAL_CHANNEL_RATE / 2);
				NextEnvoyStep(STEP_ROCKET);
			}
			else if (gPage < (int) SDL_arraysize(kTalk))
			{
				TakeShot(kTalk[gPage].shot, otto);
				ShowSceneText(kTalk[gPage].text);
			}
			else												// into the rocket
			{
				HideSceneText();
				float s = sinf(gRocket->Rot.y), c = cosf(gRocket->Rot.y);
				PlaceOttoInScene(otto, ROCKET_X + s * 620.0f, ROCKET_Z + c * 620.0f, gRocket->Rot.y);
				gPlayerInfo.fuel = 1;
				gRocket->Mode = ROCKET_MODE_OPENDOOR;
				PlayEffect3D(EFFECT_HATCH, &gRocket->Coord);
				float y = gRocket->InitCoord.y;
				SceneCamera((OGLPoint3D) {ROCKET_X + s * 1050.0f + c * 560.0f, y + 260, ROCKET_Z + c * 1050.0f - s * 560.0f}, (OGLPoint3D) {ROCKET_X, y + 330, ROCKET_Z});
				NextEnvoyStep(STEP_DOOR);
			}
			break;

		case STEP_ROCKET:
		{
			float t = SDL_min(gClock / ROCKET_TIME, 1.0f);
			gRocket->Coord.y = gRocket->InitCoord.y + 2600.0f * (1.0f - t) * (1.0f - t);
			UpdateObjectTransforms(gRocket);
			PlaceRocketDoor(gRocket);
			UpdateShadow(gRocket);
			MO_Geometry_OffserUVs(MODEL_GROUP_LEVELSPECIFIC, THRONE_ObjType_ShipBeam, 0, fps * .1f, fps * -.9f);
			gRocketBeam->ColorFilter.a = .5f * SDL_min((1.0f - t) * 5.0f, 1.0f);
			HoldOttoInScene(otto, ROCKET_X, ROCKET_Z);
			PlaceHer(HER_Z, 0, 1);
			if (t >= 1.0f)
			{
				DeleteObject(gRocketBeam);
				gRocketBeam = nil;
				PlayEffect3D(EFFECT_ROCKETLANDED, &gRocket->Coord);
				gCoreScale = (gRocket->BBox.max.x - gRocket->BBox.min.x) * .5f * gRocket->Scale.x * 1.25f / 100.0f;
				NewObjectDefinitionType def =
				{
					.group		= MODEL_GROUP_CLASSICS,
					.type		= CLASSIC_ObjType_HyperCore,
					.coord		= gRocket->Coord,
					.flags		= STATUS_BIT_DONTCULL | STATUS_BIT_NOFOG,
					.slot		= 110,
					.moveCall	= MoveCore,
					.scale		= .1f,
				};
				gCore = MakeNewDisplayGroupObject(&def);
				PlayEffect_Parms(EFFECT_TELEPORTHUMAN, FULL_CHANNEL_VOLUME, FULL_CHANNEL_VOLUME, NORMAL_CHANNEL_RATE);
				NextEnvoyStep(STEP_CORE);
			}
			break;
		}

		case STEP_CORE:											// from her ship to the rocket
		{
			float t = SDL_min(gClock / CORE_TIME, 1.0f), k = t * t * (3.0f - 2.0f * t);
			float nose = gRocket->BBox.max.y * gRocket->Scale.y, belt = nose * .52f;
			float down = ClampFloat((t - .55f) / .45f, 0, 1), over = SDL_min(k * 1.7f, 1.0f);

			gCore->Coord.x = SHIP_X + (ROCKET_X - SHIP_X) * over;
			gCore->Coord.z = SHIP_Z + (ROCKET_Z - SHIP_Z) * over;
			gCore->Coord.y = gRocket->Coord.y + nose + 260.0f - (nose + 260.0f - belt) * down * down;
			gCore->Scale.x = gCore->Scale.y = gCore->Scale.z = gCoreScale * (.35f + .65f * over);
			DescribeSparks(&gCore->Coord, 1);
			HoldOttoInScene(otto, ROCKET_X, ROCKET_Z);
			PlaceHer(HER_Z, 0, 1);
			if (t >= 1.0f)
			{
				gCore->Flag[0] = true;
				gCore->SpecialF[0] = belt;
				MakeSparkExplosion(gCore->Coord.x, gCore->Coord.y, gCore->Coord.z, 700, 1.4f, PARTICLE_SObjType_BlueSpark, 0);
				PlayEffect_Parms3D(EFFECT_ATOMCHIME, &gCore->Coord, NORMAL_CHANNEL_RATE, 2);
				NextEnvoyStep(STEP_TALK);
				gPage++;
				gClock = 0;
				TakeShot(kTalk[gPage].shot, otto);
				ShowSceneText(kTalk[gPage].text);
			}
			break;
		}

		case STEP_DOOR:
			HoldOttoInScene(otto, ROCKET_X, ROCKET_Z);
			if (gRocket->Mode == ROCKET_MODE_WAITING2)
			{
				otto->CType = 0;
				MorphToSkeletonAnim(otto->Skeleton, PLAYER_ANIM_WALK, 9);
				otto->Skeleton->AnimSpeed = 2;
				otto->Rot.y = gRocket->Rot.y;
				gRocket->Mode = ROCKET_MODE_PREENTER;
				gPlayerHasLanded = false;
				NextEnvoyStep(STEP_LEAVE);
			}
			break;

		case STEP_LEAVE:										// from here on the rocket does everything (Player.c)
			if (gRocket->Mode == ROCKET_MODE_LEAVE)
			{
				gSceneCameraTo.y = gRocket->Coord.y + 330.0f;
				if (gCore)
					DescribeSparks(&gCore->Coord, 1.5f);
			}
			break;
	}
}
