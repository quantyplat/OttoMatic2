/****************************/
/*    NEW GAME - MAIN 		*/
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

static void PlayArea(void);
static void PlayGame(void);


/****************************/
/*    CONSTANTS             */
/****************************/

#define	NORMAL_GRAVITY	5200.0f


#define	DEFAULT_ANAGLYPH_R	0xd8
#define	DEFAULT_ANAGLYPH_G	0x90
#define	DEFAULT_ANAGLYPH_B	0xff


static const short kLevelSongs[NUM_LEVELS] =
{
	[LEVEL_NUM_FARM]		= SONG_FARM,
	[LEVEL_NUM_BLOB]		= SONG_SLIME,
	[LEVEL_NUM_BLOBBOSS]	= SONG_SLIMEBOSS,
	[LEVEL_NUM_CLOUD]		= SONG_CLOUD,
	[LEVEL_NUM_APOCALYPSE]	= SONG_APOCALYPSE,
	[LEVEL_NUM_JUNGLE]		= SONG_JUNGLE,
	[LEVEL_NUM_JUNGLEBOSS]	= SONG_JUNGLEBOSS,
	[LEVEL_NUM_FIREICE]		= SONG_FIREICE,
	[LEVEL_NUM_SAUCER]		= SONG_SAUCER,
	[LEVEL_NUM_BRAINBOSS]	= SONG_BRAINBOSS,
	[LEVEL_NUM_ZAFFIRA]		= SONG_JUNGLE,
	[LEVEL_NUM_RUBINA]		= SONG_APOCALYPSE,
	[LEVEL_NUM_SMERALDA]	= SONG_FARM,
	[LEVEL_NUM_AMBRA]		= SONG_FIREICE,
	[LEVEL_NUM_OPALE]		= SONG_CLOUD,
	[LEVEL_NUM_SONSHIP]		= SONG_SAUCER,
	[LEVEL_NUM_STORM]		= SONG_SLIME,
	[LEVEL_NUM_THRONE]		= SONG_SAUCER,
	[LEVEL_NUM_TUNNEL]		= SONG_BRAINBOSS,
	[LEVEL_NUM_ROME]		= SONG_FARM,
};


/****************************/
/*    VARIABLES             */
/****************************/

Boolean				gG4 = true;
Boolean				gIsInGame = false;
Boolean				gSkipFluff = false;

float				gGravity = NORMAL_GRAVITY;

Byte				gDebugMode = 0;				// 0 == none, 1 = fps, 2 = all

uint32_t			gAutoFadeStatusBits;

OGLSetupOutputType		*gGameViewInfoPtr = nil;

PrefsType			gGamePrefs;

OGLVector3D			gWorldSunDirection = { .5, -.35, .8};		// also serves as lense flare vector
OGLColorRGBA		gFillColor1 = { .9, .9, 0.85, 1};
OGLColorRGBA		gApocalypseColor = {.6, .6, .7,1};
OGLColorRGBA		gFireIceColor = {.7, .6, .6,1};

uint32_t			gGameFrameNum = 0;

Boolean				gPlayingFromSavedGame = false;
Boolean				gGameOver = false;
Boolean				gLevelCompleted = false;
float				gLevelCompletedCoolDownTimer = 0;

int					gLevelNum = 0;

short				gBestCheckpointNum;
OGLPoint2D			gBestCheckpointCoord;
float				gBestCheckpointAim;

uint32_t			gScore;
uint32_t			gLoadedScore;




//======================================================================================
//======================================================================================
//======================================================================================



/****************** TOOLBOX INIT  *****************/
//
// Note: the preferences are loaded in Main.cpp
//

void ToolBoxInit(void)
{
	SetFullscreenMode(true);

	OGL_Boot();

 	InitInput();

	LoadLocalizedStrings(gGamePrefs.language);

	MyFlushEvents();
}


/********** INIT DEFAULT PREFS ******************/

void InitDefaultPrefs(void)
{
	SDL_memset(&gGamePrefs, 0, sizeof(gGamePrefs));

	gGamePrefs.language						= LANGUAGE_ENGLISH;				// other languages: in the settings
	gGamePrefs.fullscreen					= true;
	gGamePrefs.vsync						= true;
	gGamePrefs.uiCentering					= false;
	gGamePrefs.uiScaleLevel					= DEFAULT_UI_SCALE_LEVEL;
	gGamePrefs.autoAlignCamera				= true;
	gGamePrefs.displayNumMinus1				= 0;
	gGamePrefs.antialiasingLevel			= 0;
	gGamePrefs.music						= true;
	gGamePrefs.playerRelControls			= false;
	gGamePrefs.mouseControlsOtto			= true;
	gGamePrefs.snappyCameraControl			= true;
	gGamePrefs.mouseSensitivityLevel		= DEFAULT_MOUSE_SENSITIVITY_LEVEL;
	gGamePrefs.anaglyphMode					= ANAGLYPH_OFF;
	gGamePrefs.anaglyphCalibrationRed		= DEFAULT_ANAGLYPH_R;
	gGamePrefs.anaglyphCalibrationGreen		= DEFAULT_ANAGLYPH_G;
	gGamePrefs.anaglyphCalibrationBlue		= DEFAULT_ANAGLYPH_B;
	gGamePrefs.doAnaglyphChannelBalancing	= true;
	gGamePrefs.gamepadRumble				= true;

	for (int i = 0; i < NUM_REMAPPABLE_NEEDS; i++)
	{
		gGamePrefs.remappableKeys[i] = kDefaultKeyBindings[i];
	}
}






#pragma mark -

/******************** PLAY GAME ************************/

