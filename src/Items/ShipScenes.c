// SHIPSCENES.C
// Scenes of levels 7 and 8: text at the bottom of the screen, and the ship taken from the Son, which leaves Otto on the ground
// and comes back for him with its beam. This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"

#define	SHIP_SCALE			8.0f							// see ship() in tools/son_models.py: radius 100, hatch at -25
#define	SHIP_HEIGHT			1700.0f
#define	SHIP_FAR			9000.0f
#define	DROP_TIME			3.2f

static ObjNode*		gSceneText[3];
static ObjNode*		gShip;
static ObjNode*		gBeam;
static float		gShipHeight, gShipX, gShipZ;
static float		gBeamGoal;
static float		gShipClock;
static int			gPickupStep;
static int			gShipType, gBeamType;


void InitShipScenes(void)
{
	SDL_memset(gSceneText, 0, sizeof(gSceneText));
	gShip = gBeam = nil;
	gShipClock = 0;
	gPickupStep = 0;
}


#pragma mark - Pieces

ObjNode* MakeLevelPiece(int type, float x, float y, float z, float rot, float scale, int slot, uint32_t flags, void (*moveCall)(ObjNode*))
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

void MakePieceSolid(ObjNode* obj, float halfX, float halfZ, float height)
{
	obj->CType = CTYPE_MISC;
	obj->CBits = CBITS_ALLSOLID;
	SetObjectCollisionBounds(obj, height, -60, -halfX, halfX, halfZ, -halfZ);
}

Boolean OttoIsPlaying(void)
{
	return gPlayerInfo.objNode && gPlayerInfo.objNode->Skeleton && gPlayerHasLanded && !gPlayerIsDead && !gSceneCamera && !gLevelCompleted;
}


#pragma mark - Scenes

void SceneCamera(OGLPoint3D from, OGLPoint3D to)				// it doesn't glide
{
	gSceneCameraFrom = from;
	gSceneCameraTo = to;
	OGL_UpdateCameraFromTo(&from, &to);
}

void BeginScene(ObjNode* otto)
{
	gHideInfobar = true;
	gSceneCamera = true;
	otto->StatusBits |= STATUS_BIT_NOMOVE;
	MyFlushEvents();
}

void FinishScene(ObjNode* otto)
{
	HideSceneText();
	gHideInfobar = false;
	gSceneCamera = false;
	otto->StatusBits &= ~STATUS_BIT_NOMOVE;
	gPlayerInfo.invincibilityTimer = 1.5f;
	MyFlushEvents();
	InitCamera();

	float r = otto->Rot.y;										// the camera goes back behind him
	OGLPoint3D to = {otto->Coord.x, otto->Coord.y + 100.0f, otto->Coord.z};
	OGLPoint3D from = {to.x + sinf(r) * 480.0f, to.y + 190.0f, to.z + cosf(r) * 480.0f};
	OGL_UpdateCameraFromTo(&from, &to);
}

void HoldOttoInScene(ObjNode* otto, float lookX, float lookZ)
{
	GetObjectInfo(otto);
	gDelta = (OGLVector3D) {0, 0, 0};
	gCoord.y = GetTerrainY(gCoord.x, gCoord.z) - otto->BottomOff;
	TurnObjectTowardTarget(otto, &gCoord, lookX, lookZ, 6, false);
	gPlayerInfo.invincibilityTimer = 1.5f;
	UpdatePlayer_Robot(otto);
}

void PlaceOttoInScene(ObjNode* otto, float x, float z, float rot)
{
	otto->Coord = gPlayerInfo.coord = (OGLPoint3D) {x, GetTerrainY(x, z) - otto->BottomOff, z};
	otto->OldCoord = otto->Coord;
	otto->Delta = (OGLVector3D) {0, 0, 0};
	otto->Rot.y = rot;
	SetPlayerStandAnim(otto, 100);
	UpdateObjectTransforms(otto);
	UpdateRobotHands(otto);
}

static void DrawTextPanel(ObjNode* theNode)
{
	(void) theNode;
	OGL_PushState();
	SetInfobarSpriteState(true);
	glDisable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	for (int i = 0; i < 2; i++)
	{
		float g = i ? 0.0f : 3.0f;
		if (i)
			SetColor4f(.05f, .02f, .11f, .86f);
		else
			SetColor4f(.66f, .36f, 1, .85f);
		glBegin(GL_QUADS);
		glVertex3f(-300 - g, 134 - g, 0);	glVertex3f(300 + g, 134 - g, 0);	glVertex3f(300 + g, 226 + g, 0);	glVertex3f(-300 - g, 226 + g, 0);
		glEnd();
	}
	SetColor4f(1, 1, 1, 1);
	OGL_PopState();
}

void HideSceneText(void)
{
	for (int i = 0; i < (int) SDL_arraysize(gSceneText); i++)
	{
		if (gSceneText[i])
			DeleteObject(gSceneText[i]);
		gSceneText[i] = nil;
	}
}

