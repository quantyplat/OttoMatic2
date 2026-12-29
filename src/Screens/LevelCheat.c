// OTTO MATIC LEVEL SELECT SCREEN
// (C) 2021 Iliyas Jorio
// This file is part of Otto Matic. https://github.com/jorio/ottomatic

#include "game.h"

int DoLevelCheatDialog(void (*backgroundDrawRoutine)(void))
{
	static const MenuItem kLevelCheatMenu[] =
	{
		{.type=kMenuItem_Title,		.text=STR_LEVEL_CHEAT},
		{.type=kMenuItem_Spacer},
		{.type=kMenuItem_Pick,		.text=STR_LEVEL_11,		.pick=LEVEL_NUM_ZAFFIRA},
		{.type=kMenuItem_Pick,		.text=STR_LEVEL_12,		.pick=LEVEL_NUM_RUBINA},
		{.type=kMenuItem_Pick,		.text=STR_LEVEL_13,		.pick=LEVEL_NUM_SMERALDA},
		{.type=kMenuItem_Pick,		.text=STR_LEVEL_14,		.pick=LEVEL_NUM_AMBRA},
		{.type=kMenuItem_Pick,		.text=STR_LEVEL_15,		.pick=LEVEL_NUM_OPALE},
		{.type=kMenuItem_Pick,		.text=STR_LEVEL_16,		.pick=LEVEL_NUM_SONSHIP},
		{.type=kMenuItem_Pick,		.text=STR_LEVEL_17,		.pick=LEVEL_NUM_STORM},
		{.type=kMenuItem_Pick,		.text=STR_LEVEL_18,		.pick=LEVEL_NUM_THRONE},
		{.type=kMenuItem_Pick,		.text=STR_LEVEL_19,		.pick=LEVEL_NUM_TUNNEL},
		{.type=kMenuItem_Pick,		.text=STR_LEVEL_20,		.pick=LEVEL_NUM_ROME},
		{.type=kMenuItem_END_SENTINEL},
	};

	return StartMenu(kLevelCheatMenu, nil, nil, backgroundDrawRoutine);
}
