/****************************/
/*   	LEVELINTROS.C		*/
/* (c)2001 Pangea Software  */
/* By Brian Greenstone      */
/****************************/


/****************************/
/*    EXTERNALS             */
/****************************/

#include "game.h"

/****************************/
/*    PROTOTYPES            */
/****************************/

static void SetupIntroScreen(void);
static void FreeIntroScreen(void);
static void CreateIntroRocket(void);
static void MoveReturningShip(ObjNode *ship);
static void MoveOrbitingShip(ObjNode *ship);
static Boolean gShipReturns = false;
static void MoveIntroRocket(ObjNode *rocket);
static void DrawIntroFlame(ObjNode *theNode);
static void MovePlanet(ObjNode *theNode);
static void MoveStar(ObjNode *theNode);
static void CreateSonShip(void);


/****************************/
/*    CONSTANTS             */
/****************************/

#define	ROCKET_SIZE		.6f
#define	SONSHIP_SCALE	6.0f
#define	SHIP_RETURN_TIME	9.0f

#define	SPACE_SIZE		15000.0f						// how far the stars are
#define	PLANET_Z		(-SPACE_SIZE * .8f)
#define	ORBIT_RADIUS	6300.0f							// (the planet: 4440)
#define	ORBIT_TIME		14.5f
#define	ORBIT_SCALE		9.0f


/******************* LEVELINTRO *************************/



/*********************/
/*    VARIABLES      */
/*********************/


static float	gIntroTimer, gIntroLength;


/******************* DO LEVEL INTRO **************************/

//
// Also the movie at the end of the last level (DoShipReturn): the ship of the Son goes back to the planet.
//

void DoShipReturn(void)
{
	gShipReturns = true;
	DoLevelIntro();
	gShipReturns = false;
}

void DoLevelIntro(void)
{
float	oldTime,maxTime = 11.0f;

	if (gSkipFluff)
		return;

	switch (gLevelNum)										// level special cases
	{
		case	LEVEL_NUM_BLOBBOSS:
		case	LEVEL_NUM_JUNGLEBOSS:
				return;										// these levels don't have an intro, so bail now.

		case	LEVEL_NUM_BRAINBOSS:
				maxTime = 5.0f;								// shorter intro time
				break;
	}

	if (gShipReturns)
		maxTime = SHIP_RETURN_TIME;

	gIntroLength = maxTime;

	gIntroTimer = 0;

			/* SETUP */

	SetupIntroScreen();
	MakeFadeEvent(true, 1.0);

				/*************/
				/* MAIN LOOP */
				/*************/

	CalcFramesPerSecond();
	UpdateInput();

	while(true)
	{
			/* DRAW STUFF */

		CalcFramesPerSecond();
		UpdateInput();
		MoveObjects();
		OGL_DrawScene(DrawObjects);

		if (UserWantsOut() && (!gShipReturns || gIntroTimer > .8f))		// (a late press for the line before doesn't skip the movie)
			break;


				/* CHECK TIMER */

		oldTime = gIntroTimer;
		gIntroTimer += gFramesPerSecondFrac;
		if ((gIntroTimer > maxTime) && (oldTime <= maxTime))
		{
			MakeFadeEvent(false, 1.0);
		}

		if (gGammaFadeFrac <= 0.0f)
			break;
	}


			/* CLEANUP */

	if (gGammaFadeFrac > 0.0f)
	{
		float backupGamma = gGammaFadeFrac;
		OGL_FadeOutScene(DrawObjects, NULL);
		gGammaFadeFrac = backupGamma;
	}

	FreeIntroScreen();
}


/***************** DRAW INTRO CALLBACK *******************/


static void MoveLevelName(ObjNode* theNode)
{
	float alpha = theNode->ColorFilter.a;

	if (gLevelNum == LEVEL_NUM_BRAINBOSS)							// comes in sooner on Brain Boss level
	{
		if (gIntroTimer > 1.0f)
			alpha += gFramesPerSecondFrac *.6f;
	}
	else
	{
		if (gIntroTimer > 3.0f)
			alpha += gFramesPerSecondFrac *.6f;
	}

	if (alpha > 1.0f)
		alpha = 1.0f;

	theNode->ColorFilter.a = alpha;
}


