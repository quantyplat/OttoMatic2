// RUBINA: THE ABANDONED LABORATORY
// Red fog, a door to break, people who talk, and the four traps of the tunnel.
// The level is laid out by tools/make_rubina.py. Rooms never leave the memory: nothing here is streamed.
// This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"

#define	PX(p)				((p) * MAP2UNIT_VALUE)			// map pixels to world units

		/* THE PLAN: same numbers as in tools/rubina_plan.py */

#define	DOOR_Z				PX(1203)
#define	DOOR_HALF_WIDTH		337.0f
#define	DOOR_HEIGHT			540.0f
#define	FLOOR_UNIT			22.5f
#define	CEILING_HEIGHT		815.0f
#define	CAVE_X				PX(1328)
#define	CAVE_Z				PX(480)
#define	CAVE_RADIUS			PX(170)
#define	PIT_LEFT			PX(176)
#define	PIT_RIGHT			PX(336)
#define	PIT_NORTH			PX(240)
#define	PIT_SOUTH			PX(656)
#define	ISLAND_Z			PX(448)
#define	ACID_Y				(-620.0f)
#define	EYES_DRAIN_X		PX(364)

enum	// parm[0] of map item 113
{
	KIND_FACADE, KIND_TOWER, KIND_DOOR, KIND_SHELL, KIND_CAVEROOF, KIND_TALKER, KIND_PROP,
	KIND_LAMP, KIND_LASER, KIND_SLAB, KIND_EYES, KIND_DANCE, KIND_ACID, KIND_RUBBLE,
};

#define	Phase				SpecialF[0]
#define	Period				SpecialF[1]
#define	Shimmy				SpecialF[2]
#define	Along				SpecialF[3]						// where the laser is now, along the tunnel...
#define	Across				SpecialF[4]						// ...and across it (or its height)
#define	Which				Special[0]
#define	AcrossPit			Special[1]						// the tunnel runs north-south, over the pit
#define	Lane				Special[2]

static float		gLabTime;
static Boolean		gIslandReached;


/******************* HELPERS *********************/

static float LabFloorY(float x, float z)						// floor_height() of the plan, before the pit is dug
{
	if (z > PX(665))
		return x > PX(500) ? ClampFloat((z - PX(790)) / PX(210), 0, 1) * 40.0f * FLOOR_UNIT : 0.0f;
	return ClampFloat((x - PX(352)) / PX(440), 0, 1) * 24.0f * FLOOR_UNIT;
}

static ObjNode* MakeLabObject(int type, float x, float y, float z, float scale, int slot, uint32_t flags, void (*moveCall)(ObjNode*))
{
	NewObjectDefinitionType def =
	{
		.group		= MODEL_GROUP_LEVELSPECIFIC,
		.type		= type,
		.coord		= {x, y, z},
		.flags		= flags,
		.slot		= slot,
		.moveCall	= moveCall,
		.scale		= scale,
	};
	return MakeNewDisplayGroupObject(&def);
}

static float OttoFeetY(void)
{
	ObjNode* otto = gPlayerInfo.objNode;
	return otto->Coord.y + otto->BottomOff;
}

static Boolean CanHurtOtto(void)
{
	return gPlayerInfo.objNode && gPlayerHasLanded && !gPlayerIsDead && !gSceneCamera
			&& gPlayerInfo.invincibilityTimer <= 0.0f && gPlayerInfo.objNode->Skeleton->AnimNum != PLAYER_ANIM_ACCORDIAN;
}

static void HurtOtto(ObjNode* byWhat, float damage, float pushX, float pushZ)
{
	byWhat->Damage = damage;
	if (PlayerGotHit(byWhat, 0))
	{
		ObjNode* otto = gPlayerInfo.objNode;
		MakeSparkExplosion(otto->Coord.x, otto->Coord.y, otto->Coord.z, 260.0f, 1.0f, PARTICLE_SObjType_RedSpark, 0);
		otto->Delta.x = pushX;
		otto->Delta.z = pushZ;
	}
}


#pragma mark - Door

/******************* DOOR *********************/
//
// Three blows of any kind break it; a jump-jet smashes it at once.
//

static void SmashLabDoor(ObjNode* door)
{
	OGLPoint3D c = door->InitCoord;

	door->Coord = c;
	PlayEffect_Parms3D(EFFECT_DEBRISSMASH, &c, NORMAL_CHANNEL_RATE, 1.5f);
	PlayEffect_Parms3D(EFFECT_METALLAND, &c, NORMAL_CHANNEL_RATE * 2 / 3, 1.5f);
	for (int i = -1; i <= 1; i++)
	{
		OGLPoint3D p = {c.x + i * 200.0f, c.y + 180.0f, c.z};
		MakePuff(&p, 70.0f, PARTICLE_SObjType_GreySmoke, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, 1.1f);
		MakeSparkExplosion(p.x, p.y, p.z, 500.0f, 1.2f, PARTICLE_SObjType_RedSpark, 0);
	}
	ExplodeGeometry(door, 700, SHARD_MODE_BOUNCE | SHARD_MODE_FROMORIGIN, 1, .5f);
	DisableHelpType(HELP_MESSAGE_LABDOOR);

	door->TerrainItemPtr = nil;								// never comes back
	DeleteObject(door);
}

static Boolean LabDoorHitByWeapon(ObjNode* weapon, ObjNode* door, OGLPoint3D* where, OGLVector3D* delta)
{
	(void) weapon; (void) where; (void) delta;

	door->Health -= .34f;
	if (door->Health <= 0.0f)
		SmashLabDoor(door);
	else
	{
		door->Shimmy = 1.0f;
		PlayEffect_Parms3D(EFFECT_DOORCLANKCLOSE, &door->Coord, NORMAL_CHANNEL_RATE, 1.2f);
		MakeSparkExplosion(gPlayerInfo.coord.x, door->Coord.y + 200.0f, door->Coord.z + 40.0f, 200.0f, .8f, PARTICLE_SObjType_WhiteSpark, 0);
	}
	return true;												// stops the weapon
}

