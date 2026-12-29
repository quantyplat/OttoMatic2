// ROME (LEVEL 10)
// The Earth: from the Circus Maximus to the Colosseum, the Forum, Via dei Fori Imperiali and Piazza Venezia. The monster of the laboratory
// (Enemy_Gorgoplasm.c) falls on the Circus as soon as Otto has walked a little; beaten there, it leaps to the Colosseum, then to Via dei
// Fori, then to Piazza Venezia. Here are the order of things, the scenes, the walls of plasma that close each place, and the trail to the next.
// The plan is in tools/rome_plan.py: the monuments (rome_plan.h), the walls that nobody sees around them (fences of type 31 in the terrain).
// Models: tools/make_rome_models.py. This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"
#include "rome_plan.h"

#define	PX(p)				((p) * MAP2UNIT_VALUE)
#define	NAME_TIME			4.0f

enum { STEP_LANDING, STEP_TALK, STEP_STROLL, STEP_METEOR, STEP_FACE, STEP_FIGHT, STEP_GO, STEP_DROP, STEP_WON, STEP_THANKS };

static int			gStep, gPage, gPlace, gWhere;							// gWhere: which of the four fights
static float		gClock, gNameClock;
static ObjNode		*gName, *gMeteor, *gStatus;
static OGLPoint3D	gImpact, gStrollFrom;
static OGLPoint2D	gOttoWas;
static Boolean		gWasDead;
static float		gTrailClock, gBarShown;

static const float kFori[3][2] = {{2070, 1262}, {1760, 1008}, {820, 258}};			// same as in tools/make_rome.py

		/* WALLS OF PLASMA: ENDS ON THE MAP, AND WHICH FIGHT THEY CLOSE (the doors of the arena are worked out) */

static const struct { float x1, z1, x2, z2; int where; } kGates[] =
{
	{1693, 2415, 1797, 2499, 0},
	{0, 0, 0, 0, 1}, {1, 0, 0, 0, 1}, {2, 0, 0, 0, 1}, {3, 0, 0, 0, 1},
	{1986, 1290, 2092, 1184, 2}, {1380, 734, 1420, 808, 2}, {1022, 505, 1098, 563, 2},
	{925, 239, 825, 365, 3},
};

		/* THE WAY FROM EACH FIGHT TO THE NEXT */

static const float kTrail1[][2] = {{1640, 2590}, {1790, 2400}, {1868, 2200}, {1910, 2060}, {1985, 1722}, {2010, 1580}, {1960, 1440}, {1955, 1370}, {2000, 1360}, {2250, 1450}};
static const float kTrail2[][2] = {{2250, 1450}, {2000, 1360}, {1962, 1346}, {1982, 1318}, {2040, 1240}, {1760, 1008}};
static const float kTrail3[][2] = {{1600, 881}, {1330, 664}, {900, 322}, {742, 232}};
static const struct { const float (*p)[2]; int n; } kTrails[3] = {{kTrail1, 10}, {kTrail2, 6}, {kTrail3, 4}};


/******************* THE FOUR PLACES *********************/

#define	TILT				(20.0f * (PI / 180.0f))							// Colosseum: same as in tools/rome_plan.py
#define	COLOSSEUM_X			PX(2250)
#define	COLOSSEUM_Z			PX(1450)
#define	ARENA_A				1760.0f
#define	ARENA_B				1120.0f

static OGLPoint2D FromArena(float x, float z)
{
	return (OGLPoint2D) {COLOSSEUM_X + x * cosf(TILT) - z * sinf(TILT), COLOSSEUM_Z + x * sinf(TILT) + z * cosf(TILT)};
}

static float NearestOnSegment(float x, float z, float ax, float az, float bx, float bz, float* px, float* pz)
{
	float dx = bx - ax, dz = bz - az, t = ClampFloat(((x - ax) * dx + (z - az) * dz) / (dx * dx + dz * dz), 0, 1);
	*px = ax + dx * t;
	*pz = az + dz * t;
	return t;
}

void RoadToPiazza(float s, float* x, float* z)
{
	for (int i = 0; i < 2; i++)
	{
		float dx = PX(kFori[i + 1][0] - kFori[i][0]), dz = PX(kFori[i + 1][1] - kFori[i][1]), l = sqrtf(dx * dx + dz * dz);
		if (s <= l || i == 1)
		{
			*x = PX(kFori[i][0]) + dx * s / l;
			*z = PX(kFori[i][1]) + dz * s / l;
			return;
		}
		s -= l;
	}
}

