// CINEMA.C
// The two movies of Ambra: the arrival (a human talks to Otto in the ship, then the asteroid with the dome)
// and the escape (the ship flies away, the asteroid explodes).
// This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"

#define	SHIP_SCALE			.8f
#define	ROCK_SCALE			55.0f							// the asteroid's radius is 100 of its units
#define	DOME_SCALE			(ROCK_SCALE * .74f)
#define	NUM_CHUNKS			46
#define	BLAST_TIME			3.4f							// seconds into the escape
#define	ESCAPE_LENGTH		9.5f
#define	OUTSIDE_YON			90000.0f

		// places on the 640 x 480 screen: same as in Story.c

#define	kScreenLeft			(-300.0f)
#define	kScreenTop			(-208.0f)
#define	kScreenWidth		450.0f

enum { CABIN_ObjType_Wall, CABIN_ObjType_Desk };
enum { SHOT_CABIN, SHOT_FIELD, SHOT_DOME, SHOT_ESCAPE };

typedef struct { LocStrID text; int shot; } CinemaLine;

static const CinemaLine kArrival[] =
{
	{STR_AMBRA_TALK_1, SHOT_CABIN}, {STR_AMBRA_TALK_2, SHOT_CABIN}, {STR_AMBRA_TALK_3, SHOT_CABIN},
	{STR_AMBRA_TALK_4, SHOT_FIELD}, {STR_AMBRA_TALK_5, SHOT_DOME}, {STR_AMBRA_TALK_6, SHOT_DOME},
};

#define	Spin				SpecialF[0]

static int			gShot;
static float		gShotTime;
static float		gLineTime;
static float		gTalkEnd;									// the person stops moving when the line has been said
static ObjNode*		gPanel[3];
static ObjNode*		gShip;
static ObjNode*		gSky;
static ObjNode*		gRock;
static ObjNode*		gRockDome;
static ObjNode*		gRing;
static ObjNode*		gChunks[NUM_CHUNKS];


#pragma mark - Panel

/******************* WHAT THE PERSON SAYS *********************/

static void DrawPanel(ObjNode* theNode)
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
			SetColor4f(.05f, .03f, .04f, .84f);
		else
			SetColor4f(1.0f, .6f, .15f, .8f);
		glBegin(GL_QUADS);
		glVertex3f(-300 - g, 128 - g, 0);	glVertex3f(300 + g, 128 - g, 0);	glVertex3f(300 + g, 226 + g, 0);	glVertex3f(-300 - g, 226 + g, 0);
		glEnd();
	}
	SetColor4f(1, 1, 1, 1);
	OGL_PopState();
}

static void MovePanelHint(ObjNode* theNode)
{
	theNode->ColorFilter.a = gLineTime > .7f ? .55f + .35f * sinf(gLineTime * 4.0f) : 0.0f;
}

static void ShowLine(LocStrID id)
{
	static char text[600];

	for (int i = 0; i < (int) SDL_arraysize(gPanel); i++)
	{
		if (gPanel[i])
			DeleteObject(gPanel[i]);
		gPanel[i] = nil;
	}

	gLineTime = 0;
	gTalkEnd = .8f + SDL_strlen(Localize(id)) * .035f;

	NewObjectDefinitionType panel = { .genre = CUSTOM_GENRE, .slot = SPRITE_SLOT + 10, .scale = 1 };
	gPanel[0] = MakeNewObject(&panel);
	gPanel[0]->CustomDrawFunction = DrawPanel;

	NewObjectDefinitionType def = { .coord = {-284, 146, 0}, .scale = .72f, .slot = SPRITE_SLOT + 11 };
	text[0] = '\0';
	WrapText(Localize(id), 568.0f / (.5f * def.scale), text, sizeof(text));
	gPanel[1] = TextMesh_New(text, kTextMeshAlignLeft, &def);

	def.coord = (OGLPoint3D) {0, 216, 0};
	def.scale = .48f;
	def.moveCall = MovePanelHint;
	gPanel[2] = TextMesh_New(Localize(STR_STORY_CONTINUE), kTextMeshAlignCenter, &def);
	gPanel[2]->ColorFilter.a = 0;

	PlayEffect_Parms(EFFECT_WEAPONCLICK, FULL_CHANNEL_VOLUME / 2, FULL_CHANNEL_VOLUME / 2, NORMAL_CHANNEL_RATE * 3 / 2);
}