static void MoveLabDoor(ObjNode* door)
{
	ObjNode* otto = gPlayerInfo.objNode;

	if (otto && otto->Skeleton)
	{
		int anim = otto->Skeleton->AnimNum;
		if ((anim == PLAYER_ANIM_JUMPJET || anim == PLAYER_ANIM_GIANTJUMPJET)
			&& fabsf(otto->Coord.x - door->InitCoord.x) < DOOR_HALF_WIDTH
			&& fabsf(otto->Coord.z - door->InitCoord.z) < 130.0f
			&& otto->Coord.y < door->InitCoord.y + DOOR_HEIGHT)
		{
			SmashLabDoor(door);
			return;
		}
	}

	if (door->Shimmy > 0.0f)
	{
		door->Shimmy = SDL_max(door->Shimmy - gFramesPerSecondFrac * 1.6f, 0.0f);
		door->Coord.z = door->InitCoord.z + cosf(door->Shimmy * 40.0f) * door->Shimmy * 14.0f;
	}
	door->Rot.z = (1.0f - door->Health) * .03f;					// it hangs crooked after a few blows
	UpdateObjectTransforms(door);
}


#pragma mark - People who talk

/******************* CONVERSATIONS *********************/

enum { SHOT_PERSON, SHOT_TUNNEL, SHOT_HOLE, SHOT_SHIP, SHOT_MAZE, SHOT_BRAIN };

typedef struct { LocStrID text; int shot; } TalkLine;

static const TalkLine kTalks[3][7] =
{
	{
		{STR_LAB_TALK1_1, SHOT_PERSON}, {STR_LAB_TALK1_2, SHOT_PERSON}, {STR_LAB_TALK1_3, SHOT_PERSON}, {STR_LAB_TALK1_4, SHOT_TUNNEL}, {0},
	},
	{
		{STR_LAB_TALK2_1, SHOT_HOLE}, {STR_LAB_TALK2_2, SHOT_SHIP}, {STR_LAB_TALK2_3, SHOT_PERSON}, {STR_LAB_TALK2_4, SHOT_PERSON}, {0},
	},
	{															// the entrance of the maze, on Opale
		{STR_OPALE_TALK_1, SHOT_PERSON}, {STR_OPALE_TALK_2, SHOT_MAZE}, {STR_OPALE_TALK_3, SHOT_PERSON},
		{STR_OPALE_TALK_4, SHOT_BRAIN}, {STR_OPALE_TALK_5, SHOT_PERSON}, {STR_OPALE_TALK_6, SHOT_PERSON}, {0},
	},
};

static ObjNode*		gTalkObjects[3];							// panel, text, hint
static ObjNode*		gTalker;
static int			gTalkLine;
static float		gTalkTimer;
static void			(*gHumanMoveCall)(ObjNode*);

static void DrawTalkPanel(ObjNode* theNode)
{
	(void) theNode;
	float a = SDL_min(gTalkTimer * 4.0f, 1.0f);

	OGL_PushState();
	SetInfobarSpriteState(true);
	glDisable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	for (int i = 0; i < 2; i++)
	{
		float g = i ? 0.0f : 3.0f;
		if (i)
			SetColor4f(.03f, .02f, .05f, .82f * a);
		else
			SetColor4f(.95f, .35f, .2f, .8f * a);
		glBegin(GL_QUADS);
		glVertex3f(-300 - g, 96 - g, 0);	glVertex3f(300 + g, 96 - g, 0);	glVertex3f(300 + g, 214 + g, 0);	glVertex3f(-300 - g, 214 + g, 0);
		glEnd();
	}
	SetColor4f(1, 1, 1, 1);
	OGL_PopState();
}

static void MoveTalkHint(ObjNode* theNode)
{
	theNode->ColorFilter.a = gTalkTimer > .6f ? .55f + .35f * sinf(gTalkTimer * 4.0f) : 0.0f;
}

static void CloseTalkPanel(void)
{
	for (int i = 0; i < (int) SDL_arraysize(gTalkObjects); i++)
	{
		if (gTalkObjects[i])
			DeleteObject(gTalkObjects[i]);
		gTalkObjects[i] = nil;
	}
}

static void ShowTalkLine(void)
{
	static char text[600];
	const TalkLine* line = &kTalks[gTalker->Which][gTalkLine];

	CloseTalkPanel();
	gTalkTimer = 0;

	NewObjectDefinitionType panel = { .genre = CUSTOM_GENRE, .slot = SPRITE_SLOT + 10, .scale = 1 };
	gTalkObjects[0] = MakeNewObject(&panel);
	gTalkObjects[0]->CustomDrawFunction = DrawTalkPanel;

	NewObjectDefinitionType def = { .coord = {-284, 116, 0}, .scale = .75f, .slot = SPRITE_SLOT + 11 };
	text[0] = '\0';
	WrapText(Localize(line->text), 568.0f / (.5f * def.scale), text, sizeof(text));
	gTalkObjects[1] = TextMesh_New(text, kTextMeshAlignLeft, &def);

	def.coord = (OGLPoint3D) {0, 202, 0};
	def.scale = .5f;
	def.moveCall = MoveTalkHint;
	gTalkObjects[2] = TextMesh_New(Localize(STR_STORY_CONTINUE), kTextMeshAlignCenter, &def);
	gTalkObjects[2]->ColorFilter.a = 0;

	PlayEffect_Parms(EFFECT_WEAPONCLICK, FULL_CHANNEL_VOLUME / 2, FULL_CHANNEL_VOLUME / 2, NORMAL_CHANNEL_RATE * 3 / 2);

			/* POINT THE CAMERA */

	OGLPoint3D h = gTalker->Coord, o = gPlayerInfo.objNode->Coord;
	float floorY = gLevelNum == LEVEL_NUM_RUBINA ? LabFloorY(h.x, h.z) : GetTerrainY(h.x, h.z);
	switch (line->shot)
	{
		case SHOT_PERSON:										// over Otto's shoulder
		{
			OGLVector2D d = {o.x - h.x, o.z - h.z};
			OGLVector2D_Normalize(&d, &d);
			gSceneCameraFrom = (OGLPoint3D) {h.x + d.x * 520.0f + d.y * 250.0f, floorY + 270.0f, h.z + d.y * 520.0f - d.x * 250.0f};
			gSceneCameraTo = (OGLPoint3D) {h.x + d.x * 60.0f, floorY + 120.0f, h.z + d.y * 60.0f};
			break;
		}

		case SHOT_TUNNEL:
			gSceneCameraFrom = (OGLPoint3D) {PX(768) + 330.0f, floorY + 430.0f, PX(1104)};
			gSceneCameraTo = (OGLPoint3D) {PX(768), LabFloorY(PX(768), PX(900)) + 130.0f, PX(900)};
			break;

		case SHOT_HOLE:
			gSceneCameraFrom = (OGLPoint3D) {CAVE_X + 420.0f, floorY + 260.0f, PX(350)};
			gSceneCameraTo = (OGLPoint3D) {CAVE_X, floorY + 1900.0f, CAVE_Z};
			break;

		case SHOT_SHIP:
			gSceneCameraFrom = (OGLPoint3D) {CAVE_X - 900.0f, floorY + 420.0f, PX(372)};
			gSceneCameraTo = (OGLPoint3D) {CAVE_X, floorY + 640.0f, CAVE_Z};
			break;

		case SHOT_MAZE:											// over the gate and the walls
			gSceneCameraFrom = (OGLPoint3D) {PX(1024), 3300.0f, PX(1790)};
			gSceneCameraTo = (OGLPoint3D) {PX(1010), 0, PX(1440)};
			break;

		case SHOT_BRAIN:										// the other end
			gSceneCameraFrom = (OGLPoint3D) {PX(1110), 3600.0f, PX(1120)};
			gSceneCameraTo = (OGLPoint3D) {PX(1024), 2300.0f, PX(345)};
			break;
	}
}