float WhereOnRoad(float x, float z)
{
	float best = 1e9f, where = 0, before = 0;
	for (int i = 0; i < 2; i++)
	{
		float px, pz, l = CalcDistance(PX(kFori[i][0]), PX(kFori[i][1]), PX(kFori[i + 1][0]), PX(kFori[i + 1][1]));
		float t = NearestOnSegment(x, z, PX(kFori[i][0]), PX(kFori[i][1]), PX(kFori[i + 1][0]), PX(kFori[i + 1][1]), &px, &pz), d = CalcDistance(x, z, px, pz);
		if (d < best)
		{
			best = d;
			where = before + l * t;
		}
		before += l;
	}
	return where;
}

void KeepInRome(int phase, float* x, float* z, float margin)
{
	float px, pz, most;

	switch (phase)
	{
		case 0:
			NearestOnSegment(*x, *z, PX(771), PX(2050), PX(1600), PX(2622), &px, &pz);
			most = PX(116) - margin;
			break;
		case 1:
		{
			float dx = *x - COLOSSEUM_X, dz = *z - COLOSSEUM_Z, u = dx * cosf(TILT) + dz * sinf(TILT), v = -dx * sinf(TILT) + dz * cosf(TILT);
			float a = ARENA_A - margin, b = ARENA_B - margin, q = sqrtf(u * u / (a * a) + v * v / (b * b));
			if (q > 1.0f)
			{
				OGLPoint2D p = FromArena(u / q, v / q);
				*x = p.x;
				*z = p.y;
			}
			return;
		}
		case 2:
			RoadToPiazza(WhereOnRoad(*x, *z), &px, &pz);
			most = PX(75) - margin;
			break;
		default:
			px = PIAZZA_X;
			pz = PIAZZA_Z;
			most = PX(131) - margin;
			break;
	}
	float d = CalcDistance(*x, *z, px, pz);
	if (d > most)
	{
		*x = px + (*x - px) / d * most;
		*z = pz + (*z - pz) / d * most;
	}
}

Boolean IsInRome(int phase, float x, float z, float margin)
{
	float px = x, pz = z;
	KeepInRome(phase, &px, &pz, margin);
	return fabsf(px - x) + fabsf(pz - z) < 1.0f;
}


/******************* THE SMALL THINGS *********************/
//
// parm[0] = which, parm[1] = scale * 10, parm[2] = rotation
//

static void MoveTree(ObjNode* tree)							// the crown moves a little in the wind
{
	if (TrackTerrainItem(tree))
	{
		DeleteObject(tree);
		return;
	}
	if (tree->StatusBits & STATUS_BIT_ISCULLED)
		return;
	tree->SpecialF[0] += gFramesPerSecondFrac;
	tree->Rot.x = .012f * sinf(tree->SpecialF[0] * 1.1f);
	tree->Rot.z = .012f * cosf(tree->SpecialF[0] * .8f);
	UpdateObjectTransforms(tree);
}

Boolean AddRomeItem(TerrainItemEntryType* itemPtr, long x, long z)
{
	static const struct { Byte type; float radius, height; } kSmall[] =		// KINDS in tools/make_rome.py
	{
		{ROME_ObjType_Pine,		34, 900}, {ROME_ObjType_Cypress, 46, 800}, {ROME_ObjType_Lamp, 20, 480}, {ROME_ObjType_Stump, 46, 200},
		{ROME_ObjType_Capital,	56, 88}, {ROME_ObjType_Car, 90, 160}, {ROME_ObjType_Bench, 60, 60},
	};
	int kind = itemPtr->parm[0];
	float scale = itemPtr->parm[1] * .1f;

	GAME_ASSERT(kind < (int) SDL_arraysize(kSmall));
	ObjNode* obj = MakeLevelPiece(kSmall[kind].type, x, GetTerrainY(x, z) - 6.0f, z, itemPtr->parm[2] * (PI2 / 256.0f), scale, 66 + kind,
			gAutoFadeStatusBits, kind < 2 ? MoveTree : nil);
	obj->TerrainItemPtr = itemPtr;
	obj->SpecialF[0] = x * .01f;
	MakePieceSolid(obj, kSmall[kind].radius * scale, kSmall[kind].radius * scale, kSmall[kind].height * scale);
	return true;
}


/******************* NAMES OF THE PLACES *********************/

static void ShowNames(void)
{
	int place = -1;
	float best = 1.0f;

	for (int i = 0; i < (int) SDL_arraysize(kPlaces); i++)			// the nearest, in proportion to its size
	{
		float d = CalcDistance(gPlayerInfo.coord.x, gPlayerInfo.coord.z, PX(kPlaces[i].x), PX(kPlaces[i].z)) / PX(kPlaces[i].radius);
		if (d < best)
		{
			best = d;
			place = i;
		}
	}

	if (place >= 0 && place != gPlace)
	{
		gPlace = place;
		if (gName)
			DeleteObject(gName);
		NewObjectDefinitionType def = { .coord = {0, 140, 0}, .scale = .8f, .slot = SPRITE_SLOT + 11 };
		gName = TextMesh_New(Localize(kPlaces[place].name), kTextMeshAlignCenter, &def);
		gName->ColorFilter = (OGLColorRGBA) {1, .92f, .7f, 0};
		gNameClock = 0;
	}
	if (gName)
	{
		gNameClock += gFramesPerSecondFrac;
		gName->ColorFilter.a = ClampFloat(SDL_min(gNameClock * 2.0f, NAME_TIME - gNameClock), 0, 1);
		if (gNameClock >= NAME_TIME)
		{
			DeleteObject(gName);
			gName = nil;
		}
	}
}


