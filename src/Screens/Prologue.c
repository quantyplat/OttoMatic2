// PROLOGUE.C
// The story of the first Otto Matic, told as an old newsreel before a new game starts. It is a film, always the same: pictures in
// Data/Movies/Prologue.mpg, music and noises in Data/Audio/PrologueSong.aif. Both are made by tools/film/record.py.
// Only the countdown, the captions (they are in many languages) and the scratches of the old film are drawn over it.
// This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"

#define PL_MPEG_IMPLEMENTATION
#define PLM_NO_STDIO
#include "pl_mpeg.h"

Boolean				gFilming = false;							// true only when tools/film shoots the film: no rocket, Otto at gFilmStart,
OGLPoint3D			gFilmStart;									// saucers are sent by the director, nobody dies

#define	IRIS_TIME			.35f
#define	IRIS_RADIUS			480.0f
#define	COUNT_TIME			.8f									// each number of the countdown
#define	TITLE_TIME			3.6f
#define	LEADER_TIME			(3 * COUNT_TIME + TITLE_TIME)
#define	NO_TEXT				STR_NULL
#define	BAND_TOP			-204.0f								// the picture is between two black bands
#define	BAND_BOTTOM			184.0f

typedef struct
{
	float		length;
	LocStrID	text, later;									// the second line comes at laterTime
	float		laterTime;
} FilmShot;

static const FilmShot kShots[] =								// (record.py reads the lengths here)
{
	{9.0f,	STR_PROLOGUE_1,		STR_PROLOGUE_2,		4.4f},		// the farmer is taken away
	{6.5f,	STR_PROLOGUE_3,		NO_TEXT,			0},			// Otto lands
	{4.6f,	STR_PROLOGUE_4,		NO_TEXT,			0},			// two people saved
	{5.0f,	STR_PROLOGUE_5,		NO_TEXT,			0},			// the mutant robots
	{4.8f,	STR_PROLOGUE_6,		NO_TEXT,			0},			// the clown
	{7.0f,	STR_PROLOGUE_7,		NO_TEXT,			0},			// the lizard
	{9.0f,	STR_PROLOGUE_8,		NO_TEXT,			0},			// the saucer
	{9.0f,	STR_PROLOGUE_9,		STR_PROLOGUE_10,	5.4f},		// the Giant Brain
	{6.2f,	STR_PROLOGUE_11,	NO_TEXT,			0},			// home
	{4.4f,	STR_PROLOGUE_12,	NO_TEXT,			0},			// he leaves again
};

static ObjNode		*gCaption[2];
static float		gFilmClock, gIris;							// (the clock starts with the countdown, together with the music)
static plm_t		*gMovie = nil;
static plm_frame_t	*gFrame;
static uint8_t		*gMovieBytes, *gPixels;
static GLuint		gPicture;
static Boolean		gNewPicture;


#pragma mark - Film

/******************* OLD FILM *********************/

static float Noise(int n)
{
	return fabsf(fmodf(sinf(n * 12.9898f) * 43758.547f, 1.0f));
}

static void Box(float x0, float y0, float x1, float y1)
{
	glVertex3f(x0, y0, 0);
	glVertex3f(x1, y0, 0);
	glVertex3f(x1, y1, 0);
	glVertex3f(x0, y1, 0);
}

static void DrawFilm(ObjNode* theNode)
{
	(void) theNode;
	int frame = (int) (gFilmClock * 18.0f);						// as many pictures a second as in the old days

	OGL_PushState();
	SetInfobarSpriteState(true);
	glDisable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glBegin(GL_QUADS);
	glColor4f(1, .80f, .46f, .10f);								// the colours have turned warm
	Box(-1500, -240, 1500, 240);
	glColor4f(0, 0, 0, .02f + .07f * Noise(frame));				// the lamp trembles
	Box(-1500, -240, 1500, 240);

	for (int i = 0; i < 3; i++)									// scratches
	{
		float a = Noise(frame / 5 + i * 31);
		if (a < .45f)
			continue;
		float x = (Noise(frame / 23 + i * 7) - .5f) * 780.0f + Noise(frame + i) * 2.0f;
		glColor4f(1, 1, .9f, .10f + .16f * (a - .45f));
		Box(x, -240, x + .8f, 240);
	}
	for (int i = 0; i < 9; i++)									// dust
	{
		float x = (Noise(frame * 9 + i) - .5f) * 840.0f, y = (Noise(frame * 7 + i * 3 + 1) - .5f) * 440.0f, s = .6f + 1.8f * Noise(frame * 5 + i);
		float g = i & 1 ? 1 : 0;
		glColor4f(g, g, g, .45f);
		Box(x, y, x + s, y + s * (1.0f + 2.0f * Noise(frame + i * 11)));
	}
	glColor4f(0, 0, 0, 1);										// bands
	Box(-1500, -260, 1500, BAND_TOP);
	Box(-1500, BAND_BOTTOM, 1500, 260);
	glEnd();

	if (gIris < 1.0f)											// the picture opens and closes in a circle
	{
		float r = IRIS_RADIUS * gIris * gIris;
		glColor4f(0, 0, 0, 1);
		glBegin(GL_TRIANGLE_STRIP);
		for (int i = 0; i <= 64; i++)
		{
			float a = i * PI2 / 64, s = sinf(a), c = cosf(a);
			glVertex3f(s * r, c * r - 10.0f, 0);
			glVertex3f(s * 2500.0f, c * 2500.0f - 10.0f, 0);
		}
		glEnd();
	}
	SetColor4f(1, 1, 1, 1);
	OGL_PopState();
}

