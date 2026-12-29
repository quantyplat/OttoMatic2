//
// mobjtypes.h
//

#pragma once

enum
{
	MODEL_GROUP_GLOBAL		=	0,
	MODEL_GROUP_LEVELSPECIFIC =	1,
	MODEL_GROUP_LEVELINTRO =	1,
	MODEL_GROUP_WINNERS		= 	2,
	MODEL_GROUP_BONUS		= 	2,
	MODEL_GROUP_MAINMENU	= 	2,
	MODEL_GROUP_HIGHSCORES	=	2,
	MODEL_GROUP_LOSESCREEN	=	2,
	MODEL_GROUP_WINSCREEN	=	2,
	MODEL_GROUP_CLASSICS	=	3,			// pieces of the enemies of the first game, for level 8

	MODEL_GROUP_SKELETONBASE				// skeleton files' models are attached here
};




/******************* GLOBAL *************************/

enum
{
	GLOBAL_ObjType_Ripple,
	GLOBAL_ObjType_PowerupOrb,
	GLOBAL_ObjType_PowerupOrb_Top,
	GLOBAL_ObjType_PowerupOrb_Bottom,
	
	GLOBAL_ObjType_OttoLeftHand,
	GLOBAL_ObjType_OttoRightHand,
	GLOBAL_ObjType_OttoLeftFist,
	GLOBAL_ObjType_OttoRightFist,
	GLOBAL_ObjType_PulseGunHand,
	GLOBAL_ObjType_FreezeGunHand,
	GLOBAL_ObjType_FlameGunHand,
	GLOBAL_ObjType_GrowthHand,
	GLOBAL_ObjType_FlareGunHand,
	
							// weapons all go here
	GLOBAL_ObjType_StunPulseGun,
	GLOBAL_ObjType_SuperNovaBattery,
	GLOBAL_ObjType_FreezeGun,
	GLOBAL_ObjType_FlameGun,
	GLOBAL_ObjType_FlareGun,
	GLOBAL_ObjType_DartPOW,
	GLOBAL_ObjType_FreeLifePOW,
	
	GLOBAL_ObjType_StunPulseBullet,
	GLOBAL_ObjType_FreezeBullet,
	GLOBAL_ObjType_FlameBullet,
	
	GLOBAL_ObjType_EnemySaucer_Top,
	GLOBAL_ObjType_EnemySaucer_Bottom,
	GLOBAL_ObjType_WhiteBeam,
	GLOBAL_ObjType_BlueSpiral,
	
	GLOBAL_ObjType_Rocket,
	GLOBAL_ObjType_RocketDoor,
	
	GLOBAL_ObjType_TeleportRing,
	
	GLOBAL_ObjType_BrainWave,
	
	GLOBAL_ObjType_TeleportBase,
	GLOBAL_ObjType_TeleportDish,
	
	GLOBAL_ObjType_DeathExitLeft,
	GLOBAL_ObjType_DeathExitRight,
	
	GLOBAL_ObjType_SleepZ,

	GLOBAL_ObjType_Boomerang,
	GLOBAL_ObjType_BoomerangHand,

	GLOBAL_ObjType_Emerald,
	GLOBAL_ObjType_EmeraldHand,

	GLOBAL_ObjType_RingGun,							// tools/make_ringgun.py
	GLOBAL_ObjType_RingGunHand,

	GLOBAL_ObjType_HyperCore						// around the rocket, from the end of level 8 (tools/add_hypercore.py)
};


/******************* FARM *************************/

enum
{
	FARM_ObjType_Cyclorama,

	FARM_ObjType_Barn,
	FARM_ObjType_Silo,
	FARM_ObjType_WoodGate,
	FARM_ObjType_WoodGateChunk_Post,
	FARM_ObjType_WoodGateChunk_Slat,
	FARM_ObjType_MetalGate,
	FARM_ObjType_MetalGateChunk_V,
	FARM_ObjType_MetalGateChunk_H,
	FARM_ObjType_WoodPost,
	FARM_ObjType_MetalPost,
	
