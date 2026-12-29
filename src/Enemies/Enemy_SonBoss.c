// ENEMY_SONBOSS.C
// The Son of the Giant Brain. Like his father he can be hurt only when he opens, and when he opens he attacks. But he is
// tougher, he closes when he has had enough, and the more he is hurt the more he does:
//		phase 1		balls that follow Otto
//		phase 2		a shock wave each time he opens, thunderbolts while he is closed
//		phase 3		faster, two rays that turn close to the ground, and sometimes he calls two guards
// This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"

#define	BOSS_SCALE			5.6f
#define	BOSS_HEALTH			36.0f							// his father had 25
#define	BOSS_HOVER_Y		105.0f
#define	BOSS_WANDER_RADIUS	1750.0f							// he stays inside the ring of the columns
#define	OPEN_DIST			(34.0f * BOSS_SCALE)
#define	WOUNDS_PER_OPENING	3.6f							// then he closes at once
#define	CONTACT_DAMAGE		.16f

#define	BALL_DAMAGE			.16f
#define	BALL_LIFE			4.2f
#define	BALL_RADIUS			105.0f

#define	RAY_LENGTH			2150.0f
#define	RAY_HEIGHT			42.0f							// he can jump them
#define	RAY_WARNING			1.0f
#define	RAY_DAMAGE			.15f

enum { MODE_WATCH, MODE_DESCEND, MODE_HOVER, MODE_OPENING, MODE_ATTACK, MODE_CLOSING, MODE_DYING };

#define	Wobble				SpecialF[0]
#define	OpenDelay			SpecialF[1]
#define	OpenDist			SpecialF[2]
#define	ShootTimer			SpecialF[3]
#define	Wounds				SpecialF[4]						// during this opening
#define	RayAngle			SpecialF[5]
#define	Openings			Special[0]
#define	WithRays			Flag[0]
#define	Slammed				Flag[1]

static ObjNode*		gBoss;									// the core. ChainNode: left half, right half, crown
static Boolean		gBossDead;
static OGLPoint3D	gBossSeat;
static float		gStrikeTimer;


/******************* STATE *********************/

ObjNode* GetSonBoss(void)				{ return gBoss; }
Boolean IsSonBossDead(void)				{ return gBossDead; }
float GetSonBossHealth(void)			{ return gBoss ? SDL_max(gBoss->Health, 0) / BOSS_HEALTH : 0; }

static int GetPhase(void)
{
	float h = GetSonBossHealth();
	return h > .67f ? 1 : h > .34f ? 2 : 3;
}

static void PaintBoss(void)										// he gets red
{
	float r = .3f + .7f * GetSonBossHealth();
	for (ObjNode* n = gBoss; n; n = n->ChainNode)
		n->ColorFilter = (OGLColorRGBA) {1, r, r, 1};
}


#pragma mark - Balls

static void ExplodeBall(ObjNode* ball)
{
	MakeSparkExplosion(ball->Coord.x, ball->Coord.y, ball->Coord.z, 380, .9f, PARTICLE_SObjType_WhiteSpark, 0);
	PlayEffect_Parms3D(EFFECT_FLAREEXPLODE, &ball->Coord, NORMAL_CHANNEL_RATE * 5 / 4, .7f);
	DeleteObject(ball);
}

