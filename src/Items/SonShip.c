// ABOARD THE SHIP OF THE SON OF THE GIANT BRAIN
//
// The round chamber where the beam leaves Otto, a drop of one floor, the corridor with the teleport booths, the ring and,
// on the far side of the ring, the control room. The ring is the dial of a safe and Otto is its pointer: he must walk to
// three symbols, turning back each time, as it's written next to the door of the control room.
// Floor, invisible fences and things to find come from tools/make_ship.py, the models from tools/make_ship_models.py.
// This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"

		// The plan: same numbers as in tools/ship_plan.py. North is -z

#define	CX					(1024 * MAP2UNIT_VALUE)			// everything is on this axis
#define	ROOM_Z				(1780 * MAP2UNIT_VALUE)
#define	ROOM_Y				720.0f							// one floor above the rest
#define	ROOM_RADIUS			1500.0f
#define	LEDGE_Z				22480.0f
#define	SHAFT_Z				21500.0f
#define	HALF_WIDTH			750.0f
#define	HALL_Z				15700.0f
#define	BOOTHS_PER_SIDE		10
#define	BOOTH_Z				21130.0f						// the first ones
#define	BOOTH_STEP			540.0f
#define	BOOTH_X				565.0f
#define	RING_Z				12190.0f
#define	RING_INNER			2050.0f
#define	RING_OUTER			3150.0f
#define	CTRL_Z				7376.0f
#define	CTRL_RADIUS			1400.0f

#define	DOOR_FRONT			38.0f							// distance of the doors from the round walls
#define	DOOR_TRAVEL			650.0f
#define	ROOM_DOOR_Z			(ROOM_Z - ROOM_RADIUS + DOOR_FRONT)
#define	VAULT_Z				(RING_Z - RING_OUTER + DOOR_FRONT)
#define	WHEEL_Z				(CTRL_Z - 830.0f)

		// The arrival

#define	HOLE_DEPTH			420.0f
#define	RISE_TIME			2.4f
#define	IRIS_TIME			3.0f
#define	LOOK_TIME			4.2f
#define	ARRIVAL_TIME		6.8f
#define	INTRUDER_TIME		4.6f

		// The booths

#define	BOOTH_SCALE			3.0f
#define	BOOTH_HEALTH		2.0f
#define	BOOTH_WAKE_DIST		1000.0f							// along the corridor
#define	BOOTH_INTERVAL		.9f
#define	MAX_ELITES			4								// at the same time

		// The dial

#define	NUM_SECTORS			8								// of 45 degrees: 0 = east, 2 = way in, 6 = control room
#define	SECTOR_IN			2
#define	SECTOR_DOOR			6
#define	NUM_SYMBOLS			6
#define	DIAL_STEPS			3
#define	PAD_HALF_ANGLE		6.0f							// degrees
#define	WINDOW_ANGLE		(-66.0f)						// the one where the shuttle is seen
#define	WINDOW_IN			80.0f							// from the wall, which leans inwards higher up
#define	WINDOW_Y			395.0f
#define	MAX_GUARDS			3

#define	NUM_MECHANICS		3
#define	MECHANIC_HEALTH		2.4f

enum { SCENE_NONE, SCENE_ARRIVAL, SCENE_INTRUDER, SCENE_ESCAPE, SCENE_VAULT, SCENE_FINALE, SCENE_OVER };
enum { DIAL_UNKNOWN, DIAL_ACTIVE, DIAL_SOLVED };
enum { BOOTH_ARMED, BOOTH_USED };

#define	BoothState			Special[0]
#define	Hop					SpecialF[0]						// busts: seconds left

static int			gScene;
static float		gSceneClock;
static int			gScenePage;
static Boolean		gArrived;
static ObjNode*		gSceneText[3];
static ObjNode*		gFader;

static ObjNode*		gHole;
static ObjNode*		gTransportBeam;
static ObjNode*		gEye;
static ObjNode*		gRoomLeaf;
static ObjNode*		gVaultLeaf;
static ObjNode*		gIntruder;
static ObjNode*		gShuttle;
static ObjNode*		gWheel;

static float		gBoothTimer;
static Boolean		gSawBooths;

static int			gDial;									// DIAL_*
static int			gDialStep;								// 0 to DIAL_STEPS
static int			gDialTarget[DIAL_STEPS];				// sectors
static int			gDialDir[DIAL_STEPS];					// 1 = clockwise from above, which is to the right for who looks outwards
static int			gLastPad;
static int			gMistakes;
static ObjNode*		gPads[NUM_SECTORS];						// on the floor
static ObjNode*		gBusts[NUM_SECTORS];

static ObjNode*		gMechanics[NUM_MECHANICS];
static int			gMechanicsLeft;
static Boolean		gMechanicsAwake;
static float		gVictoryTimer;


#pragma mark - Helpers

/******************* PIECES *********************/

static ObjNode* MakePiece(int type, float x, float y, float z, float rot, float scale, uint32_t flags)
{
	NewObjectDefinitionType def =
	{
		.group		= MODEL_GROUP_LEVELSPECIFIC,
		.type		= type,
		.coord		= {x, y, z},
		.flags		= flags | STATUS_BIT_DONTCULL,
		.slot		= flags & STATUS_BIT_GLOW ? SLOT_OF_DUMB + 30 : 60,
		.rot		= rot,
		.scale		= scale,
	};
	return MakeNewDisplayGroupObject(&def);
}

static ObjNode* MakeRoundPiece(float centreZ, float degrees, float radius, float y, float side, int type, float scale, uint32_t flags)
{
	float a = degrees * (PI / 180.0f);								// it looks at the middle of a round room
	return MakePiece(type, CX + cosf(a) * radius - sinf(a) * side, y, centreZ + sinf(a) * radius + cosf(a) * side,
			radius != 0 ? -PI/2 - a : 0, scale, flags);
}

static ObjNode* MakeSolid(ObjNode* obj, float halfX, float halfZ, float top)
{
	obj->CType = CTYPE_MISC;
	obj->CBits = CBITS_ALLSOLID;
	SetObjectCollisionBounds(obj, top, -50, -halfX, halfX, halfZ, -halfZ);
	return obj;
}

static float SmoothStep(float t)
{
	t = ClampFloat(t, 0, 1);
	return t * t * (3.0f - 2.0f * t);
}

static float RingAngle(float x, float z)							// degrees, 0 to 360
{
	float a = atan2f(z - RING_Z, x - CX) * (180.0f / PI);
	return a < 0 ? a + 360.0f : a;
}

static Boolean IsInRing(float x, float z)
{
	float d = CalcDistance(x, z, CX, RING_Z);
	return d > RING_INNER - 100.0f && d < RING_OUTER + 20.0f;
}


/******************* SCENES *********************/

static void CutTo(OGLPoint3D from, OGLPoint3D to)					// the camera doesn't glide
{
	gSceneCameraFrom = from;
	gSceneCameraTo = to;
	OGL_UpdateCameraFromTo(&from, &to);
}