	FARM_ObjType_Tractor,
	FARM_ObjType_BackLeftWheel,
	FARM_ObjType_BackRightWheel,
	FARM_ObjType_FrontLeftWheel,
	FARM_ObjType_FrontRightWheel,
	
	FARM_ObjType_CornStalk,
	FARM_ObjType_CornSprout,
	FARM_ObjType_OnionSprout,
	FARM_ObjType_TomatoSprout,
	FARM_ObjType_BigLeafPlant,
	
	FARM_ObjType_Tree,
	FARM_ObjType_PhonePole,
	FARM_ObjType_Windmill,
	FARM_ObjType_Propeller,
	
	FARM_ObjType_MetalTub,
	FARM_ObjType_OutHouse,
	
	FARM_ObjType_Rock_Small,
	FARM_ObjType_Rock_Medium,
	FARM_ObjType_Rock_Large,
	
	FARM_ObjType_HayBrick,
	FARM_ObjType_HayCylinder,
	
	FARM_ObjType_CornKernel,
	FARM_ObjType_PopCorn,
	FARM_ObjType_OnionSlice,
	FARM_ObjType_OnionStalk,
	FARM_ObjType_TomatoSlice
};


/******************* SLIME *************************/

enum
{
	SLIME_ObjType_SlimeTube_FancyJ,
	SLIME_ObjType_SlimeTube_J,
	SLIME_ObjType_SlimeTube_M,
	SLIME_ObjType_SlimeTube_FancyShort,
	SLIME_ObjType_SlimeTube_T,
	SLIME_ObjType_SlimeTube_Grate,
	SLIME_ObjType_SlimeTube_Valve,
	
	SLIME_ObjType_Mech_OnAStick_Pole,
	SLIME_ObjType_Mech_OnAStick_Top,
	SLIME_ObjType_Mech_Boiler,

	SLIME_ObjType_CrystalCluster_Blue,
	SLIME_ObjType_CrystalCluster_Red,
	SLIME_ObjType_CrystalColumn_Blue,
	SLIME_ObjType_CrystalColumn_Red,
	
	SLIME_ObjType_FallingCrystal_Blue,
	SLIME_ObjType_FallingCrystal_Red,
	SLIME_ObjType_BumperBubble,
	SLIME_ObjType_SoapBubble,
	SLIME_ObjType_HalfSoapBubble,
	SLIME_ObjType_BubblePump,
	SLIME_ObjType_BubblePumpPlunger,
	
	SLIME_ObjType_MagnetMonster,
	SLIME_ObjType_MagnetMonsterProp,
	SLIME_ObjType_Magnet,
	SLIME_ObjType_FallingSlimePlatform_Small,
	SLIME_ObjType_FallingSlimePlatform_Large,
	SLIME_ObjType_SlimeTree_Big,
	SLIME_ObjType_SlimeTree_Small,
	
	SLIME_ObjType_BlobChunk,
	SLIME_ObjType_BlobArrow
};



/******************* BLOB BOSS *************************/

enum
{
	BLOBBOSS_ObjType_Cyclorama,

	BLOBBOSS_ObjType_BarPlatform_Blue,
	BLOBBOSS_ObjType_BarPlatform_Grey,
	BLOBBOSS_ObjType_BarPlatform_Red,
	BLOBBOSS_ObjType_BarPlatform_Yellow,

	BLOBBOSS_ObjType_CircularPlatform_Blue,
	BLOBBOSS_ObjType_CircularPlatform_Grey,
	BLOBBOSS_ObjType_CircularPlatform_Red,
	BLOBBOSS_ObjType_CircularPlatform_Yellow,

	BLOBBOSS_ObjType_CogPlatformDown_Grey,
	BLOBBOSS_ObjType_CogPlatformDown_Blue,
	BLOBBOSS_ObjType_CogPlatformDown_Red,
	BLOBBOSS_ObjType_CogPlatformDown_Yellow,
	BLOBBOSS_ObjType_CogPlatformUp_Blue,
	BLOBBOSS_ObjType_CogPlatformUp_Grey,
	BLOBBOSS_ObjType_CogPlatformUp_Red,
	BLOBBOSS_ObjType_CogPlatformUp_Yellow,