/******************* WALLS OF PLASMA *********************/

static void GetGate(int i, OGLPoint3D* a, OGLPoint3D* b)
{
	if (kGates[i].where == 1)
	{
		int door = (int) kGates[i].x1;
		float side = door & 1 ? -1 : 1;
		OGLPoint2D p, q;
		if (door < 2)
		{
			p = FromArena(side * (ARENA_A + 60), -330);
			q = FromArena(side * (ARENA_A + 60), 330);
		}
		else
		{
			p = FromArena(-330, side * (ARENA_B + 60));
			q = FromArena(330, side * (ARENA_B + 60));
		}
		*a = (OGLPoint3D) {p.x, 0, p.y};
		*b = (OGLPoint3D) {q.x, 0, q.y};
	}
	else
	{
		*a = (OGLPoint3D) {PX(kGates[i].x1), 0, PX(kGates[i].z1)};
		*b = (OGLPoint3D) {PX(kGates[i].x2), 0, PX(kGates[i].z2)};
	}
	a->y = GetTerrainY(a->x, a->z);
	b->y = GetTerrainY(b->x, b->z);
}

static void UpdateGates(ObjNode* otto)
{
	for (int i = 0; i < (int) SDL_arraysize(kGates); i++)
	{
		if (kGates[i].where != gWhere)
			continue;
		OGLPoint3D a, b;
		GetGate(i, &a, &b);
		for (int j = 0; j < 4; j++)
		{
			OGLPoint3D p = a, q = b;
			p.y += 50.0f + j * 85.0f;
			q.y += 50.0f + j * 85.0f;
			AddBolt(&p, &q, 44, &kPlasmaGreen);
		}

		float dx = b.x - a.x, dz = b.z - a.z, l = sqrtf(dx * dx + dz * dz), nx = -dz / l, nz = dx / l;
		float now = (otto->Coord.x - a.x) * nx + (otto->Coord.z - a.z) * nz, was = (gOttoWas.x - a.x) * nx + (gOttoWas.y - a.z) * nz;
		float t = ((otto->Coord.x - a.x) * dx + (otto->Coord.z - a.z) * dz) / (l * l), side = was < 0.0f ? -1 : 1;
		if (t < -.1f || t > 1.1f || now * side > 70.0f || fabsf(was) > 700.0f)
			continue;
		ZapOtto(otto->Coord.x - nx * side * 100.0f, otto->Coord.z - nz * side * 100.0f, .03f, 500);
		float push = 75.0f - now * side;
		otto->Coord.x = gPlayerInfo.coord.x = otto->Coord.x + nx * side * push;
		otto->Coord.z = gPlayerInfo.coord.z = otto->Coord.z + nz * side * push;
		otto->Delta.x = nx * side * 350.0f;
		otto->Delta.z = nz * side * 350.0f;
		UpdateObjectTransforms(otto);
	}
}


/******************* CAMERA IN THE FIGHTS *********************/

Boolean IsFightInRome(void)
{
	return gLevelNum == LEVEL_NUM_ROME && gStep == STEP_FIGHT && GetGorgoplasm() && !IsGorgoplasmGone();
}

void AimCameraInRome(OGLVector2D* toCamera, float x, float z)	// it turns until the monster is behind Otto's shoulders
{
	if (!IsFightInRome())
		return;
	const OGLPoint3D* m = &GetGorgoplasm()->Coord;
	OGLVector2D away = {x - m->x, z - m->z};
	float d = sqrtf(away.x * away.x + away.y * away.y), k = SDL_min(gFramesPerSecondFrac * 7.0f, 1.0f) * ClampFloat((d - 150.0f) / 400.0f, 0, 1);
	if (d < 1.0f)
		return;
	away.x /= d;
	away.y /= d;
	if (away.x * toCamera->x + away.y * toCamera->y < -.95f)	// exactly on the wrong side: it chooses one way
	{
		toCamera->x += away.y * .3f;
		toCamera->y -= away.x * .3f;
	}
	toCamera->x += (away.x - toCamera->x) * k;
	toCamera->y += (away.y - toCamera->y) * k;
	OGLVector2D_Normalize(toCamera, toCamera);
}

