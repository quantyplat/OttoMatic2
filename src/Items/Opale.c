// OPALE: THE ENDLESS MAZE
// The maze and its landmarks, the laboratory with the twenty brain aliens, the message of the Son of the Giant Brain, and
// the beam that takes Otto to his ship.
// The level is laid out by tools/make_opale.py, after the plan in tools/opale_plan.py. The human at the entrance uses the
// conversations of Rubina.c. This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"

#define	PX(p)				((p) * MAP2UNIT_VALUE)			// map pixels to world units

		/* THE PLAN: same numbers as in tools/opale_plan.py */

#define	CENTRE_X			PX(1024)						// everything in the laboratory is symmetrical
#define	GATE_Z				PX(1766)						// way into the maze
#define	LAB_DOOR_Z			PX(428)
#define	BARRIER_Z			PX(199)
#define	BARRIER_HALF_WIDTH	PX(40)
#define	VESTIBULE_Z			PX(478)							// the door opens when he gets here
#define	LAB_SOUTH			PX(492)
#define	LAB_NORTH			PX(196)
#define	LAB_CEILING			830.0f
#define	SCREEN_X			PX(118)

		/* BRAIN ALIENS */

#define	NUM_LAB_ALIENS		20

static const float kAlienSpots[NUM_LAB_ALIENS / 2][2] =		// map pixels, from the middle; each one has a twin on the other side
{
	{40, 246}, {76, 262}, {58, 330}, {128, 344},							// hall
	{262, 362}, {338, 366}, {286, 404},										// front rooms
	{262, 236}, {338, 246}, {300, 284},										// back rooms
};

#define	SCENE_TIME			4.6f

enum	// parm[0] of map item 116
{
	KIND_TALKER, KIND_METRONOME, KIND_BLOCKS, KIND_CHEESE, KIND_HOURGLASS, KIND_CRYSTAL, KIND_PEARL, KIND_TABLE, KIND_JAR, KIND_CONSOLE
};

		/* THE ENDING */

#define	SCREEN_Z			PX(209)
#define	SCREEN_SCALE		1.08f							// (the top is just under the ceiling)
#define	PAD_Z				PX(118)							// the ship stops above the middle of the yard
#define	SHIP_SCALE			8.0f							// see ship() in tools/son_models.py: radius 100, hatch at -25
#define	SHIP_HEIGHT			1700.0f
#define	SHIP_FAR			9000.0f
#define	HATCH_HEIGHT		(SHIP_HEIGHT - 25.0f * SHIP_SCALE)
#define	BEAM_RADIUS			230.0f
#define	LETTERS_PER_SECOND	42.0f

enum
{
	LAB_CLOSED, LAB_SCENE, LAB_FIGHT,
	LAB_ALARM,					// the last alien is dead, a computer calls
	LAB_MESSAGE,				// Otto reads
	LAB_ARRIVAL,				// the ship comes down
	LAB_CLEARED,				// the way out is open
	LAB_BEAM,					// Otto goes up
	LAB_LEAVE					// and the ship goes away
};

enum { SHOT_WIDE, SHOT_SCREEN, SHOT_OTTO };

static const struct { LocStrID text; Byte picture, shot; } kMessage[] =
{
	{STR_SON_1,		OPALE_ObjType_Incoming,	SHOT_WIDE},
	{STR_SON_2,		OPALE_ObjType_Son,		SHOT_SCREEN},
	{STR_SON_3,		OPALE_ObjType_Creature,	SHOT_SCREEN},
	{STR_SON_4,		OPALE_ObjType_SonsShip,	SHOT_SCREEN},
	{STR_SON_5,		OPALE_ObjType_Son,		SHOT_SCREEN},
	{STR_SON_OTTO,	OPALE_ObjType_Incoming,	SHOT_OTTO},
};

#define	AlienNum			Special[0]						// (the squad of Zaffira uses the same one)

static int			gLabMode;
static float		gLabClock;
static ObjNode*		gLabDoor;
static ObjNode*		gLabBarrier;
static ObjNode*		gLabAliens[NUM_LAB_ALIENS];
static Boolean		gAlienSees[NUM_LAB_ALIENS];
static int			gAliensLeft;
static int			gAlienToCheck;
static ObjNode*		gAlienCounter;

static ObjNode*		gPicture;						// on the big screen
static ObjNode*		gMessageObjects[3];				// panel, text, hint
static ObjNode*		gFader;
static int			gPage;							// -1 = fading to the scene
static char			gPageText[600];
static float		gTypedLetters;
static int			gShownLetters, gNumLetters;
static float		gPageTimer;
static ObjNode*		gSonShip;
static ObjNode*		gShipBeam;
static float		gShipHeight;


/******************* HELPERS *********************/