/********************* SETUP INTRO SCREEN **********************/

static void SetupIntroScreen(void)
{
FSSpec				spec;
OGLSetupInputType	viewDef;
ObjNode	*planet,*glow,*newObj,*clouds;
int		i;

static const OGLColorRGBA glowColor[] =
{
	{.7,.7,1.,.99},						// earth
	{.7,.3,1.,.99},						// slime
	{.7,.7,1.,.99},						// slime boss
	{.7,.7,.7,.80},						// apoc
	{.7,.2,1.,.99},						// cloud
	{.9,.7,.6,.99},						// jungle
	{.7,.7,1.,.99},						// jungle boss
	{.7,.7,.1,.99},						// fire & ice
	{.5,.7,1.,.99},						// saucer
	{1.,1.,.9,.99},						// brain boss
	{.3,.7,1.,.99},						// zaffira
	{1.,.45,.3,.99},					// rubina
	{.35,1.,.5,.99},					// smeralda
	{1.,.6,.2,.5},						// ambra
	{.85,.8,1.,.99},					// opale
	{.85,.8,1.,.99},					// the son's ship, above opale
	{.85,.8,1.,.99},					// opale: the crystal storm
	{.85,.8,1.,.99},					// opale: the hall of the son
	{.7,.7,1.,.99},						// the tunnel (has its own movie)
	{.7,.7,1.,.99},						// rome
};

static OGLColorRGBA			ambientColor = { .03, .03, .03, 1 };

const Byte	terra[] =
{
	INTRO_ObjType_Earth,				// earth
	INTRO_ObjType_Blob,					// slime
	INTRO_ObjType_Blob,					// slime boss
	INTRO_ObjType_Apoc,					// apoc
	INTRO_ObjType_Cloud,				// cloud
	INTRO_ObjType_Jungle,				// jungle
	INTRO_ObjType_Jungle,				// jungle boss
	INTRO_ObjType_Fire,					// fire & ice
	INTRO_ObjType_Saucer,				// saucer
	INTRO_ObjType_X,					// brain boss
	INTRO_ObjType_Zaffira,				// zaffira
	INTRO_ObjType_Rubina,				// rubina
	INTRO_ObjType_Smeralda,				// smeralda
	INTRO_ObjType_Ambra,				// ambra
	INTRO_ObjType_Opale,				// opale
	INTRO_ObjType_Opale,				// the son's ship
	INTRO_ObjType_Opale,				// the crystal storm
	INTRO_ObjType_Opale,				// the hall of the son
	INTRO_ObjType_Earth,				// the tunnel
	INTRO_ObjType_Earth,				// rome
};

const Byte	cloud[] =
{
	INTRO_ObjType_EarthClouds,			// earth
	INTRO_ObjType_BlobClouds,			// slime
	INTRO_ObjType_BlobClouds,			// slime boss
	INTRO_ObjType_ApocClouds,			// apoc
	INTRO_ObjType_CloudClouds,			// cloud
	INTRO_ObjType_JungleClouds,			// jungle
	INTRO_ObjType_JungleClouds,			// jungle boss
	INTRO_ObjType_FireClouds,			// fire & ice
	INTRO_ObjType_SaucerClouds,			// saucer
	INTRO_ObjType_XClouds,				// brain boss
	INTRO_ObjType_ZaffiraClouds,		// zaffira
	INTRO_ObjType_RubinaClouds,			// rubina
	INTRO_ObjType_SmeraldaClouds,		// smeralda
	INTRO_ObjType_AmbraRing,			// ambra
	INTRO_ObjType_OpaleClouds,			// opale
	INTRO_ObjType_OpaleClouds,			// the son's ship
	INTRO_ObjType_OpaleClouds,			// the crystal storm
	INTRO_ObjType_OpaleClouds,			// the hall of the son
	INTRO_ObjType_EarthClouds,			// the tunnel
	INTRO_ObjType_EarthClouds,			// rome
};



			/**************/
			/* SETUP VIEW */
			/**************/

	OGL_NewViewDef(&viewDef);

	viewDef.lights.ambientColor 	= ambientColor;
	viewDef.lights.fillDirection[0].x *= -1.0f;

	viewDef.camera.fov 		= 1.4;
	viewDef.camera.hither 	= gShipReturns ? 400 : 120;			// (the rocket passes very close)
	viewDef.camera.yon 		= gShipReturns ? SPACE_SIZE : SPACE_SIZE * 1.4f;

	viewDef.styles.redFont = true;

			/*********************/
			/* SET ANAGLYPH INFO */
			/*********************/

	if (gGamePrefs.anaglyphMode != ANAGLYPH_OFF)
	{
		if (gGamePrefs.anaglyphMode == ANAGLYPH_MONO)
		{
			viewDef.lights.ambientColor.r 		+= .1f;					// make a little brighter
			viewDef.lights.ambientColor.g 		+= .1f;
			viewDef.lights.ambientColor.b 		+= .1f;
		}

		gAnaglyphFocallength	= 300.0f;
		gAnaglyphEyeSeparation 	= 70.0f;
	}



	OGL_SetupWindow(&viewDef);


				/************/
				/* LOAD ART */
				/************/


			/* LOAD SPRITES */

	LoadSpriteGroup(SPRITE_GROUP_SPHEREMAPS, SPHEREMAP_SObjType_COUNT, "spheremap");

			/* LOAD MODELS */

	FSMakeFSSpec(gDataSpec.vRefNum, gDataSpec.parID, ":Models:LevelIntro.bg3d", &spec);
	ImportBG3D(&spec, MODEL_GROUP_LEVELINTRO);


	InitEffects();


			/**************/
			/* MAKE TITLE */
			/**************/

	NewObjectDefinitionType titleDef =
	{
		.scale		= gShipReturns ? .62f : 1.00f,
		.coord		= {-310, 200, 0},
		.moveCall	= MoveLevelName,
		.slot		= SPRITE_SLOT,
	};
	ObjNode* levelName = TextMesh_New(Localize(gShipReturns ? STR_SHIP_RETURN : STR_LEVEL_1 + gLevelNum), 0, &titleDef);
	levelName->ColorFilter.a = 0;


			/**************/
			/* MAKE STARS */
			/**************/

	for (i = 0; i < 170; i++)
	{
		OGLMatrix4x4	m;
		static const OGLColorRGBA colors[] =
		{
			{1,1,1,1},			// white
			{1,.6,.6,1},		// red
			{.6,.6,1,1},		// blue
			{.7,.7,8,1},		// grey
		};

		OGLMatrix4x4_SetRotateAboutPoint(&m, &viewDef.camera.from, RandomFloat()*PI2,RandomFloat()*PI2,RandomFloat()*PI2);
		OGLPoint3D p = {0, 0, SPACE_SIZE * 0.9f};
		OGLPoint3D_Transform(&p, &m, &p);

		NewObjectDefinitionType starDef =
		{
			.group		= MODEL_GROUP_LEVELINTRO,
			.type		= INTRO_ObjType_Star,
			.flags		= STATUS_BIT_KEEPBACKFACES | STATUS_BIT_GLOW | STATUS_BIT_NOTEXTUREWRAP |
							STATUS_BIT_NOZWRITES | STATUS_BIT_DONTCULL | STATUS_BIT_NOLIGHTING | STATUS_BIT_AIMATCAMERA,
			.slot		= 200,
			.moveCall 	= MoveStar,
			.rot		= 0,
			.coord		= p,
			.scale		= 4.0f + RandomFloat() * 3.0f,
		};

		newObj = MakeNewDisplayGroupObject(&starDef);
		newObj->SpecialF[0] = RandomFloat() * PI;
		newObj->ColorFilter = colors[MyRandomLong()&0x3];
	}


			/***************/
			/* MAKE PLANET */
			/***************/

				/* EARTH SPHERE */

	gNewObjectDefinition.group 		= MODEL_GROUP_LEVELINTRO;
	gNewObjectDefinition.type 		= terra[gLevelNum];
	gNewObjectDefinition.coord.x 	= 0;
	gNewObjectDefinition.coord.y 	= 0;
	gNewObjectDefinition.coord.z 	= PLANET_Z;
	gNewObjectDefinition.flags 		= STATUS_BIT_ROTYZX | STATUS_BIT_DONTCULL | STATUS_BIT_UVTRANSFORM;
	gNewObjectDefinition.slot 		= 50;
	gNewObjectDefinition.moveCall 	= MovePlanet;
	gNewObjectDefinition.rot 		= PI2/3;
	gNewObjectDefinition.scale 	    = 60;
	planet = MakeNewDisplayGroupObject(&gNewObjectDefinition);


			/* EARTH CLOUDS */

	gNewObjectDefinition.type 		= cloud[gLevelNum];
	gNewObjectDefinition.flags 		= STATUS_BIT_ROTYZX | STATUS_BIT_DONTCULL | STATUS_BIT_UVTRANSFORM |
									STATUS_BIT_KEEPBACKFACES|STATUS_BIT_NOZWRITES;
	if (gLevelNum == LEVEL_NUM_APOCALYPSE)
		gNewObjectDefinition.flags |= STATUS_BIT_GLOW;
	gNewObjectDefinition.moveCall 	= nil;
	gNewObjectDefinition.rot 		= 0;
	clouds = MakeNewDisplayGroupObject(&gNewObjectDefinition);

	clouds->ColorFilter.a = .95;

			/* GLOW */

	gNewObjectDefinition.type 		= INTRO_ObjType_PlanetGlow;
	gNewObjectDefinition.flags 		= STATUS_BIT_ROTYZX | STATUS_BIT_DONTCULL | STATUS_BIT_UVTRANSFORM |
									STATUS_BIT_GLOW | STATUS_BIT_NOZWRITES;
	gNewObjectDefinition.slot++;
	gNewObjectDefinition.moveCall 	= nil;
	gNewObjectDefinition.scale 	    *= 1.3f;
	glow = MakeNewDisplayGroupObject(&gNewObjectDefinition);

	glow->ColorFilter = glowColor[gLevelNum];

	planet->ChainNode = glow;

	glow->ChainNode = clouds;


			/**************/
			/* MAKE SHIPS */
			/**************/

	if (gShipReturns || (gLevelNum >= LEVEL_NUM_SONSHIP && gLevelNum <= LEVEL_NUM_THRONE))	// up to there it is round Opale
		CreateSonShip();
	else
		CreateIntroRocket();
}


