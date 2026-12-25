/* AnnoeuLan Edition - runs a tournament on the server */
#include <stdlib.h>

#include <base/math.h>
#include <engine/storage.h>
#include <engine/shared/config.h>
#include <generated/protocol.h>

#include "ae_bots.h"
#include "ae_tourhost.h"
#include "gamecontext.h"
#include "gamecontroller.h"
#include "player.h"

typedef CAeTournament T;

IServer *CAeTourHost::Server() const { return m_pGameServer->Server(); }
CConfig *CAeTourHost::Config() const { return m_pGameServer->Config(); }
IGameController *CAeTourHost::Controller() const { return m_pGameServer->m_pController; }
int CAeTourHost::Seconds(int s) const { return s*Server()->TickSpeed(); }
unsigned CAeTourHost::Seed() const { return (unsigned)(time_get()^(time_get()>>20)); }

CAeTourHost::CAeTourHost(CGameContext *pGameServer)
{
	m_pGameServer = pGameServer;
	m_Started = m_Enabled = m_Hold = m_AutoPaused = m_Countdown = m_Free = m_Fallback = m_Noticed = false;
	m_Panel = PANEL_NONE;
	m_Count = 0;
	mem_zero(m_aExpected, sizeof(m_aExpected));
	mem_zero(m_aDropped, sizeof(m_aDropped));
	mem_zero(m_aaAddress, sizeof(m_aaAddress));
	ForgetClients();
	for(int i = 0; i < MAX_CLIENTS; i++)
		m_aLast[i] = -1;
}

//////////////////////////////////////////////////
// phases
//////////////////////////////////////////////////
void CAeTourHost::SetPhase(int Phase)
{
	m_T.m_Phase = Phase;
	m_Count = 0;
	m_Countdown = false;
	m_AutoPaused = false;
	m_Free = false;
}

void CAeTourHost::Save()
{
	if(!m_T.Save(m_pStorage))
		GameServer()->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tournament", "can't write the file of the tournament");
}

void CAeTourHost::SaveReport()
{
	if(!m_T.m_aDate[0]) // it began with an older version
		str_timestamp_format(m_T.m_aDate, sizeof(m_T.m_aDate), "%Y-%m-%d_%H-%M-%S");
	if(!m_T.SaveReport(m_pStorage))
		GameServer()->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tournament", "can't write the file with the results");
}

void CAeTourHost::ApplyConfig()
{
	// only the tournament decides about these things
	CConfig *p = Config();
	p->m_SvPlayerSlots = p->m_SvMaxClients;
	p->m_SvScorelimit = 0;
	p->m_SvTimelimit = m_T.m_Minutes;
	p->m_SvAeClasses = m_T.m_Classes;
	p->m_SvAeClassLimit = m_T.m_ClassLimit;
	p->m_SvTeambalanceTime = 0;
	p->m_SvMatchSwap = 0;
	p->m_SvMaprotation[0] = 0;
	p->m_SvWarmup = 0;
	p->m_SvCountdown = 3;
	p->m_SvPlayerReadyMode = 0;
	p->m_SvTournamentMode = 0;
	p->m_SvInactiveKickTime = 0;
	p->m_SvVoteKick = 0;
	p->m_SvVoteSpectate = 0;
}

void CAeTourHost::OnInit(IStorage *pStorage)
{
	m_pStorage = pStorage;
	ForgetClients();
	for(int i = 0; i < m_T.m_NumPeople; i++)
		m_T.m_aPeople[i].m_Present = false;
	const bool Loading = !m_Started; // the right map comes later
	if(!m_Started)
	{
		m_Started = true;
		if(!Config()->m_SvAeTour)
			return;
		if(!m_T.Load(m_pStorage))
		{
			GameServer()->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "tournament", "there is no usable file of a tournament");
			return;
		}
		m_Enabled = true;
		if(m_T.m_Phase != T::PHASE_LOBBY && m_T.m_Phase != T::PHASE_DONE)
		{
			// go on after the server was closed, the organizer says when
			m_Hold = true;
			Continue();
		}
	}
	if(!m_Enabled)
		return;

	ApplyConfig();
	Controller()->CheckGameInfo();
	m_Panel = PANEL_NONE;
	if(m_T.m_Phase == T::PHASE_LOADING && !Loading)
	{
		SetPhase(T::PHASE_WAIT);
		m_Panel = PANEL_MATCH;
	}
	else if(m_T.m_Phase == T::PHASE_DONE)
		m_Free = true;
	else if(!Loading && m_T.m_Phase != T::PHASE_LOBBY)
		Continue(); // somebody changed the map by hand
	GameServer()->m_LockTeams = TeamsLocked();
	Controller()->DoWarmup(IGameController::TIMER_INFINITE);
}

// load the first match without a result
void CAeTourHost::Continue()
{
	bool Prepare = false;
	if(m_T.m_aMatches[m_T.m_Current].m_Done)
	{
		if(m_T.m_Current == m_T.m_NumMatches-1)
		{
			SetPhase(T::PHASE_DONE);
			m_Hold = false;
			Save();
			return;
		}
		m_T.m_Current++;
		Prepare = true;
	}
	LoadMatch(Prepare);
}

void CAeTourHost::Reload()
{
	const T::CMatch *pMatch = &m_T.m_aMatches[m_T.m_Current];
	str_copy(Config()->m_SvGametype, T::ModeType(pMatch->m_Mode), sizeof(Config()->m_SvGametype));
	str_copy(Config()->m_SvMap, pMatch->m_aMap, sizeof(Config()->m_SvMap));
	GameServer()->Console()->ExecuteLine("reload");
}

// the match waits for them
void CAeTourHost::Expect()
{
	for(int i = 0; i < T::MAX_PEOPLE; i++)
	{
		m_aExpected[i] = i < m_T.m_NumPeople && m_T.m_aPeople[i].m_Present && !m_T.m_aPeople[i].m_Out && m_T.SideOf(i, m_T.m_Current) != T::SIDE_NONE;
		m_aDropped[i] = false;
	}
}