static ObjNode* MakePiece(int type, float x, float y, float z, float scale, float rot, int slot, uint32_t flags, void (*moveCall)(ObjNode*))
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

static void MakeSolid(ObjNode* obj, float halfX, float halfZ, float height)
{
	obj->CType = CTYPE_MISC;
	obj->CBits = CBITS_ALLSOLID;
	SetObjectCollisionBounds(obj, height, -50, -halfX, halfX, halfZ, -halfZ);
}


#pragma mark - Aliens

/******************* COUNTER ON THE SCREEN *********************/

static void UpdateAlienCounter(void)
{
	if (gLabMode != LAB_FIGHT)
	{
		if (gAlienCounter)
			DeleteObject(gAlienCounter);
		gAlienCounter = nil;
		return;
	}

	char text[128];
	SDL_snprintf(text, sizeof(text), "%s %d", Localize(STR_ALIENS_LEFT), gAliensLeft);

	if (gAlienCounter)
	{
		TextMesh_Update(text, kTextMeshAlignCenter, gAlienCounter);
		return;
	}
	NewObjectDefinitionType def = { .coord = {0, -146, 0}, .scale = .55f, .slot = SPRITE_SLOT + 11 };
	gAlienCounter = TextMesh_New(text, kTextMeshAlignCenter, &def);
	gAlienCounter->ColorFilter = (OGLColorRGBA) {1, .9f, .55f, 1};
}


/******************* WHO CAN SEE OTTO *********************/
//
// They chase him only if there is no wall in between: those in the other rooms stay there, and have to be found.
//

Boolean CanOpaleAlienSeeOtto(const ObjNode* alien)
{
	return gLabMode == LAB_FIGHT && gAlienSees[alien->AlienNum];
}

static void LookForOtto(void)
{
	for (int i = 0; i < 4; i++)									// a few at a time
	{
		gAlienToCheck = (gAlienToCheck + 1) % NUM_LAB_ALIENS;

		const ObjNode* alien = gLabAliens[gAlienToCheck];
		if (!alien)
			continue;

		OGLPoint3D a = alien->Coord, b = gPlayerInfo.coord, where;
		Boolean overTop;
		float topY;
		a.y = b.y = GetTerrainY(a.x, a.z) + 100.0f;
		gAlienSees[gAlienToCheck] = !SeeIfLineSegmentHitsFence(&a, &b, &where, &overTop, &topY);
	}
}


/******************* ALIEN DIED *********************/

void OpaleAlienDied(ObjNode* alien)
{
	int i = alien->AlienNum;

	if (i < 0 || i >= NUM_LAB_ALIENS || gLabAliens[i] != alien)	// already counted
		return;

	gLabAliens[i] = nil;
	gAliensLeft--;

	if (gAliensLeft == 0)
	{
		gLabMode = LAB_ALARM;
		gLabClock = 0;
	}
	UpdateAlienCounter();
}

static void MakeLabAliens(void)
{
	for (int i = 0; i < NUM_LAB_ALIENS; i++)
	{
		const float* spot = kAlienSpots[i / 2];
		float x = CENTRE_X + (i & 1 ? 1 : -1) * PX(spot[0]), z = PX(spot[1]);

		ObjNode* alien = gLabAliens[i] = MakeBrainAlien(x, z);
		alien->AlienNum = i;
		alien->Rot.y = CalcYAngleFromPointToPoint(0, x, z, CENTRE_X, LAB_DOOR_Z);
		UpdateObjectTransforms(alien);
		gAlienSees[i] = false;
	}
	gAliensLeft = NUM_LAB_ALIENS;
}


#pragma mark - Laboratory

/******************* DOOR *********************/
//
// It opens when Otto gets there, and the camera goes in to have a look before him.
//

static void StartLabScene(ObjNode* door)
{
	ObjNode* otto = gPlayerInfo.objNode;

	gLabMode = LAB_SCENE;
	gLabClock = 0;
	gHideInfobar = true;
	gSceneCamera = true;
	otto->StatusBits |= STATUS_BIT_NOMOVE;
	SetPlayerStandAnim(otto, 6);
	MyFlushEvents();
	MakeLabAliens();

			/* IF HE DIES, HE TRIES AGAIN FROM HERE */

	gBestCheckpointNum = 99;
	gBestCheckpointCoord = (OGLPoint2D) {CENTRE_X, PX(484)};
	gBestCheckpointAim = 0;

	gSceneCameraFrom = (OGLPoint3D) {CENTRE_X, door->InitCoord.y + 430.0f, PX(480)};
	gSceneCameraTo = (OGLPoint3D) {CENTRE_X, door->InitCoord.y + 260.0f, PX(330)};
	PlayEffect_Parms3D(EFFECT_DOORCLANKOPEN, &door->Coord, NORMAL_CHANNEL_RATE, 2.0f);
}

