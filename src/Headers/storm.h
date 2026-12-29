//
// storm.h: what levels 7 and 8 share, and the bubble of invincibility
//

#pragma once

		/* ELECTRICITY.C */

extern const OGLColorRGBA kBoltCyan, kBoltPink, kBoltGold;

void InitElectricity(void);
void AddBolt(const OGLPoint3D* from, const OGLPoint3D* to, float width, const OGLColorRGBA* colour);		// for this frame only
void AddGlowSquare(const OGLPoint3D* centre, float half, float rot, const OGLColorRGBA* colour);			// same, flat on the ground
void AddGlowRing(float x, float z, float radius, float width, const OGLColorRGBA* colour);					// same, follows the ground
void MakeShockRing(float x, float z, float maxRadius, float speed, float damage, const OGLColorRGBA* colour);
void MakeStrike(float x, float z, float delay, float radius, float damage);									// thunderbolt; delay 0 = no warning
Boolean ZapOtto(float fromX, float fromZ, float damage, float push);
Boolean OttoCanBeZapped(void);
float DistanceToSegment(float x, float z, const OGLPoint3D* a, const OGLPoint3D* b);

		/* PLAYER_BUBBLE.C */

void InitBubble(void);
void GiveBubble(void);
Boolean OwnsBubble(void);
Boolean IsBubbleOn(void);
float GetBubbleCharge(void);					// 0..1
Boolean OttoWantsToJump(void);
void UpdateBubble(ObjNode* otto);

		/* SHIPSCENES.C */

void InitShipScenes(void);
void UpdateShipScenes(void);
ObjNode* MakeLevelPiece(int type, float x, float y, float z, float rot, float scale, int slot, uint32_t flags, void (*moveCall)(ObjNode*));
void MakePieceSolid(ObjNode* obj, float halfX, float halfZ, float height);
Boolean OttoIsPlaying(void);
void BeginScene(ObjNode* otto);
void FinishScene(ObjNode* otto);
void HoldOttoInScene(ObjNode* otto, float lookX, float lookZ);
void PlaceOttoInScene(ObjNode* otto, float x, float z, float rot);
void SceneCamera(OGLPoint3D from, OGLPoint3D to);
void ShowSceneText(LocStrID id);
void HideSceneText(void);
Boolean IsScenePageOver(float clock, float longest);

void StartShipDrop(ObjNode* otto, float x, float z, int shipType, int beamType);
Boolean MoveShipDrop(ObjNode* otto);			// true when Otto is on the ground
void StartShipPickup(ObjNode* otto, float x, float z, int shipType, int beamType);
Boolean MoveShipPickup(ObjNode* otto);			// true when the ship has gone

		/* STORM.C AND ENEMY_STORM.C */

void InitStorm(void);
void UpdateStorm(void);
Boolean CanStormSaucerChase(const ObjNode* who);
Boolean AddStormItem(TerrainItemEntryType* itemPtr, long x, long z);
void StormAlienDied(ObjNode* alien);
void OttoFellInElectricLake(void);

void AddPrism(TerrainItemEntryType* itemPtr, float x, float z);
void AddUrchin(TerrainItemEntryType* itemPtr, float x, float z);
void AddJellyfish(TerrainItemEntryType* itemPtr, float x, float z);

		/* THRONE.C AND ENEMY_SONBOSS.C */

void InitThrone(void);
void UpdateThrone(void);
Boolean AddThroneItem(TerrainItemEntryType* itemPtr, long x, long z);
void KeepCameraInThrone(OGLPoint3D* from);

ObjNode* MakeSonBoss(float x, float y, float z);
void StartSonBossFight(void);
void ResetSonBoss(void);
Boolean IsSonBossDead(void);
float GetSonBossHealth(void);					// 0..1
ObjNode* GetSonBoss(void);
void SummonElites(int count);					// in Throne.c
void StartEnvoyScene(ObjNode* otto);			// in Envoy.c
void MoveEnvoyScene(ObjNode* otto);
void KeepInHall(float* x, float* z, float margin);

		/* PIECES OF THE ENEMIES OF THE FIRST GAME, FOR LEVEL 8 */

enum
{
	CLASSIC_ObjType_OnionSlice, CLASSIC_ObjType_OnionStalk, CLASSIC_ObjType_CornKernel, CLASSIC_ObjType_PopCorn,
	CLASSIC_ObjType_TomatoSlice, CLASSIC_ObjType_ClownBubble, CLASSIC_ObjType_Icicle, CLASSIC_ObjType_AcidDrop,
	CLASSIC_ObjType_Boulder,
	CLASSIC_ObjType_CivilShip, CLASSIC_ObjType_HyperCore		// (for the scene of the president)
};

#define	IN_THRONE_HALL					(gLevelNum == LEVEL_NUM_THRONE)
#define	CLASSIC_GROUP					(IN_THRONE_HALL ? MODEL_GROUP_CLASSICS : MODEL_GROUP_LEVELSPECIFIC)
#define	CLASSIC_TYPE(original, here)	(IN_THRONE_HALL ? CLASSIC_ObjType_##here : original)
#define	HALL_CHASE_DIST					9000.0f				// nobody stays behind waiting in the hall
