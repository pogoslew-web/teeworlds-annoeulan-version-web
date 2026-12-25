/* AnnoeuLan Edition - the tournament: schedule, teams, points, ranking and the saved file.
   Knows nothing about the network or the running game, the server (server/ae_tourhost.cpp) and
   the server window (client/components/menus_aetour.cpp) share it. The text lines of the file
   are also what the server sends to the window. */
#ifndef GAME_AE_TOURNAMENT_H
#define GAME_AE_TOURNAMENT_H

#include <base/system.h>

class CAeTournament
{
public:
	enum
	{
		FORMULA_SOLO=0, // everybody against everybody
		FORMULA_TEAMS, // fixed teams: each against each, then a final
		FORMULA_MIXED, // two new teams on every map
		NUM_FORMULAS,

		PHASE_LOBBY=0, // people join, teams are made
		PHASE_LOADING, // the map changes
		PHASE_WAIT, // everybody takes a place, the match starts soon
		PHASE_RUNNING,
		PHASE_RESULT, // the match is over
		PHASE_DONE, // podium

		MODE_DM=0,
		MODE_TDM,
		MODE_CTF,
		MODE_ZONE,
		NUM_MODES,

		MAX_PEOPLE=32,
		MAX_TEAMS=4,
		MAX_MATCHES=7,
		MAX_PLAYING=16,
		NAME_SIZE=64,
		LINE_SIZE=480, // fits into a line of the pipe

		DATE_SIZE=24,

		SIDE_NONE=-1, // didn't play, otherwise TEAM_RED or TEAM_BLUE
	};

	struct CPerson
	{
		char m_aName[NAME_SIZE];
		int m_Team; // FORMULA_TEAMS, -1 = none yet
		bool m_Out; // only watches
		bool m_Present; // connected at the moment, not saved
		int m_Adjust; // points given or taken by the organizer
	};

	struct CMatch
	{
		// chosen before
		int m_Mode;
		char m_aMap[NAME_SIZE];
		// FORMULA_TEAMS: teams of the two sides, -1 = not known yet
		int m_aTeams[2];
		// result
		bool m_Done;
		int m_aScore[2];
		int m_Forfeit; // side that gave up, -1 = none
		int m_aSide[MAX_PEOPLE];
		int m_aPoints[MAX_PEOPLE]; // personal score in the game
	};

	struct CRank
	{
		int m_ID; // person or team
		int m_Rank; // from 1, the same for equals
		int m_Points;
		int m_Gain; // out of the last match
		int m_Diff; // FORMULA_TEAMS: from -10 to 10 for each match, comparable between the modes
		int m_Played;
		int m_Won;
	};

	int m_Formula;
	int m_NumTeams;
	int m_NumMatches;
	int m_Minutes;
	int m_Classes;
	int m_ClassLimit; // same class in a team, 0 = no limit
	int m_AutoPause;

	char m_aDate[DATE_SIZE]; // of the start, like 2026-01-31_18-30-00, also the name of the file with the results
	int m_Phase;
	int m_Current; // match
	char m_aaTeamNames[MAX_TEAMS][NAME_SIZE];
	int m_aTeamAdjust[MAX_TEAMS];
	CPerson m_aPeople[MAX_PEOPLE];
	int m_NumPeople;
	CMatch m_aMatches[MAX_MATCHES];

	CAeTournament() { Reset(); }
	void Reset(); // default choices, nobody
	void ClearResults(); // back to the lobby, keeps people and choices
	void SetFormula(int Formula, int NumTeams, int NumMatches); // makes the schedule
	bool TeamFormula() const { return m_Formula == FORMULA_TEAMS; }
	bool HasFinal() const { return TeamFormula() && m_NumTeams > 2; }
	bool IsFinal(int Match) const { return HasFinal() && Match == m_NumMatches-1; }
	// shorter when half of the teams watch
	static int DefaultMinutes(int Formula, int NumTeams) { return Formula == FORMULA_TEAMS && NumTeams > 2 ? 6 : 8; }
	int TotalMinutes() const { return m_NumMatches*(m_Minutes+1); }

	// people
	int FindPerson(const char *pName) const;
	int AddPerson(const char *pName); // -1 = full
	void RemovePerson(int ID); // only in the lobby
	int NumActive() const;
	int TeamSize(int Team) const;
	int SmallestTeam() const;
	void DrawTeams(unsigned Seed); // new fixed teams
	void FillTeams(); // gives a team to everybody without one
	const char *CannotStart() const; // 0 = ready

	// matches
	void PrepareMatch(unsigned Seed); // teams or sides of the current match
	int SideOf(int Person, int Match) const; // SIDE_NONE = watches
	void SetResult(int Red, int Blue, int Forfeit); // for the current match
	void Unplay(int Match); // forgets this match and the final behind it
	bool CorrectScore(int Match, int Red, int Blue);
	bool CorrectPoints(int Match, int Person, int Points); // FORMULA_SOLO: score in the game
	void SideName(int Match, int Side, char *pBuf, int Size) const;
	void MatchTitle(int Match, char *pBuf, int Size) const;

	// points
	int PersonPoints(int Person, int Match) const;
	int Ranking(CRank *pRanks) const; // sorted, returns the number
	int BestPlayer(int *pTitles) const; // most often the best one of a match, -1 = nobody
	static int SoloPoints(int Rank);

	// text
	typedef void (*FLine)(const char *pLine, void *pUser);
	void Write(FLine pfnLine, void *pUser) const;
	bool ReadLine(const char *pLine); // false = not one of our lines
	bool Check(); // after reading all lines, false = unusable

	static void CopyName(char *pDst, const char *pSrc); // NAME_SIZE
	static const char *ModeType(int Mode); // value of sv_gametype
	static const char *FileName() { return "tournoi.txt"; }
	bool Save(class IStorage *pStorage) const;
	bool Load(class IStorage *pStorage);

	// results to read and to keep
	static const char *ResultFolder() { return "resultats"; }
	static bool ValidDate(const char *pDate);
	static void ResultFile(char *pBuf, int Size, const char *pDate) { str_format(pBuf, Size, "%s/tournoi_%s.txt", ResultFolder(), pDate); }
	static void FormatDate(char *pBuf, int Size, const char *pDate);
	void Report(FLine pfnLine, void *pUser) const;
	bool SaveReport(class IStorage *pStorage) const;

private:
	void SetTeamsOfMatches();
	bool LoadFile(class IStorage *pStorage, const char *pName);
	static const char *TempName() { return "tournoi.tmp"; }
	int MatchBest(int Match, int Side) const; // best personal score, 0 = nobody
};

#endif