static void MoveOpaleDoor(ObjNode* door)
{
	float fps = gFramesPerSecondFrac;
	ObjNode* otto = gPlayerInfo.objNode;

	if (!otto || !otto->Skeleton)
		return;

	gLabClock += fps;

	switch (gLabMode)
	{
		case LAB_CLOSED:
			if (gPlayerHasLanded && !gPlayerIsDead && !gSceneCamera && (otto->StatusBits & STATUS_BIT_ONGROUND) && !(otto->StatusBits & STATUS_BIT_NOMOVE)
				&& otto->Coord.z < VESTIBULE_Z && otto->Coord.z > LAB_DOOR_Z)
				StartLabScene(door);
			return;

		case LAB_SCENE:
			GetObjectInfo(otto);
			gDelta = (OGLVector3D) {0, 0, 0};
			TurnObjectTowardTarget(otto, &gCoord, CENTRE_X, LAB_DOOR_Z - 600.0f, 6, false);
			gPlayerInfo.invincibilityTimer = 1.5f;
			UpdatePlayer_Robot(otto);

			if (gLabClock > 1.1f)								// through the door, over the heads
			{
				float t = ClampFloat((gLabClock - 1.1f) / 2.6f, 0, 1);
				gSceneCameraFrom = (OGLPoint3D) {CENTRE_X, door->InitCoord.y + 430.0f + 170.0f * t, LerpFloat(PX(470), PX(395), t)};
				gSceneCameraTo = (OGLPoint3D) {CENTRE_X + sinf(t * PI2) * 900.0f, door->InitCoord.y + 120.0f, PX(290)};
			}
			if (gLabClock > SCENE_TIME)
			{
				gLabMode = LAB_FIGHT;
				gHideInfobar = false;
				gSceneCamera = false;
				otto->StatusBits &= ~STATUS_BIT_NOMOVE;
				MyFlushEvents();
				InitCamera();
				DisplayHelpMessage(HELP_MESSAGE_LABALIENS, 9.0f, true);
				UpdateAlienCounter();
				PlaySong(SONG_BRAINBOSS, 0);
			}
			break;
	}

	if (door->Coord.y < door->InitCoord.y + 720.0f)
	{
		door->Coord.y += fps * 620.0f;
		if (door->Coord.y >= door->InitCoord.y + 720.0f)
		{
			door->CType = 0;
			door->StatusBits |= STATUS_BIT_HIDDEN;
		}
		UpdateObjectTransforms(door);
	}
}


/******************* BARRIER *********************/
//
// Between the hall and the yard. It goes out when the ship is there.
//

static void MoveBarrier(ObjNode* barrier)
{
	if (gLabMode >= LAB_CLEARED)
	{
		barrier->ColorFilter.a -= gFramesPerSecondFrac / 1.5f;
		if (barrier->ColorFilter.a <= 0.0f)
		{
			gLabBarrier = nil;
			DeleteObject(barrier);
			return;
		}
		if (barrier->ColorFilter.a < .4f)
			barrier->CType = 0;
	}
	else
		barrier->ColorFilter.a = .85f + .15f * sinf(gLabClock * 3.0f);
}


/******************* BUILD EVERYTHING *********************/
//
// Made once, in the first frame: always there, however far Otto is.
//

static void MoveBrainOnRoof(ObjNode* brain)					// it throbs
{
	brain->Timer += gFramesPerSecondFrac;
	float s = 58.0f * (1.0f + .018f * powf(.5f + .5f * sinf(brain->Timer * 2.4f), 3));
	brain->Scale = (OGLVector3D) {s, s, s};
	UpdateObjectTransforms(brain);
}