static void PlayGame(void)
{
			/***********************/
			/* GAME INITIALIZATION */
			/***********************/

	gDoDeathExit = false;

	if (gLevelNum == LEVEL_NUM_ZAFFIRA && !gPlayingFromSavedGame)
		DoPrologue();						// what happened in the first game

	InitPlayerInfo_Game();					// init player info for entire game
	InitHelpMessages();						// init all help messages


			/*********************************/
			/* PLAY THRU LEVELS SEQUENTIALLY */
			/*********************************/

	for (;gLevelNum < NUM_LEVELS; gLevelNum++)
	{
				/* KICK OFF MUSIC */

		PlaySong(kLevelSongs[gLevelNum], 0);

				/* DO LEVEL INTRO */

		if (gLevelNum == LEVEL_NUM_ZAFFIRA)
			DoStoryScreen(STORY_BRIEFING);

		if (gLevelNum == LEVEL_NUM_TUNNEL)				// it does everything by itself
		{
			PlayTunnel();
			if (gGameOver)
			{
				DoLoseScreen();
				break;
			}
			DoBonusScreen();
			continue;
		}

		DoLevelIntro();

		if (gLevelNum == LEVEL_NUM_AMBRA)
			DoAmbraArrival();

		MyFlushEvents();


	        /* LOAD ALL OF THE ART & STUFF */

		InitArea();


			/***********/
	        /* PLAY IT */
	        /***********/

		PlayArea();

			/* CLEANUP LEVEL */

		MyFlushEvents();
		CleanupLevel();


			/***************/
			/* SEE IF LOST */
			/***************/

		if (gGameOver)									// bail out if game has ended
		{
			DoLoseScreen();
			break;
		}


		if (gLevelNum == LEVEL_NUM_ZAFFIRA)
			DoStoryScreen(STORY_REPORT);
		else if (gLevelNum == LEVEL_NUM_AMBRA)
			DoAmbraEscape();
		else if (gLevelNum == LEVEL_NUM_SONSHIP)
			DoShipReturn();
		else if (gLevelNum == LEVEL_NUM_ROME)			// the end of the story
		{
			DoNewsScreen();
			break;
		}


		/* DO END-LEVEL BONUS SCREEN */

		DoBonusScreen();
	}


			/* DO HIGH SCORES */

	NewScore();
}




/**************** PLAY AREA ************************/

static void PlayArea(void)
{

			/* PREP STUFF */

	CaptureMouse(true);
	UpdateInput();
	CalcFramesPerSecond();
	CalcFramesPerSecond();
	gDisableHiccupTimer = true;
	gIsInGame = true;

	MakeFadeEvent(true, 1.0);

		/******************/
		/* MAIN GAME LOOP */
		/******************/

	while(true)
	{
				/* GET CONTROL INFORMATION FOR THIS FRAME */
				//
				// Also gathers frame rate info for the net clients.
				//


		UpdateInput();									// read local keys

				/* MOVE OBJECTS */

		MoveEverything();


			/* UPDATE THE TERRAIN */

		DoPlayerTerrainUpdate(gPlayerInfo.camera.cameraLocation.x, gPlayerInfo.camera.cameraLocation.z);


			/* DRAW IT ALL */


		OGL_DrawScene(DrawObjects);



			/**************/
			/* MISC STUFF */
			/**************/

			/* SEE IF PAUSED */

		if (GetNewNeedState(kNeed_UIPause) || IsCmdQPressed())
		{
			CaptureMouse(false);
			DoPaused();
			CaptureMouse(true);
		}

		CalcFramesPerSecond();

		gGameFrameNum++;

#if !_DEBUG
		if (GetKeyState(SDL_SCANCODE_GRAVE))							// cheat key
#endif
		{
			if (GetNewKeyState(SDL_SCANCODE_F9))						// goto checkpoint
			{
				DoWarpCheat();
			}
			else if (GetNewKeyState(SDL_SCANCODE_F10))					// win level cheat
			{
				break;
			}
		}

				/* SEE IF TRACK IS COMPLETED */

		if (gGameOver)													// if we need immediate abort, then bail now
			break;

		if (gLevelCompleted)
		{
			gLevelCompletedCoolDownTimer -= gFramesPerSecondFrac;		// game is done, but wait for cool-down timer before bailing
			if (gLevelCompletedCoolDownTimer <= 0.0f)
				break;
		}

		gDisableHiccupTimer = false;									// reenable this after the 1st frame

	}

	gIsInGame = false;

	OGL_FadeOutScene(DrawObjects, PausedUpdateCallback);


	CaptureMouse(false);

}


/****************** DRAW AREA EXTRA STUFF *******************************/

static void DrawAreaExtraStuff(ObjNode* theNode)
{
	(void) theNode;

			/* DRAW MISC */

	DrawShards();												// draw shards
	DrawVaporTrails();											// draw vapor trails
	DrawLensFlare();											// draw lens flare
	DrawInfobar();												// draw infobar last
	DrawDeathExit();											// draw death exit stuff
}


/******************** MOVE EVERYTHING ************************/