static void MoveBall(ObjNode* ball)
{
	float fps = gFramesPerSecondFrac;
	const OGLPoint3D* o = &gPlayerInfo.coord;

	ball->Timer += fps;
	GetObjectInfo(ball);

	if (ball->Timer > .45f && ball->Timer < 2.9f)				// it turns towards him, then gives up
	{
		OGLVector3D v = {o->x - gCoord.x, o->y - gCoord.y, o->z - gCoord.z};
		OGLVector3D_Normalize(&v, &v);
		float speed = ball->Speed3D, k = SDL_min(fps * 2.1f, 1.0f);
		gDelta.x += (v.x * speed - gDelta.x) * k;
		gDelta.y += (v.y * speed - gDelta.y) * k;
		gDelta.z += (v.z * speed - gDelta.z) * k;
	}
	gCoord.x += gDelta.x * fps;
	gCoord.y += gDelta.y * fps;
	gCoord.z += gDelta.z * fps;

	float speed = ball->Speed3D;
	UpdateObject(ball);
	ball->Speed3D = speed;

	if (ball->VaporTrails[0] != -1)
	{
		static const OGLColorRGBA colour = {1, .5f, .9f, .6f};
		if (VerifyVaporTrail(ball->VaporTrails[0], ball, 0))
			AddToVaporTrail(&ball->VaporTrails[0], &ball->Coord, &colour);
	}

	for (int i = 0; i < 2; i++)
	{
		OGLPoint3D p = {ball->Coord.x + RandomFloat2() * 70.0f, ball->Coord.y + RandomFloat2() * 70.0f, ball->Coord.z + RandomFloat2() * 70.0f};
		AddBolt(&ball->Coord, &p, 14, &kBoltPink);
	}

	float d = CalcDistance3D(ball->Coord.x, ball->Coord.y, ball->Coord.z, o->x, o->y, o->z);
	if (d < BALL_RADIUS && (IsBubbleOn() || ZapOtto(ball->Coord.x - ball->Delta.x, ball->Coord.z - ball->Delta.z, BALL_DAMAGE, 600)))
	{
		ExplodeBall(ball);
		return;
	}

	OGLPoint3D from = ball->OldCoord, to = ball->Coord;
	if (ball->Timer > BALL_LIFE || ball->Coord.y < GetTerrainY(ball->Coord.x, ball->Coord.z) + 25.0f
		|| (ball->Timer > .3f && SeeIfLineSegmentHitsAnything(&from, &to, nil, CTYPE_BLOCKRAYS | CTYPE_FENCE)))	// the columns give shelter
		ExplodeBall(ball);
}

static void ShootBall(const ObjNode* boss, float side, float speed)
{
	float r = boss->Rot.y + side;
	NewObjectDefinitionType def =
	{
		.genre		= EVENT_GENRE,
		.coord		= {boss->Coord.x - sinf(r) * 210.0f, boss->Coord.y + 150.0f, boss->Coord.z - cosf(r) * 210.0f},
		.slot		= SLOT_OF_DUMB + 5,
		.moveCall	= MoveBall,
		.scale		= 1,
	};
	ObjNode* ball = MakeNewObject(&def);
	ball->Delta = (OGLVector3D) {-sinf(r) * speed, speed * .08f, -cosf(r) * speed};
	ball->Speed3D = speed;
	AttachShadowToObject(ball, SHADOW_TYPE_CIRCULAR, 4, 4, false);

	int i = ball->Sparkles[0] = GetFreeSparkle(ball);
	if (i != -1)
	{
		gSparkles[i].flags = SPARKLE_FLAG_OMNIDIRECTIONAL | SPARKLE_FLAG_RANDOMSPIN | SPARKLE_FLAG_FLICKER;
		gSparkles[i].where = ball->Coord;
		gSparkles[i].color = (OGLColorRGBA) {1, 1, 1, 1};
		gSparkles[i].scale = 130.0f;
		gSparkles[i].separation = 0;
		gSparkles[i].textureNum = PARTICLE_SObjType_RedSpark;
	}
	static const OGLColorRGBA start = {1, 1, 1, .7f};
	ball->VaporTrails[0] = CreateNewVaporTrail(ball, 0, VAPORTRAIL_TYPE_COLORSTREAK, &ball->Coord, &start, .4f, .6f, 30);
	PlayEffect_Parms3D(EFFECT_BRAINBOSSSHOOT, &ball->Coord, NORMAL_CHANNEL_RATE, 1.3f);
}


#pragma mark - Attacks

