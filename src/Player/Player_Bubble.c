// PLAYER_BUBBLE.C
// The bubble of invincibility, found at the end of level 7. A tap on the jump key jumps, holding it makes the bubble.
// It lasts three seconds and fills up again, one second for each second it isn't used. Otto can't attack inside it.
// This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"

#define	BUBBLE_SECONDS		3.0f
#define	HOLD_TIME			.18f							// a press shorter than this is a jump
#define	TAP_MEMORY			.12f
#define	BUBBLE_RADIUS		128.0f
#define	WARNING_SECONDS		.8f								// it trembles before it goes

static Boolean	gHasBubble;
static float	gCharge;									// seconds
static Boolean	gKeyHeld;									// a press that may become a bubble
static float	gHoldTimer;
static float	gTapTimer;
static float	gBubbleClock;
static ObjNode*	gBubble;


void InitBubble(void)
{
	gHasBubble = gLevelNum > LEVEL_NUM_STORM;
	gCharge = BUBBLE_SECONDS;
	gKeyHeld = false;
	gHoldTimer = gTapTimer = 0;
	gBubble = nil;
}

void GiveBubble(void)					{ gHasBubble = true; gCharge = BUBBLE_SECONDS; }
Boolean OwnsBubble(void)				{ return gHasBubble; }
Boolean IsBubbleOn(void)				{ return gBubble != nil; }
float GetBubbleCharge(void)				{ return gCharge / BUBBLE_SECONDS; }


/******************* JUMP KEY *********************/

Boolean OttoWantsToJump(void)
{
	if (!gHasBubble)
		return GetNewNeedState(kNeed_Jump);

	if (gTapTimer <= 0.0f)
		return false;
	gTapTimer = 0;
	return true;
}


/******************* DRAW *********************/

void DrawSoapBubble(const OGLPoint3D* c, float r, float clock, float alpha)
{
	enum { ROWS = 14, COLUMNS = 22 };
	const OGLPoint3D* camera = &gGameViewInfoPtr->cameraPlacement.cameraLocation;
	OGLVector3D look = {camera->x - c->x, camera->y - c->y, camera->z - c->z};
	OGLVector3D_Normalize(&look, &look);

	OGL_PushState();
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_CULL_FACE);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	glDepthMask(GL_FALSE);

	for (int i = 0; i < ROWS; i++)
	{
		glBegin(GL_TRIANGLE_STRIP);
		for (int j = 0; j <= COLUMNS; j++)
			for (int k = 0; k < 2; k++)
			{
				float a = PI * (i + k) / ROWS, b = PI2 * j / COLUMNS;
				float x = sinf(a) * cosf(b), y = cosf(a), z = sinf(a) * sinf(b);
				float facing = x * look.x + y * look.y + z * look.z;
				float rim = 1.0f - fabsf(facing);
				float hue = y * 2.4f + b * 1.0f + clock * 1.7f;				// the colours of soap run along it
				float wave = 1.0f + .025f * sinf(hue * 2.0f + clock * 6.0f);
				float opaque = facing < -.05f ? .05f : .08f + .8f * rim * rim * rim;
				glColor4f(.55f + .45f * sinf(hue), .72f + .28f * sinf(hue + 2.1f), .85f + .15f * sinf(hue + 4.2f), opaque * alpha);
				glVertex3f(c->x + x * r * wave, c->y + y * r * wave, c->z + z * r * wave);
			}
		glEnd();
	}

	SetColor4f(1, 1, 1, 1);
	OGL_PopState();
}

static void DrawBubble(ObjNode* bubble)
{
	DrawSoapBubble(&bubble->Coord, bubble->Scale.x, gBubbleClock, bubble->ColorFilter.a);
}


/******************* ON AND OFF *********************/

