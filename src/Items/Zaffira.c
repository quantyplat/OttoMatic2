// ZAFFIRA SCENERY
// Floating islands, giant trees and glowing plants of the blue planet, and its drifting spores.
// This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"

#define	BaseY			SpecialF[0]
#define	BobPhase		SpecialF[1]
#define	FullSize		SpecialF[2]
#define	Curled			Flag[0]

#define	KIND_ARCH		7
#define	KIND_SIGN		8

static int			gSporeGroup;
static uint32_t		gSporeMagic;
static float		gSporeTimer;

		/* LAST SCENE: OTTO READS THE CHART */

enum
{
	SCENE_WALK_TO_SIGN,
	SCENE_LOOK,
	SCENE_MAP,
	SCENE_WALK_TO_SHIP,
};

#define	SCENE_WALK_SPEED	330.0f

static ObjNode*		gMapSign;
static int			gScene;
static float		gSceneTimer;
static float		gMapAlpha;
static ObjNode*		gMapObjects[4];


/******************* FLOATING ISLANDS *********************/

static void MoveFloatingIsland(ObjNode *island)
{
	if (TrackTerrainItem(island))
	{
		DeleteObject(island);
		return;
	}

	island->BobPhase += gFramesPerSecondFrac * .35f;
	island->Coord.y = island->BaseY + sinf(island->BobPhase) * 70.0f;
	island->Rot.y += gFramesPerSecondFrac * .01f;
	UpdateObjectTransforms(island);
}


/******************* SPIRAL PLANT *********************/
//
// Curls up into the ground when somebody comes near, grows back later.
//

static void MoveSpiralPlant(ObjNode *plant)
{
	if (TrackTerrainItem(plant))
	{
		DeleteObject(plant);
		return;
	}

	float distance = CalcDistance(plant->Coord.x, plant->Coord.z, gPlayerInfo.coord.x, gPlayerInfo.coord.z);

	if (!plant->Curled && distance < 280.0f && gPlayerHasLanded)
	{
		plant->Curled = true;
		PlayEffect_Parms3D(EFFECT_THROWNSWOOSH, &plant->Coord, NORMAL_CHANNEL_RATE * 3 / 2, .6f);
	}
	else if (plant->Curled && distance > 700.0f)
	{
		plant->Curled = false;
	}

	float wanted = plant->FullSize * (plant->Curled ? .12f : 1.0f);
	if (fabsf(plant->Scale.y - wanted) > .001f)
	{
		float t = SDL_min(gFramesPerSecondFrac * (plant->Curled ? 9.0f : 1.5f), 1.0f);
		plant->Scale.y += (wanted - plant->Scale.y) * t;
		plant->Scale.x = plant->Scale.z = .25f * plant->FullSize + .75f * plant->Scale.y;
		plant->Rot.y += gFramesPerSecondFrac * (plant->Curled ? 12.0f : -2.0f);
		UpdateObjectTransforms(plant);
	}
}


/******************* ADD ZAFFIRA SCENERY *********************/
//
// parm[0] = kind (0..2 floating island, 3 great tree, 4 glow cap, 5 spiral, 6 crystal, 7 gate arch, 8 sign with the chart)
// parm[1] = scale * 10
// parm[2] = altitude / 100 (islands), 1 = quarter turn (arch)
//

