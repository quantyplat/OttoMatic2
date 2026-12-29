// TUNNEL.C
// Level 9: with the core of the President, Otto's rocket runs along the wall of a space-time tunnel, all the way to the Earth.
// Left and right go around the wall, a tap on the jump key hops, holding it makes the bubble. Asteroids stick to the wall, roll around it,
// cross it or close it leaving a gap. Black holes pull: whoever falls in is sent back, whoever grazes them is thrown forward.
// In the last part a giant one chases the rocket: only the rings and the smaller holes give enough speed to escape.
// There is no terrain here: this file has its own loop, like the movies. Models and wall: tools/make_tunnel.py.
// This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"

		/* THE TUNNEL: everything has a distance (s), an angle (0 = below, + = right) and a height over the wall */

#define	RADIUS				900.0f
#define	LENGTH				400000.0f
#define	CHASE_START			296000.0f
#define	VIEW				30000.0f						// how far things appear
#define	RING_STEP			420.0f
#define	WALL_SIDES			40

#define	SPEED				2600.0f
#define	BOOST_SPEED			4400.0f
#define	CHASER_SPEED		3260.0f
#define	CHASER_FAR			13000.0f

#define	TURN_ACCEL			10.0f							// radians
#define	TURN_FRICTION		4.2f
#define	HOP_SPEED			900.0f
#define	HOP_GRAVITY			2300.0f
#define	RIDE_HEIGHT			95.0f							// the middle of the rocket
#define	ROCKET_LENGTH		430.0f
#define	ROCKET_SIZE			62.0f							// for the collisions

#define	HOLE_CORE			185.0f
#define	HOLE_EDGE			620.0f							// between the two he takes speed
#define	HOLE_REACH			4200.0f
#define	REWIND				9500.0f

#define	BUBBLE_TIME			3.0f
#define	TAP_TIME			.18f

#define	MAX_THINGS			700
#define	PLANETS_GROUP		MODEL_GROUP_CLASSICS			// (that of the level intros is the same as LEVELSPECIFIC)
#define	MAX_BITS			90
#define	NUM_STREAKS			90

enum { ROCK, ROLLER, CROSSER, CELL, BOOST, HOLE, LIFE };
enum { PHASE_LEAVE, PHASE_RUN, PHASE_DEAD, PHASE_ARRIVE };

typedef struct
{
	Byte		kind, model;
	Boolean		gone;
	float		s, a, h, size;
	float		spin;										// of ROLLER: radians per second; of CROSSER: its phase
	ObjNode*	node;
} Thing;

typedef struct { ObjNode* node; OGLVector3D v; float life; } Bit;

static const float	kCheckpoints[] = {0, 72000, 150000, 212000, CHASE_START};

static Thing		gThings[MAX_THINGS];
static int			gNumThings;
static Bit			gBits[MAX_BITS];

static int			gPhase, gCheckpoint;
static float		gClock, gPhaseClock;
static float		gS, gA, gH, gSpeed;						// the rocket
static float		gTurn, gRise, gBoost, gStun, gSafe, gSteer;
static float		gCamA, gShake, gRewindFlash;
static float		gChaser;								// how far behind the giant hole is; < 0 = there is none
static float		gLookBack;
static float		gBubbleLeft, gCharge, gHold;
static Boolean		gKeyHeld;

static ObjNode		*gRocketObj, *gDoorObj, *gCoreObj, *gPlanet;
static ObjNode		*gMessage, *gTitle, *gLivesText;
static float		gMessageTime;
static int			gShownLives, gNextHint;
static GLuint		gWallTexture, gStreakTexture;

#define	Clamp01(x)			ClampFloat(x, 0, 1)


#pragma mark - Geometry

