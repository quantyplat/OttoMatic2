// ELECTRICITY.C
// Lightning, shock waves that run along the ground (jump them) and thunderbolts that announce where they fall.
// Everything is drawn by one object, after the others. This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"

#define	MAX_BOLTS			160
#define	MAX_SQUARES			160
#define	MAX_RINGS			40
#define	MAX_SHOCKS			10
#define	MAX_STRIKES			12

#define	MAX_JOINTS			14
#define	NUM_SHAPES			32
#define	SHAPE_TIME			.045f							// lightning changes shape this often
#define	RING_STEPS			40

#define	SHOCK_HEIGHT		62.0f							// Otto's feet must be higher than this
#define	SHOCK_THICKNESS		55.0f
#define	STRIKE_TIME			.3f
#define	STRIKE_HEIGHT		3400.0f

const OGLColorRGBA kBoltCyan = {.35f, .8f, 1, 1};
const OGLColorRGBA kBoltPink = {1, .35f, .85f, 1};
const OGLColorRGBA kBoltGold = {1, .75f, .3f, 1};

static struct { OGLPoint3D from, to; float width; OGLColorRGBA colour; }	gBolts[MAX_BOLTS];
static struct { OGLPoint3D centre; float half, rot; OGLColorRGBA colour; }	gSquares[MAX_SQUARES];
static struct { float x, z, radius, width; OGLColorRGBA colour; }			gRings[MAX_RINGS];
static struct { Boolean active, hasHit; float x, z, radius, maxRadius, speed, damage; OGLColorRGBA colour; }	gShocks[MAX_SHOCKS];
static struct { Boolean active, fallen; float x, z, delay, timer, radius, damage; }	gStrikes[MAX_STRIKES];
static int		gNumBolts, gNumSquares, gNumRings;

static float	gShapes[NUM_SHAPES][MAX_JOINTS + 1][2];
static float	gShapeTimer;


/******************* WHAT TO DRAW IN THIS FRAME *********************/

void AddBolt(const OGLPoint3D* from, const OGLPoint3D* to, float width, const OGLColorRGBA* colour)
{
	const OGLPoint3D* c = &gGameViewInfoPtr->cameraPlacement.cameraLocation;

	if (gNumBolts >= MAX_BOLTS || CalcQuickDistance(from->x, from->z, c->x, c->z) > 9000.0f)
		return;
	gBolts[gNumBolts].from = *from;
	gBolts[gNumBolts].to = *to;
	gBolts[gNumBolts].width = width;
	gBolts[gNumBolts++].colour = *colour;
}

void AddGlowSquare(const OGLPoint3D* centre, float half, float rot, const OGLColorRGBA* colour)
{
	if (gNumSquares >= MAX_SQUARES)
		return;
	gSquares[gNumSquares].centre = *centre;
	gSquares[gNumSquares].half = half;
	gSquares[gNumSquares].rot = rot;
	gSquares[gNumSquares++].colour = *colour;
}

void AddGlowRing(float x, float z, float radius, float width, const OGLColorRGBA* colour)
{
	if (gNumRings >= MAX_RINGS)
		return;
	gRings[gNumRings].x = x;
	gRings[gNumRings].z = z;
	gRings[gNumRings].radius = radius;
	gRings[gNumRings].width = width;
	gRings[gNumRings++].colour = *colour;
}


#pragma mark - Damage

float DistanceToSegment(float x, float z, const OGLPoint3D* a, const OGLPoint3D* b)
{
	float dx = b->x - a->x, dz = b->z - a->z;
	float t = ClampFloat(((x - a->x) * dx + (z - a->z) * dz) / SDL_max(dx * dx + dz * dz, 1.0f), 0, 1);
	return CalcDistance(x, z, a->x + dx * t, a->z + dz * t);
}

Boolean OttoCanBeZapped(void)
{
	return OttoIsPlaying() && gPlayerInfo.invincibilityTimer <= 0.0f && !IsBubbleOn();
}

Boolean ZapOtto(float fromX, float fromZ, float damage, float push)
{
	ObjNode* otto = gPlayerInfo.objNode;

	if (!OttoCanBeZapped() || !PlayerGotHit(nil, damage))
		return false;

	PlayEffect3D(EFFECT_ZAP, &otto->Coord);
	MakeSparkExplosion(otto->Coord.x, otto->Coord.y, otto->Coord.z, 320, .9f, PARTICLE_SObjType_BlueSpark, 0);

	OGLVector2D d = {otto->Coord.x - fromX, otto->Coord.z - fromZ};
	if (fabsf(d.x) + fabsf(d.y) < 1.0f)
		d = (OGLVector2D) {sinf(otto->Rot.y), cosf(otto->Rot.y)};
	OGLVector2D_Normalize(&d, &d);
	otto->Delta.x = d.x * push;
	otto->Delta.z = d.y * push;
	return true;
}


