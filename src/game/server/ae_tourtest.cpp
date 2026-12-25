/* AnnoeuLan Edition - automatic test: the bots play whole tournaments (scripts/annoeulan_test.sh) */
#if defined(CONF_AE_SELFTEST)
#include <stdlib.h>

#include <base/math.h>
#include <engine/shared/config.h>
#include <engine/storage.h>

#include <game/annoeulan.h>

#include "ae_bots.h"
#include "ae_tourhost.h"
#include "gamecontext.h"
#include "gamecontroller.h"
#include "player.h"

typedef CAeTournament T;

static int s_Step = 0, s_Wait = 0, s_Fails = 0, s_LastMatch = -1, s_LastPhase = -1, s_Ticks = 0;

static void Check(bool Ok, const char *pWhat)
{
	dbg_msg("selftest", "SELFTEST %s tournament: %s", Ok ? "ok" : "FAIL", pWhat);
	s_Fails += !Ok;
}

struct CAeTourTest
{
	static void Exec(CGameContext *pGS, const char *pLine) { pGS->Console()->ExecuteLine(pLine); }

	// everybody has the place that the tournament says
	static bool PlacesOk(CGameContext *pGS)
	{
		CAeTourHost *h = pGS->m_pAeTour;
		int aNum[2] = {0, 0};
		for(int c = 0; c < MAX_CLIENTS; c++)
			if(pGS->m_apPlayers[c])
			{
				if(h->m_aPerson[c] < 0 || pGS->m_apPlayers[c]->GetTeam() != h->WantedTeam(h->m_aPerson[c]))
					return false;
				if(pGS->m_apPlayers[c]->GetTeam() >= 0)
					aNum[pGS->m_apPlayers[c]->GetTeam()]++;
			}
		if(h->m_T.m_Formula == T::FORMULA_SOLO)
			return aNum[0] >= 2;
		return aNum[0] && aNum[1] && absolute(aNum[0]-aNum[1]) <= 2;
	}

	// everything survives writing and reading
	static void Copy(const char *pLine, void *pUser)
	{
		if(!((T *)pUser)->ReadLine(pLine))
			Check(false, pLine);
	}

	static void CheckCopy(const T &a)
	{
		T b;
		a.Write(Copy, &b);
		T::CRank aA[T::MAX_PEOPLE], aB[T::MAX_PEOPLE];
		const int Num = a.Ranking(aA);
		Check(b.Check() && b.Ranking(aB) == Num && mem_comp(aA, aB, Num*sizeof(aA[0])) == 0 && a.BestPlayer(0) == b.BestPlayer(0), "same ranking after writing and reading");
	}

	static void Print(const T &t)
	{
		T::CRank aRanks[T::MAX_PEOPLE];
		const int Num = t.Ranking(aRanks);
		for(int i = 0; i < Num; i++)
			dbg_msg("selftest", "  %d. %s %d points, +%d, diff %d, played %d, won %d", aRanks[i].m_Rank, t.TeamFormula() ? t.m_aaTeamNames[aRanks[i].m_ID] : t.m_aPeople[aRanks[i].m_ID].m_aName,
				aRanks[i].m_Points, aRanks[i].m_Gain, aRanks[i].m_Diff, aRanks[i].m_Played, aRanks[i].m_Won);
	}

	static int SumOfPoints(const T &t)
	{
		T::CRank aRanks[T::MAX_PEOPLE];
		int Sum = 0;
		for(int i = t.Ranking(aRanks)-1; i >= 0; i--)
			Sum += aRanks[i].m_Points;
		return Sum;
	}

	static void CheckClasses(CGameContext *pGS)
	{
		if(!pGS->AeActive() || !pGS->m_pController->IsTeamplay())
			return;
		int aaNum[2][NUM_AE_CLASSES] = {{0}}, aFirst[2] = {-1, -1};
		for(int c = 0; c < MAX_CLIENTS; c++)
			if(pGS->m_apPlayers[c] && pGS->m_apPlayers[c]->GetTeam() >= 0)
			{
				aFirst[pGS->m_apPlayers[c]->GetTeam()] = c;
				aaNum[pGS->m_apPlayers[c]->GetTeam()][pGS->m_apPlayers[c]->m_AeNextClass]++;
			}
		for(int s = 0; s < 2; s++)
		{
			if(aFirst[s] < 0)
				continue;
			const int Places = pGS->AeClassPlaces(aFirst[s]);
			Check(Places >= 1, "limit of the classes");
			for(int k = 0; k < NUM_AE_CLASSES; k++)
			{
				Check(aaNum[s][k] <= Places, "not too many of a class");
				// the player can't get into a full class
				CPlayer *p = pGS->m_apPlayers[aFirst[s]];
				if(p->m_AeNextClass != k && aaNum[s][k] == Places)
				{
					const int Before = p->m_AeNextClass;
					pGS->AeSetClass(aFirst[s], k);
					Check(p->m_AeNextClass == Before, "a full class");
				}
			}
		}
	}