#pragma mark - In the ship

/******************* CABIN *********************/

static void DrawComputerScreen(ObjNode* theNode)
{
	(void) theNode;
	OGL_PushState();
	SetInfobarSpriteState(true);
	DrawInfobarSprite2(kScreenLeft, kScreenTop, kScreenWidth, SPRITE_GROUP_STORY, STORY_SObjType_Asteroids);
	OGL_PopState();
}

static void MoveCabinOtto(ObjNode* otto)
{
	otto->Rot.y = 1.15f + .04f * sinf(gShotTime * 1.7f);
	UpdateObjectTransforms(otto);
	UpdateRobotHands(otto);
}

static void MoveCabinHuman(ObjNode* human)
{
	Boolean talks = gLineTime < gTalkEnd;

	human->Rot.y = human->InitCoord.y + (talks ? .10f * sinf(gShotTime * 3.1f) + .05f * sinf(gShotTime * 7.3f) : 0);
	human->Coord.y = human->SpecialF[1] + (talks ? 2.2f * fabsf(sinf(gShotTime * 8.0f)) : 0);
	UpdateObjectTransforms(human);
}

static void SetupCabin(void)
{
	FSSpec				spec;
	OGLSetupInputType	viewDef;

	OGL_NewViewDef(&viewDef);
	viewDef.view.clearColor		= (OGLColorRGBA) {0,0,0,1};
	viewDef.camera.fov			= 1.0f;						// same as in Story.c
	viewDef.camera.hither		= 20;
	viewDef.camera.yon			= 3000;
	viewDef.camera.from			= (OGLPoint3D) {0,0,0};
	viewDef.camera.to			= (OGLPoint3D) {0,0,-1000};
	viewDef.lights.ambientColor	= (OGLColorRGBA) {.46f, .43f, .42f, 1};
	viewDef.lights.fillDirection[0] = (OGLVector3D) {.5f, -.6f, -.6f};
	OGL_SetupWindow(&viewDef);

	InitEffects();
	LoadSpriteGroup(SPRITE_GROUP_SPHEREMAPS, SPHEREMAP_SObjType_COUNT, "spheremap");
	LoadSpriteGroup(SPRITE_GROUP_STORY, STORY_SObjType_COUNT, "story");

	FSMakeFSSpec(gDataSpec.vRefNum, gDataSpec.parID, ":Models:cabin.bg3d", &spec);
	ImportBG3D(&spec, MODEL_GROUP_LEVELSPECIFIC);
	FSMakeFSSpec(gDataSpec.vRefNum, gDataSpec.parID, ":Models:global.bg3d", &spec);
	ImportBG3D(&spec, MODEL_GROUP_GLOBAL);

	LoadASkeleton(SKELETON_TYPE_OTTO);
	LoadASkeleton(SKELETON_TYPE_SCIENTIST);
	BG3D_SphereMapGeomteryMaterial(MODEL_GROUP_SKELETONBASE + SKELETON_TYPE_OTTO,
								 0, -1, MULTI_TEXTURE_COMBINE_ADD, SPHEREMAP_SObjType_DarkDusk);

			/* CABIN */

	NewObjectDefinitionType cabinDef =
	{
		.group	= MODEL_GROUP_LEVELSPECIFIC,
		.type	= CABIN_ObjType_Wall,
		.flags	= STATUS_BIT_NOLIGHTING | STATUS_BIT_KEEPBACKFACES | STATUS_BIT_DONTCULL,
		.slot	= 10,
		.scale	= 1,
	};
	MakeNewDisplayGroupObject(&cabinDef);
	cabinDef.type = CABIN_ObjType_Desk;
	cabinDef.slot = 30;
	MakeNewDisplayGroupObject(&cabinDef);

	NewObjectDefinitionType screenDef = { .genre = CUSTOM_GENRE, .slot = 20, .scale = 1 };
	MakeNewObject(&screenDef)->CustomDrawFunction = DrawComputerScreen;

			/* OTTO */

	NewObjectDefinitionType ottoDef =
	{
		.type		= SKELETON_TYPE_OTTO,
		.animNum	= PLAYER_ANIM_STAND,
		.coord		= {172, -42, -395},
		.slot		= PLAYER_SLOT,
		.moveCall	= MoveCabinOtto,
		.rot		= 1.15f,
		.scale		= 1,
	};
	ObjNode* otto = MakeNewSkeletonObject(&ottoDef);
	gPlayerInfo.objNode = otto;
	gPlayerInfo.holdingGun = false;

	NewObjectDefinitionType handDef =
	{
		.group	= MODEL_GROUP_GLOBAL,
		.type	= GLOBAL_ObjType_OttoLeftHand,
		.coord	= otto->Coord,
		.slot	= SLOT_OF_DUMB,
		.scale	= 1,
	};
	gPlayerInfo.leftHandObj = MakeNewDisplayGroupObject(&handDef);
	handDef.type = GLOBAL_ObjType_OttoRightHand;
	gPlayerInfo.rightHandObj = MakeNewDisplayGroupObject(&handDef);
	gPlayerInfo.rightHandObj->Kind = WEAPON_TYPE_FIST;

			/* ONE OF THE PEOPLE HE HAS RESCUED */

	NewObjectDefinitionType humanDef =
	{
		.type		= SKELETON_TYPE_SCIENTIST,
		.animNum	= 0,
		.coord		= {-20, 0, -420},
		.slot		= HUMAN_SLOT,
		.moveCall	= MoveCabinHuman,
		.rot		= -2.15f,
		.scale		= 1.6f,
	};
	ObjNode* human = MakeNewSkeletonObject(&humanDef);
	human->SpecialF[1] = human->Coord.y = -172.0f - human->BBox.min.y;
	human->InitCoord.y = human->Rot.y;									// (which way they look)
	UpdateObjectTransforms(human);
}