Boolean AddZaffiraScenery(TerrainItemEntryType *itemPtr, long x, long z)
{
	int kind = itemPtr->parm[0];
	float scale = itemPtr->parm[1] * .1f;
	Boolean isIsland = kind <= 2;

	if (kind > ZAFFIRA_ObjType_MapSign - ZAFFIRA_ObjType_FloatingIsland0)
		DoFatalAlert("AddZaffiraScenery: bad kind");

	NewObjectDefinitionType def =
	{
		.group		= MODEL_GROUP_LEVELSPECIFIC,
		.type		= ZAFFIRA_ObjType_FloatingIsland0 + kind,
		.coord		= {x, GetTerrainY(x, z), z},
		.flags		= gAutoFadeStatusBits | (kind == 6 ? 0 : STATUS_BIT_KEEPBACKFACES),
		.slot		= 65,
		.moveCall	= isIsland ? MoveFloatingIsland : kind == 5 ? MoveSpiralPlant : MoveStaticObject,
		.rot		= (float)((x * 7 + z * 13) % 628) * .01f,		// same every time the item comes back
		.scale		= scale,
	};

	if (kind == KIND_ARCH)
		def.rot = itemPtr->parm[2] == 1 ? PI/2 : 0;
	else if (kind == KIND_SIGN)
		def.rot = PI;											// the chart faces the arena

	if (isIsland)
		def.coord.y += itemPtr->parm[2] * 100.0f;
	else
		def.coord.y -= 8.0f * scale;							// roots below the slope

	ObjNode* obj = MakeNewDisplayGroupObject(&def);
	obj->TerrainItemPtr = itemPtr;
	obj->BaseY = def.coord.y;
	obj->BobPhase = def.rot;
	obj->FullSize = scale;

	if (kind == KIND_SIGN)
	{
		gMapSign = obj;
		obj->CType = CTYPE_MISC;
		obj->CBits = CBITS_ALLSOLID;
		CreateCollisionBoxFromBoundingBox(obj, 1, 1);
	}
	else if (kind == 3 || kind == 4 || kind == 6)
	{
		float half = 26.0f;
		obj->CType = CTYPE_MISC | CTYPE_BLOCKCAMERA;
		obj->CBits = CBITS_ALLSOLID;
		SetObjectCollisionBounds(obj, 1000, -50, -half * scale, half * scale, half * scale, -half * scale);
	}

	return true;
}


/******************* DRIFTING SPORES *********************/

void InitZaffira(void)
{
	gSporeGroup = -1;
	gSporeMagic = 0;
	gSporeTimer = 0;
	gMapSign = nil;
	gSceneTimer = 0;
	SDL_memset(gMapObjects, 0, sizeof(gMapObjects));
}

void UpdateZaffira(void)
{
	DriftParticles(PARTICLE_SObjType_WhiteGlow, -1e6f);
}

void DriftParticles(short texture, float lowestY)
{
	gSporeTimer -= gFramesPerSecondFrac;
	if (gSporeTimer > 0.0f)
		return;
	gSporeTimer = .09f;

	if (gSporeGroup == -1 || !VerifyParticleGroupMagicNum(gSporeGroup, gSporeMagic))
	{
		gSporeMagic = MyRandomLong();
		NewParticleGroupDefType groupDef =
		{
			.magicNum			= gSporeMagic,
			.type				= PARTICLE_TYPE_FALLINGSPARKS,
			.flags				= PARTICLE_FLAGS_DONTCHECKGROUND,
			.gravity			= -6,
			.baseScale			= 14,
			.decayRate			= 0,
			.fadeRate			= .16f,
			.particleTextureNum	= texture,
			.srcBlend			= GL_SRC_ALPHA,
			.dstBlend			= GL_ONE,
		};
		gSporeGroup = NewParticleGroup(&groupDef);
		if (gSporeGroup == -1)
			return;
	}

	float angle = RandomFloat() * PI2;
	float distance = 250.0f + RandomFloat() * 1500.0f;
	OGLPoint3D p = {gPlayerInfo.coord.x + sinf(angle) * distance, 0, gPlayerInfo.coord.z + cosf(angle) * distance};
	p.y = SDL_max(GetTerrainY(p.x, p.z), lowestY) + 40.0f + RandomFloat() * 600.0f;
	OGLVector3D d = {RandomFloat2() * 40.0f, RandomFloat2() * 20.0f, RandomFloat2() * 40.0f};

	NewParticleDefType particleDef =
	{
		.groupNum	= gSporeGroup,
		.where		= &p,
		.delta		= &d,
		.scale		= .6f + RandomFloat(),
		.alpha		= .9f,
	};
	if (AddParticleToGroup(&particleDef))
		gSporeGroup = -1;
}