static Boolean OttoIsHere(const ObjNode* human)
{
	const ObjNode* otto = gPlayerInfo.objNode;

	if (!otto || !otto->Skeleton || !gPlayerHasLanded || gPlayerIsDead || !(otto->StatusBits & STATUS_BIT_ONGROUND) || (otto->StatusBits & STATUS_BIT_NOMOVE))
		return false;

	switch (otto->Skeleton->AnimNum)							// not while he is busy
	{
		case PLAYER_ANIM_GOTHIT:
		case PLAYER_ANIM_ACCORDIAN:
		case PLAYER_ANIM_PICKUPDEPOSIT:
		case PLAYER_ANIM_PICKUPANDHOLDGUN:
		case PLAYER_ANIM_CHANGEWEAPON:
		case PLAYER_ANIM_THROW:
			return false;
	}

	if (human->Which == 2)
		return CalcDistance(otto->Coord.x, otto->Coord.z, human->Coord.x, human->Coord.z) < 560.0f;
	if (human->Which == 0)
		return otto->Coord.z < human->Coord.z + 430.0f && otto->Coord.z > PX(1000);
	return otto->Coord.z > human->Coord.z - 560.0f && otto->Coord.x > PX(1240) && otto->Coord.z < PX(660);
}

static void MoveTalker(ObjNode* human)
{
	ObjNode* otto = gPlayerInfo.objNode;

	GetObjectInfo(human);
	gDelta = (OGLVector3D) {0, 0, 0};
	if (otto)
		TurnObjectTowardTarget(human, &gCoord, otto->Coord.x, otto->Coord.z, 4.0f, false);
	UpdateObject(human);

	if (gTalker != human)
	{
		if (!OttoIsHere(human))
			return;

				/* START TALKING */

		gTalker = human;
		gTalkLine = 0;
		gHideInfobar = true;
		gSceneCamera = true;
		otto->StatusBits |= STATUS_BIT_NOMOVE;
		SetPlayerStandAnim(otto, 6);
		StopAChannelIfEffectNum(&human->EffectChannel, EFFECT_BEAMHUM);
		MyFlushEvents();
		ShowTalkLine();
	}

			/* OTTO LISTENS */

	GetObjectInfo(otto);
	gDelta = (OGLVector3D) {0, 0, 0};
	TurnObjectTowardTarget(otto, &gCoord, human->Coord.x, human->Coord.z, 6, false);
	gPlayerInfo.invincibilityTimer = 1;
	UpdatePlayer_Robot(otto);

	gTalkTimer += gFramesPerSecondFrac;
	if (gTalkTimer < .4f || !(GetNewNeedState(kNeed_UIConfirm) || FlushMouseButtonPress(SDL_BUTTON_LEFT)))
		return;

	if (kTalks[human->Which][++gTalkLine].text != STR_NULL)
	{
		ShowTalkLine();
		return;
	}

			/* DONE: THE HUMAN GOES HOME */

	CloseTalkPanel();
	gTalker = nil;
	gSceneCamera = false;
	gHideInfobar = false;
	otto->StatusBits &= ~STATUS_BIT_NOMOVE;
	MyFlushEvents();

	human->MoveCall = gHumanMoveCall;
	DoTrig_Human(human, otto, 0);
}

//
// parm[1] = type of human, parm[2] = which conversation
//

void AddTalkingHuman(TerrainItemEntryType* itemPtr, float x, float z)
{
	ObjNode* human = MakeHuman(itemPtr->parm[1], x, z);
	human->TerrainItemPtr = itemPtr;
	human->CType = CTYPE_HUMAN | CTYPE_MISC;					// talks first, is rescued later
	human->Which = itemPtr->parm[2];
	gHumanMoveCall = human->MoveCall;
	human->MoveCall = MoveTalker;
}


#pragma mark - Trap 1: lasers

/******************* LASERS *********************/
//
// parm[1]: hurdle (low beam that slides along the tunnel: jump over it), lift (goes up and down: walk under it),
// sweep (upright, goes from side to side); + 8 over the pit, where the tunnel runs north-south.
//

enum { LASER_HURDLE, LASER_LIFT, LASER_SWEEP };