void CAeTourHost::LoadMatch(bool Prepare)
{
	if(Prepare || (m_T.IsFinal(m_T.m_Current) && m_T.m_aMatches[m_T.m_Current].m_aTeams[0] < 0))
		m_T.PrepareMatch(Seed());
	Expect();
	SetPhase(T::PHASE_LOADING);
	m_Fallback = false;
	Save();
	Reload();
}

bool CAeTourHost::Ready(int *pMissing) const
{
	int aHere[2] = {0, 0}, Missing = 0;
	for(int i = 0; i < m_T.m_NumPeople; i++)
	{
		const int Side = m_T.SideOf(i, m_T.m_Current);
		if(Side == T::SIDE_NONE || m_T.m_aPeople[i].m_Out)
			continue;
		if(m_T.m_aPeople[i].m_Present)
			aHere[Side]++;
		else if(m_aExpected[i])
			Missing++;
	}
	if(pMissing)
		*pMissing = Missing;
	return m_T.m_Formula == T::FORMULA_SOLO ? aHere[0] >= 2 : aHere[0] && aHere[1];
}

void CAeTourHost::OnMatchStart()
{
	if(!Active() || (m_T.m_Phase != T::PHASE_WAIT && m_T.m_Phase != T::PHASE_RUNNING))
		return;
	T::CMatch *pMatch = &m_T.m_aMatches[m_T.m_Current];
	for(int i = 0; i < T::MAX_PEOPLE; i++)
	{
		pMatch->m_aPoints[i] = 0;
		m_aDropped[i] = false;
	}
	pMatch->m_aScore[0] = pMatch->m_aScore[1] = 0;
	m_Noticed = false;
	for(int c = 0; c < MAX_CLIENTS; c++)
		Watch(c);
	SetPhase(T::PHASE_RUNNING);
	Save();
}

void CAeTourHost::Finish(int Forfeit)
{
	const int Red = Controller()->AeTeamScore(TEAM_RED), Blue = Controller()->AeTeamScore(TEAM_BLUE);
	if(Forfeit >= 0)
		m_T.SetResult(Forfeit == 0 ? 0 : 1, Forfeit == 0 ? 1 : 0, Forfeit);
	else if(m_T.m_Formula == T::FORMULA_SOLO)
		m_T.SetResult(0, 0, -1);
	else if(m_T.IsFinal(m_T.m_Current) && Red == Blue)
		m_T.SetResult(Red+1, Blue, -1); // the better one of the matches before
	else
		m_T.SetResult(Red, Blue, -1);
	// the players see the same winner
	const T::CMatch *pMatch = &m_T.m_aMatches[m_T.m_Current];
	if(m_T.m_Formula != T::FORMULA_SOLO)
		Controller()->AeSetTeamScore(pMatch->m_aScore[0], pMatch->m_aScore[1]);
	SetPhase(T::PHASE_RESULT);
	Save();
	Controller()->AeFinishMatch(TIME_RESULT, true);
}

void CAeTourHost::OnResultOver()
{
	if(m_T.m_Phase == T::PHASE_RESULT)
	{
		if(m_T.m_Current == m_T.m_NumMatches-1)
			Podium();
		else if(!m_Hold)
		{
			m_T.m_Current++;
			LoadMatch(true);
		}
	}
	else if(m_T.m_Phase == T::PHASE_DONE && !m_Free)
	{
		// play around until the organizer does something
		m_Free = true;
		m_Panel = PANEL_NONE;
		SendPanel(-1);
		GameServer()->m_LockTeams = 0;
		GameServer()->SendSettings(-1);
		Controller()->AeResume();
		Controller()->DoWarmup(IGameController::TIMER_INFINITE);
	}
}

void CAeTourHost::Podium()
{
	SetPhase(T::PHASE_DONE);
	m_Hold = false;
	Save();
	SaveReport();
	Controller()->AeFinishMatch(TIME_PODIUM, false);
	m_Panel = PANEL_PODIUM;
	SendPanel(-1);
	T::CRank aRanks[T::MAX_PEOPLE];
	if(m_T.Ranking(aRanks) > 0)
	{
		char aBuf[256];
		str_format(aBuf, sizeof(aBuf), "Vainqueur du tournoi : %s", m_T.TeamFormula() ? m_T.m_aaTeamNames[aRanks[0].m_ID] : m_T.m_aPeople[aRanks[0].m_ID].m_aName);
		Announce(aBuf);
	}
}