void KeepCameraInRome(OGLPoint3D* from)							// never beyond the walls nor inside the monster: it goes up instead
{
	const OGLPoint3D *o = &gPlayerInfo.coord, *m = &GetGorgoplasm()->Coord;
	KeepInRome(gWhere, &from->x, &from->z, 45);
	float d = CalcDistance(from->x, from->z, o->x, o->z), r = 235.0f * GetGorgoplasmScale();
	from->y = SDL_max(from->y, GetTerrainY(from->x, from->z) + 170.0f + SDL_max(560.0f - d, 0) * .75f);
	d = CalcDistance(from->x, from->z, m->x, m->z);
	if (d < r)
		from->y = SDL_max(from->y, m->y + sqrtf(r * r - d * d));
}


/******************* THE TRAIL OF THE MONSTER *********************/

static void ShowTrail(const ObjNode* otto)
{
	const int n = kTrails[gWhere].n;
	const float (*p)[2] = kTrails[gWhere].p;
	float best = 1e9f, start = 0, before = 0;

	gTrailClock += gFramesPerSecondFrac;
	for (int i = 0; i + 1 < n; i++)								// where Otto is, along the trail
	{
		float px, pz, l = CalcDistance(PX(p[i][0]), PX(p[i][1]), PX(p[i + 1][0]), PX(p[i + 1][1]));
		float t = NearestOnSegment(otto->Coord.x, otto->Coord.z, PX(p[i][0]), PX(p[i][1]), PX(p[i + 1][0]), PX(p[i + 1][1]), &px, &pz), d = CalcDistance(otto->Coord.x, otto->Coord.z, px, pz);
		if (d < best)
		{
			best = d;
			start = before + l * t;
		}
		before += l;
	}
	for (int j = 0; j < 16; j++)								// puddles that light up one after the other, towards the monster
	{
		float s = (floorf(start / 330.0f) + 1 + j) * 330.0f;
		for (int i = 0; i + 1 < n; i++)
		{
			float dx = PX(p[i + 1][0] - p[i][0]), dz = PX(p[i + 1][1] - p[i][1]), l = sqrtf(dx * dx + dz * dz);
			if (s < l)
			{
				float x = PX(p[i][0]) + dx * s / l, z = PX(p[i][1]) + dz * s / l;
				float w = .5f + .5f * sinf(gTrailClock * 7.0f - j * .8f);
				OGLColorRGBA c = kPlasmaGreen;
				c.a = (.25f + .7f * w * w) * (1.0f - j / 17.0f);
				AddGlowRing(x, z, 26.0f + 22.0f * w, 46, &c);
				break;
			}
			s -= l;
		}
	}
}


/******************* HOW IT IS *********************/

static void DrawStatusBar(ObjNode* theNode)
{
	(void) theNode;
	if (gBarShown < .02f || gHideInfobar)
		return;
	const float left = -46, top = -200, w = 240;
	float a = gBarShown, h = GetGorgoplasmHealth();

	OGL_PushState();
	SetInfobarSpriteState(true);
	glDisable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	glBegin(GL_QUADS);
	#define QUAD(x0, y0, x1, y1) glVertex3f(x0, y0, 0); glVertex3f(x1, y0, 0); glVertex3f(x1, y1, 0); glVertex3f(x0, y1, 0)
	glColor4f(0, 0, 0, .6f * a);
	QUAD(left - 2, top - 2, left + w + 2, top + 9);
	if (IsGorgoplasmShielded())
		glColor4f(.45f, .9f, .5f, a);
	else
		glColor4f(.95f, .25f + .3f * h, .55f, a);
	QUAD(left, top, left + w * h, top + 7);
	for (int i = 0; i < NUM_FINAL_PHASES; i++)					// the fights still to come
	{
		float x = left + w - 11.0f * (NUM_FINAL_PHASES - i);
		if (i > gWhere)
			glColor4f(.95f, .4f, .55f, a);
		else
			glColor4f(.2f, .2f, .22f, .8f * a);
		QUAD(x, top + 12, x + 8, top + 17);
	}
	glEnd();
	SetColor4f(1, 1, 1, 1);
	OGL_PopState();
}

static void UpdateStatus(void)
{
	float goal = gStep == STEP_FIGHT ? 1 : 0;
	gBarShown += (goal - gBarShown) * SDL_min(gFramesPerSecondFrac * 5.0f, 1.0f);
	if (!gStatus)
	{
		NewObjectDefinitionType bar = { .genre = CUSTOM_GENRE, .slot = SPRITE_SLOT + 11, .scale = 1 };
		MakeNewObject(&bar)->CustomDrawFunction = DrawStatusBar;
		NewObjectDefinitionType def = { .coord = {74, -219, 0}, .scale = .6f, .slot = SPRITE_SLOT + 11 };
		gStatus = TextMesh_New(Localize(STR_GORGOPLASM), kTextMeshAlignCenter, &def);
	}
	gStatus->ColorFilter = (OGLColorRGBA) {.75f, 1, .7f, gHideInfobar ? 0 : gBarShown};
}