static void MakeBuildings(void)
{
	const uint32_t fixed = STATUS_BIT_DONTCULL;
	const uint32_t light = STATUS_BIT_DONTCULL | STATUS_BIT_GLOW | STATUS_BIT_NOLIGHTING | STATUS_BIT_NOZWRITES | STATUS_BIT_KEEPBACKFACES | STATUS_BIT_NOFOG;
	float y = GetTerrainY(CENTRE_X, LAB_DOOR_Z);

	MakePiece(OPALE_ObjType_Maze, 0, 0, 0, 1, 0, 60, fixed, nil);			// these are already in world coordinates
	MakePiece(OPALE_ObjType_Lab, 0, 0, 0, 1, 0, 60, fixed, nil);
	MakePiece(OPALE_ObjType_Ceiling, 0, 0, 0, 1, 0, 60, fixed | STATUS_BIT_NOLIGHTING, nil);
	MakePiece(OPALE_ObjType_Shell, 0, 0, 0, 1, 0, 60, fixed, nil);
	MakePiece(OPALE_ObjType_Arch, CENTRE_X, y, GATE_Z, 1, 0, 60, fixed, nil);

	ObjNode* brain = MakePiece(OPALE_ObjType_Brain, CENTRE_X, y + 1180.0f, PX(400), 58, PI/2, 61, fixed, MoveBrainOnRoof);
	ObjNode* beam = brain->ChainNode = MakePiece(OPALE_ObjType_Beam, CENTRE_X, brain->Coord.y + 2200.0f, brain->Coord.z, 3, 0, SLOT_OF_DUMB + 30, light, nil);
	beam->Scale.y = 120.0f;
	beam->ColorFilter = (OGLColorRGBA) {1, .55f, .85f, .8f};
	UpdateObjectTransforms(beam);

	for (int s = -1; s <= 1; s += 2)
		MakePiece(OPALE_ObjType_Screen, CENTRE_X + s * SCREEN_X, y, SCREEN_Z, SCREEN_SCALE, 0, 62, STATUS_BIT_NOLIGHTING, nil);

	gLabDoor = MakePiece(OPALE_ObjType_Door, CENTRE_X, y, LAB_DOOR_Z, 1, 0, 64, 0, MoveOpaleDoor);
	MakeSolid(gLabDoor, 560, 60, 800);
	gLabDoor->CType |= CTYPE_BLOCKRAYS;

	gLabBarrier = MakePiece(OPALE_ObjType_Barrier, CENTRE_X, y, BARRIER_Z, 1, 0, 65,
			STATUS_BIT_GLOW | STATUS_BIT_NOLIGHTING | STATUS_BIT_NOZWRITES | STATUS_BIT_KEEPBACKFACES | STATUS_BIT_NOFOG, MoveBarrier);
	MakeSolid(gLabBarrier, BARRIER_HALF_WIDTH, 70, 2000);
}


#pragma mark - The message

/******************* HELPERS *********************/

static void CutTo(OGLPoint3D from, OGLPoint3D to)				// the camera doesn't glide
{
	gSceneCameraFrom = from;
	gSceneCameraTo = to;
	OGL_UpdateCameraFromTo(&from, &to);
}

static void ShowPicture(int type)
{
	if (gPicture)
		DeleteObject(gPicture);
	gPicture = MakePiece(type, CENTRE_X + SCREEN_X, GetTerrainY(CENTRE_X, SCREEN_Z), SCREEN_Z, SCREEN_SCALE, 0, 63, STATUS_BIT_NOLIGHTING | STATUS_BIT_DONTCULL, nil);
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
	UpdateObjectTransforms(otto);
	UpdateRobotHands(otto);
}

static void TalkBeep(void)
{
	PlayEffect_Parms(EFFECT_MENUCHANGE, FULL_CHANNEL_VOLUME, FULL_CHANNEL_VOLUME, NORMAL_CHANNEL_RATE * 3 / 2);
}


/******************* THE TEXT UNDER THE SCREEN *********************/

static void DrawMessagePanel(ObjNode* theNode)
{
	(void) theNode;
	float a = SDL_min(gPageTimer * 4.0f, 1.0f);

	OGL_PushState();
	SetInfobarSpriteState(true);
	glDisable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	for (int i = 0; i < 2; i++)
	{
		float g = i ? 0.0f : 3.0f;
		if (i)
			SetColor4f(.05f, .02f, .11f, .86f * a);
		else
			SetColor4f(.66f, .36f, 1, .85f * a);
		glBegin(GL_QUADS);
		glVertex3f(-300 - g, 104 - g, 0);	glVertex3f(300 + g, 104 - g, 0);	glVertex3f(300 + g, 220 + g, 0);	glVertex3f(-300 - g, 220 + g, 0);
		glEnd();
	}
	SetColor4f(1, 1, 1, 1);
	OGL_PopState();
}

static void ClosePage(void)
{
	for (int i = 0; i < (int) SDL_arraysize(gMessageObjects); i++)
	{
		if (gMessageObjects[i])
			DeleteObject(gMessageObjects[i]);
		gMessageObjects[i] = nil;
	}
}

