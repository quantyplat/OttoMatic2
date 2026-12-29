// ENEMY_GORGOPLASM.C
// The Gorgoplasm: experiment number 9 of the laboratory of Rubina, with the ring and the broken glass of its tank still on its head.
// It can be hurt only while it is dazed, when its big eye opens. Each place of Rome has its way to daze it, and it grows each time:
//		Circus Maximus		it slams two tentacles on the ground: they get stuck
//		Colosseum			it charges like a bull: it must crash into the wall of the arena
//		Via dei Fori		it runs backwards and throws cars and plasma: the balls of plasma can be hit back
//		Piazza Venezia		four roots feed its shield: cut them all
// The body is made of pieces (tools/make_monster.py), the tentacles are drawn here: they walk by themselves after the body.
// This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"

#define	NUM_ARMS			9
#define	ARM_STEPS			15
#define	TIP_STEPS			5
#define	ARM_SIDES			9
#define	SKIN_MATERIAL		2								// printed by make_monster.py
#define	EYE_Y				92.0f							// same as in make_monster.py
#define	EYE_Z				(-74.0f)
#define	NUM_ROOTS			4
#define	ROOT_RADIUS			1180.0f
#define	ROOT_HEALTH			1.5f
#define	SHIELD_RADIUS		610.0f
#define	SHIELD_Y			330.0f
#define	MAX_PUDDLES			14
#define	PUDDLE_TIME			4.0f
#define	MAX_SPAWN			5
#define	SPIN_REACH			1050.0f
#define	CHARGE_SPEED		1500.0f
#define	ROAD_FIRST			4600.0f							// where it waits on Via dei Fori, and where the road ends
#define	ROAD_LAST			19300.0f

enum { MODE_SLEEP, MODE_WAKE, MODE_FALL, MODE_WAIT, MODE_STALK, MODE_SLAM, MODE_DAZED, MODE_RECOVER, MODE_SPIT, MODE_AIM, MODE_CHARGE, MODE_SPIN,
	MODE_CALL, MODE_CAR, MODE_TENNIS, MODE_LEAP, MODE_STRIKES, MODE_BEATEN, MODE_FLEE, MODE_GONE, MODE_DYING };
enum { ARM_WALK, ARM_AIR, ARM_HELD, ARM_STUCK, ARM_SWEEP };
enum { PART_BODY, PART_BRAIN, PART_HELMET, PART_TANKS, PART_FLUID, PART_EYE, PART_LIDTOP, PART_LIDBOTTOM, PART_GLASS, NUM_PARTS };

static const float	kFullHealth[NUM_FINAL_PHASES]	= {9, 13, 12, 14};
static const float	kMostWounds[NUM_FINAL_PHASES]	= {3, 3, 2, 4};			// each time it is dazed
static const float	kDazedTime[NUM_FINAL_PHASES]	= {4.0f, 4.0f, 3.2f, 6.0f};
static const float	kScale[NUM_FINAL_PHASES]		= {2.2f, 2.5f, 3.0f, 3.7f};
static const float	kStalkSpeed[NUM_FINAL_PHASES]	= {330, 360, 700, 340};

#define	MAX_ATTACKS			6
static const Byte	kAttacks[NUM_FINAL_PHASES][MAX_ATTACKS] =
{
	{MODE_SLAM, MODE_SPIT, MODE_SLAM, MODE_CALL, MODE_SLAM, MODE_SPIT},
	{MODE_AIM, MODE_SPIN, MODE_AIM, MODE_CALL, MODE_AIM, MODE_SPIT},
	{MODE_TENNIS, MODE_CAR, MODE_TENNIS, MODE_CAR, MODE_CAR, MODE_TENNIS},
	{MODE_AIM, MODE_SLAM, MODE_AIM, MODE_SPIN, MODE_AIM, MODE_SLAM},			// without the shield
};
static const Byte	kShieldAttacks[4][3] =										// the last fight: one row for each time it grows its roots
{
	{MODE_SPIT, MODE_CALL, MODE_SPIT},
	{MODE_SPIN, MODE_SPIT, MODE_STRIKES},
	{MODE_STRIKES, MODE_SPIN, MODE_CALL},
	{MODE_SPIN, MODE_STRIKES, MODE_SPIT},
};

const OGLColorRGBA kPlasmaGreen = {.45f, 1, .35f, 1};
static const OGLColorRGBA kAlarmRed = {1, .3f, .1f, 1};

static struct { int mode; OGLPoint3D foot, from, to; float step; } gArms[NUM_ARMS];
static struct { float x, z, life; } gPuddles[MAX_PUDDLES];
static struct { float x, z, rise, goal; ObjNode* bulb; } gRoots[NUM_ROOTS];

static ObjNode		*gM, *gPart[NUM_PARTS], *gBall, *gCar;
static int			gMode, gPhase, gAttack, gRound, gDone, gCharges;
static float		gT, gHealth, gWounds, gOpen, gOpenGoal, gPitch, gPitchGoal, gSquash, gScale, gScaleGoal, gFlash, gClock, gPause;
static float		gGrowl, gSpinAngle, gSpinSpeed, gLift, gShieldPower;
static OGLPoint3D	gSlam[2], gLeapFrom, gLeapTo;
static Boolean		gShield, gRootsUp;


/******************* STATE *********************/

ObjNode* GetGorgoplasm(void)			{ return gM; }
float GetGorgoplasmHealth(void)			{ return SDL_max(gHealth, 0) / kFullHealth[gPhase]; }
Boolean IsGorgoplasmBeaten(void)		{ return gMode >= MODE_BEATEN; }
Boolean IsGorgoplasmGone(void)			{ return gMode == MODE_GONE; }
Boolean HasGorgoplasmLanded(void)		{ return gMode == MODE_WAIT; }
float GetGorgoplasmScale(void)			{ return gScale; }
Boolean IsGorgoplasmShielded(void)		{ return gShield; }

static float Ground(float x, float z)	{ return GetTerrainY(x, z); }

static void SetMode(int mode)
{
	gMode = mode;
	gT = 0;
	gDone = 0;
}

static void Roar(float pitch, float volume)
{
	PlayEffect_Parms3D(EFFECT_LIZARDROAR, &gM->Coord, (int) (NORMAL_CHANNEL_RATE * pitch), volume);
}

static OGLPoint3D BodyPoint(float x, float y, float z)			// from the units of the model to the world
{
	float s = gScale * (1.0f + gSquash), sy = gScale * (1.0f - gSquash), c = cosf(gPitch), n = sinf(gPitch);
	x *= s;
	y *= sy;
	z *= s;
	float y2 = y * c - z * n, z2 = y * n + z * c, r = gM->Rot.y;
	return (OGLPoint3D) {gM->Coord.x + x * cosf(r) + z2 * sinf(r), gM->Coord.y + y2, gM->Coord.z - x * sinf(r) + z2 * cosf(r)};
}

static float ArmAngle(int i)									// from the front, none before its mouth
{
	return gM->Rot.y + PI + (42.0f + i * 34.5f) * (PI / 180.0f);
}

static OGLPoint3D RestFoot(int i)
{
	float a = ArmAngle(i), r = 225.0f * gScale;
	OGLPoint3D p = {gM->Coord.x + sinf(a) * r, 0, gM->Coord.z + cosf(a) * r};
	p.y = Ground(p.x, p.z);
	return p;
}

static void Splash(const OGLPoint3D* where, float force, float scale)
{
	OGLPoint3D p = *where;
	MakeSparkExplosion(p.x, p.y, p.z, force, scale, PARTICLE_SObjType_GreenSpark, 0);
	MakePuff(&p, 40.0f * scale, PARTICLE_SObjType_GreenFumes, GL_SRC_ALPHA, GL_ONE, 1.4f);
}

static float ToOtto(void)
{
	return CalcDistance(gM->Coord.x, gM->Coord.z, gPlayerInfo.coord.x, gPlayerInfo.coord.z);
}

static float FeetHeight(void)
{
	const ObjNode* o = gPlayerInfo.objNode;
	return o->Coord.y + o->BottomOff - Ground(o->Coord.x, o->Coord.z);
}


#pragma mark - Wounds

static void StartDazed(void)
{
	SetMode(MODE_DAZED);
	gWounds = 0;
	gOpenGoal = 1;
	gM->CType |= CTYPE_AUTOTARGETWEAPON;
	PlayEffect_Parms3D(EFFECT_BRAINPAIN, &gM->Coord, NORMAL_CHANNEL_RATE * 3 / 5, 1.6f);
}

static void HurtIt(float damage)
{
	if (gMode >= MODE_BEATEN)
		return;
	gHealth -= damage;
	gWounds += damage;
	gFlash = 1;
	OGLPoint3D p = BodyPoint(0, EYE_Y, EYE_Z - 40);
	MakeSparkExplosion(p.x, p.y, p.z, 330, .9f, PARTICLE_SObjType_GreenSpark, 0);

	if (gHealth <= .01f)
	{
		gHealth = 0;
		gM->CType = 0;
		gShield = false;
		SetMode(gPhase == NUM_FINAL_PHASES - 1 ? MODE_DYING : MODE_BEATEN);
		ClearGorgoplasmThings();
		for (int i = 0; i < NUM_ARMS; i++)
			gArms[i].mode = ARM_WALK;
		Roar(.6f, 2.5f);
	}
}

static Boolean HurtByOtto(ObjNode* it, float damage)
{
	OGLPoint3D p = BodyPoint(0, 60, -90);
	(void) it;

	if (gMode != MODE_DAZED || gWounds >= kMostWounds[gPhase])
	{
		if (gMode > MODE_WAIT && gMode < MODE_BEATEN)			// its hide is too thick
		{
			PlayEffect_Parms3D(EFFECT_PLAYERCLANG, &p, NORMAL_CHANNEL_RATE * 2 / 3, .5f);
			MakeSparkExplosion(p.x, p.y, p.z, 200, .5f, PARTICLE_SObjType_WhiteSpark, 12);
		}
		return false;
	}
	HurtIt(SDL_min(damage, kMostWounds[gPhase] - gWounds));
	PlayEffect_Parms3D(EFFECT_PUNCHHIT, &p, NORMAL_CHANNEL_RATE * 3 / 4, 1);
	return false;
}

static Boolean ItHitByWeapon(ObjNode* weapon, ObjNode* it, OGLPoint3D* where, OGLVector3D* delta)
{
	(void) where;
	(void) delta;
	HurtByOtto(it, weapon ? weapon->Damage : 2.0f);
	return true;
}

static Boolean ItPunched(ObjNode* weapon, ObjNode* it, OGLPoint3D* where, OGLVector3D* delta)
{
	(void) weapon;
	(void) where;
	(void) delta;
	HurtByOtto(it, 1.0f);										// it takes courage
	return true;
}