#pragma mark - Shock waves and thunderbolts

void MakeShockRing(float x, float z, float maxRadius, float speed, float damage, const OGLColorRGBA* colour)
{
	for (int i = 0; i < MAX_SHOCKS; i++)
	{
		if (gShocks[i].active)
			continue;
		gShocks[i].active = true;
		gShocks[i].hasHit = false;
		gShocks[i].x = x;
		gShocks[i].z = z;
		gShocks[i].radius = 60;
		gShocks[i].maxRadius = maxRadius;
		gShocks[i].speed = speed;
		gShocks[i].damage = damage;
		gShocks[i].colour = *colour;

		OGLPoint3D p = {x, GetTerrainY(x, z) + 40.0f, z};
		PlayEffect_Parms3D(EFFECT_FLAREEXPLODE, &p, NORMAL_CHANNEL_RATE * 3 / 2, 1.0f);
		return;
	}
}

static void MoveShocks(float fps)
{
	const ObjNode* otto = gPlayerInfo.objNode;

	for (int i = 0; i < MAX_SHOCKS; i++)
	{
		if (!gShocks[i].active)
			continue;

		gShocks[i].radius += gShocks[i].speed * fps;
		if (gShocks[i].radius > gShocks[i].maxRadius)
		{
			gShocks[i].active = false;
			continue;
		}

		if (gShocks[i].hasHit || !OttoCanBeZapped())
			continue;
		float d = CalcDistance(gShocks[i].x, gShocks[i].z, otto->Coord.x, otto->Coord.z);
		float feet = otto->Coord.y + otto->BottomOff - GetTerrainY(otto->Coord.x, otto->Coord.z);
		if (fabsf(d - gShocks[i].radius) < SHOCK_THICKNESS && feet < SHOCK_HEIGHT)
			gShocks[i].hasHit = ZapOtto(gShocks[i].x, gShocks[i].z, gShocks[i].damage, 650);
	}
}

void MakeStrike(float x, float z, float delay, float radius, float damage)
{
	for (int i = 0; i < MAX_STRIKES; i++)
	{
		if (gStrikes[i].active)
			continue;
		gStrikes[i].active = true;
		gStrikes[i].fallen = false;
		gStrikes[i].x = x;
		gStrikes[i].z = z;
		gStrikes[i].delay = delay;
		gStrikes[i].timer = 0;
		gStrikes[i].radius = radius;
		gStrikes[i].damage = damage;
		return;
	}
}

static void MoveStrikes(float fps)
{
	for (int i = 0; i < MAX_STRIKES; i++)
	{
		if (!gStrikes[i].active)
			continue;

		float x = gStrikes[i].x, z = gStrikes[i].z;
		gStrikes[i].timer += fps;

		if (gStrikes[i].timer < gStrikes[i].delay)					// a ring closes on the place
		{
			float t = gStrikes[i].timer / gStrikes[i].delay;
			OGLColorRGBA c = kBoltCyan;
			c.a = .35f + .5f * t;
			AddGlowRing(x, z, gStrikes[i].radius * (1.8f - .8f * t), 26, &c);
			c.a = .3f * t * (.6f + .4f * sinf(t * 45.0f));
			AddGlowRing(x, z, gStrikes[i].radius * .5f, gStrikes[i].radius * .5f, &c);
			continue;
		}

		if (!gStrikes[i].fallen)
		{
			gStrikes[i].fallen = true;
			OGLPoint3D p = {x, GetTerrainY(x, z) + 30.0f, z};
			float d = CalcDistance(x, z, gPlayerInfo.coord.x, gPlayerInfo.coord.z);
			MakeSparkExplosion(p.x, p.y, p.z, 420, 1.0f, PARTICLE_SObjType_BlueSpark, 0);
			PlayEffect_Parms3D(EFFECT_FLAREEXPLODE, &p, NORMAL_CHANNEL_RATE * (3 + (MyRandomLong() & 1)) / 5, 1.3f);
			if (d < 1000.0f)
				Rumble(.4f, 150);
			if (gStrikes[i].damage > 0.0f && d < gStrikes[i].radius && gPlayerInfo.coord.y - p.y < 500.0f)
				ZapOtto(x, z, gStrikes[i].damage, 750);
		}

		float left = 1.0f - (gStrikes[i].timer - gStrikes[i].delay) / STRIKE_TIME;
		if (left <= 0.0f)
		{
			gStrikes[i].active = false;
			continue;
		}
		OGLPoint3D ground = {x, GetTerrainY(x, z), z}, sky = {x + 300.0f, ground.y + STRIKE_HEIGHT, z - 200.0f};
		OGLColorRGBA c = kBoltCyan;
		c.a = left;
		AddBolt(&sky, &ground, 70, &c);
		AddBolt(&sky, &ground, 34, &c);
		AddGlowRing(x, z, gStrikes[i].radius * .5f, gStrikes[i].radius * .5f, &c);
	}
}


