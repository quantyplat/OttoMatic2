// NEWSSCREEN.C
// The end of the story: the newspapers of the Earth fly onto a table, one after the other, and tell what happened. The pages are pictures made by
// tools/make_news.py, in English and in Italian; under them there is a line in the language of the game.
// This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"

#define	NUM_PAPERS			4
#define	FLY_TIME			1.15f
#define	PAPER_HEIGHT		392.0f

static int			gShown;										// how many papers have been thrown
static float		gNewsClock, gEndClock;
static ObjNode		*gCaption, *gHint, *gTheEnd;

static const struct { float x, y, rot; LocStrID text; } kPapers[NUM_PAPERS] =
{
	{-14, -30, -.07f, STR_NEWS_1}, {16, -26, .08f, STR_NEWS_2}, {-10, -30, -.035f, STR_NEWS_3}, {8, -28, .045f, STR_NEWS_4},
};


/******************* DRAW *********************/

static void DrawSheet(int sprite, float x, float y, float w, float h, float rot, float shade, float alpha)
{
	float c = cosf(rot), s = sinf(rot);
	static const float kCorners[4][2] = {{-.5f, -.5f}, {.5f, -.5f}, {.5f, .5f}, {-.5f, .5f}};

	if (sprite >= 0)
		MO_DrawMaterial(gSpriteGroupList[SPRITE_GROUP_LEVELSPECIFIC][sprite].materialObject);
	else
		glDisable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glColor4f(shade, shade, shade, alpha);
	glBegin(GL_QUADS);
	for (int i = 0; i < 4; i++)
	{
		float px = kCorners[i][0] * w, py = kCorners[i][1] * h;
		glTexCoord2f(kCorners[i][0] + .5f, kCorners[i][1] + .5f);
		glVertex3f(x + px * c - py * s, y + px * s + py * c, 0);
	}
	glEnd();
}

static void DrawPapers(ObjNode* theNode)
{
	(void) theNode;
	int first = gGamePrefs.language == LANGUAGE_ITALIAN ? 5 : 1;

	OGL_PushState();
	SetInfobarSpriteState(true);
	DrawSheet(0, 0, 0, 1240, 520, 0, 1, 1);

	for (int i = 0; i < gShown; i++)
	{
		float t = i == gShown - 1 ? ClampFloat(gNewsClock / FLY_TIME, 0, 1) : 1, back = 1.0f - t, k = back * back;
		float size = PAPER_HEIGHT * (1.0f + 1.6f * k) * (t < .12f ? t / .12f : 1), rot = kPapers[i].rot + k * 13.0f;		// it spins as in the old films
		float x = kPapers[i].x + 260.0f * k, y = kPapers[i].y - 120.0f * k, offset = 6.0f + 60.0f * k;
		DrawSheet(-1, x + offset, y + offset, size * .75f, size, rot, 0, .38f * (1.0f - .6f * k));
		DrawSheet(first + i, x, y, size * .75f, size, rot, 1, 1);
	}
	glDisable(GL_TEXTURE_2D);
	glColor4f(0, 0, 0, .62f);
	glBegin(GL_QUADS);
	glVertex3f(-1500, 176, 0);	glVertex3f(1500, 176, 0);	glVertex3f(1500, 226, 0);	glVertex3f(-1500, 226, 0);
	glEnd();
	if (gEndClock > 0.0f)
	{
		glColor4f(0, 0, 0, .78f * ClampFloat(gEndClock, 0, 1));
		glBegin(GL_QUADS);
		glVertex3f(-1500, -1500, 0);	glVertex3f(1500, -1500, 0);	glVertex3f(1500, 1500, 0);	glVertex3f(-1500, 1500, 0);
		glEnd();
	}
	SetColor4f(1, 1, 1, 1);
	OGL_PopState();
}


/******************* STEPS *********************/

static ObjNode* MakeText(LocStrID id, float y, float scale, float widest)
{
	NewObjectDefinitionType def = { .coord = {0, y, 0}, .scale = scale, .slot = SPRITE_SLOT + 12 };
	const char* s = Localize(id);
	float w = TextMesh_GetCharX(s, 9999) * .5f * scale;

	if (w > widest)
		def.scale *= widest / w;
	return TextMesh_New(s, kTextMeshAlignCenter, &def);
}

