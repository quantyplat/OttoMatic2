//
// miscscreens.h
//

#define	NUM_SCORES		15
#define	MAX_NAME_LENGTH	24

typedef struct
{
	char			name[MAX_NAME_LENGTH+1];
	uint32_t		score;
}HighScoreType;

#define	DARKEN_PANE_Z	450.0f

enum
{
	FILE_SCREEN_TYPE_LOAD,
	FILE_SCREEN_TYPE_SAVE,
};


void PausedUpdateCallback(void);
void DoPaused(void);

void DoLegalScreen(void);
void DoMainMenuScreen(void);
int DoLevelCheatDialog(void (*backgroundDrawRoutine)(void));
void DoLevelIntro(void);
void DoBonusScreen(void);

void NewScore(void);
ObjNode* SetupHighScoreTableObjNodes(ObjNode* chainTail, int returnNth);
void LoadHighScores(void);
void ClearHighScores(void);

void DoLoseScreen(void);
void DoWinScreen(void);

void DrawDarkenPane(ObjNode *theNode);
void MoveCredits(ObjNode *text);

void DoSettingsOverlay(void (*updateRoutine)(void),
					   void (*backgroundDrawRoutine)(void));

bool DoFileScreen(int fileScreenType, void (*backgroundDrawRoutine)(void));

void DoWarpCheat(void);


		/* STORY */

enum
{
	STORY_BRIEFING,				// from the Earth, before the first level
	STORY_REPORT,				// from Otto, after Zaffira
	NUM_STORIES
};

void DoStoryScreen(int story);
void DoPrologue(void);							// what happened in the first game, before a new one starts
extern Boolean gFilming;
extern OGLPoint3D gFilmStart;
void DoAmbraArrival(void);
void DoAmbraEscape(void);
void DoShipReturn(void);
void SetAxes(ObjNode* n, OGLVector3D x, OGLVector3D y, OGLVector3D z);		// the axes of an object, without angles
void DrawFlame(OGLPoint3D p, OGLVector3D back, OGLVector3D x, OGLVector3D y, float r, float length, OGLColorRGBA in, OGLColorRGBA out);
void MakeWhiteFlash(void);
void WrapText(const char* text, float maxWidth, char* out, size_t outSize);		// width in font units