	BLOBBOSS_ObjType_XPlatformUp_Blue,
	BLOBBOSS_ObjType_XPlatformUp_Grey,
	BLOBBOSS_ObjType_XPlatformUp_Red,
	BLOBBOSS_ObjType_XPlatformUp_Yellow,
	
	BLOBBOSS_ObjType_MovingPlatform_Blue,
	BLOBBOSS_ObjType_MovingPlatform_Red,
	BLOBBOSS_ObjType_FallingSlimePlatform_Small,
	
	BLOBBOSS_ObjType_BeamEnd,
	BLOBBOSS_ObjType_Base,
	BLOBBOSS_ObjType_Casing,
	BLOBBOSS_ObjType_TubeSegment,
	BLOBBOSS_ObjType_Horn,
	BLOBBOSS_ObjType_Blobule,
	BLOBBOSS_ObjType_BlobDroplet,
	
	BLOBBOSS_ObjType_Tube_Bent,
	BLOBBOSS_ObjType_Tube_Loop1,
	BLOBBOSS_ObjType_Tube_Loop2,
	BLOBBOSS_ObjType_Tube_Straight1,
	BLOBBOSS_ObjType_Tube_Straight2
};

/******************* APOCALYPSE *************************/

enum
{
	APOCALYPSE_ObjType_Cyclorama,

	APOCALYPSE_ObjType_CrunchDoor_Bottom,
	APOCALYPSE_ObjType_CrunchDoor_Top,
	APOCALYPSE_ObjType_CrunchPost,
	
	APOCALYPSE_ObjType_Manhole,
	
	APOCALYPSE_ObjType_SpacePod,
	
	APOCALYPSE_ObjType_Teleporter,
	APOCALYPSE_ObjType_TeleporterZap,
	APOCALYPSE_ObjType_Console0,
	APOCALYPSE_ObjType_Console1,
	APOCALYPSE_ObjType_Console2,
	APOCALYPSE_ObjType_Console3,
	APOCALYPSE_ObjType_Console4,
	APOCALYPSE_ObjType_Console5,
	APOCALYPSE_ObjType_Console6,
	APOCALYPSE_ObjType_Console7,
	APOCALYPSE_ObjType_Console8,
	APOCALYPSE_ObjType_Console9,
	APOCALYPSE_ObjType_Console10,
	APOCALYPSE_ObjType_Console11,
	
	APOCALYPSE_ObjType_ZipLinePost,
	APOCALYPSE_ObjType_ZipLinePully,
	
	APOCALYPSE_ObjType_ProximityMine,
	APOCALYPSE_ObjType_ExplodingCylinder,

	APOCALYPSE_ObjType_LampPost,
	APOCALYPSE_ObjType_LampPost_Broken,
	APOCALYPSE_ObjType_LampPost_Ruined,

	APOCALYPSE_ObjType_DebrisGate_Open,
	APOCALYPSE_ObjType_DebrisGate_Blocked,
	APOCALYPSE_ObjType_DebrisGate_Debris0,
	APOCALYPSE_ObjType_DebrisGate_Debris1,
	APOCALYPSE_ObjType_DebrisGate_Debris2,
	APOCALYPSE_ObjType_DebrisGate_Debris3,
	APOCALYPSE_ObjType_DebrisGate_Debris4,
	
	APOCALYPSE_ObjType_GraveStone,
	APOCALYPSE_ObjType_GraveStone2,
	APOCALYPSE_ObjType_GraveStone3,
	APOCALYPSE_ObjType_GraveStone4,
	APOCALYPSE_ObjType_GraveStone5,
	
	APOCALYPSE_ObjType_CrashedRocket,
	APOCALYPSE_ObjType_CrashedSaucer,
	
	APOCALYPSE_ObjType_ConeBlast,
	APOCALYPSE_ObjType_Shockwave,
	