void CAeTourHost::Tick()
{
	if(!m_Enabled)
		return;
	m_Count++;
	if(m_T.m_Phase == T::PHASE_LOADING)
	{
		// still the old map after this time: it can't be loaded
		if(m_Count == Seconds(TIME_LOAD) && !m_Fallback)
		{
			m_Fallback = true;
			T::CMatch *pMatch = &m_T.m_aMatches[m_T.m_Current];
			str_copy(pMatch->m_aMap, pMatch->m_Mode == T::MODE_CTF ? "ctf5" : "dm7", sizeof(pMatch->m_aMap));
			Save();
			Reload();
		}
		return;
	}

	LinkClients();
	PlacePlayers();

	T::CMatch *pMatch = &m_T.m_aMatches[m_T.m_Current];
	if(m_T.m_Phase == T::PHASE_WAIT)
	{
		int Missing;
		const bool Go = Ready(&Missing) && !m_Hold && (m_Countdown || !Missing || m_Count > Seconds(TIME_MISSING));
		if(Go != m_Countdown)
		{
			Controller()->DoWarmup(Go ? (int)TIME_WARMUP : (int)IGameController::TIMER_INFINITE);
			m_Countdown = Go;
		}
	}
	else if(m_T.m_Phase == T::PHASE_RUNNING)
	{
		for(int i = 0; i < m_T.m_NumPeople; i++)
			if(m_aClient[i] >= 0 && pMatch->m_aSide[i] != T::SIDE_NONE && !m_T.m_aPeople[i].m_Out)
				pMatch->m_aPoints[i] = GameServer()->m_apPlayers[m_aClient[i]]->m_Score;
		pMatch->m_aScore[0] = Controller()->AeTeamScore(TEAM_RED);
		pMatch->m_aScore[1] = Controller()->AeTeamScore(TEAM_BLUE);

		if(!Controller()->IsGameRunning())
			return;
		m_AutoPaused = false;
		if(m_Hold)
		{
			Controller()->AePause(IGameController::TIMER_INFINITE);
			return;
		}
		const int Left = Controller()->AeTicksLeft();
		if(!m_Noticed && Left <= Seconds(TIME_NOTICE))
		{
			m_Noticed = true;
			NoticeNext();
		}
		if(Left <= 0)
		{
			// only the final can't end in a draw
			// and there only a captured flag decides after the end
			const int Unit = pMatch->m_Mode == T::MODE_CTF && Controller()->AeSuddenDeath() ? 100 : 1;
			if(m_T.IsFinal(m_T.m_Current) && pMatch->m_aScore[0]/Unit == pMatch->m_aScore[1]/Unit && Left > -Seconds(TIME_EXTRA))
			{
				if(!Controller()->AeSuddenDeath())
					Announce("Égalité : le prochain point gagne la finale !");
				Controller()->AeSetSuddenDeath();
			}
			else
				Finish(-1);
		}
	}
	else if(m_T.m_Phase == T::PHASE_RESULT && m_Count == Seconds(TIME_AWARDS))
	{
		m_Panel = PANEL_RANKING;
		SendPanel(-1);
	}
}

//////////////////////////////////////////////////
// people
//////////////////////////////////////////////////
bool CAeTourHost::IsClient(int ClientID) const
{
	const CPlayer *pPlayer = GameServer()->m_apPlayers[ClientID];
	if(!pPlayer)
		return false;
#if defined(CONF_AE_SELFTEST)
	// the bots are the players of the test
	if(getenv("AE_TOURBOTS") && pPlayer->IsDummy())
		return true;
#endif
	return !pPlayer->IsDummy() && Server()->ClientIngame(ClientID);
}

void CAeTourHost::ForgetClients()
{
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		m_aPerson[i] = PERSON_UNKNOWN;
		m_aWatched[i] = false;
	}
	for(int i = 0; i < T::MAX_PEOPLE; i++)
		m_aClient[i] = -1;
}

// two players can have the same name, the second one is called "name (2)" in the tournament
static bool SameName(const char *pPerson, const char *pClient)
{
	const char *pRest = str_startswith(pPerson, pClient);
	return pRest && (!pRest[0] || (pRest[0] == ' ' && pRest[1] == '(' && pRest[2] >= '2' && pRest[2] <= '9'));
}

void CAeTourHost::UniqueName(char *pBuf, const char *pName) const
{
	char aName[T::NAME_SIZE];
	str_copy(aName, pName[0] ? pName : "?", sizeof(aName));
	for(int i = 2; m_T.FindPerson(aName) >= 0; i++)
		str_format(aName, sizeof(aName), "%s (%d)", pName[0] ? pName : "?", i);
	str_copy(pBuf, aName, T::NAME_SIZE);
}

// who of the known people is this? -1 = somebody new
int CAeTourHost::FindClient(int ClientID, const char *pName, const char *pAddress) const
{
	#define FREE(i) (m_aClient[i] < 0 && !m_T.m_aPeople[i].m_Present)
	// still there after a change of the map
	const int Last = m_aLast[ClientID];
	if(Last >= 0 && Last < m_T.m_NumPeople && FREE(Last) && SameName(m_T.m_aPeople[Last].m_aName, pName))
		return Last;
	for(int i = 0; i < m_T.m_NumPeople; i++)
		if(FREE(i) && pAddress[0] && str_comp(m_aaAddress[i], pAddress) == 0 && SameName(m_T.m_aPeople[i].m_aName, pName))
			return i;
	const int Exact = m_T.FindPerson(pName);
	if(Exact >= 0 && FREE(Exact))
		return Exact;
	for(int i = 0; i < m_T.m_NumPeople; i++)
		if(FREE(i) && SameName(m_T.m_aPeople[i].m_aName, pName))
			return i;
	// the same computer with a new name
	int Num = 0, Found = -1;
	for(int i = 0; i < m_T.m_NumPeople; i++)
		if(FREE(i) && pAddress[0] && str_comp(m_aaAddress[i], pAddress) == 0)
		{
			Found = i;
			Num++;
		}
	#undef FREE
	return Num == 1 ? Found : -1;
}

void CAeTourHost::RemovePerson(int ID)
{
	m_T.RemovePerson(ID);
	for(int i = ID; i < T::MAX_PEOPLE-1; i++)
	{
		m_aClient[i] = m_aClient[i+1];
		m_aExpected[i] = m_aExpected[i+1];
		m_aDropped[i] = m_aDropped[i+1];
		str_copy(m_aaAddress[i], m_aaAddress[i+1], sizeof(m_aaAddress[i]));
	}
	m_aClient[T::MAX_PEOPLE-1] = -1;
	m_aaAddress[T::MAX_PEOPLE-1][0] = 0;
	for(int c = 0; c < MAX_CLIENTS; c++)
	{
		if(m_aPerson[c] > ID)
			m_aPerson[c]--;
		if(m_aLast[c] == ID)
			m_aLast[c] = -1;
		else if(m_aLast[c] > ID)
			m_aLast[c]--;
	}
}

