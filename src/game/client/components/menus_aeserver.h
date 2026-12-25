/* AnnoeuLan Edition - the state of the server window, shared by menus_aeserver.cpp and menus_aetour.cpp */
#ifndef GAME_CLIENT_COMPONENTS_MENUS_AESERVER_H
#define GAME_CLIENT_COMPONENTS_MENUS_AESERVER_H

#include <base/system.h>
#include <engine/graphics.h>
#include <engine/shared/ae_process.h>
#include <engine/shared/protocol.h>
#include <game/ae_tournament.h>

enum
{
	NUM_MODES=6,
	MAX_MAPS=128,
	MAX_ROTATION=700, // sv_maprotation has 768 characters

	PAGE_SETUP=0,
	PAGE_RUNNING,

	CONFIRM_NONE=0,
	CONFIRM_STOP,
	CONFIRM_CLOSE,
	CONFIRM_OVERWRITE, // a tournament which isn't finished
	CONFIRM_REPLAY,
	CONFIRM_FORFEIT,
	CONFIRM_END,
};

struct CAeServerMode
{
	const char *m_pType;
	const char *m_pIcon;
	const char *m_pName;
	bool m_Teams;
	bool m_Classes;
	const char *m_pMap;
	const char *m_pRotation;
	int m_Score;
	int m_ScoreStep;
};

extern const CAeServerMode gs_aAeServerModes[NUM_MODES];

enum
{
	NUM_MAP_THEMES=5, // the last one is unknown

	MAP_FILTER_ORIGIN=0,
	MAP_FILTER_SIZE,
	MAP_FILTER_THEME,
	MAP_FILTER_TYPE,
	NUM_MAP_FILTERS,
};

struct CAeServerMap
{
	char m_aName[64]; // of the file
	char m_aTitle[80]; // for people
	bool m_Custom;
	int m_Theme;
	int m_Size; // 0 = small, 2 = big
	bool m_Loaded;
	bool m_Valid;
	bool m_Flags; // has both flag stands
	IGraphics::CTextureHandle m_Texture;
	float m_Aspect;
	int m_CardID;
	int m_RotationID;

	bool operator<(const CAeServerMap &Other) const { return str_comp_nocase(m_aTitle, Other.m_aTitle) < 0; }
};

struct CAeServerPlayer
{
	int m_ID;
	int m_Ingame;
	int m_Team;
	int m_Class;
	int m_Score;
	char m_aName[64];
};

struct CAeServerWindow
{
	enum
	{
		MAX_RESULTS=64,
		MAX_RESULT_LINES=160, // seven matches with 32 people
	};

	// choices
	int m_Mode;
	int m_Classes;
	char m_aaMap[NUM_MODES][64];
	char m_aaRotation[NUM_MODES][MAX_ROTATION];
	int m_aScore[NUM_MODES];
	int m_TimeLimit;
	int m_Warmup;
	int m_MaxPlayers;
	int m_TeamDamage;
	int m_TeamBalance;
	int m_Powerups;
	int m_Votes;
	int m_InstantClass;
	int m_ClassLimit;
	int m_Selfheal;
	int m_Destructible;
	int m_Bots;
	int m_BotLevel;
	int m_ZoneTime;
	int m_Port;
	char m_aName[64];
	char m_aPassword[32];
	char m_aAdminPassword[32];

	// maps
	CAeServerMap m_aMaps[MAX_MAPS];
	int m_NumMaps;
	int m_aMapFilter[NUM_MAP_FILTERS]; // 0 = all
	int m_NextLoad;

	// running server
	int m_Page;
	int m_Confirm;
	CAeProcess m_Process;
	bool m_Online;
	bool m_Stopping;
	int64 m_StopTime;
	int64 m_StartTime;
	int m_StartedMode;
	int m_StartedBots; // of the running server
	int m_StartedBotLevel;
	int64 m_BotsTime; // last change in this window
	int m_StartedPort;
	bool m_StartedClasses;
	bool m_HasPassword;
	char m_aFailure[16];
	char m_aCurrentMap[64];
	char m_aWantedMap[64];
	CAeServerPlayer m_aPlayers[MAX_CLIENTS];
	int m_NumPlayers;
	CAeServerPlayer m_aNewPlayers[MAX_CLIENTS];
	int m_NumNewPlayers;
	char m_aNewMap[64];
	char m_aaAddresses[4][32];
	int m_NumAddresses;
	int64 m_AddressTime;

	char m_aMessage[256];
	bool m_CloseNow;

	// tournament, menus_aetour.cpp
	int m_Tab; // 0 = free game, 1 = tournament
	CAeTournament m_TourSetup; // the choices
	int m_TourMatch; // selected for the choice of a map
	CAeTournament m_TourSaved; // the file
	bool m_CanResume;
	bool m_StartedTour;
	CAeTournament m_Tour; // what the server says
	CAeTournament m_NewTour;
	bool m_TourOnline;
	bool m_NewTourOnline;
	int m_aLive[6]; // pause, seconds, can start, missing players, seconds of the pause, sudden death
	int m_aNewLive[6];
	int m_aNewTourClient[CAeTournament::MAX_PEOPLE];
	int m_aTourClient[CAeTournament::MAX_PEOPLE]; // place on the server of everybody in the list
	int m_TourList; // ranking or players
	int m_EditMatch; // -1 = none
	char m_aaEditScore[2][8];
	char m_aaEditPoints[CAeTournament::MAX_PEOPLE][8]; // a match without teams

	// finished tournaments
	bool m_ShowResults;
	char m_aaResults[MAX_RESULTS][CAeTournament::DATE_SIZE]; // the last one first
	int m_NumResults;
	int m_Result; // selected
	char m_aaResultLines[MAX_RESULT_LINES][256];
	int m_NumResultLines;
	char m_aaEditTeams[CAeTournament::MAX_TEAMS][CAeTournament::NAME_SIZE];
};

// menus_aeserver.cpp
bool AeFitsMode(int Mode, bool Flags);
int AeModeIndex(const char *pType); // -1 = unknown
const char *AeQuoted(char *pDst, int Size, const char *pSrc); // safe between quotes in a config
void AeStart(CAeServerWindow *p, class IStorage *pStorage, bool Tournament);
void AeStop(CAeServerWindow *p);
int AeNumHumans(const CAeServerWindow *p);

// menus_aetour.cpp
void AeTourCheckMaps(CAeServerWindow *p);
void AeTourLoad(CAeServerWindow *p, class IStorage *pStorage); // looks for an unfinished tournament
void AeTourListResults(CAeServerWindow *p, class IStorage *pStorage);
void AeTourParseLine(CAeServerWindow *p, const char *pLine);

#endif
