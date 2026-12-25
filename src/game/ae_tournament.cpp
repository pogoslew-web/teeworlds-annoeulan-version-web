#include <base/math.h>
#include <base/system.h>

#include <engine/storage.h>
#include <engine/shared/linereader.h>

#include "ae_maps.h"
#include "ae_tournament.h"

static const char *s_apDefaultTeams[CAeTournament::MAX_TEAMS] = {"Renards", "Cactus", "Pieuvres", "Abeilles"};
static const char *s_apModeTypes[CAeTournament::NUM_MODES] = {"dm", "tdm", "ctf", "zone"};

static const struct { int m_Mode; const char *m_pMap; } s_aaDefaultMatches[2][CAeTournament::MAX_MATCHES] = {
	{
		{CAeTournament::MODE_DM, "dm1"}, {CAeTournament::MODE_DM, "Givrefolie"}, {CAeTournament::MODE_DM, "dm7"},
		{CAeTournament::MODE_DM, "Cactorama"}, {CAeTournament::MODE_DM, "dm6"}, {CAeTournament::MODE_DM, "dm2"}, {CAeTournament::MODE_DM, "dm8"},
	},
	{
		{CAeTournament::MODE_TDM, "Givrefolie"}, {CAeTournament::MODE_CTF, "ctf5"}, {CAeTournament::MODE_ZONE, "Cactorama"},
		{CAeTournament::MODE_TDM, "dm7"}, {CAeTournament::MODE_CTF, "ctf2"}, {CAeTournament::MODE_ZONE, "dm7"}, {CAeTournament::MODE_CTF, "Lianapolis"},
	},
};

static unsigned Random(unsigned *pState)
{
	*pState ^= *pState<<13;
	*pState ^= *pState>>17;
	*pState ^= *pState<<5;
	return *pState>>4;
}

static void Shuffle(int *pList, int Num, unsigned *pState)
{
	for(int i = Num-1; i > 0; i--)
	{
		const int j = Random(pState)%(i+1);
		const int Temp = pList[i];
		pList[i] = pList[j];
		pList[j] = Temp;
	}
}

const char *CAeTournament::ModeType(int Mode) { return s_apModeTypes[clamp(Mode, 0, NUM_MODES-1)]; }

void CAeTournament::CopyName(char *pDst, const char *pSrc)
{
	str_copy(pDst, pSrc, NAME_SIZE);
	// no half character at the end
	while(pDst[0] && !str_utf8_check(pDst))
		pDst[str_length(pDst)-1] = 0;
	str_sanitize_cc(pDst);
}

int CAeTournament::SoloPoints(int Rank)
{
	static const int s_aPoints[] = {15, 12, 10, 8, 7, 6, 5, 4, 3, 2, 1};
	return Rank >= 1 && Rank <= (int)(sizeof(s_aPoints)/sizeof(s_aPoints[0])) ? s_aPoints[Rank-1] : 0;
}

//////////////////////////////////////////////////
// choices
//////////////////////////////////////////////////
void CAeTournament::Reset()
{
	mem_zero(this, sizeof(*this));
	m_Minutes = 8;
	m_Classes = 1;
	m_ClassLimit = 2;
	m_AutoPause = 1;
	for(int i = 0; i < MAX_TEAMS; i++)
		str_copy(m_aaTeamNames[i], s_apDefaultTeams[i], sizeof(m_aaTeamNames[i]));
	m_Formula = -1;
	SetFormula(FORMULA_SOLO, 4, 5);
	ClearResults();
}

void CAeTournament::ClearResults()
{
	m_Phase = PHASE_LOBBY;
	m_Current = 0;
	m_aDate[0] = 0;
	for(int i = 0; i < MAX_TEAMS; i++)
		m_aTeamAdjust[i] = 0;
	for(int i = 0; i < MAX_PEOPLE; i++)
		m_aPeople[i].m_Adjust = 0;
	for(int m = 0; m < MAX_MATCHES; m++)
	{
		CMatch *p = &m_aMatches[m];
		p->m_Done = false;
		p->m_aScore[0] = p->m_aScore[1] = 0;
		p->m_Forfeit = -1;
		for(int i = 0; i < MAX_PEOPLE; i++)
		{
			p->m_aSide[i] = SIDE_NONE;
			p->m_aPoints[i] = 0;
		}
	}
	SetTeamsOfMatches();
}