void CAeTourHost::LinkClients()
{
	for(int c = 0; c < MAX_CLIENTS; c++)
	{
		if(!IsClient(c))
			continue;
		char aName[T::NAME_SIZE], aAddress[48] = {0};
		T::CopyName(aName, Server()->ClientName(c));
		int ID = m_aPerson[c];
		if(ID >= 0)
		{
			if(!SameName(m_T.m_aPeople[ID].m_aName, aName))
				UniqueName(m_T.m_aPeople[ID].m_aName, aName);
			continue;
		}
		if(ID == PERSON_FULL)
			continue;

		Server()->GetClientAddr(c, aAddress, sizeof(aAddress));
		ID = FindClient(c, aName, aAddress);
		const bool New = ID < 0;
		if(New)
		{
			char aUnique[T::NAME_SIZE];
			UniqueName(aUnique, aName);
			ID = m_T.AddPerson(aUnique);
			if(ID < 0)
			{
				m_aPerson[c] = PERSON_FULL;
				Tell(c, "Le tournoi est complet : tu peux regarder.");
				continue;
			}
		}
		else if(!SameName(m_T.m_aPeople[ID].m_aName, aName))
			UniqueName(m_T.m_aPeople[ID].m_aName, aName);
		m_aPerson[c] = m_aLast[c] = ID;
		m_aClient[ID] = c;
		m_T.m_aPeople[ID].m_Present = true;
		str_copy(m_aaAddress[ID], aAddress, sizeof(m_aaAddress[ID]));

		if(Active() && m_T.m_Phase != T::PHASE_DONE)
		{
			T::CMatch *pMatch = &m_T.m_aMatches[m_T.m_Current];
			if(New)
				m_T.FillTeams();
			if(m_T.m_Phase == T::PHASE_WAIT && pMatch->m_aSide[ID] == T::SIDE_NONE && !m_T.m_aPeople[ID].m_Out)
			{
				// in time for this match
				if(m_T.TeamFormula())
				{
					for(int s = 0; s < 2; s++)
						if(pMatch->m_aTeams[s] == m_T.m_aPeople[ID].m_Team)
							pMatch->m_aSide[ID] = s;
				}
				else
				{
					int aNum[2] = {0, 0};
					for(int i = 0; i < m_T.m_NumPeople; i++)
						if(pMatch->m_aSide[i] != T::SIDE_NONE && m_T.m_aPeople[i].m_Present && !m_T.m_aPeople[i].m_Out)
							aNum[pMatch->m_aSide[i]]++;
					pMatch->m_aSide[ID] = m_T.m_Formula == T::FORMULA_MIXED && aNum[1] < aNum[0];
				}
			}
			const bool Plays = pMatch->m_aSide[ID] != T::SIDE_NONE && !m_T.m_aPeople[ID].m_Out;
			if(m_T.m_Phase == T::PHASE_RUNNING && Plays)
				GameServer()->m_apPlayers[c]->m_Score = pMatch->m_aPoints[ID]; // welcome back
			else if(!Plays && m_T.m_Phase == T::PHASE_RUNNING)
			{
				Watch(c);
				Tell(c, New ? "Un match est en cours : tu joueras au prochain." : "Tu regardes ce match.");
			}
			if(New)
				Save();

			// go on when nobody is missing any more
			if(m_AutoPaused && !m_Hold)
			{
				bool Missing = false;
				for(int i = 0; i < m_T.m_NumPeople; i++)
					Missing |= m_aDropped[i] && !m_T.m_aPeople[i].m_Present && !m_T.m_aPeople[i].m_Out;
				if(!Missing)
				{
					m_AutoPaused = false;
					Controller()->AePause(0);
				}
			}
		}
		if(m_Panel != PANEL_NONE)
			SendPanelTo(c);
	}
}

int CAeTourHost::WantedTeam(int Person) const
{
	const int Side = m_T.SideOf(Person, m_T.m_Current);
	if(Side == T::SIDE_NONE || m_T.m_aPeople[Person].m_Out)
		return TEAM_SPECTATORS;
	return Controller()->IsTeamplay() ? (Side ? TEAM_BLUE : TEAM_RED) : TEAM_RED;
}

// who waits for the next match sees somebody play and not an empty place of the map
bool CAeTourHost::Watch(int ClientID)
{
	CPlayer *pPlayer = GameServer()->m_apPlayers[ClientID];
	if(!pPlayer || pPlayer->GetTeam() != TEAM_SPECTATORS || pPlayer->GetSpectatorID() != -1)
		return false;
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		const int c = (ClientID+i)%MAX_CLIENTS;
		if(GameServer()->m_apPlayers[c] && GameServer()->m_apPlayers[c]->GetTeam() != TEAM_SPECTATORS)
		{
			pPlayer->SetSpectatorID(SPEC_PLAYER, c);
			return true;
		}
	}
	return false;
}

void CAeTourHost::PlacePlayers()
{
	if(m_T.m_Phase != T::PHASE_WAIT && m_T.m_Phase != T::PHASE_RUNNING)
		return;
	for(int c = 0; c < MAX_CLIENTS; c++)
	{
		if(m_aPerson[c] < 0 || !GameServer()->m_apPlayers[c])
			continue;
		CPlayer *pPlayer = GameServer()->m_apPlayers[c];
		const int Team = WantedTeam(m_aPerson[c]);
		if(pPlayer->GetTeam() == Team)
		{
			// only once, everybody can go back to the free view
			if(!m_aWatched[c] && Team == TEAM_SPECTATORS)
				m_aWatched[c] = Watch(c);
			continue;
		}
		const int Score = pPlayer->m_Score;
		Controller()->DoTeamChange(pPlayer, Team, false);
		pPlayer->m_Score = Score;
		pPlayer->Respawn();
		if(m_Panel != PANEL_NONE)
			SendPanelTo(c); // tells the own side
	}
}

void CAeTourHost::OnDrop(int ClientID)
{
	const int ID = m_aPerson[ClientID];
	m_aPerson[ClientID] = PERSON_UNKNOWN;
	m_aWatched[ClientID] = false;
	if(!m_Enabled || ID < 0)
		return;
	m_aClient[ID] = -1;
	m_T.m_aPeople[ID].m_Present = false;
	m_aExpected[ID] = false;
	if(m_T.m_Phase != T::PHASE_RUNNING || m_T.m_aMatches[m_T.m_Current].m_aSide[ID] == T::SIDE_NONE || m_T.m_aPeople[ID].m_Out)
		return;
	Save(); // with the points
	// one pause for each player and match, so that nobody can stop the game again and again
	if(!m_T.m_AutoPause || m_aDropped[ID] || m_Hold || (!Controller()->IsGameRunning() && !m_AutoPaused))
		return;
	m_aDropped[ID] = true;
	m_AutoPaused = true;
	Controller()->AePause(TIME_DROPPED);
	char aBuf[256];
	str_format(aBuf, sizeof(aBuf), "%s a perdu la connexion : pause de %d secondes au plus.", m_T.m_aPeople[ID].m_aName, (int)TIME_DROPPED);
	Announce(aBuf);
}