/********************** CREATE INTRO ROCKET ***********************/
//
// The levels start with Otto's rocket that flies to the planet.
//

static void CreateIntroRocket(void)
{
FSSpec	spec;

	FSMakeFSSpec(gDataSpec.vRefNum, gDataSpec.parID, ":Models:global.bg3d", &spec);
	ImportBG3D(&spec, MODEL_GROUP_GLOBAL);
	BG3D_SphereMapGeomteryMaterial(MODEL_GROUP_GLOBAL, GLOBAL_ObjType_Rocket, -1, MULTI_TEXTURE_COMBINE_ADD, SPHEREMAP_SObjType_Blue);
	BG3D_SphereMapGeomteryMaterial(MODEL_GROUP_GLOBAL, GLOBAL_ObjType_RocketDoor, -1, MULTI_TEXTURE_COMBINE_ADD, SPHEREMAP_SObjType_Blue);

			/* ROCKET */

	NewObjectDefinitionType def =
	{
		.group		= MODEL_GROUP_GLOBAL,
		.type		= GLOBAL_ObjType_Rocket,
		.flags		= STATUS_BIT_DONTCULL,
		.slot		= 300,
		.moveCall	= MoveIntroRocket,
		.scale		= ROCKET_SIZE,
	};
	ObjNode* rocket = MakeNewDisplayGroupObject(&def);

	def.type = GLOBAL_ObjType_RocketDoor;							// (closed)
	def.moveCall = nil;
	ObjNode* door = MakeNewDisplayGroupObject(&def);
	rocket->ChainNode = door;

	if (gLevelNum >= LEVEL_NUM_TUNNEL)
		AddHyperCore(rocket, MODEL_GROUP_GLOBAL, GLOBAL_ObjType_HyperCore);

			/* FLAME */

	NewObjectDefinitionType flameDef = { .genre = CUSTOM_GENRE, .slot = 303, .flags = STATUS_BIT_DONTCULL, .scale = 1 };
	ObjNode* flame = MakeNewObject(&flameDef);
	flame->CustomDrawFunction = DrawIntroFlame;
	flame->ChainHead = rocket;

	MoveIntroRocket(rocket);
}