	APOCALYPSE_ObjType_Rubble0,
	APOCALYPSE_ObjType_Rubble1,
	APOCALYPSE_ObjType_Rubble2,
	APOCALYPSE_ObjType_Rubble3,
	APOCALYPSE_ObjType_Rubble4,
	APOCALYPSE_ObjType_Rubble5,
	APOCALYPSE_ObjType_Rubble6,
	
	APOCALYPSE_ObjType_TeleporterMap0
};



/******************* CLOUD *************************/

enum
{
	CLOUD_ObjType_Cyclorama,
	CLOUD_ObjType_Post0,
	CLOUD_ObjType_Post1,
	CLOUD_ObjType_Post2,
	CLOUD_ObjType_Post3,
	CLOUD_ObjType_CloudPlatform,
	CLOUD_ObjType_CloudTunnel_Frame,
	CLOUD_ObjType_CloudTunnel_Tube,
	
	CLOUD_ObjType_Cannon,
	CLOUD_ObjType_Pedestal,
	
	CLOUD_ObjType_BumperCar,
	CLOUD_ObjType_ClownBumperCar,
	CLOUD_ObjType_TireBumper,
	CLOUD_ObjType_Generator,
	CLOUD_ObjType_GeneratorBumper,
	CLOUD_ObjType_BumperGatePosts,
	CLOUD_ObjType_BumperGateBeams,
	
	CLOUD_ObjType_FishBomb,
	CLOUD_ObjType_ConeBlast,
	CLOUD_ObjType_Shockwave,
	
	CLOUD_ObjType_ClownBubble,
	
	CLOUD_ObjType_Balloon,
	CLOUD_ObjType_BalloonString,
	
	CLOUD_ObjType_Topiary0,
	CLOUD_ObjType_Topiary1,
	CLOUD_ObjType_Topiary2,
	
	CLOUD_ObjType_RocketSled,
	
	CLOUD_ObjType_TrapDoor,
	CLOUD_ObjType_ZigZag_Blue,
	CLOUD_ObjType_ZigZag_Red,
	
	CLOUD_ObjType_BrassPost
};


/******************* JUNGLE *************************/

enum
{
	JUNGLE_ObjType_Cyclorama,
	
	JUNGLE_ObjType_Gate,
	JUNGLE_ObjType_GateChunk0,
	JUNGLE_ObjType_GateChunk1,
	JUNGLE_ObjType_GateChunk2,
	
	JUNGLE_ObjType_Hut,
	JUNGLE_ObjType_FireRing,
	JUNGLE_ObjType_AcidDrop,

	JUNGLE_ObjType_GrowthPOW,
	
	JUNGLE_ObjType_LeafPlatform0,
	JUNGLE_ObjType_LeafPlatform1,
	JUNGLE_ObjType_LeafPlatform2,
	JUNGLE_ObjType_LeafPlatform3,
	JUNGLE_ObjType_LeafPlatformShadow,
	
	JUNGLE_ObjType_Fern,
	JUNGLE_ObjType_Flower,
	JUNGLE_ObjType_LeafyPlant,
	
	JUNGLE_ObjType_WoodPost,
	
	JUNGLE_ObjType_TentacleGenerator,
	JUNGLE_ObjType_PitcherPod_Stem,
	JUNGLE_ObjType_PitcherPod_Pod,
	JUNGLE_ObjType_PitcherPod_DeadPod,
	JUNGLE_ObjType_PitcherPod_Pollen,
	JUNGLE_ObjType_PitcherPlant_Grass,
	JUNGLE_ObjType_PitcherPlant_Dead,
	
	JUNGLE_ObjType_TractorBeam,
	JUNGLE_ObjType_TractorBeamPost
};



/******************* FIREICE *************************/

enum
{
	FIREICE_ObjType_Cyclorama,
	FIREICE_ObjType_LavaPillar_Full,
	FIREICE_ObjType_LavaPillar_Segment,
	FIREICE_ObjType_Boulder,
	FIREICE_ObjType_SnowBall,
		
	FIREICE_ObjType_Peoplecicle,
	FIREICE_ObjType_SaucerIce,
	FIREICE_ObjType_Saucer,
	FIREICE_ObjType_Hatch,
	FIREICE_ObjType_IceCrack,
		
