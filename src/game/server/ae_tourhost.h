/* AnnoeuLan Edition - runs a tournament on the server: places the players, starts and ends the
   matches, changes the maps. Lives as long as the server, the game around it is made new with every map. */
#ifndef GAME_SERVER_AE_TOURHOST_H
#define GAME_SERVER_AE_TOURHOST_H

#include <engine/console.h>
#include <engine/shared/protocol.h>
#include <game/ae_tournament.h>

class CAeTourHost
{
public:
	CAeTourHost(class CGameContext *pGameServer);

	static void RegisterCommands(class CGameContext *pGameServer);

	void OnInit(class IStorage *pStorage); // after every change of the map
	void Tick();
	void OnDrop(int ClientID);
	void OnMatchStart(); // the countdown begins
	void OnResultOver(); // called again and again when the time of the result is over

	bool Enabled() const { return m_Enabled; }
	bool Active() const { return m_Enabled && m_T.m_Phase != CAeTournament::PHASE_LOBBY; }
	bool TeamsLocked() const { return Active() && !m_Free; }
	bool ShowsRanking() const { return Active() && m_Panel != PANEL_MATCH; }
	void WriteState(void (*pfnLine)(const char *pLine, void *pUser), void *pUser) const; // for the server window

private:
	enum
	{
		// kinds of the message Sv_AeTour
		PANEL_NONE=0,
		PANEL_MATCH,
		PANEL_RANKING,
		PANEL_PODIUM,
		PANEL_NOTICE, // for a few seconds, never in m_Panel

		// seconds
		TIME_WARMUP=20,
		TIME_AGAIN=8, // the same match once more
		TIME_MISSING=45, // for those who are still loading the map
		TIME_DROPPED=60,
		TIME_NOTICE=60, // before the end, for the teams of the next match
		TIME_AWARDS=9,
		TIME_RESULT=20, // awards and ranking
		TIME_PODIUM=45,
		TIME_EXTRA=300, // sudden death in the final
		TIME_LOAD=3,

		PERSON_UNKNOWN=-1,
		PERSON_FULL=-2,
	};

	class CGameContext *m_pGameServer;
	class IStorage *m_pStorage;
	class CGameContext *GameServer() const { return m_pGameServer; }
	class IServer *Server() const;
	class CConfig *Config() const;
	class IGameController *Controller() const;

	CAeTournament m_T;
	bool m_Started; // OnInit was called once
	bool m_Enabled;
	bool m_Hold; // paused by the organizer, in every phase
	bool m_AutoPaused; // somebody lost the connection
	bool m_Countdown; // PHASE_WAIT
	bool m_Free; // after the podium
	bool m_Fallback; // the map couldn't be loaded
	bool m_Noticed; // the teams of the next match know it
	int m_Panel;
	int m_Count; // ticks of this phase, goes on during a pause
	bool m_aWatched[MAX_CLIENTS]; // follows somebody since the arrival on this map
	int m_aPerson[MAX_CLIENTS];
	int m_aLast[MAX_CLIENTS]; // the person before the map changed
	int m_aClient[CAeTournament::MAX_PEOPLE];
	bool m_aExpected[CAeTournament::MAX_PEOPLE]; // was here before the map changed
	bool m_aDropped[CAeTournament::MAX_PEOPLE]; // had its pause in this match
	char m_aaAddress[CAeTournament::MAX_PEOPLE][48];

	int Seconds(int s) const;
	unsigned Seed() const;
	void SetPhase(int Phase);
	void Save();
	void ApplyConfig();
	void Reload(); // the map of the current match
	void Expect();
	void LoadMatch(bool Prepare);
	void Finish(int Forfeit);
	void Podium();
	void Continue();
	void PointsChanged();
	bool Ready(int *pMissing) const;

	bool IsClient(int ClientID) const;
	void ForgetClients();
	void LinkClients();
	int FindClient(int ClientID, const char *pName, const char *pAddress) const;
	void UniqueName(char *pBuf, const char *pName) const;
	void RemovePerson(int ID);
	void PlacePlayers();
	bool Watch(int ClientID);
	int WantedTeam(int Person) const;

	void Announce(const char *pText);
	void Tell(int ClientID, const char *pText);
	void NoticeNext();
	bool PlaysNext(int Person) const; // fixed teams
	void SaveReport();
	void SendPanel(int ClientID); // -1 = everybody
	void SendPanelTo(int ClientID);
	int TeamFace(int Team) const;

	int PersonArg(IConsole::IResult *pResult, int Index) const;
	static void ConStart(IConsole::IResult *pResult, void *pUser);
	static void ConPause(IConsole::IResult *pResult, void *pUser);
	static void ConNext(IConsole::IResult *pResult, void *pUser);
	static void ConReplay(IConsole::IResult *pResult, void *pUser);
	static void ConForfeit(IConsole::IResult *pResult, void *pUser);
	static void ConScore(IConsole::IResult *pResult, void *pUser);
	static void ConPoints(IConsole::IResult *pResult, void *pUser);
	static void ConAdjust(IConsole::IResult *pResult, void *pUser);
	static void ConOut(IConsole::IResult *pResult, void *pUser);
	static void ConRemove(IConsole::IResult *pResult, void *pUser);
	static void ConTeam(IConsole::IResult *pResult, void *pUser);
	static void ConDraw(IConsole::IResult *pResult, void *pUser);
	static void ConName(IConsole::IResult *pResult, void *pUser);
	static void ConEnd(IConsole::IResult *pResult, void *pUser);
	static void ConNew(IConsole::IResult *pResult, void *pUser);

#if defined(CONF_AE_SELFTEST)
	friend struct CAeTourTest;
#endif
};

#endif