//////////////////////////////////////////////////
// messages
//////////////////////////////////////////////////
void CAeTourHost::Announce(const char *pText)
{
	for(int c = 0; c < MAX_CLIENTS; c++)
		Tell(c, pText);
}

void CAeTourHost::Tell(int ClientID, const char *pText)
{
	if(GameServer()->m_apPlayers[ClientID] && Server()->ClientIngame(ClientID))
		GameServer()->AeSendTo(ClientID, pText);
}

bool CAeTourHost::PlaysNext(int Person) const
{
	const int Next = m_T.m_Current+1;
	if(!m_T.TeamFormula() || Person < 0 || Next >= m_T.m_NumMatches || m_T.m_aPeople[Person].m_Out)
		return false;
	int aTeams[2] = {m_T.m_aMatches[Next].m_aTeams[0], m_T.m_aMatches[Next].m_aTeams[1]};
	if(m_T.IsFinal(Next))
	{
		T::CRank aRanks[T::MAX_PEOPLE];
		m_T.Ranking(aRanks);
		aTeams[0] = aRanks[0].m_ID;
		aTeams[1] = aRanks[1].m_ID;
	}
	return m_T.m_aPeople[Person].m_Team == aTeams[0] || m_T.m_aPeople[Person].m_Team == aTeams[1];
}

// the match is nearly over, who watches has to come back
void CAeTourHost::NoticeNext()
{
	const int Next = m_T.m_Current+1;
	if(!m_T.TeamFormula() || Next >= m_T.m_NumMatches)
		return;
	const bool Final = m_T.IsFinal(Next); // nobody knows the teams yet
	char aText[256], aaSides[2][T::NAME_SIZE];
	m_T.SideName(Next, 0, aaSides[0], sizeof(aaSides[0]));
	m_T.SideName(Next, 1, aaSides[1], sizeof(aaSides[1]));
	if(Final)
		str_copy(aText, "La finale commence juste après ce match", sizeof(aText));
	else
		str_format(aText, sizeof(aText), "Ton équipe joue juste après : %s contre %s", aaSides[0], aaSides[1]);
	for(int i = 0; i < m_T.m_NumPeople; i++)
	{
		const int c = m_aClient[i];
		if(c < 0 || m_T.m_aPeople[i].m_Out || m_T.SideOf(i, m_T.m_Current) != T::SIDE_NONE || (!Final && !PlaysNext(i)) || !Server()->ClientIngame(c))
			continue;
		if(!GameServer()->AeIsAeClient(c))
		{
			Tell(c, aText);
			continue;
		}
		CNetMsg_Sv_AeTour Msg;
		Msg.m_Kind = PANEL_NOTICE;
		Msg.m_Side = -1;
		Msg.m_Teams = 1;
		Msg.m_NumRows = 0;
		Msg.m_pTitle = "Prépare-toi !";
		Msg.m_pText = aText;
		Msg.m_pRed = Msg.m_pBlue = "";
		Server()->SendPackMsg(&Msg, MSGFLAG_VITAL|MSGFLAG_NORECORD, c);
	}
}

void CAeTourHost::SendPanel(int ClientID)
{
	for(int c = 0; c < MAX_CLIENTS; c++)
		if(ClientID == c || ClientID < 0)
			SendPanelTo(c);
}

// the best player of a team stands on the podium
int CAeTourHost::TeamFace(int Team) const
{
	int Client = -1, Best = 0;
	for(int i = 0; i < m_T.m_NumPeople; i++)
	{
		if(m_aClient[i] < 0 || m_T.m_aPeople[i].m_Team != Team || m_T.m_aPeople[i].m_Out)
			continue;
		int Points = 0;
		for(int m = 0; m < m_T.m_NumMatches; m++)
			if(m_T.m_aMatches[m].m_Done && m_T.m_aMatches[m].m_aSide[i] != T::SIDE_NONE)
				Points += m_T.m_aMatches[m].m_aPoints[i];
		if(Client < 0 || Points > Best)
		{
			Client = m_aClient[i];
			Best = Points;
		}
	}
	return Client;
}