static void TurnRays(ObjNode* boss, float fps)
{
	Boolean warning = boss->Timer < RAY_WARNING;
	if (!warning)
		boss->RayAngle += fps * 1.05f * (boss->Openings & 1 ? 1.0f : -1.0f);

	for (int i = 0; i < 2; i++)
	{
		float a = boss->RayAngle + i * PI;
		OGLPoint3D from = {gCoord.x, gCoord.y + 60.0f, gCoord.z}, p[4];
		p[0] = (OGLPoint3D) {gCoord.x + sinf(a) * 190.0f, 0, gCoord.z + cosf(a) * 190.0f};
		for (int j = 1; j < 4; j++)
			p[j] = (OGLPoint3D) {gCoord.x + sinf(a) * RAY_LENGTH * j / 3, 0, gCoord.z + cosf(a) * RAY_LENGTH * j / 3};
		for (int j = 0; j < 4; j++)
			p[j].y = GetTerrainY(p[j].x, p[j].z) + RAY_HEIGHT;

		AddBolt(&from, &p[0], warning ? 8 : 40, &kBoltPink);
		for (int j = 0; j < 3; j++)
		{
			AddBolt(&p[j], &p[j + 1], warning ? 6 : 46, &kBoltPink);
			if (!warning)
				AddBolt(&p[j], &p[j + 1], 24, &kBoltCyan);
		}

		const ObjNode* otto = gPlayerInfo.objNode;
		if (!warning && OttoCanBeZapped() && DistanceToSegment(otto->Coord.x, otto->Coord.z, &p[0], &p[3]) < 62.0f
			&& otto->Coord.y + otto->BottomOff < p[0].y + 38.0f)
			ZapOtto(gCoord.x, gCoord.z, RAY_DAMAGE, 550);
	}
}

static void Attack(ObjNode* boss, float fps)
{
	int phase = GetPhase();

	if (boss->WithRays)
	{
		TurnRays(boss, fps);
		return;
	}

	boss->ShootTimer -= fps;
	if (boss->ShootTimer > 0.0f)
		return;

	switch (phase)
	{
		case 1:
			boss->ShootTimer = .62f;
			ShootBall(boss, RandomFloat2() * .12f, 820);
			break;

		case 2:
			boss->ShootTimer = .8f;
			ShootBall(boss, -.3f, 860);
			ShootBall(boss, .3f, 860);
			break;

		case 3:
			boss->ShootTimer = .85f;
			for (int i = -1; i <= 1; i++)
				ShootBall(boss, i * .42f, 930);
			break;
	}
}

static void ThunderWhileClosed(float fps)
{
	const ObjNode* otto = gPlayerInfo.objNode;
	int phase = GetPhase();

	if (phase < 2 || !OttoIsPlaying())
		return;
	gStrikeTimer -= fps;
	if (gStrikeTimer > 0.0f)
		return;
	gStrikeTimer = phase == 2 ? 1.1f : .8f;

	float ahead = (MyRandomLong() & 1) ? .8f : 0;
	float x = otto->Coord.x + otto->Delta.x * ahead, z = otto->Coord.z + otto->Delta.z * ahead;
	KeepInHall(&x, &z, 150);
	MakeStrike(x, z, 1.0f, 185, .14f);
}


#pragma mark - Wounds

static void StartToDie(void)
{
	gBoss->Mode = MODE_DYING;
	gBoss->Timer = 0;
	gBoss->CType = 0;
	for (ObjNode* n = gBoss->ChainNode; n; n = n->ChainNode)
		n->CType = 0;
	PlayEffect_Parms3D(EFFECT_BRAINPAIN, &gBoss->Coord, NORMAL_CHANNEL_RATE * 3 / 4, 2.0f);
}