#pragma mark - Puddles and globs

static void MakePuddle(float x, float z)
{
	int best = 0;
	for (int i = 0; i < MAX_PUDDLES; i++)
		if (gPuddles[i].life < gPuddles[best].life)
			best = i;
	gPuddles[best].x = x;
	gPuddles[best].z = z;
	gPuddles[best].life = PUDDLE_TIME;
}

void UpdateGorgoplasmThings(void)
{
	for (int i = 0; i < MAX_PUDDLES; i++)
	{
		if (gPuddles[i].life <= 0.0f)
			continue;
		gPuddles[i].life -= gFramesPerSecondFrac;
		float x = gPuddles[i].x, z = gPuddles[i].z;
		OGLColorRGBA c = kPlasmaGreen;
		c.a = ClampFloat(gPuddles[i].life, 0, 1) * (.75f + .15f * sinf(gClock * 9.0f + i));
		AddGlowRing(x, z, 50, 70, &c);
		if (OttoCanBeZapped() && CalcDistance(x, z, gPlayerInfo.coord.x, gPlayerInfo.coord.z) < 115.0f && FeetHeight() < 25.0f)
			ZapOtto(x, z, .07f, 450);
	}
}

static void MoveGlob(ObjNode* glob)								// thrown up, it falls where the ring is
{
	float fps = gFramesPerSecondFrac;

	glob->Timer += fps;
	GetObjectInfo(glob);
	gDelta.y -= 1700.0f * fps;
	gCoord.x += gDelta.x * fps;
	gCoord.y += gDelta.y * fps;
	gCoord.z += gDelta.z * fps;
	glob->Rot.x += fps * 7.0f;
	glob->Rot.y += fps * 4.0f;

	float x = glob->SpecialF[0], z = glob->SpecialF[1], t = ClampFloat(glob->Timer / glob->SpecialF[2], 0, 1);
	OGLColorRGBA c = kPlasmaGreen;
	c.a = .3f + .6f * t;
	AddGlowRing(x, z, 150.0f * (1.8f - .8f * t), 24, &c);

	if (gCoord.y < Ground(gCoord.x, gCoord.z) + 20.0f)
	{
		OGLPoint3D p = {gCoord.x, gCoord.y + 20.0f, gCoord.z};
		Splash(&p, 380, 1.1f);
		PlayEffect_Parms3D(EFFECT_TOMATOSPLAT, &p, NORMAL_CHANNEL_RATE * 2 / 3, 1.2f);
		if (CalcDistance(p.x, p.z, gPlayerInfo.coord.x, gPlayerInfo.coord.z) < 150.0f && FeetHeight() < 200.0f)
			ZapOtto(p.x, p.z, .11f, 600);
		MakePuddle(p.x, p.z);
		DeleteObject(glob);
		return;
	}
	UpdateObject(glob);
}

static ObjNode* MakePiece(int type, const OGLPoint3D* where, float scale, int slot, uint32_t flags, void (*moveCall)(ObjNode*))
{
	NewObjectDefinitionType def =
	{
		.group		= MODEL_GROUP_CLASSICS,
		.type		= type,
		.coord		= *where,
		.flags		= flags,
		.slot		= slot,
		.moveCall	= moveCall,
		.scale		= scale,
	};
	return MakeNewDisplayGroupObject(&def);
}

static void SpitGlob(float x, float z)
{
	OGLPoint3D from = BodyPoint(0, 40, -105);
	KeepInRome(gPhase, &x, &z, 60);
	float time = 1.25f, g = 1700;
	ObjNode* glob = MakePiece(MONSTER_ObjType_Plasma, &from, .8f, SLOT_OF_DUMB + 6, STATUS_BIT_NOLIGHTING, MoveGlob);
	glob->Delta = (OGLVector3D) {(x - from.x) / time, (Ground(x, z) - from.y) / time + g * time * .5f, (z - from.z) / time};
	glob->SpecialF[0] = x;
	glob->SpecialF[1] = z;
	glob->SpecialF[2] = time;
	glob->Kind = 77;
	PlayEffect_Parms3D(EFFECT_PITCHERPUKE, &from, NORMAL_CHANNEL_RATE * (4 + (MyRandomLong() & 1)) / 5, 1.1f);
	gSquash = -.10f;
}


#pragma mark - The little ones

static Boolean BurstSpawn(ObjNode* it, float damage)
{
	OGLPoint3D p = it->Coord;
	(void) damage;
	p.y += 40.0f;
	Splash(&p, 260, .8f);
	PlayEffect_Parms3D(EFFECT_TOMATOSPLAT, &p, NORMAL_CHANNEL_RATE * 3 / 2, .9f);
	if (gPlayerInfo.health < .45f || (MyRandomLong() & 1))		// they carry what Otto needs
		SpewAtoms(&p, 1, 0, 0, false);
	else
		SpewAtoms(&p, 0, 0, 1, false);
	DeleteObject(it);
	return true;
}

static Boolean SpawnHitByWeapon(ObjNode* weapon, ObjNode* it, OGLPoint3D* where, OGLVector3D* delta)
{
	(void) weapon;
	(void) where;
	(void) delta;
	BurstSpawn(it, 1);
	return true;
}

static void SpawnHitByJumpJet(ObjNode* it)		{ BurstSpawn(it, 1); }

static void MoveSpawn(ObjNode* it)
{
	float fps = gFramesPerSecondFrac;
	const OGLPoint3D* o = &gPlayerInfo.coord;

	GetObjectInfo(it);
	it->Timer -= fps;
	float ground = Ground(gCoord.x, gCoord.z);
	gDelta.y -= 2600.0f * fps;
	if (gCoord.y <= ground + 2.0f && gDelta.y <= 0.0f)			// a hop after the other
	{
		gCoord.y = ground;
		gDelta = (OGLVector3D) {0, 0, 0};
		if (it->Timer <= 0.0f)
		{
			float r = CalcYAngleFromPointToPoint(0, gCoord.x, gCoord.z, o->x, o->z) + RandomFloat2() * .5f, speed = 330.0f + 50.0f * gPhase;
			gDelta = (OGLVector3D) {-sinf(r) * speed, 760, -cosf(r) * speed};
			it->Timer = .75f + RandomFloat() * .3f;
			PlayEffect_Parms3D(EFFECT_TOMATOJUMP, &gCoord, NORMAL_CHANNEL_RATE * 3 / 2, .5f);
		}
	}
	gCoord.x += gDelta.x * fps;
	gCoord.y = SDL_max(gCoord.y + gDelta.y * fps, ground);
	gCoord.z += gDelta.z * fps;
	KeepInRome(gPhase, &gCoord.x, &gCoord.z, 60);
	TurnObjectTowardTarget(it, &gCoord, o->x, o->z, 5, false);
	float q = ClampFloat(gDelta.y / 3000.0f, -.2f, .2f);
	it->Scale = (OGLVector3D) {1.7f * (1 - q), 1.7f * (1 + q), 1.7f * (1 - q)};
	UpdateObject(it);

	if (CalcDistance(it->Coord.x, it->Coord.z, o->x, o->z) < 95.0f && fabsf(it->Coord.y + 50.0f - o->y) < 130.0f
		&& (IsBubbleOn() || ZapOtto(it->Coord.x, it->Coord.z, .07f, 450)))
		BurstSpawn(it, 1);
}

static int CountSpawn(void)
{
	int n = 0;
	for (ObjNode* o = gFirstNodePtr; o; o = o->NextNode)
		if (o->MoveCall == MoveSpawn && o->CType != INVALID_NODE_FLAG)
			n++;
	return n;
}

static void ThrowSpawn(float side)
{
	OGLPoint3D from = BodyPoint(side * 40, 45, -100);
	float r = gM->Rot.y - side * .8f;
	if (CountSpawn() >= MAX_SPAWN)
		return;
	ObjNode* it = MakePiece(MONSTER_ObjType_Spawn, &from, 1.7f, ENEMY_SLOT, gAutoFadeStatusBits, MoveSpawn);
	it->Delta = (OGLVector3D) {-sinf(r) * 520, 800, -cosf(r) * 520};
	it->Kind = 77;
	it->CType = CTYPE_MISC | CTYPE_AUTOTARGETWEAPON | CTYPE_AUTOTARGETJUMP;
	it->CBits = CBITS_TOUCHABLE;
	SetObjectCollisionBounds(it, 115, 0, -60, 60, 60, -60);
	it->WeaponAutoTargetOff.y = 55;
	for (int i = 0; i < NUM_WEAPON_TYPES; i++)
		it->HitByWeaponHandler[i] = SpawnHitByWeapon;
	it->HitByJumpJetHandler = SpawnHitByJumpJet;
	it->HurtCallback = BurstSpawn;
	AttachShadowToObject(it, SHADOW_TYPE_CIRCULAR, 5, 5, false);
	PlayEffect_Parms3D(EFFECT_MANTISSPIT, &from, NORMAL_CHANNEL_RATE * 5 / 4, 1);
	gSquash = -.12f;
}


#pragma mark - The ball of plasma

#define	Rally				Special[0]
#define	Returned			Flag[0]

static void BurstBall(void)
{
	OGLPoint3D p = gBall->Coord;
	Splash(&p, 420, 1.2f);
	PlayEffect_Parms3D(EFFECT_FLAREEXPLODE, &p, NORMAL_CHANNEL_RATE * 4 / 5, 1.2f);
	DeleteObject(gBall);
	gBall = nil;
}

static void HitBallBack(void)
{
	if (!gBall || gBall->Returned)
		return;
	gBall->Returned = true;
	gBall->Speed3D *= 1.7f;
	gBall->Timer = 0;
	OGLPoint3D p = gBall->Coord;
	MakeSparkExplosion(p.x, p.y, p.z, 300, .9f, PARTICLE_SObjType_WhiteSpark, 0);
	PlayEffect_Parms3D(EFFECT_BUMPERBUBBLE, &p, NORMAL_CHANNEL_RATE * 3 / 2, 1.3f);
	PlayEffect_Parms3D(EFFECT_PUNCHHIT, &p, NORMAL_CHANNEL_RATE * 5 / 4, 1.3f);
	Rumble(.4f, 120);
}

static Boolean BallHit(ObjNode* weapon, ObjNode* ball, OGLPoint3D* where, OGLVector3D* delta)
{
	(void) weapon;
	(void) ball;
	(void) where;
	(void) delta;
	HitBallBack();
	return true;
}

static int NeededRallies(void)									// the more it has been hurt, the more it answers
{
	float h = GetGorgoplasmHealth();
	return h > .6f ? 0 : h > .3f ? 1 : 2;
}