static void MoveLaser(ObjNode* beam)
{
	float wave = sinf(PI2 * (gLabTime / beam->Period + beam->Phase));
	float floorY = LabFloorY(beam->InitCoord.x, beam->InitCoord.z);
	float half = beam->AcrossPit ? PX(80) : PX(40);				// from the middle of the tunnel to its walls
	float flicker = 1.0f + .22f * sinf(gLabTime * 43.0f + beam->Phase * 20.0f);
	float along = beam->AcrossPit ? beam->InitCoord.z : beam->InitCoord.x;
	float middle = beam->AcrossPit ? beam->InitCoord.x : beam->InitCoord.z;
	float across = middle, y, length;
	ObjNode* end1 = beam->ChainNode;
	ObjNode* end2 = end1->ChainNode;

	if (beam->Which == LASER_SWEEP)
	{
		float low = beam->AcrossPit ? ACID_Y : floorY;
		across += wave * (beam->AcrossPit ? PX(34) : PX(32));
		length = floorY + CEILING_HEIGHT - low;
		y = low + length * .5f;
	}
	else
	{
		if (beam->Which == LASER_HURDLE)
		{
			along += wave * PX(17);
			y = floorY + 62.0f;
		}
		else
			y = floorY + 265.0f + wave * 218.0f;
		length = half * 2.0f;
	}

	beam->Coord = beam->AcrossPit ? (OGLPoint3D) {across, y, along} : (OGLPoint3D) {along, y, across};
	beam->Scale = (OGLVector3D) {flicker, length * .01f, flicker};
	UpdateObjectTransforms(beam);

			/* THE TWO ENDS */

	end1->Coord = end2->Coord = beam->Coord;
	if (beam->Which == LASER_SWEEP)
	{
		end1->Coord.y = y - length * .5f + 24.0f;
		end2->Coord.y = y + length * .5f - 24.0f;
	}
	else if (beam->AcrossPit)
	{
		end1->Coord.x -= half - 24.0f;
		end2->Coord.x += half - 24.0f;
	}
	else
	{
		end1->Coord.z -= half - 24.0f;
		end2->Coord.z += half - 24.0f;
	}
	UpdateObjectTransforms(end1);
	UpdateObjectTransforms(end2);

			/* DOES IT TOUCH OTTO? */

	if (!CanHurtOtto())
		return;

	ObjNode* otto = gPlayerInfo.objNode;
	float feet = OttoFeetY();
	float ottoAlong = beam->AcrossPit ? otto->Coord.z : otto->Coord.x;
	float ottoAcross = beam->AcrossPit ? otto->Coord.x : otto->Coord.z;

	if (fabsf(ottoAlong - along) > 42.0f)
		return;
	if (beam->Which == LASER_SWEEP ? fabsf(ottoAcross - across) > 52.0f : (y < feet + 6.0f || y > feet + 165.0f || fabsf(ottoAcross - across) > half))
		return;

	float back = beam->AcrossPit ? otto->Delta.z : otto->Delta.x;
	back = back < 0.0f ? 520.0f : -520.0f;						// back where he came from
	PlayEffect3D(EFFECT_LASERHIT, &otto->Coord);
	HurtOtto(beam, .12f, beam->AcrossPit ? 0 : back, beam->AcrossPit ? back : 0);
}

static void AddLaser(TerrainItemEntryType* itemPtr, float x, float z)
{
	ObjNode* beam = MakeLabObject(RUBINA_ObjType_Beam, x, 0, z, 1, SLOT_OF_DUMB + 30,
			STATUS_BIT_GLOW | STATUS_BIT_NOLIGHTING | STATUS_BIT_NOZWRITES | STATUS_BIT_KEEPBACKFACES | STATUS_BIT_NOFOG | STATUS_BIT_DONTCULL, MoveLaser);
	beam->TerrainItemPtr = itemPtr;
	beam->Which = itemPtr->parm[1] & 7;
	beam->AcrossPit = (itemPtr->parm[1] & 8) != 0;
	beam->Phase = itemPtr->parm[2] / 256.0f;
	beam->Period = itemPtr->parm[3] * .1f;

	ObjNode* previous = beam;
	for (int i = 0; i < 2; i++)
	{
		ObjNode* end = MakeLabObject(RUBINA_ObjType_Emitter, x, 0, z, 1, SLOT_OF_DUMB + 31, gAutoFadeStatusBits, nil);
		float s = i ? 1.0f : -1.0f;								// the model points up
		if (beam->Which == LASER_SWEEP)
			end->Rot.x = i ? PI : 0;
		else if (beam->AcrossPit)
			end->Rot.z = s * PI/2;
		else
			end->Rot.x = -s * PI/2;
		previous->ChainNode = end;
		previous = end;
	}

	if (beam->Which != LASER_SWEEP)
	{
		if (beam->AcrossPit)
			beam->Rot.z = PI/2;
		else
			beam->Rot.x = PI/2;
	}
}


#pragma mark - Trap 2: platforms

/******************* PLATFORMS *********************/

enum { SLAB_FIXED, SLAB_SIDEWAYS, SLAB_FALLING, SLAB_ISLAND };
enum { SLAB_WAIT, SLAB_SHAKE, SLAB_FALL, SLAB_GONE };

static void MoveSlab(ObjNode* slab)
{
	float fps = gFramesPerSecondFrac;
	Boolean ottoOnIt = gPlayerInfo.objNode && gPlayerInfo.objNode->MPlatform == slab;

	GetObjectInfo(slab);
	OGLPoint3D old = gCoord;

	if (slab->Which == SLAB_SIDEWAYS)
	{
		gCoord.x = slab->InitCoord.x + sinf(PI2 * (gLabTime / slab->Period + slab->Phase)) * PX(22);
		if (fps > 0.0f)
			gDelta.x = (gCoord.x - old.x) / fps;
	}
	else if (slab->Which == SLAB_ISLAND)
	{
		if (ottoOnIt)
			gIslandReached = true;
	}
	else if (slab->Which == SLAB_FALLING)
	{
		slab->Timer += fps;
		switch (slab->Mode)
		{
			case SLAB_WAIT:
				if (slab->Scale.x < 1.0f)						// it has just come back
					slab->Scale.x = slab->Scale.y = slab->Scale.z = SDL_min(slab->Scale.x + fps * 3.0f, 1.0f);
				if (ottoOnIt)
				{
					slab->Mode = SLAB_SHAKE;
					slab->Timer = 0;
					PlayEffect3D(EFFECT_DOORCLANKOPEN, &gCoord);
				}
				break;

			case SLAB_SHAKE:
				slab->Rot.z = sinf(slab->Timer * 55.0f) * .035f;
				if (slab->Timer > 1.4f)
				{
					slab->Mode = SLAB_FALL;
					gDelta.y = 0;
				}
				break;

			case SLAB_FALL:
				gDelta.y -= 1900.0f * fps;
				gCoord.y += gDelta.y * fps;
				if (gCoord.y < ACID_Y - 160.0f)
				{
					MakeSparkExplosion(gCoord.x, ACID_Y + 20.0f, gCoord.z, 350.0f, 1.0f, PARTICLE_SObjType_GreenSpark, 0);
					slab->Mode = SLAB_GONE;
					slab->Timer = 0;
					slab->StatusBits |= STATUS_BIT_HIDDEN;
					slab->CType = 0;
				}
				break;

			case SLAB_GONE:
				if (slab->Timer > 2.0f)
				{
					gCoord = slab->InitCoord;
					gDelta.y = 0;
					slab->Rot.z = 0;
					slab->Scale.x = slab->Scale.y = slab->Scale.z = .1f;
					slab->StatusBits &= ~STATUS_BIT_HIDDEN;
					slab->CType = CTYPE_MISC | CTYPE_MPLATFORM | CTYPE_BLOCKSHADOW;
					slab->Mode = SLAB_WAIT;
				}
				break;
		}
	}

	UpdateObject(slab);
}

