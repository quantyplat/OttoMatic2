// STORY.C
// Messages between the Earth and Otto, typed on the computer of his ship.
// This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"

/****************************/
/*    CONSTANTS             */
/****************************/

		// places on the 640 x 480 screen: same as in tools/make_story.py

#define	kScreenLeft			(-300.0f)
#define	kScreenTop			(-208.0f)
#define	kScreenRight		150.0f
#define	kScreenBottom		84.0f
#define	kWindowX			236.0f
#define	kWindowY			(-128.0f)
#define	kWindowRadius		78.0f

#define	MARGIN				16.0f
#define	BODY_SCALE			.75f
#define	LETTERS_PER_SECOND	42.0f
#define	MAX_LETTERS			1200
#define	OTTO_ROT			.45f

enum
{
	CABIN_ObjType_Wall,
	CABIN_ObjType_Desk,
};

typedef struct
{
	LocStrID	title;
	LocStrID	firstParagraph;
	int			numParagraphs;
	float		planetScale;						// size of the planet in the porthole
	float		planetSpeed;						// how fast it gets nearer or farther
	Boolean		ottoTypes;							// otherwise he just reads
} StoryDef;

static const StoryDef kStories[NUM_STORIES] =
{
	[STORY_BRIEFING]	= {STR_BRIEFING_TITLE,	STR_BRIEFING_1,	5,	50,		1.0f,	false},
	[STORY_REPORT]		= {STR_REPORT_TITLE,	STR_REPORT_1,	4,	100,	-1.5f,	true},
};

/*********************/
/*    VARIABLES      */
/*********************/

static const StoryDef*	gStory;
static char				gText[MAX_LETTERS];			// the whole message, broken into lines
static int				gTextLength;				// in letters, not bytes
static float			gTypedLetters;
static int				gShownLetters;
static float			gStoryTimer;


/******************* WRAP TEXT *********************/
//
// Appends text to out, starting a new line when the next word would leave the screen.
//

void WrapText(const char* text, float maxWidth, char* out, size_t outSize)
{
	static char		line[MAX_LETTERS];

	line[0] = '\0';

	while (*text)
	{
		char	word[128];
		size_t	n = 0;
		while (*text && *text != ' ' && n < sizeof(word)-1)
			word[n++] = *text++;
		word[n] = '\0';
		while (*text == ' ')
			text++;

		static char longer[MAX_LETTERS + sizeof(word)];
		SDL_snprintf(longer, sizeof(longer), "%s%s%s", line, line[0] ? " " : "", word);

		if (line[0] && TextMesh_GetCharX(longer, MAX_LETTERS) > maxWidth)
		{
			SDL_strlcat(out, line, outSize);
			SDL_strlcat(out, "\n", outSize);
			SDL_strlcpy(line, word, sizeof(line));
		}
		else
			SDL_strlcpy(line, longer, sizeof(line));
	}

	SDL_strlcat(out, line, outSize);
	SDL_strlcat(out, "\n", outSize);
}


/******************* MOVE TYPED TEXT *********************/

static void MoveTypedText(ObjNode* theNode)
{
	if (gStoryTimer < 1.2f)									// wait for the fade in
		return;

	gTypedLetters = SDL_min(gTypedLetters + gFramesPerSecondFrac * LETTERS_PER_SECOND, (float) gTextLength);

	int letters = (int) gTypedLetters;
	if (letters == gShownLetters)
		return;

	if (letters / 3 != gShownLetters / 3 && letters < gTextLength)
		PlayEffect_Parms(EFFECT_WEAPONCLICK, FULL_CHANNEL_VOLUME / 4, FULL_CHANNEL_VOLUME / 4, NORMAL_CHANNEL_RATE * 3 / 2 + (MyRandomLong() & 0x3fff));

	gShownLetters = letters;

			/* COPY THAT MANY LETTERS, KEEPING UTF-8 SEQUENCES WHOLE */

	static char typed[MAX_LETTERS + 4];
	int bytes = 0;
	for (int i = 0; gText[bytes] && (i < letters || (gText[bytes] & 0xC0) == 0x80); )
	{
		bytes++;
		if ((gText[bytes] & 0xC0) != 0x80)
			i++;
		if (i >= letters)
			break;
	}
	SDL_memcpy(typed, gText, bytes);
	SDL_strlcpy(typed + bytes, letters < gTextLength ? "_" : "", 4);

	TextMesh_Update(typed, kTextMeshAlignLeft, theNode);
}