static void MoveBall(ObjNode* ball)
{
	float fps = gFramesPerSecondFrac;
	OGLPoint3D goal = ball->Returned ? BodyPoint(0, 80, -60) : gPlayerInfo.coord;

	ball->Timer += fps;
	GetObjectInfo(ball);
	OGLVector3D v = {goal.x - gCoord.x, goal.y - gCoord.y, goal.z - gCoord.z};
	float d = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
	OGLVector3D_Normalize(&v, &v);
	float k = SDL_min(fps * (ball->Returned ? 12.0f : d > 420.0f ? 2.2f : .5f), 1.0f), speed = ball->Speed3D;
	gDelta.x += (v.x * speed - gDelta.x) * k;
	gDelta.y += (v.y * speed - gDelta.y) * k;
	gDelta.z += (v.z * speed - gDelta.z) * k;
	gCoord.x += gDelta.x * fps;
	gCoord.y = SDL_max(gCoord.y + gDelta.y * fps, Ground(gCoord.x, gCoord.z) + 75.0f);
	gCoord.z += gDelta.z * fps;
	ball->Rot.x += fps * 6.0f;
	ball->Rot.y += fps * 5.0f;
	float s = 1.35f + .08f * sinf(gClock * 16.0f);
	ball->Scale = (OGLVector3D) {s, s, s};
	UpdateObject(ball);
	ball->Speed3D = speed;

	OGLColorRGBA c = kPlasmaGreen;
	c.a = .7f;
	AddGlowRing(gCoord.x, gCoord.z, 30, 70, &c);
	for (int i = 0; i < 3; i++)
	{
		OGLPoint3D p = {ball->Coord.x + RandomFloat2() * 120.0f, ball->Coord.y + RandomFloat2() * 120.0f, ball->Coord.z + RandomFloat2() * 120.0f};
		AddBolt(&ball->Coord, &p, 16, &kPlasmaGreen);
	}

	if (ball->Returned)
	{
		if (d > 150.0f * gScale * .7f)
			return;
		if (ball->Rally < NeededRallies())						// it sends the ball back again
		{
			ball->Rally++;
			ball->Returned = false;
			ball->Speed3D = 760.0f + 130.0f * ball->Rally;
			ball->Delta = (OGLVector3D) {v.x * -ball->Speed3D, 0, v.z * -ball->Speed3D};
			ball->Timer = 0;
			gArms[ball->Rally & 1 ? 0 : NUM_ARMS - 1].foot = ball->Coord;
			PlayEffect_Parms3D(EFFECT_BUMPERBUBBLE, &ball->Coord, NORMAL_CHANNEL_RATE, 1.5f);
			Roar(1.2f, 1.2f);
			gSquash = .10f;
			return;
		}
		BurstBall();
		Rumble(.6f, 300);
		HurtIt(1.0f);
		if (gMode < MODE_BEATEN)
			StartDazed();
		return;
	}

	const ObjNode* o = gPlayerInfo.objNode;						// a punch is enough, it need not be exact
	float front = -(sinf(o->Rot.y) * (gCoord.x - o->Coord.x) + cosf(o->Rot.y) * (gCoord.z - o->Coord.z));
	if (o->Skeleton->AnimNum == PLAYER_ANIM_PUNCH && d < 290.0f && front > .3f * d)
	{
		HitBallBack();
		return;
	}

	if (d < 105.0f && (IsBubbleOn() || ZapOtto(ball->Coord.x, ball->Coord.z, .14f, 700)))
		BurstBall();
	else if (ball->Timer > 7.0f || (ball->Timer > .5f && d > 420.0f && OGLVector3D_Dot(&v, &ball->Delta) < -100.0f))	// it has gone past him
		BurstBall();
}

static void ServeBall(void)
{
	OGLPoint3D from = BodyPoint(0, 45, -115);
	gBall = MakePiece(MONSTER_ObjType_Plasma, &from, 1.35f, PLAYER_SLOT + 20, STATUS_BIT_NOLIGHTING | STATUS_BIT_DONTCULL, MoveBall);
	gBall->Speed3D = 700.0f;
	gBall->Kind = 77;
	gBall->Delta = (OGLVector3D) {-sinf(gM->Rot.y) * 700, 60, -cosf(gM->Rot.y) * 700};
	gBall->CType = CTYPE_MISC | CTYPE_AUTOTARGETWEAPON;
	gBall->CBits = CBITS_TOUCHABLE;
	SetObjectCollisionBounds(gBall, 95, -110, -95, 95, 95, -95);
	for (int i = 0; i < NUM_WEAPON_TYPES; i++)
		gBall->HitByWeaponHandler[i] = BallHit;
	AttachShadowToObject(gBall, SHADOW_TYPE_CIRCULAR, 6, 6, false);
	PlayEffect_Parms3D(EFFECT_BRAINBOSSSHOOT, &from, NORMAL_CHANNEL_RATE * 4 / 5, 1.6f);
	gSquash = -.14f;
}


#pragma mark - Cars

static void BlowCar(ObjNode* car)
{
	OGLPoint3D p = {car->Coord.x, car->Coord.y + 60.0f, car->Coord.z};
	MakeSparkExplosion(p.x, p.y, p.z, 520, 1.3f, PARTICLE_SObjType_WhiteSpark2, 0);
	MakePuff(&p, 70, PARTICLE_SObjType_Fire, GL_SRC_ALPHA, GL_ONE, 1.2f);
	MakePuff(&p, 90, PARTICLE_SObjType_BlackSmoke, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, .7f);
	PlayEffect_Parms3D(EFFECT_FLAREEXPLODE, &p, NORMAL_CHANNEL_RATE / 2, 1.6f);
	ExplodeGeometry(car, 500, SHARD_MODE_BOUNCE | SHARD_MODE_FROMORIGIN, 1, .8f);
	if (CalcDistance(p.x, p.z, gPlayerInfo.coord.x, gPlayerInfo.coord.z) < 240.0f)
		ZapOtto(p.x, p.z, .10f, 700);
	DeleteObject(car);
}

static void MoveCar(ObjNode* car)
{
	float fps = gFramesPerSecondFrac;

	if (car == gCar)											// still in its grip
	{
		car->Coord = gArms[0].foot;
		car->Rot.x = .4f * sinf(gClock * 9.0f);
		UpdateObjectTransforms(car);
		return;
	}
	car->Timer += fps;
	GetObjectInfo(car);
	float ground = Ground(gCoord.x, gCoord.z) + 4.0f;
	gDelta.y -= 1900.0f * fps;
	gCoord.x += gDelta.x * fps;
	gCoord.y += gDelta.y * fps;
	gCoord.z += gDelta.z * fps;
	if (!car->Flag[0])
	{
		float t = ClampFloat(car->Timer / car->SpecialF[2], 0, 1);
		OGLColorRGBA c = kAlarmRed;
		c.a = .3f + .6f * t;
		AddGlowRing(car->SpecialF[0], car->SpecialF[1], 190.0f * (1.7f - .7f * t), 26, &c);
	}
	if (gCoord.y < ground)										// then it slides towards him
	{
		gCoord.y = ground;
		if (!car->Flag[0])
		{
			car->Flag[0] = true;
			car->Timer = 0;
			Rumble(.5f, 200);
			PlayEffect_Parms3D(EFFECT_METALGATECRASH, &gCoord, NORMAL_CHANNEL_RATE * 4 / 5, 1.6f);
			gDelta.x *= .8f;
			gDelta.z *= .8f;
		}
		gDelta.y *= -.3f;
		MakeSparkExplosion(gCoord.x, gCoord.y + 10.0f, gCoord.z, 160, .4f, PARTICLE_SObjType_WhiteSpark, 4);
	}
	car->Rot.y += fps * 4.5f;
	car->Rot.x = car->Flag[0] ? 0 : car->Rot.x + fps * 4.0f;
	UpdateObject(car);

	if (CalcDistance(gCoord.x, gCoord.z, gPlayerInfo.coord.x, gPlayerInfo.coord.z) < 165.0f && FeetHeight() < gCoord.y - ground + 150.0f)
	{
		ZapOtto(gCoord.x, gCoord.z, .14f, 800);
		BlowCar(car);
	}
	else if ((car->Flag[0] && car->Timer > 1.1f) || !IsInRome(gPhase, gCoord.x, gCoord.z, 40) || car->Timer > 4.0f)
		BlowCar(car);
}

static void GrabCar(void)
{
	NewObjectDefinitionType def =
	{
		.group		= MODEL_GROUP_LEVELSPECIFIC,
		.type		= ROME_ObjType_Car,
		.coord		= gArms[0].foot,
		.slot		= PLAYER_SLOT + 21,
		.moveCall	= MoveCar,
		.scale		= 1.35f,
	};
	gCar = MakeNewDisplayGroupObject(&def);
	gCar->Kind = 77;
	PlayEffect_Parms3D(EFFECT_METALGATEHIT, &gCar->Coord, NORMAL_CHANNEL_RATE * 3 / 4, 1.3f);
}

static void ThrowCar(void)
{
	const ObjNode* o = gPlayerInfo.objNode;
	ObjNode* car = gCar;
	float time = 1.05f, x = o->Coord.x + o->Delta.x * .55f, z = o->Coord.z + o->Delta.z * .55f;

	if (!car)
		return;
	KeepInRome(gPhase, &x, &z, 120);
	car->Delta = (OGLVector3D) {(x - car->Coord.x) / time, (Ground(x, z) - car->Coord.y) / time + 1900.0f * time * .5f, (z - car->Coord.z) / time};
	car->SpecialF[0] = x;
	car->SpecialF[1] = z;
	car->SpecialF[2] = time;
	car->Timer = 0;
	AttachShadowToObject(car, SHADOW_TYPE_CIRCULAR, 9, 9, false);
	gCar = nil;
	PlayEffect_Parms3D(EFFECT_THROWNSWOOSH, &car->Coord, NORMAL_CHANNEL_RATE * 2 / 3, 1.8f);
}


#pragma mark - Roots

static void RootDies(int i)
{
	ObjNode* bulb = gRoots[i].bulb;
	OGLPoint3D p = bulb->Coord;

	Splash(&p, 600, 1.6f);
	PlayEffect_Parms3D(EFFECT_PITCHERBOOM, &p, NORMAL_CHANNEL_RATE, 1.6f);
	SpewAtoms(&p, 1, 0, 1, false);
	DeleteObject(bulb);
	gRoots[i].bulb = nil;
	gRoots[i].goal = 0;
	Roar(1.3f, 1.0f);

	for (int j = 0; j < NUM_ROOTS; j++)
		if (gRoots[j].bulb)
			return;
	gRootsUp = gShield = false;									// nothing feeds it any more
	Rumble(.8f, 400);
	p = BodyPoint(0, 90, 0);
	MakeSparkExplosion(p.x, p.y, p.z, 1000, 1.7f, PARTICLE_SObjType_GreenSpark, 0);
	PlayEffect_Parms(EFFECT_SHATTER, FULL_CHANNEL_VOLUME, FULL_CHANNEL_VOLUME, NORMAL_CHANNEL_RATE * 2 / 3);
	gRound++;
	gAttack = 0;
	for (int a = 0; a < NUM_ARMS; a++)
		gArms[a].mode = ARM_WALK;
	if (gRound <= 2)											// the first two times it faints at once, then it goes mad
		StartDazed();
	else
	{
		SetMode(MODE_STALK);
		gPause = .5f;
	}
}