	FIREICE_ObjType_JawsBot_Body,
	FIREICE_ObjType_JawsBot_Jaw,
	FIREICE_ObjType_JawsBot_Wheels,
	FIREICE_ObjType_JawsBot_Chunk_Jaw,
	FIREICE_ObjType_JawsBot_Chunk_Jaw2,
	FIREICE_ObjType_JawsBot_Chunk_Wheel,

	FIREICE_ObjType_HammerBot_Body,
	FIREICE_ObjType_HammerBot_Hammer,
	FIREICE_ObjType_HammerBot_Wheels,
	FIREICE_ObjType_HammerBot_Chunk_Body,
	FIREICE_ObjType_HammerBot_Chunk_Hammer,
	FIREICE_ObjType_HammerBot_Chunk_Wheel,

	FIREICE_ObjType_DrillBot_Body,
	FIREICE_ObjType_DrillBot_Drill,
	FIREICE_ObjType_DrillBot_Wheels,
	FIREICE_ObjType_DrillBot_Chunk_Drill,
	FIREICE_ObjType_DrillBot_Chunk_Wheel,
	
	FIREICE_ObjType_SwingerBot_Body,
	FIREICE_ObjType_SwingerBot_Treads,
	FIREICE_ObjType_SwingerBot_Pivot,
	FIREICE_ObjType_SwingerBot_SmallGear,
	FIREICE_ObjType_SwingerBot_Mace,
	FIREICE_ObjType_SwingerBot_Chunk_BigGear,
	FIREICE_ObjType_SwingerBot_Chunk_SmallGear,
	FIREICE_ObjType_SwingerBot_Chunk_Mace,
	FIREICE_ObjType_SwingerBot_Chunk_Pivot,
	FIREICE_ObjType_SwingerBot_Chunk_Tread,

	
	FIREICE_ObjType_Icicle,

	FIREICE_ObjType_ZipLinePost,
	FIREICE_ObjType_ZipLinePully,
	
	FIREICE_ObjType_Stone_Blance,
	FIREICE_ObjType_Stone_Monolith,
	FIREICE_ObjType_Stone_Henge,
	FIREICE_ObjType_Stone_Balance2,
	FIREICE_ObjType_Stone_Donut,
	FIREICE_ObjType_Stone_Claw,
	FIREICE_ObjType_Stone_BlanceIce,
	FIREICE_ObjType_Stone_MonolithIce,
	FIREICE_ObjType_Stone_HengeIce,
	FIREICE_ObjType_Stone_Balance2Ice,
	FIREICE_ObjType_Stone_DonutIce,
	FIREICE_ObjType_Stone_ClawIce,
	
	FIREICE_ObjType_PineTree,
	FIREICE_ObjType_SnowTree,
	
	FIREICE_ObjType_LavaPlatform,
	
	FIREICE_ObjType_RocketSled,
	
	FIREICE_ObjType_RockPost,
	FIREICE_ObjType_IcePost,
	
	FIREICE_ObjType_Blobule,
	FIREICE_ObjType_BlobDroplet

	

};

/******************* SAUCER *************************/

enum
{
	SAUCER_ObjType_Saucer,
	SAUCER_ObjType_PeopleHut,

	SAUCER_ObjType_Beemer,
	SAUCER_ObjType_BeemerBeam,
	
	SAUCER_ObjType_RailGun,
	SAUCER_ObjType_RailGunBeam,
	
	SAUCER_ObjType_TurretBase,
	SAUCER_ObjType_Turret,
	
	SAUCER_ObjType_DishBase,
	SAUCER_ObjType_Dish	
};

/******************* BRAIN BOSS *************************/

enum
{
	BRAINBOSS_ObjType_Cyc,
	BRAINBOSS_ObjType_BrainCore,
	BRAINBOSS_ObjType_LeftBrain,
	BRAINBOSS_ObjType_RightBrain,
	BRAINBOSS_ObjType_NeuronStrand,
	BRAINBOSS_ObjType_BrainPort,
	BRAINBOSS_ObjType_FencePost
};

