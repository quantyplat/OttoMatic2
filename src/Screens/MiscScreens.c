/****************************/
/*   	MISCSCREENS.C	    */
/* By Brian Greenstone      */
/* (c)2001 Pangea Software  */
/* (c)2023 Iliyas Jorio     */
/****************************/

#include "game.h"


/******************* FIRST SCREEN *********************/
//
// Logo of this game, and the game it comes from. Pictures made by tools/make_logo.py
//

enum
{
	TITLE_SObjType_Space,
	TITLE_SObjType_Logo,
	TITLE_SObjType_COUNT
};

static float gTitleClock;

static void DrawTitlePicture(ObjNode* theNode)
{
	(void) theNode;
	gTitleClock += gFramesPerSecondFrac;

	float drift = 1.0f + gTitleClock * .004f;										// slowly nearer
	float space = SDL_max(g2DLogicalWidth, g2DLogicalHeight * 2.0f) * drift;
	float logo = 500.0f;

	OGL_PushState();
	SetInfobarSpriteState(true);
	DrawInfobarSprite2(-space / 2, g2DLogicalHeight / 2 - space / 2, space, SPRITE_GROUP_LEVELSPECIFIC, TITLE_SObjType_Space);
	DrawInfobarSprite2(-logo / 2, -212.0f + 3.0f * sinf(gTitleClock * 1.4f), logo, SPRITE_GROUP_LEVELSPECIFIC, TITLE_SObjType_Logo);
	OGL_PopState();
}

void DoLegalScreen(void)
{
	float timeout = 8.0f;

			/* SETUP VIEW */

	OGLSetupInputType viewDef;
	OGL_NewViewDef(&viewDef);

	viewDef.camera.hither 			= 10;
	viewDef.camera.yon 				= 3000;
	viewDef.view.clearColor 		= (OGLColorRGBA) {0,0,0,1};
	viewDef.styles.useFog			= false;

	OGL_SetupWindow(&viewDef);

			/* CREATE OBJECTS */

	LoadSpriteGroup(SPRITE_GROUP_LEVELSPECIFIC, TITLE_SObjType_COUNT, "title");

	gTitleClock = 0;

	NewObjectDefinitionType imageDef =
	{
		.genre = CUSTOM_GENRE,
		.scale = 1,
		.slot = SPRITE_SLOT,
	};
	MakeNewObject(&imageDef)->CustomDrawFunction = DrawTitlePicture;

	static const struct { LocStrID text; const char* raw; float y, scale; OGLColorRGBA color; } kLines[] =
	{
		{STR_TITLE_BASED_ON, NULL,							134, .62f, {1, 1, 1, 1}},
		{STR_NULL, "github.com/quantyplat/OttoMatic2",		162, .62f, {1, .80f, .36f, 1}},
		{STR_TITLE_TRADEMARK, NULL,							210, .38f, {.75f, .85f, .92f, 1}},
	};
	for (int i = 0; i < (int) SDL_arraysize(kLines); i++)
	{
		NewObjectDefinitionType lineDef = { .coord = {0, kLines[i].y, 0}, .scale = kLines[i].scale, .slot = SPRITE_SLOT + 1 };
		ObjNode* line = TextMesh_New(kLines[i].raw ? kLines[i].raw : Localize(kLines[i].text), kTextMeshAlignCenter, &lineDef);
		line->ColorFilter = kLines[i].color;
	}

		/***********/
		/* SHOW IT */
		/***********/

	MakeFadeEvent(true, 1.0);
	UpdateInput();
	CalcFramesPerSecond();

	do
	{
		CalcFramesPerSecond();
		MoveObjects();
		OGL_DrawScene(DrawObjects);
		UpdateInput();

		timeout -= gFramesPerSecondFrac;
	} while (!UserWantsOut() && timeout > 0);

			/* FADE OUT */

	OGL_FadeOutScene(DrawObjects, NULL);

			/* CLEANUP */

	DeleteAllObjects();
	DisposeAllSpriteGroups();
	OGL_DisposeWindowSetup();
	Pomme_FlushPtrTracking(true);
}