static void AddSlab(TerrainItemEntryType* itemPtr, float x, float z)
{
	int which = itemPtr->parm[1];
	float halfX = 150, halfZ = 150;

	ObjNode* slab = MakeLabObject(which == SLAB_FALLING ? RUBINA_ObjType_CrackedPlatform : RUBINA_ObjType_Platform, x, LabFloorY(x, z), z, 1,
			PLAYER_SLOT - 20, gAutoFadeStatusBits, MoveSlab);
	slab->TerrainItemPtr = itemPtr;
	slab->Which = which;
	slab->Phase = itemPtr->parm[2] / 256.0f;
	slab->Period = itemPtr->parm[3] * .1f;
	if (which == SLAB_ISLAND)
	{
		halfX = 640;
		halfZ = 310;
		slab->Scale = (OGLVector3D) {halfX / 150, 1.4f, halfZ / 150};
	}
	slab->CType = CTYPE_MISC | CTYPE_MPLATFORM | CTYPE_BLOCKSHADOW;
	slab->CBits = CBITS_ALLSOLID;
	SetObjectCollisionBounds(slab, 0, -90, -halfX, halfX, halfZ, -halfZ);
	UpdateObjectTransforms(slab);
}

/******************* WHO WAITS ON THE ISLAND *********************/
//
// People and platforms are added in the order of the supertiles, which depends on where Otto comes from: if the human came
// before the island, there was only the bottom of the pit to stand on. So the height comes from the plan, not from what is under.
//

static void (*gIslandHumanMoveCall)(ObjNode*);

static void StandOnIsland(ObjNode* human)
{
	float y = LabFloorY(human->Coord.x, human->Coord.z) - human->BottomOff;

	if (human->Coord.y >= y)
		return;
	human->Coord.y = y;
	human->Delta.y = 0;
	human->StatusBits |= STATUS_BIT_ONGROUND;
	UpdateObjectTransforms(human);
	CalcObjectBoxFromNode(human);
}

static void MoveIslandHuman(ObjNode* human)
{
	gIslandHumanMoveCall(human);
	if (human->CType != INVALID_NODE_FLAG && (human->CType & CTYPE_HUMAN))		// (not when it's gone, or on its way home)
		StandOnIsland(human);
}

void PutHumanOnIsland(ObjNode* human)							// called for every human of the level
{
	if (human->Coord.x < PIT_LEFT || human->Coord.x > PIT_RIGHT || human->Coord.z < PIT_NORTH || human->Coord.z > PIT_SOUTH)
		return;
	gIslandHumanMoveCall = human->MoveCall;
	human->MoveCall = MoveIslandHuman;
	StandOnIsland(human);
	KeepOldCollisionBoxes(human);
}

static void CheckOttoInAcid(void)
{
	ObjNode* otto = gPlayerInfo.objNode;

	if (!gPlayerHasLanded || gPlayerIsDead || otto->Coord.x < PIT_LEFT || otto->Coord.x > PIT_RIGHT)
		return;
	if (otto->Coord.z > PIT_SOUTH)
		gIslandReached = false;
	if (otto->Coord.z < PIT_NORTH || otto->Coord.z > PIT_SOUTH)
		return;

	float feet = OttoFeetY();
	if (feet > ACID_Y && !(feet < -230.0f && (otto->StatusBits & STATUS_BIT_ONGROUND) && !otto->MPlatform))
		return;

			/* HE FELL */

	PlayEffect3D(EFFECT_ZAP, &otto->Coord);
	MakeSparkExplosion(otto->Coord.x, otto->Coord.y, otto->Coord.z, 500.0f, 1.3f, PARTICLE_SObjType_GreenSpark, 0);
	if (PlayerLoseHealth(.2f, PLAYER_DEATH_TYPE_EXPLODE))
		return;

			/* TRY AGAIN FROM THE LAST SAFE PLACE */

	otto->Coord.x = PX(gIslandReached ? 268 : 256);
	otto->Coord.z = gIslandReached ? ISLAND_Z + 60.0f : PX(684);
	otto->Coord.y = 0.0f - otto->BottomOff + 30.0f;
	otto->OldCoord = otto->Coord;
	otto->Delta = (OGLVector3D) {0, 0, 0};
	otto->Rot.y = 0;
	gPlayerInfo.coord = otto->Coord;
	gPlayerInfo.invincibilityTimer = 2.0f;
	SetPlayerStandAnim(otto, 100);
	UpdateObjectTransforms(otto);
	CalcObjectBoxFromNode(otto);
	KeepOldCollisionBoxes(otto);
	InitCamera();
	MakeSparkExplosion(otto->Coord.x, otto->Coord.y, otto->Coord.z, 300.0f, 1.0f, PARTICLE_SObjType_BlueSpark, 0);
	PlayEffect3D(EFFECT_PLAYERTELEPORT, &otto->Coord);
}


#pragma mark - Trap 3: eyeballs

/******************* GIANT EYEBALLS *********************/
//
// They fall from three chutes in the ceiling and roll down the tunnel, two at a time: one lane is always free.
//

#define	EYE_RADIUS			210.0f
#define	EYE_SPEED			760.0f
#define	EYE_LANE_WIDTH		PX(38)