void CAeTournament::SetFormula(int Formula, int NumTeams, int NumMatches)
{
	Formula = clamp(Formula, 0, NUM_FORMULAS-1);
	// the modes for one player and for teams have other maps
	if(m_Formula < 0 || (Formula == FORMULA_SOLO) != (m_Formula == FORMULA_SOLO))
		for(int m = 0; m < MAX_MATCHES; m++)
		{
			m_aMatches[m].m_Mode = s_aaDefaultMatches[Formula != FORMULA_SOLO][m].m_Mode;
			str_copy(m_aMatches[m].m_aMap, s_aaDefaultMatches[Formula != FORMULA_SOLO][m].m_pMap, sizeof(m_aMatches[m].m_aMap));
		}
	m_Formula = Formula;
	m_NumTeams = clamp(NumTeams, 2, (int)MAX_TEAMS);
	if(Formula == FORMULA_TEAMS)
		m_NumMatches = m_NumTeams == 4 ? 7 : m_NumTeams == 3 ? 4 : 3;
	else
		m_NumMatches = clamp(NumMatches, 1, (int)MAX_MATCHES);
	for(int i = 0; i < m_NumPeople; i++)
		if(m_aPeople[i].m_Team >= m_NumTeams)
			m_aPeople[i].m_Team = -1;
	SetTeamsOfMatches();
}

void CAeTournament::SetTeamsOfMatches()
{
	// nobody waits longer than necessary, and the sides change
	static const int s_aaFour[6][2] = {{0, 1}, {2, 3}, {2, 0}, {1, 3}, {3, 0}, {1, 2}};
	static const int s_aaThree[3][2] = {{0, 1}, {1, 2}, {2, 0}};
	for(int m = 0; m < MAX_MATCHES; m++)
	{
		int *pTeams = m_aMatches[m].m_aTeams;
		pTeams[0] = pTeams[1] = -1;
		if(!TeamFormula() || m >= m_NumMatches || IsFinal(m))
			continue;
		pTeams[0] = m_NumTeams == 4 ? s_aaFour[m][0] : m_NumTeams == 3 ? s_aaThree[m][0] : m&1;
		pTeams[1] = m_NumTeams == 4 ? s_aaFour[m][1] : m_NumTeams == 3 ? s_aaThree[m][1] : (m&1)^1;
	}
}

//////////////////////////////////////////////////
// people
//////////////////////////////////////////////////
int CAeTournament::FindPerson(const char *pName) const
{
	for(int i = 0; i < m_NumPeople; i++)
		if(str_comp(m_aPeople[i].m_aName, pName) == 0)
			return i;
	return -1;
}

int CAeTournament::AddPerson(const char *pName)
{
	if(m_NumPeople >= MAX_PEOPLE)
		return -1;
	const int ID = m_NumPeople++;
	CPerson *p = &m_aPeople[ID];
	mem_zero(p, sizeof(*p));
	str_copy(p->m_aName, pName, sizeof(p->m_aName));
	p->m_Team = -1;
	for(int m = 0; m < MAX_MATCHES; m++)
	{
		m_aMatches[m].m_aSide[ID] = SIDE_NONE;
		m_aMatches[m].m_aPoints[ID] = 0;
	}
	return ID;
}

void CAeTournament::RemovePerson(int ID)
{
	if(m_Phase != PHASE_LOBBY || ID < 0 || ID >= m_NumPeople)
		return;
	for(int i = ID; i < m_NumPeople-1; i++)
		m_aPeople[i] = m_aPeople[i+1];
	m_NumPeople--;
}

int CAeTournament::NumActive() const
{
	int Num = 0;
	for(int i = 0; i < m_NumPeople; i++)
		Num += !m_aPeople[i].m_Out;
	return Num;
}

int CAeTournament::TeamSize(int Team) const
{
	int Num = 0;
	for(int i = 0; i < m_NumPeople; i++)
		Num += !m_aPeople[i].m_Out && m_aPeople[i].m_Team == Team;
	return Num;
}

int CAeTournament::SmallestTeam() const
{
	int Best = 0;
	for(int t = 1; t < m_NumTeams; t++)
		if(TeamSize(t) < TeamSize(Best))
			Best = t;
	return Best;
}

void CAeTournament::DrawTeams(unsigned Seed)
{
	Seed |= 1;
	int aList[MAX_PEOPLE], Num = 0;
	for(int i = 0; i < m_NumPeople; i++)
	{
		m_aPeople[i].m_Team = -1;
		if(!m_aPeople[i].m_Out)
			aList[Num++] = i;
	}
	Shuffle(aList, Num, &Seed);
	for(int i = 0; i < Num; i++)
		m_aPeople[aList[i]].m_Team = i%m_NumTeams;
}

void CAeTournament::FillTeams()
{
	if(!TeamFormula())
		return;
	for(int i = 0; i < m_NumPeople; i++)
		if(!m_aPeople[i].m_Out && m_aPeople[i].m_Team < 0)
			m_aPeople[i].m_Team = SmallestTeam();
}

const char *CAeTournament::CannotStart() const
{
	const int Num = NumActive();
	if(TeamFormula())
	{
		if(Num < m_NumTeams)
			return "Il faut au moins un joueur par équipe.";
		int Missing = 0, Free = 0;
		for(int t = 0; t < m_NumTeams; t++)
			Missing += TeamSize(t) == 0;
		for(int i = 0; i < m_NumPeople; i++)
			Free += !m_aPeople[i].m_Out && m_aPeople[i].m_Team < 0;
		if(Missing > Free)
			return "Une équipe est vide : change un joueur d'équipe.";
	}
	else if(Num < 2)
		return "Il faut au moins deux joueurs.";
	return 0;
}