/******************* MOVE HINT *********************/

static void MoveHint(ObjNode* theNode)
{
	theNode->ColorFilter.a = gTypedLetters >= gTextLength ? .6f + .35f * sinf(gStoryTimer * 4.0f) : 0.0f;
}


/******************* MOVE OTTO *********************/

static void MoveStoryOtto(ObjNode* otto)
{
	if (otto->Skeleton->AnimNum == PLAYER_ANIM_PICKUPANDHOLDMAGNET)			// a hand over the keys
	{
		if (gTypedLetters >= gTextLength)
			MorphToSkeletonAnim(otto->Skeleton, PLAYER_ANIM_STAND, 4);
		else if (gTypedLetters > 0)
		{
			otto->Rot.y = OTTO_ROT + .05f * sinf(gStoryTimer * 9.0f);
			otto->Coord.y = otto->InitCoord.y - 2.5f * fabsf(sinf(gStoryTimer * 21.0f));
			UpdateObjectTransforms(otto);
		}
	}

	UpdateRobotHands(otto);
}


/******************* DRAW PLANET IN PORTHOLE *********************/

static void DrawPortholePlanet(ObjNode* theNode)
{
	(void) theNode;

	float size = SDL_clamp(gStory->planetScale + gStory->planetSpeed * gStoryTimer, 20.0f, 105.0f);

	OGL_PushState();
	SetInfobarSpriteState(true);
	DrawInfobarSprite2(kWindowX - size * .5f, kWindowY - size * .5f, size, SPRITE_GROUP_STORY, STORY_SObjType_Zaffira);
	OGL_PopState();
}


/******************* SETUP *********************/