/******************* HIGH SCORES *************************/

enum
{
	HIGHSCORES_ObjType_Cyc,
};


/******************* ZAFFIRA *************************/
//
// zaffira.bg3d has the same objects as the jungle, then these (see NEW_OBJECTS in tools/make_scenery.py)
//

enum
{
	ZAFFIRA_ObjType_FloatingIsland0 = 27,
	ZAFFIRA_ObjType_FloatingIsland1,
	ZAFFIRA_ObjType_FloatingIsland2,
	ZAFFIRA_ObjType_GreatTree,
	ZAFFIRA_ObjType_GlowCap,
	ZAFFIRA_ObjType_SpiralPlant,
	ZAFFIRA_ObjType_Crystal,
	ZAFFIRA_ObjType_GateArch,
	ZAFFIRA_ObjType_MapSign,
};


/******************* RUBINA *************************/
//
// rubina.bg3d: see OBJECTS in tools/make_rubina_models.py
//

enum
{
	RUBINA_ObjType_Facade,
	RUBINA_ObjType_Tower,
	RUBINA_ObjType_Door,
	RUBINA_ObjType_Ceiling,
	RUBINA_ObjType_CaveDome,
	RUBINA_ObjType_Shaft,
	RUBINA_ObjType_Tank,
	RUBINA_ObjType_BrokenTank,
	RUBINA_ObjType_Console,
	RUBINA_ObjType_Lamp,
	RUBINA_ObjType_BigTank,
	RUBINA_ObjType_Platform,
	RUBINA_ObjType_CrackedPlatform,
	RUBINA_ObjType_Emitter,
	RUBINA_ObjType_Beam,
	RUBINA_ObjType_Eyeball,
	RUBINA_ObjType_Chute,
	RUBINA_ObjType_FloorCell,
	RUBINA_ObjType_Acid,
	RUBINA_ObjType_LightCone,
	RUBINA_ObjType_MirrorBall,
	RUBINA_ObjType_Rubble,
};


/******************* SMERALDA *************************/
//
// See OBJECTS in tools/make_smeralda_models.py
//

enum
{
	SMERALDA_ObjType_Sky,
	SMERALDA_ObjType_Tomato,
	SMERALDA_ObjType_Eggplant,
	SMERALDA_ObjType_Banana,
	SMERALDA_ObjType_Watermelon,
	SMERALDA_ObjType_Carrot,
	SMERALDA_ObjType_Wheat,
	SMERALDA_ObjType_Barn,
	SMERALDA_ObjType_Scarecrow,
	SMERALDA_ObjType_Boulder,
	SMERALDA_ObjType_Crystals,
	SMERALDA_ObjType_Barrier,
	SMERALDA_ObjType_Beam,
};


/******************* AMBRA *************************/
//
// See OBJECTS in tools/make_ambra_models.py
//

enum
{
	AMBRA_ObjType_Sky,
	AMBRA_ObjType_Dome,
	AMBRA_ObjType_Panel,
	AMBRA_ObjType_Plug,
	AMBRA_ObjType_Console,
	AMBRA_ObjType_Button,
	AMBRA_ObjType_Crag,
	AMBRA_ObjType_Spire,
	AMBRA_ObjType_Meteor,
	AMBRA_ObjType_WormHead,
	AMBRA_ObjType_WormBody,
	AMBRA_ObjType_GolemBody,
	AMBRA_ObjType_GolemArm,
	AMBRA_ObjType_GolemFoot,
	AMBRA_ObjType_Stone,
	AMBRA_ObjType_SmallRock,
	AMBRA_ObjType_Bomb,
	AMBRA_ObjType_Beam,
	AMBRA_ObjType_Marker,
	AMBRA_ObjType_HomeAsteroid,
	AMBRA_ObjType_Mound,
	AMBRA_ObjType_WholeDome,						// without the way in: for the arrival movie
};


/******************* OPALE *************************/
//
// See OBJECTS in tools/make_opale_models.py
//