static void MoveEyeball(ObjNode* eye)
{
	float fps = gFramesPerSecondFrac;

	GetObjectInfo(eye);
	float floorY = LabFloorY(gCoord.x, gCoord.z) + EYE_RADIUS;
	Boolean sinking = gCoord.x < EYES_DRAIN_X;

	gDelta.y -= 3200.0f * fps;
	if (!sinking)
		gDelta.x = SDL_max(gDelta.x - 900.0f * fps, -EYE_SPEED);
	else
		gDelta.x *= .9f;
	gCoord.x += gDelta.x * fps;
	gCoord.y += gDelta.y * fps;

	if (!sinking && gCoord.y < floorY)
	{
		if (gDelta.y < -500.0f)
			PlayEffect_Parms3D(EFFECT_GIANTFOOTSTEP, &gCoord, NORMAL_CHANNEL_RATE * 3 / 2, .7f);
		gCoord.y = floorY;
		gDelta.y = gDelta.y < -350.0f ? gDelta.y * -.35f : 0;
	}
	if (gCoord.y < floorY - EYE_RADIUS * 2.4f)
	{
		DeleteObject(eye);
		return;
	}

	eye->Rot.z -= gDelta.x / EYE_RADIUS * fps;
	UpdateObject(eye);

			/* SQUASH OTTO */

	if (!CanHurtOtto() || sinking)
		return;
	ObjNode* otto = gPlayerInfo.objNode;
	if (CalcDistance(otto->Coord.x, otto->Coord.z, eye->Coord.x, eye->Coord.z) > EYE_RADIUS * .92f || fabsf(otto->Coord.y - eye->Coord.y) > EYE_RADIUS + 60.0f)
		return;
	if (otto->StatusBits & STATUS_BIT_ONGROUND)
		CrushPlayer();
	else
		HurtOtto(eye, .2f, -600.0f, 0);
}

static void MoveEyeLauncher(ObjNode* launcher)
{
	const OGLPoint3D* o = &gPlayerInfo.coord;

	if (o->x < PX(300) || o->x > launcher->Coord.x + 350.0f || o->z > PX(265) || gPlayerIsDead)		// nobody to roll over
	{
		launcher->Timer = SDL_min(launcher->Timer, .5f);
		return;
	}

	launcher->Timer -= gFramesPerSecondFrac;
	if (launcher->Timer > 0.0f)
		return;
	launcher->Timer = 2.5f;

	int freeLane = RandomRange(0, 2);
	if (freeLane == launcher->Lane)								// make him move
		freeLane = (freeLane + 1) % 3;
	launcher->Lane = freeLane;

	for (int lane = 0; lane < 3; lane++)
	{
		if (lane == freeLane)
			continue;
		ObjNode* eye = MakeLabObject(RUBINA_ObjType_Eyeball, launcher->Coord.x, launcher->Coord.y + 40.0f, launcher->Coord.z + (lane - 1) * EYE_LANE_WIDTH, EYE_RADIUS * .01f,
				PLAYER_SLOT + 5, gAutoFadeStatusBits, MoveEyeball);
		eye->Rot.y = RandomFloat2() * .4f + PI;
		eye->Rot.z = RandomFloat() * PI2;
		AttachShadowToObject(eye, GLOBAL_SObjType_Shadow_Circular, 14, 14, false);
	}
	PlayEffect_Parms3D(EFFECT_MANHOLEBLAST, &launcher->Coord, NORMAL_CHANNEL_RATE, .6f);
}

static void AddEyeLauncher(TerrainItemEntryType* itemPtr, float x, float z)
{
	ObjNode* previous = nil;
	for (int lane = 1; lane < 4; lane++)						// the middle one is the launcher
	{
		int l = lane % 3;
		ObjNode* chute = MakeLabObject(RUBINA_ObjType_Chute, x, LabFloorY(x, z) + CEILING_HEIGHT, z + (l - 1) * EYE_LANE_WIDTH, 2.0f, 80,
				gAutoFadeStatusBits | STATUS_BIT_KEEPBACKFACES, l == 1 ? MoveEyeLauncher : nil);
		if (previous)
			previous->ChainNode = chute;
		else
		{
			chute->TerrainItemPtr = itemPtr;
			chute->Lane = 1;
		}
		previous = chute;
	}
}


#pragma mark - Trap 4: dance floor

/******************* ELECTRIC DANCE FLOOR *********************/
//
// Tiles blink to the beat, then those tiles give a shock. Next to every tile of a pattern there is always a safe one.
//

#define	CELL_SIZE			PX(36)
#define	CELLS_X				9
#define	CELLS_Z				5
#define	BEAT_WARNING		.95f
#define	BEAT_SHOCK			.6f

static ObjNode*		gCells[CELLS_Z][CELLS_X];

static Boolean IsHotCell(int i, int j, int beat)
{
	switch (beat % 12)
	{
		case 0:		return (i + j) % 2 == 0;
		case 1:		return (i + j) % 2 == 1;
		case 2:		case 3:		case 4:		return (i + beat) % 3 == 0;				// a wave
		case 5:		return j % 2 == 0;
		case 6:		return j % 2 == 1;
		case 7:		case 8:		case 9:		return (i + j + beat) % 3 != 0 && (i + 2 * j) % 3 != 1;
		case 10:	return i % 2 == 0;
		default:	return i % 2 == 1;
	}
}