	static void Units();
	static void Tick(CGameContext *pGS);
};

void CAeTourTest::Units()
{
	// points and ranking with known results
	T t;
	char aName[32];
	for(int i = 0; i < 16; i++)
	{
		str_format(aName, sizeof(aName), "p%d", i);
		t.m_aPeople[t.AddPerson(aName)].m_Present = true;
	}
	t.PrepareMatch(1);
	for(int i = 0; i < 16; i++)
		t.m_aMatches[0].m_aPoints[i] = 20-(i == 1 ? 0 : i);
	t.SetResult(0, 0, -1);
	T::CRank r[T::MAX_PEOPLE];
	Check(t.Ranking(r) == 16 && r[0].m_Points == 15 && r[1].m_Points == 15 && r[0].m_Rank == 1 && r[1].m_Rank == 1 && r[2].m_Points == 10 && r[2].m_Rank == 3 && r[15].m_Points == 0, "points of the first formula, equals share a place");
	Check(t.CorrectPoints(0, 15, 50) && !t.CorrectPoints(0, 16, 1) && !t.CorrectPoints(1, 0, 1) && t.Ranking(r) == 16 && r[0].m_ID == 15 && r[0].m_Points == 15 && r[1].m_Points == 12, "corrected score of a person");
	t.CorrectPoints(0, 15, 5);
	t.m_aPeople[5].m_Adjust = 20;
	t.Ranking(r);
	Check(r[0].m_ID == 5 && r[0].m_Points == 26, "points given by the organizer");

	for(int NumTeams = 2; NumTeams <= 4; NumTeams++)
	{
		t.SetFormula(T::FORMULA_TEAMS, NumTeams, 0);
		t.ClearResults();
		t.DrawTeams(NumTeams*77);
		int aMet[4][4] = {{0}}, Min = 99, Max = 0;
		for(int k = 0; k < NumTeams; k++)
		{
			Min = min(Min, t.TeamSize(k));
			Max = max(Max, t.TeamSize(k));
		}
		Check(Max-Min <= 1, "fair size of the teams");
		for(int m = 0; m < t.m_NumMatches; m++)
		{
			t.m_Current = m;
			t.PrepareMatch(m+5);
			const int *a = t.m_aMatches[m].m_aTeams;
			if(t.IsFinal(m))
				Check(a[0] == 0 && a[1] == 1, "the best two teams are in the final");
			else
				aMet[min(a[0], a[1])][max(a[0], a[1])]++;
			// the team with the lower number wins, but the last one wins the final
			const int Red = t.IsFinal(m) ? 0 : a[0] < a[1] ? 300 : 100;
			t.SetResult(Red, 200, -1);
		}
		bool Ok = true;
		for(int a = 0; a < NumTeams; a++)
			for(int b = a+1; b < NumTeams; b++)
				Ok &= aMet[a][b] == (NumTeams == 2 ? 3 : 1);
		Check(Ok, "each team against each");
		const int Num = t.Ranking(r);
		Check(Num == NumTeams && r[0].m_ID == (NumTeams == 2 ? 0 : 1), "the final decides");
		if(NumTeams == 4)
			Check(r[1].m_ID == 0 && r[1].m_Points == 9 && r[2].m_ID == 2 && r[3].m_ID == 3 && r[3].m_Points == 0, "ranking of the teams");
		Check(NumTeams == 2 || !t.CorrectScore(t.m_NumMatches-1, 5, 5), "no draw in the final");
		CheckCopy(t);
	}
	// draws and equal points
	t.ClearResults();
	t.PrepareMatch(1);
	t.SetResult(4, 4, -1);
	t.m_Current = 1;
	t.PrepareMatch(1);
	t.SetResult(10, 5, -1);
	t.Ranking(r);
	Check(r[0].m_ID == 2 && r[0].m_Diff == 5 && r[1].m_Points == 1 && r[1].m_Rank == 2 && r[2].m_Rank == 2 && r[3].m_ID == 3 && r[3].m_Diff == -5, "draw and difference");

	// new teams on every map
	t.SetFormula(T::FORMULA_MIXED, 4, 5);
	t.ClearResults();
	int aaMates[16][16] = {{0}}, Most = 0;
	bool Fair = true;
	for(int m = 0; m < 5; m++)
	{
		t.m_Current = m;
		t.PrepareMatch(m*99+3);
		int Red = 0;
		for(int i = 0; i < 16; i++)
		{
			Red += t.SideOf(i, m) == 0;
			t.m_aMatches[m].m_aPoints[i] = i;
			for(int j = 0; j < i; j++)
				if(t.SideOf(i, m) == t.SideOf(j, m))
					Most = max(Most, ++aaMates[i][j]);
		}
		Fair &= Red == 8;
		t.SetResult(m, 2, -1);
	}
	Check(Fair && Most <= 4, "mixed teams");
	// 3 for each of the 8 winners or 1 for everybody, 2 for the best of each side
	Check(SumOfPoints(t) == 4*24+16+5*4, "points of the mixed teams");
	int Titles;
	Check(t.BestPlayer(&Titles) == 15 && Titles == 5, "best player");
	CheckCopy(t);

	// broken files
	T b;
	Check(b.ReadLine("tournament 1 1 4 7 6 1 1 0 0") && b.m_ClassLimit == 0 && b.ReadLine("tournament 1 1 4 7 6 1 1 0 0 3") && b.m_ClassLimit == 3, "file of an older version");
	Check(b.ReadLine("date 2026-01-31_18-30-00") && !b.ReadLine("date ../../x") && !b.ReadLine("date 2026-01-31_18-30-00x"), "date");
	Check(!b.ReadLine("tournament 1 2") && !b.ReadLine("person 5 0 0 0 0 x") && !b.ReadLine("match 9 0 0 0 0 0 0 0 dm1") && !b.ReadLine("played 0 99:0:1") && !b.ReadLine("team 7 0 x") && !b.ReadLine("nonsense"), "bad lines");
}