static Boolean HurtBulb(ObjNode* bulb, float damage)
{
	if (gRoots[bulb->Special[1]].rise < .8f)
		return false;
	bulb->Health -= damage;
	bulb->SpecialF[3] = 1;
	MakeSparkExplosion(bulb->Coord.x, bulb->Coord.y, bulb->Coord.z, 260, .7f, PARTICLE_SObjType_GreenSpark, 20);
	PlayEffect_Parms3D(EFFECT_TOMATOSPLAT, &bulb->Coord, NORMAL_CHANNEL_RATE * 5 / 4, .8f);
	if (bulb->Health <= .01f)
		RootDies(bulb->Special[1]);
	return true;
}

static Boolean BulbHitByWeapon(ObjNode* weapon, ObjNode* bulb, OGLPoint3D* where, OGLVector3D* delta)
{
	(void) where;
	(void) delta;
	HurtBulb(bulb, weapon ? weapon->Damage : 2.0f);
	return true;
}

static Boolean BulbPunched(ObjNode* weapon, ObjNode* bulb, OGLPoint3D* where, OGLVector3D* delta)
{
	(void) weapon;
	(void) where;
	(void) delta;
	HurtBulb(bulb, .75f);
	return true;
}

static void MoveBulb(ObjNode* bulb)
{
	int i = bulb->Special[1];
	float up = gRoots[i].rise;

	bulb->SpecialF[3] = SDL_max(bulb->SpecialF[3] - gFramesPerSecondFrac * 4.0f, 0);
	bulb->Coord.x = gRoots[i].x + 26.0f * sinf(gClock * 1.7f + i) * up;
	bulb->Coord.z = gRoots[i].z + 26.0f * cosf(gClock * 1.3f + i) * up;
	bulb->Coord.y = Ground(gRoots[i].x, gRoots[i].z) - 60.0f + 210.0f * up;
	float s = (1.25f + .1f * sinf(gClock * 7.0f + i)) * (1.0f + .35f * bulb->SpecialF[3]) * SDL_max(up, .05f);
	bulb->Scale = (OGLVector3D) {s, s, s};
	bulb->Rot.y += gFramesPerSecondFrac;
	bulb->ColorFilter = (OGLColorRGBA) {1, 1.0f - .6f * bulb->SpecialF[3], 1.0f - .6f * bulb->SpecialF[3], 1};
	UpdateObjectTransforms(bulb);
	CalcObjectBoxFromNode(bulb);

	if (up > .8f)												// what it feeds
	{
		OGLPoint3D p = BodyPoint(0, 100, 0);
		float d = CalcDistance(p.x, p.z, bulb->Coord.x, bulb->Coord.z), k = SHIELD_RADIUS / SDL_max(d, 1.0f);
		p.x += (bulb->Coord.x - p.x) * k;
		p.z += (bulb->Coord.z - p.z) * k;
		AddBolt(&bulb->Coord, &p, 34, &kPlasmaGreen);
		OGLColorRGBA c = kPlasmaGreen;
		c.a = .5f;
		AddGlowRing(gRoots[i].x, gRoots[i].z, 95, 40, &c);
	}
}

static void GrowRoots(void)
{
	gRootsUp = gShield = true;
	for (int i = 0; i < NUM_ROOTS; i++)
	{
		float a = PI / 4 + i * PI / 2 + gRound * .5f;
		gRoots[i].x = PIAZZA_X + sinf(a) * ROOT_RADIUS;
		gRoots[i].z = PIAZZA_Z + cosf(a) * ROOT_RADIUS;
		gRoots[i].rise = 0;
		gRoots[i].goal = 1;
		OGLPoint3D p = {gRoots[i].x, Ground(gRoots[i].x, gRoots[i].z), gRoots[i].z};
		ObjNode* b = gRoots[i].bulb = MakePiece(MONSTER_ObjType_Plasma, &p, 1, PLAYER_SLOT + 22, STATUS_BIT_NOLIGHTING, MoveBulb);
		b->Health = ROOT_HEALTH + .3f * gRound;
		b->Special[1] = i;
		b->CType = CTYPE_MISC | CTYPE_AUTOTARGETWEAPON;
		b->CBits = CBITS_ALLSOLID;
		SetObjectCollisionBounds(b, 70, -200, -65, 65, 65, -65);
		for (int j = 0; j < NUM_WEAPON_TYPES; j++)
			b->HitByWeaponHandler[j] = BulbHitByWeapon;
		b->HitByWeaponHandler[WEAPON_TYPE_FIST] = BulbPunched;
		Splash(&p, 420, 1.0f);
	}
	gM->CType &= ~CTYPE_AUTOTARGETWEAPON;
	Roar(.8f, 1.8f);
	Rumble(.5f, 500);
}


#pragma mark - Everything away

void ClearGorgoplasmThings(void)
{
	for (ObjNode *o = gFirstNodePtr, *next; o; o = next)
	{
		next = o->NextNode;
		if (o->CType != INVALID_NODE_FLAG && (o->MoveCall == MoveGlob || o->MoveCall == MoveSpawn || o->MoveCall == MoveBall || o->MoveCall == MoveCar || o->MoveCall == MoveBulb))
			DeleteObject(o);
	}
	gBall = gCar = nil;
	gShield = gRootsUp = false;
	for (int i = 0; i < NUM_ROOTS; i++)
	{
		gRoots[i].bulb = nil;
		gRoots[i].goal = 0;
	}
	SDL_memset(gPuddles, 0, sizeof(gPuddles));
}


#pragma mark - Attacks

static void NextAttack(void)
{
	if (gPhase == 3 && !gShield && !gRootsUp && gRound == 0)
	{
		GrowRoots();
		gPause = 1.6f;
		return;
	}
	int which = gShield ? kShieldAttacks[SDL_min(gRound, 3)][gAttack % 3] : kAttacks[gPhase][gAttack % MAX_ATTACKS];
	gAttack++;
	SetMode(which);
	switch (which)
	{
		case MODE_SLAM:
			PlayEffect_Parms3D(EFFECT_LIZARDINHALE, &gM->Coord, NORMAL_CHANNEL_RATE * 3 / 4, 1.5f);
			break;
		case MODE_AIM:
			gCharges = GetGorgoplasmHealth() < .55f ? 2 : 1;
			break;
		case MODE_SPIN:
			gSpinAngle = CalcYAngleFromPointToPoint(0, gM->Coord.x, gM->Coord.z, gPlayerInfo.coord.x, gPlayerInfo.coord.z) + PI / 2;
			gSpinSpeed = (MyRandomLong() & 1) ? 1 : -1;
			break;
	}
}

static void EndAttack(void)
{
	static const float kRest[NUM_FINAL_PHASES] = {1.1f, .9f, .9f, .8f};
	SetMode(MODE_STALK);
	gPause = kRest[gPhase] * (.6f + .5f * GetGorgoplasmHealth()) + RandomFloat() * .4f;
}

static void MoveSlam(void)
{
	const float raise = .85f, fall = .13f;
	const ObjNode* o = gPlayerInfo.objNode;

	if (gT < raise - .3f)										// it chooses where, then it can't change
	{
		float r = CalcYAngleFromPointToPoint(0, gCoord.x, gCoord.z, o->Coord.x, o->Coord.z), c = cosf(r), s = sinf(r);
		gSlam[0] = o->Coord;
		gSlam[1] = (OGLPoint3D) {o->Coord.x + o->Delta.x * .5f + c * 170.0f, 0, o->Coord.z + o->Delta.z * .5f - s * 170.0f};
		for (int i = 0; i < 2; i++)
		{
			float d = CalcDistance(gCoord.x, gCoord.z, gSlam[i].x, gSlam[i].z), most = 330.0f * gScale;
			if (d > most)
			{
				gSlam[i].x = gCoord.x + (gSlam[i].x - gCoord.x) / d * most;
				gSlam[i].z = gCoord.z + (gSlam[i].z - gCoord.z) / d * most;
			}
			gSlam[i].y = Ground(gSlam[i].x, gSlam[i].z);
		}
	}
	for (int i = 0; i < 2; i++)
	{
		int arm = i ? NUM_ARMS - 1 : 0;
		if (gDone)
			continue;
		gArms[arm].mode = ARM_HELD;
		float a = ArmAngle(arm), k = ClampFloat((gT - raise) / fall, 0, 1), up = ClampFloat(gT / .5f, 0, 1);
		OGLPoint3D high = {gCoord.x + sinf(a) * 150.0f * gScale, gCoord.y + 330.0f * gScale * up, gCoord.z + cosf(a) * 150.0f * gScale};
		gArms[arm].foot = (OGLPoint3D) {high.x + (gSlam[i].x - high.x) * k, high.y + (gSlam[i].y - high.y) * k, high.z + (gSlam[i].z - high.z) * k};
		OGLColorRGBA c = kAlarmRed;
		c.a = .3f + .6f * up;
		AddGlowRing(gSlam[i].x, gSlam[i].z, 180.0f * (1.7f - .7f * ClampFloat(gT / raise, 0, 1)), 26, &c);
	}
	gPitchGoal = gT < raise ? .16f : -.2f;
	if (gT < raise + fall || gDone)
	{
		if (gDone && gT > raise + fall + .5f)
		{
			if (gPhase == 0 || (gPhase == 3 && !gShield))
			{
				PlayEffect_Parms3D(EFFECT_BADSELECT, &gM->Coord, NORMAL_CHANNEL_RATE / 2, .8f);
				StartDazed();									// they won't come out
			}
			else
				EndAttack();
		}
		return;
	}
	gDone = 1;
	Rumble(.8f, 300);
	for (int i = 0; i < 2; i++)
	{
		int arm = i ? NUM_ARMS - 1 : 0;
		gArms[arm].mode = ARM_STUCK;
		gArms[arm].foot = gSlam[i];
		gArms[arm].foot.y -= 30.0f;
		OGLPoint3D p = gSlam[i];
		p.y += 20;
		MakePuff(&p, 60, PARTICLE_SObjType_GreySmoke, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, .9f);
		MakeSparkExplosion(p.x, p.y, p.z, 420, 1, PARTICLE_SObjType_WhiteSpark3, 0);
		PlayEffect_Parms3D(EFFECT_GIANTFOOTSTEP, &p, NORMAL_CHANNEL_RATE * 3 / 4, 2.5f);
		if (CalcDistance(p.x, p.z, gPlayerInfo.coord.x, gPlayerInfo.coord.z) < 185.0f && FeetHeight() < 260.0f)
			ZapOtto(p.x, p.z, .15f, 800);
	}
	MakeShockRing((gSlam[0].x + gSlam[1].x) * .5f, (gSlam[0].z + gSlam[1].z) * .5f, 1250, 640.0f + 40.0f * gPhase, .10f, &kPlasmaGreen);
}