void CAeTourHost::SendPanelTo(int ClientID)
{
	if(!GameServer()->m_apPlayers[ClientID] || !Server()->ClientIngame(ClientID))
		return;
	const int Match = m_T.m_Current;
	const int Person = m_aPerson[ClientID];
	char aTitle[64], aText[256], aaSides[2][T::NAME_SIZE];
	aTitle[0] = aText[0] = 0;
	m_T.SideName(Match, 0, aaSides[0], sizeof(aaSides[0]));
	m_T.SideName(Match, 1, aaSides[1], sizeof(aaSides[1]));
	const bool Solo = m_T.m_Formula == T::FORMULA_SOLO;

	T::CRank aRanks[T::MAX_PEOPLE];
	int Num = 0;
	if(m_Panel == PANEL_MATCH)
	{
		m_T.MatchTitle(Match, aTitle, sizeof(aTitle));
		str_copy(aText, Solo ? "Chacun pour soi" : "", sizeof(aText));
	}
	else if(m_Panel != PANEL_NONE)
	{
		Num = m_T.Ranking(aRanks);
		if(m_Panel == PANEL_RANKING)
		{
			str_copy(aTitle, "Classement du tournoi", sizeof(aTitle));
			if(Match == m_T.m_NumMatches-1)
				str_copy(aText, "Dernier match terminé", sizeof(aText));
			else if(m_T.IsFinal(Match+1) && Num > 1)
				str_format(aText, sizeof(aText), PlaysNext(Person) ? "À toi de jouer ! La finale : %s contre %s" : "Prochain match : la finale, %s contre %s", m_T.m_aaTeamNames[aRanks[0].m_ID], m_T.m_aaTeamNames[aRanks[1].m_ID]);
			else if(m_T.TeamFormula())
			{
				char aaNext[2][T::NAME_SIZE];
				m_T.SideName(Match+1, 0, aaNext[0], sizeof(aaNext[0]));
				m_T.SideName(Match+1, 1, aaNext[1], sizeof(aaNext[1]));
				str_format(aText, sizeof(aText), PlaysNext(Person) ? "À toi de jouer ! Prochain match : %s contre %s" : "Prochain match : %s contre %s", aaNext[0], aaNext[1]);
			}
			else
				str_format(aText, sizeof(aText), "Match %d sur %d terminé", Match+1, m_T.m_NumMatches);
		}
		else
		{
			str_copy(aTitle, "Fin du tournoi", sizeof(aTitle));
			int Titles;
			const int Best = m_T.BestPlayer(&Titles);
			if(Best >= 0 && !Solo)
				str_format(aText, sizeof(aText), Titles == 1 ? "Meilleur joueur : %s, premier dans %d match" : "Meilleur joueur : %s, premier dans %d matchs", m_T.m_aPeople[Best].m_aName, Titles);
		}
	}

	if(!GameServer()->AeIsAeClient(ClientID))
	{
		// the original game: a few lines are enough
		char aBuf[512];
		if(m_Panel == PANEL_MATCH)
		{
			if(Solo)
				str_copy(aBuf, aTitle, sizeof(aBuf));
			else
				str_format(aBuf, sizeof(aBuf), "%s : %s contre %s", aTitle, aaSides[0], aaSides[1]);
			GameServer()->AeSendTo(ClientID, aBuf);
		}
		else if(m_Panel != PANEL_NONE)
			for(int i = 0; i < min(Num, 4); i++)
			{
				str_format(aBuf, sizeof(aBuf), absolute(aRanks[i].m_Points) < 2 ? "%d. %s : %d point" : "%d. %s : %d points", aRanks[i].m_Rank, m_T.TeamFormula() ? m_T.m_aaTeamNames[aRanks[i].m_ID] : m_T.m_aPeople[aRanks[i].m_ID].m_aName, aRanks[i].m_Points);
				GameServer()->AeSendTo(ClientID, aBuf);
			}
		return;
	}

	CNetMsg_Sv_AeTour Msg;
	Msg.m_Kind = m_Panel;
	Msg.m_Side = Person < 0 || m_T.SideOf(Person, Match) == T::SIDE_NONE || m_T.m_aPeople[Person].m_Out ? -1 : m_T.SideOf(Person, Match);
	Msg.m_Teams = !Solo;
	Msg.m_NumRows = Num;
	Msg.m_pTitle = aTitle;
	Msg.m_pText = aText;
	Msg.m_pRed = Solo ? "" : aaSides[0];
	Msg.m_pBlue = Solo ? "" : aaSides[1];
	Server()->SendPackMsg(&Msg, MSGFLAG_VITAL|MSGFLAG_NORECORD, ClientID);
	for(int i = 0; i < Num; i++)
	{
		const T::CRank *r = &aRanks[i];
		CNetMsg_Sv_AeTourRow Row;
		Row.m_Index = i;
		Row.m_Rank = r->m_Rank;
		Row.m_ClientID = m_T.TeamFormula() ? TeamFace(r->m_ID) : m_aClient[r->m_ID];
		Row.m_Team = m_T.TeamFormula() ? r->m_ID : -1;
		Row.m_Own = Person >= 0 && r->m_ID == (m_T.TeamFormula() ? m_T.m_aPeople[Person].m_Team : Person);
		Row.m_Points = r->m_Points;
		Row.m_Gain = r->m_Gain;
		Row.m_pName = m_T.TeamFormula() ? m_T.m_aaTeamNames[r->m_ID] : m_T.m_aPeople[r->m_ID].m_aName;
		Server()->SendPackMsg(&Row, MSGFLAG_VITAL|MSGFLAG_NORECORD, ClientID);
	}
}

void CAeTourHost::WriteState(void (*pfnLine)(const char *pLine, void *pUser), void *pUser) const
{
	if(!m_Enabled)
		return;
	int Missing = 0, Left = 0;
	const bool CanStart = Ready(&Missing);
	if(m_T.m_Phase == T::PHASE_RUNNING)
		Left = Controller()->AeTicksLeft();
	else if(m_T.m_Phase == T::PHASE_WAIT || m_T.m_Phase == T::PHASE_RESULT)
		Left = Controller()->AeStateTicks();
	const int Pause = m_Hold ? 1 : m_AutoPaused ? 2 : 0;
	char aBuf[256];
	str_format(aBuf, sizeof(aBuf), "live %d %d %d %d %d %d", Pause, max(0, (Left+Server()->TickSpeed()-1)/Server()->TickSpeed()), CanStart, Missing,
		m_AutoPaused ? Controller()->AeStateTicks()/Server()->TickSpeed() : 0, m_T.m_Phase == T::PHASE_RUNNING && Controller()->AeSuddenDeath());
	pfnLine(aBuf, pUser);
	m_T.Write(pfnLine, pUser);
	// two players can have the same name, so the window needs the places
	str_copy(aBuf, "clients", sizeof(aBuf));
	for(int i = 0; i < m_T.m_NumPeople; i++)
	{
		char aID[16];
		str_format(aID, sizeof(aID), " %d", m_aClient[i]);
		str_append(aBuf, aID, sizeof(aBuf));
	}
	pfnLine(aBuf, pUser);
}