//////////////////////////////////////////////////
// matches
//////////////////////////////////////////////////
void CAeTournament::PrepareMatch(unsigned Seed)
{
	CMatch *p = &m_aMatches[m_Current];
	Seed |= 1;
	p->m_Done = false;
	p->m_aScore[0] = p->m_aScore[1] = 0;
	p->m_Forfeit = -1;
	for(int i = 0; i < MAX_PEOPLE; i++)
	{
		p->m_aSide[i] = SIDE_NONE;
		p->m_aPoints[i] = 0;
	}

	if(TeamFormula())
	{
		FillTeams();
		if(IsFinal(m_Current))
		{
			CRank aRanks[MAX_PEOPLE];
			Ranking(aRanks);
			p->m_aTeams[0] = aRanks[0].m_ID;
			p->m_aTeams[1] = aRanks[1].m_ID;
		}
		for(int i = 0; i < m_NumPeople; i++)
			if(!m_aPeople[i].m_Out)
				p->m_aSide[i] = m_aPeople[i].m_Team == p->m_aTeams[0] ? 0 : m_aPeople[i].m_Team == p->m_aTeams[1] ? 1 : (int)SIDE_NONE;
		return;
	}

	// those who are here come first, the server has got 16 places
	int aList[MAX_PEOPLE], Num = 0, NumPresent = 0;
	for(int Pass = 1; Pass >= 0; Pass--)
	{
		for(int i = 0; i < m_NumPeople; i++)
			if(!m_aPeople[i].m_Out && m_aPeople[i].m_Present == (Pass == 1) && Num < MAX_PLAYING)
				aList[Num++] = i;
		if(Pass)
			NumPresent = Num;
	}
	if(m_Formula == FORMULA_SOLO)
	{
		for(int i = 0; i < Num; i++)
			p->m_aSide[aList[i]] = 0;
		return;
	}

	// mixed teams: the best of many draws, with new mates and about the same strength
	int aPoints[MAX_PEOPLE] = {0};
	CRank aRanks[MAX_PEOPLE];
	const int NumRanks = Ranking(aRanks);
	for(int i = 0; i < NumRanks; i++)
		aPoints[aRanks[i].m_ID] = aRanks[i].m_Points;
	int aaMates[MAX_PEOPLE][MAX_PEOPLE] = {{0}};
	for(int m = 0; m < m_Current; m++)
		for(int i = 0; i < m_NumPeople; i++)
			for(int j = 0; j < i; j++)
				if(m_aMatches[m].m_aSide[i] != SIDE_NONE && m_aMatches[m].m_aSide[i] == m_aMatches[m].m_aSide[j])
					aaMates[i][j]++;
	int BestCost = -1;
	for(int Try = 0; Try < 300; Try++)
	{
		// everybody who is here first, so that both sides have the same number of them
		Shuffle(aList, NumPresent, &Seed);
		Shuffle(aList+NumPresent, Num-NumPresent, &Seed);
		int Cost = 0, Strength = 0;
		for(int i = 0; i < Num; i++)
		{
			Strength += i&1 ? aPoints[aList[i]] : -aPoints[aList[i]];
			for(int j = i&1; j < i; j += 2)
			{
				const int n = aaMates[max(aList[i], aList[j])][min(aList[i], aList[j])];
				Cost += n*n*2;
			}
		}
		Cost += absolute(Strength)*2;
		if(BestCost < 0 || Cost < BestCost)
		{
			BestCost = Cost;
			for(int i = 0; i < Num; i++)
				p->m_aSide[aList[i]] = i&1;
		}
	}
}

int CAeTournament::SideOf(int Person, int Match) const
{
	return Person >= 0 && Person < m_NumPeople && Match >= 0 && Match < m_NumMatches ? m_aMatches[Match].m_aSide[Person] : (int)SIDE_NONE;
}

void CAeTournament::SetResult(int Red, int Blue, int Forfeit)
{
	CMatch *p = &m_aMatches[m_Current];
	p->m_aScore[0] = Red;
	p->m_aScore[1] = Blue;
	p->m_Forfeit = Forfeit;
	p->m_Done = true;
}

void CAeTournament::Unplay(int Match)
{
	if(Match < 0 || Match >= m_NumMatches)
		return;
	m_aMatches[Match].m_Done = false;
	m_Current = Match;
	// the teams of the final aren't known any more
	if(HasFinal() && Match < m_NumMatches-1)
		m_aMatches[m_NumMatches-1].m_aTeams[0] = m_aMatches[m_NumMatches-1].m_aTeams[1] = -1;
}

bool CAeTournament::CorrectScore(int Match, int Red, int Blue)
{
	if(m_Formula == FORMULA_SOLO || Match < 0 || Match >= m_NumMatches || !m_aMatches[Match].m_Done)
		return false;
	// a final needs a winner
	if(IsFinal(Match) && Red == Blue)
		return false;
	m_aMatches[Match].m_aScore[0] = clamp(Red, 0, 9999);
	m_aMatches[Match].m_aScore[1] = clamp(Blue, 0, 9999);
	m_aMatches[Match].m_Forfeit = -1;
	return true;
}