/******************* CHART ON THE WHOLE SCREEN *********************/

static void DrawMap(ObjNode* theNode)
{
	(void) theNode;

	const float w = 600.0f, h = w * 640.0f / 1024.0f;
	const float sw = g2DLogicalWidth * .5f, sh = g2DLogicalHeight * .5f;

	OGL_PushState();
	SetInfobarSpriteState(true);

	glDisable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	SetColor4f(0, 0, .05f, .72f * gMapAlpha);
	glBegin(GL_QUADS);
	glVertex3f(-sw, -sh, 0);	glVertex3f(sw, -sh, 0);		glVertex3f(sw, sh, 0);		glVertex3f(-sw, sh, 0);
	glEnd();
	SetColor4f(1, 1, 1, 1);

	gGlobalTransparency = gMapAlpha;
	DrawInfobarSprite2(-w * .5f, -h * .5f - 8, w, SPRITE_GROUP_STORY, STORY_SObjType_Map);
	gGlobalTransparency = 1;
	OGL_PopState();
}

static void MoveMapText(ObjNode* theNode)
{
	theNode->ColorFilter.a = gMapAlpha;
}

static ObjNode* MakeMapText(LocStrID text, float x, float y, float scale)
{
	NewObjectDefinitionType def =
	{
		.coord		= {x, y, 0},
		.scale		= scale,
		.slot		= SPRITE_SLOT + 11,
		.moveCall	= MoveMapText,
	};
	ObjNode* obj = TextMesh_New(Localize(text), kTextMeshAlignCenter, &def);
	obj->ColorFilter.a = 0;
	return obj;
}

static void ShowMap(void)
{
	NewObjectDefinitionType def =
	{
		.genre	= CUSTOM_GENRE,
		.slot	= SPRITE_SLOT + 10,
		.scale	= 1,
	};
	gMapAlpha = 0;
	gMapObjects[0] = MakeNewObject(&def);
	gMapObjects[0]->CustomDrawFunction = DrawMap;
	gMapObjects[1] = MakeMapText(STR_MAP_TITLE, 0, -152, 1.6f);
	gMapObjects[2] = MakeMapText(STR_MAP_ZAFFIRA, -189, 112, .8f);		// under the first planet
	gMapObjects[3] = MakeMapText(STR_STORY_CONTINUE, 0, 212, .6f);
	PlayEffect_Parms(EFFECT_CHECKPOINTHIT, FULL_CHANNEL_VOLUME / 2, FULL_CHANNEL_VOLUME / 2, NORMAL_CHANNEL_RATE);
}

static void HideMap(void)
{
	for (int i = 0; i < (int) SDL_arraysize(gMapObjects); i++)
	{
		if (gMapObjects[i])
			DeleteObject(gMapObjects[i]);
		gMapObjects[i] = nil;
	}
}


/******************* OTTO WALKS TO A POINT *********************/
//
// Returns true once he is there.
//

static Boolean WalkOtto(ObjNode* otto, float x, float z, Boolean hurry)
{
	GetObjectInfo(otto);

	float distance = CalcDistance(gCoord.x, gCoord.z, x, z);
	float step = SCENE_WALK_SPEED * gFramesPerSecondFrac;
	Boolean there = hurry || distance <= step;

	if (otto->Skeleton->AnimNum != PLAYER_ANIM_WALK)
		MorphToSkeletonAnim(otto->Skeleton, PLAYER_ANIM_WALK, 7);
	otto->Skeleton->AnimSpeed = 2.4f;

	if (there)
	{
		gCoord.x = x;
		gCoord.z = z;
	}
	else
	{
		TurnObjectTowardTarget(otto, &gCoord, x, z, 6, false);
		gCoord.x += (x - gCoord.x) / distance * step;
		gCoord.z += (z - gCoord.z) / distance * step;
	}
	gDelta = (OGLVector3D) {0, 0, 0};
	gCoord.y = GetTerrainY2(gCoord.x, gCoord.z) - otto->BottomOff;

	UpdatePlayer_Robot(otto);
	return there;
}