/******************* SCENES *********************/

static void GoTo(int step)
{
	gStep = step;
	gClock = 0;
	gPage = -1;
}

static void LookAtOtto(const ObjNode* otto)						// from the front
{
	float s = sinf(otto->Rot.y), c = cosf(otto->Rot.y), y = GetTerrainY(otto->Coord.x, otto->Coord.z);		// (he may still be in the air)
	SceneCamera((OGLPoint3D) {otto->Coord.x - s * 460.0f - c * 190.0f, y + 190, otto->Coord.z - c * 460.0f + s * 190.0f}, (OGLPoint3D) {otto->Coord.x, y + 50, otto->Coord.z});
}

static void LookAtMonster(const ObjNode* otto, float distance, float up)			// from Otto's side
{
	const OGLPoint3D* m = &GetGorgoplasm()->Coord;
	float r = CalcYAngleFromPointToPoint(0, m->x, m->z, otto->Coord.x, otto->Coord.z) + .35f, y = GetTerrainY(m->x, m->z), x, z;
	x = m->x - sinf(r) * distance;
	z = m->z - cosf(r) * distance;
	KeepInRome(gWhere, &x, &z, 60);
	SceneCamera((OGLPoint3D) {x, GetTerrainY(x, z) + up, z}, (OGLPoint3D) {m->x, y + 170, m->z});
}

static void HoldLooking(ObjNode* otto, const OGLPoint3D* at)
{
	HoldOttoInScene(otto, at->x, at->z);
}

static OGLPoint3D PlaceOfMonster(void)
{
	OGLPoint3D p = {0, 0, 0};
	switch (gWhere)
	{
		case 0:		p = gImpact;												break;
		case 1:		p.x = COLOSSEUM_X;	p.z = COLOSSEUM_Z;						break;
		case 2:		RoadToPiazza(4600, &p.x, &p.z);								break;
		case 3:		p.x = PIAZZA_X;		p.z = PIAZZA_Z;							break;
	}
	p.y = GetTerrainY(p.x, p.z);
	return p;
}

static void StartFight(ObjNode* otto)
{
	static const Byte kSongs[NUM_FINAL_PHASES] = {SONG_SLIMEBOSS, SONG_JUNGLEBOSS, SONG_APOCALYPSE, SONG_BRAINBOSS};
	OGLPoint3D m = PlaceOfMonster();

	HideSceneText();
	FinishScene(otto);
	GoTo(STEP_FIGHT);
	StartGorgoplasmPhase(gWhere);
	PlaySong(kSongs[gWhere], 0);
	DisplayHelpMessage(HELP_MESSAGE_GORGO1 + gWhere, 9.0f, true);

	gBestCheckpointNum = 99;									// from now on he starts again from here
	gBestCheckpointCoord = (OGLPoint2D) {otto->Coord.x, otto->Coord.z};
	if (gWhere == 1)
		gBestCheckpointCoord = FromArena(-1350, 0);
	else if (gWhere == 2)
		RoadToPiazza(2100, &gBestCheckpointCoord.x, &gBestCheckpointCoord.y);
	else if (gWhere == 3)
		gBestCheckpointCoord = (OGLPoint2D) {PX(826), PX(292)};
	gBestCheckpointAim = CalcYAngleFromPointToPoint(0, gBestCheckpointCoord.x, gBestCheckpointCoord.y, m.x, m.z);
}