#pragma mark - Out there

/******************* SPACE *********************/

static ObjNode* MakeThing(int type, float x, float y, float z, float scale, int slot, uint32_t flags, void (*moveCall)(ObjNode*))
{
	NewObjectDefinitionType def =
	{
		.group		= MODEL_GROUP_LEVELSPECIFIC,
		.type		= type,
		.coord		= {x, y, z},
		.flags		= flags | STATUS_BIT_DONTCULL,
		.slot		= slot,
		.moveCall	= moveCall,
		.scale		= scale,
	};
	return MakeNewDisplayGroupObject(&def);
}

static void MoveAdrift(ObjNode* rock)
{
	rock->Rot.x += rock->Spin * gFramesPerSecondFrac;
	rock->Rot.y += rock->Spin * .7f * gFramesPerSecondFrac;
	rock->Coord.x += rock->Delta.x * gFramesPerSecondFrac;
	rock->Coord.y += rock->Delta.y * gFramesPerSecondFrac;
	rock->Coord.z += rock->Delta.z * gFramesPerSecondFrac;
	UpdateObjectTransforms(rock);
}

static void MoveRockDome(ObjNode* dome)
{
	dome->ColorFilter.a = .75f + .2f * sinf(gShotTime * 2.6f);
}

static float Hash(int n)											// always the same asteroids
{
	return fabsf(fmodf(sinf(n * 12.9898f) * 43758.547f, 1.0f));
}