void MoveEverything(void)
{
float	fps = gFramesPerSecondFrac;

	MoveVaporTrails();
	MoveObjects();
	MoveSplineObjects();
	MoveShards();
	UpdateCamera();								// update camera

	/* LEVEL SPECIFIC UPDATES */

	switch(gLevelNum)
	{
		case	LEVEL_NUM_BLOB:
				MO_Object_OffsetUVs(gBG3DGroupList[MODEL_GROUP_LEVELSPECIFIC][SLIME_ObjType_BumperBubble], fps * .3, 0);	// scroll bumper bubble
				MO_Geometry_OffserUVs(MODEL_GROUP_LEVELSPECIFIC, SLIME_ObjType_BlobArrow, 0, fps * -.4, 0);	// scroll arrow texture
				break;

		case	LEVEL_NUM_BLOBBOSS:
				gSpinningPlatformRot += SPINNING_PLATFORM_SPINSPEED * fps;
				if (gSpinningPlatformRot > PI2)																			// wrap back rather than getting bigger and bigger
					gSpinningPlatformRot -= PI2;

				MO_Geometry_OffserUVs(MODEL_GROUP_LEVELSPECIFIC, BLOBBOSS_ObjType_Tube_Bent, 2,  	0, -fps);			// scroll pipe slime texutre ooze
				MO_Geometry_OffserUVs(MODEL_GROUP_LEVELSPECIFIC, BLOBBOSS_ObjType_Tube_Loop1, 2,  	0, fps);
				MO_Geometry_OffserUVs(MODEL_GROUP_LEVELSPECIFIC, BLOBBOSS_ObjType_Tube_Loop2, 1,  	0, fps);
				MO_Geometry_OffserUVs(MODEL_GROUP_LEVELSPECIFIC, BLOBBOSS_ObjType_Tube_Straight1,1, 0, -fps);
				MO_Geometry_OffserUVs(MODEL_GROUP_LEVELSPECIFIC, BLOBBOSS_ObjType_Tube_Straight2,1, 0, -fps);

				MO_Geometry_OffserUVs(MODEL_GROUP_LEVELSPECIFIC, BLOBBOSS_ObjType_TubeSegment,1, 0, -fps);
				break;

		case	LEVEL_NUM_CLOUD:
				UpdateZigZagSlats();
				break;

		case	LEVEL_NUM_ZAFFIRA:
				UpdateZaffira();
				break;

		case	LEVEL_NUM_RUBINA:
				UpdateRubina();
				break;

		case	LEVEL_NUM_SMERALDA:
				UpdateSmeralda();
				break;

		case	LEVEL_NUM_AMBRA:
				UpdateAmbra();
				break;

		case	LEVEL_NUM_OPALE:
				UpdateOpale();
				break;

		case	LEVEL_NUM_SONSHIP:
				UpdateSonShip();
				break;

		case	LEVEL_NUM_STORM:
				UpdateStorm();
				break;

		case	LEVEL_NUM_THRONE:
				UpdateThrone();
				break;

		case	LEVEL_NUM_ROME:
				UpdateRome();
				break;

	}

}


/***************** INIT AREA ************************/