static void MoveMeteor(ObjNode* otto)
{
	const float fall = 2.0f;
	float fps = gFramesPerSecondFrac;

	if (gPage < 0)
	{
		gPage = 0;
		BeginScene(otto);
		float r = otto->Rot.y, x = otto->Coord.x - sinf(r) * 1900.0f, z = otto->Coord.z - cosf(r) * 1900.0f;
		if (!IsInRome(0, x, z, 700))							// if he looks at the hedge: along the circus
		{
			float s = CalcDistance(otto->Coord.x, otto->Coord.z, PX(1600), PX(2622)) > 3500.0f ? 1 : -1;
			x = otto->Coord.x + s * .823f * 1900.0f;
			z = otto->Coord.z + s * .568f * 1900.0f;
			KeepInRome(0, &x, &z, 700);
		}
		gImpact = (OGLPoint3D) {x, GetTerrainY(x, z), z};
		NewObjectDefinitionType def = { .group = MODEL_GROUP_CLASSICS, .type = MONSTER_ObjType_Meteor, .coord = gImpact, .slot = 90, .flags = STATUS_BIT_DONTCULL | STATUS_BIT_NOFOG, .scale = 2.3f };
		gMeteor = MakeNewDisplayGroupObject(&def);
		PlayEffect_Parms(EFFECT_ROCKET, FULL_CHANNEL_VOLUME, FULL_CHANNEL_VOLUME, NORMAL_CHANNEL_RATE / 2);
		KillSong();
	}
	HoldLooking(otto, &gImpact);

	if (gMeteor)
	{
		float t = ClampFloat(gClock / fall, 0, 1), up = 1.0f - t * t * .6f - t * .4f;
		gMeteor->Coord = (OGLPoint3D) {gImpact.x + 2600.0f * up, gImpact.y + 7200.0f * up, gImpact.z - 3600.0f * up};
		gMeteor->Rot.x += fps * 5.0f;
		gMeteor->Rot.y += fps * 3.0f;
		UpdateObjectTransforms(gMeteor);
		for (int i = 0; i < 3; i++)
		{
			OGLPoint3D p = {gMeteor->Coord.x + RandomFloat2() * 130.0f, gMeteor->Coord.y + RandomFloat2() * 130.0f, gMeteor->Coord.z + RandomFloat2() * 130.0f};
			MakePuff(&p, 110, i ? PARTICLE_SObjType_GreenFumes : PARTICLE_SObjType_Fire, GL_SRC_ALPHA, GL_ONE, 1.3f);
		}
		float r = otto->Rot.y, y = otto->Coord.y;
		SceneCamera((OGLPoint3D) {otto->Coord.x + sinf(r) * 420.0f + cosf(r) * 150.0f, y + 60, otto->Coord.z + cosf(r) * 420.0f - sinf(r) * 150.0f},
			(OGLPoint3D) {(gMeteor->Coord.x + otto->Coord.x) * .5f, SDL_max(gMeteor->Coord.y * .5f, y + 150.0f), (gMeteor->Coord.z + otto->Coord.z) * .5f});
		if (t < 1.0f)
			return;

		OGLPoint3D p = {gImpact.x, gImpact.y + 90.0f, gImpact.z};
		Rumble(1, 1500);
		PlayEffect_Parms(EFFECT_FLAREEXPLODE, FULL_CHANNEL_VOLUME * 2, FULL_CHANNEL_VOLUME * 2, NORMAL_CHANNEL_RATE / 3);
		PlayEffect_Parms(EFFECT_GIANTFOOTSTEP, FULL_CHANNEL_VOLUME * 2, FULL_CHANNEL_VOLUME * 2, NORMAL_CHANNEL_RATE / 2);
		MakeSparkExplosion(p.x, p.y, p.z, 1100, 1.8f, PARTICLE_SObjType_GreenSpark, 0);
		MakeSparkExplosion(p.x, p.y, p.z, 800, 1.6f, PARTICLE_SObjType_Fire, 0);
		for (int i = 0; i < 9; i++)
		{
			OGLPoint3D q = {p.x + sinf(i * .7f) * 260.0f, p.y, p.z + cosf(i * .7f) * 260.0f};
			MakePuff(&q, 140, PARTICLE_SObjType_GreySmoke, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, .45f);
		}
		ExplodeGeometry(gMeteor, 900, SHARD_MODE_BOUNCE | SHARD_MODE_FROMORIGIN, 1, .5f);
		DeleteObject(gMeteor);
		gMeteor = nil;
		MakeGorgoplasm(gImpact.x, gImpact.z);
		MakeShockRing(gImpact.x, gImpact.z, 1700, 900, 0, &kPlasmaGreen);
		gClock = fall;
	}
	LookAtMonster(otto, 1080, 230);
	if (gPage == 0 && gClock > fall + 1.6f)
	{
		gPage = 1;
		WakeGorgoplasm();
	}
	if (gPage == 1 && HasGorgoplasmLanded())
		GoTo(STEP_FACE);
}

static void BlowParkedCars(void)
{
	for (ObjNode *o = gFirstNodePtr, *next; o; o = next)
	{
		next = o->NextNode;
		if (o->CType == INVALID_NODE_FLAG || o->Genre != DISPLAY_GROUP_GENRE || o->Group != MODEL_GROUP_LEVELSPECIFIC || o->Type != ROME_ObjType_Car
			|| CalcDistance(o->Coord.x, o->Coord.z, PIAZZA_X, PIAZZA_Z) > PX(150))
			continue;
		OGLPoint3D p = {o->Coord.x, o->Coord.y + 60.0f, o->Coord.z};
		MakePuff(&p, 70, PARTICLE_SObjType_Fire, GL_SRC_ALPHA, GL_ONE, 1.2f);
		MakeSparkExplosion(p.x, p.y, p.z, 500, 1.2f, PARTICLE_SObjType_WhiteSpark2, 0);
		PlayEffect_Parms3D(EFFECT_FLAREEXPLODE, &p, NORMAL_CHANNEL_RATE / 2, 1.2f);
		ExplodeGeometry(o, 500, SHARD_MODE_BOUNCE | SHARD_MODE_FROMORIGIN, 1, .7f);
		DeleteObject(o);
	}
}