static void SetupSpace(void)
{
	FSSpec				spec;
	OGLSetupInputType	viewDef;

	OGL_NewViewDef(&viewDef);
	viewDef.view.clearColor		= (OGLColorRGBA) {34/255.0f, 18/255.0f, 32/255.0f, 1};		// lower edge of the sky in make_ambra_models.py
	viewDef.camera.fov			= 1.0f;
	viewDef.camera.hither		= 100;
	viewDef.camera.yon			= OUTSIDE_YON;
	viewDef.camera.from			= (OGLPoint3D) {0,0,0};
	viewDef.camera.to			= (OGLPoint3D) {0,0,-1000};
	viewDef.lights.ambientColor	= (OGLColorRGBA) {.36f, .32f, .36f, 1};
	viewDef.lights.fillDirection[0] = (OGLVector3D) {.64f, -.55f, -.54f};
	viewDef.lights.fillColor[0]	= (OGLColorRGBA) {1, .92f, .8f, 1};
	OGL_SetupWindow(&viewDef);

	InitEffects();
	LoadSpriteGroup(SPRITE_GROUP_SPHEREMAPS, SPHEREMAP_SObjType_COUNT, "spheremap");
	FSMakeFSSpec(gDataSpec.vRefNum, gDataSpec.parID, ":Models:ambra.bg3d", &spec);
	ImportBG3D(&spec, MODEL_GROUP_LEVELSPECIFIC);
	FSMakeFSSpec(gDataSpec.vRefNum, gDataSpec.parID, ":Models:global.bg3d", &spec);
	ImportBG3D(&spec, MODEL_GROUP_GLOBAL);

	gSky = MakeThing(AMBRA_ObjType_Sky, 0, 0, 0, OUTSIDE_YON * .0095f, 5, STATUS_BIT_NOLIGHTING | STATUS_BIT_NOFOG | STATUS_BIT_NOZWRITES, nil);

			/* THE ASTEROID WITH THE DOME, IN THE MIDDLE OF THE WORLD */

	gRock = MakeThing(AMBRA_ObjType_HomeAsteroid, 0, 0, 0, ROCK_SCALE, 50, 0, nil);
	gRockDome = MakeThing(gShot == SHOT_ESCAPE ? AMBRA_ObjType_Dome : AMBRA_ObjType_WholeDome, 0,	// Otto hasn't opened it yet when he arrives
			ROCK_SCALE * 37.0f, 0, DOME_SCALE, SLOT_OF_DUMB + 10,
			STATUS_BIT_GLOW | STATUS_BIT_NOLIGHTING | STATUS_BIT_NOZWRITES | STATUS_BIT_KEEPBACKFACES, MoveRockDome);
	ObjNode* beam = MakeThing(AMBRA_ObjType_Beam, 0, ROCK_SCALE * 37.0f, 0, 2.6f, SLOT_OF_DUMB + 11,
			STATUS_BIT_GLOW | STATUS_BIT_NOLIGHTING | STATUS_BIT_NOZWRITES | STATUS_BIT_KEEPBACKFACES, nil);
	beam->Scale.y = DOME_SCALE * .97f;
	UpdateObjectTransforms(beam);
	gRockDome->ChainNode = beam;

			/* THE OTHERS */

	for (int i = 0; i < 90; i++)
	{
		float a = Hash(i) * PI2, d = 11000.0f + Hash(i + 200) * 42000.0f;
		ObjNode* rock = MakeThing((i % 5) ? AMBRA_ObjType_Crag : AMBRA_ObjType_Stone, sinf(a) * d, (Hash(i + 400) - .5f) * (6000.0f + d * .35f), cosf(a) * d,
				(i % 5) ? 3.0f + Hash(i + 600) * 17.0f : 12.0f, 60, 0, MoveAdrift);
		rock->Rot = (OGLVector3D) {Hash(i + 1) * 6, Hash(i + 2) * 6, Hash(i + 3) * 6};
		rock->Spin = (Hash(i + 800) - .5f) * .3f;
		UpdateObjectTransforms(rock);
	}

			/* OTTO'S SHIP */

	NewObjectDefinitionType shipDef =
	{
		.group	= MODEL_GROUP_GLOBAL,
		.type	= GLOBAL_ObjType_Rocket,
		.flags	= STATUS_BIT_DONTCULL,
		.slot	= 99,
		.scale	= SHIP_SCALE,
	};
	gRocketScaleAdjust = 1;
	gShip = MakeNewDisplayGroupObject(&shipDef);
	BG3D_SphereMapGeomteryMaterial(MODEL_GROUP_GLOBAL, GLOBAL_ObjType_Rocket, -1, MULTI_TEXTURE_COMBINE_ADD, SPHEREMAP_SObjType_Blue);

	shipDef.type = GLOBAL_ObjType_RocketDoor;								// (closed)
	ObjNode* door = MakeNewDisplayGroupObject(&shipDef);
	BG3D_SphereMapGeomteryMaterial(MODEL_GROUP_GLOBAL, GLOBAL_ObjType_RocketDoor, -1, MULTI_TEXTURE_COMBINE_ADD, SPHEREMAP_SObjType_Blue);
	gShip->ChainNode = door;
	door->ChainHead = gShip;
	MakeRocketFlame(gShip);

	gRing = nil;
	SDL_memset(gChunks, 0, sizeof(gChunks));
}