static Boolean HurtBoss(ObjNode* boss, float damage)
{
	OGLPoint3D p = {boss->Coord.x, boss->Coord.y + 130.0f, boss->Coord.z};

	if (boss->Mode != MODE_OPENING && boss->Mode != MODE_ATTACK && boss->Mode != MODE_CLOSING)	// closed: it bounces off
	{
		if (boss->Mode == MODE_HOVER)
		{
			PlayEffect_Parms3D(EFFECT_PLAYERCLANG, &p, NORMAL_CHANNEL_RATE * 3 / 2, .5f);
			MakeSparkExplosion(p.x, p.y, p.z, 200, .5f, PARTICLE_SObjType_WhiteSpark, 15);
		}
		return false;
	}
	if (boss->Wounds >= WOUNDS_PER_OPENING)
		return false;

	damage = SDL_min(damage, WOUNDS_PER_OPENING - boss->Wounds);
	boss->Wounds += damage;
	boss->Health -= damage;
	MakeSparkExplosion(p.x, p.y, p.z, 300, .8f, PARTICLE_SObjType_RedSpark, 0);
	PaintBoss();

	if (boss->Health <= .01f)
	{
		StartToDie();
		return true;
	}
	if (boss->Wounds >= WOUNDS_PER_OPENING)
	{
		boss->Mode = MODE_CLOSING;
		PlayEffect_Parms3D(EFFECT_BRAINPAIN, &p, NORMAL_CHANNEL_RATE * 5 / 4, 1.6f);
	}
	return false;
}

static Boolean BossHitByWeapon(ObjNode* weapon, ObjNode* boss, OGLPoint3D* where, OGLVector3D* delta)
{
	(void) where;
	(void) delta;
	HurtBoss(boss, weapon ? weapon->Damage : 2.0f);
	return true;
}

static Boolean BossPunched(ObjNode* weapon, ObjNode* boss, OGLPoint3D* where, OGLVector3D* delta)
{
	(void) weapon;
	(void) where;
	(void) delta;
	HurtBoss(boss, .5f);
	return true;
}


#pragma mark - Move

static void PlaceHalves(ObjNode* boss)
{
	float r = boss->Rot.y, c = cosf(r), s = sinf(r);
	float lift = boss->OpenDist * .75f;
	int i = 0;

	for (ObjNode* n = boss->ChainNode; n; n = n->ChainNode, i++)
	{
		if (i < 2)												// left, right
		{
			float side = i ? 1.0f : -1.0f;
			n->Coord = (OGLPoint3D) {boss->Coord.x + c * side * boss->OpenDist, boss->Coord.y, boss->Coord.z - s * side * boss->OpenDist};
			n->Rot.y = r + side * -boss->OpenDist / OPEN_DIST * .3f;
			if (boss->Mode != MODE_DYING)
				CalcObjectBoxFromNode(n);
		}
		else													// the crown stays in the air
		{
			n->Coord = (OGLPoint3D) {boss->Coord.x, boss->Coord.y + 47.0f * BOSS_SCALE + lift + sinf(boss->Wobble * 1.4f) * 8.0f, boss->Coord.z};
			n->Rot.y = r;
		}
		UpdateObjectTransforms(n);
	}
}

static void SparkInside(const ObjNode* boss)
{
	const ObjNode *left = boss->ChainNode, *right = left->ChainNode;
	float open = boss->OpenDist / OPEN_DIST;
	int bolts = (int) (open * 7.0f);

	for (int i = 0; i < bolts; i++)
	{
		float y = boss->Coord.y + (6.0f + RandomFloat() * 32.0f) * BOSS_SCALE, l = RandomFloat2() * 34.0f * BOSS_SCALE;
		float dx = sinf(boss->Rot.y) * l, dz = cosf(boss->Rot.y) * l;
		OGLPoint3D a = {left->Coord.x + dx, y, left->Coord.z + dz}, b = {right->Coord.x + dx, y, right->Coord.z + dz};
		AddBolt(&a, &b, 26, i & 1 ? &kBoltPink : &kBoltCyan);
	}
}