static void UpdateScenes(ObjNode* otto)
{
	static const LocStrID kTalk[] = {STR_ROME_START_1, STR_ROME_START_2};
	static const LocStrID kFace[NUM_FINAL_PHASES] = {STR_ROME_FACE_1, STR_ROME_FACE_2, STR_ROME_FACE_3, STR_ROME_FACE_4};
	float d;

	gClock += gFramesPerSecondFrac;
	switch (gStep)
	{
		case STEP_LANDING:											// he is out of the rocket
			if (OttoIsPlaying())
			{
				GoTo(STEP_TALK);
				gClock = 100;
				BeginScene(otto);
				LookAtOtto(otto);
			}
			break;

		case STEP_TALK:
			HoldOttoInScene(otto, otto->Coord.x - sinf(otto->Rot.y) * 500.0f, otto->Coord.z - cosf(otto->Rot.y) * 500.0f);
			if (gPage >= 0 && !IsScenePageOver(gClock, 12))
				break;
			gClock = 0;
			if (++gPage < (int) SDL_arraysize(kTalk))
			{
				ShowSceneText(kTalk[gPage]);
				break;
			}
			HideSceneText();
			FinishScene(otto);
			GoTo(STEP_STROLL);
			gStrollFrom = otto->Coord;
			break;

		case STEP_STROLL:											// a few steps in peace
			if (OttoIsPlaying() && (otto->StatusBits & STATUS_BIT_ONGROUND) && IsInRome(0, otto->Coord.x, otto->Coord.z, 60)
				&& CalcDistance(otto->Coord.x, otto->Coord.z, gStrollFrom.x, gStrollFrom.z) > 900.0f)
				GoTo(STEP_METEOR);
			break;

		case STEP_METEOR:
			MoveMeteor(otto);
			break;

		case STEP_FACE:												// face to face, before each fight
			HoldLooking(otto, &GetGorgoplasm()->Coord);
			if (gPage < 0)
			{
				gPage = 0;
				gClock = 0;
				LookAtMonster(otto, gWhere == 0 ? 860.0f : 1150.0f, 210);
				ShowSceneText(kFace[gWhere]);
			}
			if (IsScenePageOver(gClock, 12))
				StartFight(otto);
			break;

		case STEP_FIGHT:
			if (gWhere == NUM_FINAL_PHASES - 1 && IsGorgoplasmBeaten() && !gPlayerIsDead)		// its end is worth watching
			{
				if (gPage < 0 && OttoIsPlaying())
				{
					gPage = 0;
					BeginScene(otto);
					KillSong();
				}
				if (gPage == 0)
				{
					HoldLooking(otto, &GetGorgoplasm()->Coord);
					LookAtMonster(otto, 1700, 420);
				}
			}
			if (!IsGorgoplasmGone())
				break;
			if (gWhere == NUM_FINAL_PHASES - 1)
			{
				Boolean watching = gPage == 0;
				GoTo(STEP_WON);
				if (watching)
					gPage = 0;
				PlaySong(SONG_WIN, 0);
				break;
			}
			GoTo(STEP_GO);
			PlaySong(SONG_FARM, 0);
			DisplayHelpMessage(HELP_MESSAGE_GORGOFLEES1 + gWhere, 8.0f, true);
			break;

		case STEP_GO:												// after it, to the next place
			ShowTrail(otto);
			if (!OttoIsPlaying() || !(otto->StatusBits & STATUS_BIT_ONGROUND))
				break;
			switch (gWhere)
			{
				case 0:		if (!IsInRome(1, otto->Coord.x, otto->Coord.z, 230))	return;		break;
				case 1:		d = WhereOnRoad(otto->Coord.x, otto->Coord.z);	if (d < 1900.0f || !IsInRome(2, otto->Coord.x, otto->Coord.z, 20))	return;		break;
				case 2:		if (!IsInRome(3, otto->Coord.x, otto->Coord.z, 330))	return;		break;
			}
			gWhere++;
			GoTo(STEP_DROP);
			break;

		case STEP_DROP:
		{
			OGLPoint3D p = PlaceOfMonster();
			if (gPage < 0)
			{
				gPage = 0;
				BeginScene(otto);
				if (CalcDistance(p.x, p.z, otto->Coord.x, otto->Coord.z) < 800.0f)	// not on his head
					PlaceOttoInScene(otto, gWhere == 1 ? FromArena(-1300, 0).x : PX(826), gWhere == 1 ? FromArena(-1300, 0).y : PX(292), 0);
				float r = CalcYAngleFromPointToPoint(0, otto->Coord.x, otto->Coord.z, p.x, p.z), y = otto->Coord.y;
				SceneCamera((OGLPoint3D) {otto->Coord.x + sinf(r) * 420.0f + cosf(r) * 170.0f, y + (gWhere == 3 ? 340 : 190), otto->Coord.z + cosf(r) * 420.0f - sinf(r) * 170.0f}, (OGLPoint3D) {p.x, p.y + 420, p.z});
				DropGorgoplasm(p.x, p.z);
				PlayEffect_Parms(EFFECT_ROCKET, FULL_CHANNEL_VOLUME, FULL_CHANNEL_VOLUME, NORMAL_CHANNEL_RATE / 2);
			}
			HoldLooking(otto, &p);
			if (gPage == 0 && gWhere == 3 && HasGorgoplasmLanded())	// the parked cars fly away: more room to fight
			{
				gPage = 1;
				BlowParkedCars();
			}
			if (HasGorgoplasmLanded() && gClock > 2.3f)
				GoTo(STEP_FACE);
			break;
		}

		case STEP_WON:
			if (gPage == 0)											// still looking at the smoke
			{
				HoldLooking(otto, &GetGorgoplasm()->Coord);
				if (gClock > 3.2f)
				{
					gPage = 1;
					FinishScene(otto);
				}
			}
			if (gClock < 3.5f || !OttoIsPlaying() || !(otto->StatusBits & STATUS_BIT_ONGROUND))
				break;
			GoTo(STEP_THANKS);
			BeginScene(otto);
			otto->Rot.y = CalcYAngleFromPointToPoint(0, otto->Coord.x, otto->Coord.z, PX(742), PX(100)) ;
			LookAtOtto(otto);
			gPage = 0;
			ShowSceneText(STR_ROME_WON);
			break;

		case STEP_THANKS:
			HoldOttoInScene(otto, otto->Coord.x - sinf(otto->Rot.y) * 500.0f, otto->Coord.z - cosf(otto->Rot.y) * 500.0f);
			if (gPage == 0 && IsScenePageOver(gClock, 12))
			{
				gPage = 1;
				HideSceneText();
				gLevelCompleted = true;								// then the newspapers: DoNewsScreen
				gLevelCompletedCoolDownTimer = 0;
			}
			break;
	}
}