bool CAeTournament::CorrectPoints(int Match, int Person, int Points)
{
	if(m_Formula != FORMULA_SOLO || Match < 0 || Match >= m_NumMatches || !m_aMatches[Match].m_Done || SideOf(Person, Match) == SIDE_NONE)
		return false;
	m_aMatches[Match].m_aPoints[Person] = clamp(Points, -999, 9999);
	return true;
}

void CAeTournament::SideName(int Match, int Side, char *pBuf, int Size) const
{
	const int Team = m_aMatches[Match].m_aTeams[Side];
	if(TeamFormula() && Team >= 0)
		str_copy(pBuf, m_aaTeamNames[Team], Size);
	else if(TeamFormula())
		str_copy(pBuf, Side ? "2e" : "1er", Size);
	else
		str_copy(pBuf, Side ? "Bleus" : "Rouges", Size);
}

void CAeTournament::MatchTitle(int Match, char *pBuf, int Size) const
{
	if(IsFinal(Match))
		str_copy(pBuf, "Finale", Size);
	else
		str_format(pBuf, Size, "Match %d / %d", Match+1, m_NumMatches);
}

//////////////////////////////////////////////////
// points
//////////////////////////////////////////////////
int CAeTournament::MatchBest(int Match, int Side) const
{
	int Best = 0;
	for(int i = 0; i < m_NumPeople; i++)
		if(m_aMatches[Match].m_aSide[i] != SIDE_NONE && (Side < 0 || m_aMatches[Match].m_aSide[i] == Side))
			Best = max(Best, m_aMatches[Match].m_aPoints[i]);
	return Best;
}

int CAeTournament::PersonPoints(int Person, int Match) const
{
	const CMatch *p = &m_aMatches[Match];
	const int Side = p->m_aSide[Person];
	if(!p->m_Done || Side == SIDE_NONE || TeamFormula())
		return 0;
	if(m_Formula == FORMULA_SOLO)
	{
		int Rank = 1;
		for(int i = 0; i < m_NumPeople; i++)
			Rank += p->m_aSide[i] != SIDE_NONE && p->m_aPoints[i] > p->m_aPoints[Person];
		return SoloPoints(Rank);
	}
	const int Best = MatchBest(Match, Side);
	return (p->m_aScore[Side] > p->m_aScore[Side^1] ? 3 : p->m_aScore[Side] == p->m_aScore[Side^1] ? 1 : 0) + (Best > 0 && p->m_aPoints[Person] == Best ? 2 : 0);
}

int CAeTournament::Ranking(CRank *pRanks) const
{
	int Num = 0, Last = -1;
	for(int m = 0; m < m_NumMatches; m++)
		if(m_aMatches[m].m_Done)
			Last = m;
	// the final alone decides about the first two places
	const bool FinalDone = HasFinal() && m_aMatches[m_NumMatches-1].m_Done;
	const int NumCounting = HasFinal() ? m_NumMatches-1 : m_NumMatches;

	if(TeamFormula())
	{
		for(int t = 0; t < m_NumTeams; t++)
		{
			CRank *r = &pRanks[Num++];
			mem_zero(r, sizeof(*r));
			r->m_ID = t;
			r->m_Points = m_aTeamAdjust[t];
			for(int m = 0; m < NumCounting; m++)
			{
				const CMatch *p = &m_aMatches[m];
				if(!p->m_Done || (p->m_aTeams[0] != t && p->m_aTeams[1] != t))
					continue;
				const int Side = p->m_aTeams[1] == t;
				const int Own = p->m_aScore[Side], Other = p->m_aScore[Side^1];
				const int Points = Own > Other ? 3 : Own == Other ? 1 : 0;
				r->m_Points += Points;
				r->m_Played++;
				r->m_Won += Own > Other;
				// a kill, a flag and a second in the zone aren't worth the same
				const int Most = max(max(absolute(Own), absolute(Other)), 1);
				r->m_Diff += clamp(round_to_int(10.0f*(Own-Other)/Most), -10, 10);
				if(m == Last)
					r->m_Gain = Points;
			}
		}
	}
	else
	{
		for(int i = 0; i < m_NumPeople; i++)
		{
			CRank *r = &pRanks[Num];
			mem_zero(r, sizeof(*r));
			r->m_ID = i;
			r->m_Points = m_aPeople[i].m_Adjust;
			for(int m = 0; m < m_NumMatches; m++)
			{
				const CMatch *p = &m_aMatches[m];
				if(!p->m_Done || p->m_aSide[i] == SIDE_NONE)
					continue;
				const int Points = PersonPoints(i, m);
				r->m_Points += Points;
				r->m_Played++;
				if(m_Formula == FORMULA_SOLO)
					r->m_Won += Points == SoloPoints(1);
				else
					r->m_Won += p->m_aScore[p->m_aSide[i]] > p->m_aScore[p->m_aSide[i]^1];
				if(m == Last)
					r->m_Gain = Points;
			}
			// who never played and doesn't want to isn't in the list
			if(!m_aPeople[i].m_Out || r->m_Played)
				Num++;
		}
	}

	// sort, equals keep their order
	const CMatch *pFinal = &m_aMatches[m_NumMatches-1];
	const int Winner = FinalDone ? pFinal->m_aTeams[pFinal->m_aScore[1] > pFinal->m_aScore[0]] : -1;
	const int Second = FinalDone ? pFinal->m_aTeams[pFinal->m_aScore[1] <= pFinal->m_aScore[0]] : -1;
	#define PLACE(r) ((r).m_ID == Winner ? 2 : (r).m_ID == Second ? 1 : 0)
	#define BETTER(a, b) (FinalDone && PLACE(a) != PLACE(b) ? PLACE(a) > PLACE(b) : (a).m_Points != (b).m_Points ? (a).m_Points > (b).m_Points : \
		TeamFormula() ? (a).m_Diff > (b).m_Diff : (a).m_Won > (b).m_Won)
	for(int i = 1; i < Num; i++)
	{
		const CRank r = pRanks[i];
		int k = i;
		for(; k > 0 && BETTER(r, pRanks[k-1]); k--)
			pRanks[k] = pRanks[k-1];
		pRanks[k] = r;
	}
	for(int i = 0; i < Num; i++)
		pRanks[i].m_Rank = i > 0 && !BETTER(pRanks[i-1], pRanks[i]) ? pRanks[i-1].m_Rank : i+1;
	#undef BETTER
	#undef PLACE
	return Num;
}