static void Die(ObjNode* boss, float fps)
{
	float before = boss->Timer;
	boss->Timer += fps;
	boss->OpenDist = OPEN_DIST * (.6f + .4f * sinf(boss->Timer * 22.0f));
	gCoord.x += RandomFloat2() * 14.0f;
	gCoord.z += RandomFloat2() * 14.0f;

	if ((int) (before * 5.0f) != (int) (boss->Timer * 5.0f))
	{
		OGLPoint3D p = {gCoord.x + RandomFloat2() * 230.0f, gCoord.y + 60.0f + RandomFloat() * 220.0f, gCoord.z + RandomFloat2() * 230.0f};
		MakeSparkExplosion(p.x, p.y, p.z, 420, 1.0f, PARTICLE_SObjType_RedSpark, 0);
		MakePuff(&p, 60, PARTICLE_SObjType_RedFumes, GL_SRC_ALPHA, GL_ONE, 1.4f);
		PlayEffect_Parms3D(EFFECT_FLAREEXPLODE, &p, NORMAL_CHANNEL_RATE, 1.0f);
	}
	if (boss->Timer < 2.6f)
		return;

			/* AND THAT'S THE END OF HIM */

	OGLPoint3D p = {boss->Coord.x, boss->Coord.y + 130.0f, boss->Coord.z};
	PlayEffect_Parms(EFFECT_BRAINBOSSDIE, FULL_CHANNEL_VOLUME * 2, FULL_CHANNEL_VOLUME * 2, NORMAL_CHANNEL_RATE);
	MakeSparkExplosion(p.x, p.y, p.z, 1000, 1.8f, PARTICLE_SObjType_BlueSpark, 0);
	MakeSparkExplosion(p.x, p.y, p.z, 700, 1.4f, PARTICLE_SObjType_RedSpark, 0);
	SpewAtoms(&p, 2, 1, 6, false);
	Rumble(1.0f, 2000);
	StopAChannelIfEffectNum(&boss->EffectChannel, EFFECT_BRAINSTATIC);

	ObjNode *left = boss->ChainNode, *right = left->ChainNode;
	ExplodeGeometry(left, 650, SHARD_MODE_BOUNCE | SHARD_MODE_FROMORIGIN, 3, .5f);
	ExplodeGeometry(right, 650, SHARD_MODE_BOUNCE | SHARD_MODE_FROMORIGIN, 3, .5f);
	gBoss = nil;
	gBossDead = true;

	ObjNode* crown = right->ChainNode;							// only the crown is left
	right->ChainNode = nil;
	crown->ColorFilter = (OGLColorRGBA) {1, 1, 1, 1};
	crown->Delta = (OGLVector3D) {120, 500, 160};
	DeleteObject(boss);
}

static void MoveCrown(ObjNode* crown)							// alone: it falls and spins on the floor
{
	float fps = gFramesPerSecondFrac;

	if (!gBossDead)
		return;
	GetObjectInfo(crown);
	gDelta.y -= 1500.0f * fps;
	gCoord.x += gDelta.x * fps;
	gCoord.y += gDelta.y * fps;
	gCoord.z += gDelta.z * fps;
	float floorY = GetTerrainY(gCoord.x, gCoord.z) + 2.0f;
	if (gCoord.y < floorY)
	{
		gCoord.y = floorY;
		if (gDelta.y < -120.0f)
			PlayEffect_Parms3D(EFFECT_METALLAND, &gCoord, NORMAL_CHANNEL_RATE * 3 / 2, 1.5f);
		gDelta.y *= -.45f;
		gDelta.x *= .6f;
		gDelta.z *= .6f;
	}
	crown->Rot.y += fps * CalcDistance(0, 0, gDelta.x, gDelta.z) * .05f;
	UpdateObject(crown);
}