void ShowSceneText(LocStrID id)
{
	static char text[600];

	HideSceneText();
	NewObjectDefinitionType panel = { .genre = CUSTOM_GENRE, .slot = SPRITE_SLOT + 10, .scale = 1 };
	gSceneText[0] = MakeNewObject(&panel);
	gSceneText[0]->CustomDrawFunction = DrawTextPanel;

	NewObjectDefinitionType def = { .coord = {-284, 152, 0}, .scale = .72f, .slot = SPRITE_SLOT + 11 };
	text[0] = '\0';
	WrapText(Localize(id), 568.0f / (.5f * def.scale), text, sizeof(text));
	gSceneText[1] = TextMesh_New(text, kTextMeshAlignLeft, &def);

	def.coord = (OGLPoint3D) {0, 217, 0};
	def.scale = .46f;
	gSceneText[2] = TextMesh_New(Localize(STR_STORY_CONTINUE), kTextMeshAlignCenter, &def);
	gSceneText[2]->ColorFilter.a = .7f;

	PlayEffect_Parms(EFFECT_WEAPONCLICK, FULL_CHANNEL_VOLUME / 2, FULL_CHANNEL_VOLUME / 2, NORMAL_CHANNEL_RATE * 3 / 2);
}

Boolean IsScenePageOver(float clock, float longest)				// a press, or enough time to read it
{
	Boolean press = GetNewNeedState(kNeed_UIConfirm) || FlushMouseButtonPress(SDL_BUTTON_LEFT);
	return (press && clock > .5f) || clock > longest;
}


#pragma mark - The ship

static void MoveShip(ObjNode* ship)
{
	ship->Timer += gFramesPerSecondFrac;
	ship->Rot.y += gFramesPerSecondFrac * .15f;
	ship->Coord.y = ship->InitCoord.y + gShipHeight + 25.0f * sinf(ship->Timer * 1.3f);
	UpdateObjectTransforms(ship);

	if (ship->EffectChannel != -1)
		Update3DSoundChannel(EFFECT_SAUCER, &ship->EffectChannel, &ship->Coord);
	else
		ship->EffectChannel = PlayEffect_Parms3D(EFFECT_SAUCER, &ship->Coord, NORMAL_CHANNEL_RATE * 2 / 3, .5f);
}

static void MoveBeam(ObjNode* beam)
{
	beam->ColorFilter.a += (gBeamGoal * (.6f + .1f * sinf(gShip->Timer * 5.0f)) - beam->ColorFilter.a) * SDL_min(gFramesPerSecondFrac * 5.0f, 1.0f);
	beam->Scale.y = (gShip->Coord.y - beam->Coord.y - 25.0f * SHIP_SCALE) * .01f;
	UpdateObjectTransforms(beam);
	MO_Geometry_OffserUVs(MODEL_GROUP_LEVELSPECIFIC, gBeamType, 0, gFramesPerSecondFrac * .1f, gFramesPerSecondFrac * -.9f);
}

static void MakeShip(float x, float z, float height)
{
	gShipX = x;
	gShipZ = z;
	gShipHeight = height;
	gShip = MakeLevelPiece(gShipType, x, GetTerrainY(x, z), z, 0, SHIP_SCALE, 64, STATUS_BIT_DONTCULL | STATUS_BIT_NOFOG, MoveShip);
	MoveShip(gShip);
}

static void MakeBeam(void)
{
	gBeamGoal = 1;
	gBeam = MakeLevelPiece(gBeamType, gShipX, GetTerrainY(gShipX, gShipZ), gShipZ, 0, 2.2f, SLOT_OF_DUMB + 30,
			STATUS_BIT_DONTCULL | STATUS_BIT_GLOW | STATUS_BIT_NOLIGHTING | STATUS_BIT_NOZWRITES | STATUS_BIT_KEEPBACKFACES | STATUS_BIT_NOFOG, MoveBeam);
	gBeam->ColorFilter = (OGLColorRGBA) {.6f, .9f, 1, 0};
	MoveBeam(gBeam);
	PlayEffect_Parms(EFFECT_TELEPORTHUMAN, FULL_CHANNEL_VOLUME, FULL_CHANNEL_VOLUME, NORMAL_CHANNEL_RATE / 2);
}

static void DeleteShip(void)
{
	if (gShip)
		StopAChannelIfEffectNum(&gShip->EffectChannel, EFFECT_SAUCER);
	if (gBeam)
		DeleteObject(gBeam);
	if (gShip)
		DeleteObject(gShip);
	gBeam = gShip = nil;
}


/******************* IT LEAVES HIM HERE *********************/

void StartShipDrop(ObjNode* otto, float x, float z, int shipType, int beamType)
{
	float y = GetTerrainY(x, z);

	gShipType = shipType;
	gBeamType = beamType;
	gShipClock = 0;
	gPickupStep = 0;
	BeginScene(otto);
	MakeShip(x, z, SHIP_HEIGHT);
	MakeBeam();
	SetSkeletonAnim(otto->Skeleton, PLAYER_ANIM_FALL);
	SceneCamera((OGLPoint3D) {x - 1050, y + 210, z - 900}, (OGLPoint3D) {x, y + 1250, z});
}