static void MoveSpit(void)
{
	int many = 3 + gPhase + (GetGorgoplasmHealth() < .5f ? 2 : 0);
	const ObjNode* o = gPlayerInfo.objNode;

	gPitchGoal = .22f;
	if (gT < .5f)
		return;
	if (gDone < many)
	{
		if (gT > .5f + gDone * .38f)
		{
			float ahead = gDone % 3 == 0 ? 0 : .9f, spread = gDone % 3 == 2 ? 260 : 60;
			SpitGlob(o->Coord.x + o->Delta.x * ahead + RandomFloat2() * spread, o->Coord.z + o->Delta.z * ahead + RandomFloat2() * spread);
			gDone++;
		}
	}
	else if (gT > .5f + many * .38f + .5f)
		EndAttack();
}

static void MoveAim(void)										// it paws the ground like a bull
{
	float warn = gCharges == 2 || gPhase == 3 ? .95f : 1.2f;
	const OGLPoint3D* o = &gPlayerInfo.coord;

	if (gT < warn - .25f)
		TurnObjectTowardTarget(gM, &gCoord, o->x, o->z, 3.2f, false);
	gPitchGoal = -.22f;
	gSquash = .05f * sinf(gT * 26.0f);
	if ((int) (gT * 4.0f) != (int) ((gT - gFramesPerSecondFrac) * 4.0f))
	{
		OGLPoint3D p = gArms[gDone++ & 1 ? 0 : NUM_ARMS - 1].foot;
		MakePuff(&p, 45, PARTICLE_SObjType_GreySmoke, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, 1.2f);
		PlayEffect_Parms3D(EFFECT_GIANTFOOTSTEP, &p, NORMAL_CHANNEL_RATE, 1.2f);
	}
	for (int i = 1; i < 13; i++)								// where it is going to run
	{
		float x = gCoord.x - sinf(gM->Rot.y) * i * 230.0f, z = gCoord.z - cosf(gM->Rot.y) * i * 230.0f;
		if (!IsInRome(gPhase, x, z, 100))
			break;
		OGLColorRGBA c = kAlarmRed;
		c.a = (.25f + .5f * gT / warn) * (.6f + .4f * sinf(gT * 20.0f - i));
		AddGlowRing(x, z, 70, 60, &c);
	}
	if (gT > warn)
	{
		SetMode(MODE_CHARGE);
		Roar(.9f, 2.0f);
	}
}

static void MoveCharge(void)
{
	float speed = CHARGE_SPEED * (gPhase == 3 ? 1.12f : 1.0f) * ClampFloat(gT * 5.0f, .2f, 1), margin = 100.0f * gScale;

	gPitchGoal = -.25f;
	gCoord.x -= sinf(gM->Rot.y) * speed * gFramesPerSecondFrac;
	gCoord.z -= cosf(gM->Rot.y) * speed * gFramesPerSecondFrac;
	if (ToOtto() < 125.0f * gScale && FeetHeight() < 130.0f * gScale)
		ZapOtto(gCoord.x, gCoord.z, .17f, 1100);
	if (gT < .12f || IsInRome(gPhase, gCoord.x, gCoord.z, margin))
		return;

	KeepInRome(gPhase, &gCoord.x, &gCoord.z, margin);			// crash!
	OGLPoint3D p = BodyPoint(0, 50, -100);
	Rumble(1, 500);
	MakeSparkExplosion(p.x, p.y, p.z, 700, 1.4f, PARTICLE_SObjType_WhiteSpark3, 0);
	MakePuff(&p, 110, PARTICLE_SObjType_GreySmoke, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, .8f);
	PlayEffect_Parms3D(EFFECT_WOODGATECRASH, &p, NORMAL_CHANNEL_RATE / 2, 2.5f);
	PlayEffect_Parms3D(EFFECT_METALGATECRASH, &p, NORMAL_CHANNEL_RATE * 2 / 3, 2.0f);
	gSquash = .28f;
	if (--gCharges > 0)											// it bounces and tries again
		SetMode(MODE_AIM);
	else
		StartDazed();
}

static void MoveSpin(float fps)
{
	const float warn = 1.0f, last = 5.2f;
	const ObjNode* o = gPlayerInfo.objNode;

	float k = ClampFloat((gT - warn) * 1.5f, 0, 1);
	gSpinAngle += gSpinSpeed * k * fps * (1.15f + .12f * gPhase + .1f * gRound);
	gM->Rot.y += gSpinSpeed * k * fps * (1.15f + .12f * gPhase + .1f * gRound);
	gSquash = .10f;
	for (int i = 0; i < 2; i++)
	{
		int arm = i ? 6 : 2;
		float a = gSpinAngle + i * PI, out = ClampFloat(gT / warn, .25f, 1) * (gPhase == 3 ? 1.35f : 1.0f);
		if (gT > last)
			out *= SDL_max(1.0f - (gT - last) * 2.0f, .2f);
		gArms[arm].mode = ARM_SWEEP;
		OGLPoint3D *f = &gArms[arm].foot, from = gCoord;
		*f = (OGLPoint3D) {gCoord.x + sinf(a) * SPIN_REACH * out, 0, gCoord.z + cosf(a) * SPIN_REACH * out};
		f->y = Ground(f->x, f->z) + 38.0f;
		if (gT < warn)
		{
			OGLColorRGBA c = kAlarmRed;
			c.a = .7f * gT;
			for (int j = 1; j < 8; j++)
				AddGlowRing(gCoord.x + sinf(a) * SPIN_REACH * j / 8, gCoord.z + cosf(a) * SPIN_REACH * j / 8, 30, 45, &c);
		}
		else if (OttoCanBeZapped() && DistanceToSegment(o->Coord.x, o->Coord.z, &from, f) < 75.0f && FeetHeight() < 72.0f)
			ZapOtto(o->Coord.x - cosf(a) * gSpinSpeed, o->Coord.z + sinf(a) * gSpinSpeed, .13f, 750);
	}
	if ((int) (gT * 2.5f) != (int) ((gT - fps) * 2.5f))
		PlayEffect_Parms3D(EFFECT_THROWNSWOOSH, &gM->Coord, NORMAL_CHANNEL_RATE / 2, 1.5f);
	if (gT > last + .4f)
	{
		gArms[2].mode = gArms[6].mode = ARM_WALK;
		EndAttack();
	}
}

static void MoveCall(void)
{
	int many = gPhase == 0 ? 2 : 3;
	gPitchGoal = .12f;
	if (gDone < many && gT > .5f + .35f * gDone)
	{
		ThrowSpawn(gDone == 0 ? -1 : gDone == 1 ? 1 : 0);
		gDone++;
	}
	if (gT > .5f + many * .35f + .4f)
		EndAttack();
}

static void MoveCarAttack(void)
{
	float a = ArmAngle(0), s = gScale;
	float k = ClampFloat((gT - .45f) / .5f, 0, 1);

	gArms[0].mode = ARM_HELD;
	gArms[0].foot = (OGLPoint3D) {gCoord.x + sinf(a) * (240.0f - 130.0f * k) * s, 0, gCoord.z + cosf(a) * (240.0f - 130.0f * k) * s};
	gArms[0].foot.y = Ground(gArms[0].foot.x, gArms[0].foot.z) + (10.0f + 260.0f * sinf(k * PI / 2)) * s * SDL_min(k * 3.0f, 1.0f);
	if (gDone == 0 && gT > .45f)
	{
		gDone = 1;
		GrabCar();
	}
	if (gDone == 1 && gT > 1.3f)
	{
		gDone = 2;
		ThrowCar();
		gSquash = .08f;
	}
	gPitchGoal = gT < 1.3f ? .15f : -.15f;
	if (gT > 1.6f)
	{
		gArms[0].mode = ARM_WALK;
		EndAttack();
	}
}

static void MoveStrikes(void)
{
	int many = 6 + 2 * gRound;
	gPitchGoal = .2f;
	gSquash = .03f * sinf(gT * 40.0f);
	if (gDone < many && gT > .4f + gDone * .3f)
	{
		const ObjNode* o = gPlayerInfo.objNode;
		float ahead = gDone % 2 ? .8f : 0, x = o->Coord.x + o->Delta.x * ahead, z = o->Coord.z + o->Delta.z * ahead;
		KeepInRome(gPhase, &x, &z, 100);
		MakeStrike(x, z, .95f, 175, .12f);
		gDone++;
	}
	if (gT > .4f + many * .3f + .6f)
		EndAttack();
}

static void StartLeap(float x, float z)
{
	gLeapFrom = gM->Coord;
	gLeapTo = (OGLPoint3D) {x, Ground(x, z), z};
	SetMode(MODE_LEAP);
	for (int i = 0; i < NUM_ARMS; i++)
		gArms[i].mode = ARM_AIR;
	PlayEffect_Parms3D(EFFECT_THROWNSWOOSH, &gM->Coord, NORMAL_CHANNEL_RATE / 2, 2);
	Roar(1.1f, 1.4f);
}

static void Land(void)
{
	OGLPoint3D p = {gCoord.x, gCoord.y + 30.0f, gCoord.z};
	Rumble(1, 400);
	MakePuff(&p, 120, PARTICLE_SObjType_GreySmoke, GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, .8f);
	MakeSparkExplosion(p.x, p.y, p.z, 600, 1.2f, PARTICLE_SObjType_WhiteSpark3, 0);
	PlayEffect_Parms3D(EFFECT_GIANTFOOTSTEP, &p, NORMAL_CHANNEL_RATE / 2, 3);
	gSquash = .30f;
	for (int i = 0; i < NUM_ARMS; i++)
	{
		gArms[i].mode = ARM_WALK;
		gArms[i].foot = RestFoot(i);
		gArms[i].step = 0;
	}
}