static OGLVector3D Cross(OGLVector3D a, OGLVector3D b)
{
	return (OGLVector3D) {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

static OGLVector3D Unit(OGLVector3D v)
{
	float l = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
	return l < 1e-6f ? (OGLVector3D) {0, 0, -1} : (OGLVector3D) {v.x / l, v.y / l, v.z / l};
}

static OGLPoint3D Along(OGLPoint3D p, OGLVector3D v, float k)
{
	return (OGLPoint3D) {p.x + v.x * k, p.y + v.y * k, p.z + v.z * k};
}

static float Hash(int n)
{
	return fabsf(fmodf(sinf(n * 12.9898f + 4.1f) * 43758.547f, 1.0f));
}

static float WrapAngle(float a)								// -PI .. PI
{
	a = fmodf(a, PI2);
	return a > PI ? a - PI2 : a < -PI ? a + PI2 : a;
}

static OGLPoint3D CentreAt(float s)
{
	float k = Clamp01(s / 16000.0f) * Clamp01((LENGTH + 6000.0f - s) / 16000.0f);
	k = k * k * (3.0f - 2.0f * k);
	return (OGLPoint3D) {k * (2600.0f * sinf(s / 9000.0f) + 900.0f * sinf(s / 4300.0f + 1.0f)), k * (2100.0f * sinf(s / 7600.0f + 2.0f) + 650.0f * sinf(s / 3700.0f)), -s};
}

static void FrameAt(float s, OGLPoint3D* c, OGLVector3D* ahead, OGLVector3D* right, OGLVector3D* up)
{
	OGLPoint3D p = CentreAt(s - 60.0f), q = CentreAt(s + 60.0f);
	*c = CentreAt(s);
	*ahead = Unit((OGLVector3D) {q.x - p.x, q.y - p.y, q.z - p.z});
	*right = Unit(Cross(*ahead, (OGLVector3D) {0, 1, 0}));
	*up = Cross(*right, *ahead);
}

		/* A PLACE IN THE TUNNEL: inward = away from the wall */

static OGLPoint3D PlaceAt(float s, float a, float height, OGLVector3D* outAhead, OGLVector3D* outInward)
{
	OGLPoint3D c;
	OGLVector3D t, r, u;
	FrameAt(s, &c, &t, &r, &u);
	OGLVector3D in = {-sinf(a) * r.x + cosf(a) * u.x, -sinf(a) * r.y + cosf(a) * u.y, -sinf(a) * r.z + cosf(a) * u.z};
	if (outAhead)
		*outAhead = t;
	if (outInward)
		*outInward = in;
	return Along(c, in, height - RADIUS);
}

		/* THE AXES OF AN OBJECT, WITHOUT ANGLES */

void SetAxes(ObjNode* n, OGLVector3D x, OGLVector3D y, OGLVector3D z)
{
	const OGLVector3D* axes[3] = {&x, &y, &z};
	float scale[3] = {n->Scale.x, n->Scale.y, n->Scale.z};
	OGLMatrix4x4* m = &n->BaseTransformMatrix;

	for (int i = 0; i < 3; i++)
	{
		m->value[i * 4 + 0] = axes[i]->x * scale[i];
		m->value[i * 4 + 1] = axes[i]->y * scale[i];
		m->value[i * 4 + 2] = axes[i]->z * scale[i];
		m->value[i * 4 + 3] = 0;
	}
	m->value[M03] = n->Coord.x;
	m->value[M13] = n->Coord.y;
	m->value[M23] = n->Coord.z;
	m->value[M33] = 1;
	SetObjectTransformMatrix(n);
}


#pragma mark - The course

static Thing* Add(int kind, float s, float a, float size)
{
	GAME_ASSERT(gNumThings < MAX_THINGS);
	Thing* t = &gThings[gNumThings++];
	SDL_zerop(t);
	t->kind = kind;
	t->s = s;
	t->a = WrapAngle(a);
	t->size = size;
	t->h = size * .55f;
	t->model = TUNNEL_ObjType_Rock + gNumThings % 3;
	return t;
}

static void AddCells(float s, float a, float twist, int n)			// a line to follow
{
	for (int i = 0; i < n; i++)
		Add(CELL, s + i * 420.0f, a + twist * i, 60)->h = RIDE_HEIGHT;
}

static void AddBelt(float s)										// low stones all around: hop
{
	for (int i = 0; i < 20; i++)
	{
		Thing* t = Add(ROCK, s, i * PI2 / 20, 88);
		t->h = 12;
		t->model = TUNNEL_ObjType_Rock;
	}
}

static void AddRing(float s, float gap, float spin)					// closed, but for a gap
{
	const float half = .62f;
	for (int i = 0; i < 9; i++)
	{
		Thing* t = Add(spin != 0.0f ? ROLLER : ROCK, s, gap + half + (PI2 - 2 * half) * (i + .5f) / 9, 235);
		t->spin = spin;
		t->h = 130;
		t->model = spin != 0.0f ? TUNNEL_ObjType_HotRock : TUNNEL_ObjType_IceRock;
	}
	Add(BOOST, s, gap, 130)->spin = spin;
}

static void AddGroup(int seed, float s, float size)					// two or three rocks, never all around
{
	float a = Hash(seed) * PI2;
	int n = 2 + (Hash(seed + 7) > .5f);
	for (int i = 0; i < n; i++)
		Add(ROCK, s + Hash(seed + i * 3) * 900.0f, a + i * (1.35f + Hash(seed + i) * .7f), size * (.8f + .5f * Hash(seed + 11 + i)));
}

static void BuildCourse(void)
{
	gNumThings = 0;

			/* 1: TURN */

	AddCells(7000, 0, .22f, 12);
	for (int i = 0; i < 22; i++)
		AddGroup(i * 31, 14000.0f + i * 2500.0f, 170.0f + i * 4.0f);
	AddCells(30000, 2.0f, -.25f, 9);
	AddCells(50000, -1.0f, .3f, 9);

			/* 2: HOP, AND ROCKS THAT ROLL */

	for (int i = 0; i < 4; i++)
		AddBelt(75000.0f + i * 7000.0f);
	for (int i = 0; i < 17; i++)
	{
		float s = 79000.0f + i * 4000.0f;
		if (i < 6 && i % 2)											// (a belt is near)
			continue;
		Thing* t = Add(ROLLER, s, Hash(i + 500) * PI2, 175);
		t->spin = (i & 1 ? -1 : 1) * (.55f + Hash(i + 520) * .7f);
		t->model = TUNNEL_ObjType_HotRock;
		t = Add(ROLLER, s + 200.0f, t->a + PI, 150);
		t->spin = gThings[gNumThings - 2].spin;
		t->model = TUNNEL_ObjType_HotRock;
	}
	AddBelt(113000);
	AddBelt(129000);
	AddBelt(144000);
	AddCells(82500, 1.0f, .3f, 8);
	AddCells(118000, -2.0f, .25f, 9);
	Add(LIFE, 134200, 2.4f, 70)->h = 330;							// hop for it

			/* 3: BLACK HOLES */

	for (int i = 0; i < 6; i++)
	{
		float s = 160000.0f + i * 9000.0f, a = i == 0 ? .75f : Hash(i + 700) * PI2;
		Add(HOLE, s, a, HOLE_CORE);
		if (i > 0)
			AddGroup(i * 17 + 900, s + 4300.0f, 170);
		if (i >= 3)
			Add(HOLE, s, a + PI, HOLE_CORE);
	}
	AddCells(171500, 0, .3f, 9);
	AddCells(189500, 2.0f, -.3f, 9);

			/* 4: RINGS WITH A GAP, ROCKS THAT CROSS */

	for (int i = 0; i < 9; i++)
	{
		float s = 219000.0f + i * 8200.0f;
		AddRing(s, 1.5f * i + Hash(i + 800) * 1.2f, i < 4 ? 0 : (i & 1 ? .32f : -.32f));
		if (i % 3 == 2)
			Add(HOLE, s + 4000.0f, Hash(i + 830) * PI2, HOLE_CORE);
		else
			for (int k = 0; k < 2; k++)
			{
				Thing* t = Add(CROSSER, s + 3000.0f + k * 1700.0f, Hash(i * 2 + k + 860) * PI2, 200);
				t->spin = Hash(i * 2 + k + 880) * PI2;
			}
	}

			/* 5: THE ESCAPE */

	for (int i = 0; i < 19; i++)
	{
		float s = CHASE_START + 6500.0f + i * 5000.0f, a = i * 2.1f + Hash(i + 900);
		Add(BOOST, s, a, 130);
		if (i % 5 == 4)
			Add(HOLE, s + 2600.0f, a + 1.7f, HOLE_CORE);
		else
			AddGroup(i * 13 + 950, s + 2000.0f, 160.0f + i * 4.0f);
		if (i % 4 == 3)
			AddBelt(s + 1000.0f);
	}
}


#pragma mark - Text

static void ShowMessage(LocStrID id, float seconds)
{
	char text[300];

	if (gMessage)
		DeleteObject(gMessage);
	const char* from = Localize(id);
	if (SDL_strchr(from, '#'))
	{
		const char* key = GetShortNameForInputNeed(kNeed_Jump);
		const char* mark = SDL_strchr(from, '#');
		SDL_snprintf(text, sizeof(text), "%.*s%s%s", (int) (mark - from), from, key, mark + 1);
	}
	else
		SDL_snprintf(text, sizeof(text), "%s", from);
	NewObjectDefinitionType def = { .coord = {0, 196, 0}, .scale = .52f, .slot = SPRITE_SLOT + 11 };
	gMessage = TextMesh_New(text, kTextMeshAlignCenter, &def);
	gMessageTime = seconds;
}

static void UpdateTexts(void)
{
	char text[100];

	if (gMessage)
	{
		gMessageTime -= gFramesPerSecondFrac;
		gMessage->ColorFilter.a = Clamp01(gMessageTime * 2.0f);
		if (gMessageTime <= 0.0f)
		{
			DeleteObject(gMessage);
			gMessage = nil;
		}
	}
	if (gTitle)
	{
		float t = gTitle->Timer += gFramesPerSecondFrac;
		gTitle->ColorFilter.a = Clamp01(SDL_min(t - .4f, 5.5f - t));
		if (t > 5.5f)
		{
			DeleteObject(gTitle);
			gTitle = nil;
		}
	}
	if (gPhase == PHASE_RUN && gShownLives != gPlayerInfo.lives)
	{
		gShownLives = gPlayerInfo.lives;
		if (gLivesText)
			DeleteObject(gLivesText);
		SDL_snprintf(text, sizeof(text), "%s %d", Localize(STR_TUNNEL_LIVES), gShownLives);
		NewObjectDefinitionType def = { .coord = {g2DLogicalWidth * .5f - 24.0f, -216, 0}, .scale = .5f, .slot = SPRITE_SLOT + 11 };
		gLivesText = TextMesh_New(text, kTextMeshAlignRight, &def);
	}
}

		/* THE LABELS NEVER CHANGE */

static void MakeLabels(void)
{
	static const struct { LocStrID text; int align; float x, y; } kLabels[] =
	{
		{STR_TUNNEL_ENERGY,	kTextMeshAlignLeft,		0,	-216},
		{STR_TUNNEL_BUBBLE,	kTextMeshAlignLeft,		0,	-188},
		{STR_TUNNEL_EARTH,	kTextMeshAlignCenter,	1,	-216},
	};
	for (int i = 0; i < (int) SDL_arraysize(kLabels); i++)
	{
		NewObjectDefinitionType def = { .coord = {kLabels[i].x ? 0 : -g2DLogicalWidth * .5f + 24.0f, kLabels[i].y, 0}, .scale = .42f, .slot = SPRITE_SLOT + 11 };
		TextMesh_New(Localize(kLabels[i].text), kLabels[i].align, &def)->Kind = 77;
	}
	gShownLives = -1;
}

static void DrawBar(float x, float y, float w, float h, float full, float r, float g, float b)
{
	const float v[2][8] = {{x - 2, y - 2, w + 4, h + 4, 0, 0, 0, .55f}, {x, y, w * Clamp01(full), h, r, g, b, .95f}};
	for (int i = 0; i < 2; i++)
	{
		glColor4f(v[i][4], v[i][5], v[i][6], v[i][7]);
		glBegin(GL_QUADS);
		glVertex3f(v[i][0], v[i][1], 0);
		glVertex3f(v[i][0] + v[i][2], v[i][1], 0);
		glVertex3f(v[i][0] + v[i][2], v[i][1] + v[i][3], 0);
		glVertex3f(v[i][0], v[i][1] + v[i][3], 0);
		glEnd();
	}
}

static void DrawPanel(ObjNode* theNode)
{
	(void) theNode;
	if (gPhase != PHASE_RUN && gPhase != PHASE_DEAD)
		return;

	OGL_PushState();
	SetInfobarSpriteState(true);
	glDisable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	float left = -g2DLogicalWidth * .5f + 24.0f, health = gPlayerInfo.health;
	DrawBar(left, -203, 120, 6, health, 1.0f - health * .75f, .25f + health * .65f, .3f);
	DrawBar(left, -175, 120, 6, gBubbleLeft > 0 ? gBubbleLeft / BUBBLE_TIME : gCharge / BUBBLE_TIME, .4f, .8f, 1);

			/* THE WAY TO THE EARTH, AND WHO IS CHASING HIM */

	DrawBar(-110, -203, 220, 5, gS / LENGTH, .55f, .7f, 1);
	if (gChaser >= 0.0f)
	{
		float gap = gChaser / CHASER_FAR, blink = gap < .3f ? .5f + .5f * sinf(gClock * 14.0f) : 1;
		DrawBar(-110, -191, 220, 5, gap, 1, (.2f + .6f * gap) * blink, .15f);
	}

	if (gRewindFlash > 0.0f)										// everything turns white
	{
		glColor4f(.85f, .8f, 1, Clamp01(gRewindFlash));
		glBegin(GL_QUADS);
		glVertex3f(-1500, -1500, 0);	glVertex3f(1500, -1500, 0);	glVertex3f(1500, 1500, 0);	glVertex3f(-1500, 1500, 0);
		glEnd();
	}
	if (gMessage)
	{
		glColor4f(0, 0, .06f, .5f * gMessage->ColorFilter.a);
		glBegin(GL_QUADS);
		glVertex3f(-1500, 186, 0);	glVertex3f(1500, 186, 0);	glVertex3f(1500, 207, 0);	glVertex3f(-1500, 207, 0);
		glEnd();
	}
	SetColor4f(1, 1, 1, 1);
	OGL_PopState();
}


#pragma mark - The wall

typedef struct { float at; OGLColorRGB dark, bright; } Tint;

static const Tint kTints[] =
{
	{0,				{.10f, .18f, .55f}, {.35f, .75f, 1.0f}},
	{70000,			{.22f, .10f, .52f}, {.75f, .45f, 1.0f}},
	{145000,		{.05f, .24f, .34f}, {.30f, 1.0f, .85f}},
	{215000,		{.36f, .08f, .40f}, {1.0f, .45f, .90f}},
	{CHASE_START,	{.42f, .10f, .08f}, {1.0f, .55f, .25f}},
	{LENGTH - 9000,	{.42f, .10f, .08f}, {1.0f, .55f, .25f}},
	{LENGTH,		{.35f, .55f, .95f}, {1.0f, 1.0f, 1.0f}},
	{LENGTH * 9,	{.35f, .55f, .95f}, {1.0f, 1.0f, 1.0f}},
};

static Tint TintAt(float s)
{
	int i = 0;
	while (i < (int) SDL_arraysize(kTints) - 2 && kTints[i + 1].at < s)
		i++;
	const Tint *a = &kTints[i], *b = a + 1;
	float k = Clamp01((s - b->at + 12000.0f) / 12000.0f);			// it changes in the last part
	if (b->at >= LENGTH)
		k = Clamp01((s - a->at) / 9000.0f);
	#define MIX(f) (a->f + (b->f - a->f) * k)
	return (Tint) {s, {MIX(dark.r), MIX(dark.g), MIX(dark.b)}, {MIX(bright.r), MIX(bright.g), MIX(bright.b)}};
	#undef MIX
}

static void DrawWall(ObjNode* theNode)
{
	(void) theNode;
	static OGLPoint3D	p[2][WALL_SIDES + 1];

	if (gPhase == PHASE_LEAVE || gPhase == PHASE_ARRIVE)
		return;

	Tint here = TintAt(gS + VIEW * .7f);
	GLfloat fog[4] = {here.bright.r * .55f + .1f, here.bright.g * .55f + .1f, here.bright.b * .55f + .1f, 1};
	glFogfv(GL_FOG_COLOR, fog);

	OGL_PushState();
	OGL_DisableLighting();
	glDisable(GL_CULL_FACE);
	glDisable(GL_FOG);
	glDepthMask(GL_FALSE);

	for (int layer = 0; layer < 2; layer++)
	{
		OGL_Texture_SetOpenGLTexture(layer ? gStreakTexture : gWallTexture);
		if (layer)
		{
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		}
		else
			glDisable(GL_BLEND);

		float start = floorf((gS - 3000.0f) / RING_STEP) * RING_STEP;
		int cur = 0;
		Tint before = {0};
		float fadeBefore = 0;
		for (int i = 0; start + i * RING_STEP < gS + VIEW + RING_STEP; i++, cur ^= 1)
		{
			float s = start + i * RING_STEP;
			OGLPoint3D c;
			OGLVector3D t, r, u;
			FrameAt(s, &c, &t, &r, &u);
			float wide = (layer ? RADIUS * .985f : RADIUS) * (1.0f + .02f * sinf(s * .004f + gClock * 2.0f));
			for (int k = 0; k <= WALL_SIDES; k++)
			{
				float a = PI2 * k / WALL_SIDES, x = sinf(a) * wide, y = -cosf(a) * wide;
				p[cur][k] = (OGLPoint3D) {c.x + r.x * x + u.x * y, c.y + r.y * x + u.y * y, c.z + r.z * x + u.z * y};
			}
			Tint tint = TintAt(s);
			float fade = Clamp01((s - gS) / VIEW);
			fade *= fade;
			if (i > 0)
			{
				glBegin(GL_TRIANGLE_STRIP);
				for (int k = 0; k <= WALL_SIDES; k++)
					for (int j = 0; j < 2; j++)
					{
						const Tint* q = j ? &tint : &before;
						float f = j ? fade : fadeBefore, d = s - (j ? 0 : RING_STEP);
						float a = PI2 * k / WALL_SIDES;
						float wave = .75f + .25f * sinf(a * 3.0f + d * .0009f + gClock);		// bands of light turn around
						if (layer)
						{
							glColor4f(q->bright.r, q->bright.g, q->bright.b, (1.0f - f) * .85f);
							glTexCoord2f(k * 3.0f / WALL_SIDES + d * .00002f, fmodf(d / 5200.0f + gClock * .8f, 64.0f));
						}
						else
						{
							float l = 1.0f - f;
							glColor4f((q->dark.r * 1.5f * wave + q->bright.r * .22f) * l + fog[0] * f, (q->dark.g * 1.5f * wave + q->bright.g * .22f) * l + fog[1] * f, (q->dark.b * 1.5f * wave + q->bright.b * .22f) * l + fog[2] * f, 1);
							glTexCoord2f(k * 4.0f / WALL_SIDES + d * .00006f, fmodf(d / 6400.0f, 64.0f));
						}
						const OGLPoint3D* v = &p[j ? cur : cur ^ 1][k];
						glVertex3f(v->x, v->y, v->z);
					}
				glEnd();
			}
			before = tint;
			fadeBefore = fade;
		}
	}

			/* LIGHT AT THE END */

	OGLVector3D t, in;
	OGLPoint3D q = PlaceAt(gS + VIEW, 0, RADIUS, &t, &in);
	OGLVector3D side = Cross(t, in);
	glDisable(GL_TEXTURE_2D);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	for (int i = 0; i < 2; i++)
	{
		float size = i ? 1500.0f : 4200.0f;
		glBegin(GL_TRIANGLE_FAN);
		glColor4f(1, 1, 1, i ? .9f : .55f);
		glVertex3f(q.x, q.y, q.z);
		glColor4f(here.bright.r, here.bright.g, here.bright.b, 0);
		for (int k = 0; k <= 24; k++)
		{
			float a = PI2 * k / 24, x = cosf(a) * size, y = sinf(a) * size;
			glVertex3f(q.x + side.x * x + in.x * y, q.y + side.y * x + in.y * y, q.z + side.z * x + in.z * y);
		}
		glEnd();
	}
	SetColor4f(1, 1, 1, 1);
	OGL_PopState();
}


#pragma mark - Glow: flames, black holes, stars

static void DrawHole(OGLPoint3D p, OGLVector3D x, OGLVector3D y, float r, float spin, float alpha)		// a disc in the plane of x and y
{
	const int kSteps = 48;
	static const struct { float r; OGLColorRGBA c; } kDisc[] =				// from the edge of the dark to nothing
	{
		{1.00f, {1, 1, .9f, 1}}, {1.14f, {1, .82f, .45f, .95f}}, {1.6f, {1, .42f, .2f, .6f}}, {2.4f, {.7f, .2f, .75f, .32f}}, {3.4f, {.3f, .15f, .8f, 0}},
	};

	glDisable(GL_BLEND);
	glColor4f(0, 0, 0, 1);
	glBegin(GL_TRIANGLE_FAN);
	glVertex3f(p.x, p.y, p.z);
	for (int k = 0; k <= kSteps; k++)
	{
		float a = PI2 * k / kSteps, c = cosf(a) * r, s = sinf(a) * r;
		glVertex3f(p.x + x.x * c + y.x * s, p.y + x.y * c + y.y * s, p.z + x.z * c + y.z * s);
	}
	glEnd();

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	for (int i = 0; i < (int) SDL_arraysize(kDisc) - 1; i++)
	{
		glBegin(GL_TRIANGLE_STRIP);
		for (int k = 0; k <= kSteps; k++)
			for (int j = 0; j < 2; j++)
			{
				const OGLColorRGBA* q = &kDisc[i + j].c;
				float q_r = kDisc[i + j].r, a = PI2 * k / kSteps, c = cosf(a) * r * q_r, s = sinf(a) * r * q_r;
				float arms = .62f + .38f * sinf(a * 3.0f + spin + q_r * 5.0f);
				glColor4f(q->r, q->g, q->b, q->a * arms * alpha);
				glVertex3f(p.x + x.x * c + y.x * s, p.y + x.y * c + y.y * s, p.z + x.z * c + y.z * s);
			}
		glEnd();
	}
}

void DrawFlame(OGLPoint3D p, OGLVector3D back, OGLVector3D x, OGLVector3D y, float r, float length, OGLColorRGBA in, OGLColorRGBA out)
{
	glBegin(GL_TRIANGLE_FAN);
	glColor4f(in.r, in.g, in.b, in.a);
	OGLPoint3D tip = Along(p, back, length);
	glVertex3f(p.x, p.y, p.z);
	glColor4f(out.r, out.g, out.b, out.a);
	for (int k = 0; k <= 14; k++)
	{
		float a = PI2 * k / 14, c = cosf(a) * r, s = sinf(a) * r;
		glVertex3f(p.x + x.x * c + y.x * s, p.y + x.y * c + y.y * s, p.z + x.z * c + y.z * s);
	}
	glEnd();
	glBegin(GL_TRIANGLE_STRIP);
	for (int k = 0; k <= 14; k++)
	{
		float a = PI2 * k / 14, c = cosf(a) * r, s = sinf(a) * r;
		glColor4f(in.r, in.g, in.b, in.a);
		glVertex3f(p.x + x.x * c + y.x * s, p.y + x.y * c + y.y * s, p.z + x.z * c + y.z * s);
		glColor4f(out.r, out.g, out.b, 0);
		glVertex3f(tip.x, tip.y, tip.z);
	}
	glEnd();
}

static void DrawStars(void)											// they stretch when he leaves
{
	const OGLPoint3D* e = &gGameViewInfoPtr->cameraPlacement.cameraLocation;
	float jump = gPhase == PHASE_LEAVE ? Clamp01((gPhaseClock - 2.0f) / 1.6f) : 0;

	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	for (int i = 0; i < 420; i++)
	{
		float a = Hash(i) * PI2, y = Hash(i + 500) * 2.0f - 1.0f, h = sqrtf(1.0f - y * y), depth = 26000.0f;
		OGLPoint3D p = {e->x + cosf(a) * h * depth, e->y + y * depth, e->z + sinf(a) * h * depth};
		float l = .35f + .65f * Hash(i + 1000), w = 26.0f + 34.0f * Hash(i + 1500), k = jump * jump * 9000.0f;
		OGLVector3D d = {0, 0, k + w};
		OGLVector3D side = Unit(Cross((OGLVector3D) {p.x - e->x, p.y - e->y, p.z - e->z}, (OGLVector3D) {0, 0, 1}));
		glBegin(GL_QUADS);
		glColor4f(.8f, .88f, 1, l);
		glVertex3f(p.x - side.x * w, p.y - side.y * w, p.z);
		glVertex3f(p.x + side.x * w, p.y + side.y * w, p.z);
		glColor4f(.6f, .75f, 1, jump > 0 ? 0 : l);
		glVertex3f(p.x + side.x * w, p.y + side.y * w, p.z + d.z);
		glVertex3f(p.x - side.x * w, p.y - side.y * w, p.z + d.z);
		glEnd();
	}
}

static void DrawGlow(ObjNode* theNode)
{
	(void) theNode;
	Boolean inTunnel = gPhase == PHASE_RUN || gPhase == PHASE_DEAD;

	OGL_PushState();
	OGL_DisableLighting();
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_CULL_FACE);
	glDisable(GL_FOG);
	glDepthMask(GL_FALSE);
	glEnable(GL_BLEND);

	if (inTunnel)
	{
				/* BLACK HOLES: a disc on the wall, and the light bent around the dark */

		for (int i = 0; i < gNumThings; i++)
		{
			const Thing* q = &gThings[i];
			if (q->kind != HOLE || q->s < gS - 1200.0f || q->s > gS + VIEW)
				continue;
			OGLVector3D t, in;
			OGLPoint3D p = PlaceAt(q->s, q->a, 210, &t, &in);
			float alpha = Clamp01((gS + VIEW - q->s) / 6000.0f);
			OGLVector3D side = Cross(t, in), tilted = Unit((OGLVector3D) {t.x * .93f + in.x * .36f, t.y * .93f + in.y * .36f, t.z * .93f + in.z * .36f});
			DrawHole(p, side, tilted, HOLE_CORE * 1.02f, -gClock * 5.0f, alpha);
			DrawHole(p, side, in, HOLE_CORE, -gClock * 3.0f, alpha * .55f);
		}

				/* THE GIANT ONE, BEHIND */

		if (gChaser >= 0.0f)
		{
			OGLVector3D t, in;
			OGLPoint3D p = PlaceAt(gS - gChaser, gCamA, RADIUS, &t, &in);
			DrawHole(p, Cross(t, in), in, 640, gClock * 4.0f, 1);
		}

				/* DUST THAT RUSHES BY */

		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		glBegin(GL_LINES);
		for (int i = 0; i < NUM_STREAKS; i++)
		{
			float s = gS - 600.0f + fmodf(Hash(i) * 9000.0f - gS * 1.6f + 9000.0f * 400.0f, 9000.0f);
			float a = Hash(i + 100) * PI2, h = 120.0f + Hash(i + 200) * 600.0f, l = gSpeed * .05f;
			OGLPoint3D p = PlaceAt(s, a, h, nil, nil), q = PlaceAt(s + l, a, h, nil, nil);
			glColor4f(.8f, .9f, 1, .5f * Clamp01(gBoost + .35f));
			glVertex3f(p.x, p.y, p.z);
			glColor4f(.8f, .9f, 1, 0);
			glVertex3f(q.x, q.y, q.z);
		}
		glEnd();
	}
	else
		DrawStars();

			/* THE ENGINE */

	if (!(gRocketObj->StatusBits & STATUS_BIT_HIDDEN))
	{
		const OGLMatrix4x4* m = &gRocketObj->BaseTransformMatrix;
		OGLVector3D x = Unit((OGLVector3D) {m->value[M00], m->value[M10], m->value[M20]}), y = Unit((OGLVector3D) {m->value[M01], m->value[M11], m->value[M21]}), z = Unit((OGLVector3D) {m->value[M02], m->value[M12], m->value[M22]});
		float k = gRocketObj->Scale.x, tail = gRocketObj->BBox.min.y + (gRocketObj->BBox.max.y - gRocketObj->BBox.min.y) * .2f;
		OGLPoint3D p = {gRocketObj->Coord.x + y.x * tail * k, gRocketObj->Coord.y + y.y * tail * k, gRocketObj->Coord.z + y.z * tail * k};
		OGLVector3D back = {-y.x, -y.y, -y.z};
		float len = ROCKET_LENGTH * k / (ROCKET_LENGTH / (gRocketObj->BBox.max.y - gRocketObj->BBox.min.y));
		float flick = .85f + .15f * sinf(gClock * 60.0f), fast = Clamp01(gBoost * 2.0f);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		DrawFlame(p, back, x, z, len * .12f, len * (.55f + .5f * fast) * flick, (OGLColorRGBA) {.3f + .1f * fast, .55f, 1, .8f}, (OGLColorRGBA) {.3f, .3f, 1, .5f});
		DrawFlame(p, back, x, z, len * .06f, len * (.34f + .4f * fast) * flick, (OGLColorRGBA) {1, 1, 1, 1}, (OGLColorRGBA) {.6f, .9f, 1, .8f});
	}
	SetColor4f(1, 1, 1, 1);
	OGL_PopState();

	if (inTunnel && gBubbleLeft > 0.0f)
	{
		OGLPoint3D p = PlaceAt(gS, gA, RIDE_HEIGHT + gH, nil, nil);
		DrawSoapBubble(&p, 245.0f, gClock, gBubbleLeft < .8f ? .6f + .4f * sinf(gClock * 40.0f) : 1);
	}
}


#pragma mark - The rocket

static ObjNode* MakeThing(int group, int type, float scale, int slot, uint32_t flags)
{
	NewObjectDefinitionType def = { .group = group, .type = type, .flags = flags | STATUS_BIT_DONTCULL, .slot = slot, .scale = scale };
	return MakeNewDisplayGroupObject(&def);
}

static void PlaceRocket(OGLPoint3D centre, OGLVector3D nose, OGLVector3D back, float length)		// back = the side we see
{
	OGLVector3D z = {-back.x, -back.y, -back.z}, x = Cross(nose, z);			// (its door is on the other)
	const OGLBoundingBox* b = &gRocketObj->BBox;
	float k = length / (b->max.y - b->min.y);

	gRocketObj->Scale = (OGLVector3D) {k, k, k};
	gRocketObj->Coord = Along(centre, nose, -(b->max.y + b->min.y) * .5f * k);
	SetAxes(gRocketObj, x, nose, z);

	gDoorObj->Scale = gRocketObj->Scale;
	gDoorObj->Coord = Along(Along(gRocketObj->Coord, nose, ROCKET_DOOR_Y * k), z, ROCKET_DOOR_Z * k);
	SetAxes(gDoorObj, x, nose, z);

	float c = cosf(gClock * 2.6f), s = sinf(gClock * 2.6f), w = length * .0029f;
	gCoreObj->Scale = (OGLVector3D) {w, w, w};
	gCoreObj->Coord = Along(centre, nose, length * .04f);
	SetAxes(gCoreObj, (OGLVector3D) {x.x * c + z.x * s, x.y * c + z.y * s, x.z * c + z.z * s}, nose, (OGLVector3D) {z.x * c - x.x * s, z.y * c - x.y * s, z.z * c - x.z * s});
}

static void HideRocket(Boolean hide)
{
	ObjNode* n[] = {gRocketObj, gDoorObj, gCoreObj};
	for (int i = 0; i < 3; i++)
		if (hide)
			n[i]->StatusBits |= STATUS_BIT_HIDDEN;
		else
			n[i]->StatusBits &= ~STATUS_BIT_HIDDEN;
}

static void ThrowBits(OGLPoint3D p, OGLVector3D v, int count, float size, int model)
{
	for (int i = 0; i < MAX_BITS && count > 0; i++)
	{
		if (gBits[i].node)
			continue;
		count--;
		ObjNode* n = gBits[i].node = MakeThing(MODEL_GROUP_LEVELSPECIFIC, model, size * (.5f + RandomFloat()) * .01f, 60, 0);
		n->Coord = p;
		n->Rot = (OGLVector3D) {RandomFloat() * 6, RandomFloat() * 6, 0};
		gBits[i].v = (OGLVector3D) {v.x + RandomFloat2() * 900.0f, v.y + RandomFloat2() * 900.0f, v.z + RandomFloat2() * 900.0f};
		gBits[i].life = 1.3f;
	}
}

static void MoveBits(void)
{
	float fps = gFramesPerSecondFrac;
	for (int i = 0; i < MAX_BITS; i++)
	{
		Bit* b = &gBits[i];
		if (!b->node)
			continue;
		b->life -= fps;
		if (b->life <= 0.0f)
		{
			DeleteObject(b->node);
			b->node = nil;
			continue;
		}
		b->node->Coord = Along(b->node->Coord, b->v, fps);
		b->node->Rot.x += fps * 7.0f;
		b->node->Rot.y += fps * 5.0f;
		if (b->life < .5f)
			b->node->Scale.x = b->node->Scale.y = b->node->Scale.z *= 1.0f - fps * 5.0f;
		UpdateObjectTransforms(b->node);
	}
}

static void Sound(int effect, float volume, float rate)
{
	PlayEffect_Parms(effect, FULL_CHANNEL_VOLUME * volume, FULL_CHANNEL_VOLUME * volume, NORMAL_CHANNEL_RATE * rate);
}


#pragma mark - What happens

static void StartRun(void)											// from the last checkpoint
{
	gS = kCheckpoints[gCheckpoint];
	gA = gCamA = gTurn = gSteer = 0;
	gH = gRise = gBoost = gStun = gBubbleLeft = gShake = 0;
	gSpeed = SPEED;
	gSafe = 2.0f;
	gCharge = BUBBLE_TIME;
	gKeyHeld = false;
	gChaser = -1;
	gLookBack = 0;
	gPlayerInfo.health = 1;
	gPhase = PHASE_RUN;
	gPhaseClock = 0;
	for (int i = 0; i < gNumThings; i++)
		if (gThings[i].s >= gS && gThings[i].kind != LIFE)
			gThings[i].gone = false;
	HideRocket(false);
}

static void Die(void)
{
	OGLVector3D t;
	OGLPoint3D p = PlaceAt(gS, gA, RIDE_HEIGHT + gH, &t, nil);

	gPhase = PHASE_DEAD;
	gPhaseClock = 0;
	gBubbleLeft = 0;
	gPlayerInfo.health = 0;
	HideRocket(true);
	ThrowBits(p, (OGLVector3D) {t.x * 900, t.y * 900, t.z * 900}, 26, 34, TUNNEL_ObjType_Chunk);
	Sound(EFFECT_PLAYERCRASH, 1, 1);
	Sound(EFFECT_FLAREEXPLODE, 1, .6f);
	Rumble(1, 700);
}

static void Hurt(float damage)
{
	gPlayerInfo.health -= damage;
	gSafe = 1.7f;
	gStun = .8f;
	gBoost = 0;
	gShake = 1;
	Rumble(.7f, 300);
	if (gPlayerInfo.health <= .001f)
		Die();
}

static void HitThing(Thing* q, OGLPoint3D where)
{
	switch (q->kind)
	{
		case CELL:
			gPlayerInfo.health = SDL_min(gPlayerInfo.health + .04f, 1.0f);
			gScore += 50;
			Sound(EFFECT_ATOMCHIME, .8f, 1);
			break;

		case LIFE:
			gPlayerInfo.lives++;
			Sound(EFFECT_NEWLIFE, 1, 1);
			ShowMessage(STR_TUNNEL_NEWLIFE, 3);
			break;

		case BOOST:
			gBoost = SDL_max(gBoost, 2.2f);
			gScore += 100;
			Sound(EFFECT_NOVACHARGE, .8f, 1.5f);
			break;

		default:
			if (gBubbleLeft > 0.0f)									// it bounces away, broken
				gScore += 100;
			else if (gSafe > 0.0f)
				return;
			else
				Hurt(.22f);
			Sound(EFFECT_SHATTER, 1, .7f);
			ThrowBits(where, (OGLVector3D) {0, 0, -gSpeed * .6f}, 12, q->size * .4f, TUNNEL_ObjType_Chunk);
			break;
	}
	q->gone = true;
}

static void FallIntoHole(void)										// it spits him out where he was some seconds ago
{
	Sound(EFFECT_TELEPORTHUMAN, 1, .45f);
	Hurt(.25f);
	if (gPhase != PHASE_RUN)
		return;
	gS = SDL_max(gS - REWIND, kCheckpoints[gCheckpoint]);
	gA += 2.0f;														// not in front of the same hole
	gCamA = gA;
	gTurn = gH = gRise = 0;
	gStun = 0;
	gSafe = 2.5f;
	gRewindFlash = 1.4f;
	ShowMessage(STR_TUNNEL_FELL, 4);
}

static float HeightOf(const Thing* q)
{
	if (q->kind == CROSSER)											// from one side to the other
		return RADIUS - (RADIUS - 150.0f) * cosf(q->spin + gClock * 1.5f);
	return q->h;
}

static void MoveThings(float before)
{
	static const Byte kModels[] = {[CELL] = TUNNEL_ObjType_Cell, [BOOST] = TUNNEL_ObjType_BoostRing};
	float fps = gFramesPerSecondFrac, shipX = sinf(gA) * (RADIUS - RIDE_HEIGHT - gH), shipY = -cosf(gA) * (RADIUS - RIDE_HEIGHT - gH);

	for (int i = 0; i < gNumThings; i++)
	{
		Thing* q = &gThings[i];
		Boolean here = !q->gone && q->kind != HOLE && q->s > gS - 1500.0f && q->s < gS + VIEW;

		if (!here)
		{
			if (q->node)
				DeleteObject(q->node);
			q->node = nil;
			continue;
		}
		if (q->kind == ROLLER || q->kind == BOOST)
			q->a = WrapAngle(q->a + q->spin * fps);
		if (!q->node)
		{
			Boolean rock = q->kind <= CROSSER;
			int group = q->kind == LIFE ? MODEL_GROUP_GLOBAL : MODEL_GROUP_LEVELSPECIFIC, type = q->kind == LIFE ? GLOBAL_ObjType_FreeLifePOW : rock ? q->model : kModels[q->kind];
			q->node = MakeThing(group, type, rock ? q->size * .01f : q->kind == CELL ? 1.3f : q->kind == LIFE ? 2.0f : q->size * .0125f, 50, q->kind == ROCK || rock ? 0 : STATUS_BIT_NOLIGHTING);
			q->node->Rot = (OGLVector3D) {Hash(i) * 6, Hash(i + 1) * 6, Hash(i + 2) * 6};
		}

		float h = HeightOf(q);
		OGLVector3D t, in;
		OGLPoint3D p = PlaceAt(q->s, q->a, h, &t, &in);
		ObjNode* n = q->node;
		n->Coord = p;
		if (q->kind == BOOST)										// it faces him
			SetAxes(n, Cross(in, t), in, t);
		else
		{
			if (q->kind == ROLLER)
				n->Rot.z -= q->spin * fps * RADIUS / q->size * .6f;
			else if (q->kind != ROCK)
			{
				n->Rot.y += fps * 2.2f;
				n->Rot.x += q->kind == CROSSER ? fps * 1.4f : 0;
			}
			UpdateObjectTransforms(n);
		}

				/* DOES HE TOUCH IT? */

		if (gPhase != PHASE_RUN)
			continue;
		float r = q->size * (q->kind <= CROSSER ? .82f : 1.35f), deep = SDL_min(r, 170.0f);
		if (q->s < before - deep || q->s > gS + deep)
			continue;
		float dx = sinf(q->a) * (RADIUS - h) - shipX, dy = -cosf(q->a) * (RADIUS - h) - shipY;
		if (dx * dx + dy * dy < (r + ROCKET_SIZE) * (r + ROCKET_SIZE))
			HitThing(q, p);
	}
}

static float FeelHoles(float before)								// returns their pull
{
	float pull = 0;

	for (int i = 0; i < gNumThings && gPhase == PHASE_RUN; i++)
	{
		const Thing* q = &gThings[i];
		float ahead = q->s - gS;
		if (q->kind != HOLE || ahead > HOLE_REACH || q->s < before)
			continue;
		float d = WrapAngle(q->a - gA), arc = fabsf(d) * RADIUS;
		if (q->s > gS)
		{
			float closeness = 1.0f - ahead / HOLE_REACH;
			pull += (d > 0 ? 1 : -1) * closeness * Clamp01(1.0f - arc / 1700.0f) * Clamp01(arc / 60.0f) * 6.4f;
			continue;
		}

				/* HE IS PASSING IT NOW */

		if (arc < HOLE_CORE + 20.0f)
		{
			if (gBubbleLeft <= 0.0f && gSafe <= 0.0f)
			{
				FallIntoHole();
				return 0;
			}
		}
		else if (arc < HOLE_EDGE)
		{
			gBoost = SDL_max(gBoost, 3.6f);
			gCharge = BUBBLE_TIME;
			gScore += 500;
			gShake = .5f;
			Sound(EFFECT_NOVACHARGE, 1, 1.1f);
			Sound(EFFECT_DARTWOOSH, 1, .7f);
			ShowMessage(STR_TUNNEL_SLING, 2);
		}
	}
	return gBubbleLeft > 0.0f ? 0 : pull;
}

static void MoveJumpKey(void)
{
	float fps = gFramesPerSecondFrac;

	if (gBubbleLeft > 0.0f)
	{
		gBubbleLeft -= fps;
		if (gBubbleLeft <= 0.0f)
		{
			gBubbleLeft = 0;
			gCharge = 0;
			Sound(EFFECT_FREEZEPOOF, .5f, 1.5f);
		}
	}
	else
		gCharge = SDL_min(gCharge + fps * .6f, BUBBLE_TIME);

	if (GetNewNeedState(kNeed_Jump))
	{
		gKeyHeld = true;
		gHold = 0;
	}
	if (!gKeyHeld)
		return;
	if (GetNeedState(kNeed_Jump))
	{
		gHold += fps;
		if (gHold > TAP_TIME)
		{
			gKeyHeld = false;
			if (gBubbleLeft <= 0.0f && gCharge > .8f)
			{
				gBubbleLeft = gCharge;
				Sound(EFFECT_WEAPONWHIR, 1, 1.75f);
			}
		}
	}
	else
	{
		gKeyHeld = false;
		if (gH <= 0.0f)
		{
			gRise = HOP_SPEED;
			Sound(EFFECT_JUMPJET, .7f, 1.4f);
		}
	}
}

static void MoveRun(void)
{
	static const struct { float at; LocStrID text; } kHints[] =
	{
		{1500, STR_TUNNEL_HINT_TURN}, {15000, STR_TUNNEL_HINT_BUBBLE}, {71000, STR_TUNNEL_HINT_HOP}, {152000, STR_TUNNEL_HINT_HOLE},
		{213000, STR_TUNNEL_HINT_RINGS}, {CHASE_START + 200, STR_TUNNEL_HINT_CHASE},
	};
	float fps = gFramesPerSecondFrac, before = gS;

			/* STEERING */

	float steer = 0;
	if (gLookBack <= 0.0f)
	{
		steer = gPlayerInfo.analogControlX;
		if (GetNeedState(kNeed_TurnLeft))
			steer = -1;
		if (GetNeedState(kNeed_TurnRight))
			steer = 1;
		MoveJumpKey();
	}
	if (gStun > 0.0f)
		steer *= .4f;
	gSteer += (steer - gSteer) * SDL_min(fps * 9.0f, 1.0f);
	gTurn += (steer * TURN_ACCEL + FeelHoles(before)) * fps;
	gTurn *= SDL_max(1.0f - TURN_FRICTION * fps, 0);
	gA = WrapAngle(gA + gTurn * fps);

			/* HOP */

	gRise -= HOP_GRAVITY * fps;
	gH += gRise * fps;
	if (gH <= 0.0f)
		gH = gRise = 0;

			/* SPEED */

	float want = SPEED;
	if (GetNeedState(kNeed_Forward))
		want *= 1.12f;
	if (GetNeedState(kNeed_Backward))
		want *= .8f;
	if (gBoost > 0.0f)
		want = BOOST_SPEED;
	if (gStun > 0.0f)
		want = SPEED * .6f;
	gSpeed += (want - gSpeed) * SDL_min(fps * 3.0f, 1.0f);
	gBoost = SDL_max(gBoost - fps, 0);
	gStun = SDL_max(gStun - fps, 0);
	gSafe = SDL_max(gSafe - fps, 0);
	gS += gSpeed * fps;

			/* HOLES ARE FELT BEFORE MOVING: HAS HE PASSED ONE IN THIS FRAME? */

	FeelHoles(before);
	if (gPhase != PHASE_RUN)
		return;

			/* THE GIANT HOLE */

	if (gS > CHASE_START && gChaser < 0.0f && gS < LENGTH - 20000.0f)
	{
		gChaser = 7500;
		gLookBack = 2.6f;
		gSafe = SDL_max(gSafe, 3.5f);
		Sound(EFFECT_TELEPORTHUMAN, 1, .35f);
		Rumble(1, 900);
	}
	if (gChaser >= 0.0f)
	{
		gLookBack -= fps;
		if (gLookBack <= 0.0f)
			gChaser = SDL_min(gChaser + (gSpeed - CHASER_SPEED) * fps, CHASER_FAR);
		gShake = SDL_max(gShake, .3f * (1.0f - gChaser / CHASER_FAR));
		if (gChaser < 250.0f)
		{
			gRewindFlash = 1;
			Die();
			return;
		}
		if (gS > LENGTH - 5000.0f)									// out of its reach
			gChaser = -1;
	}

			/* CHECKPOINTS AND ADVICE */

	if (gCheckpoint < (int) SDL_arraysize(kCheckpoints) - 1 && gS >= kCheckpoints[gCheckpoint + 1])
	{
		gCheckpoint++;
		Sound(EFFECT_CHECKPOINTHIT, 1, 1);
	}
	while (gNextHint < (int) SDL_arraysize(kHints) && gS > kHints[gNextHint].at)
		ShowMessage(kHints[gNextHint++].text, 6);

	MoveThings(before);
	if (gS >= LENGTH)
		gPhase = PHASE_ARRIVE;
}

static void PlaceEverything(void)									// rocket and camera, in the tunnel
{
	float fps = gFramesPerSecondFrac;
	OGLVector3D t, in, camIn, camT;
	OGLPoint3D p = PlaceAt(gS, gA, RIDE_HEIGHT + gH, &t, &in);
	OGLVector3D side = Cross(t, in);

			/* IT BANKS AND POINTS WHERE IT GOES */

	float yaw = Clamp01(fabsf(gTurn) / 3.0f) * (gTurn > 0 ? .38f : -.38f), bank = gSteer * .5f, spin = gStun > 0 ? gStun * gStun * 9.0f : 0;
	OGLVector3D nose = Unit((OGLVector3D) {t.x + side.x * yaw + in.x * gRise * .0003f, t.y + side.y * yaw + in.y * gRise * .0003f, t.z + side.z * yaw + in.z * gRise * .0003f});
	float c = cosf(bank + spin), s = sinf(bank + spin);
	OGLVector3D back = {in.x * c + side.x * s, in.y * c + side.y * s, in.z * c + side.z * s};
	OGLVector3D x = Unit(Cross(nose, back));
	PlaceRocket(p, nose, Cross(x, nose), ROCKET_LENGTH);
	if (gPhase == PHASE_RUN)
		HideRocket(gSafe > 0.0f && gStun <= 0.0f && gLookBack <= 0.0f && fmodf(gSafe, .2f) < .07f);

			/* CAMERA */

	gCamA += WrapAngle(gA - gCamA) * SDL_min(fps * 6.0f, 1.0f);
	gShake = SDL_max(gShake - fps * 1.6f, 0);
	OGLPoint3D from, to;
	if (gLookBack > 0.0f)											// from ahead: he sees what comes
	{
		from = PlaceAt(gS + 620.0f, gCamA + .35f, 430, nil, &camIn);
		to = PlaceAt(gS - 900.0f, gCamA, 560, nil, nil);
	}
	else
	{
		from = PlaceAt(gS - 760.0f - 160.0f * Clamp01(gBoost), gCamA, 440.0f + gH * .35f, &camT, &camIn);
		to = PlaceAt(gS + 900.0f, gCamA, 250.0f + gH * .3f, nil, nil);
	}
	from.x += sinf(gClock * 71.0f) * 26.0f * gShake;
	from.y += sinf(gClock * 83.0f) * 26.0f * gShake;
	OGL_UpdateCameraFromToUp(&from, &to, &camIn);
}


#pragma mark - The two movies

static void HideTunnel(void)
{
	for (int i = 0; i < gNumThings; i++)
	{
		if (gThings[i].node)
			DeleteObject(gThings[i].node);
		gThings[i].node = nil;
	}
	for (ObjNode *n = gFirstNodePtr, *next; n; n = next)
	{
		next = n->NextNode;
		if (n->Kind == 77 && n->Genre == TEXTMESH_GENRE)
			n->StatusBits |= STATUS_BIT_HIDDEN;
	}
	if (gLivesText)
		DeleteObject(gLivesText);
	if (gMessage)
		DeleteObject(gMessage);
	gLivesText = gMessage = nil;
}

static void MakePlanet(int type, int clouds, OGLColorRGBA glow, float turn, float x, float y, float z, float scale)
{
	const uint32_t flags = STATUS_BIT_ROTYZX | STATUS_BIT_UVTRANSFORM | STATUS_BIT_NOFOG;

	gPlanet = MakeThing(PLANETS_GROUP, type, scale, 20, flags);
	ObjNode* c = MakeThing(PLANETS_GROUP, clouds, scale, 21, flags | STATUS_BIT_KEEPBACKFACES | STATUS_BIT_NOZWRITES);
	ObjNode* g = MakeThing(PLANETS_GROUP, INTRO_ObjType_PlanetGlow, scale * 1.3f, 22, flags | STATUS_BIT_GLOW | STATUS_BIT_NOZWRITES);
	g->ColorFilter = glow;
	gPlanet->Rot.y = turn;
	gPlanet->ChainNode = c;
	c->ChainNode = g;
	for (ObjNode* n = gPlanet; n; n = n->ChainNode)
	{
		n->Coord = (OGLPoint3D) {x, y, z};
		UpdateObjectTransforms(n);
	}
}

static void DeletePlanet(void)
{
	if (gPlanet)
		DeleteObject(gPlanet);										// (with its chain)
	gPlanet = nil;
}

static void MovePlanetSurface(void)
{
	if (gPlanet)
	{
		gPlanet->TextureTransformU -= gFramesPerSecondFrac * .01f;
		gPlanet->ChainNode->TextureTransformU -= gFramesPerSecondFrac * .015f;
	}
}

static Boolean MoveLeaving(void)									// true = in the tunnel
{
	float t = gPhaseClock, jump = SDL_max(t - 2.6f, 0);
	OGLVector3D nose = Unit((OGLVector3D) {.16f, .05f, -1});
	OGLPoint3D p = {-190.0f + t * 45.0f, -90.0f + t * 10.0f, -1150.0f - t * 60.0f - jump * jump * 26000.0f};
	PlaceRocket(p, nose, Unit(Cross(Cross(nose, (OGLVector3D) {-.3f, 1, 0}), nose)), ROCKET_LENGTH);

	OGLPoint3D from = {0, 60, 0}, to = {0, 0, -1000};
	OGL_UpdateCameraFromTo(&from, &to);
	gBoost = Clamp01(t - 1.8f);
	if (t > 3.1f)
		gRewindFlash = 1.3f;
	return t > 3.3f || (t > .5f && UserWantsOut());
}

static Boolean MoveArriving(void)									// true = over
{
	float t = gPhaseClock, k = Clamp01(t / 6.0f), u = 1.0f - k;
	static OGLPoint3D last;
	static Boolean spoken;

	k = 1.0f - u * u;
	u = 1.0f - k;
	OGLPoint3D p = {-420.0f * u * u + 2 * u * k * 900.0f + 600.0f * k * k, -260.0f * u * u - 2 * u * k * 300.0f + 1900.0f * k * k, -300.0f * u * u - 2 * u * k * 2600.0f - 9500.0f * k * k};
	if (t < .05f)
	{
		last = (OGLPoint3D) {p.x - 1, p.y, p.z + 3};
		spoken = false;
	}
	OGLVector3D nose = Unit((OGLVector3D) {p.x - last.x, p.y - last.y, p.z - last.z});
	if (fabsf(p.z - last.z) < .5f)
		nose = Unit((OGLVector3D) {0, .25f, -1});
	last = p;
	PlaceRocket(p, nose, Unit(Cross(Cross(nose, (OGLVector3D) {0, 1, 0}), nose)), ROCKET_LENGTH);

	OGLPoint3D from = {0, 40, 260}, to = {60, 0, -1000};
	OGL_UpdateCameraFromTo(&from, &to);
	if (!spoken && t > 1.6f)
	{
		spoken = true;
		ShowMessage(STR_TUNNEL_ARRIVED, 6);
	}
	return t > 8.5f || (t > 1.0f && UserWantsOut());
}


#pragma mark - Begin and end

static void Setup(void)
{
	FSSpec				spec;
	OGLSetupInputType	viewDef;

	OGL_NewViewDef(&viewDef);
	viewDef.view.clearColor		= (OGLColorRGBA) {0, 0, .02f, 1};
	viewDef.view.clearBackBuffer = true;
	viewDef.camera.fov			= 1.25f;
	viewDef.camera.hither		= 60;
	viewDef.camera.yon			= 34000;
	viewDef.camera.from			= (OGLPoint3D) {0, 60, 0};
	viewDef.camera.to			= (OGLPoint3D) {0, 0, -1000};
	viewDef.styles.useFog		= true;
	viewDef.styles.fogStart		= 9000;
	viewDef.styles.fogEnd		= 31000;
	viewDef.lights.ambientColor	= (OGLColorRGBA) {.42f, .42f, .5f, 1};
	viewDef.lights.numFillLights = 1;
	viewDef.lights.fillDirection[0] = (OGLVector3D) {.5f, -.6f, -.62f};
	viewDef.lights.fillColor[0]	= (OGLColorRGBA) {.95f, .92f, .88f, 1};
	OGL_SetupWindow(&viewDef);
	gDrawLensFlare = false;

	InitEffects();
	LoadSpriteGroup(SPRITE_GROUP_SPHEREMAPS, SPHEREMAP_SObjType_COUNT, "spheremap");
	gWallTexture = OGL_TextureMap_LoadTGA(":Sprites:tunnel:wall.tga", 0, nil, nil);
	gStreakTexture = OGL_TextureMap_LoadTGA(":Sprites:tunnel:streaks.tga", 0, nil, nil);

	FSMakeFSSpec(gDataSpec.vRefNum, gDataSpec.parID, ":Models:tunnel.bg3d", &spec);
	ImportBG3D(&spec, MODEL_GROUP_LEVELSPECIFIC);
	FSMakeFSSpec(gDataSpec.vRefNum, gDataSpec.parID, ":Models:global.bg3d", &spec);
	ImportBG3D(&spec, MODEL_GROUP_GLOBAL);
	FSMakeFSSpec(gDataSpec.vRefNum, gDataSpec.parID, ":Models:LevelIntro.bg3d", &spec);
	ImportBG3D(&spec, PLANETS_GROUP);
	BG3D_SphereMapGeomteryMaterial(MODEL_GROUP_GLOBAL, GLOBAL_ObjType_Rocket, -1, MULTI_TEXTURE_COMBINE_ADD, SPHEREMAP_SObjType_Blue);
	BG3D_SphereMapGeomteryMaterial(MODEL_GROUP_GLOBAL, GLOBAL_ObjType_RocketDoor, -1, MULTI_TEXTURE_COMBINE_ADD, SPHEREMAP_SObjType_Blue);

	SDL_memset(gBits, 0, sizeof(gBits));
	gMessage = gTitle = gLivesText = gPlanet = nil;
	gPlayerInfo.objNode = nil;
	gClock = gPhaseClock = gRewindFlash = gBoost = 0;
	gCheckpoint = gNextHint = 0;
	gGameOver = gLevelCompleted = false;
	gNumHumansRescuedTotal = gNumHumansInLevel = 0;					// for the bonus
	SDL_memset(gNumHumansRescuedOfType, 0, sizeof(gNumHumansRescuedOfType));
	gChaser = -1;
	gSpeed = SPEED;
	BuildCourse();

	static const struct { int slot; void (*draw)(ObjNode*); } kDrawers[] = {{5, DrawWall}, {SLOT_OF_DUMB + 40, DrawGlow}, {SPRITE_SLOT + 5, DrawPanel}};
	for (int i = 0; i < (int) SDL_arraysize(kDrawers); i++)
	{
		NewObjectDefinitionType def = { .genre = CUSTOM_GENRE, .slot = kDrawers[i].slot, .flags = STATUS_BIT_DONTCULL, .scale = 1 };
		MakeNewObject(&def)->CustomDrawFunction = kDrawers[i].draw;
	}

	gRocketObj = MakeThing(MODEL_GROUP_GLOBAL, GLOBAL_ObjType_Rocket, 1, 99, STATUS_BIT_NOFOG);
	gDoorObj = MakeThing(MODEL_GROUP_GLOBAL, GLOBAL_ObjType_RocketDoor, 1, 99, STATUS_BIT_NOFOG);
	gCoreObj = MakeThing(MODEL_GROUP_LEVELSPECIFIC, TUNNEL_ObjType_HyperCore, 1, 99, STATUS_BIT_NOFOG);
}

static void UpdateEngineSound(void)
{
	if (gRocketObj->StatusBits & STATUS_BIT_HIDDEN && gPhase == PHASE_DEAD)
		StopAChannel(&gRocketObj->EffectChannel);
	else if (gRocketObj->EffectChannel == -1)
		gRocketObj->EffectChannel = PlayEffect_Parms3D(EFFECT_ROCKET, &gRocketObj->Coord, NORMAL_CHANNEL_RATE, .35f);
	else
	{
		Update3DSoundChannel(EFFECT_ROCKET, &gRocketObj->EffectChannel, &gRocketObj->Coord);
		if (gRocketObj->EffectChannel != -1)
			ChangeChannelRate(gRocketObj->EffectChannel, NORMAL_CHANNEL_RATE * (.75f + .35f * gSpeed / SPEED));
	}
}

static void Cleanup(void)
{
	StopAllEffectChannels();
	DeleteAllObjects();
	glDeleteTextures(1, &gWallTexture);
	glDeleteTextures(1, &gStreakTexture);
	DisposeEffects();
	DisposeAllSpriteGroups();
	DisposeAllBG3DContainers();
	OGL_DisposeWindowSetup();
	Pomme_FlushPtrTracking(true);
	SDL_memset(gThings, 0, sizeof(gThings));
}

void PlayTunnel(void)
{
	Setup();
	gPhase = PHASE_LEAVE;
	MakePlanet(INTRO_ObjType_Opale, INTRO_ObjType_OpaleClouds, (OGLColorRGBA) {.85f, .8f, 1, .99f}, PI2 / 3, -8200, -2600, -17000, 60);
	NewObjectDefinitionType title = { .coord = {0, -150, 0}, .scale = .9f, .slot = SPRITE_SLOT + 11 };
	gTitle = TextMesh_New(Localize(STR_LEVEL_1 + gLevelNum), kTextMeshAlignCenter, &title);
	gTitle->ColorFilter.a = 0;

	MakeFadeEvent(true, 1.0);
	MyFlushEvents();
	CaptureMouse(true);
	UpdateInput();
	CalcFramesPerSecond();
	CalcFramesPerSecond();
	gIsInGame = true;

	Boolean over = false;
	while (!over && !gGameOver)
	{
		UpdateInput();
		gClock += gFramesPerSecondFrac;
		gPhaseClock += gFramesPerSecondFrac;
		gRewindFlash = SDL_max(gRewindFlash - gFramesPerSecondFrac * 1.5f, 0);
		MoveObjects();

		switch (gPhase)
		{
			case PHASE_LEAVE:
				if (MoveLeaving())
				{
					DeletePlanet();
					MakeLabels();
					StartRun();
					gRewindFlash = 1.3f;
					Sound(EFFECT_TELEPORTHUMAN, 1, .6f);
					gSpeed = BOOST_SPEED;
					PlaceEverything();
				}
				break;

			case PHASE_RUN:
				MoveRun();
				if (gPhase == PHASE_ARRIVE)
				{
					HideTunnel();
					HideRocket(false);
					gPhaseClock = gBoost = gStun = 0;
					MakePlanet(INTRO_ObjType_Earth, INTRO_ObjType_EarthClouds, (OGLColorRGBA) {.7f, .7f, 1, .99f}, PI2 / 3 - 1.05f, 700, 200, -15000, 66);
					MakeWhiteFlash();
					Sound(EFFECT_TELEPORTHUMAN, 1, .6f);
					MoveArriving();
				}
				else
					PlaceEverything();
				break;

			case PHASE_DEAD:
				gSpeed *= SDL_max(1.0f - gFramesPerSecondFrac * 2.0f, 0);
				gS += gSpeed * gFramesPerSecondFrac;
				MoveThings(gS);
				PlaceEverything();
				if (gPhaseClock > 2.2f)
				{
					if (gPlayerInfo.lives == 0)
						gGameOver = true;
					else
					{
						gPlayerInfo.lives--;
						StartRun();
						gRewindFlash = 1.4f;
						PlaceEverything();
					}
				}
				break;

			case PHASE_ARRIVE:
				over = MoveArriving();
				break;
		}
		MovePlanetSurface();
		MoveBits();
		UpdateTexts();
		UpdateEngineSound();

		OGL_DrawScene(DrawObjects);

		if (GetNewNeedState(kNeed_UIPause) || IsCmdQPressed())
		{
			CaptureMouse(false);
			DoPaused();
			CaptureMouse(true);
		}
		CalcFramesPerSecond();
		gGameFrameNum++;
		if (GetKeyState(SDL_SCANCODE_GRAVE) && GetNewKeyState(SDL_SCANCODE_F10))		// same cheat as in the other levels
			break;
	}

	gIsInGame = false;
	OGL_FadeOutScene(DrawObjects, NULL);
	CaptureMouse(false);
	MyFlushEvents();
	Cleanup();
}