static void PlaceShip(float x, float y, float z)
{
	gShip->Coord = (OGLPoint3D) {x, y, z};
	gShip->Rot.y = 2.6f;
	UpdateObjectTransforms(gShip);

	ObjNode* door = gShip->ChainNode;
	door->Rot.y = gShip->Rot.y;
	PlaceRocketDoor(gShip);
}


/******************* EXPLOSION *********************/

static void DrawFlash(ObjNode* theNode)								// the whole screen turns white
{
	float t = theNode->Timer += gFramesPerSecondFrac;
	float a = t < .12f ? t / .12f : SDL_max(1.0f - (t - .12f) / 1.3f, 0);

	if (a <= 0.0f)
		return;
	OGL_PushState();
	SetInfobarSpriteState(true);
	glDisable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	SetColor4f(1.0f, .86f, .62f, a * a);
	glBegin(GL_QUADS);
	glVertex3f(-1500, -1500, 0);	glVertex3f(1500, -1500, 0);	glVertex3f(1500, 1500, 0);	glVertex3f(-1500, 1500, 0);
	glEnd();
	SetColor4f(1, 1, 1, 1);
	OGL_PopState();
}

void MakeWhiteFlash(void)
{
	NewObjectDefinitionType def = { .genre = CUSTOM_GENRE, .slot = SPRITE_SLOT + 5, .scale = 1 };
	MakeNewObject(&def)->CustomDrawFunction = DrawFlash;
}

static void MoveBlast(ObjNode* thing)								// shock wave and ball of fire
{
	thing->Timer += gFramesPerSecondFrac;
	float t = thing->Timer;

	thing->Scale.x = thing->Scale.z = thing->SpecialF[1] + thing->SpecialF[2] * (1.0f - expf(-t * 1.1f));
	thing->Scale.y = thing->Type == AMBRA_ObjType_Marker ? 1.0f : thing->Scale.x;
	thing->ColorFilter.a = SDL_max(1.0f - t / thing->SpecialF[3], 0);
	thing->Rot.y += gFramesPerSecondFrac * .2f;
	UpdateObjectTransforms(thing);
	if (thing->ColorFilter.a <= 0.0f)
		thing->StatusBits |= STATUS_BIT_HIDDEN;
}