int CAeTournament::BestPlayer(int *pTitles) const
{
	int BestID = -1, BestTitles = 0;
	float BestShare = 0;
	for(int i = 0; i < m_NumPeople; i++)
	{
		int Titles = 0;
		float Share = 0;
		for(int m = 0; m < m_NumMatches; m++)
		{
			const int Best = m_aMatches[m].m_Done ? MatchBest(m, -1) : 0;
			if(Best <= 0 || m_aMatches[m].m_aSide[i] == SIDE_NONE)
				continue;
			Titles += m_aMatches[m].m_aPoints[i] == Best;
			Share += max(m_aMatches[m].m_aPoints[i], 0)/(float)Best;
		}
		if(Titles > BestTitles || (Titles == BestTitles && Titles && Share > BestShare))
		{
			BestID = i;
			BestTitles = Titles;
			BestShare = Share;
		}
	}
	if(pTitles)
		*pTitles = BestTitles;
	return BestID;
}

//////////////////////////////////////////////////
// text
//////////////////////////////////////////////////
void CAeTournament::Write(FLine pfnLine, void *pUser) const
{
	char aBuf[LINE_SIZE];
	str_format(aBuf, sizeof(aBuf), "tournament 1 %d %d %d %d %d %d %d %d %d", m_Formula, m_NumTeams, m_NumMatches, m_Minutes, m_Classes, m_AutoPause, m_Phase, m_Current, m_ClassLimit);
	pfnLine(aBuf, pUser);
	if(m_aDate[0])
	{
		str_format(aBuf, sizeof(aBuf), "date %s", m_aDate);
		pfnLine(aBuf, pUser);
	}
	for(int t = 0; t < MAX_TEAMS; t++)
	{
		str_format(aBuf, sizeof(aBuf), "team %d %d %s", t, m_aTeamAdjust[t], m_aaTeamNames[t]);
		pfnLine(aBuf, pUser);
	}
	for(int i = 0; i < m_NumPeople; i++)
	{
		const CPerson *p = &m_aPeople[i];
		str_format(aBuf, sizeof(aBuf), "person %d %d %d %d %d %s", i, p->m_Team, p->m_Out, p->m_Present, p->m_Adjust, p->m_aName);
		pfnLine(aBuf, pUser);
	}
	for(int m = 0; m < MAX_MATCHES; m++)
	{
		const CMatch *p = &m_aMatches[m];
		str_format(aBuf, sizeof(aBuf), "match %d %d %d %d %d %d %d %d %s", m, p->m_Mode, p->m_aTeams[0], p->m_aTeams[1], p->m_Done, p->m_aScore[0], p->m_aScore[1], p->m_Forfeit, p->m_aMap);
		pfnLine(aBuf, pUser);
		// only those who played
		str_format(aBuf, sizeof(aBuf), "played %d", m);
		bool Any = false;
		for(int i = 0; i < m_NumPeople; i++)
			if(p->m_aSide[i] != SIDE_NONE)
			{
				char aPerson[32];
				str_format(aPerson, sizeof(aPerson), " %d:%d:%d", i, p->m_aSide[i], clamp(p->m_aPoints[i], -9999, 99999));
				str_append(aBuf, aPerson, sizeof(aBuf));
				Any = true;
			}
		if(Any)
			pfnLine(aBuf, pUser);
	}
}