static void StartScene(int scene, ObjNode* otto)
{
	gScene = scene;
	gSceneClock = 0;
	gScenePage = -1;
	gHideInfobar = true;
	gSceneCamera = true;
	otto->StatusBits |= STATUS_BIT_NOMOVE;
	MyFlushEvents();
}

static void EndScene(ObjNode* otto)
{
	gScene = SCENE_NONE;
	gHideInfobar = false;
	gSceneCamera = false;
	otto->StatusBits &= ~STATUS_BIT_NOMOVE;
	gPlayerInfo.invincibilityTimer = 1.5f;
	MyFlushEvents();

	float r = otto->Rot.y;											// the camera goes back behind him
	OGLPoint3D to = {otto->Coord.x, otto->Coord.y + 100.0f, otto->Coord.z};
	OGLPoint3D from = {to.x + sinf(r) * 480.0f, to.y + 190.0f, to.z + cosf(r) * 480.0f};
	OGL_UpdateCameraFromTo(&from, &to);
}

static void HoldOtto(ObjNode* otto, float lookX, float lookZ)
{
	GetObjectInfo(otto);
	gDelta = (OGLVector3D) {0, 0, 0};
	TurnObjectTowardTarget(otto, &gCoord, lookX, lookZ, 6, false);
	gPlayerInfo.invincibilityTimer = 1.5f;
	UpdatePlayer_Robot(otto);
}

static void PlaceOtto(ObjNode* otto, float x, float z, float rot)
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

static void HideText(void)
{
	for (int i = 0; i < (int) SDL_arraysize(gSceneText); i++)
	{
		if (gSceneText[i])
			DeleteObject(gSceneText[i]);
		gSceneText[i] = nil;
	}
}

