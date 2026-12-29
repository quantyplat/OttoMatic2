//
// gorgoplasm.h: the last monster (Enemy_Gorgoplasm.c), the places where it fights (Rome.c) and the newspapers of the ending (NewsScreen.c)
//

#pragma once

#define	NUM_FINAL_PHASES	4

		/* ENEMY_GORGOPLASM.C */

void InitGorgoplasm(void);
ObjNode* MakeGorgoplasm(float x, float z);							// curled up, asleep
void WakeGorgoplasm(void);											// it unrolls and roars
void DropGorgoplasm(float x, float z);								// it falls from the sky
Boolean HasGorgoplasmLanded(void);
void StartGorgoplasmPhase(int phase);								// 0..3: full health of that phase, and it fights
void ResetGorgoplasm(float x, float z);								// Otto died: back there, it waits
void UpdateGorgoplasmThings(void);									// puddles on the ground
void ClearGorgoplasmThings(void);
Boolean IsGorgoplasmBeaten(void);									// in this phase
Boolean IsGorgoplasmGone(void);										// it has leapt away, or it has exploded
float GetGorgoplasmHealth(void);									// 0..1 of this phase
ObjNode* GetGorgoplasm(void);
Boolean IsGorgoplasmShielded(void);
extern const OGLColorRGBA kPlasmaGreen;

		/* ROME.C */

void KeepInRome(int phase, float* x, float* z, float margin);		// inside the place of that phase
Boolean IsFightInRome(void);
void AimCameraInRome(OGLVector2D* toCamera, float x, float z);
void KeepCameraInRome(OGLPoint3D* from);
float GetGorgoplasmScale(void);
Boolean IsInRome(int phase, float x, float z, float margin);
void RoadToPiazza(float s, float* x, float* z);						// a point of Via dei Fori, s units after its beginning
float WhereOnRoad(float x, float z);
#define	PIAZZA_X			(742 * MAP2UNIT_VALUE)
#define	PIAZZA_Z			(232 * MAP2UNIT_VALUE)

		/* NEWSSCREEN.C */

void DoNewsScreen(void);