#pragma mark - Drawing

static void DrawBolt(int which)
{
	const OGLPoint3D* camera = &gGameViewInfoPtr->cameraPlacement.cameraLocation;
	OGLPoint3D	p[MAX_JOINTS + 1];
	OGLVector3D	side[MAX_JOINTS + 1];
	OGLVector3D	axis, u, v;
	const OGLPoint3D *a = &gBolts[which].from, *b = &gBolts[which].to;
	const OGLColorRGBA* c = &gBolts[which].colour;
	float (*shape)[2] = gShapes[which % NUM_SHAPES];

	float length = CalcDistance3D(a->x, a->y, a->z, b->x, b->y, b->z);
	if (length < 1.0f)
		return;
	int n = (int) ClampFloat(length / 75.0f, 4, MAX_JOINTS);
	float jag = SDL_min(length * .16f, length / n * .75f);

	axis = (OGLVector3D) {(b->x - a->x) / length, (b->y - a->y) / length, (b->z - a->z) / length};
	OGLVector3D other = fabsf(axis.y) > .8f ? (OGLVector3D) {1, 0, 0} : (OGLVector3D) {0, 1, 0};
	OGLVector3D_Cross(&axis, &other, &u);
	OGLVector3D_Normalize(&u, &u);
	OGLVector3D_Cross(&axis, &u, &v);

	for (int i = 0; i <= n; i++)
	{
		float t = (float) i / n, k = (i == 0 || i == n) ? 0 : jag;
		float du = shape[i][0] * k, dv = shape[i][1] * k;
		p[i].x = a->x + (b->x - a->x) * t + u.x * du + v.x * dv;
		p[i].y = a->y + (b->y - a->y) * t + u.y * du + v.y * dv;
		p[i].z = a->z + (b->z - a->z) * t + u.z * du + v.z * dv;

		OGLVector3D look = {p[i].x - camera->x, p[i].y - camera->y, p[i].z - camera->z};		// the ribbon faces the camera
		OGLVector3D_Cross(&axis, &look, &side[i]);
		OGLVector3D_Normalize(&side[i], &side[i]);
	}

	for (int pass = 0; pass < 2; pass++)							// halo, then core
	{
		float w = gBolts[which].width * (pass ? .22f : 1.0f);
		float r = pass ? 1 : c->r, g = pass ? 1 : c->g, bl = pass ? 1 : c->b, al = c->a * (pass ? 1.0f : .6f);
		for (int s = -1; s <= 1; s += 2)
		{
			glBegin(GL_TRIANGLE_STRIP);
			for (int i = 0; i <= n; i++)
			{
				glColor4f(r, g, bl, al);
				glVertex3f(p[i].x, p[i].y, p[i].z);
				glColor4f(r, g, bl, 0);
				glVertex3f(p[i].x + side[i].x * w * s, p[i].y + side[i].y * w * s, p[i].z + side[i].z * w * s);
			}
			glEnd();
		}
	}
}

static void DrawFlatRing(float x, float z, float radius, float width, const OGLColorRGBA* c)
{
	for (int s = -1; s <= 1; s += 2)
	{
		glBegin(GL_TRIANGLE_STRIP);
		for (int i = 0; i <= RING_STEPS; i++)
		{
			float a = PI2 * i / RING_STEPS, sn = sinf(a), cs = cosf(a), edge = SDL_max(radius + width * s, 0);
			float x1 = x + sn * radius, z1 = z + cs * radius, x2 = x + sn * edge, z2 = z + cs * edge;
			glColor4f(c->r, c->g, c->b, c->a);
			glVertex3f(x1, GetTerrainY(x1, z1) + 9.0f, z1);
			glColor4f(c->r, c->g, c->b, 0);
			glVertex3f(x2, GetTerrainY(x2, z2) + 9.0f, z2);
		}
		glEnd();
	}
}