enum
{
	OPALE_ObjType_Sky,
	OPALE_ObjType_Maze,
	OPALE_ObjType_Lab,
	OPALE_ObjType_Ceiling,
	OPALE_ObjType_Shell,
	OPALE_ObjType_Brain,
	OPALE_ObjType_Beam,
	OPALE_ObjType_Arch,
	OPALE_ObjType_Door,
	OPALE_ObjType_Barrier,
	OPALE_ObjType_Screen,
	OPALE_ObjType_Table,
	OPALE_ObjType_Jar,
	OPALE_ObjType_Console,
	OPALE_ObjType_Metronome,
	OPALE_ObjType_Arm,
	OPALE_ObjType_Blocks,
	OPALE_ObjType_Cheese,
	OPALE_ObjType_Hourglass,
	OPALE_ObjType_Crystals,
	OPALE_ObjType_Pearl,
	OPALE_ObjType_Ship,
	OPALE_ObjType_ShipBeam,
	OPALE_ObjType_Incoming,			// pictures on the big screen
	OPALE_ObjType_Son,
	OPALE_ObjType_Creature,
	OPALE_ObjType_SonsShip,
};

/******************* SON'S SHIP *************************/

// See OBJECTS in tools/make_ship_models.py

enum
{
	SONSHIP_ObjType_Room,
	SONSHIP_ObjType_Ribs,
	SONSHIP_ObjType_Door,
	SONSHIP_ObjType_Frames,
	SONSHIP_ObjType_Windows,
	SONSHIP_ObjType_Column,
	SONSHIP_ObjType_Console,
	SONSHIP_ObjType_Tank,
	SONSHIP_ObjType_Eye,
	SONSHIP_ObjType_Beam,
	SONSHIP_ObjType_Lid,
	SONSHIP_ObjType_Hole,
	SONSHIP_ObjType_Portrait,
	SONSHIP_ObjType_Leaf,
	SONSHIP_ObjType_Vault,
	SONSHIP_ObjType_Hall,
	SONSHIP_ObjType_Ring,
	SONSHIP_ObjType_RingRibs,
	SONSHIP_ObjType_Control,
	SONSHIP_ObjType_ControlRibs,
	SONSHIP_ObjType_View,
	SONSHIP_ObjType_RingWindow,
	SONSHIP_ObjType_BrainPort,
	SONSHIP_ObjType_Symbol0,
	SONSHIP_ObjType_Symbol1,
	SONSHIP_ObjType_Symbol2,
	SONSHIP_ObjType_Symbol3,
	SONSHIP_ObjType_Symbol4,
	SONSHIP_ObjType_Symbol5,
	SONSHIP_ObjType_Clockwise,
	SONSHIP_ObjType_Counter,
	SONSHIP_ObjType_Bust,
	SONSHIP_ObjType_Shuttle,
	SONSHIP_ObjType_Throne,
	SONSHIP_ObjType_Wheel,
	SONSHIP_ObjType_WheelStand,
};


/******************* STORM *************************/

enum
{
	STORM_ObjType_Sky,
	STORM_ObjType_Cluster,
	STORM_ObjType_Spires,
	STORM_ObjType_Flowers,
	STORM_ObjType_Monolith,
	STORM_ObjType_Pylon,
	STORM_ObjType_Rod,
	STORM_ObjType_Spikes,
	STORM_ObjType_Capacitor,
	STORM_ObjType_Wreck,
	STORM_ObjType_GatePost,
	STORM_ObjType_Platform,
	STORM_ObjType_Plate,
	STORM_ObjType_Prism,
	STORM_ObjType_PrismHead,
	STORM_ObjType_Urchin,
	STORM_ObjType_Jelly,
	STORM_ObjType_Tentacles,
	STORM_ObjType_Dais,
	STORM_ObjType_Emitter,
	STORM_ObjType_Banner,
	STORM_ObjType_Desk,
	STORM_ObjType_Ship,
	STORM_ObjType_ShipBeam,
};


/******************* THRONE *************************/