static void ShowCaption(LocStrID id)
{
	static char text[600];
	const float scale = .8f;
	char *line = text;

	for (int i = 0; i < 2; i++)
	{
		if (gCaption[i])
			DeleteObject(gCaption[i]);
		gCaption[i] = nil;
	}
	if (id == NO_TEXT)
		return;
	text[0] = '\0';
	WrapText(Localize(id), 600.0f / (.5f * scale), text, sizeof(text));
	Boolean two = SDL_strchr(text, '\n') != text + SDL_strlen(text) - 1;
	for (int i = 0; i < 2 && *line; i++)
	{
		char* end = SDL_strchr(line, '\n');
		if (end)
			*end = '\0';
		NewObjectDefinitionType def = { .coord = {0, two ? 199.0f + 23.0f * i : 211.0f, 0}, .scale = scale, .slot = SPRITE_SLOT + 13 };
		gCaption[i] = TextMesh_New(line, kTextMeshAlignCenter, &def);
		gCaption[i]->ColorFilter = (OGLColorRGBA) {1, .94f, .78f, 1};
		line = end ? end + 1 : line + SDL_strlen(line);
	}
}

static void MakeFilm(void)
{
	NewObjectDefinitionType def = { .genre = CUSTOM_GENRE, .slot = SPRITE_SLOT + 12, .scale = 1 };
	MakeNewObject(&def)->CustomDrawFunction = DrawFilm;
	gCaption[0] = gCaption[1] = nil;
}


#pragma mark - Projector

/******************* THE FILM IN THE FILE *********************/

static void OpenMovie(void)
{
	FSSpec	spec;
	short	refNum;
	long	size = 0;

	if (FSMakeFSSpec(gDataSpec.vRefNum, gDataSpec.parID, ":Movies:Prologue.mpg", &spec) != noErr || FSpOpenDF(&spec, fsRdPerm, &refNum) != noErr)
		return;													// (the story is told by the captions alone)
	GetEOF(refNum, &size);
	uint8_t* bytes = SDL_malloc(size);
	FSRead(refNum, &size, (Ptr) bytes);
	FSClose(refNum);

	gMovie = plm_create_with_memory(bytes, size, false);
	plm_set_audio_enabled(gMovie, false);
	plm_set_loop(gMovie, false);
	int w = plm_get_width(gMovie), h = plm_get_height(gMovie);
	if (w <= 0 || h <= 0)
	{
		plm_destroy(gMovie);
		SDL_free(bytes);
		gMovie = nil;
		return;
	}
	gMovieBytes = bytes;
	gPixels = SDL_malloc((size_t) w * h * 4);
	SDL_memset(gPixels, 255, (size_t) w * h * 4);
	gFrame = nil;
	gNewPicture = false;
	gPicture = OGL_TextureMap_Load(gPixels, w, h, GL_RGBA, GL_RGBA, GL_UNSIGNED_BYTE);
}

static void CloseMovie(void)
{
	if (!gMovie)
		return;
	glDeleteTextures(1, &gPicture);
	plm_destroy(gMovie);
	SDL_free(gMovieBytes);
	SDL_free(gPixels);
	gMovie = nil;
	gFrame = nil;
	gMovieBytes = gPixels = nil;
}

static void AdvanceMovie(float t)								// up to the picture of this moment
{
	while (gMovie && !plm_video_has_ended(gMovie->video_decoder) && (gFrame == nil || gFrame->time + 1.0 / plm_get_framerate(gMovie) <= t))
	{
		plm_frame_t* next = plm_decode_video(gMovie);
		if (!next)
			break;
		gFrame = next;
		gNewPicture = true;
	}
}