static void SetSceneCamera(float x, float y, float z, float toX, float toY, float toZ)
{
	OGLPoint3D base = gMapSign->Coord;								// the chart faces -z
	gSceneCameraFrom	= (OGLPoint3D) {base.x + x, base.y + y, base.z + z};
	gSceneCameraTo		= (OGLPoint3D) {base.x + toX, base.y + toY, base.z + toZ};
}


/******************* LAST SCENE *********************/
//
// Starts when Otto steps on the ramp of his ship: he walks to the sign, reads the chart and goes back.
//

Boolean StartZaffiraEnding(void)
{
	if (!gMapSign || gMapSign->CType == INVALID_NODE_FLAG)
		return false;

	gScene = SCENE_WALK_TO_SIGN;
	gSceneTimer = 0;
	gHideInfobar = true;
	gSceneCamera = true;
	SetSceneCamera(-560, 420, -1150, -260, 200, 0);
	MyFlushEvents();
	return true;
}

Boolean MoveZaffiraEnding(ObjNode* rocket)
{
	ObjNode* otto = gPlayerInfo.objNode;
	float signX = gMapSign->Coord.x, signZ = gMapSign->Coord.z - 250.0f;		// where he stands to read
	float shipX = rocket->Coord.x + sinf(rocket->Rot.y) * 330.0f;				// foot of the ramp
	float shipZ = rocket->Coord.z + cosf(rocket->Rot.y) * 330.0f;

	gPlayerInfo.holdingGun = false;
	gPlayerInfo.invincibilityTimer = 1;
	gSceneTimer += gFramesPerSecondFrac;

	Boolean pressed = gSceneTimer > .5f && (GetNewNeedState(kNeed_UIConfirm) || FlushMouseButtonPress(SDL_BUTTON_LEFT));

	switch (gScene)
	{
		case SCENE_WALK_TO_SIGN:
			if (WalkOtto(otto, signX, signZ, pressed))
			{
				MorphToSkeletonAnim(otto->Skeleton, PLAYER_ANIM_STAND, 6);
				SetSceneCamera(190, 330, -640, 0, 215, 0);
				gScene = SCENE_LOOK;
				gSceneTimer = 0;
			}
			break;

		case SCENE_LOOK:
			GetObjectInfo(otto);
			gDelta = (OGLVector3D) {0, 0, 0};
			TurnObjectTowardTarget(otto, &gCoord, gMapSign->Coord.x, gMapSign->Coord.z, 6, false);
			UpdatePlayer_Robot(otto);
			if (gSceneTimer > 2.0f || pressed)
			{
				ShowMap();
				gScene = SCENE_MAP;
				gSceneTimer = 0;
			}
			break;

		case SCENE_MAP:
			GetObjectInfo(otto);
			gDelta = (OGLVector3D) {0, 0, 0};
			UpdatePlayer_Robot(otto);
			if (gSceneTimer < 1000.0f)
			{
				gMapAlpha = SDL_min(gMapAlpha + gFramesPerSecondFrac * 1.8f, 1.0f);
				if (pressed || gSceneTimer > 14.0f)
					gSceneTimer = 1000.0f;									// now it fades out
			}
			else
			{
				gMapAlpha -= gFramesPerSecondFrac * 2.5f;
				if (gMapAlpha <= 0.0f)
				{
					HideMap();
					SetSceneCamera(-480, 330, -1050, -480, 330, 0);
					gScene = SCENE_WALK_TO_SHIP;
					gSceneTimer = 0;
				}
			}
			break;

		case SCENE_WALK_TO_SHIP:
			if (WalkOtto(otto, shipX, shipZ, pressed))
			{
				otto->Rot.y = rocket->Rot.y;
				otto->Skeleton->AnimSpeed = 2.0f;
				return true;
			}
			break;
	}

	return false;
}