static void ThrowPaper(void)
{
	if (gCaption)
		DeleteObject(gCaption);
	gCaption = MakeText(kPapers[gShown].text, 199, .66f, 590);
	gCaption->ColorFilter = (OGLColorRGBA) {1, .95f, .8f, 0};
	gShown++;
	gNewsClock = 0;
	PlayEffect_Parms(EFFECT_THROWNSWOOSH, FULL_CHANNEL_VOLUME, FULL_CHANNEL_VOLUME, NORMAL_CHANNEL_RATE * 3 / 4);
}

void DoNewsScreen(void)
{
	OGLSetupInputType viewDef;
	Boolean landed = true;

	gShown = 0;
	gNewsClock = gEndClock = 0;
	gCaption = gHint = gTheEnd = nil;

	OGL_NewViewDef(&viewDef);
	viewDef.camera.hither 	= 10;
	viewDef.camera.yon 		= 3000;
	viewDef.view.clearColor = (OGLColorRGBA) {0, 0, 0, 1};
	viewDef.styles.useFog	= false;
	OGL_SetupWindow(&viewDef);
	LoadSpriteGroup(SPRITE_GROUP_LEVELSPECIFIC, 1 + 2 * NUM_PAPERS, "news");

	NewObjectDefinitionType def = { .genre = CUSTOM_GENRE, .slot = SPRITE_SLOT, .scale = 1 };
	MakeNewObject(&def)->CustomDrawFunction = DrawPapers;
	gHint = MakeText(STR_STORY_CONTINUE, 221, .42f, 600);
	gHint->ColorFilter.a = 0;

	PlaySong(SONG_WIN, 0);
	MakeFadeEvent(true, 1.5f);
	MyFlushEvents();
	UpdateInput();
	CalcFramesPerSecond();

	while (true)
	{
		CalcFramesPerSecond();
		UpdateInput();
		MoveObjects();
		OGL_DrawScene(DrawObjects);

		float fps = gFramesPerSecondFrac;
		gNewsClock += fps;
		Boolean press = GetNewNeedState(kNeed_UIConfirm) || FlushMouseButtonPress(SDL_BUTTON_LEFT);

		if (gShown == 0)
		{
			if (gNewsClock > .9f)
			{
				ThrowPaper();
				landed = false;
			}
			continue;
		}
		if (!landed && gNewsClock > FLY_TIME)
		{
			landed = true;
			PlayEffect_Parms(EFFECT_PUNCHHIT, FULL_CHANNEL_VOLUME, FULL_CHANNEL_VOLUME, NORMAL_CHANNEL_RATE / 2);
			Rumble(.3f, 120);
		}

		if (gEndClock > 0.0f)										// THE END
		{
			gEndClock += fps;
			gTheEnd->ColorFilter.a = ClampFloat(gEndClock - .6f, 0, 1);
			gCaption->ColorFilter.a = gHint->ColorFilter.a = 0;
			if ((press && gEndClock > 2.0f) || gEndClock > 25.0f)
				break;
			continue;
		}
		gCaption->ColorFilter.a = ClampFloat((gNewsClock - FLY_TIME * .7f) * 2.5f, 0, 1);
		gHint->ColorFilter.a = gNewsClock > 2.2f ? .5f + .3f * sinf(gNewsClock * 4.0f) : 0;

		if ((press && gNewsClock > FLY_TIME + .3f) || gNewsClock > 14.0f)
		{
			if (gShown < NUM_PAPERS)
			{
				ThrowPaper();
				landed = false;
			}
			else
			{
				gEndClock = .01f;
				gTheEnd = MakeText(STR_THE_END, -10, 2.6f, 600);
				gTheEnd->ColorFilter = (OGLColorRGBA) {1, .9f, .55f, 0};
			}
		}
	}

	OGL_FadeOutScene(DrawObjects, NULL);
	MyFlushEvents();
	DeleteAllObjects();
	DisposeAllSpriteGroups();
	OGL_DisposeWindowSetup();
}