static void MoveBoss(ObjNode* boss)
{
	float fps = gFramesPerSecondFrac;
	const OGLPoint3D* o = &gPlayerInfo.coord;
	int phase = GetPhase();
	float openSpeed = phase == 3 ? 210.0f : 150.0f;

	GetObjectInfo(boss);
	boss->Wobble += fps * 3.0f;

	switch (boss->Mode)
	{
		case MODE_WATCH:										// on his balcony
			gCoord.y = gBossSeat.y + 30.0f + sinf(boss->Wobble * .7f) * 16.0f;
			TurnObjectTowardTarget(boss, &gCoord, o->x, o->z, 1.5f, false);
			break;

		case MODE_DESCEND:
		{
			boss->Timer += fps;
			float t = ClampFloat(boss->Timer / 2.2f, 0, 1), goalY = GetTerrainY(gCoord.x, gCoord.z) + BOSS_HOVER_Y;
			gCoord.z = gBossSeat.z + 1500.0f * t * t * (3.0f - 2.0f * t);
			gCoord.y = gBossSeat.y + (goalY - gBossSeat.y) * t * t;
			TurnObjectTowardTarget(boss, &gCoord, o->x, o->z, 1.5f, false);
			if (t >= 1.0f)
			{
				boss->Mode = MODE_HOVER;
				boss->OpenDelay = 1.2f;
				MakeShockRing(gCoord.x, gCoord.z, 1500, 650, .12f, &kBoltPink);
				Rumble(.7f, 300);
			}
			break;
		}

		case MODE_HOVER:
			ThunderWhileClosed(fps);
			boss->OpenDelay -= fps;
			if (boss->OpenDelay <= 0.0f && OttoIsPlaying())
			{
				boss->Mode = MODE_OPENING;
				boss->Wounds = 0;
				boss->Openings++;
				boss->Slammed = false;
				boss->WithRays = phase == 3 && (boss->Openings & 1);
				if (phase >= 2)
					MakeShockRing(gCoord.x, gCoord.z, 2300, phase == 2 ? 720 : 860, .13f, &kBoltPink);
				if (phase == 3 && boss->Openings % 3 == 0)
					SummonElites(2);
			}
			break;

		case MODE_OPENING:
			boss->OpenDist += fps * openSpeed;
			if (boss->OpenDist >= OPEN_DIST)
			{
				boss->OpenDist = OPEN_DIST;
				boss->Mode = MODE_ATTACK;
				boss->Timer = 0;
				boss->ShootTimer = 0;
				boss->RayAngle = CalcYAngleFromPointToPoint(0, gCoord.x, gCoord.z, o->x, o->z) + PI + PI / 2;		// not straight on him
			}
			break;

		case MODE_ATTACK:
			boss->Timer += fps;
			Attack(boss, fps);
			if (phase == 3 && !boss->WithRays && !boss->Slammed && boss->Timer > 1.3f)
			{
				boss->Slammed = true;
				MakeShockRing(gCoord.x, gCoord.z, 2300, 860, .13f, &kBoltPink);
			}
			if (boss->Timer > (boss->WithRays ? 4.6f : 2.7f))
				boss->Mode = MODE_CLOSING;
			break;

		case MODE_CLOSING:
			boss->OpenDist -= fps * (boss->Wounds >= WOUNDS_PER_OPENING ? 520.0f : openSpeed);
			if (boss->OpenDist <= 0.0f)
			{
				boss->OpenDist = 0;
				boss->Mode = MODE_HOVER;
				boss->OpenDelay = (phase == 3 ? .9f : 1.5f) + RandomFloat() * 1.3f;
				gStrikeTimer = .3f;
			}
			break;

		case MODE_DYING:
			Die(boss, fps);
			if (gBossDead)
				return;
			break;
	}

			/* HE COMES CLOSER */

	if (boss->Mode >= MODE_HOVER && boss->Mode <= MODE_CLOSING)
	{
		float distance = CalcDistance(gCoord.x, gCoord.z, o->x, o->z), speed = 0;
		TurnObjectTowardTarget(boss, &gCoord, o->x, o->z, boss->WithRays && boss->Mode == MODE_ATTACK ? .3f : 1.3f + .3f * phase, false);
		if (distance > 420.0f && !(boss->WithRays && boss->Mode == MODE_ATTACK))
			speed = boss->Mode == MODE_HOVER ? 210.0f + 60.0f * phase : 130.0f;
		float k = SDL_min(fps * 2.5f, 1.0f);
		gDelta.x += (-sinf(boss->Rot.y) * speed - gDelta.x) * k;
		gDelta.z += (-cosf(boss->Rot.y) * speed - gDelta.z) * k;
		gCoord.x += gDelta.x * fps;
		gCoord.z += gDelta.z * fps;
		KeepInHall(&gCoord.x, &gCoord.z, 3500.0f - BOSS_WANDER_RADIUS);
		gCoord.y = GetTerrainY(gCoord.x, gCoord.z) + BOSS_HOVER_Y + sinf(boss->Wobble) * 18.0f;

		if (distance < 250.0f + boss->OpenDist * .6f && o->y < gCoord.y + 380.0f)
			ZapOtto(gCoord.x, gCoord.z, CONTACT_DAMAGE, 900);
	}

	UpdateObject(boss);
	PlaceHalves(boss);
	SparkInside(boss);

	float volume = boss->OpenDist / OPEN_DIST;
	if (boss->EffectChannel == -1)
		boss->EffectChannel = PlayEffect_Parms3D(EFFECT_BRAINSTATIC, &boss->Coord, NORMAL_CHANNEL_RATE, volume);
	else
	{
		gChannelInfo[boss->EffectChannel].volumeAdjust = volume;
		Update3DSoundChannel(EFFECT_BRAINSTATIC, &boss->EffectChannel, &boss->Coord);
	}
}