static void MoveDanceFloor(ObjNode* ball)
{
	static const OGLColorRGB kDisco[4] = {{1, .2f, .8f}, {1, .8f, .1f}, {.2f, .9f, 1}, {.5f, 1, .2f}};
	const float beatLength = BEAT_WARNING + BEAT_SHOCK;
	OGLPoint3D* o = &gPlayerInfo.coord;
	Boolean isNear = fabsf(o->x - ball->InitCoord.x) < CELL_SIZE * 7.0f && fabsf(o->z - ball->InitCoord.z) < CELL_SIZE * 4.0f;
	float before = ball->Timer;

	ball->Timer += gFramesPerSecondFrac;
	ball->Rot.y += gFramesPerSecondFrac * .9f;
	UpdateObjectTransforms(ball);

	int beat = (int) (ball->Timer / beatLength);
	float t = ball->Timer - beat * beatLength;
	float t0 = before - beat * beatLength;
	Boolean shock = t >= BEAT_WARNING;
	OGLColorRGB disco = kDisco[beat % 4];

	if (isNear)
	{
		for (int i = 0; i < 3; i++)								// three rising notes, then the shock
		{
			float at = i * BEAT_WARNING / 3;
			if (t0 < at && t >= at)
				PlayEffect_Parms3D(EFFECT_WEAPONCLICK, &ball->Coord, NORMAL_CHANNEL_RATE * (4 + i) / 4, .8f);
		}
		if (t0 < BEAT_WARNING && shock)
			PlayEffect_Parms3D(EFFECT_LASERHIT, &ball->Coord, NORMAL_CHANNEL_RATE * 2 / 3, .7f);
	}

	for (int j = 0; j < CELLS_Z; j++)
	for (int i = 0; i < CELLS_X; i++)
	{
		OGLColorRGBA* c = &gCells[j][i]->ColorFilter;
		if (!IsHotCell(i, j, beat))
			*c = (OGLColorRGBA) {.12f, .16f, .34f, .8f};
		else if (shock)
		{
			float f = .75f + .25f * sinf(gLabTime * 90.0f + i * 2 + j * 3);
			*c = (OGLColorRGBA) {f, f, 1, .99f};
		}
		else
		{
			float f = fmodf(t, BEAT_WARNING / 3) / (BEAT_WARNING / 3);
			f = 1.0f - .65f * f;
			*c = (OGLColorRGBA) {disco.r * f, disco.g * f, disco.b * f, .95f};
		}
	}

			/* SHOCK OTTO */

	if (!shock || !isNear || !CanHurtOtto() || OttoFeetY() > LabFloorY(o->x, o->z) + 25.0f)
		return;

	int i = (int) floorf((o->x - ball->InitCoord.x) / CELL_SIZE + CELLS_X * .5f);
	int j = (int) floorf((o->z - ball->InitCoord.z) / CELL_SIZE + CELLS_Z * .5f);
	if (i < 0 || i >= CELLS_X || j < 0 || j >= CELLS_Z || !IsHotCell(i, j, beat))
		return;
	PlayEffect3D(EFFECT_ZAP, o);
	MakeSparkExplosion(o->x, o->y, o->z, 350.0f, 1.0f, PARTICLE_SObjType_BlueSpark, 0);
	HurtOtto(gCells[j][i], .15f, 0, 0);
}

static void AddDanceFloor(TerrainItemEntryType* itemPtr, float x, float z)
{
	float y = LabFloorY(x, z);
	ObjNode* ball = MakeLabObject(RUBINA_ObjType_MirrorBall, x, y + 610.0f, z, 1.1f, 80, STATUS_BIT_NOLIGHTING, MoveDanceFloor);
	ball->TerrainItemPtr = itemPtr;

	for (int j = 0; j < CELLS_Z; j++)
	for (int i = 0; i < CELLS_X; i++)
	{
		gCells[j][i] = MakeLabObject(RUBINA_ObjType_FloorCell, x + (i - (CELLS_X - 1) * .5f) * CELL_SIZE, y + 4.0f, z + (j - (CELLS_Z - 1) * .5f) * CELL_SIZE,
				CELL_SIZE * .005f * .97f, 70, STATUS_BIT_NOLIGHTING | STATUS_BIT_NOZWRITES | gAutoFadeStatusBits, nil);
	}
}


#pragma mark - Building, furniture

/******************* ADD RUBINA ITEM *********************/

static void MoveAcid(ObjNode* acid)
{
	acid->Coord.y = ACID_Y + sinf(gLabTime * 1.3f) * 12.0f;
	UpdateObjectTransforms(acid);
}

static void AddLamp(TerrainItemEntryType* itemPtr, float x, float z)
{
	ObjNode* lamp = MakeLabObject(RUBINA_ObjType_Lamp, x, LabFloorY(x, z) + CEILING_HEIGHT, z, 1.6f, 80, STATUS_BIT_NOLIGHTING | STATUS_BIT_NOFOG, nil);
	lamp->TerrainItemPtr = itemPtr;

	int i = lamp->Sparkles[0] = GetFreeSparkle(lamp);
	if (i != -1)
	{
		gSparkles[i].flags = SPARKLE_FLAG_OMNIDIRECTIONAL | SPARKLE_FLAG_FLICKER;
		gSparkles[i].where = (OGLPoint3D) {x, lamp->Coord.y - 40.0f, z};
		gSparkles[i].color = (OGLColorRGBA) {1, .3f, .2f, .8f};
		gSparkles[i].scale = 170.0f;
		gSparkles[i].separation = 20.0f;
		gSparkles[i].textureNum = PARTICLE_SObjType_RedSpark;
	}
}

static void AddProp(TerrainItemEntryType* itemPtr, float x, float z)
{
	static const struct { Byte type; float scale, half, height; } kProps[] =
	{
		{RUBINA_ObjType_Tank,		1.15f,	125,	520},
		{RUBINA_ObjType_BrokenTank,	1.15f,	125,	300},
		{RUBINA_ObjType_Console,	1.3f,	130,	250},
		{RUBINA_ObjType_BigTank,	1.0f,	400,	700},
	};
	int k = itemPtr->parm[1];
	float s = kProps[k].scale, half = kProps[k].half * s;

	ObjNode* prop = MakeLabObject(kProps[k].type, x, GetTerrainY(x, z), z, s, HUMAN_SLOT + 20, gAutoFadeStatusBits | STATUS_BIT_KEEPBACKFACES, nil);
	prop->TerrainItemPtr = itemPtr;
	prop->Rot.y = itemPtr->parm[2] * PI/4;
	prop->CType = CTYPE_MISC;
	prop->CBits = CBITS_ALLSOLID;
	SetObjectCollisionBounds(prop, kProps[k].height * s, -20, -half, half, half, -half);
	UpdateObjectTransforms(prop);
}

