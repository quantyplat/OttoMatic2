//
// main.h
//

#pragma once
  
#define	GAME_FOV		1.2f


enum
{
	LEVEL_NUM_FARM = 0,
	LEVEL_NUM_BLOB,
	LEVEL_NUM_BLOBBOSS,
	LEVEL_NUM_APOCALYPSE,
	LEVEL_NUM_CLOUD,
	LEVEL_NUM_JUNGLE,
	LEVEL_NUM_JUNGLEBOSS,
	LEVEL_NUM_FIREICE,
	LEVEL_NUM_SAUCER,
	LEVEL_NUM_BRAINBOSS,

	LEVEL_NUM_ZAFFIRA,				// new levels go after this one, in the order they are played
	LEVEL_NUM_RUBINA,
	LEVEL_NUM_SMERALDA,
	LEVEL_NUM_AMBRA,
	LEVEL_NUM_OPALE,
	LEVEL_NUM_SONSHIP,
	LEVEL_NUM_STORM,
	LEVEL_NUM_THRONE,
	LEVEL_NUM_TUNNEL,				// no terrain: see Tunnel.c
	LEVEL_NUM_ROME,

	NUM_LEVELS
};

#define	FIRST_LEVEL		LEVEL_NUM_ZAFFIRA		// the game is made of the levels from here to the last one

//=================================================

extern	void ToolBoxInit(void);
void MoveEverything(void);
void InitDefaultPrefs(void);
void DrawArea(void);
void GameMain(void);
void InitArea(void);
void CleanupLevel(void);