/********************** CREATE THE SHIP OF THE SON ***********************/

static void CreateSonShip(void)
{
	gNewObjectDefinition.group 		= MODEL_GROUP_LEVELINTRO;
	gNewObjectDefinition.type 		= INTRO_ObjType_SonShip;
	gNewObjectDefinition.coord.x 	= 130;
	gNewObjectDefinition.coord.y 	= -2000;
	gNewObjectDefinition.coord.z 	= 1000;
	gNewObjectDefinition.flags 		= gShipReturns ? STATUS_BIT_NOZBUFFER : STATUS_BIT_DONTCULL;		// don't let it clip into the planet; but the orbit goes behind it
	gNewObjectDefinition.slot 		= 300;						// draw on top of stars b/c no zbuffer
	gNewObjectDefinition.moveCall 	= gShipReturns ? MoveReturningShip : MoveOrbitingShip;
	gNewObjectDefinition.rot 		= RandomFloat()*PI2;
	gNewObjectDefinition.scale 		= gShipReturns ? SONSHIP_SCALE : ORBIT_SCALE;
	MakeNewDisplayGroupObject(&gNewObjectDefinition);
}




/********************** FREE INTRO ART **********************/

static void FreeIntroScreen(void)
{
	MyFlushEvents();
	DeleteAllObjects();
	DisposeAllSpriteGroups();
	DisposeEffects();
	DisposeAllBG3DContainers();
	OGL_DisposeWindowSetup();
	Pomme_FlushPtrTracking(true);
}