static void OpenPage(void)
{
	float y = GetTerrainY(CENTRE_X, SCREEN_Z), x = CENTRE_X + SCREEN_X;

	ClosePage();
	gPageTimer = gTypedLetters = 0;
	gShownLetters = -1;

	NewObjectDefinitionType panel = { .genre = CUSTOM_GENRE, .slot = SPRITE_SLOT + 10, .scale = 1 };
	gMessageObjects[0] = MakeNewObject(&panel);
	gMessageObjects[0]->CustomDrawFunction = DrawMessagePanel;

	NewObjectDefinitionType def = { .coord = {-284, 124, 0}, .scale = .75f, .slot = SPRITE_SLOT + 11 };
	gPageText[0] = '\0';
	WrapText(Localize(kMessage[gPage].text), 568.0f / (.5f * def.scale), gPageText, sizeof(gPageText));
	gMessageObjects[1] = TextMesh_New("", kTextMeshAlignLeft, &def);
	if (kMessage[gPage].shot != SHOT_OTTO)
		gMessageObjects[1]->ColorFilter = (OGLColorRGBA) {.82f, 1, .92f, 1};
	gNumLetters = 0;
	for (const char* c = gPageText; *c; c++)
		gNumLetters += (*c & 0xC0) != 0x80;

	def.coord = (OGLPoint3D) {0, 208, 0};
	def.scale = .5f;
	gMessageObjects[2] = TextMesh_New(Localize(STR_STORY_CONTINUE), kTextMeshAlignCenter, &def);
	gMessageObjects[2]->ColorFilter.a = 0;

	ShowPicture(kMessage[gPage].picture);
	TalkBeep();

	switch (kMessage[gPage].shot)
	{
		case SHOT_WIDE:											// Otto in front of the computer
			CutTo((OGLPoint3D) {x - 520, y + 430, SCREEN_Z + 1130}, (OGLPoint3D) {x + 60, y + 205, SCREEN_Z + 60});
			gSceneCameraFrom.x += 170;
			gSceneCameraFrom.z -= 130;
			break;

		case SHOT_SCREEN:
			CutTo((OGLPoint3D) {x, y + 400, SCREEN_Z + 690}, (OGLPoint3D) {x, y + 392, SCREEN_Z});
			gSceneCameraFrom.z -= 50;
			break;

		case SHOT_OTTO:
			CutTo((OGLPoint3D) {x + 250, y + 290, SCREEN_Z + 70}, (OGLPoint3D) {x - 20, y + 110, SCREEN_Z + 430});
			break;
	}
}

static void TypeText(void)
{
	static char typed[sizeof(gPageText) + 4];

	gTypedLetters = SDL_min(gTypedLetters + gFramesPerSecondFrac * LETTERS_PER_SECOND, (float) gNumLetters);
	int letters = (int) gTypedLetters;
	if (letters == gShownLetters)
		return;

	if (letters / 3 != gShownLetters / 3 && letters < gNumLetters)
		PlayEffect_Parms(EFFECT_WEAPONCLICK, FULL_CHANNEL_VOLUME / 4, FULL_CHANNEL_VOLUME / 4, NORMAL_CHANNEL_RATE * 3 / 2 + (MyRandomLong() & 0x3fff));
	gShownLetters = letters;

	int n = 0;
	for (int i = 0; gPageText[n]; n++)							// (accented letters take two bytes)
		if ((gPageText[n] & 0xC0) != 0x80 && ++i > letters)
			break;
	SDL_memcpy(typed, gPageText, n);
	SDL_strlcpy(typed + n, letters < gNumLetters ? "_" : "", 4);
	TextMesh_Update(typed, kTextMeshAlignLeft, gMessageObjects[1]);
}


/******************* OTTO READS IT *********************/

static void StartMessage(ObjNode* otto)
{
	gLabMode = LAB_MESSAGE;
	gLabClock = 0;
	gPage = -1;
	gHideInfobar = true;
	otto->StatusBits |= STATUS_BIT_NOMOVE;
	SetPlayerStandAnim(otto, 6);
	gFader = MakeFadeEvent(false, 2.5f);
}

static void MoveMessage(ObjNode* otto)
{
	float x = CENTRE_X + SCREEN_X;

	HoldOtto(otto, x, gPage < 0 ? otto->Coord.z - 500.0f : SCREEN_Z);

	if (gPage < 0)												// he walks to the computer in the dark
	{
		if (gGammaFadeFrac > 0.0f)
			return;
		DeleteObject(gFader);
		gFader = nil;
		MakeFadeEvent(true, 2.0f);
		PlaceOtto(otto, x, SCREEN_Z + 430.0f, 0);
		gSceneCamera = true;
		gPage = 0;
		MyFlushEvents();
		OpenPage();
		return;
	}

	gPageTimer += gFramesPerSecondFrac;
	TypeText();
	Boolean done = gShownLetters >= gNumLetters;
	gMessageObjects[2]->ColorFilter.a = done ? .55f + .35f * sinf(gPageTimer * 4.0f) : 0.0f;

	if (gPageTimer < .4f || !(GetNewNeedState(kNeed_UIConfirm) || FlushMouseButtonPress(SDL_BUTTON_LEFT)))
		return;

	if (!done)													// the first press shows the whole page
	{
		gTypedLetters = gNumLetters;
		return;
	}

	if (++gPage < (int) SDL_arraysize(kMessage))
	{
		OpenPage();
		return;
	}

	ClosePage();
	gLabMode = LAB_ARRIVAL;
	gLabClock = 0;
}