// reads the numbers in front of a line, returns the rest or 0
static const char *ReadInts(const char *pText, int *pValues, int Num)
{
	for(int i = 0; i < Num; i++)
	{
		if(*pText != ' ' || !((pText[1] >= '0' && pText[1] <= '9') || (pText[1] == '-' && pText[2] >= '0' && pText[2] <= '9')))
			return 0;
		pText++;
		pValues[i] = str_toint(pText);
		if(*pText == '-')
			pText++;
		while(*pText >= '0' && *pText <= '9')
			pText++;
	}
	return pText;
}

static bool ReadName(char *pDst, const char *pSrc)
{
	if(!pSrc || pSrc[0] != ' ')
		return false;
	CAeTournament::CopyName(pDst, pSrc+1);
	return pDst[0] != 0;
}

bool CAeTournament::ReadLine(const char *pLine)
{
	int v[9];
	if(const char *p = str_startswith(pLine, "tournament"))
	{
		p = ReadInts(p, v, 9);
		if(!p || v[0] != 1)
			return false;
		int Limit;
		// older files don't have it
		if(!ReadInts(p, &Limit, 1))
			Limit = 0;
		Reset();
		SetFormula(v[1], v[2], v[3]);
		m_Minutes = clamp(v[4], 1, 60);
		m_Classes = v[5] != 0;
		m_AutoPause = v[6] != 0;
		m_ClassLimit = clamp(Limit, 0, 8);
		m_Phase = clamp(v[7], 0, (int)PHASE_DONE);
		m_Current = clamp(v[8], 0, m_NumMatches-1);
		return true;
	}
	if(const char *p = str_startswith(pLine, "date "))
	{
		if(!ValidDate(p))
			return false;
		str_copy(m_aDate, p, sizeof(m_aDate));
		return true;
	}
	if(const char *p = str_startswith(pLine, "team"))
	{
		p = ReadInts(p, v, 2);
		if(!p || v[0] < 0 || v[0] >= MAX_TEAMS || !ReadName(m_aaTeamNames[v[0]], p))
			return false;
		m_aTeamAdjust[v[0]] = clamp(v[1], -99, 99);
		return true;
	}
	if(const char *p = str_startswith(pLine, "person"))
	{
		char aName[NAME_SIZE];
		p = ReadInts(p, v, 5);
		if(!p || v[0] != m_NumPeople || !ReadName(aName, p) || AddPerson(aName) < 0)
			return false;
		CPerson *pPerson = &m_aPeople[v[0]];
		pPerson->m_Team = v[1] >= 0 && v[1] < m_NumTeams ? v[1] : -1;
		pPerson->m_Out = v[2] != 0;
		pPerson->m_Present = v[3] != 0;
		pPerson->m_Adjust = clamp(v[4], -99, 99);
		return true;
	}
	if(const char *p = str_startswith(pLine, "match"))
	{
		p = ReadInts(p, v, 8);
		if(!p || v[0] < 0 || v[0] >= MAX_MATCHES || !ReadName(m_aMatches[v[0]].m_aMap, p))
			return false;
		CMatch *pMatch = &m_aMatches[v[0]];
		pMatch->m_Mode = m_Formula == FORMULA_SOLO ? (int)MODE_DM : clamp(v[1], (int)MODE_TDM, NUM_MODES-1);
		// the schedule is known, only the teams of the final aren't
		if(IsFinal(v[0]) && v[2] >= 0 && v[2] < m_NumTeams && v[3] >= 0 && v[3] < m_NumTeams && v[2] != v[3])
		{
			pMatch->m_aTeams[0] = v[2];
			pMatch->m_aTeams[1] = v[3];
		}
		pMatch->m_Done = v[4] != 0;
		pMatch->m_aScore[0] = clamp(v[5], -9999, 99999);
		pMatch->m_aScore[1] = clamp(v[6], -9999, 99999);
		pMatch->m_Forfeit = clamp(v[7], -1, 1);
		return true;
	}
	if(const char *p = str_startswith(pLine, "played"))
	{
		p = ReadInts(p, v, 1);
		if(!p || v[0] < 0 || v[0] >= MAX_MATCHES)
			return false;
		CMatch *pMatch = &m_aMatches[v[0]];
		while(*p == ' ')
		{
			int aPerson[3];
			for(int k = 0; k < 3; k++)
			{
				p++;
				aPerson[k] = str_toint(p);
				while(*p == '-' || (*p >= '0' && *p <= '9'))
					p++;
				if(k < 2 && *p != ':')
					return false;
			}
			if(aPerson[0] < 0 || aPerson[0] >= m_NumPeople)
				return false;
			pMatch->m_aSide[aPerson[0]] = clamp(aPerson[1], 0, 1);
			pMatch->m_aPoints[aPerson[0]] = clamp(aPerson[2], -9999, 99999);
		}
		return true;
	}
	return false;
}