static void BlowUpAsteroid(void)
{
	const uint32_t glow = STATUS_BIT_GLOW | STATUS_BIT_NOLIGHTING | STATUS_BIT_NOZWRITES | STATUS_BIT_KEEPBACKFACES;

	gRock->StatusBits |= STATUS_BIT_HIDDEN;
	gRockDome->StatusBits |= STATUS_BIT_HIDDEN;
	gRockDome->ChainNode->StatusBits |= STATUS_BIT_HIDDEN;

	for (int i = 0; i < NUM_CHUNKS; i++)
	{
		float a = Hash(i + 50) * PI2, y = Hash(i + 90) * 2.0f - 1.0f, h = sqrtf(1.0f - y * y), r = (1500.0f + Hash(i + 130) * 2500.0f), v = 1700.0f + Hash(i + 170) * 3600.0f;
		ObjNode* c = MakeThing((i % 3) ? AMBRA_ObjType_Meteor : AMBRA_ObjType_Crag, h * cosf(a) * r, y * r * .8f, h * sinf(a) * r, 5.0f + Hash(i + 210) * 13.0f, 60, 0, MoveAdrift);
		c->Delta = (OGLVector3D) {h * cosf(a) * v, y * v, h * sinf(a) * v};
		c->Spin = (Hash(i + 250) - .5f) * 3.0f;
		c->Rot.z = a;
		gChunks[i] = c;
	}

	for (int i = 0; i < 2; i++)											// two rings
	{
		gRing = MakeThing(AMBRA_ObjType_Marker, 0, 0, 0, 1, SLOT_OF_DUMB + 20, glow | STATUS_BIT_ROTXZY, MoveBlast);
		gRing->Rot.x = i ? .5f : -.12f;
		gRing->Rot.z = i ? -.35f : .16f;
		gRing->SpecialF[1] = 20;
		gRing->SpecialF[2] = i ? 330 : 520;
		gRing->SpecialF[3] = i ? 3.2f : 4.4f;
	}

	for (int i = 0; i < 3; i++)											// fire: glowing rocks one inside the other
	{
		ObjNode* fire = MakeThing(AMBRA_ObjType_Meteor, 0, 0, 0, 1, SLOT_OF_DUMB + 21 + i, glow, MoveBlast);
		fire->SpecialF[1] = 30.0f - i * 6;
		fire->SpecialF[2] = 85.0f - i * 22;
		fire->SpecialF[3] = 2.4f - i * .3f;
		fire->Rot.y = i * 2.0f;
		fire->ColorFilter = (OGLColorRGBA) {1, .8f, .5f, 1};
	}

	MakeWhiteFlash();

	PlayEffect_Parms(EFFECT_MINEEXPLODE, FULL_CHANNEL_VOLUME * 2, FULL_CHANNEL_VOLUME * 2, NORMAL_CHANNEL_RATE / 2);
	PlayEffect_Parms(EFFECT_DEBRISSMASH, FULL_CHANNEL_VOLUME, FULL_CHANNEL_VOLUME, NORMAL_CHANNEL_RATE / 2);
	Rumble(1.0f, 1200);
}


/******************* CAMERA AND SHIP IN EACH SHOT *********************/

static void MoveShot(void)
{
	float t = gShotTime;
	OGLPoint3D from, to;

	switch (gShot)
	{
		case SHOT_FIELD:												// far away: the bigger one glows
			from = (OGLPoint3D) {-15000.0f + t * 260.0f, 5200.0f, 27000.0f - t * 420.0f};
			to = (OGLPoint3D) {-1500.0f, 1700.0f, 0};
			PlaceShip(-12400.0f + SDL_min(t, 14.0f) * 420.0f, 3900.0f - SDL_min(t, 14.0f) * 30.0f + sinf(t * 1.3f) * 40.0f, 21500.0f - SDL_min(t, 14.0f) * 620.0f);
			break;

		case SHOT_DOME:
		{
			float down = 1.0f - expf(-t * .22f);
			from = (OGLPoint3D) {5200.0f - t * 45.0f, 4600.0f, 12600.0f};
			to = (OGLPoint3D) {500, 2900.0f, 1500.0f};
			PlaceShip(1400.0f, 6200.0f - down * 2900.0f, 5400.0f - down * 700.0f);
			break;
		}

		case SHOT_ESCAPE:
		{
			float u = t * t * 230.0f + t * 700.0f;
			OGLPoint3D ship = {1500.0f + u * .34f, 2100.0f + u * .74f, 4300.0f + u * .62f};
			float k = ClampFloat((t - 1.0f) / 2.0f, 0, 1);
			k = k * k * (3.0f - 2.0f * k);
			from = (OGLPoint3D) {-6500.0f - t * 220.0f, 7200.0f + t * 330.0f, 21000.0f + t * 1300.0f};
			to = (OGLPoint3D) {900.0f + k * 1400.0f, 2600.0f + k * 1400.0f, 2000.0f};
			if (t > BLAST_TIME)											// the camera shakes
			{
				float shake = 260.0f * expf(-(t - BLAST_TIME) * 1.3f);
				to.x += sinf(t * 47.0f) * shake;
				to.y += sinf(t * 61.0f) * shake;
			}
			PlaceShip(ship.x, ship.y, ship.z);
			break;
		}

		default:
			return;
	}
	OGL_UpdateCameraFromTo(&from, &to);
	gSky->Coord = from;														// always all around
	UpdateObjectTransforms(gSky);
}