static void DrawShock(int which)
{
	float x = gShocks[which].x, z = gShocks[which].z, r = gShocks[which].radius;
	OGLColorRGBA c = gShocks[which].colour;
	c.a = ClampFloat((gShocks[which].maxRadius - r) / 250.0f, 0, 1);

	DrawFlatRing(x, z, r, 60, &c);

	const int steps = RING_STEPS * 2;								// a crackling crest
	int shape = (int) (gShapes[0][1][0] * 1000.0f) & 7;
	glBegin(GL_TRIANGLE_STRIP);
	for (int i = 0; i <= steps; i++)
	{
		float a = PI2 * i / steps, px = x + sinf(a) * r, pz = z + cosf(a) * r, y = GetTerrainY(px, pz);
		float up = SHOCK_HEIGHT * (.75f + .5f * gShapes[(i / 8 + shape) % NUM_SHAPES][i % steps % MAX_JOINTS][0]);
		glColor4f(1, 1, 1, c.a * .85f);
		glVertex3f(px, y + 4.0f, pz);
		glColor4f(c.r, c.g, c.b, 0);
		glVertex3f(px, y + up + 22.0f, pz);
	}
	glEnd();
}

static void DrawElectricity(ObjNode* theNode)
{
	(void) theNode;

	OGL_PushState();
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_CULL_FACE);
	glDisable(GL_FOG);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	glDepthMask(GL_FALSE);

	for (int i = 0; i < gNumSquares; i++)
	{
		const OGLPoint3D* p = &gSquares[i].centre;
		const OGLColorRGBA* c = &gSquares[i].colour;
		float h = gSquares[i].half, s = sinf(gSquares[i].rot) * h, k = cosf(gSquares[i].rot) * h;
		glBegin(GL_TRIANGLE_FAN);
		glColor4f(c->r, c->g, c->b, c->a * .55f);
		glVertex3f(p->x, p->y, p->z);
		glColor4f(c->r, c->g, c->b, c->a);
		glVertex3f(p->x + k + s, p->y, p->z - s + k);
		glVertex3f(p->x + k - s, p->y, p->z - s - k);
		glVertex3f(p->x - k - s, p->y, p->z + s - k);
		glVertex3f(p->x - k + s, p->y, p->z + s + k);
		glVertex3f(p->x + k + s, p->y, p->z - s + k);
		glEnd();
	}
	for (int i = 0; i < gNumRings; i++)
		DrawFlatRing(gRings[i].x, gRings[i].z, gRings[i].radius, gRings[i].width, &gRings[i].colour);
	for (int i = 0; i < MAX_SHOCKS; i++)
		if (gShocks[i].active)
			DrawShock(i);
	for (int i = 0; i < gNumBolts; i++)
		DrawBolt(i);

	SetColor4f(1, 1, 1, 1);
	OGL_PopState();
}


#pragma mark -

/******************* START OF EACH FRAME *********************/

static void StartElectricFrame(ObjNode* theNode)
{
	(void) theNode;
	float fps = gFramesPerSecondFrac;

	gNumBolts = gNumSquares = gNumRings = 0;

	gShapeTimer -= fps;
	if (gShapeTimer <= 0.0f)
	{
		gShapeTimer = SHAPE_TIME;
		for (int i = 0; i < NUM_SHAPES; i++)
			for (int j = 0; j <= MAX_JOINTS; j++)
			{
				gShapes[i][j][0] = RandomFloat2();
				gShapes[i][j][1] = RandomFloat2();
			}
	}

	MoveShocks(fps);
	MoveStrikes(fps);
}

void InitElectricity(void)
{
	gNumBolts = gNumSquares = gNumRings = 0;
	gShapeTimer = 0;
	SDL_memset(gShocks, 0, sizeof(gShocks));
	SDL_memset(gStrikes, 0, sizeof(gStrikes));

	NewObjectDefinitionType first = { .genre = EVENT_GENRE, .slot = 0, .moveCall = StartElectricFrame, .scale = 1 };	// before all the others
	MakeNewObject(&first);

	NewObjectDefinitionType last =
	{
		.genre	= CUSTOM_GENRE,
		.slot	= PARTICLE_SLOT,								// after the water
		.flags	= STATUS_BIT_DONTCULL | STATUS_BIT_NOLIGHTING | STATUS_BIT_NOFOG,
		.scale	= 1,
	};
	MakeNewObject(&last)->CustomDrawFunction = DrawElectricity;
}