void InitArea(void)
{
OGLSetupInputType	viewDef;
DeformationType		defData;



			/* INIT SOME PRELIM STUFF */

	gGameFrameNum 		= 0;
	gGameOver 			= false;
	gLevelCompleted 	= false;
	gBestCheckpointNum	= -1;
	gHideInfobar		= false;
	gSceneCamera		= false;


	gPlayerInfo.objNode = nil;
	gPlayerInfo.didCheat = false;
	gPlayerInfo.isTeleporting = false;




			/*************/
			/* MAKE VIEW */
			/*************/



			/* SETUP VIEW DEF */

	OGL_NewViewDef(&viewDef);

	viewDef.camera.hither 			= 50;
	viewDef.camera.yon 				= (SUPERTILE_ACTIVE_RANGE * SUPERTILE_SIZE * TERRAIN_POLYGON_SIZE) * .95f;
	viewDef.camera.fov 				= GAME_FOV;


	switch(gLevelNum)
	{
		case	LEVEL_NUM_BLOB:
				viewDef.camera.yon				*= .6f;								// bring in the yon
				viewDef.styles.useFog			= true;
				viewDef.view.clearColor.r 		= .8;
				viewDef.view.clearColor.g 		= .6;
				viewDef.view.clearColor.b		= .8;
				viewDef.view.clearBackBuffer	= true;
				viewDef.styles.fogStart			= viewDef.camera.yon * .1f;
				viewDef.styles.fogEnd			= viewDef.camera.yon * .95f;
				gDrawLensFlare = true;
				break;


		case	LEVEL_NUM_BLOBBOSS:
				viewDef.styles.useFog			= true;
				viewDef.view.clearColor.r 		= .17;
				viewDef.view.clearColor.g 		= .05;
				viewDef.view.clearColor.b		= .29;
				viewDef.view.clearBackBuffer	= true;
				viewDef.styles.fogStart			= viewDef.camera.yon * .4f;
				viewDef.styles.fogEnd			= viewDef.camera.yon * 1.1f;
				gDrawLensFlare = false;
				break;

		case	LEVEL_NUM_APOCALYPSE:
				viewDef.styles.useFog			= true;
				viewDef.view.clearColor.r 		= 0;
				viewDef.view.clearColor.g 		= 0;
				viewDef.view.clearColor.b		= 0;
				viewDef.view.clearBackBuffer	= true;
				viewDef.styles.fogStart			= viewDef.camera.yon * .15f;
				viewDef.styles.fogEnd			= viewDef.camera.yon * 1.05f;
				gDrawLensFlare = false;
				break;

		case	LEVEL_NUM_CLOUD:
				viewDef.styles.useFog			= true;
				viewDef.view.clearColor.r 		= .686;
				viewDef.view.clearColor.g 		= .137;
				viewDef.view.clearColor.b		= .431;
				viewDef.view.clearBackBuffer	= false;
				viewDef.styles.fogStart			= viewDef.camera.yon * .3f;
				viewDef.styles.fogEnd			= viewDef.camera.yon * .8f;
				gDrawLensFlare = false;
				break;


		case	LEVEL_NUM_JUNGLE:
				viewDef.styles.useFog			= true;
				viewDef.view.clearColor.r 		= .6;
				viewDef.view.clearColor.g 		= .6;
				viewDef.view.clearColor.b		= .3;
				viewDef.view.clearBackBuffer	= false;
				viewDef.styles.fogStart			= viewDef.camera.yon * .4f;
				viewDef.styles.fogEnd			= viewDef.camera.yon * 1.1f;
				gDrawLensFlare = false;
				break;

		case	LEVEL_NUM_ZAFFIRA:
				viewDef.styles.useFog			= true;
				viewDef.view.clearColor.r 		= 112/255.0f;				// same color as the horizon in make_scenery.py
				viewDef.view.clearColor.g 		= 190/255.0f;
				viewDef.view.clearColor.b		= 236/255.0f;
				viewDef.view.clearBackBuffer	= false;
				viewDef.styles.fogStart			= viewDef.camera.yon * .3f;
				viewDef.styles.fogEnd			= viewDef.camera.yon * 1.15f;
				gDrawLensFlare = false;
				break;

		case	LEVEL_NUM_RUBINA:
				viewDef.camera.yon				*= .6f;						// the fog hides the rest
				viewDef.styles.useFog			= true;
				viewDef.view.clearColor.r 		= RUBINA_FOG_R;				// UpdateRubina changes the fog indoors
				viewDef.view.clearColor.g 		= RUBINA_FOG_G;
				viewDef.view.clearColor.b		= RUBINA_FOG_B;
				viewDef.view.clearBackBuffer	= true;
				viewDef.styles.fogStart			= RUBINA_FOG_START;
				viewDef.styles.fogEnd			= RUBINA_FOG_END;
				gDrawLensFlare = false;
				break;

		case	LEVEL_NUM_SMERALDA:
				viewDef.styles.useFog			= true;
				viewDef.view.clearColor.r 		= 156/255.0f;				// same color as the horizon in make_smeralda_models.py
				viewDef.view.clearColor.g 		= 212/255.0f;
				viewDef.view.clearColor.b		= 182/255.0f;
				viewDef.view.clearBackBuffer	= false;
				viewDef.styles.fogStart			= viewDef.camera.yon * .3f;
				viewDef.styles.fogEnd			= viewDef.camera.yon * 1.2f;
				gDrawLensFlare = false;
				break;

		case	LEVEL_NUM_AMBRA:
				viewDef.styles.useFog			= true;
				viewDef.view.clearColor.r 		= 20/255.0f;				// FOG in tools/make_ambra_models.py
				viewDef.view.clearColor.g 		= 13/255.0f;
				viewDef.view.clearColor.b		= 20/255.0f;
				viewDef.view.clearBackBuffer	= false;
				viewDef.styles.fogStart			= viewDef.camera.yon * .35f;
				viewDef.styles.fogEnd			= viewDef.camera.yon * 1.2f;
				gDrawLensFlare = false;
				break;

		case	LEVEL_NUM_SONSHIP:
				viewDef.styles.useFog			= false;
				viewDef.view.clearColor			= (OGLColorRGBA) {.03f, .02f, .08f, 1};
				gDrawLensFlare = false;
				break;

		case	LEVEL_NUM_OPALE:
				viewDef.styles.useFog			= true;
				viewDef.view.clearColor.r 		= 214/255.0f;				// MIST in tools/make_opale_models.py
				viewDef.view.clearColor.g 		= 208/255.0f;
				viewDef.view.clearColor.b		= 232/255.0f;
				viewDef.view.clearBackBuffer	= true;						// (the arrival of the ship shows what is beyond the edge)
				viewDef.styles.fogStart			= viewDef.camera.yon * .22f;
				viewDef.styles.fogEnd			= viewDef.camera.yon * 1.15f;
				gDrawLensFlare = false;
				break;

		case	LEVEL_NUM_ROME:
				viewDef.styles.useFog			= true;
				viewDef.view.clearColor			= (OGLColorRGBA) {226/255.0f, 206/255.0f, 190/255.0f, 1};	// FOG in tools/make_rome_models.py
				viewDef.view.clearBackBuffer	= true;
				viewDef.styles.fogStart			= viewDef.camera.yon * .4f;
				viewDef.styles.fogEnd			= viewDef.camera.yon * 1.15f;
				gDrawLensFlare = true;
				break;

		case	LEVEL_NUM_STORM:
		case	LEVEL_NUM_THRONE:
				viewDef.styles.useFog			= true;
				viewDef.view.clearColor			= (OGLColorRGBA) {104/255.0f, 84/255.0f, 158/255.0f, 1};	// FOG in tools/make_storm_models.py
				viewDef.view.clearBackBuffer	= true;
				viewDef.styles.fogStart			= viewDef.camera.yon * .25f;
				viewDef.styles.fogEnd			= viewDef.camera.yon * 1.1f;
				gDrawLensFlare = false;
				break;

		case	LEVEL_NUM_FIREICE:
				viewDef.styles.useFog			= true;
				viewDef.view.clearColor.r 		= 0;
				viewDef.view.clearColor.g 		= 0;
				viewDef.view.clearColor.b		= 0;
				viewDef.view.clearBackBuffer	= false;
				viewDef.styles.fogStart			= viewDef.camera.yon * .4f;
				viewDef.styles.fogEnd			= viewDef.camera.yon * 1.1f;
				gDrawLensFlare = false;
				break;

		case	LEVEL_NUM_SAUCER:
				viewDef.camera.yon				*= .8f;						// bring it in a little for this

				viewDef.styles.useFog			= true;
				viewDef.view.clearColor.r 		= .2;
				viewDef.view.clearColor.g 		= .4;
				viewDef.view.clearColor.b		= .7;
				viewDef.view.clearBackBuffer	= true;
				viewDef.styles.fogStart			= viewDef.camera.yon * .2f;
				viewDef.styles.fogEnd			= viewDef.camera.yon * .9f;
				gDrawLensFlare = false;
				break;

		case	LEVEL_NUM_BRAINBOSS:
				viewDef.camera.yon				*= .7f;								// bring in the yon
				viewDef.styles.useFog			= true;
				viewDef.view.clearColor.r 		= .1; //.4;
				viewDef.view.clearColor.g 		= 0; //.7;
				viewDef.view.clearColor.b		= 0; //.2;
				viewDef.view.clearBackBuffer	= true;
				viewDef.styles.fogStart			= viewDef.camera.yon * .6f;
				viewDef.styles.fogEnd			= viewDef.camera.yon * 1.0f;
				gDrawLensFlare = false;
				break;


		default:
				viewDef.styles.useFog			= false;
				viewDef.view.clearColor.r 		= .1;
				viewDef.view.clearColor.g 		= .5;
				viewDef.view.clearColor.b		= .1;
				viewDef.view.clearBackBuffer	= false;
				viewDef.styles.fogStart			= viewDef.camera.yon * .8f;
				viewDef.styles.fogEnd			= viewDef.camera.yon * 1.0f;
				gDrawLensFlare = true;
	}

		/**************/
		/* SET LIGHTS */
		/**************/

	switch(gLevelNum)
	{
		case	LEVEL_NUM_BLOBBOSS:
				gWorldSunDirection.x 	= .5;
				gWorldSunDirection.y 	= -.35;
				gWorldSunDirection.z 	= .8;
				OGLVector3D_Normalize(&gWorldSunDirection,&gWorldSunDirection);

				viewDef.lights.numFillLights 		= 1;
				viewDef.lights.ambientColor.r 		= .2;
				viewDef.lights.ambientColor.g 		= .2;
				viewDef.lights.ambientColor.b 		= .2;
				viewDef.lights.fillDirection[0] 	= gWorldSunDirection;
				viewDef.lights.fillColor[0] 		= gFillColor1;
				break;

		case	LEVEL_NUM_APOCALYPSE:
				gWorldSunDirection.x 	= .5;
				gWorldSunDirection.y 	= -.6;
				gWorldSunDirection.z 	= .8;
				OGLVector3D_Normalize(&gWorldSunDirection,&gWorldSunDirection);

				viewDef.lights.numFillLights 		= 1;
				viewDef.lights.ambientColor.r 		= .2;
				viewDef.lights.ambientColor.g 		= .2;
				viewDef.lights.ambientColor.b 		= .2;
				viewDef.lights.fillDirection[0] 	= gWorldSunDirection;
				viewDef.lights.fillColor[0] 		= gApocalypseColor;
				break;



		case	LEVEL_NUM_JUNGLE:
				gWorldSunDirection.x 	= .5;
				gWorldSunDirection.y 	= -.8;
				gWorldSunDirection.z 	= .8;
				OGLVector3D_Normalize(&gWorldSunDirection,&gWorldSunDirection);

				viewDef.lights.numFillLights 		= 1;
				viewDef.lights.ambientColor.r 		= .3;
				viewDef.lights.ambientColor.g 		= .3;
				viewDef.lights.ambientColor.b 		= .3;
				viewDef.lights.fillDirection[0] 	= gWorldSunDirection;
				viewDef.lights.fillColor[0] 		= gFillColor1;
				break;

		case	LEVEL_NUM_ZAFFIRA:
				gWorldSunDirection.x 	= .5;
				gWorldSunDirection.y 	= -.8;
				gWorldSunDirection.z 	= .6;
				OGLVector3D_Normalize(&gWorldSunDirection,&gWorldSunDirection);

				viewDef.lights.numFillLights 		= 1;
				viewDef.lights.ambientColor.r 		= .38;
				viewDef.lights.ambientColor.g 		= .44;
				viewDef.lights.ambientColor.b 		= .58;
				viewDef.lights.fillDirection[0] 	= gWorldSunDirection;
				viewDef.lights.fillColor[0] 		= (OGLColorRGBA){.74, .84, .95, 1};
				break;

		case	LEVEL_NUM_RUBINA:
				gWorldSunDirection.x 	= .4f;
				gWorldSunDirection.y 	= -.9f;
				gWorldSunDirection.z 	= -.5f;
				OGLVector3D_Normalize(&gWorldSunDirection,&gWorldSunDirection);

				viewDef.lights.numFillLights 		= 1;
				viewDef.lights.ambientColor.r 		= .56f;
				viewDef.lights.ambientColor.g 		= .48f;
				viewDef.lights.ambientColor.b 		= .48f;
				viewDef.lights.fillDirection[0] 	= gWorldSunDirection;
				viewDef.lights.fillColor[0] 		= (OGLColorRGBA){.72f, .64f, .62f, 1};
				break;

		case	LEVEL_NUM_SMERALDA:
				gWorldSunDirection.x 	= .5f;
				gWorldSunDirection.y 	= -.85f;
				gWorldSunDirection.z 	= -.45f;
				OGLVector3D_Normalize(&gWorldSunDirection,&gWorldSunDirection);

				viewDef.lights.numFillLights 		= 1;
				viewDef.lights.ambientColor.r 		= .46f;
				viewDef.lights.ambientColor.g 		= .54f;
				viewDef.lights.ambientColor.b 		= .46f;
				viewDef.lights.fillDirection[0] 	= gWorldSunDirection;
				viewDef.lights.fillColor[0] 		= (OGLColorRGBA){.86f, .92f, .74f, 1};
				break;

		case	LEVEL_NUM_AMBRA:
				gWorldSunDirection.x 	= .5f;
				gWorldSunDirection.y 	= -.8f;
				gWorldSunDirection.z 	= -.5f;
				OGLVector3D_Normalize(&gWorldSunDirection,&gWorldSunDirection);

				viewDef.lights.numFillLights 		= 1;
				viewDef.lights.ambientColor.r 		= .60f;
				viewDef.lights.ambientColor.g 		= .50f;
				viewDef.lights.ambientColor.b 		= .46f;
				viewDef.lights.fillDirection[0] 	= gWorldSunDirection;
				viewDef.lights.fillColor[0] 		= (OGLColorRGBA){.95f, .84f, .72f, 1};
				break;

		case	LEVEL_NUM_ROME:									// late afternoon, the sun from the west
				gWorldSunDirection = (OGLVector3D) {.62f, -.55f, -.5f};
				OGLVector3D_Normalize(&gWorldSunDirection,&gWorldSunDirection);

				viewDef.lights.numFillLights 		= 1;
				viewDef.lights.ambientColor 		= (OGLColorRGBA) {.60f, .56f, .58f, 1};
				viewDef.lights.fillDirection[0] 	= gWorldSunDirection;
				viewDef.lights.fillColor[0] 		= (OGLColorRGBA) {.92f, .80f, .62f, 1};
				break;

		case	LEVEL_NUM_STORM:
		case	LEVEL_NUM_THRONE:
				gWorldSunDirection = (OGLVector3D) {.55f, -.8f, -.45f};
				OGLVector3D_Normalize(&gWorldSunDirection,&gWorldSunDirection);

				viewDef.lights.numFillLights 		= 1;
				viewDef.lights.ambientColor 		= (OGLColorRGBA) {.60f, .56f, .78f, 1};
				viewDef.lights.fillDirection[0] 	= gWorldSunDirection;
				viewDef.lights.fillColor[0] 		= (OGLColorRGBA) {.62f, .62f, .66f, 1};
				break;

		case	LEVEL_NUM_SONSHIP:
				gWorldSunDirection = (OGLVector3D) {.25f, -1, -.35f};
				OGLVector3D_Normalize(&gWorldSunDirection,&gWorldSunDirection);

				viewDef.lights.numFillLights 		= 1;
				viewDef.lights.ambientColor 		= (OGLColorRGBA) {.74f, .68f, .84f, 1};
				viewDef.lights.fillDirection[0] 	= gWorldSunDirection;
				viewDef.lights.fillColor[0] 		= (OGLColorRGBA) {.55f, .52f, .60f, 1};
				break;

		case	LEVEL_NUM_OPALE:
				gWorldSunDirection.x 	= .75f;									// walls that face different ways have different shades
				gWorldSunDirection.y 	= -.7f;
				gWorldSunDirection.z 	= -.3f;
				OGLVector3D_Normalize(&gWorldSunDirection,&gWorldSunDirection);

				viewDef.lights.numFillLights 		= 1;
				viewDef.lights.ambientColor.r 		= .62f;
				viewDef.lights.ambientColor.g 		= .60f;
				viewDef.lights.ambientColor.b 		= .70f;
				viewDef.lights.fillDirection[0] 	= gWorldSunDirection;
				viewDef.lights.fillColor[0] 		= (OGLColorRGBA){.56f, .52f, .46f, 1};
				break;

		case	LEVEL_NUM_JUNGLEBOSS:
				gWorldSunDirection.x 	= .1;
				gWorldSunDirection.y 	= -.5;
				gWorldSunDirection.z 	= -1;
				OGLVector3D_Normalize(&gWorldSunDirection,&gWorldSunDirection);

				viewDef.lights.numFillLights 		= 1;
				viewDef.lights.ambientColor.r 		= .3;
				viewDef.lights.ambientColor.g 		= .3;
				viewDef.lights.ambientColor.b 		= .3;
				viewDef.lights.fillDirection[0] 	= gWorldSunDirection;
				viewDef.lights.fillColor[0] 		= gFillColor1;
				break;

		case	LEVEL_NUM_FIREICE:
				gWorldSunDirection.x 	= .5;
				gWorldSunDirection.y 	= -1;
				gWorldSunDirection.z 	= 0;
				OGLVector3D_Normalize(&gWorldSunDirection,&gWorldSunDirection);

				viewDef.lights.numFillLights 		= 1;
				viewDef.lights.ambientColor.r 		= .3;
				viewDef.lights.ambientColor.g 		= .3;
				viewDef.lights.ambientColor.b 		= .2;
				viewDef.lights.fillDirection[0] 	= gWorldSunDirection;
				viewDef.lights.fillColor[0]			= gFireIceColor;
				break;

		case	LEVEL_NUM_SAUCER:
				gWorldSunDirection.x 	= .5;
				gWorldSunDirection.y 	= -.35;
				gWorldSunDirection.z 	= -.8;
				OGLVector3D_Normalize(&gWorldSunDirection,&gWorldSunDirection);

				viewDef.lights.numFillLights 		= 1;
				viewDef.lights.ambientColor.r 		= .3;
				viewDef.lights.ambientColor.g 		= .25;
				viewDef.lights.ambientColor.b 		= .25;
				viewDef.lights.fillDirection[0] 	= gWorldSunDirection;
				viewDef.lights.fillColor[0] 		= gFillColor1;
				break;

		case	LEVEL_NUM_BRAINBOSS:
				gWorldSunDirection.x 	= -.5;
				gWorldSunDirection.y 	= -.7;
				gWorldSunDirection.z 	= .8;
				OGLVector3D_Normalize(&gWorldSunDirection,&gWorldSunDirection);

				viewDef.lights.numFillLights 		= 1;
				viewDef.lights.ambientColor.r 		= .3;
				viewDef.lights.ambientColor.g 		= .3;
				viewDef.lights.ambientColor.b 		= .3;
				viewDef.lights.fillDirection[0] 	= gWorldSunDirection;
				viewDef.lights.fillColor[0] 		= gFillColor1;
				break;

		default:

				gWorldSunDirection.x = .5;
				gWorldSunDirection.y = -.35;
				gWorldSunDirection.z = .8;
				OGLVector3D_Normalize(&gWorldSunDirection,&gWorldSunDirection);

				viewDef.lights.numFillLights 		= 1;
				viewDef.lights.ambientColor.r 		= .4;
				viewDef.lights.ambientColor.g 		= .4;
				viewDef.lights.ambientColor.b 		= .36;
				viewDef.lights.fillDirection[0] 	= gWorldSunDirection;
				viewDef.lights.fillColor[0] 		= gFillColor1;
	}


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
		gAnaglyphEyeSeparation 	= 40.0f;
	}




	OGL_SetupWindow(&viewDef);


			/**********************/
			/* SET AUTO-FADE INFO */
			/**********************/

	switch(gLevelNum)
	{
		case	LEVEL_NUM_BLOB:
				gAutoFadeStartDist = 0;						// no auto fade here - we gots fog
				break;

		case	LEVEL_NUM_APOCALYPSE:
				gAutoFadeStartDist	= gGameViewInfoPtr->yon * .75;
				gAutoFadeEndDist	= gGameViewInfoPtr->yon * .85f;
				break;

		case	LEVEL_NUM_SAUCER:
				gAutoFadeStartDist	= gGameViewInfoPtr->yon * .90;
				gAutoFadeEndDist	= gGameViewInfoPtr->yon * 1.0f;
				break;

		default:
				gAutoFadeStartDist	= gGameViewInfoPtr->yon * .80;
				gAutoFadeEndDist	= gGameViewInfoPtr->yon * .90f;

	}


	if (!gG4)												// bring it in a little for slow machines
	{
		gAutoFadeStartDist *= .85f;
		gAutoFadeEndDist *= .85f;
	}

	gAutoFadeRange_Frac	= 1.0f / (gAutoFadeEndDist - gAutoFadeStartDist);

	if (gAutoFadeStartDist != 0.0f)
		gAutoFadeStatusBits = STATUS_BIT_AUTOFADE;
	else
		gAutoFadeStatusBits = 0;



			/**********************/
			/* LOAD ART & TERRAIN */
			/**********************/
			//
			// NOTE: only call this *after* draw context is created!
			//

	LoadLevelArt();
	InitInfobar();
	gAlienSaucer = nil;

			/* INIT OTHER MANAGERS */

	InitEnemyManager();
	InitHumans();
	InitEffects();
	InitVaporTrails();
	InitItemsManager();
	InitSky();


			/* DRAW SHARDS, THE INFOBAR, ETC. AFTER ALL GAMEPLAY OBJECTS */

	NewObjectDefinitionType drawExtraDef =
	{
		.scale = 1,
		.genre = CUSTOM_GENRE,
		.flags = STATUS_BIT_DONTCULL,
		.slot = DRAWEXTRA_SLOT,
		.drawCall = DrawAreaExtraStuff
	};
	MakeNewObject(&drawExtraDef);



			/****************/
			/* INIT SPECIAL */
			/****************/

	gGravity = NORMAL_GRAVITY;					// assume normal gravity
	gTileSlipperyFactor = 0.0f;					// assume normal slippery

	switch(gLevelNum)
	{
		case	LEVEL_NUM_BLOB:

				gTileSlipperyFactor = .1f;

				/* INIT DEFORMATIONS */

				if (gG4)										// only do this on a G4 since we need the horsepower
				{
					defData.type 				= DEFORMATION_TYPE_JELLO;
					defData.amplitude 			= 15;
					defData.radius 				= 0;
					defData.speed 				= 200;
					defData.origin.x			= gTerrainUnitWidth;
					defData.origin.y			= 0;
					defData.oneOverWaveLength 	= 1.0f / 300.0f;
					NewSuperTileDeformation(&defData);

					defData.type 				= DEFORMATION_TYPE_JELLO;
					defData.amplitude 			= 10;
					defData.radius 				= 0;
					defData.speed 				= 300;
					defData.origin.x			= 0;
					defData.origin.y			= 0;
					defData.oneOverWaveLength 	= 1.0f / 200.0f;
					NewSuperTileDeformation(&defData);
				}
				break;

		case	LEVEL_NUM_BLOBBOSS:

				gGravity = NORMAL_GRAVITY*3/4;						// low gravity

					/* MAKE THE BLOB BOSS MACHINE */

				MakeBlobBossMachine();


				if (gG4)										// only do this on a G4 since we need the horsepower
				{
					/* INIT DEFORMATIONS */

					defData.type 				= DEFORMATION_TYPE_JELLO;
					defData.amplitude 			= 90;
					defData.radius 				= 0;
					defData.speed 				= 900;
					defData.origin.x			= gTerrainUnitWidth;
					defData.origin.y			= 0;
					defData.oneOverWaveLength 	= 1.0f / 300.0f;
					NewSuperTileDeformation(&defData);

					defData.type 				= DEFORMATION_TYPE_JELLO;
					defData.amplitude 			= 60;
					defData.radius 				= 0;
					defData.speed 				= 600;
					defData.origin.x			= 0;
					defData.origin.y			= 0;
					defData.oneOverWaveLength 	= 1.0f / 400.0f;
					NewSuperTileDeformation(&defData);
				}
				break;

		case	LEVEL_NUM_APOCALYPSE:
				InitZipLines();
				InitTeleporters();
				InitSpacePods();
				break;

		case	LEVEL_NUM_CLOUD:
				InitBumperCars();
				break;

		case	LEVEL_NUM_JUNGLEBOSS:
				InitJungleBossStuff();
				break;

		case	LEVEL_NUM_FIREICE:
				InitZipLines();
				break;

		case	LEVEL_NUM_BRAINBOSS:
				InitBrainBoss();
				break;

		case	LEVEL_NUM_RUBINA:
				InitRubina();
				break;

		case	LEVEL_NUM_SMERALDA:
				InitSmeralda();
				gMaxEnemies = 20;
				break;

		case	LEVEL_NUM_AMBRA:
				InitAmbra();
				gMaxEnemies = 20;
				break;

		case	LEVEL_NUM_OPALE:
				InitOpale();
				gMaxEnemies = 30;
				break;

		case	LEVEL_NUM_SONSHIP:
				InitSonShip();
				break;

		case	LEVEL_NUM_STORM:
				InitStorm();
				gMaxEnemies = 60;
				break;

		case	LEVEL_NUM_THRONE:
				InitThrone();
				gMaxEnemies = 40;
				break;

		case	LEVEL_NUM_ROME:
				InitRome();
				gMaxEnemies = 40;
				break;

		case	LEVEL_NUM_ZAFFIRA:
				InitZaffira();
				InitBlueAliens();
				gMaxEnemies = 40;							// room for the squad
				break;

	}

		/* INIT THE PLAYER & RELATED STUFF */

	PrimeWater();								// NOTE:  must do this before items get added since some items may be on the water
	InitPlayersAtStartOfLevel();				// NOTE:  this will also cause the initial items in the start area to be created

	PrimeSplines();
	PrimeFences();

			/* INIT CAMERAS */

	InitCamera();

	SDL_HideCursor();							// do this again to be sure!
 }