static void DrawMovie(void)
{
	if (!gMovie || !gFrame)
		return;

	int w = gFrame->width, h = gFrame->height;
	OGL_PushState();
	SetInfobarSpriteState(true);
	glDisable(GL_BLEND);
	glEnable(GL_TEXTURE_2D);
	OGL_Texture_SetOpenGLTexture(gPicture);
	if (gNewPicture)
	{
		plm_frame_to_rgba(gFrame, gPixels, w * 4);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, gPixels);
		gNewPicture = false;
	}
	float y = (BAND_TOP + BAND_BOTTOM) * .5f, high = SDL_max((BAND_BOTTOM - BAND_TOP) * .5f, g2DLogicalWidth * .5f * h / w), wide = high * w / h;
	SetColor4f(1, 1, 1, 1);
	glBegin(GL_QUADS);											// it fills the screen; what is too much stays under the bands, or out of the sides
	glTexCoord2f(0, 0);		glVertex3f(-wide, y - high, 0);
	glTexCoord2f(1, 0);		glVertex3f(wide, y - high, 0);
	glTexCoord2f(1, 1);		glVertex3f(wide, y + high, 0);
	glTexCoord2f(0, 1);		glVertex3f(-wide, y + high, 0);
	glEnd();
	OGL_PopState();
}


/******************* COUNTDOWN AND TITLE *********************/

static void DrawLeader(ObjNode* theNode)
{
	(void) theNode;
	float t = gFilmClock, turn = fmodf(t, COUNT_TIME) / COUNT_TIME;
	Boolean title = t > 3 * COUNT_TIME;

	OGL_PushState();
	SetInfobarSpriteState(true);
	glDisable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glBegin(GL_QUADS);
	if (title)
		glColor4f(.10f, .07f, .06f, 1);
	else
		glColor4f(.24f, .20f, .16f, 1);
	Box(-1500, -260, 1500, 260);
	if (title)
	{
		glColor4f(.86f, .76f, .52f, .9f);
		for (int i = 0; i < 2; i++)								// frame
		{
			float x = 286.0f - i * 9.0f, y = 176.0f - i * 9.0f, w = i ? 1.0f : 3.0f;
			Box(-x, -y, x, -y + w);
			Box(-x, y - w, x, y);
			Box(-x, -y, -x + w, y);
			Box(x - w, -y, x, y);
		}
	}
	else
	{
		glColor4f(.80f, .72f, .55f, .6f);
		Box(-1500, -.7f, 1500, .7f);
		Box(-.7f, -260, .7f, 260);
	}
	glEnd();
	if (!title)
	{
		glColor4f(.80f, .72f, .55f, .22f);						// the hand that goes round
		glBegin(GL_TRIANGLE_FAN);
		glVertex3f(0, 0, 0);
		for (int i = 0; i <= 48; i++)
			glVertex3f(sinf(turn * PI2 * i / 48) * 900.0f, -cosf(turn * PI2 * i / 48) * 900.0f, 0);
		glEnd();
		glColor4f(.80f, .72f, .55f, .8f);
		for (int c = 0; c < 2; c++)
		{
			glBegin(GL_TRIANGLE_STRIP);
			for (int i = 0; i <= 72; i++)
			{
				float s = sinf(i * PI2 / 72), k = cosf(i * PI2 / 72), r = 128.0f + c * 18.0f;
				glVertex3f(s * r, k * r, 0);
				glVertex3f(s * (r + 3.0f), k * (r + 3.0f), 0);
			}
			glEnd();
		}
	}
	SetColor4f(1, 1, 1, 1);
	OGL_PopState();
}

static void DrawScreen(ObjNode* theNode)
{
	if (gFilmClock < LEADER_TIME)
		DrawLeader(theNode);
	else
		DrawMovie();
}