static void ShowText(LocStrID id)
{
	static char text[600];

	HideText();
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

static Boolean PageIsOver(float longest)							// a press, or enough time to read it
{
	Boolean press = GetNewNeedState(kNeed_UIConfirm) || FlushMouseButtonPress(SDL_BUTTON_LEFT);
	return (press && gSceneClock > .5f) || gSceneClock > longest;
}


#pragma mark - Doors and booths

/******************* DOORS THAT GO UP *********************/

static ObjNode* MakeLeaf(int type, float y, float z)
{
	ObjNode* leaf = MakeSolid(MakePiece(type, CX, y, z, 0, 1, 0), 300, 45, 800);
	leaf->CType |= CTYPE_BLOCKRAYS;
	leaf->InitCoord.y = y;
	return leaf;
}

static Boolean IsOpen(const ObjNode* leaf)
{
	return !leaf->CType;
}

static void RaiseLeaf(ObjNode* leaf, float t)						// t from 0 to 1
{
	leaf->Coord.y = leaf->InitCoord.y + DOOR_TRAVEL * SmoothStep(t);
	if (t > .6f)
		leaf->CType = 0;
	UpdateObjectTransforms(leaf);
}


/******************* TELEPORT BOOTHS *********************/

static void PutOutBooth(ObjNode* booth)
{
	booth->BoothState = BOOTH_USED;
	booth->ColorFilter = (OGLColorRGBA) {.42f, .40f, .52f, 1};
	if (booth->Sparkles[0] != -1)
		DeleteSparkle(booth->Sparkles[0]);
	booth->Sparkles[0] = -1;
}

static void MoveBooth(ObjNode* booth)
{
	if (booth->BoothState != BOOTH_ARMED || gScene != SCENE_NONE || gPlayerIsDead || gBoothTimer > 0.0f
		|| gNumEnemyOfKind[ENEMY_KIND_ELITEBRAINALIEN] >= MAX_ELITES)
		return;

	float z = gPlayerInfo.coord.z;
	if (z - booth->Coord.z > BOOTH_WAKE_DIST || z < HALL_Z - 100.0f || gPlayerInfo.coord.y > ROOM_Y)
		return;

	gBoothTimer = BOOTH_INTERVAL;
	MakeEliteBrainAlien(booth->Coord.x, booth->Coord.z, booth->Rot.y);
	OGLPoint3D top = {booth->Coord.x, booth->Coord.y + 150.0f, booth->Coord.z};
	PlayEffect_Parms3D(EFFECT_TELEPORTHUMAN, &top, NORMAL_CHANNEL_RATE * 5 / 4, 1);
	MakeSparkExplosion(top.x, top.y + 150.0f, top.z, 250.0f, .8f, PARTICLE_SObjType_RedSpark, 40);
	PutOutBooth(booth);
}

static Boolean BoothHitByWeapon(ObjNode* weapon, ObjNode* booth, OGLPoint3D* where, OGLVector3D* delta)
{
	(void) where;
	(void) delta;
	booth->Health -= weapon && weapon->Damage > 0.0f ? weapon->Damage : 1.0f;
	if (booth->Health > 0.0f)
		return true;

			// blown up: if it was still armed, that alien won't come

	ExplodeGeometry(booth, 500, SHARD_MODE_BOUNCE|SHARD_MODE_FROMORIGIN, 1, .5);
	PlayEffect_Parms3D(EFFECT_MINEEXPLODE, &booth->Coord, NORMAL_CHANNEL_RATE * 5 / 4, 1);
	MakeSparkExplosion(booth->Coord.x, booth->Coord.y + 150.0f, booth->Coord.z, 500.0f, 2.0, PARTICLE_SObjType_WhiteSpark, 0);
	DeleteObject(booth);
	return true;
}

static void MakeBooths(void)
{
	for (int i = 0; i < BOOTHS_PER_SIDE * 2; i++)
	{
		float side = i & 1 ? 1.0f : -1.0f;							// (they come out towards the middle)
		NewObjectDefinitionType def =
		{
			.group		= MODEL_GROUP_LEVELSPECIFIC,
			.type		= SONSHIP_ObjType_BrainPort,
			.coord		= {CX + side * BOOTH_X, 0, BOOTH_Z - (i / 2) * BOOTH_STEP},
			.slot		= ENEMY_SLOT - 1,						// before the aliens, which are transparent when they appear
			.moveCall	= MoveBooth,
			.rot		= side * PI/2,
			.scale		= BOOTH_SCALE,
		};
		ObjNode* booth = MakeNewDisplayGroupObject(&def);
		booth->Health = BOOTH_HEALTH;
		booth->BoothState = BOOTH_ARMED;
		MakeSolid(booth, 145, 145, 580);
		for (int w = 0; w < NUM_WEAPON_TYPES; w++)
			booth->HitByWeaponHandler[w] = BoothHitByWeapon;

		int s = booth->Sparkles[0] = GetFreeSparkle(booth);
		if (s != -1)
		{
			gSparkles[s].flags = SPARKLE_FLAG_OMNIDIRECTIONAL|SPARKLE_FLAG_FLICKER;
			gSparkles[s].where = (OGLPoint3D) {booth->Coord.x, booth->Coord.y + 192.0f * BOOTH_SCALE, booth->Coord.z};
			gSparkles[s].color = (OGLColorRGBA) {1, 1, 1, 1};
			gSparkles[s].scale = 260.0f;
			gSparkles[s].separation = 40.0f;
			gSparkles[s].textureNum = PARTICLE_SObjType_RedGlint;
		}
	}
}


#pragma mark - The dial

/******************* COMBINATION *********************/
//
// Always different. From the door: some steps one way, more the other way, then back again.
//

static void ChooseCombination(void)
{
	for (;;)
	{
		int dir = MyRandomLong() & 1 ? 1 : -1;
		int length[DIAL_STEPS] = {2 + (MyRandomLong() & 1), 3 + (MyRandomLong() & 1), 2 + (MyRandomLong() & 1)};
		int at = SECTOR_DOOR;
		Boolean good = true;

		for (int i = 0; i < DIAL_STEPS; i++, dir = -dir)
		{
			at = PositiveModulo(at + dir * length[i], NUM_SECTORS);
			gDialTarget[i] = at;
			gDialDir[i] = dir;
			if (at == SECTOR_DOOR || at == SECTOR_IN)				// there are no symbols there
				good = false;
			for (int j = 0; j < i; j++)
				good &= gDialTarget[j] != at;
		}
		if (good)
			return;
	}
}

static int SymbolOfSector(int sector)								// 0 1 (2) 3 4 5 (6) 7
{
	return sector - (sector > SECTOR_IN) - (sector > SECTOR_DOOR);
}

static void MoveBust(ObjNode* bust)
{
	if (bust->Hop <= 0.0f)
		return;
	bust->Hop -= gFramesPerSecondFrac;
	float t = SDL_max(bust->Hop, 0.0f);
	bust->Coord.y = bust->InitCoord.y + 70.0f * fabsf(sinf(t * 7.0f)) * SDL_min(t, 1.0f);
	bust->Rot.y = bust->InitCoord.x + SmoothStep(t / 1.5f) * PI2 * 2.0f;
	UpdateObjectTransforms(bust);
}

static void DrawDial(ObjNode* theNode)								// the combination, small, at the top of the screen
{
	theNode->Timer += gFramesPerSecondFrac;
	if (gDial != DIAL_ACTIVE || gHideInfobar || gScene != SCENE_NONE || !IsInRing(gPlayerInfo.coord.x, gPlayerInfo.coord.z))
		return;

	OGL_PushState();
	SetInfobarSpriteState(true);
	glEnable(GL_BLEND);
	for (int i = 0; i < DIAL_STEPS; i++)
	{
		float x = -96.0f + i * 70.0f;
		Boolean current = i == gDialStep;
		gGlobalTransparency = i < gDialStep ? .28f : current ? 1.0f : .75f;
		float size = current ? 35.0f + 2.0f * sinf(theNode->Timer * 6.0f) : 30.0f;
		DrawInfobarSprite2(x + 13 - size/2, -162 - size/2, size, SPRITE_GROUP_INFOBAR, gDialDir[i] > 0 ? INFOBAR_SObjType_DialClockwise : INFOBAR_SObjType_DialCounter);
		DrawInfobarSprite2(x + 41 - size/2, -162 - size/2, size, SPRITE_GROUP_INFOBAR, INFOBAR_SObjType_Dial0 + SymbolOfSector(gDialTarget[i]));
	}
	gGlobalTransparency = 1;
	OGL_PopState();
}

static void MakeDial(void)
{
	for (int i = 0; i < NUM_SECTORS; i++)
	{
		gPads[i] = gBusts[i] = nil;
		if (i == SECTOR_IN || i == SECTOR_DOOR)
			continue;

		float a = i * 45.0f;
		int symbol = SONSHIP_ObjType_Symbol0 + SymbolOfSector(i);

		gPads[i] = MakeRoundPiece(RING_Z, a, (RING_INNER + RING_OUTER) / 2, 4, 0, symbol, 2.3f, STATUS_BIT_NOLIGHTING);
		gPads[i]->Rot.x = -PI/2;
		UpdateObjectTransforms(gPads[i]);

		MakeRoundPiece(RING_Z, a, RING_OUTER - 20.0f, 470, 0, symbol, 1.4f, STATUS_BIT_NOLIGHTING);

		gBusts[i] = MakeSolid(MakeRoundPiece(RING_Z, a, RING_OUTER - 190.0f, 0, 0, SONSHIP_ObjType_Bust, 1.1f, 0), 95, 95, 400);
		gBusts[i]->InitCoord.y = 0;
		gBusts[i]->InitCoord.x = gBusts[i]->Rot.y;					// (which way it looks)
		gBusts[i]->MoveCall = MoveBust;
	}

	for (int i = 0; i < DIAL_STEPS; i++)							// next to the door, on both sides
		for (int s = -1; s <= 1; s += 2)
		{
			float y = 540.0f - i * 145.0f;
			MakeRoundPiece(RING_Z, -90.0f + s * 11.6f, RING_OUTER - 12.0f, y, -76, gDialDir[i] > 0 ? SONSHIP_ObjType_Clockwise : SONSHIP_ObjType_Counter, .64f, STATUS_BIT_NOLIGHTING);
			MakeRoundPiece(RING_Z, -90.0f + s * 11.6f, RING_OUTER - 12.0f, y, 76, SONSHIP_ObjType_Symbol0 + SymbolOfSector(gDialTarget[i]), .64f, STATUS_BIT_NOLIGHTING);
		}

	NewObjectDefinitionType def = { .genre = CUSTOM_GENRE, .slot = SPRITE_SLOT - 1, .scale = 1 };
	MakeNewObject(&def)->CustomDrawFunction = DrawDial;
}

static void WakeGuard(ObjNode* otto, int dir)						// a mistake: the ship sends somebody
{
	if (gNumEnemyOfKind[ENEMY_KIND_BRAINALIEN] - gMechanicsLeft >= MAX_GUARDS)
		return;
	float a = (RingAngle(otto->Coord.x, otto->Coord.z) + dir * 26.0f) * (PI / 180.0f);
	float r = (RING_INNER + RING_OUTER) / 2;
	ObjNode* guard = MakeBrainAlien(CX + cosf(a) * r, RING_Z + sinf(a) * r);
	MakeSparkExplosion(guard->Coord.x, guard->Coord.y, guard->Coord.z, 300.0f, 1, PARTICLE_SObjType_WhiteSpark, 60);
	PlayEffect3D(EFFECT_TELEPORTHUMAN, &guard->Coord);
}

static void UpdateDial(ObjNode* otto)
{
			/* LIGHTS */

	for (int i = 0; i < NUM_SECTORS; i++)
		if (gPads[i])
		{
			float light = .55f;
			for (int k = 0; k < DIAL_STEPS; k++)
				if (gDialTarget[k] == i && gDial != DIAL_UNKNOWN && k < gDialStep)
					light = 1.0f;
			gPads[i]->ColorFilter = (OGLColorRGBA) {light, light, light, 1};
		}

			/* WHICH PAD IS HE ON */

	if (gDial != DIAL_ACTIVE || !IsInRing(otto->Coord.x, otto->Coord.z))
		return;

	float a = RingAngle(otto->Coord.x, otto->Coord.z);
	int pad = (int) (a / 45.0f + .5f) % NUM_SECTORS;
	float off = fabsf(a - pad * 45.0f);
	if (SDL_min(off, 360.0f - off) > PAD_HALF_ANGLE || pad == gLastPad)
		return;

	int dir = pad == (gLastPad + 1) % NUM_SECTORS ? 1 : gLastPad == (pad + 1) % NUM_SECTORS ? -1 : 0;
	gLastPad = pad;
	if (!dir)														// he comes from a checkpoint
		return;

			/* TICK, LIKE A SAFE */

	PlayEffect_Parms(EFFECT_WEAPONCLICK, FULL_CHANNEL_VOLUME, FULL_CHANNEL_VOLUME, NORMAL_CHANNEL_RATE * 2 / 3);

	if (gDialStep && dir != gDialDir[gDialStep])					// he went on instead of turning back
	{
		gDialStep = 0;
		gMistakes++;
		for (int i = 0; i < NUM_SECTORS; i++)						// they laugh at him
			if (gBusts[i])
				gBusts[i]->Hop = 1.5f;
		PlayEffect(EFFECT_BADSELECT);
		DisplayHelpMessage(gMistakes % 2 ? HELP_MESSAGE_DIALWRONG : HELP_MESSAGE_DIALHINT, 6.0f, true);
		WakeGuard(otto, dir);
	}

	if (dir != gDialDir[gDialStep] || pad != gDialTarget[gDialStep])
		return;

			/* RIGHT */

	gDialStep++;
	gBusts[pad]->Hop = 1.0f;
	PlayEffect_Parms(EFFECT_CHECKPOINTHIT, FULL_CHANNEL_VOLUME, FULL_CHANNEL_VOLUME, NORMAL_CHANNEL_RATE * (4 + gDialStep) / 5);
	MakeSparkExplosion(gBusts[pad]->Coord.x, 330, gBusts[pad]->Coord.z, 260.0f, 1, PARTICLE_SObjType_WhiteSpark, 50);

	if (gDialStep >= DIAL_STEPS)
	{
		gDial = DIAL_SOLVED;
		StartScene(SCENE_VAULT, otto);
		CutTo((OGLPoint3D) {CX + 330, 330, VAULT_Z + 900}, (OGLPoint3D) {CX, 340, VAULT_Z});
		PlayEffect(EFFECT_DOORCLANKOPEN);
	}
}


#pragma mark - The aliens that must be beaten

/******************* MECHANICS *********************/

static void MoveMechanicAtWork(ObjNode* alien)						// until they see Otto
{
	GetObjectInfo(alien);
	alien->Timer += gFramesPerSecondFrac;
	alien->Rot.y = alien->InitCoord.y + .22f * sinf(alien->Timer * 1.7f);
	gDelta.y -= ENEMY_GRAVITY * gFramesPerSecondFrac;
	MoveEnemy(alien);
	if (DoEnemyCollisionDetect(alien, DEFAULT_ENEMY_COLLISION_CTYPES, false))
		return;
	UpdateBrainAlien(alien);

	Boolean noticed = gPlayerInfo.coord.z < CTRL_Z + CTRL_RADIUS - 260.0f && IsOpen(gVaultLeaf) && gScene == SCENE_NONE;
	if (noticed || alien->Skeleton->AnimNum != 0)					// (or somebody has hit it)
		gMechanicsAwake = true;
	if (gMechanicsAwake)
		alien->MoveCall = MoveBrainAlien;
}

static void MakeMechanics(void)
{
	static const struct { float x, z, look; } kPlaces[NUM_MECHANICS] = { {-880, -330, PI/2}, {880, -330, -PI/2}, {150, -640, 0} };

	for (int i = 0; i < NUM_MECHANICS; i++)
	{
		ObjNode* alien = gMechanics[i] = MakeBrainAlienOfType(SKELETON_TYPE_MECHANICALIEN, CX + kPlaces[i].x, CTRL_Z + kPlaces[i].z);
		alien->Health = MECHANIC_HEALTH;
		alien->Damage = .15f;
		alien->Rot.y = alien->InitCoord.y = kPlaces[i].look;
		alien->Timer = i * 2.0f;
		alien->MoveCall = MoveMechanicAtWork;
		UpdateObjectTransforms(alien);
	}
	gMechanicsLeft = NUM_MECHANICS;
}

void ShipAlienDied(ObjNode* alien)									// from KillBrainAlien
{
	for (int i = 0; i < NUM_MECHANICS; i++)
		if (gMechanics[i] == alien)
		{
			gMechanics[i] = nil;
			gMechanicsLeft--;
			gMechanicsAwake = true;
		}
}


/******************* THE ONE WHO COMES IN *********************/

static void MoveIntruder(ObjNode* alien)
{
	Boolean walking = gSceneClock > .7f && alien->Coord.z < ROOM_DOOR_Z + 330.0f;
	int anim = walking ? 1 : 0;

	GetObjectInfo(alien);
	if (alien->Skeleton->AnimNum != anim)
		MorphToSkeletonAnim(alien->Skeleton, anim, 6);
	if (walking)
		alien->Skeleton->AnimSpeed = 3.0f;
	gDelta.x = 0;
	gDelta.z = walking ? 300.0f : 0.0f;
	gDelta.y -= ENEMY_GRAVITY * gFramesPerSecondFrac;
	MoveEnemy(alien);
	if (DoEnemyCollisionDetect(alien, DEFAULT_ENEMY_COLLISION_CTYPES, false))
		return;
	UpdateBrainAlien(alien);
}


#pragma mark - Building

/******************* BUILD THE SHIP *********************/

static void MakeShip(void)
{
	const uint32_t light = STATUS_BIT_GLOW | STATUS_BIT_NOLIGHTING | STATUS_BIT_NOZWRITES | STATUS_BIT_KEEPBACKFACES;
	const float y = ROOM_Y;

			/* TRANSPORT CHAMBER */

	MakePiece(SONSHIP_ObjType_Room, CX, y, ROOM_Z, 0, 1, 0);
	MakePiece(SONSHIP_ObjType_Ribs, CX, y, ROOM_Z, 0, 1, 0);
	MakePiece(SONSHIP_ObjType_Frames, CX, y, ROOM_Z, 0, 1, 0);
	MakePiece(SONSHIP_ObjType_Windows, CX, y, ROOM_Z, 0, 1, STATUS_BIT_NOLIGHTING);
	gEye = MakePiece(SONSHIP_ObjType_Eye, CX, y + 1165.0f, ROOM_Z, 0, 1, 0);

	for (int i = 0; i < 4; i++)
		MakeSolid(MakeRoundPiece(ROOM_Z, 45 + i * 90, 1090, y, 0, SONSHIP_ObjType_Column, 1, 0), 95, 95, 1200);

	static const float kConsoles[] = {-120, -60, 90};
	for (int i = 0; i < (int) SDL_arraysize(kConsoles); i++)
	{
		MakeSolid(MakeRoundPiece(ROOM_Z, kConsoles[i], 1300, y, 0, SONSHIP_ObjType_Console, 1, 0), 130, 130, 240);
		MakeRoundPiece(ROOM_Z, kConsoles[i], ROOM_RADIUS - 15.0f, y + 330.0f, 0, SONSHIP_ObjType_Portrait, 1.1f, STATUS_BIT_NOLIGHTING);
	}

	static const float kTanks[] = {-15, 15, 165, 195};
	for (int i = 0; i < (int) SDL_arraysize(kTanks); i++)
		MakeSolid(MakeRoundPiece(ROOM_Z, kTanks[i], 1290, y, 0, SONSHIP_ObjType_Tank, 1, STATUS_BIT_KEEPBACKFACES), 120, 120, 480);

	MakePiece(SONSHIP_ObjType_Lid, CX, y + 3.0f, ROOM_Z, 0, 1, STATUS_BIT_NOZWRITES);
	gHole = MakePiece(SONSHIP_ObjType_Hole, CX, y + 5.0f, ROOM_Z, 0, 1, STATUS_BIT_NOLIGHTING | STATUS_BIT_NOZWRITES);

	gTransportBeam = MakePiece(SONSHIP_ObjType_Beam, CX, y, ROOM_Z, 0, 1.7f, light);
	gTransportBeam->Scale.y = 8.0f;
	UpdateObjectTransforms(gTransportBeam);

			/* DOORS */

	MakePiece(SONSHIP_ObjType_Door, CX, y, ROOM_DOOR_Z, 0, 1, 0);
	gRoomLeaf = MakeLeaf(SONSHIP_ObjType_Leaf, y, ROOM_DOOR_Z - 13.0f);
	MakePiece(SONSHIP_ObjType_Door, CX, 0, HALL_Z + 12.0f, 0, 1, 0);
	MakePiece(SONSHIP_ObjType_Door, CX, 0, RING_Z + RING_OUTER - DOOR_FRONT, PI, 1, 0);
	MakePiece(SONSHIP_ObjType_Door, CX, 0, VAULT_Z, 0, 1, 0);
	gVaultLeaf = MakeLeaf(SONSHIP_ObjType_Vault, 0, VAULT_Z - 13.0f);
	MakePiece(SONSHIP_ObjType_Door, CX, 0, CTRL_Z + CTRL_RADIUS - DOOR_FRONT, PI, 1, 0);

			/* CORRIDOR: IT'S ALREADY IN WORLD COORDINATES */

	MakePiece(SONSHIP_ObjType_Hall, 0, 0, 0, 0, 1, 0);
	ObjNode* ledge = MakePiece(SONSHIP_ObjType_Hole, CX, ROOM_Y - 40.0f, LEDGE_Z + 145.0f, 0, .01f, STATUS_BIT_HIDDEN);
	ledge->CType = CTYPE_MISC;										// he walks on it, and it hides the step in the ground
	ledge->CBits = CBITS_ALLSOLID;
	SetObjectCollisionBounds(ledge, 35, -900, -400, 400, 145, -145);
	MakeBooths();

			/* RING */

	MakePiece(SONSHIP_ObjType_Ring, CX, 0, RING_Z, 0, 1, 0);
	MakePiece(SONSHIP_ObjType_RingRibs, CX, 0, RING_Z, 0, 1, 0);
	for (int s = -1; s <= 1; s += 2)
		MakeRoundPiece(RING_Z, -90 + s * (90 + WINDOW_ANGLE), RING_OUTER - WINDOW_IN, WINDOW_Y, 0, SONSHIP_ObjType_RingWindow, 1, STATUS_BIT_NOLIGHTING);
	MakeDial();

	static const float kRingAliens[] = {0, 180, 62, 212};
	for (int i = 0; i < (int) SDL_arraysize(kRingAliens); i++)
	{
		float a = kRingAliens[i] * (PI / 180.0f);
		MakeBrainAlien(CX + cosf(a) * 2450.0f, RING_Z + sinf(a) * 2450.0f);
	}

			/* CONTROL ROOM */

	MakePiece(SONSHIP_ObjType_Control, CX, 0, CTRL_Z, 0, 1, 0);
	MakePiece(SONSHIP_ObjType_ControlRibs, CX, 0, CTRL_Z, 0, 1, 0);
	MakePiece(SONSHIP_ObjType_View, CX, 0, CTRL_Z, 0, 1, STATUS_BIT_NOLIGHTING);
	static const float kDesks[] = {-150, -128, -52, -30, 0, 180};
	for (int i = 0; i < (int) SDL_arraysize(kDesks); i++)
		MakeSolid(MakeRoundPiece(CTRL_Z, kDesks[i], 1170, 0, 0, SONSHIP_ObjType_Console, 1, 0), 125, 125, 240);
	MakeSolid(MakePiece(SONSHIP_ObjType_Throne, CX, 0, CTRL_Z - 60.0f, 0, 1, 0), 115, 115, 400);
	MakeSolid(MakePiece(SONSHIP_ObjType_WheelStand, CX, 0, WHEEL_Z, 0, 1, 0), 110, 45, 330);
	gWheel = MakePiece(SONSHIP_ObjType_Wheel, CX, 210, WHEEL_Z, 0, 1, 0);
	MakeRoundPiece(CTRL_Z, 25, CTRL_RADIUS - 5.0f, 330, 0, SONSHIP_ObjType_Portrait, 1.1f, STATUS_BIT_NOLIGHTING);
	MakeRoundPiece(CTRL_Z, 155, CTRL_RADIUS - 5.0f, 330, 0, SONSHIP_ObjType_Portrait, 1.1f, STATUS_BIT_NOLIGHTING);
	MakeMechanics();
}


#pragma mark - Scenes

/******************* THE BEAM LEAVES OTTO HERE *********************/

static void StartArrival(ObjNode* otto)
{
	StartScene(SCENE_ARRIVAL, otto);
	SetSkeletonAnim(otto->Skeleton, PLAYER_ANIM_FALL);
	CutTo((OGLPoint3D) {CX - 520, ROOM_Y + 330, ROOM_Z + 830}, (OGLPoint3D) {CX, ROOM_Y + 190, ROOM_Z});
	PlayEffect_Parms(EFFECT_TELEPORTHUMAN, FULL_CHANNEL_VOLUME, FULL_CHANNEL_VOLUME, NORMAL_CHANNEL_RATE * 2 / 3);
}

static void MoveArrival(ObjNode* otto)
{
	const float y = ROOM_Y;
	float t = gSceneClock, before = t - gFramesPerSecondFrac;

			/* OTTO COMES UP THROUGH THE FLOOR */

	float rise = SDL_min(t / RISE_TIME, 1.0f);
	rise = 1.0f - (1.0f - rise) * (1.0f - rise);

	GetObjectInfo(otto);
	gCoord = (OGLPoint3D) {CX, y - otto->BottomOff - HOLE_DEPTH * (1.0f - rise) + 60.0f * sinf(rise * PI), ROOM_Z};
	gDelta = (OGLVector3D) {0, 0, 0};
	otto->Rot.y = gPlayerInfo.startRotY + (1.0f - rise) * 9.0f;
	gPlayerInfo.invincibilityTimer = 1;
	if (t >= RISE_TIME && before < RISE_TIME)
	{
		SetPlayerStandAnim(otto, 6);
		PlayEffect_Parms(EFFECT_HATCH, FULL_CHANNEL_VOLUME, FULL_CHANNEL_VOLUME, NORMAL_CHANNEL_RATE * 3 / 4);
	}
	UpdatePlayer_Robot(otto);

			/* THE BEAM GOES OUT, THE FLOOR CLOSES */

	if (gTransportBeam)
	{
		gTransportBeam->ColorFilter = (OGLColorRGBA) {.6f, .95f, 1, ClampFloat((IRIS_TIME - t) * 1.6f, 0, .9f)};
		if (t >= IRIS_TIME)
		{
			DeleteObject(gTransportBeam);
			gTransportBeam = nil;
		}
	}
	float open = ClampFloat((IRIS_TIME + .5f - t) / 1.0f, .001f, 1);
	gHole->Scale.x = gHole->Scale.z = open;
	if (open < .01f)
		gHole->StatusBits |= STATUS_BIT_HIDDEN;
	UpdateObjectTransforms(gHole);

			/* A LOOK AROUND, UP TO THE DOOR */

	if (t >= LOOK_TIME)
	{
		float a = PI * (.12f - .62f * SmoothStep((t - LOOK_TIME) / 2.2f));	// from the window with the planet to the door
		gSceneCameraFrom = (OGLPoint3D) {CX - cosf(a) * 760, y + 420, ROOM_Z - sinf(a) * 760};
		gSceneCameraTo = (OGLPoint3D) {CX + cosf(a) * 900, y + 330, ROOM_Z + sinf(a) * 900};
	}

			/* THE DOOR OPENS: HE IS NOT ALONE */

	if (t >= ARRIVAL_TIME)
	{
		StartScene(SCENE_INTRUDER, otto);
		PlayEffect(EFFECT_DOORCLANKOPEN);
		gIntruder = MakeBrainAlien(CX, ROOM_DOOR_Z - 330.0f);
		gIntruder->Rot.y = PI;
		gIntruder->MoveCall = MoveIntruder;
		UpdateObjectTransforms(gIntruder);
	}
}

static void MoveIntruderScene(ObjNode* otto)
{
	float t = gSceneClock, before = t - gFramesPerSecondFrac;

	HoldOtto(otto, CX, ROOM_DOOR_Z);
	RaiseLeaf(gRoomLeaf, t / 1.3f);

	gSceneCameraFrom = (OGLPoint3D) {CX + 330 - t * 20, ROOM_Y + 330, ROOM_Z + 380 - t * 90};
	gSceneCameraTo = (OGLPoint3D) {CX - 30, ROOM_Y + 190, ROOM_DOOR_Z + 200};

	if (t >= 3.5f && before < 3.5f)									// "Hey, you!"
	{
		PlayEffect_Parms(EFFECT_MUTANTGROWL, FULL_CHANNEL_VOLUME, FULL_CHANNEL_VOLUME, NORMAL_CHANNEL_RATE * 3 / 2);
		MakeSparkExplosion(gIntruder->Coord.x, gIntruder->Coord.y + 170.0f, gIntruder->Coord.z, 220.0f, 1, PARTICLE_SObjType_RedSpark, 40);
	}

	if (t >= INTRUDER_TIME)
	{
		gIntruder->MoveCall = MoveBrainAlien;
		gIntruder = nil;
		EndScene(otto);
		gPlayerInfo.invincibilityTimer = .5f;
		DisplayHelpMessage(HELP_MESSAGE_ABOARD, 7.0f, true);
	}
}


/******************* THE SON RUNS AWAY *********************/

static void PlaceShuttle(float t)									// on the glass of the window: it gets smaller and smaller
{
	float a = WINDOW_ANGLE * (PI / 180.0f), k = SmoothStep(t);
	float u = -400.0f + 492.0f * k, v = -170.0f + 193.0f * powf(k, 1.6f);	// towards the planet: see big_view() in the tools
	float r = RING_OUTER - WINDOW_IN - 55.0f + 50.0f * k;

	gShuttle->Coord = (OGLPoint3D) {CX + cosf(a) * r - sinf(a) * u, WINDOW_Y + v, RING_Z + sinf(a) * r + cosf(a) * u};
	gShuttle->Scale.x = gShuttle->Scale.y = gShuttle->Scale.z = 1.25f * powf(1.0f - k, 1.3f) + .035f;
	gShuttle->Rot.y = atan2f(sinf(a) * .8f - cosf(a) * .6f, -cosf(a) * .8f - sinf(a) * .6f);	// halfway between along the glass and outwards
	gShuttle->Rot.z = .12f * sinf(t * 14.0f) * (1.0f - k);
	UpdateObjectTransforms(gShuttle);
}

static void MoveEscape(ObjNode* otto)
{
	static const LocStrID kText[] = {STR_SHIP_ESCAPE_1, STR_SHIP_ESCAPE_2, STR_SHIP_ESCAPE_3, STR_SHIP_ESCAPE_4};
	float a = WINDOW_ANGLE * (PI / 180.0f);
	OGLPoint3D glass = {CX + cosf(a) * RING_OUTER, WINDOW_Y, RING_Z + sinf(a) * RING_OUTER};

	if (gScenePage < 2)
		HoldOtto(otto, glass.x, glass.z);
	else
		HoldOtto(otto, CX, VAULT_Z);

	if (gShuttle)
	{
		gShuttle->Timer += gFramesPerSecondFrac / 9.0f;
		PlaceShuttle(gShuttle->Timer);
		if (gShuttle->Timer >= 1.0f)
		{
			DeleteObject(gShuttle);
			gShuttle = nil;
		}
	}

	if (gScenePage >= 0 && !PageIsOver(9.0f))
		return;

	if (++gScenePage >= (int) SDL_arraysize(kText))
	{
		HideText();
		EndScene(otto);
		gDial = DIAL_ACTIVE;
		gDialStep = 0;
		gLastPad = SECTOR_DOOR;
		DisplayHelpMessage(HELP_MESSAGE_DIAL, 9.0f, true);
		return;
	}

	gSceneClock = 0;
	ShowText(kText[gScenePage]);
	switch (gScenePage)
	{
		case 0:														// Otto at the window
			PlaceOtto(otto, CX + 330, VAULT_Z + 420, -.9f);
			gShuttle = MakePiece(SONSHIP_ObjType_Shuttle, glass.x, 0, glass.z, 0, 1, STATUS_BIT_NOLIGHTING);
			gShuttle->Timer = 0;
			PlaceShuttle(0);
			CutTo((OGLPoint3D) {CX + 60, 300, VAULT_Z + 960}, (OGLPoint3D) {glass.x - 60, 400, glass.z});
			PlayEffect_Parms(EFFECT_FLARESHOOT, FULL_CHANNEL_VOLUME, FULL_CHANNEL_VOLUME, NORMAL_CHANNEL_RATE / 2);
			break;
		case 1:														// through the glass
			CutTo((OGLPoint3D) {glass.x - cosf(a) * 700, 340, glass.z - sinf(a) * 700}, (OGLPoint3D) {glass.x, 340, glass.z});
			break;
		case 2:														// the combination
		{
			float b = -78.4f * (PI / 180.0f);
			OGLPoint3D board = {CX + cosf(b) * RING_OUTER, 340, RING_Z + sinf(b) * RING_OUTER};
			CutTo((OGLPoint3D) {board.x - 120, 340, board.z + 660}, board);
			break;
		}
		case 3:														// the ring
			CutTo((OGLPoint3D) {CX + 700, 760, VAULT_Z + 260}, (OGLPoint3D) {CX + 1950, 60, VAULT_Z + 1200});
			break;
	}
}


/******************* THE CONTROL ROOM OPENS *********************/

static void MoveVaultScene(ObjNode* otto)
{
	HoldOtto(otto, CX, RING_Z);
	RaiseLeaf(gVaultLeaf, (gSceneClock - .5f) / 1.5f);
	if (gSceneClock > 3.0f)
	{
		EndScene(otto);
		DisplayHelpMessage(HELP_MESSAGE_DIALOPEN, 6.0f, true);
	}
}


/******************* THE SHIP IS HIS *********************/

static void MoveFinale(ObjNode* otto)
{
	static const LocStrID kText[] = {STR_SHIP_FINALE_1, STR_SHIP_FINALE_2};

	if (gScenePage < 0)												// he walks to the wheel in the dark
	{
		HoldOtto(otto, CX, WHEEL_Z);
		if (gGammaFadeFrac > 0.0f)
			return;
		DeleteObject(gFader);
		gFader = nil;
		StopAllEffectChannels();
		MakeFadeEvent(true, 2.0f);
		PlaceOtto(otto, CX, WHEEL_Z + 175.0f, 0);
		gScenePage = 0;
		gSceneClock = 0;
		ShowText(kText[0]);
		CutTo((OGLPoint3D) {CX + 270, 330, CTRL_Z - 190}, (OGLPoint3D) {CX - 60, 230, CTRL_Z - 1200});
		return;
	}

	HoldOtto(otto, CX, WHEEL_Z);

			/* THE SHIP TURNS TOWARDS THE PLANET */

	gWheel->Rot.z = 1.6f * sinf(gSceneClock * .9f);
	UpdateObjectTransforms(gWheel);
	MO_Geometry_OffserUVs(MODEL_GROUP_LEVELSPECIFIC, SONSHIP_ObjType_View, 0, gFramesPerSecondFrac * .006f, 0);
	gSceneCameraFrom.z -= gFramesPerSecondFrac * 14.0f;

	if (gFader)
	{
		if (gGammaFadeFrac <= 0.0f)
		{
			gScene = SCENE_OVER;
			gLevelCompleted = true;									// then the movie: DoShipReturn
			gLevelCompletedCoolDownTimer = 0;
		}
		return;
	}

	if (!PageIsOver(8.0f))
		return;
	if (++gScenePage < (int) SDL_arraysize(kText))
	{
		gSceneClock = 0;
		ShowText(kText[gScenePage]);
		PlayEffect_Parms(EFFECT_SERVO, FULL_CHANNEL_VOLUME, FULL_CHANNEL_VOLUME, NORMAL_CHANNEL_RATE / 2);
	}
	else
	{
		HideText();
		gFader = MakeFadeEvent(false, 1.5f);
	}
}


#pragma mark - Camera

/******************* KEEP THE CAMERA INSIDE *********************/
//
// Every room has a space where the camera can be. It goes to the best point of these spaces which can be reached
// going straight from Otto without leaving them, so there is never a wall in between.
//

typedef struct
{
	Boolean	round;
	float	centreZ;												// round ones
	float	a, b;													// radii, or z range
	float	half;
	float	y0, y1;
}CameraSpace;

static OGLPoint3D ClampToSpace(const CameraSpace* s, OGLPoint3D p)
{
	p.y = ClampFloat(p.y, s->y0, s->y1);
	if (s->round)
	{
		float dx = p.x - CX, dz = p.z - s->centreZ;
		float d = SDL_max(sqrtf(dx * dx + dz * dz), 1.0f);
		float k = ClampFloat(d, s->a, s->b) / d;
		p.x = CX + dx * k;
		p.z = s->centreZ + dz * k;
	}
	else
	{
		p.x = ClampFloat(p.x, CX - s->half, CX + s->half);
		p.z = ClampFloat(p.z, s->a, s->b);
	}
	return p;
}

static OGLPoint3D NearestInSpaces(const CameraSpace* spaces, int n, OGLPoint3D p, float* dist)
{
	OGLPoint3D best = p;
	*dist = 1e9f;
	for (int i = 0; i < n; i++)
	{
		OGLPoint3D q = ClampToSpace(&spaces[i], p);
		float d = OGLPoint3D_Distance(&p, &q);
		if (d < *dist)
		{
			*dist = d;
			best = q;
		}
	}
	return best;
}

void KeepCameraInSonShip(OGLPoint3D* from)
{
	static const CameraSpace kChamber	= {true, ROOM_Z, 0, ROOM_RADIUS - 150.0f, 0, ROOM_Y + 60.0f, ROOM_Y + 800.0f};
	static const CameraSpace kPassage	= {false, 0, LEDGE_Z - 80.0f, ROOM_DOOR_Z + 200.0f, 190, ROOM_Y + 60.0f, ROOM_Y + 580.0f};
	static const CameraSpace kShaft		= {false, 0, SHAFT_Z - 40.0f, LEDGE_Z - 60.0f, HALF_WIDTH - 130.0f, 60, 1400};
	static const CameraSpace kHall		= {false, 0, HALL_Z + 60.0f, SHAFT_Z + 20.0f, BOOTH_X - 170.0f, 60, 800};
	static const CameraSpace kTunnel	= {false, 0, RING_Z + RING_OUTER - 250.0f, HALL_Z + 200.0f, 190, 60, 570};
	static const CameraSpace kRing		= {true, RING_Z, RING_INNER + 130.0f, RING_OUTER - 150.0f, 0, 60, 860};
	static const CameraSpace kVault		= {false, 0, CTRL_Z + CTRL_RADIUS - 250.0f, VAULT_Z + 200.0f, 190, 60, 570};
	static const CameraSpace kControl	= {true, CTRL_Z, 0, CTRL_RADIUS - 160.0f, 0, 60, 780};

	CameraSpace	spaces[8];
	int			n = 0;
	const OGLPoint3D* old = &gGameViewInfoPtr->cameraPlacement.cameraLocation;
	OGLPoint3D	otto = {gPlayerInfo.coord.x, gPlayerInfo.coord.y + 90.0f, gPlayerInfo.coord.z};
	float		off;

	if (!gRoomLeaf)
		return;

	if (gPlayerInfo.coord.y > ROOM_Y - 60.0f || gPlayerInfo.coord.z > ROOM_DOOR_Z)
	{
		spaces[n++] = kChamber;
		if (IsOpen(gRoomLeaf))
			spaces[n++] = kPassage;
	}
	spaces[n++] = kShaft;
	spaces[n++] = kHall;
	spaces[n++] = kTunnel;
	spaces[n++] = kRing;
	if (IsOpen(gVaultLeaf))
	{
		spaces[n++] = kVault;
		spaces[n++] = kControl;
	}

			/* TRY THE NEAREST POINT OF EACH SPACE */

	OGLPoint3D start = NearestInSpaces(spaces, n, otto, &off), best = start;
	float bestScore = 1e9f;

	for (int i = 0; i < n; i++)
	{
		OGLPoint3D to = ClampToSpace(&spaces[i], *from), at = start;
		float length = OGLPoint3D_Distance(&start, &to);
		if (length > 2500.0f)
			continue;

		int steps = 1 + (int) (length / 30.0f);						// go there from Otto
		for (int j = 1; j <= steps; j++)
		{
			float t = (float) j / steps;
			OGLPoint3D p = {start.x + (to.x - start.x) * t, start.y + (to.y - start.y) * t, start.z + (to.z - start.z) * t};
			NearestInSpaces(spaces, n, p, &off);
			if (off > 25.0f)
				break;
			at = p;
		}

		float score = OGLPoint3D_Distance(&at, from) + 1.5f * SDL_max(300.0f - OGLPoint3D_Distance(&at, &otto), 0.0f);
		if (score < bestScore)
		{
			bestScore = score;
			best = at;
		}
	}

			/* TOO CLOSE TO HIM: LOOK FROM ABOVE */

	float close = CalcDistance(best.x, best.z, otto.x, otto.z);
	if (close < 260.0f)
	{
		best.y += (260.0f - close) * 1.1f;
		best = NearestInSpaces(spaces, n, best, &off);
	}

			/* DON'T JUMP THERE */

	OGLVector3D v = {best.x - old->x, best.y - old->y, best.z - old->z};
	float d = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z), most = 2600.0f * gFramesPerSecondFrac;
	float k = d > most && d < 1500.0f ? most / d : 1.0f;
	*from = (OGLPoint3D) {old->x + v.x * k, old->y + v.y * k, old->z + v.z * k};
}