#pragma mark -


/************ MOVE RETURNING SHIP ************************/

static void MoveReturningShip(ObjNode *ship)
{
	float t = SDL_min(gIntroTimer / SHIP_RETURN_TIME, 1.0f);
	float k = t * t * (3.0f - 2.0f * t);
	float u = 1.0f - k;

			/* A WIDE CURVE FROM BEHIND US TO THE PLANET */

	ship->Coord.x = -2300.0f * u * u + 2 * u * k * 2600.0f + 150.0f * k * k;
	ship->Coord.y = 900.0f * u * u - 2 * u * k * 700.0f + 120.0f * k * k;
	ship->Coord.z = -1900.0f * u * u - 2 * u * k * 5200.0f - 9800.0f * k * k;
	ship->Scale.x = ship->Scale.y = ship->Scale.z = SONSHIP_SCALE * (1.0f - .55f * k);
	ship->Rot.y -= gFramesPerSecondFrac * .7f;
	ship->Rot.z = .22f * sinf(t * PI) + .04f * sinf(gIntroTimer * 2.0f);
	UpdateObjectTransforms(ship);

	OGLPoint3D from = {0, 500, 600}, to = {ship->Coord.x * .25f, ship->Coord.y * .2f, -9000};
	OGL_UpdateCameraFromTo(&from, &to);

	if (ship->EffectChannel != -1)
		Update3DSoundChannel(EFFECT_SAUCER, &ship->EffectChannel, &ship->Coord);
	else
		ship->EffectChannel = PlayEffect_Parms3D(EFFECT_SAUCER, &ship->Coord, NORMAL_CHANNEL_RATE * 3 / 4, .3f);
}