enum
{
	THRONE_ObjType_Sky,
	THRONE_ObjType_Hall,
	THRONE_ObjType_Outside,
	THRONE_ObjType_Column,
	THRONE_ObjType_Leaf,
	THRONE_ObjType_Balcony,
	THRONE_ObjType_Core,
	THRONE_ObjType_LeftBrain,
	THRONE_ObjType_RightBrain,
	THRONE_ObjType_Crown,
	THRONE_ObjType_Shuttle,
	THRONE_ObjType_Spot,
	THRONE_ObjType_Cluster,
	THRONE_ObjType_Spires,
	THRONE_ObjType_Monolith,
	THRONE_ObjType_Banner,
	THRONE_ObjType_Ship,
	THRONE_ObjType_ShipBeam,
};


/******************* ROME *************************/

enum
{
	ROME_ObjType_Sky,
	ROME_ObjType_Colosseum,
	ROME_ObjType_ArchTriple,
	ROME_ObjType_ArchTitus,
	ROME_ObjType_ArchSevere,
	ROME_ObjType_VenusTemple,
	ROME_ObjType_Basilica,
	ROME_ObjType_Faustina,
	ROME_ObjType_Vesta,
	ROME_ObjType_Castor,
	ROME_ObjType_Curia,
	ROME_ObjType_Saturn,
	ROME_ObjType_Phocas,
	ROME_ObjType_TrajanColumn,
	ROME_ObjType_Markets,
	ROME_ObjType_Vittoriano,
	ROME_ObjType_PalazzoVenezia,
	ROME_ObjType_Generali,
	ROME_ObjType_Church,
	ROME_ObjType_Tower,
	ROME_ObjType_Ruins,
	ROME_ObjType_Palazzo1,
	ROME_ObjType_Palazzo2,
	ROME_ObjType_Palazzo3,
	ROME_ObjType_Pine,
	ROME_ObjType_Cypress,
	ROME_ObjType_Lamp,
	ROME_ObjType_Stump,
	ROME_ObjType_Capital,
	ROME_ObjType_Car,
	ROME_ObjType_Bench,
};


/******************* MONSTER (level 10, group CLASSICS) *********************/

enum
{
	MONSTER_ObjType_Body,
	MONSTER_ObjType_Brain,
	MONSTER_ObjType_Helmet,
	MONSTER_ObjType_Glass,
	MONSTER_ObjType_Eye,
	MONSTER_ObjType_LidTop,
	MONSTER_ObjType_LidBottom,
	MONSTER_ObjType_Tanks,
	MONSTER_ObjType_Fluid,
	MONSTER_ObjType_Skin,
	MONSTER_ObjType_Plasma,
	MONSTER_ObjType_Spawn,
	MONSTER_ObjType_Goo,
	MONSTER_ObjType_Meteor,
};


/******************* LEVEL INTRO *************************/

enum
{
	INTRO_ObjType_EnemySaucer_Top,
	INTRO_ObjType_IceSaucer,

	INTRO_ObjType_Star,
	INTRO_ObjType_PlanetGlow,

	INTRO_ObjType_Earth,
	INTRO_ObjType_EarthClouds,

	INTRO_ObjType_Blob,
	INTRO_ObjType_BlobClouds,

	INTRO_ObjType_Apoc,
	INTRO_ObjType_ApocClouds,

	INTRO_ObjType_Cloud,
	INTRO_ObjType_CloudClouds,

	INTRO_ObjType_Jungle,
	INTRO_ObjType_JungleClouds,

	INTRO_ObjType_Fire,
	INTRO_ObjType_FireClouds,

	INTRO_ObjType_Saucer,
	INTRO_ObjType_SaucerClouds,

	INTRO_ObjType_X,
	INTRO_ObjType_XClouds,

	INTRO_ObjType_Zaffira,
	INTRO_ObjType_ZaffiraClouds,

	INTRO_ObjType_Rubina,
	INTRO_ObjType_RubinaClouds,

	INTRO_ObjType_Smeralda,
	INTRO_ObjType_SmeraldaClouds,

	INTRO_ObjType_Ambra,
	INTRO_ObjType_AmbraRing,

	INTRO_ObjType_Opale,
	INTRO_ObjType_OpaleClouds,

	INTRO_ObjType_SonShip,
};