#pragma mark - The ship

static void MoveSonShip(ObjNode* ship)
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

static void MoveShipBeam(ObjNode* beam)
{
	float goal = gLabMode == LAB_LEAVE ? 0.0f : .6f + .1f * sinf(gSonShip->Timer * 5.0f);

	beam->ColorFilter.a += (goal - beam->ColorFilter.a) * SDL_min(gFramesPerSecondFrac * 5.0f, 1.0f);
	beam->Scale.y = (gSonShip->Coord.y - beam->Coord.y - 25.0f * SHIP_SCALE) * .01f;
	UpdateObjectTransforms(beam);
}

static void ArriveShip(ObjNode* otto)
{
	float y = GetTerrainY(CENTRE_X, PAD_Z);
	float before = gLabClock - gFramesPerSecondFrac;

	HoldOtto(otto, CENTRE_X, PAD_Z);

	if (!gSonShip)
	{
		gShipHeight = SHIP_FAR;
		gSonShip = MakePiece(OPALE_ObjType_Ship, CENTRE_X, y, PAD_Z, SHIP_SCALE, 0, 64, STATUS_BIT_DONTCULL, MoveSonShip);
		CutTo((OGLPoint3D) {CENTRE_X + 4700, y + 2300, PAD_Z - 700}, (OGLPoint3D) {CENTRE_X, y + 2300, PAD_Z + 500});
	}

	float t = SDL_min(gLabClock / 3.0f, 1.0f);					// down
	gShipHeight = SHIP_HEIGHT + (SHIP_FAR - SHIP_HEIGHT) * (1.0f - t) * (1.0f - t);

	if (gLabClock > 3.6f && before <= 3.6f)						// from the yard
	{
		CutTo((OGLPoint3D) {CENTRE_X - 1250, y + 300, PX(182)}, (OGLPoint3D) {CENTRE_X, y + 1050, PAD_Z});
		gSceneCameraTo.y -= 350;
	}

	if (gLabClock > 4.4f && !gShipBeam)
	{
		gShipBeam = MakePiece(OPALE_ObjType_ShipBeam, CENTRE_X, y, PAD_Z, 2.2f, 0, SLOT_OF_DUMB + 30,
				STATUS_BIT_DONTCULL | STATUS_BIT_GLOW | STATUS_BIT_NOLIGHTING | STATUS_BIT_NOZWRITES | STATUS_BIT_KEEPBACKFACES | STATUS_BIT_NOFOG, MoveShipBeam);
		gShipBeam->ColorFilter = (OGLColorRGBA) {.6f, .9f, 1, 0};
		MoveShipBeam(gShipBeam);
		PlayEffect_Parms(EFFECT_TELEPORTHUMAN, FULL_CHANNEL_VOLUME, FULL_CHANNEL_VOLUME, NORMAL_CHANNEL_RATE / 2);
	}

	if (gLabClock < 6.8f)
		return;

			/* HIS TURN */

	gLabMode = LAB_CLEARED;
	gLabClock = 0;
	gSceneCamera = false;
	gHideInfobar = false;
	otto->StatusBits &= ~STATUS_BIT_NOMOVE;
	gBestCheckpointCoord = (OGLPoint2D) {CENTRE_X, PX(250)};
	MyFlushEvents();
	InitCamera();
	CutTo((OGLPoint3D) {otto->Coord.x + sinf(otto->Rot.y) * 700.0f, y + 330, otto->Coord.z + cosf(otto->Rot.y) * 700.0f}, otto->Coord);	// behind him: he looks at the way out
	PlayEffect_Parms(EFFECT_DOORCLANKOPEN, FULL_CHANNEL_VOLUME * 2, FULL_CHANNEL_VOLUME * 2, NORMAL_CHANNEL_RATE * 2 / 3);
	DisplayHelpMessage(HELP_MESSAGE_LABCLEARED, 9.0f, true);
	PlaySong(SONG_SAUCER, 0);
}


/******************* THE BEAM TAKES HIM *********************/

static void StartBeam(ObjNode* otto)
{
	float y = GetTerrainY(CENTRE_X, PAD_Z);

	gLabMode = LAB_BEAM;
	gLabClock = 0;
	gHideInfobar = true;
	gSceneCamera = true;
	otto->StatusBits |= STATUS_BIT_NOMOVE;
	MorphToSkeletonAnim(otto->Skeleton, PLAYER_ANIM_FALL, 4);
	gSceneCameraFrom = (OGLPoint3D) {CENTRE_X - 950, y + 260, PX(186)};
	PlayEffect_Parms(EFFECT_TELEPORTHUMAN, FULL_CHANNEL_VOLUME * 2, FULL_CHANNEL_VOLUME * 2, NORMAL_CHANNEL_RATE * 2 / 3);
}