static void StayAhead(float fps)								// on the road it walks backwards, always before him
{
	float mine = WhereOnRoad(gCoord.x, gCoord.z), goal = SDL_min(WhereOnRoad(gPlayerInfo.coord.x, gPlayerInfo.coord.z) + 1450.0f, ROAD_LAST), x, z;
	if (goal > mine)
	{
		RoadToPiazza(SDL_min(mine + 500.0f, ROAD_LAST), &x, &z);
		float d = CalcDistance(gCoord.x, gCoord.z, x, z), speed = SDL_min((goal - mine) * 1.5f, kStalkSpeed[2]);
		if (d > 10.0f)
		{
			gCoord.x += (x - gCoord.x) / d * speed * fps;
			gCoord.z += (z - gCoord.z) / d * speed * fps;
		}
	}
}


#pragma mark - The end

static void Dying(float fps)
{
	float before = gT - fps;

	gOpenGoal = 1;
	gSquash = .10f * sinf(gT * 19.0f);
	gScaleGoal = kScale[3] * (1.0f + .09f * gT);				// it swells
	gM->Rot.y += fps * sinf(gT * 3.0f);
	for (int i = 0; i < NUM_ARMS; i++)
	{
		float a = ArmAngle(i), w = gT * 7.0f + i * 1.9f;
		gArms[i].mode = ARM_HELD;
		gArms[i].foot.x = gCoord.x + sinf(a + .3f * sinf(w)) * 190.0f * gScale;
		gArms[i].foot.z = gCoord.z + cosf(a + .3f * sinf(w)) * 190.0f * gScale;
		gArms[i].foot.y = Ground(gArms[i].foot.x, gArms[i].foot.z) + (90.0f + 90.0f * sinf(w * .8f)) * gScale * SDL_min(gT, 1.0f);
	}
	if ((int) (before * 6.0f) != (int) (gT * 6.0f))
	{
		OGLPoint3D p = BodyPoint(RandomFloat2() * 90, 30 + RandomFloat() * 150, RandomFloat2() * 90);
		Splash(&p, 520, 1.5f);
		PlayEffect_Parms3D(EFFECT_PITCHERBOOM, &p, NORMAL_CHANNEL_RATE * (3 + (MyRandomLong() & 1)) / 4, 1.3f);
		Rumble(.4f, 150);
	}
	if (gT < 4.2f)
		return;

	OGLPoint3D p = BodyPoint(0, 90, 0);
	MakeWhiteFlash();
	PlayEffect_Parms(EFFECT_BRAINBOSSDIE, FULL_CHANNEL_VOLUME * 2, FULL_CHANNEL_VOLUME * 2, NORMAL_CHANNEL_RATE * 3 / 4);
	PlayEffect_Parms(EFFECT_FLAREEXPLODE, FULL_CHANNEL_VOLUME * 2, FULL_CHANNEL_VOLUME * 2, NORMAL_CHANNEL_RATE / 2);
	Rumble(1, 2500);
	for (int i = 0; i < 3; i++)
		MakeSparkExplosion(p.x, p.y + i * 60.0f, p.z, 900.0f + i * 250.0f, 1.9f, i == 1 ? PARTICLE_SObjType_WhiteSpark : PARTICLE_SObjType_GreenSpark, 0);
	static const Byte kFlies[] = {PART_BODY, PART_BRAIN, PART_HELMET, PART_TANKS};
	for (int i = 0; i < (int) SDL_arraysize(kFlies); i++)
		ExplodeGeometry(gPart[kFlies[i]], 750, SHARD_MODE_BOUNCE | SHARD_MODE_FROMORIGIN, 2, .4f);
	SpewAtoms(&p, 2, 2, 4, false);
	SetMode(MODE_GONE);
}

static void HideIt(Boolean hide)
{
	for (int i = 0; i < NUM_PARTS; i++)
		if (hide)
			gPart[i]->StatusBits |= STATUS_BIT_HIDDEN;
		else
			gPart[i]->StatusBits &= ~STATUS_BIT_HIDDEN;
	if (gM->ShadowNode)
	{
		if (hide)
			gM->ShadowNode->StatusBits |= STATUS_BIT_HIDDEN;
		else
			gM->ShadowNode->StatusBits &= ~STATUS_BIT_HIDDEN;
	}
}


#pragma mark - Move

static void MoveArms(float fps)
{
	int stepping = 0;
	for (int i = 0; i < NUM_ARMS; i++)
		stepping += gArms[i].step > 0.0f;

	for (int i = 0; i < NUM_ARMS; i++)
	{
		OGLPoint3D rest = RestFoot(i), *f = &gArms[i].foot;
		float d = CalcDistance(f->x, f->z, rest.x, rest.z);

		switch (gArms[i].mode)
		{
			case ARM_WALK:
				if (gArms[i].step > 0.0f)						// the foot flies to its new place
				{
					gArms[i].step = SDL_max(gArms[i].step - fps * 4.2f, 0);
					float t = 1.0f - gArms[i].step;
					*f = (OGLPoint3D) {gArms[i].from.x + (gArms[i].to.x - gArms[i].from.x) * t, 0, gArms[i].from.z + (gArms[i].to.z - gArms[i].from.z) * t};
					f->y = Ground(f->x, f->z) + sinf(t * PI) * 62.0f * gScale + SDL_max(gArms[i].from.y - Ground(gArms[i].from.x, gArms[i].from.z), 0) * (1.0f - t);
					if (gArms[i].step == 0.0f && gMode > MODE_WAIT && (i & 1) == 0)
						PlayEffect_Parms3D(EFFECT_GIANTFOOTSTEP, f, NORMAL_CHANNEL_RATE * (5 + (i & 3)) / 5, .45f);
				}
				else if (d > 78.0f * gScale && (stepping < 4 || d > 200.0f * gScale))
				{
					gArms[i].step = 1;
					stepping++;
					gArms[i].from = *f;
					gArms[i].to = (OGLPoint3D) {rest.x + (rest.x - f->x) * .45f, 0, rest.z + (rest.z - f->z) * .45f};
				}
				break;

			case ARM_AIR:										// they hang behind
			{
				float a = ArmAngle(i) + .15f * sinf(gClock * 9.0f + i), k = SDL_min(fps * 14.0f, 1.0f);
				OGLPoint3D g = {gM->Coord.x + sinf(a) * 150.0f * gScale, gM->Coord.y - 95.0f * gScale, gM->Coord.z + cosf(a) * 150.0f * gScale};
				f->x += (g.x - f->x) * k;
				f->y += (g.y - f->y) * k;
				f->z += (g.z - f->z) * k;
				break;
			}
		}
	}
}

static void PlaceParts(float fps)
{
	float r = gM->Rot.y, s = gScale * (1.0f + gSquash), sy = gScale * (1.0f - gSquash), pulse = 1.0f + .025f * sinf(gClock * 5.0f);
	OGLColorRGBA paint = {1, 1.0f - .65f * gFlash, 1.0f - .65f * gFlash, 1};

	gOpen += (gOpenGoal - gOpen) * SDL_min(fps * 9.0f, 1.0f);
	for (int i = 0; i < NUM_PARTS; i++)
	{
		ObjNode* n = gPart[i];
		n->Rot = (OGLVector3D) {gPitch, r, 0};
		n->Scale = (OGLVector3D) {s, sy, s};
		n->ColorFilter = paint;
		switch (i)
		{
			case PART_BRAIN:
				n->Scale = (OGLVector3D) {s * pulse, sy, s * pulse};
				break;
			case PART_FLUID:
				n->ColorFilter = (OGLColorRGBA) {1, 1, 1, .9f};
				break;
			case PART_EYE:
			case PART_LIDTOP:
			case PART_LIDBOTTOM:
				n->Coord = BodyPoint(0, EYE_Y, EYE_Z);
				if (i == PART_EYE)
				{
					n->ColorFilter = (OGLColorRGBA) {1, 1, 1, 1};
					n->Rot.y += gMode == MODE_DAZED ? .5f * sinf(gClock * 11.0f) : .25f * sinf(gClock * .9f);
					n->Rot.x += gMode == MODE_DAZED ? .4f * cosf(gClock * 11.0f) : -.12f;
				}
				else
				{
					float blink = gMode != MODE_DAZED && sinf(gClock * 1.3f) > .985f ? 0 : gOpen;
					n->Rot.x += (i == PART_LIDTOP ? 1.15f : -.95f) * blink;
				}
				break;
		}
		if (i < PART_EYE || i == PART_GLASS)
			n->Coord = gM->Coord;
		UpdateObjectTransforms(n);
	}
}