Boolean MoveShipDrop(ObjNode* otto)
{
	float before = gShipClock;
	gShipClock += gFramesPerSecondFrac;

	float ground = GetTerrainY(gShipX, gShipZ);
	float t = ClampFloat(gShipClock / DROP_TIME, 0, 1);
	float up = (1.0f - t) * (1.0f - t);

	GetObjectInfo(otto);
	gCoord = (OGLPoint3D) {gShipX, ground - otto->BottomOff + (SHIP_HEIGHT - 250.0f) * up, gShipZ};
	gDelta = (OGLVector3D) {0, 0, 0};
	otto->Rot.y = gPlayerInfo.startRotY + up * 9.0f;
	gPlayerInfo.invincibilityTimer = 1.5f;
	gSceneCameraTo = (OGLPoint3D) {gShipX, gCoord.y + 60.0f, gShipZ};
	UpdatePlayer_Robot(otto);

	if (t >= 1.0f && before < DROP_TIME)
	{
		SetPlayerStandAnim(otto, 6);
		gBeamGoal = 0;
		PlayEffect_Parms(EFFECT_HATCH, FULL_CHANNEL_VOLUME, FULL_CHANNEL_VOLUME, NORMAL_CHANNEL_RATE * 3 / 4);
	}
	return t >= 1.0f;
}

static void FlyAwayAfterDrop(void)								// while Otto talks and plays
{
	float t = gShipClock - DROP_TIME - .8f;

	if (!gShip || t < 0.0f)
		return;
	if (gBeam)
	{
		DeleteObject(gBeam);
		gBeam = nil;
	}
	gShipHeight += SDL_min(t * t * 1600.0f, 6000.0f) * gFramesPerSecondFrac;
	if (gShipHeight > SHIP_FAR + 3000.0f)
		DeleteShip();
}


/******************* IT COMES BACK FOR HIM *********************/

void StartShipPickup(ObjNode* otto, float x, float z, int shipType, int beamType)
{
	float y = GetTerrainY(x, z);

	DeleteShip();
	gShipType = shipType;
	gBeamType = beamType;
	gShipClock = 0;
	gPickupStep = 0;
	if (!gSceneCamera)
		BeginScene(otto);
	MakeShip(x, z, SHIP_FAR);
	SceneCamera((OGLPoint3D) {x - 1150, y + 220, z + 1000}, (OGLPoint3D) {x, y + 1300, z});
}

Boolean MoveShipPickup(ObjNode* otto)
{
	float fps = gFramesPerSecondFrac;
	gShipClock += fps;

	if (gPickupStep == 0)										// down
	{
		float t = SDL_min(gShipClock / 2.8f, 1.0f);
		gShipHeight = SHIP_HEIGHT + (SHIP_FAR - SHIP_HEIGHT) * (1.0f - t) * (1.0f - t);
		HoldOttoInScene(otto, gShipX, gShipZ - 500.0f);
		if (t >= 1.0f)
		{
			MakeBeam();
			gPickupStep = 1;
			gShipClock = 0;
			MorphToSkeletonAnim(otto->Skeleton, PLAYER_ANIM_FALL, 4);
		}
	}
	else if (gPickupStep == 1)									// he goes up
	{
		float pull = SDL_min(fps * 3.0f, 1.0f);
		GetObjectInfo(otto);
		gDelta = (OGLVector3D) {0, 0, 0};
		gCoord.x += (gShipX - gCoord.x) * pull;
		gCoord.z += (gShipZ - gCoord.z) * pull;
		gCoord.y += SDL_min(gShipClock * 330.0f, 800.0f) * fps;
		otto->Rot.y += fps * (1.0f + gShipClock * 2.0f);
		gPlayerInfo.invincibilityTimer = 1.5f;
		gSceneCameraTo = (OGLPoint3D) {gShipX, gCoord.y + 60.0f, gShipZ};
		UpdatePlayer_Robot(otto);
		if (otto->Coord.y > gShip->Coord.y - 23.0f * SHIP_SCALE)
		{
			HidePlayer(otto);
			gPickupStep = 2;
			gShipClock = 0;
			gBeamGoal = 0;
			PlayEffect_Parms(EFFECT_HATCH, FULL_CHANNEL_VOLUME * 2, FULL_CHANNEL_VOLUME * 2, NORMAL_CHANNEL_RATE * 2 / 3);
		}
	}
	else														// and away
	{
		float t = SDL_max(gShipClock - .6f, 0.0f);
		gShipHeight += SDL_min(t * t * 2600.0f, 9000.0f) * fps;
		gSceneCameraTo = gShip->Coord;
		gPlayerInfo.invincibilityTimer = 1.5f;
		return gShipClock > 3.2f;
	}
	return false;
}

void UpdateShipScenes(void)
{
	if (gShip && gShipClock > DROP_TIME && gBeamGoal == 0.0f && gPickupStep == 0)
	{
		gShipClock += gFramesPerSecondFrac;
		FlyAwayAfterDrop();
	}
}