#pragma mark -

/******************* CLEANUP *********************/

static void Cleanup(void)
{
	StopAllEffectChannels();
	DeleteAllObjects();
	FreeAllSkeletonFiles(-1);
	DisposeEffects();
	DisposeAllSpriteGroups();
	DisposeAllBG3DContainers();
	OGL_DisposeWindowSetup();
	Pomme_FlushPtrTracking(true);

	SDL_memset(gPanel, 0, sizeof(gPanel));
	gSky = gShip = gRock = gRockDome = gRing = nil;
	gPlayerInfo.objNode = nil;
	gPlayerInfo.leftHandObj = nil;
	gPlayerInfo.rightHandObj = nil;
}

static void Start(int shot)
{
	gShot = shot;
	gShotTime = 0;
	gLineTime = 0;
	if (shot == SHOT_CABIN)
		SetupCabin();
	else
	{
		SetupSpace();
		MoveShot();
	}
}

static void Frame(void)
{
	CalcFramesPerSecond();
	UpdateInput();
	gShotTime += gFramesPerSecondFrac;
	gLineTime += gFramesPerSecondFrac;
	MoveObjects();
	MoveShot();
	OGL_DrawScene(DrawObjects);
}


/******************* THE ARRIVAL *********************/
//
// Each press shows the next line.
//

void DoAmbraArrival(void)
{
	if (gSkipFluff)
		return;

	Start(SHOT_CABIN);
	ShowLine(kArrival[0].text);
	MakeFadeEvent(true, 1.0);
	MyFlushEvents();
	UpdateInput();
	CalcFramesPerSecond();

	for (int line = 0; line < (int) SDL_arraysize(kArrival); )
	{
		Frame();
		if (gLineTime < .3f || !UserWantsOut())
			continue;

		if (++line == (int) SDL_arraysize(kArrival))
			break;

		int shot = kArrival[line].shot;
		if (gShot == SHOT_CABIN && shot != SHOT_CABIN)					// out of the ship: other models
		{
			OGL_FadeOutScene(DrawObjects, NULL);
			Cleanup();
			Start(shot);
			MakeFadeEvent(true, 1.5);
			CalcFramesPerSecond();
		}
		else if (shot != gShot)
		{
			gShot = shot;
			gShotTime = 0;
		}
		ShowLine(kArrival[line].text);
		MyFlushEvents();
	}

	OGL_FadeOutScene(DrawObjects, NULL);
	MyFlushEvents();
	Cleanup();
}


/******************* THE ESCAPE *********************/

void DoAmbraEscape(void)
{
	Boolean blownUp = false;

	if (gSkipFluff)
		return;

	LoadSoundBank(SOUNDBANK_APOC);
	Start(SHOT_ESCAPE);
	MakeFadeEvent(true, 1.5);
	MyFlushEvents();
	UpdateInput();
	CalcFramesPerSecond();
	PlayEffect_Parms(EFFECT_ROCKET, FULL_CHANNEL_VOLUME / 2, FULL_CHANNEL_VOLUME / 2, NORMAL_CHANNEL_RATE);

	while (gShotTime < ESCAPE_LENGTH)
	{
		Frame();
		if (!blownUp && gShotTime > BLAST_TIME)
		{
			blownUp = true;
			BlowUpAsteroid();
		}
		if (gShotTime > .5f && UserWantsOut())
			break;
	}

	OGL_FadeOutScene(DrawObjects, NULL);
	MyFlushEvents();
	Cleanup();
	DisposeSoundBank(SOUNDBANK_APOC);
}