static void MoveGorgoplasm(ObjNode* it)
{
	float fps = gFramesPerSecondFrac, k = SDL_min(fps * 6.0f, 1.0f);
	const OGLPoint3D* o = &gPlayerInfo.coord;
	Boolean fights = OttoIsPlaying();

	if (gMode == MODE_GONE)
		return;
	gClock += fps;
	gT += fps;
	GetObjectInfo(it);
	gSquash += (0 - gSquash) * SDL_min(fps * 7.0f, 1.0f);
	gPitch += (gPitchGoal - gPitch) * k;
	gPitchGoal = 0;
	gFlash = SDL_max(gFlash - fps * 4.0f, 0);
	gScale += (gScaleGoal - gScale) * SDL_min(fps * 3.0f, 1.0f);
	if (gMode != MODE_DAZED && gMode != MODE_DYING)
		gOpenGoal = gMode <= MODE_WAIT ? .75f : .28f;			// it peeps

	switch (gMode)
	{
		case MODE_SLEEP:
			gOpenGoal = 0;
			break;

		case MODE_WAKE:
			gScaleGoal = kScale[0];
			gPitchGoal = gT < 1.4f ? 0 : .28f;
			if (!gDone && gT > 1.4f)
			{
				gDone = 1;
				Roar(.7f, 3);
				Rumble(.7f, 900);
			}
			if (gDone)
				gSquash = .06f * sinf(gT * 45.0f) * ClampFloat(2.9f - gT, 0, 1);
			TurnObjectTowardTarget(it, &gCoord, o->x, o->z, 2, false);
			if (gT > 3.0f)
				SetMode(MODE_WAIT);
			break;

		case MODE_FALL:
		{
			float t = ClampFloat(gT / 1.0f, 0, 1), ground = Ground(gCoord.x, gCoord.z);
			gCoord.y = ground + 4200.0f * (1.0f - t * t);
			if (t >= 1.0f)
			{
				gCoord.y = it->Coord.y = ground;
				Land();
				Roar(.75f, 2.5f);
				SetMode(MODE_WAIT);
			}
			break;
		}

		case MODE_WAIT:
			TurnObjectTowardTarget(it, &gCoord, o->x, o->z, 2, false);
			break;

		case MODE_STALK:
		{
			if (!gShield)
				TurnObjectTowardTarget(it, &gCoord, o->x, o->z, 2.2f, false);
			float d = ToOtto(), reach = gPhase == 0 ? 640.0f : 700.0f;
			if (gPhase == 2)
				StayAhead(fps);
			else if (gShield)									// rooted in the middle of the square
			{
				float dx = PIAZZA_X - gCoord.x, dz = PIAZZA_Z - gCoord.z, dc = sqrtf(dx * dx + dz * dz), step = SDL_min(500.0f * fps, dc);
				if (dc > 1.0f)
				{
					gCoord.x += dx / dc * step;
					gCoord.z += dz / dc * step;
				}
				it->Rot.y += fps * .25f;
			}
			else if (d > reach && fights)
			{
				gCoord.x -= sinf(it->Rot.y) * kStalkSpeed[gPhase] * fps;
				gCoord.z -= cosf(it->Rot.y) * kStalkSpeed[gPhase] * fps;
				KeepInRome(gPhase, &gCoord.x, &gCoord.z, 105.0f * gScale);
			}
			gPause -= fps;
			if (gPause <= 0.0f && fights && (gPhase != 0 || d < 1500.0f))
				NextAttack();
			break;
		}

		case MODE_SLAM:
			if (!gDone)
				TurnObjectTowardTarget(it, &gCoord, o->x, o->z, 1.5f, false);
			MoveSlam();
			break;
		case MODE_SPIT:
			if (!gShield)
				TurnObjectTowardTarget(it, &gCoord, o->x, o->z, 2, false);
			MoveSpit();
			break;
		case MODE_AIM:		MoveAim();			break;
		case MODE_CHARGE:	MoveCharge();		break;
		case MODE_SPIN:		MoveSpin(fps);		break;
		case MODE_STRIKES:	MoveStrikes();		break;
		case MODE_CALL:		MoveCall();			break;

		case MODE_CAR:
			TurnObjectTowardTarget(it, &gCoord, o->x, o->z, 2, false);
			StayAhead(fps * .5f);
			MoveCarAttack();
			break;

		case MODE_TENNIS:
			TurnObjectTowardTarget(it, &gCoord, o->x, o->z, 3, false);
			gPitchGoal = gDone ? 0 : .3f;
			if (!gDone && gT > .7f)
			{
				gDone = 1;
				ServeBall();
			}
			if (gDone && !gBall)
				EndAttack();
			break;

		case MODE_DAZED:
		{
			gPitchGoal = -.14f + .05f * sinf(gClock * 9.0f);
			gSquash = .05f * sinf(gClock * 13.0f);
			for (int i = 0; i < 4; i++)							// it sees stars
			{
				float a = gClock * 4.0f + i * PI / 2;
				OGLPoint3D p = BodyPoint(sinf(a) * 105, 215, cosf(a) * 105), q = BodyPoint(sinf(a - .35f) * 105, 215, cosf(a - .35f) * 105);
				AddBolt(&q, &p, 20, &kBoltGold);
			}
			if (gT > kDazedTime[gPhase] || gWounds >= kMostWounds[gPhase])
			{
				SetMode(MODE_RECOVER);
				Roar(1, 1.8f);
			}
			break;
		}

		case MODE_RECOVER:
			gSquash = .05f * sinf(gT * 45.0f);
			gArms[0].mode = gArms[NUM_ARMS - 1].mode = ARM_WALK;
			if (gT > .45f && !gDone)							// it shakes him off
			{
				gDone = 1;
				MakeShockRing(gCoord.x, gCoord.z, 800.0f + 100.0f * gPhase, 800, .08f, &kPlasmaGreen);
				gM->CType &= ~CTYPE_AUTOTARGETWEAPON;
			}
			if (gT > .8f)
			{
				if (gPhase == 2)
				{
					float x, z;
					RoadToPiazza(SDL_min(SDL_max(WhereOnRoad(gCoord.x, gCoord.z), WhereOnRoad(o->x, o->z)) + 2300.0f, ROAD_LAST), &x, &z);
					StartLeap(x, z);
				}
				else if (gPhase == 3)
				{
					StartLeap(PIAZZA_X, PIAZZA_Z);
					gAttack = 0;
				}
				else
					EndAttack();
			}
			break;

		case MODE_LEAP:
		{
			float t = ClampFloat(gT / 1.0f, 0, 1);
			gCoord.x = gLeapFrom.x + (gLeapTo.x - gLeapFrom.x) * t;
			gCoord.z = gLeapFrom.z + (gLeapTo.z - gLeapFrom.z) * t;
			gCoord.y = gLeapFrom.y + (gLeapTo.y - gLeapFrom.y) * t + sinf(t * PI) * 800.0f;
			if (t >= 1.0f)
			{
				it->Coord = gCoord;
				Land();
				MakeShockRing(gCoord.x, gCoord.z, 1300, 760, .10f, &kPlasmaGreen);
				EndAttack();
				if (gPhase == 3)
				{
					GrowRoots();
					gPause = 1.4f;
				}
			}
			break;
		}

		case MODE_BEATEN:
			gSquash = .08f * sinf(gT * 30.0f);
			gPitchGoal = .25f;
			gOpenGoal = 1;
			if (gT > 1.5f)
			{
				static const float kWhere[3][2] = {{2250, 1450}, {1500, 800}, {742, 232}};
				gLeapFrom = it->Coord;
				gLeapTo = (OGLPoint3D) {kWhere[gPhase][0] * MAP2UNIT_VALUE, 0, kWhere[gPhase][1] * MAP2UNIT_VALUE};
				SetMode(MODE_FLEE);
				Land();
				for (int i = 0; i < NUM_ARMS; i++)
					gArms[i].mode = ARM_AIR;
				PlayEffect_Parms3D(EFFECT_THROWNSWOOSH, &it->Coord, NORMAL_CHANNEL_RATE / 3, 3);
			}
			break;

		case MODE_FLEE:											// one enormous leap over the roofs
		{
			float dx = gLeapTo.x - gLeapFrom.x, dz = gLeapTo.z - gLeapFrom.z, d = SDL_max(sqrtf(dx * dx + dz * dz), 1.0f);
			it->Rot.y = CalcYAngleFromPointToPoint(it->Rot.y, gLeapFrom.x, gLeapFrom.z, gLeapTo.x, gLeapTo.z);
			gCoord.x = gLeapFrom.x + dx / d * 2100.0f * gT;
			gCoord.z = gLeapFrom.z + dz / d * 2100.0f * gT;
			gCoord.y = gLeapFrom.y + 3300.0f * gT - 420.0f * gT * gT;
			if (gT > 3.6f)
			{
				SetMode(MODE_GONE);
				HideIt(true);
				return;
			}
			break;
		}

		case MODE_DYING:
			Dying(fps);
			if (gMode == MODE_GONE)
			{
				HideIt(true);
				return;
			}
			break;
	}

			/* IT STANDS ON ITS TENTACLES */

	if (gMode != MODE_FALL && gMode != MODE_LEAP && gMode != MODE_FLEE)
	{
		float lift = gMode == MODE_SLEEP ? 0 : gMode == MODE_DAZED ? 2.0f : 16.0f + 5.0f * sinf(gClock * 2.4f);
		gLift += (lift * gScale - gLift) * k;
		gCoord.y = Ground(gCoord.x, gCoord.z) + gLift;
		if (gMode >= MODE_STALK && gMode < MODE_BEATEN && gMode != MODE_CHARGE && gMode != MODE_DAZED && gMode != MODE_RECOVER && ToOtto() < 112.0f * gScale && FeetHeight() < 150.0f * gScale)
			ZapOtto(gCoord.x, gCoord.z, .11f, 850);
	}

	gShieldPower += ((gShield ? 1.0f : 0.0f) - gShieldPower) * SDL_min(fps * 5.0f, 1.0f);
	if (gShield && gMode != MODE_LEAP && ToOtto() < SHIELD_RADIUS + 40.0f)
		ZapOtto(gCoord.x, gCoord.z, .08f, 900);
	for (int i = 0; i < NUM_ROOTS; i++)
		gRoots[i].rise += (gRoots[i].goal - gRoots[i].rise) * SDL_min(fps * 3.5f, 1.0f);

	gGrowl -= fps;
	if (gGrowl < 0.0f && gMode > MODE_WAIT)
	{
		gGrowl = 3.5f + RandomFloat() * 3.0f;
		PlayEffect_Parms3D(EFFECT_LIZARDINHALE, &it->Coord, NORMAL_CHANNEL_RATE / 2, .8f);
	}

	UpdateObject(it);
	MoveArms(fps);
	PlaceParts(fps);
}


#pragma mark - Drawing

static void DrawTube(const OGLPoint3D* p, const float* radius, int n, const OGLVector3D* side)
{
	static OGLPoint3D	v[ARM_STEPS + TIP_STEPS + 1][ARM_SIDES + 1];
	static OGLVector3D	nr[ARM_STEPS + TIP_STEPS + 1][ARM_SIDES + 1];
	float along = 0;

	for (int i = 0; i < n; i++)
	{
		const OGLPoint3D *a = &p[SDL_max(i - 1, 0)], *b = &p[SDL_min(i + 1, n - 1)];
		OGLVector3D t = {b->x - a->x, b->y - a->y, b->z - a->z}, up;
		OGLVector3D_Normalize(&t, &t);
		OGLVector3D_Cross(side, &t, &up);
		OGLVector3D_Normalize(&up, &up);
		for (int j = 0; j <= ARM_SIDES; j++)
		{
			float q = PI2 * j / ARM_SIDES, c = cosf(q), s = sinf(q);
			nr[i][j] = (OGLVector3D) {up.x * c + side->x * s, up.y * c + side->y * s, up.z * c + side->z * s};
			v[i][j] = (OGLPoint3D) {p[i].x + nr[i][j].x * radius[i], p[i].y + nr[i][j].y * radius[i], p[i].z + nr[i][j].z * radius[i]};
		}
	}
	for (int i = 0; i + 1 < n; i++)
	{
		float next = along + .26f;
		glBegin(GL_TRIANGLE_STRIP);
		for (int j = 0; j <= ARM_SIDES; j++)
			for (int k = 0; k < 2; k++)
			{
				glNormal3f(nr[i + k][j].x, nr[i + k][j].y, nr[i + k][j].z);
				glTexCoord2f((float) j / ARM_SIDES, k ? next : along);
				glVertex3f(v[i + k][j].x, v[i + k][j].y, v[i + k][j].z);
			}
		glEnd();
		along = next;
	}
}