static void SetupStoryScreen(void)
{
	FSSpec				spec;
	OGLSetupInputType	viewDef;

			/* THE MESSAGE */

	gText[0] = '\0';
	for (int i = 0; i < gStory->numParagraphs; i++)
		WrapText(Localize(gStory->firstParagraph + i), (kScreenRight - kScreenLeft - 2 * MARGIN) / (.5f * BODY_SCALE), gText, sizeof(gText));

	gTextLength = 0;
	for (const char* c = gText; *c; c++)
		gTextLength += (*c & 0xC0) != 0x80;

	gTypedLetters = 0;
	gShownLetters = 0;
	gStoryTimer = 0;

			/* VIEW */

	OGL_NewViewDef(&viewDef);
	viewDef.view.clearColor		= (OGLColorRGBA) {0,0,0,1};
	viewDef.camera.fov			= 1.0f;						// tools/make_story.py depends on these
	viewDef.camera.hither		= 20;
	viewDef.camera.yon			= 3000;
	viewDef.camera.from			= (OGLPoint3D) {0,0,0};
	viewDef.camera.to			= (OGLPoint3D) {0,0,-1000};
	viewDef.lights.ambientColor	= (OGLColorRGBA) {.42f, .45f, .52f, 1};
	viewDef.lights.fillDirection[0] = (OGLVector3D) {.5f, -.6f, -.6f};
	OGL_SetupWindow(&viewDef);

			/* ART */

	InitEffects();
	LoadSpriteGroup(SPRITE_GROUP_SPHEREMAPS, SPHEREMAP_SObjType_COUNT, "spheremap");
	LoadSpriteGroup(SPRITE_GROUP_STORY, STORY_SObjType_COUNT, "story");

	FSMakeFSSpec(gDataSpec.vRefNum, gDataSpec.parID, ":Models:cabin.bg3d", &spec);
	ImportBG3D(&spec, MODEL_GROUP_LEVELSPECIFIC);
	FSMakeFSSpec(gDataSpec.vRefNum, gDataSpec.parID, ":Models:global.bg3d", &spec);
	ImportBG3D(&spec, MODEL_GROUP_GLOBAL);

	LoadASkeleton(SKELETON_TYPE_OTTO);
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

	NewObjectDefinitionType planetDef =
	{
		.genre	= CUSTOM_GENRE,
		.slot	= 20,
		.scale	= 1,
	};
	MakeNewObject(&planetDef)->CustomDrawFunction = DrawPortholePlanet;

			/* OTTO AT THE KEYBOARD */

	NewObjectDefinitionType ottoDef =
	{
		.type		= SKELETON_TYPE_OTTO,
		.animNum	= PLAYER_ANIM_STAND,
		.coord		= {168, -98, -395},
		.slot		= PLAYER_SLOT,
		.moveCall	= MoveStoryOtto,
		.rot		= OTTO_ROT,
		.scale		= 1,
	};
	ObjNode* otto = MakeNewSkeletonObject(&ottoDef);
	if (gStory->ottoTypes)
	{
		SetSkeletonAnim(otto->Skeleton, PLAYER_ANIM_PICKUPANDHOLDMAGNET);
		SetSkeletonAnimTime(otto->Skeleton, .95f);
	}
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

			/* TEXT */

	NewObjectDefinitionType textDef =
	{
		.coord	= {kScreenLeft + MARGIN, kScreenTop + 22, 0},
		.scale	= .95f,
		.slot	= SPRITE_SLOT,
	};
	ObjNode* title = TextMesh_New(Localize(gStory->title), kTextMeshAlignLeft, &textDef);
	title->ColorFilter = (OGLColorRGBA) {1, .8f, .3f, 1};

	textDef.coord.y += 32;
	textDef.scale = BODY_SCALE;
	textDef.moveCall = MoveTypedText;
	TextMesh_New("", kTextMeshAlignLeft, &textDef);

	textDef.coord = (OGLPoint3D) {(kScreenLeft + kScreenRight) * .5f, kScreenBottom - 24, 0};
	textDef.scale = .55f;
	textDef.moveCall = MoveHint;
	TextMesh_New(Localize(STR_STORY_CONTINUE), kTextMeshAlignCenter, &textDef)->ColorFilter.a = 0;
}


/******************* DO STORY SCREEN *********************/
//
// The first press shows the whole message, the next one closes it.
//

void DoStoryScreen(int story)
{
	if (gSkipFluff)
		return;

	gStory = &kStories[story];

	SetupStoryScreen();
	MakeFadeEvent(true, 1.0);
	MyFlushEvents();
	UpdateInput();
	CalcFramesPerSecond();

	while (true)
	{
		CalcFramesPerSecond();
		UpdateInput();
		gStoryTimer += gFramesPerSecondFrac;
		MoveObjects();
		OGL_DrawScene(DrawObjects);

		if (UserWantsOut())
		{
			if (gTypedLetters >= gTextLength)
				break;
			gStoryTimer = SDL_max(gStoryTimer, 1.2f);
			gTypedLetters = gTextLength;
		}
	}

	OGL_FadeOutScene(DrawObjects, NULL);

			/* CLEANUP */

	MyFlushEvents();
	StopAllEffectChannels();
	DeleteAllObjects();
	FreeAllSkeletonFiles(-1);
	DisposeEffects();
	DisposeAllSpriteGroups();
	DisposeAllBG3DContainers();
	OGL_DisposeWindowSetup();
	Pomme_FlushPtrTracking(true);

	gPlayerInfo.objNode = nil;
	gPlayerInfo.leftHandObj = nil;
	gPlayerInfo.rightHandObj = nil;
}