static void RiseInBeam(ObjNode* otto)
{
	float fps = gFramesPerSecondFrac;
	float pull = SDL_min(fps * 3.0f, 1.0f);

	GetObjectInfo(otto);
	gDelta = (OGLVector3D) {0, 0, 0};
	gCoord.x += (CENTRE_X - gCoord.x) * pull;
	gCoord.z += (PAD_Z - gCoord.z) * pull;
	gCoord.y += SDL_min(gLabClock * 330.0f, 700.0f) * fps;
	otto->Rot.y += fps * (1.0f + gLabClock * 2.0f);
	gPlayerInfo.invincibilityTimer = 1.5f;
	gSceneCameraTo = (OGLPoint3D) {CENTRE_X, gCoord.y + 60.0f, PAD_Z};
	UpdatePlayer_Robot(otto);

	if (otto->Coord.y > gSonShip->Coord.y - 23.0f * SHIP_SCALE)	// he is in
	{
		HidePlayer(otto);
		gLabMode = LAB_LEAVE;
		gLabClock = 0;
		PlayEffect_Parms(EFFECT_HATCH, FULL_CHANNEL_VOLUME * 2, FULL_CHANNEL_VOLUME * 2, NORMAL_CHANNEL_RATE * 2 / 3);
	}
}

static void LeaveWithOtto(void)
{
	float t = SDL_max(gLabClock - .7f, 0.0f);

	gShipHeight += SDL_min(t * t * 2600.0f, 9000.0f) * gFramesPerSecondFrac;
	gSceneCameraTo = gSonShip->Coord;
	gPlayerInfo.invincibilityTimer = 1.5f;

	if (gLabClock > 3.4f && !gLevelCompleted)
	{
		gLevelCompleted = true;
		gLevelCompletedCoolDownTimer = 0;
	}
}


/******************* UPDATE THE ENDING *********************/

static void UpdateEnding(ObjNode* otto)
{
	Boolean free = !gPlayerIsDead && !gSceneCamera && !(otto->StatusBits & STATUS_BIT_NOMOVE);

	switch (gLabMode)
	{
		case LAB_ALARM:
			if (!gPicture)
				ShowPicture(OPALE_ObjType_Incoming);
			if ((int) (gLabClock * 2.0f) != (int) ((gLabClock - gFramesPerSecondFrac) * 2.0f))
				TalkBeep();
			if (gLabClock > 2.0f && free && (otto->StatusBits & STATUS_BIT_ONGROUND))
				StartMessage(otto);
			break;

		case LAB_MESSAGE:
			MoveMessage(otto);
			break;

		case LAB_ARRIVAL:
			ArriveShip(otto);
			break;

		case LAB_CLEARED:
			if (free && CalcDistance(otto->Coord.x, otto->Coord.z, CENTRE_X, PAD_Z) < BEAM_RADIUS)
				StartBeam(otto);
			break;

		case LAB_BEAM:
			RiseInBeam(otto);
			break;

		case LAB_LEAVE:
			LeaveWithOtto();
			break;
	}
}


#pragma mark - Items

/******************* METRONOME *********************/

static void MoveMetronome(ObjNode* body)
{
	ObjNode* arm = body->ChainNode;
	float before = body->Timer;

	body->Timer += gFramesPerSecondFrac * 2.6f;
	arm->Rot.z = sinf(body->Timer) * .42f;
	UpdateObjectTransforms(arm);

	if ((int) (before / PI) != (int) (body->Timer / PI) && CalcQuickDistance(body->Coord.x, body->Coord.z, gPlayerInfo.coord.x, gPlayerInfo.coord.z) < 3500.0f)
		PlayEffect_Parms3D(EFFECT_WEAPONCLICK, &body->Coord, NORMAL_CHANNEL_RATE / 2, 1.2f);
}


/******************* ADD OPALE ITEM *********************/
//
// parm[0] = KIND_*, parm[1] = scale * 10 (0 = 1), parm[2] = eighths of a turn. For the human: see AddTalkingHuman.
//