#pragma mark -

/******************* INIT & UPDATE *********************/

void InitRome(void)
{
	InitElectricity();
	InitShipScenes();
	InitGorgoplasm();
	GoTo(STEP_LANDING);
	gPlace = -1;
	gWhere = 0;
	gName = gMeteor = gStatus = nil;
	gWasDead = false;
	gTrailClock = gBarShown = 0;
	gOttoWas = (OGLPoint2D) {0, 0};

	for (int i = 0; i < (int) SDL_arraysize(kLandmarks); i++)
	{
		float x = PX(kLandmarks[i].x), z = PX(kLandmarks[i].z);
		MakeLevelPiece(kLandmarks[i].type, x, GetTerrainY(x, z) - 4.0f, z, kLandmarks[i].degrees * (PI / 180.0f), kLandmarks[i].scale, 60, 0, nil);
	}
}

void UpdateRome(void)
{
	ObjNode* otto = gPlayerInfo.objNode;

	if (!otto || !otto->Skeleton)
		return;

	if (gPlayerIsDead)
		gWasDead = true;
	else if (gWasDead)												// he died, he comes back: that fight begins again
	{
		gWasDead = false;
		if (gStep == STEP_FIGHT && !IsGorgoplasmGone())
		{
			OGLPoint3D m = PlaceOfMonster();
			if (CalcDistance(m.x, m.z, gBestCheckpointCoord.x, gBestCheckpointCoord.y) < 900.0f)
				m = (OGLPoint3D) {PX(1185), 0, PX(2336)};
			ResetGorgoplasm(m.x, m.z);
		}
	}

	UpdateGorgoplasmThings();
	if (gStep == STEP_FIGHT && !IsGorgoplasmBeaten() && !gPlayerIsDead)
		UpdateGates(otto);
	UpdateScenes(otto);
	gOttoWas = (OGLPoint2D) {otto->Coord.x, otto->Coord.z};
	if (!gSceneCamera && !gPlayerIsDead && gStep != STEP_FIGHT && gStep != STEP_WON)
		ShowNames();
	else if (gName)													// no names over the scenes and the fights
	{
		if (gStep >= STEP_FIGHT)
		{
			DeleteObject(gName);
			gName = nil;
		}
		else
			gName->ColorFilter.a = 0;
	}
	UpdateStatus();
}