/******************* KEEP OTTO UNDER THE CEILINGS *********************/

static void KeepOttoInside(ObjNode* otto)
{
	float z = otto->Coord.z, top;

	if (z > ROOM_DOOR_Z)
		top = ROOM_Y + 820.0f;
	else if (z > LEDGE_Z)
		top = ROOM_Y + 400.0f;
	else if (z > SHAFT_Z)
		top = 1200.0f;
	else if (z > HALL_Z)
		top = 620.0f;
	else if (IsInRing(otto->Coord.x, z))
		top = 590.0f;
	else if (z < CTRL_Z + CTRL_RADIUS - DOOR_FRONT)
		top = 760.0f;
	else
		top = 400.0f;

	if (otto->Coord.y > top)
	{
		otto->Coord.y = gPlayerInfo.coord.y = top;
		otto->Delta.y = SDL_min(otto->Delta.y, 0.0f);
		UpdateObjectTransforms(otto);
	}
}


#pragma mark -

/******************* INIT & UPDATE *********************/

void InitSonShip(void)
{
	gScene = SCENE_NONE;
	gArrived = gSawBooths = gMechanicsAwake = false;
	gHole = gTransportBeam = gEye = gRoomLeaf = gVaultLeaf = gIntruder = gShuttle = gWheel = gFader = nil;
	SDL_memset(gSceneText, 0, sizeof(gSceneText));
	gDial = DIAL_UNKNOWN;
	gDialStep = gMistakes = 0;
	gLastPad = SECTOR_IN;
	gBoothTimer = gVictoryTimer = 0;
	gMechanicsLeft = NUM_MECHANICS;
	ChooseCombination();
}