Boolean AddOpaleItem(TerrainItemEntryType* itemPtr, long x, long z)
{
	static const struct { Byte type; float halfX, halfZ, height; } kPieces[] =
	{
		[KIND_METRONOME]	= {OPALE_ObjType_Metronome,	285, 285, 900},
		[KIND_BLOCKS]		= {OPALE_ObjType_Blocks,	390, 330, 700},
		[KIND_CHEESE]		= {OPALE_ObjType_Cheese,	400, 400, 390},
		[KIND_HOURGLASS]	= {OPALE_ObjType_Hourglass,	250, 250, 920},
		[KIND_CRYSTAL]		= {OPALE_ObjType_Crystals,	60, 60, 200},
		[KIND_PEARL]		= {OPALE_ObjType_Pearl,		80, 80, 90},
		[KIND_TABLE]		= {OPALE_ObjType_Table,		130, 210, 130},
		[KIND_JAR]			= {OPALE_ObjType_Jar,		95, 95, 380},
		[KIND_CONSOLE]		= {OPALE_ObjType_Console,	130, 60, 240},
	};
	int kind = itemPtr->parm[0];

	if (kind == KIND_TALKER)
	{
		AddTalkingHuman(itemPtr, x, z);
		return true;
	}

	GAME_ASSERT_MESSAGE(kind < (int) SDL_arraysize(kPieces), "AddOpaleItem: bad kind");

	float scale = itemPtr->parm[1] ? itemPtr->parm[1] * .1f : 1.0f;
	float rot = itemPtr->parm[2] * PI/4;
	float y = GetTerrainY(x, z);

	ObjNode* obj = MakePiece(kPieces[kind].type, x, kind == KIND_PEARL ? y + 60.0f * scale : y, z, scale, rot, 66,
			kind == KIND_HOURGLASS || kind == KIND_JAR ? STATUS_BIT_KEEPBACKFACES : 0, kind == KIND_METRONOME ? MoveMetronome : nil);
	obj->TerrainItemPtr = itemPtr;

	float hx = kPieces[kind].halfX * scale, hz = kPieces[kind].halfZ * scale;
	float s = fabsf(sinf(rot)), c = fabsf(cosf(rot));
	MakeSolid(obj, hx * c + hz * s, hx * s + hz * c, kPieces[kind].height * scale);

	if (kind == KIND_METRONOME)
	{
		obj->ChainNode = MakePiece(OPALE_ObjType_Arm, x + sinf(rot) * 235.0f, y + 170.0f, z + cosf(rot) * 235.0f, 1, rot, 67, STATUS_BIT_ROTXZY, nil);
		obj->ChainNode->Rot.x = -.17f;							// along the slanting face
	}
	return true;
}

int CountOpaleHumans(const TerrainItemEntryType* item)
{
	return item->type == MAP_ITEM_OPALE && item->parm[0] == KIND_TALKER;
}


#pragma mark -

/******************* INIT & UPDATE *********************/

void InitOpale(void)
{
	InitRubina();												// conversations, drifting particles
	gLabMode = LAB_CLOSED;
	gLabClock = 0;
	gLabDoor = gLabBarrier = gAlienCounter = nil;
	gPicture = gFader = gSonShip = gShipBeam = nil;
	SDL_memset(gMessageObjects, 0, sizeof(gMessageObjects));
	gAliensLeft = 0;
	gAlienToCheck = 0;
	SDL_memset(gLabAliens, 0, sizeof(gLabAliens));
	SDL_memset(gAlienSees, 0, sizeof(gAlienSees));
}

void UpdateOpale(void)
{
	float fps = gFramesPerSecondFrac;
	ObjNode* otto = gPlayerInfo.objNode;

	if (!gLabDoor)												// (the terrain wasn't ready in InitOpale)
		MakeBuildings();

	MO_Geometry_OffserUVs(MODEL_GROUP_LEVELSPECIFIC, OPALE_ObjType_Beam, 0, fps * .1f, fps * -.8f);
	MO_Geometry_OffserUVs(MODEL_GROUP_LEVELSPECIFIC, OPALE_ObjType_ShipBeam, 0, fps * .1f, fps * -.9f);
	MO_Geometry_OffserUVs(MODEL_GROUP_LEVELSPECIFIC, OPALE_ObjType_Barrier, 0, 0, fps * .12f);

	if (!otto || !otto->Skeleton)
		return;

	Boolean indoors = otto->Coord.z < LAB_SOUTH && otto->Coord.z > LAB_NORTH;

	if (!indoors)
		DriftParticles(PARTICLE_SObjType_WhiteGlow, otto->Coord.y);
	else if (gPlayerHasLanded && otto->Coord.y > LAB_CEILING - 130.0f)	// keep him under the ceiling
	{
		otto->Coord.y = gPlayerInfo.coord.y = LAB_CEILING - 130.0f;
		otto->Delta.y = SDL_min(otto->Delta.y, 0.0f);
		UpdateObjectTransforms(otto);
	}

	if (gLabMode == LAB_FIGHT)
		LookForOtto();
	else if (gLabMode > LAB_FIGHT)
		UpdateEnding(otto);
}