static Boolean CanMakeBubble(const ObjNode* otto)
{
	switch (otto->Skeleton->AnimNum)
	{
		case PLAYER_ANIM_PUNCH:
		case PLAYER_ANIM_THROW:
		case PLAYER_ANIM_CHARGING:
		case PLAYER_ANIM_DROWNED:
		case PLAYER_ANIM_ZAPPED:
		case PLAYER_ANIM_GRABBED:
		case PLAYER_ANIM_GRABBED2:
		case PLAYER_ANIM_GRABBEDBYSTRONGMAN:
		case PLAYER_ANIM_ACCORDIAN:
		case PLAYER_ANIM_FLATTENED:
			return false;
	}
	return gCharge > .25f;
}

static void StartBubble(ObjNode* otto)
{
	NewObjectDefinitionType def =
	{
		.genre	= CUSTOM_GENRE,
		.coord	= otto->Coord,
		.slot	= WATER_SLOT - 2,
		.flags	= STATUS_BIT_DONTCULL | STATUS_BIT_NOLIGHTING | STATUS_BIT_NOFOG,
		.scale	= 1,
	};
	gBubble = MakeNewObject(&def);
	gBubble->CustomDrawFunction = DrawBubble;
	gBubbleClock = 0;
	gKeyHeld = false;
	PlayEffect_Parms(EFFECT_WEAPONWHIR, FULL_CHANNEL_VOLUME, FULL_CHANNEL_VOLUME, NORMAL_CHANNEL_RATE * 7 / 4);
}

static void EndBubble(void)
{
	OGLPoint3D p = gBubble->Coord;
	MakeSparkExplosion(p.x, p.y, p.z, 260, .6f, PARTICLE_SObjType_BlueSpark, 40);
	PlayEffect_Parms(EFFECT_FREEZEPOOF, FULL_CHANNEL_VOLUME / 2, FULL_CHANNEL_VOLUME / 2, NORMAL_CHANNEL_RATE * 3 / 2);
	DeleteObject(gBubble);
	gBubble = nil;
}


/******************* UPDATE *********************/
//
// From UpdatePlayer_Robot, in every frame.
//

void UpdateBubble(ObjNode* otto)
{
	float fps = gFramesPerSecondFrac;

	if (!gHasBubble)
		return;

	gTapTimer -= fps;

	if (!OttoIsPlaying() || (otto->StatusBits & STATUS_BIT_NOMOVE))
	{
		if (gBubble)
			EndBubble();
		gKeyHeld = false;
		gTapTimer = 0;
		return;
	}

	Boolean down = GetNeedState(kNeed_Jump);

	if (!gBubble)
	{
		gCharge = SDL_min(gCharge + fps, BUBBLE_SECONDS);

		if (GetNewNeedState(kNeed_Jump))
		{
			if (CanMakeBubble(otto))
			{
				gKeyHeld = true;
				gHoldTimer = 0;
			}
			else
				gTapTimer = TAP_MEMORY;							// empty: it can only be a jump
		}
		else if (gKeyHeld)
		{
			gHoldTimer += fps;
			if (!down)
			{
				gKeyHeld = false;
				gTapTimer = TAP_MEMORY;
			}
			else if (gHoldTimer > HOLD_TIME && CanMakeBubble(otto))
				StartBubble(otto);
		}
	}
	else
	{
		gCharge -= fps;
		if (!down || gCharge <= 0.0f)
		{
			gCharge = SDL_max(gCharge, 0);
			EndBubble();
			return;
		}
	}

	if (!gBubble)
		return;

	gBubbleClock += fps;
	gPlayerInfo.invincibilityTimer = SDL_max(gPlayerInfo.invincibilityTimer, .1f);

	float grow = SDL_min(gBubbleClock * 6.0f, 1.0f);
	gBubble->Coord = (OGLPoint3D) {otto->Coord.x, otto->Coord.y - 8.0f, otto->Coord.z};
	gBubble->Scale.x = BUBBLE_RADIUS * gPlayerInfo.scaleRatio * grow * (1.0f + .02f * sinf(gBubbleClock * 9.0f));
	gBubble->ColorFilter.a = gCharge < WARNING_SECONDS ? .55f + .45f * sinf(gCharge * 40.0f) : 1.0f;
}