void UpdateSonShip(void)
{
	ObjNode* otto = gPlayerInfo.objNode;

	if (!gHole)
		MakeShip();

	MO_Geometry_OffserUVs(MODEL_GROUP_LEVELSPECIFIC, SONSHIP_ObjType_Beam, 0, gFramesPerSecondFrac * .1f, gFramesPerSecondFrac * -.9f);

	if (!otto || !otto->Skeleton)
		return;

	if (!gArrived)
	{
		gArrived = true;
		StartArrival(otto);
	}

	gSceneClock += gFramesPerSecondFrac;
	switch (gScene)
	{
		case SCENE_ARRIVAL:		MoveArrival(otto);			return;
		case SCENE_INTRUDER:	MoveIntruderScene(otto);	return;
		case SCENE_ESCAPE:		MoveEscape(otto);			return;
		case SCENE_VAULT:		MoveVaultScene(otto);		return;
		case SCENE_FINALE:		MoveFinale(otto);			return;
		case SCENE_OVER:									return;
	}

	KeepOttoInside(otto);
	gBoothTimer -= gFramesPerSecondFrac;

			/* THE EYE ON THE CEILING FOLLOWS HIM */

	float dx = otto->Coord.x - CX, dz = otto->Coord.z - ROOM_Z;
	if (dz > -ROOM_RADIUS)
	{
		gEye->Rot.x += (dz * -.00022f - gEye->Rot.x) * SDL_min(gFramesPerSecondFrac * 2.0f, 1.0f);
		gEye->Rot.z += (dx * .00022f - gEye->Rot.z) * SDL_min(gFramesPerSecondFrac * 2.0f, 1.0f);
		UpdateObjectTransforms(gEye);
	}

	if (gPlayerIsDead)
		return;

	Boolean onGround = (otto->StatusBits & STATUS_BIT_ONGROUND) != 0;

	if (!gSawBooths && onGround && otto->Coord.y < ROOM_Y * .5f && otto->Coord.z < LEDGE_Z)
	{
		gSawBooths = true;
		DisplayHelpMessage(HELP_MESSAGE_CABINS, 7.0f, true);
	}

			/* AT THE DOOR OF THE CONTROL ROOM */

	if (gDial == DIAL_UNKNOWN && onGround && fabsf(dx) < 700.0f && otto->Coord.z < VAULT_Z + 620.0f)
	{
		StartScene(SCENE_ESCAPE, otto);
		SetPlayerStandAnim(otto, 6);
		return;
	}
	UpdateDial(otto);
	if (gScene != SCENE_NONE)
	{
		SetPlayerStandAnim(otto, 6);
		return;
	}

			/* THE MECHANICS */

	if (gMechanicsAwake && gMechanicsLeft == NUM_MECHANICS)
	{
		if (!gHelpMessageDisabled[HELP_MESSAGE_MECHANICS])
			DisplayHelpMessage(HELP_MESSAGE_MECHANICS, 5.0f, true);
		DisableHelpType(HELP_MESSAGE_MECHANICS);
	}

	if (gMechanicsLeft == 0 && onGround)
	{
		gVictoryTimer += gFramesPerSecondFrac;
		if (gVictoryTimer > 2.2f)
		{
			StartScene(SCENE_FINALE, otto);
			gSceneCamera = false;									// until it's dark
			SetPlayerStandAnim(otto, 6);
			gFader = MakeFadeEvent(false, 2.0f);
		}
	}
}