bool CAeTournament::Check()
{
	for(int m = 0; m < m_NumMatches; m++)
	{
		if(!m_aMatches[m].m_aMap[0])
			return false;
		// matches are played one after the other
		if(m > m_Current || (m < m_Current && !m_aMatches[m].m_Done))
		{
			if(m < m_Current)
				return false;
			m_aMatches[m].m_Done = false;
		}
		if(IsFinal(m) && m_aMatches[m].m_Done && (m_aMatches[m].m_aTeams[0] < 0 || m_aMatches[m].m_aScore[0] == m_aMatches[m].m_aScore[1]))
			return false;
	}
	if(m_Phase == PHASE_DONE && !m_aMatches[m_Current].m_Done && m_Current == 0)
		m_Phase = PHASE_LOBBY;
	return true;
}

struct CLineTarget { IOHANDLE m_File; bool m_Ok; };

static void LineToFile(const char *pLine, void *pUser)
{
	CLineTarget *pTarget = (CLineTarget *)pUser;
	const unsigned Length = str_length(pLine);
	pTarget->m_Ok &= io_write(pTarget->m_File, pLine, Length) == Length;
	pTarget->m_Ok &= io_write(pTarget->m_File, "\n", 1) == 1;
}

bool CAeTournament::Save(IStorage *pStorage) const
{
	// a power failure in this moment must not destroy the old file
	const char *pTemp = TempName();
	CLineTarget Target;
	Target.m_File = pStorage->OpenFile(pTemp, IOFLAG_WRITE, IStorage::TYPE_SAVE);
	Target.m_Ok = true;
	if(!Target.m_File)
		return false;
	Write(LineToFile, &Target);
	LineToFile("end", &Target);
	io_flush(Target.m_File);
	io_close(Target.m_File);
	if(!Target.m_Ok)
		return false;
	if(pStorage->RenameFile(pTemp, FileName(), IStorage::TYPE_SAVE))
		return true;
	// Windows doesn't replace a file, Load() knows the other name
	pStorage->RemoveFile(FileName(), IStorage::TYPE_SAVE);
	return pStorage->RenameFile(pTemp, FileName(), IStorage::TYPE_SAVE);
}

bool CAeTournament::Load(IStorage *pStorage)
{
	return LoadFile(pStorage, FileName()) || LoadFile(pStorage, TempName());
}

bool CAeTournament::LoadFile(IStorage *pStorage, const char *pName)
{
	Reset();
	IOHANDLE File = pStorage->OpenFile(pName, IOFLAG_READ, IStorage::TYPE_SAVE);
	if(!File)
		return false;
	CLineReader Reader;
	Reader.Init(File);
	bool Ok = true, First = true, End = false;
	while(const char *pLine = Reader.Get())
	{
		if(str_comp(pLine, "end") == 0)
		{
			End = true;
			break;
		}
		if(First && !str_startswith(pLine, "tournament"))
			Ok = false;
		First = false;
		if(!ReadLine(pLine))
			Ok = false;
	}
	io_close(File);
	if(Ok && End && Check())
		return true;
	Reset();
	return false;
}

//////////////////////////////////////////////////
// results
//////////////////////////////////////////////////
bool CAeTournament::ValidDate(const char *pDate)
{
	// part of a file name
	static const char s_aPattern[] = "0000-00-00_00-00-00";
	for(int i = 0; i < (int)sizeof(s_aPattern); i++)
		if(s_aPattern[i] == '0' ? pDate[i] < '0' || pDate[i] > '9' : pDate[i] != s_aPattern[i])
			return false;
	return true;
}

void CAeTournament::FormatDate(char *pBuf, int Size, const char *pDate)
{
	if(ValidDate(pDate))
		str_format(pBuf, Size, "%.2s/%.2s/%.4s à %.2s:%.2s", pDate+8, pDate+5, pDate, pDate+11, pDate+14);
	else
		str_copy(pBuf, "", Size);
}