//////////////////////////////////////////////////
// the organizer
//////////////////////////////////////////////////
#define HOST() \
	CAeTourHost *pSelf = ((CGameContext *)pUser)->m_pAeTour; \
	if(!pSelf || !pSelf->m_Enabled) return; \
	CAeTournament &Tour = pSelf->m_T; \
	const int Phase = Tour.m_Phase; (void)Phase

int CAeTourHost::PersonArg(IConsole::IResult *pResult, int Index) const
{
	const int ID = pResult->GetInteger(Index);
	return ID >= 0 && ID < m_T.m_NumPeople ? ID : -1;
}

void CAeTourHost::ConStart(IConsole::IResult *pResult, void *pUser)
{
	HOST();
	if(Phase != T::PHASE_LOBBY)
		return;
	// who is not here can come back later as a new player
	for(int i = Tour.m_NumPeople-1; i >= 0; i--)
		if(!Tour.m_aPeople[i].m_Present)
			pSelf->RemovePerson(i);
	if(Tour.CannotStart())
		return;
	Tour.ClearResults();
	str_timestamp_format(Tour.m_aDate, sizeof(Tour.m_aDate), "%Y-%m-%d_%H-%M-%S");
	pSelf->m_Hold = false;
	pSelf->LoadMatch(true);
}

void CAeTourHost::ConPause(IConsole::IResult *pResult, void *pUser)
{
	HOST();
	if(Phase == T::PHASE_LOBBY || Phase == T::PHASE_DONE)
		return;
	pSelf->m_Hold = pResult->GetInteger(0) != 0;
	if(Phase == T::PHASE_RUNNING && pSelf->Controller()->IsGamePaused())
		pSelf->Controller()->AePause(pSelf->m_Hold ? (int)IGameController::TIMER_INFINITE : 0);
	pSelf->m_AutoPaused = false;
}

void CAeTourHost::ConNext(IConsole::IResult *pResult, void *pUser)
{
	HOST();
	if(Phase == T::PHASE_WAIT && pSelf->Ready(0))
	{
		pSelf->m_Hold = false;
		pSelf->Controller()->DoWarmup(0);
	}
	else if(Phase == T::PHASE_RESULT)
	{
		pSelf->m_Hold = false;
		pSelf->OnResultOver();
	}
}

void CAeTourHost::ConReplay(IConsole::IResult *pResult, void *pUser)
{
	HOST();
	if(Phase == T::PHASE_RUNNING)
	{
		pSelf->m_Hold = false;
		pSelf->SetPhase(T::PHASE_WAIT);
		pSelf->m_Countdown = true;
		pSelf->m_Panel = PANEL_MATCH;
		pSelf->Controller()->AeResume();
		pSelf->Controller()->DoWarmup(TIME_AGAIN);
		pSelf->SendPanel(-1);
		// the points of the warmup don't count
		T::CMatch *pMatch = &Tour.m_aMatches[Tour.m_Current];
		pMatch->m_aScore[0] = pMatch->m_aScore[1] = 0;
		mem_zero(pMatch->m_aPoints, sizeof(pMatch->m_aPoints));
		pSelf->Announce("Le match recommence depuis le début.");
		return;
	}
	const bool Done = Tour.m_aMatches[Tour.m_Current].m_Done;
	const int Match = Done || Phase == T::PHASE_DONE ? Tour.m_Current : Tour.m_Current-1;
	if(Phase == T::PHASE_LOBBY || Phase == T::PHASE_LOADING || Match < 0)
		return;
	pSelf->m_Hold = false;
	// the teams of the match after it were made with the old points
	Tour.Unplay(Match);
	pSelf->LoadMatch(Phase == T::PHASE_DONE && !Done);
}

void CAeTourHost::ConForfeit(IConsole::IResult *pResult, void *pUser)
{
	HOST();
	const int Side = pResult->GetInteger(0);
	if(!Tour.TeamFormula() || Side < 0 || Side > 1 || (Phase != T::PHASE_WAIT && Phase != T::PHASE_RUNNING))
		return;
	char aBuf[256], aName[T::NAME_SIZE];
	Tour.SideName(Tour.m_Current, Side, aName, sizeof(aName));
	str_format(aBuf, sizeof(aBuf), "Forfait de l'équipe %s.", aName);
	pSelf->m_Hold = false;
	pSelf->Announce(aBuf);
	pSelf->Finish(Side);
}

void CAeTourHost::PointsChanged()
{
	// maybe other teams are in the final now
	if((m_T.m_Phase == T::PHASE_WAIT || m_T.m_Phase == T::PHASE_LOADING) && m_T.IsFinal(m_T.m_Current))
	{
		m_T.PrepareMatch(Seed());
		Expect();
		SendPanel(-1);
	}
	else if(ShowsRanking())
		SendPanel(-1);
	Save();
	if(m_T.m_Phase == T::PHASE_DONE)
		SaveReport();
}

void CAeTourHost::ConScore(IConsole::IResult *pResult, void *pUser)
{
	HOST();
	if(Phase != T::PHASE_LOBBY && Tour.CorrectScore(pResult->GetInteger(0), pResult->GetInteger(1), pResult->GetInteger(2)))
		pSelf->PointsChanged();
}

void CAeTourHost::ConPoints(IConsole::IResult *pResult, void *pUser)
{
	HOST();
	if(Phase == T::PHASE_LOBBY)
		return;
	// pairs of a person and the score
	const char *pText = pResult->GetString(1);
	bool Changed = false;
	while(*pText)
	{
		int aValues[2];
		for(int i = 0; i < 2; i++)
		{
			pText = str_skip_whitespaces_const(pText);
			if(!*pText)
				break;
			aValues[i] = str_toint(pText);
			pText = str_skip_to_whitespace_const(pText);
			if(i)
				Changed |= Tour.CorrectPoints(pResult->GetInteger(0), aValues[0], aValues[1]);
		}
	}
	if(Changed)
		pSelf->PointsChanged();
}