Boolean AddRubinaItem(TerrainItemEntryType* itemPtr, long x, long z)
{
	float y = GetTerrainY(x, z);
	ObjNode* obj = nil;

	switch (itemPtr->parm[0])
	{
		case KIND_FACADE:										// seen from outside only: it has no inner side
			obj = MakeLabObject(RUBINA_ObjType_Facade, x, y, z, 1, 60, 0, nil);
			break;

		case KIND_TOWER:
			obj = MakeLabObject(RUBINA_ObjType_Tower, x, y, z, 1, 60, 0, nil);
			obj->CType = CTYPE_MISC;
			obj->CBits = CBITS_ALLSOLID;
			SetObjectCollisionBounds(obj, 1600, -100, -235, 235, 235, -235);
			break;

		case KIND_DOOR:
			obj = MakeLabObject(RUBINA_ObjType_Door, x, y, z - 30, 1, TRIGGER_SLOT, 0, MoveLabDoor);
			obj->CType = CTYPE_MISC | CTYPE_BLOCKRAYS | CTYPE_BLOCKCAMERA | CTYPE_IMPENETRABLE;
			obj->CBits = CBITS_ALLSOLID;
			obj->Health = 1;
			SetObjectCollisionBounds(obj, 1200, -50, -DOOR_HALF_WIDTH - 40, DOOR_HALF_WIDTH + 40, 45, -45);
			for (int i = 0; i < NUM_WEAPON_TYPES; i++)
				obj->HitByWeaponHandler[i] = LabDoorHitByWeapon;
			break;

		case KIND_SHELL:										// ceilings, already in world coordinates
			obj = MakeLabObject(RUBINA_ObjType_Ceiling, 0, 0, 0, 1, 62, STATUS_BIT_NOLIGHTING | STATUS_BIT_DONTCULL, nil);
			break;

		case KIND_CAVEROOF:
			y = LabFloorY(x, z);
			obj = MakeLabObject(RUBINA_ObjType_CaveDome, x, y, z, 1, 62, STATUS_BIT_NOLIGHTING, nil);
			obj->ChainNode = MakeLabObject(RUBINA_ObjType_Shaft, x, y, z, 1, 63, STATUS_BIT_NOLIGHTING | STATUS_BIT_NOFOG, nil);
			obj->ChainNode->ChainNode = MakeLabObject(RUBINA_ObjType_LightCone, x, y, z, 1, SLOT_OF_DUMB + 40,
					STATUS_BIT_GLOW | STATUS_BIT_NOLIGHTING | STATUS_BIT_NOZWRITES | STATUS_BIT_KEEPBACKFACES | STATUS_BIT_NOFOG, nil);
			break;

		case KIND_TALKER:	AddTalkingHuman(itemPtr, x, z);	break;
		case KIND_PROP:		AddProp(itemPtr, x, z);			break;
		case KIND_LAMP:		AddLamp(itemPtr, x, z);			break;
		case KIND_LASER:	AddLaser(itemPtr, x, z);		break;
		case KIND_SLAB:		AddSlab(itemPtr, x, z);			break;
		case KIND_EYES:		AddEyeLauncher(itemPtr, x, z);	break;
		case KIND_DANCE:	AddDanceFloor(itemPtr, x, z);	break;

		case KIND_ACID:
			obj = MakeLabObject(RUBINA_ObjType_Acid, x, ACID_Y, z, 1, 64, STATUS_BIT_NOLIGHTING, MoveAcid);
			obj->Scale = (OGLVector3D) {PX(66) / 1000, 1, PX(200) / 1000};
			UpdateObjectTransforms(obj);
			break;

		case KIND_RUBBLE:
			obj = MakeLabObject(RUBINA_ObjType_Rubble, x, y, z, 1.0f + (x % 5) * .15f, 66, gAutoFadeStatusBits, nil);
			obj->Rot.y = (x + z) % 7;
			UpdateObjectTransforms(obj);
			break;

		default:
			DoFatalAlert("AddRubinaItem: bad kind");
	}

	if (obj)
		obj->TerrainItemPtr = itemPtr;
	return true;
}

int CountRubinaHumans(const TerrainItemEntryType* item)			// those who talk are rescued as well
{
	return item->type == MAP_ITEM_RUBINA && item->parm[0] == KIND_TALKER;
}


#pragma mark - Every frame

/******************* FOG *********************/
//
// Thick and red outside, dark in the laboratory. It changes as the camera goes through the door.
//

static void UpdateLabFog(void)
{
	const OGLPoint3D* from = &gGameViewInfoPtr->cameraPlacement.cameraLocation;
	float in = ClampFloat((DOOR_Z + 350.0f - from->z) / 900.0f, 0, 1);
	float cave = in * ClampFloat(1.6f - CalcDistance(from->x, from->z, CAVE_X, CAVE_Z) / CAVE_RADIUS, 0, 1);

	OGLColorRGBA c =
	{
		LerpFloat(RUBINA_FOG_R, LerpFloat(.030f, .11f, cave), in),
		LerpFloat(RUBINA_FOG_G, LerpFloat(.034f, .03f, cave), in),
		LerpFloat(RUBINA_FOG_B, LerpFloat(.055f, .03f, cave), in),
		1
	};
	glFogf(GL_FOG_START, LerpFloat(RUBINA_FOG_START, 1300.0f, in));
	glFogf(GL_FOG_END, LerpFloat(RUBINA_FOG_END, 7600.0f, in));
	glFogfv(GL_FOG_COLOR, &c.r);
	glClearColor(c.r, c.g, c.b, 1);
}

void InitRubina(void)
{
	InitZaffira();												// drifting particles
	SDL_memset(gCells, 0, sizeof(gCells));
	SDL_memset(gTalkObjects, 0, sizeof(gTalkObjects));
	gTalker = nil;
	gLabTime = 0;
	gIslandReached = false;
}

void UpdateRubina(void)
{
	ObjNode* otto = gPlayerInfo.objNode;

	gLabTime += gFramesPerSecondFrac;
	UpdateLabFog();
	MO_Geometry_OffserUVs(MODEL_GROUP_LEVELSPECIFIC, RUBINA_ObjType_Acid, 0, gFramesPerSecondFrac * .03f, gFramesPerSecondFrac * .05f);

	if (!otto || !otto->Skeleton)
		return;

	Boolean inCave = CalcDistance(otto->Coord.x, otto->Coord.z, CAVE_X, CAVE_Z) < CAVE_RADIUS + 200.0f;
	if (otto->Coord.z > DOOR_Z || inCave)
		DriftParticles(PARTICLE_SObjType_RedSpark, otto->Coord.y);

			/* KEEP HIM UNDER THE CEILING */

	if (gPlayerHasLanded && otto->Coord.z < DOOR_Z - 60.0f)
	{
		float top = LabFloorY(otto->Coord.x, otto->Coord.z) + (inCave ? 1300.0f : CEILING_HEIGHT) - 130.0f;
		if (otto->Coord.y > top)
		{
			otto->Coord.y = gPlayerInfo.coord.y = top;
			otto->Delta.y = SDL_min(otto->Delta.y, 0.0f);
			UpdateObjectTransforms(otto);
		}
	}

	CheckOttoInAcid();
}