void CAeTournament::Report(FLine pfnLine, void *pUser) const
{
	static const char *s_apFormulas[NUM_FORMULAS] = {"Chacun pour soi", "Équipes fixes", "Équipes mélangées"};
	static const char *s_apModes[NUM_MODES] = {"Chacun pour soi", "Par équipes", "Capture du drapeau", "Garder la zone"};
	char aBuf[1024], aPart[256], aaSides[2][NAME_SIZE];
	FormatDate(aPart, sizeof(aPart), m_aDate);
	str_format(aBuf, sizeof(aBuf), "Tournoi du %s", aPart);
	pfnLine(aBuf, pUser);
	str_format(aBuf, sizeof(aBuf), "%s, matchs de %d min, %s", s_apFormulas[m_Formula], m_Minutes, m_Classes ? "avec classes" : "jeu de base");
	pfnLine(aBuf, pUser);

	pfnLine("", pUser);
	pfnLine("CLASSEMENT", pUser);
	CRank aRanks[MAX_PEOPLE];
	const int Num = Ranking(aRanks);
	for(int i = 0; i < Num; i++)
	{
		const int ID = aRanks[i].m_ID;
		const int Adjust = TeamFormula() ? m_aTeamAdjust[ID] : m_aPeople[ID].m_Adjust;
		str_format(aBuf, sizeof(aBuf), absolute(aRanks[i].m_Points) < 2 ? "%d. %s : %d point" : "%d. %s : %d points", aRanks[i].m_Rank, TeamFormula() ? m_aaTeamNames[ID] : m_aPeople[ID].m_aName, aRanks[i].m_Points);
		if(Adjust)
		{
			str_format(aPart, sizeof(aPart), Adjust > 0 ? ", dont %d de bonus" : ", malus de %d", absolute(Adjust));
			str_append(aBuf, aPart, sizeof(aBuf));
		}
		pfnLine(aBuf, pUser);
	}
	int Titles;
	const int Best = BestPlayer(&Titles);
	if(Best >= 0)
	{
		str_format(aBuf, sizeof(aBuf), Titles == 1 ? "Meilleur joueur : %s, premier dans %d match" : "Meilleur joueur : %s, premier dans %d matchs", m_aPeople[Best].m_aName, Titles);
		pfnLine(aBuf, pUser);
	}

	if(TeamFormula())
	{
		pfnLine("", pUser);
		pfnLine("ÉQUIPES", pUser);
		for(int t = 0; t < m_NumTeams; t++)
		{
			str_format(aBuf, sizeof(aBuf), "%s :", m_aaTeamNames[t]);
			bool First = true;
			for(int i = 0; i < m_NumPeople; i++)
				if(m_aPeople[i].m_Team == t && !m_aPeople[i].m_Out)
				{
					str_format(aPart, sizeof(aPart), First ? " %s" : ", %s", m_aPeople[i].m_aName);
					str_append(aBuf, aPart, sizeof(aBuf));
					First = false;
				}
			pfnLine(aBuf, pUser);
		}
	}

	pfnLine("", pUser);
	pfnLine("MATCHS", pUser);
	for(int m = 0; m < m_NumMatches; m++)
	{
		const CMatch *p = &m_aMatches[m];
		if(!p->m_Done)
			continue;
		if(IsFinal(m))
			str_copy(aPart, "Finale", sizeof(aPart));
		else
			str_format(aPart, sizeof(aPart), "%d.", m+1);
		if(m_Formula == FORMULA_SOLO)
			str_format(aBuf, sizeof(aBuf), "%s %s", aPart, CAeMapName(p->m_aMap).Get());
		else
		{
			SideName(m, 0, aaSides[0], sizeof(aaSides[0]));
			SideName(m, 1, aaSides[1], sizeof(aaSides[1]));
			str_format(aBuf, sizeof(aBuf), "%s %s, %s : %s %d - %d %s%s", aPart, CAeMapName(p->m_aMap).Get(), s_apModes[p->m_Mode], aaSides[0], p->m_aScore[0], p->m_aScore[1], aaSides[1], p->m_Forfeit >= 0 ? " (forfait)" : "");
		}
		pfnLine(aBuf, pUser);

		// everybody with the score in the game, a few on each line
		for(int Side = 0; Side < 2; Side++)
		{
			int aList[MAX_PEOPLE], NumList = 0;
			for(int i = 0; i < m_NumPeople; i++)
			{
				if(p->m_aSide[i] != Side)
					continue;
				int k = NumList++;
				for(; k > 0 && p->m_aPoints[aList[k-1]] < p->m_aPoints[i]; k--)
					aList[k] = aList[k-1];
				aList[k] = i;
			}
			for(int i = 0; i < NumList; i++)
			{
				if(i%4 == 0)
				{
					if(m_Formula == FORMULA_SOLO || i)
						str_copy(aBuf, "   ", sizeof(aBuf));
					else
						str_format(aBuf, sizeof(aBuf), "   %s :", aaSides[Side]);
				}
				str_format(aPart, sizeof(aPart), i == NumList-1 ? " %s %d" : " %s %d,", m_aPeople[aList[i]].m_aName, p->m_aPoints[aList[i]]);
				str_append(aBuf, aPart, sizeof(aBuf));
				if(i%4 == 3 || i == NumList-1)
					pfnLine(aBuf, pUser);
			}
		}
	}
}

static void ReportToFile(const char *pLine, void *pUser)
{
	LineToFile(pLine[0] ? pLine : " ", pUser);
}

bool CAeTournament::SaveReport(IStorage *pStorage) const
{
	if(!ValidDate(m_aDate) || !m_aMatches[0].m_Done)
		return true; // nothing to keep
	char aName[128];
	ResultFile(aName, sizeof(aName), m_aDate);
	pStorage->CreateFolder(ResultFolder(), IStorage::TYPE_SAVE);
	CLineTarget Target;
	Target.m_File = pStorage->OpenFile(aName, IOFLAG_WRITE, IStorage::TYPE_SAVE);
	Target.m_Ok = true;
	if(!Target.m_File)
		return false;
	Report(ReportToFile, &Target);
	io_close(Target.m_File);
	return Target.m_Ok;
}