/************ MOVE ORBITING SHIP ************************/

static void MoveOrbitingShip(ObjNode *ship)						// round the planet, in front of it and behind
{
	float a = gIntroTimer * (PI2 / ORBIT_TIME) - 2.55f;			// it comes out from behind, on the left
	float x = ORBIT_RADIUS * sinf(a), z = ORBIT_RADIUS * cosf(a);

	ship->Coord = (OGLPoint3D) {x * .97f, x * .2f - z * .23f, PLANET_Z + z};
	ship->Rot.y -= gFramesPerSecondFrac * .6f;
	ship->Rot.z = .12f + .04f * sinf(gIntroTimer * 2.0f);
	UpdateObjectTransforms(ship);

	OGLPoint3D from = {0, 500.0f + gIntroTimer * 25.0f, -1500.0f - gIntroTimer * 90.0f}, to = {0, -500, PLANET_Z};
	OGL_UpdateCameraFromTo(&from, &to);

	if (ship->EffectChannel != -1)
		Update3DSoundChannel(EFFECT_SAUCER, &ship->EffectChannel, &ship->Coord);
	else
		ship->EffectChannel = PlayEffect_Parms3D(EFFECT_SAUCER, &ship->Coord, NORMAL_CHANNEL_RATE * 3 / 4, .3f);
}


/************ MOVE INTRO ROCKET ************************/

static OGLPoint3D IntroRocketPath(float t)						// 0..1: across in front of us, then away to the planet
{
	static const OGLPoint3D p[4] = {{-2300, 100, -1100}, {700, -500, -900}, {1700, -100, -3000}, {500, 350, -6700}};
	float u = 1.0f - t, a = u * u * u, b = 3 * u * u * t, c = 3 * u * t * t, d = t * t * t;

	return (OGLPoint3D) {	a * p[0].x + b * p[1].x + c * p[2].x + d * p[3].x,
							a * p[0].y + b * p[1].y + c * p[2].y + d * p[3].y,
							a * p[0].z + b * p[1].z + c * p[2].z + d * p[3].z};
}

static OGLPoint3D RocketPoint(const ObjNode* rocket, float y, float z)		// from the model of the rocket to the world
{
	const OGLMatrix4x4* m = &rocket->BaseTransformMatrix;

	return (OGLPoint3D) {	m->value[M01] * y + m->value[M02] * z + m->value[M03],
							m->value[M11] * y + m->value[M12] * z + m->value[M13],
							m->value[M21] * y + m->value[M22] * z + m->value[M23]};
}

