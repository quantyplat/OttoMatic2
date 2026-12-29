//
// items.h
//

typedef struct
{
	Boolean	isWeapon;

}POWInfoType;


extern	void InitItemsManager(void);
void CreateCyclorama(void);

Boolean AddNeuronStrand(TerrainItemEntryType *itemPtr, long  x, long z);

	/* farm */
	
Boolean AddBasicPlant(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean AddPlatform(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean AddBarn(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean AddSilo(TerrainItemEntryType *itemPtr, long  x, long z);

Boolean AddSprout(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean AddCornStalk(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean AddBigLeafPlant(TerrainItemEntryType *itemPtr, long  x, long z);

Boolean AddFencePost(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean AddPhonePole(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean AddWindmill(TerrainItemEntryType *itemPtr, long  x, long z);

Boolean AddMetalTub(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean AddOutHouse(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean AddRock(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean AddHay(TerrainItemEntryType *itemPtr, long  x, long z);


	/* zaffira */

void InitZaffira(void);
void UpdateZaffira(void);
Boolean AddZaffiraScenery(TerrainItemEntryType *itemPtr, long x, long z);
Boolean StartZaffiraEnding(void);
Boolean MoveZaffiraEnding(ObjNode* rocket);

void InitRome(void);								// in Rome.c
void UpdateRome(void);
Boolean AddRomeItem(TerrainItemEntryType* itemPtr, long x, long z);
void DriftParticles(short texture, float lowestY);


	/* rubina */

#define	RUBINA_FOG_R		.60f
#define	RUBINA_FOG_G		.13f
#define	RUBINA_FOG_B		.07f
#define	RUBINA_FOG_START	150.0f
#define	RUBINA_FOG_END		4300.0f

void InitRubina(void);
void UpdateRubina(void);
Boolean AddRubinaItem(TerrainItemEntryType* itemPtr, long x, long z);
void AddTalkingHuman(TerrainItemEntryType* itemPtr, float x, float z);
void PutHumanOnIsland(ObjNode* human);
int CountRubinaHumans(const TerrainItemEntryType* item);


	/* smeralda */

enum												// parm[0] of map item 114 (below these: SMERALDA_ObjType_*)
{
	SMERALDA_KIND_FARMER = 20,
	SMERALDA_KIND_MUSCLE,
	SMERALDA_KIND_DRAGON,
};

void InitSmeralda(void);
void UpdateSmeralda(void);
Boolean AddSmeraldaItem(TerrainItemEntryType* itemPtr, long x, long z);
void DragonWasDefeated(void);


	/* ambra */

#ifndef AMBRA_COUNTDOWN
#define	AMBRA_COUNTDOWN		85.0f					// seconds to get back to the rocket
#endif

void InitAmbra(void);
void UpdateAmbra(void);
Boolean AddAmbraItem(TerrainItemEntryType* itemPtr, long x, long z);
Boolean IsAmbraBombTicking(void);


	/* opale */

void InitOpale(void);
void UpdateOpale(void);
Boolean AddOpaleItem(TerrainItemEntryType* itemPtr, long x, long z);
int CountOpaleHumans(const TerrainItemEntryType* item);
Boolean CanOpaleAlienSeeOtto(const ObjNode* alien);
void OpaleAlienDied(ObjNode* alien);


	/* the ship of the Son of the Giant Brain */

void InitSonShip(void);
void UpdateSonShip(void);
void KeepCameraInSonShip(OGLPoint3D* from);
void ShipAlienDied(ObjNode* alien);


/* slime level */

Boolean AddSlimePipe(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean AddBasicCrystal(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean AddSlimeTree(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean AddSlimeMech(TerrainItemEntryType *itemPtr, long  x, long z);

Boolean PrimeMovingPlatform(long splineNum, SplineItemType *itemPtr);

Boolean AddBlobBossTube(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean AddBlobArrow(TerrainItemEntryType *itemPtr, long  x, long z);


	/* CLOUD */
	
Boolean AddScaffoldingPost(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean AddCloudTunnel(TerrainItemEntryType *itemPtr, long  x, long z);



	/* TELEPORTER */
	
Boolean AddTeleporter(TerrainItemEntryType *itemPtr, long  x, long z);
void InitTeleporters(void);
void UpdateTeleporterTimers(void);
		
		
	/* ZIP LINE */

void InitZipLines(void);
Boolean AddZipLinePost(TerrainItemEntryType *itemPtr, long  x, long z);

Boolean AddLampPost(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean AddGraveStone(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean AddCrashedShip(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean AddRubble(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean AddTeleporterMap(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean AddGreenSteam(TerrainItemEntryType *itemPtr, long  x, long z);


	/* HUMAN CANNONBALL */
	

Boolean AddCannon(TerrainItemEntryType *itemPtr, long  x, long z);
ObjNode *IsPlayerInPositionToEnterCannon(float *outX, float *outZ);
void StartCannonFuse(ObjNode *theNode);

		/* BUMPER CAR */
		
void InitBumperCars(void);
Boolean AddBumperCar(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean DoTrig_BumperCar(ObjNode *theNode, ObjNode *whoNode, Byte sideBits);
void AlignPlayerInBumperCar(ObjNode *player);
void PlayerTouchedElectricFloor(ObjNode *theNode);
Boolean AddTireBumperStrip(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean AddBumperCarPowerPost(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean DoTrig_BumperCarPowerPost(ObjNode *theNode, ObjNode *whoNode, Byte sideBits);
Boolean AddBumperCarGate(TerrainItemEntryType *itemPtr, long  x, long z);


		/* ROCKETSLED */
		
Boolean AddRocketSled(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean DoTrig_RocketSled(ObjNode *theNode, ObjNode *whoNode, Byte sideBits);
void AlignPlayerInRocketSled(ObjNode *player);


Boolean AddZigZagSlats(TerrainItemEntryType *itemPtr, long  x, long z);
void InitZigZagSlats(void);
void UpdateZigZagSlats(void);


Boolean AddCloudPlatform(TerrainItemEntryType *itemPtr, long  x, long z);



	/* ICE SAUCER */
	
Boolean AddIceSaucer(TerrainItemEntryType *itemPtr, long  x, long z);
void SeeIfCrackSaucerIce(OGLPoint3D *impactPt);


Boolean AddLavaStone(TerrainItemEntryType *itemPtr, long  x, long z);
Boolean AddRadarDish(TerrainItemEntryType *itemPtr, long  x, long z);