static void DrawArm(int i)
{
	OGLPoint3D p[ARM_STEPS + TIP_STEPS];
	float radius[ARM_STEPS + TIP_STEPS], a = ArmAngle(i), s = gScale;
	const OGLPoint3D* f = &gArms[i].foot;
	OGLPoint3D b = {gM->Coord.x + sinf(a) * 66.0f * s, gM->Coord.y + 42.0f * s * (1.0f - gSquash), gM->Coord.z + cosf(a) * 66.0f * s};
	OGLVector3D dir = {f->x - b.x, 0, f->z - b.z}, side;
	float flat = sqrtf(dir.x * dir.x + dir.z * dir.z), n = ARM_STEPS + TIP_STEPS;

	if (flat < 20.0f)
	{
		dir = (OGLVector3D) {sinf(a), 0, cosf(a)};
		flat = 1;
	}
	else
	{
		dir.x /= flat;
		dir.z /= flat;
	}
	side = (OGLVector3D) {-dir.z, 0, dir.x};
	Boolean sweep = gArms[i].mode == ARM_SWEEP;
	float up = SDL_max(f->y - b.y, 0);							// how much it is raised
	OGLPoint3D c1, c2;
	if (sweep)
	{
		c1 = (OGLPoint3D) {b.x + dir.x * flat * .2f, f->y + 60.0f, b.z + dir.z * flat * .2f};
		c2 = (OGLPoint3D) {b.x + dir.x * flat * .6f, f->y, b.z + dir.z * flat * .6f};
	}
	else
	{
		c1 = (OGLPoint3D) {b.x + sinf(a) * 80.0f * s, b.y + 62.0f * s + up * .35f, b.z + cosf(a) * 80.0f * s};
		c2 = (OGLPoint3D) {f->x - dir.x * (up > 0 ? 80.0f : 25.0f) * s, f->y + (up > 0 ? -20.0f : 48.0f) * s, f->z - dir.z * (up > 0 ? 80.0f : 25.0f) * s};
	}
	for (int j = 0; j < ARM_STEPS; j++)
	{
		float t = (float) j / (ARM_STEPS - 1), u = 1.0f - t, k0 = u * u * u, k1 = 3 * u * u * t, k2 = 3 * u * t * t, k3 = t * t * t;
		p[j] = (OGLPoint3D) {k0 * b.x + k1 * c1.x + k2 * c2.x + k3 * f->x, k0 * b.y + k1 * c1.y + k2 * c2.y + k3 * f->y, k0 * b.z + k1 * c1.z + k2 * c2.z + k3 * f->z};
		if (gArms[i].mode == ARM_STUCK)							// it pulls and pulls
		{
			float w = sinf(t * PI) * 9.0f * s * sinf(gClock * 24.0f + t * 9.0f);
			p[j].x += side.x * w;
			p[j].z += side.z * w;
		}
	}
	float curl = .5f * sinf(gClock * 2.3f + i * 1.7f), h = up > 0 ? .7f : .12f;
	for (int j = ARM_STEPS; j < ARM_STEPS + TIP_STEPS; j++)		// the tip never keeps still
	{
		float q = curl * (j - ARM_STEPS + 1) * .45f, c = cosf(q), z = sinf(q), l = 13.0f * s;
		p[j] = (OGLPoint3D) {p[j - 1].x + (dir.x * c + side.x * z) * l, p[j - 1].y + h * l * (gArms[i].mode == ARM_STUCK ? -2 : 1), p[j - 1].z + (dir.z * c + side.z * z) * l};
		h += .16f;
	}
	for (int j = 0; j < (int) n; j++)
		radius[j] = s * (2.5f + 24.0f * powf(1.0f - j / (n - 1), .75f));
	DrawTube(p, radius, (int) n, &side);
}

static void DrawRoot(int i)
{
	OGLPoint3D p[ARM_STEPS];
	float radius[ARM_STEPS], y = Ground(gRoots[i].x, gRoots[i].z);
	static const OGLVector3D side = {1, 0, 0};

	for (int j = 0; j < ARM_STEPS; j++)
	{
		float t = (float) j / (ARM_STEPS - 1);
		float bend = 40.0f * sinf(t * PI) * sinf(i * 2.0f + gClock);
		p[j] = (OGLPoint3D) {gRoots[i].x + 26.0f * sinf(gClock * 1.7f + i) * gRoots[i].rise * t + bend, y - 60.0f + 200.0f * gRoots[i].rise * t - 60.0f * (1.0f - gRoots[i].rise), gRoots[i].z + 26.0f * cosf(gClock * 1.3f + i) * gRoots[i].rise * t};
		radius[j] = (62.0f - 26.0f * t) * SDL_max(gRoots[i].rise, .02f);
	}
	DrawTube(p, radius, ARM_STEPS, &side);
}

static void DrawArms(ObjNode* theNode)
{
	(void) theNode;
	if (!gM || gMode == MODE_GONE)
		return;

	OGL_PushState();
	glDisable(GL_CULL_FACE);
	SetColor4f(1, 1, 1, 1);
	MO_DrawMaterial(gBG3DContainerList[MODEL_GROUP_CLASSICS]->materials[SKIN_MATERIAL]);
	SetColor4f(1, 1.0f - .65f * gFlash, 1.0f - .65f * gFlash, 1);
	for (int i = 0; i < NUM_ARMS; i++)
		DrawArm(i);
	for (int i = 0; i < NUM_ROOTS; i++)
		if (gRoots[i].rise > .03f)
			DrawRoot(i);
	SetColor4f(1, 1, 1, 1);
	OGL_PopState();
}

static void DrawShield(ObjNode* theNode)
{
	(void) theNode;
	if (!gM || gMode == MODE_GONE || gShieldPower < .02f)
		return;
	OGLPoint3D c = {gM->Coord.x, gM->Coord.y + SHIELD_Y, gM->Coord.z};
	DrawSoapBubble(&c, SHIELD_RADIUS * gShieldPower, gClock * .6f, gShieldPower);
}


#pragma mark -

/******************* INIT, START, START AGAIN *********************/

void InitGorgoplasm(void)
{
	gM = gBall = gCar = nil;
	gMode = MODE_GONE;
	gPhase = 0;
	gHealth = 0;
	gShield = gRootsUp = false;
	gShieldPower = 0;
	SDL_memset(gPart, 0, sizeof(gPart));
	SDL_memset(gArms, 0, sizeof(gArms));
	SDL_memset(gRoots, 0, sizeof(gRoots));
	SDL_memset(gPuddles, 0, sizeof(gPuddles));
}

ObjNode* MakeGorgoplasm(float x, float z)
{
	static const Byte kTypes[NUM_PARTS] =
	{
		MONSTER_ObjType_Body, MONSTER_ObjType_Brain, MONSTER_ObjType_Helmet, MONSTER_ObjType_Tanks, MONSTER_ObjType_Fluid,
		MONSTER_ObjType_Eye, MONSTER_ObjType_LidTop, MONSTER_ObjType_LidBottom, MONSTER_ObjType_Glass,
	};
	OGLPoint3D p = {x, Ground(x, z), z};

	gScale = gScaleGoal = .35f;
	gClock = gOpen = gOpenGoal = gPitch = gPitchGoal = gSquash = gFlash = gLift = 0;
	gGrowl = 4;
	for (int i = 0; i < NUM_PARTS; i++)
		gPart[i] = MakePiece(kTypes[i], &p, gScale, i == PART_GLASS ? WATER_SLOT - 3 : PLAYER_SLOT + 5 + i, STATUS_BIT_DONTCULL | (i == PART_FLUID ? STATUS_BIT_NOLIGHTING : 0), i ? nil : MoveGorgoplasm);
	gM = gPart[PART_BODY];
	gM->Rot.y = CalcYAngleFromPointToPoint(0, x, z, gPlayerInfo.coord.x, gPlayerInfo.coord.z);
	for (int i = 0; i < NUM_WEAPON_TYPES; i++)
		gM->HitByWeaponHandler[i] = ItHitByWeapon;
	gM->HitByWeaponHandler[WEAPON_TYPE_FIST] = ItPunched;
	gM->HurtCallback = HurtByOtto;
	gM->CBits = CBITS_ALLSOLID;
	AttachShadowToObject(gM, SHADOW_TYPE_CIRCULAR, 26, 26, false);

	NewObjectDefinitionType arms = { .genre = CUSTOM_GENRE, .slot = PLAYER_SLOT + 16, .flags = STATUS_BIT_DONTCULL, .scale = 1 };
	MakeNewObject(&arms)->CustomDrawFunction = DrawArms;
	NewObjectDefinitionType shield = { .genre = CUSTOM_GENRE, .slot = WATER_SLOT - 2, .flags = STATUS_BIT_DONTCULL | STATUS_BIT_NOLIGHTING | STATUS_BIT_NOFOG, .scale = 1 };
	MakeNewObject(&shield)->CustomDrawFunction = DrawShield;

	SetMode(MODE_SLEEP);
	for (int i = 0; i < NUM_ARMS; i++)
		gArms[i].foot = RestFoot(i);
	return gM;
}

void WakeGorgoplasm(void)
{
	SetMode(MODE_WAKE);
}

void DropGorgoplasm(float x, float z)
{
	gM->Coord = gM->OldCoord = (OGLPoint3D) {x, Ground(x, z) + 4200.0f, z};
	gM->Delta = (OGLVector3D) {0, 0, 0};
	gScale = gScaleGoal = kScale[SDL_min(gPhase + 1, NUM_FINAL_PHASES - 1)];
	gM->Rot.y = CalcYAngleFromPointToPoint(0, x, z, gPlayerInfo.coord.x, gPlayerInfo.coord.z);
	for (int i = 0; i < NUM_ARMS; i++)
	{
		gArms[i].mode = ARM_AIR;
		gArms[i].foot = gM->Coord;
		gArms[i].step = 0;
	}
	HideIt(false);
	SetMode(MODE_FALL);
	PlaceParts(0);
}

void StartGorgoplasmPhase(int phase)
{
	gPhase = phase;
	gHealth = kFullHealth[phase];
	gScaleGoal = kScale[phase];
	gAttack = gRound = 0;
	gWounds = 0;
	gPause = .8f;
	gShield = gRootsUp = false;
	SetMode(MODE_STALK);
	gM->CType = CTYPE_MISC;
	float w = 84.0f * kScale[phase];
	SetObjectCollisionBounds(gM, 165.0f * kScale[phase], -60, -w, w, w, -w);
	gM->WeaponAutoTargetOff.y = 85.0f * kScale[phase];
}

void ResetGorgoplasm(float x, float z)
{
	ClearGorgoplasmThings();
	HideIt(false);
	gM->Coord = gM->OldCoord = (OGLPoint3D) {x, Ground(x, z), z};
	gM->Delta = (OGLVector3D) {0, 0, 0};
	for (int i = 0; i < NUM_ARMS; i++)
	{
		gArms[i].mode = ARM_WALK;
		gArms[i].step = 0;
		gArms[i].foot = RestFoot(i);
	}
	StartGorgoplasmPhase(gPhase);
	gPause = 2.2f;
}