static void MoveIntroRocket(ObjNode *rocket)
{
	ObjNode	*door = rocket->ChainNode;
	float	t = SDL_min(gIntroTimer / (gIntroLength + 1.0f), 1.0f);			// (+ the fade)
	OGLPoint3D	p = IntroRocketPath(t), q = IntroRocketPath(t + .01f);
	OGLVector3D	nose = {q.x - p.x, q.y - p.y, q.z - p.z}, up, side, down, left;

			/* THE AXES: THE DOOR IS BELOW, A BIT TILTED */

	OGLVector3D_Normalize(&nose, &nose);
	up = (OGLVector3D) {.15f * sinf(gIntroTimer * 1.1f), 1, .25f};
	OGLVector3D_Cross(&nose, &up, &side);
	OGLVector3D_Normalize(&side, &side);
	OGLVector3D_Cross(&side, &nose, &up);

	down = (OGLVector3D) {-up.x, -up.y, -up.z};
	OGLVector3D_Cross(&nose, &down, &left);

			/* ROCKET AND DOOR */

	rocket->Coord = (OGLPoint3D) {p.x - nose.x * 900 * ROCKET_SIZE, p.y - nose.y * 900 * ROCKET_SIZE + 14.0f * sinf(gIntroTimer * 2.3f), p.z - nose.z * 900 * ROCKET_SIZE};
	SetAxes(rocket, left, nose, down);

	door->Coord = RocketPoint(rocket, ROCKET_DOOR_Y, ROCKET_DOOR_Z);
	SetAxes(door, left, nose, down);

			/* CAMERA */

			// close to the rocket first, then it lets it go to the planet

	float k = ClampFloat((t - .2f) / .28f, 0, 1);
	k = k * k * (3.0f - 2.0f * k);
	OGLPoint3D close = RocketPoint(rocket, 1050, 0);
	OGLPoint3D from = {LerpFloat(close.x + 420.0f - 900.0f * t, 0, k), LerpFloat(close.y + 260.0f, 150, k), LerpFloat(close.z + 900.0f, 0, k)};
	OGLPoint3D to = {LerpFloat(close.x - 60.0f, p.x * .6f, k), LerpFloat(close.y - 40.0f, p.y * .6f - 60.0f, k), LerpFloat(close.z, p.z, k)};
	OGL_UpdateCameraFromTo(&from, &to);

			/* AUDIO */

	if (rocket->EffectChannel != -1)
		Update3DSoundChannel(EFFECT_ROCKET, &rocket->EffectChannel, &rocket->Coord);
	else
		rocket->EffectChannel = PlayEffect_Parms3D(EFFECT_ROCKET, &rocket->Coord, NORMAL_CHANNEL_RATE, .4f);
}


/************ DRAW INTRO FLAME ************************/

static void DrawIntroFlame(ObjNode *theNode)
{
	const ObjNode* rocket = theNode->ChainHead;
	const OGLMatrix4x4* m = &rocket->BaseTransformMatrix;
	float k = 1.0f / ROCKET_SIZE, flick = .85f + .15f * sinf(gIntroTimer * 60.0f);
	OGLVector3D x = {m->value[M00] * k, m->value[M10] * k, m->value[M20] * k};
	OGLVector3D z = {m->value[M02] * k, m->value[M12] * k, m->value[M22] * k};
	OGLVector3D back = {-m->value[M01] * k, -m->value[M11] * k, -m->value[M21] * k};
	OGLPoint3D p = RocketPoint(rocket, 330, 0);

	OGL_PushState();
	OGL_DisableLighting();
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_CULL_FACE);
	glEnable(GL_BLEND);
	glDepthMask(GL_FALSE);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	DrawFlame(p, back, x, z, 230 * ROCKET_SIZE, 1500 * ROCKET_SIZE * flick, (OGLColorRGBA) {.3f, .55f, 1, .8f}, (OGLColorRGBA) {.3f, .3f, 1, .5f});
	DrawFlame(p, back, x, z, 120 * ROCKET_SIZE, 950 * ROCKET_SIZE * flick, (OGLColorRGBA) {1, 1, 1, 1}, (OGLColorRGBA) {.6f, .9f, 1, .8f});
	SetColor4f(1, 1, 1, 1);
	OGL_PopState();
}


/********************* MOVE PLANET ******************************/

static void MovePlanet(ObjNode *theNode)
{
ObjNode	*glow = theNode->ChainNode;
ObjNode	*clouds = glow->ChainNode;

	theNode->TextureTransformU -= gFramesPerSecondFrac * .01f;

	if (clouds)
		clouds->TextureTransformU -= gFramesPerSecondFrac * .015f;

}


/************************ MOVE STAR *************************/

static void MoveStar(ObjNode *theNode)
{
float	fps = gFramesPerSecondFrac;

	theNode->SpecialF[0] += fps * 2.0f;

	theNode->ColorFilter.a = .3f + (sin(theNode->SpecialF[0]) + 1.0f) * .5f;

}