void CAeTourHost::ConAdjust(IConsole::IResult *pResult, void *pUser)
{
	HOST();
	const int ID = pResult->GetInteger(0);
	if(Phase == T::PHASE_LOBBY || ID < 0 || ID >= (Tour.TeamFormula() ? Tour.m_NumTeams : Tour.m_NumPeople))
		return;
	int *pAdjust = Tour.TeamFormula() ? &Tour.m_aTeamAdjust[ID] : &Tour.m_aPeople[ID].m_Adjust;
	*pAdjust = clamp(*pAdjust+pResult->GetInteger(1), -99, 99);
	pSelf->PointsChanged();
}

void CAeTourHost::ConOut(IConsole::IResult *pResult, void *pUser)
{
	HOST();
	const int ID = pSelf->PersonArg(pResult, 0);
	if(ID < 0)
		return;
	Tour.m_aPeople[ID].m_Out = pResult->GetInteger(1) != 0;
	if(Phase != T::PHASE_LOBBY)
		Tour.FillTeams();
	pSelf->Save();
}

void CAeTourHost::ConRemove(IConsole::IResult *pResult, void *pUser)
{
	HOST();
	const int ID = pSelf->PersonArg(pResult, 0);
	if(Phase != T::PHASE_LOBBY || ID < 0 || Tour.m_aPeople[ID].m_Present)
		return;
	pSelf->RemovePerson(ID);
	pSelf->Save();
}

void CAeTourHost::ConTeam(IConsole::IResult *pResult, void *pUser)
{
	HOST();
	const int ID = pSelf->PersonArg(pResult, 0);
	const int Team = pResult->GetInteger(1);
	// nobody changes the side during a match
	if(!Tour.TeamFormula() || ID < 0 || Team < 0 || Team >= Tour.m_NumTeams || Phase == T::PHASE_RUNNING)
		return;
	Tour.m_aPeople[ID].m_Team = Team;
	if(Phase == T::PHASE_WAIT)
	{
		T::CMatch *pMatch = &Tour.m_aMatches[Tour.m_Current];
		pMatch->m_aSide[ID] = pMatch->m_aTeams[0] == Team ? 0 : pMatch->m_aTeams[1] == Team ? 1 : (int)T::SIDE_NONE;
	}
	pSelf->Save();
}

void CAeTourHost::ConDraw(IConsole::IResult *pResult, void *pUser)
{
	HOST();
	if(Phase != T::PHASE_LOBBY || !Tour.TeamFormula())
		return;
	Tour.DrawTeams(pSelf->Seed());
	pSelf->Save();
}

void CAeTourHost::ConName(IConsole::IResult *pResult, void *pUser)
{
	HOST();
	const int Team = pResult->GetInteger(0);
	const char *pName = pResult->GetString(1);
	if(Team < 0 || Team >= T::MAX_TEAMS || !pName[0] || !str_utf8_check(pName))
		return;
	T::CopyName(Tour.m_aaTeamNames[Team], pName);
	pSelf->Save();
}

void CAeTourHost::ConEnd(IConsole::IResult *pResult, void *pUser)
{
	HOST();
	if(Phase == T::PHASE_WAIT || Phase == T::PHASE_RUNNING || Phase == T::PHASE_RESULT)
		pSelf->Podium();
}

void CAeTourHost::ConNew(IConsole::IResult *pResult, void *pUser)
{
	HOST();
	if(Phase != T::PHASE_DONE)
		return;
	Tour.ClearResults(); // the lobby again
	for(int i = Tour.m_NumPeople-1; i >= 0; i--)
		if(!Tour.m_aPeople[i].m_Present)
			pSelf->RemovePerson(i);
	pSelf->m_Hold = false;
	pSelf->SetPhase(T::PHASE_LOBBY);
	pSelf->m_Panel = PANEL_NONE;
	pSelf->Save();
	pSelf->Reload();
}
#undef HOST

void CAeTourHost::RegisterCommands(CGameContext *pGameServer)
{
	IConsole *p = pGameServer->Console();
	p->Register("tour_start", "", CFGFLAG_SERVER, ConStart, pGameServer, "Tournament: first match");
	p->Register("tour_pause", "i[on]", CFGFLAG_SERVER, ConPause, pGameServer, "Tournament: 1 = stop, 0 = go on");
	p->Register("tour_next", "", CFGFLAG_SERVER, ConNext, pGameServer, "Tournament: don't wait any longer");
	p->Register("tour_replay", "", CFGFLAG_SERVER, ConReplay, pGameServer, "Tournament: play the match again");
	p->Register("tour_forfeit", "i[side]", CFGFLAG_SERVER, ConForfeit, pGameServer, "Tournament: 0 = red gives up, 1 = blue");
	p->Register("tour_score", "i[match] i[red] i[blue]", CFGFLAG_SERVER, ConScore, pGameServer, "Tournament: correct the score of a match");
	p->Register("tour_points", "i[match] r[list]", CFGFLAG_SERVER, ConPoints, pGameServer, "Tournament: correct the scores of a match without teams (person score person score...)");
	p->Register("tour_adjust", "i[id] i[points]", CFGFLAG_SERVER, ConAdjust, pGameServer, "Tournament: give or take points");
	p->Register("tour_out", "i[person] i[out]", CFGFLAG_SERVER, ConOut, pGameServer, "Tournament: 1 = only watches, 0 = plays");
	p->Register("tour_remove", "i[person]", CFGFLAG_SERVER, ConRemove, pGameServer, "Tournament: forget somebody who left");
	p->Register("tour_team", "i[person] i[team]", CFGFLAG_SERVER, ConTeam, pGameServer, "Tournament: change the team");
	p->Register("tour_draw", "", CFGFLAG_SERVER, ConDraw, pGameServer, "Tournament: draw the teams");
	p->Register("tour_name", "i[team] r[name]", CFGFLAG_SERVER, ConName, pGameServer, "Tournament: name of a team");
	p->Register("tour_end", "", CFGFLAG_SERVER, ConEnd, pGameServer, "Tournament: end it now");
	p->Register("tour_new", "", CFGFLAG_SERVER, ConNew, pGameServer, "Tournament: another one with the same players");
}