/**************** CLEANUP LEVEL **********************/

void CleanupLevel(void)
{
	SDL_memset(gRocketShipHotZone, 0, sizeof(gRocketShipHotZone));

	StopAllEffectChannels();
 	EmptySplineObjectList();
	DisposeInfobar();
	DeleteAllObjects();
	FreeAllSkeletonFiles(-1);
	DisposeVaporTrails();
	DisposeSuperTileMemoryList();
	DisposeTerrain();
	DisposeSky();
	DisposeEffects();
	DisposeAllSpriteGroups();
	DisposeFences();

	DisposeAllBG3DContainers();


	DisposeSoundBank(kLevelSoundBanks[gLevelNum]);

	OGL_DisposeWindowSetup();	// do this last!

	Pomme_FlushPtrTracking(true);

	gPlayerInfo.objNode = nil;
	gPlayerInfo.leftHandObj = nil;
	gPlayerInfo.rightHandObj = nil;

	gAlienSaucer = nil;
	gSaucerTarget = nil;
}

/************ CHEAT KEYS CHECKED AFTER LEGAL SCREEN ******************/

static void CheckBootCheats(void)
{
		/* SKIP FLUFF */

	if (GetKeyState(SDL_SCANCODE_F))
	{
		gSkipFluff = true;
	}

		/* TEST HIGH SCORE SCREEN: HOLD DOWN MINUS KEY AFTER LEGAL SCREEN */

	if (GetKeyState(SDL_SCANCODE_MINUS))
	{
		gScore = RandomRange(100, 65535);
		NewScore();
		return;
	}

		/* TEST WIN SCREEN */

	if (GetKeyState(SDL_SCANCODE_W))
	{
		DoWinScreen();
		return;
	}

		/* TEST LOSE SCREEN */

	if (GetKeyState(SDL_SCANCODE_L))
	{
		DoLoseScreen();
		return;
	}

		/* LEVEL CHEAT: HOLD DOWN NUMBER KEY AFTER LEGAL SCREEN */

	for (int i = 0; i < NUM_LEVELS-FIRST_LEVEL && i < 10; i++)
	{
		if (GetKeyState(SDL_SCANCODE_1 + i))	// scancodes 1,2,...,9,0 are contiguous
		{
			gLevelNum = FIRST_LEVEL + i;
			PlayGame();
			return;
		}
	}
}

/************************************************************/
/******************** PROGRAM MAIN ENTRY  *******************/
/************************************************************/


void GameMain(void)
{
				/**************/
				/* BOOT STUFF */
				/**************/

	ToolBoxInit();

			/* INIT SOME OF MY STUFF */

	InitSpriteManager();
	InitBG3DManager();
	InitObjectManager();
	InitWindowStuff();
	InitTerrainManager();
	InitSkeletonManager();
	InitSoundTools();
	TextMesh_LoadMetrics();


			/* INIT MORE MY STUFF */


	{
			/* INIT RANDOM SEED */

		unsigned long someLong;
		GetDateTime(&someLong);
		SetMyRandomSeed((uint32_t) someLong);
	}

	SDL_HideCursor();

	Pomme_FlushPtrTracking(false);

#if _DEBUG
	gDebugMode = 1;
#endif

		/* SHOW LEGAL SCREEN */

	DoLegalScreen();

		/* DO BOOT CHEATS */

	CheckBootCheats();

		/* MAIN LOOP */

	while(true)
	{
		MyFlushEvents();
		DoMainMenuScreen();

		PlayGame();
	}

}