static void ShowLeaderText(int step)							// 0-2: the numbers; 3: the title; 4: nothing
{
	static const char* kNumbers[3] = {"3", "2", "1"};
	static const struct { LocStrID text; float y, scale; } kTitle[3] = {{STR_PROLOGUE_TITLE, -46, 2.7f}, {STR_PROLOGUE_SUBTITLE, 34, 1.05f}, {STR_PROLOGUE_SKIP, 146, .5f}};
	static ObjNode* words[3];

	for (int i = 0; i < 3; i++)
	{
		if (words[i] && step > 0)
			DeleteObject(words[i]);
		words[i] = nil;
	}
	if (step < 3)
	{
		NewObjectDefinitionType digit = { .coord = {0, -72, 0}, .scale = 7, .slot = SPRITE_SLOT + 1 };
		words[0] = TextMesh_New(kNumbers[step], kTextMeshAlignCenter, &digit);
		words[0]->ColorFilter = (OGLColorRGBA) {1, .90f, .66f, 1};
	}
	else if (step == 3)
		for (int i = 0; i < 3; i++)
		{
			NewObjectDefinitionType line = { .coord = {0, kTitle[i].y, 0}, .scale = kTitle[i].scale, .slot = SPRITE_SLOT + 1 };
			words[i] = TextMesh_New(Localize(kTitle[i].text), kTextMeshAlignCenter, &line);
			words[i]->ColorFilter = (OGLColorRGBA) {1, .90f, .66f, i == 2 ? .7f : 1};
		}
}

static void FollowSong(void)									// the pictures go with what is heard, not with what is sent to the headphones
{
	float heard;
	if (!GetSongTime(&heard))
		return;													// (no music: the film goes on by itself)
	float late = heard - gFilmClock;
	if (fabsf(late) > .12f)
		gFilmClock = heard;
	else
		gFilmClock += late * SDL_min(gFramesPerSecondFrac * 2.0f, 1.0f);		// (the song goes on in small steps)
}

static void SetIris(float t, float length)
{
	gIris = SDL_min(ClampFloat(t / IRIS_TIME, 0, 1), ClampFloat((length - t) / IRIS_TIME, 0, 1));
}


/******************* DO PROLOGUE *********************/

void DoPrologue(void)
{
	OGLSetupInputType viewDef;
	int step = -1, shot = -1, line = -1;
	float end = LEADER_TIME, start = LEADER_TIME;
	Boolean out = false;

	if (gSkipFluff)
		return;

	for (int i = 0; i < (int) SDL_arraysize(kShots); i++)
		end += kShots[i].length;

	OGL_NewViewDef(&viewDef);
	viewDef.camera.hither 	= 10;
	viewDef.camera.yon 		= 3000;
	viewDef.view.clearColor = (OGLColorRGBA) {0, 0, 0, 1};
	viewDef.styles.useFog	= false;
	OGL_SetupWindow(&viewDef);

	OpenMovie();
	NewObjectDefinitionType def = { .genre = CUSTOM_GENRE, .slot = SPRITE_SLOT, .scale = 1 };
	MakeNewObject(&def)->CustomDrawFunction = DrawScreen;
	MakeFilm();
	MakeFadeEvent(true, 8);
	MyFlushEvents();
	UpdateInput();

	KillSong();
	PlaySong(SONG_PROLOGUE, kPlaySong_PlayOnceFlag);			// (the same clock for the music and the pictures)
	uint64_t then = SDL_GetTicksNS();
	gFilmClock = 0;
	CalcFramesPerSecond();
	CalcFramesPerSecond();
	FollowSong();

	while (gFilmClock < end && !out)
	{
		if (gFilmClock < LEADER_TIME)
		{
			int now = SDL_min((int) (gFilmClock / COUNT_TIME), 3);
			if (now != step)
				ShowLeaderText(step = now);
			gIris = gFilmClock < 0 ? 0 : 1;						// (dark until the first sound)
			if (now == 3)
				SetIris(gFilmClock - 3 * COUNT_TIME, TITLE_TIME);
		}
		else
		{
			if (step != 4)
				ShowLeaderText(step = 4);
			while (shot < 0 || gFilmClock >= start + kShots[shot].length)
			{
				if (shot >= 0)
					start += kShots[shot].length;
				shot++;
				line = -1;
			}
			const FilmShot* s = &kShots[shot];
			float t = gFilmClock - start;
			int now = s->later != NO_TEXT && t >= s->laterTime;
			if (now != line)
			{
				line = now;
				ShowCaption(now ? s->later : s->text);
			}
			SetIris(t, s->length);
			AdvanceMovie(gFilmClock - LEADER_TIME);
		}
		MoveObjects();
		OGL_DrawScene(DrawObjects);
		CalcFramesPerSecond();
		UpdateInput();
		out = UserWantsOut();

		uint64_t time = SDL_GetTicksNS();
		float passed = (time - then) / 1.0e9f;
		gFilmClock += passed > 1.0f ? 0 : passed;				// (a long pause: the game was put aside)
		then = time;
		FollowSong();
	}
	gIris = 0;
	OGL_DrawScene(DrawObjects);
	KillSong();
	DeleteAllObjects();
	CloseMovie();
	OGL_DisposeWindowSetup();
	MyFlushEvents();
}