void CAeTourTest::Tick(CGameContext *pGS)
{
	CAeTourHost *h = pGS->m_pAeTour;
	T &t = h->m_T;
	const bool Second = str_comp(getenv("AE_TOURTEST"), "2") == 0;
	#define NEXT() do { s_Step++; s_Wait = 0; } while(0)
	s_Wait++;
	s_Ticks++;

	if(s_Step == 0)
	{
		if(!Second)
			Units();
		if(!h->Enabled())
		{
			Check(false, "file");
			exit(1);
		}
		if(Second)
		{
			Check(h->m_Hold && (t.m_Phase == T::PHASE_LOADING || t.m_Phase == T::PHASE_WAIT) && t.m_Current == min(3, t.m_NumMatches-1) && t.m_aMatches[t.m_Current-1].m_Done && !t.m_aMatches[t.m_Current].m_Done && t.m_NumPeople == 13, "goes on after a crash");
			Print(t);
			s_Step = 50;
		}
		else
			Exec(pGS, "sv_ae_bots 12");
		NEXT();
		return;
	}
	if(s_Ticks > 60000)
	{
		dbg_msg("selftest", "step %d phase %d match %d", s_Step, t.m_Phase, t.m_Current);
		Check(false, "too slow");
		exit(1);
	}

	// general rules
	if(t.m_Phase != s_LastPhase || t.m_Current != s_LastMatch)
	{
		dbg_msg("selftest", "match %d phase %d map %s type %s", t.m_Current, t.m_Phase, pGS->Config()->m_SvMap, pGS->m_pController->GetGameType());
		if(t.m_Phase == T::PHASE_RUNNING)
		{
			Check(PlacesOk(pGS), "places");
			Check(str_comp_nocase(pGS->m_pController->GetGameType(), T::ModeType(t.m_aMatches[t.m_Current].m_Mode)) == 0, "game type");
		}
		if(t.m_Phase == T::PHASE_RESULT)
		{
			CheckClasses(pGS);
			const T::CMatch *p = &t.m_aMatches[t.m_Current];
			Check(p->m_Done, "result");
			if(t.IsFinal(t.m_Current))
				Check(p->m_aScore[0] != p->m_aScore[1], "winner of the final");
			dbg_msg("selftest", "result %d %d", p->m_aScore[0], p->m_aScore[1]);
			Print(t);
			CheckCopy(t);
		}
		s_LastPhase = t.m_Phase;
		s_LastMatch = t.m_Current;
	}

	const int Current = t.m_Current;
	T::CMatch *pMatch = &t.m_aMatches[Current];
	static int s_Client = -1, s_Person = -1, s_Points = 0, s_Sum = 0, s_Tick = 0;
	switch(s_Step)
	{
	case 1: // lobby
		if(s_Wait < 300)
			return;
		Check(t.m_NumPeople == 12 && t.NumActive() == 12 && t.m_Phase == T::PHASE_LOBBY, "12 people in the lobby");
		Exec(pGS, "tour_draw");
		Exec(pGS, "tour_name 1 Les Étoiles");
		if(t.TeamFormula())
			Check(t.TeamSize(0) == 12/t.m_NumTeams && str_comp(t.m_aaTeamNames[1], "Les Étoiles") == 0, "teams");
		Exec(pGS, "tour_score 0 5 5");
		Exec(pGS, "tour_replay");
		Check(t.m_Phase == T::PHASE_LOBBY && !pMatch->m_Done, "nothing to correct yet");
		Exec(pGS, "tour_start");
		Check(t.m_Phase == T::PHASE_LOADING, "start");
		NEXT();
		break;
	case 2: // somebody loses the connection
		if(Current != 0 || t.m_Phase != T::PHASE_RUNNING || !pGS->m_pController->IsGameRunning() || h->m_Count < 1000)
			return;
		s_Client = -1;
		for(int c = 0; c < MAX_CLIENTS; c++)
			if(pGS->m_apPlayers[c] && pGS->m_apPlayers[c]->GetTeam() >= 0)
				s_Client = c;
		s_Person = h->m_aPerson[s_Client];
		pGS->m_apPlayers[s_Client]->m_Score = 7;
		NEXT();
		break;
	case 3:
		if(s_Wait < 3)
			return;
		s_Points = pMatch->m_aPoints[s_Person];
		Exec(pGS, "sv_ae_bots 11");
		pGS->OnClientDrop(s_Client, "");
		Check(h->m_AutoPaused && pGS->m_pController->IsGamePaused() && !t.m_aPeople[s_Person].m_Present, "pause after a lost connection");
		s_Tick = pGS->m_pController->AeTicksLeft();
		NEXT();
		break;
	case 4:
		if(s_Wait < 500)
			return;
		Check(pGS->m_pController->IsGamePaused() && absolute(pGS->m_pController->AeTicksLeft()-s_Tick) <= 1, "the time stands still");
		Exec(pGS, "sv_ae_bots 12");
		NEXT();
		break;
	case 5:
		if(s_Wait < 300)
			return;
		Check(pGS->m_pController->IsGameRunning() && t.m_NumPeople == 12 && t.m_aPeople[s_Person].m_Present && absolute(pMatch->m_aPoints[s_Person]-s_Points) <= 4 && s_Points >= 5, "back with the points");
		// the second time there is no pause
		Exec(pGS, "sv_ae_bots 11");
		pGS->OnClientDrop(h->m_aClient[s_Person], "");
		Check(!h->m_AutoPaused && pGS->m_pController->IsGameRunning(), "only one pause for each player");
		Exec(pGS, "sv_ae_bots 12");
		// pause of the organizer
		Exec(pGS, "tour_pause 1");
		NEXT();
		break;
	case 6:
		if(s_Wait == 200)
		{
			Check(h->m_Hold && pGS->m_pController->IsGamePaused(), "pause");
			Exec(pGS, "tour_pause 0");
		}
		if(s_Wait < 500)
			return;
		Check(pGS->m_pController->IsGameRunning(), "end of the pause");
		NEXT();
		break;
	case 7: // hold after the match, correct it
		if(Current != 0 || t.m_Phase != T::PHASE_RESULT)
			return;
		Check(!pGS->m_pController->IsGameRunning() && absolute(h->Controller()->AeTicksLeft()) < 200, "length of the match");
		Exec(pGS, "tour_pause 1");
		NEXT();
		break;
	case 8:
		if(s_Wait < 2000)
			return;
		Check(t.m_Phase == T::PHASE_RESULT && Current == 0 && h->m_Panel == CAeTourHost::PANEL_RANKING, "waits after the match");
		if(t.m_Formula != T::FORMULA_SOLO)
		{
			Exec(pGS, "tour_score 0 3 9");
			Check(pMatch->m_aScore[0] == 3 && pMatch->m_aScore[1] == 9, "corrected");
		}
		else
		{
			Exec(pGS, "tour_points 0 3 500 4 -2 99 7 5");
			Check(pMatch->m_aPoints[3] == 500 && pMatch->m_aPoints[4] == -2 && t.PersonPoints(3, 0) == 15, "corrected scores");
		}
		s_Sum = SumOfPoints(t);
		Exec(pGS, "tour_adjust 1 5");
		Exec(pGS, "tour_adjust 0 -2");
		Check(SumOfPoints(t) == s_Sum+3, "points given and taken");
		Exec(pGS, "tour_pause 0");
		NEXT();
		break;
	case 9: // a new player during the match
		if(Current != 1 || t.m_Phase != T::PHASE_RUNNING || h->m_Count < 500)
			return;
		Exec(pGS, "sv_ae_bots 13");
		NEXT();
		break;
	case 10:
		if(s_Wait < 200)
			return;
		Check(t.m_NumPeople == 13 && t.SideOf(12, 1) == T::SIDE_NONE && PlacesOk(pGS), "a new player waits for the next match");
		if(t.TeamFormula())
			Check(t.m_aPeople[12].m_Team >= 0, "team of the new player");
		if(t.TeamFormula())
		{
			Exec(pGS, "tour_forfeit 0");
			Check(pMatch->m_Done && pMatch->m_aScore[0] == 0 && pMatch->m_aScore[1] == 1 && t.m_Phase == T::PHASE_RESULT, "forfeit");
			Exec(pGS, "tour_next");
		}
		NEXT();
		break;
	case 11: // play it again
		if(Current != 2 || t.m_Phase != T::PHASE_RUNNING || h->m_Count < 500)
			return;
		if(!t.TeamFormula())
			Check(t.SideOf(12, 2) != T::SIDE_NONE, "the new player is in");
		Exec(pGS, "tour_replay");
		Check(t.m_Phase == T::PHASE_WAIT, "again");
		NEXT();
		break;
	case 12:
		if(t.m_Phase != T::PHASE_RUNNING || h->m_Count > 20)
			return;
		if(s_Wait < 20)
			return;
		Check(h->Controller()->AeTeamScore(0) == 0, "starts with nothing");
		NEXT();
		break;
	case 13: // the finished match again
		if(Current != 2 || t.m_Phase != T::PHASE_RESULT)
			return;
		s_Sum = SumOfPoints(t);
		Exec(pGS, "tour_replay");
		Check(t.m_Phase == T::PHASE_LOADING && t.m_Current == 2 && !pMatch->m_Done && SumOfPoints(t) < s_Sum, "a finished match again");
		NEXT();
		break;
	case 14: // the server crashes
		if(Current != min(3, t.m_NumMatches-1) || t.m_Phase != T::PHASE_RUNNING || h->m_Count < 500)
			return;
		dbg_msg("selftest", "SELFTEST CRASH fails=%d", s_Fails);
		_Exit(s_Fails ? 1 : 77);
	// after the crash
	case 51:
		if(s_Wait == 1)
			Exec(pGS, "sv_ae_bots 13");
		if(s_Wait < 3000)
			return;
		Check(t.m_Phase == T::PHASE_WAIT && t.m_Current == min(3, t.m_NumMatches-1) && t.m_NumPeople == 13 && t.NumActive() == 13, "waits for the organizer with the same people");
		Exec(pGS, "tour_pause 0");
		NEXT();
		break;
	case 52:
		if(t.m_Phase == T::PHASE_DONE)
		{
			Check(t.m_aMatches[t.m_NumMatches-1].m_Done && h->m_Panel == CAeTourHost::PANEL_PODIUM, "all matches are played");
			char aName[128];
			T::ResultFile(aName, sizeof(aName), t.m_aDate);
			IOHANDLE File = h->m_pStorage->OpenFile(aName, IOFLAG_READ, IStorage::TYPE_SAVE);
			Check(File && io_length(File) > 300, "file with the results");
			if(File)
				io_close(File);
			Print(t);
			NEXT();
		}
		break;
	case 53: // repeat the last one from the podium
		if(s_Wait < 200)
			return;
		Exec(pGS, "tour_replay");
		Check(t.m_Phase == T::PHASE_LOADING && t.m_Current == t.m_NumMatches-1, "last match again");
		NEXT();
		break;
	case 54:
		if(t.m_Phase != T::PHASE_RUNNING || h->m_Count < 200)
			return;
		Exec(pGS, "tour_end");
		Check(t.m_Phase == T::PHASE_DONE, "end now");
		NEXT();
		break;
	case 55:
		if(s_Wait < 50*50)
			return;
		Check(h->m_Free && !h->TeamsLocked(), "free game after the podium");
		Exec(pGS, "tour_new");
		NEXT();
		break;
	case 56:
		if(t.m_Phase != T::PHASE_LOBBY || s_Wait < 500)
			return;
		Check(t.m_NumPeople == 13 && SumOfPoints(t) == 0 && t.m_Current == 0, "new tournament");
		dbg_msg("selftest", "SELFTEST RESULT fails=%d", s_Fails);
		exit(s_Fails ? 1 : 0);
	}
	#undef NEXT
}

void AeTourTestTick(CGameContext *pGS)
{
	if(getenv("AE_TOURTEST"))
		CAeTourTest::Tick(pGS);
}
#endif