#pragma mark -

/******************* MAKE HIM, START, START AGAIN *********************/

ObjNode* MakeSonBoss(float x, float y, float z)
{
	gBossSeat = (OGLPoint3D) {x, y, z};
	gBossDead = false;
	gStrikeTimer = 1;

	gBoss = MakeLevelPiece(THRONE_ObjType_Core, x, y, z, PI, BOSS_SCALE, PLAYER_SLOT + 5, STATUS_BIT_DONTCULL, MoveBoss);
	gBoss->Health = BOSS_HEALTH;
	gBoss->Mode = MODE_WATCH;
	gBoss->EffectChannel = -1;
	gBoss->CBits = CBITS_ALLSOLID;
	SetObjectCollisionBounds(gBoss, 45 * BOSS_SCALE, -80, -150, 150, 150, -150);
	gBoss->WeaponAutoTargetOff.y = 21.0f * BOSS_SCALE;
	for (int i = 0; i < NUM_WEAPON_TYPES; i++)
		gBoss->HitByWeaponHandler[i] = BossHitByWeapon;
	gBoss->HitByWeaponHandler[WEAPON_TYPE_FIST] = BossPunched;
	gBoss->HurtCallback = HurtBoss;
	AttachShadowToObject(gBoss, SHADOW_TYPE_CIRCULAR, 17, 17, false);

	static const Byte kParts[3] = {THRONE_ObjType_LeftBrain, THRONE_ObjType_RightBrain, THRONE_ObjType_Crown};
	ObjNode* last = gBoss;
	for (int i = 0; i < 3; i++)
	{
		ObjNode* part = last->ChainNode = MakeLevelPiece(kParts[i], x, y, z, PI, BOSS_SCALE, PLAYER_SLOT + 6 + i, STATUS_BIT_DONTCULL, i == 2 ? MoveCrown : nil);
		if (i < 2)
			SetObjectCollisionBounds(part, 45 * BOSS_SCALE, -40, -130, 130, 130, -130);
		last = part;
	}
	PlaceHalves(gBoss);
	return gBoss;
}

void StartSonBossFight(void)
{
	gBoss->Mode = MODE_DESCEND;
	gBoss->Timer = 0;
	gBoss->Openings = 0;
	gBoss->CType = CTYPE_MISC | CTYPE_AUTOTARGETWEAPON | CTYPE_BLOCKCAMERA;
	PlayEffect_Parms3D(EFFECT_BRAINPAIN, &gBoss->Coord, NORMAL_CHANNEL_RATE * 3 / 2, 1.5f);
}

void ResetSonBoss(void)											// Otto died: he waits for him, as good as new
{
	if (!gBoss)
		return;
	gBoss->Mode = MODE_WATCH;
	gBoss->Health = BOSS_HEALTH;
	gBoss->OpenDist = gBoss->Wounds = 0;
	gBoss->Coord = gBossSeat;
	gBoss->Delta = (OGLVector3D) {0, 0, 0};
	gBoss->Rot.y = PI;
	gBoss->CType = 0;
	PaintBoss();
	UpdateObjectTransforms(gBoss);
	PlaceHalves(gBoss);
}
