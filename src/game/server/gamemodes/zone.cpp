/* AnnoeuLan Edition - zone mode: the team that is alone in the zone scores every second */
#include <engine/shared/config.h>
#include <generated/server_data.h>
#include <game/annoeulan.h>
#include <game/server/ae_nav.h>
#include <game/server/entities/character.h>
#include <game/server/gamecontext.h>
#include <game/server/player.h>
#include "zone.h"

CGameControllerZone::CGameControllerZone(CGameContext *pGameServer)
: IGameController(pGameServer)
{
	m_pGameType = "ZONE";
	m_GameFlags = GAMEFLAG_TEAMS;
	m_NumZones = 0;
	m_Current = -1;
	m_MoveTick = 0;
	m_State = AEZONE_FREE;
	m_HoldTicks = 0;
	for(int i = 0; i < NUM_MARKS; i++)
		m_aMarkIDs[i] = Server()->SnapNewID();
}

CGameControllerZone::~CGameControllerZone()
{
	for(int i = 0; i < NUM_MARKS; i++)
		Server()->SnapFreeID(m_aMarkIDs[i]);
}

// a team that is much closer always wins the place
static const float gs_MaxBias = 0.25f;

void CGameControllerZone::FindZones()
{
	// looks for roomy places on the ground with about the same way for both teams
	CAeNav *pNav = GameServer()->AeNav();
	const int Num = pNav->NumCells();
	const int Tick = Server()->Tick();

	// ways to the spawns, the neutral ones count for everybody
	enum { MAX_WAYS=4 };
	unsigned short *apWays[2][MAX_WAYS] = {{0}};
	int aNumWays[2] = {0, 0};
	const bool Teams = m_aNumSpawnPoints[1] > 0 && m_aNumSpawnPoints[2] > 0;
	for(int t = 0; t < 2; t++)
	{
		const int Type = Teams ? t+1 : 0;
		const int Points = m_aNumSpawnPoints[Type];
		for(int i = 0; i < min((int)MAX_WAYS, Points); i++)
		{
			const int Cell = pNav->CellAt(m_aaSpawnPoints[Type][i*Points/min((int)MAX_WAYS, Points)]);
			const unsigned short *pField = Cell >= 0 ? pNav->Field(Cell, Tick, true) : 0;
			if(!pField)
				continue;
			unsigned short *pCopy = (unsigned short *)mem_alloc(sizeof(unsigned short)*Num, 1);
			mem_copy(pCopy, pField, sizeof(unsigned short)*Num);
			apWays[t][aNumWays[t]++] = pCopy;
		}
	}

	float *pScores = (float *)mem_alloc(sizeof(float)*Num, 1);
	float *pBias = (float *)mem_alloc(sizeof(float)*Num, 1); // < 0: closer to red, > 0: closer to blue
	for(int c = 0; c < Num; c++)
	{
		pScores[c] = -1.0f;
		pBias[c] = 0;
		const int x = c%pNav->Width(), y = c/pNav->Width();
		// enough ground to stand on
		if(!pNav->IsFree(x, y) || pNav->Drop(c) != 0 || pNav->NearDeath(c) || !aNumWays[0] || !aNumWays[1])
			continue;
		int Ground = 0;
		for(int i = -4; i <= 4; i++)
			if(pNav->IsFree(x+i, y) && pNav->Drop(y*pNav->Width()+x+i) <= 1 && !pNav->NearDeath(y*pNav->Width()+x+i))
				Ground++;
		if(Ground < 6)
			continue;

		float aWay[2] = {0, 0};
		float Closest = 1e9f;
		bool Reachable = true;
		for(int t = 0; t < 2; t++)
		{
			for(int i = 0; i < aNumWays[t]; i++)
			{
				if(apWays[t][i][c] >= CAeNav::UNREACHABLE)
					Reachable = false;
				aWay[t] += apWays[t][i][c]/(float)aNumWays[t];
				Closest = min(Closest, (float)apWays[t][i][c]);
			}
		}
		if(!Reachable)
			continue;
		CAeZoneShape Shape;
		Shape.Init(GameServer()->Collision(), pNav->CellPos(c));
		if(Shape.m_NumTiles < 45)
			continue;
		pBias[c] = (aWay[0]-aWay[1])/max(1.0f, aWay[0]+aWay[1]);
		pScores[c] = 400.0f+min(Shape.m_NumTiles, 110)+Ground*5-absolute(pBias[c])*500.0f;
		if(Teams && Closest < 12*CAeNav::TILE_COST)
			pScores[c] *= 0.4f; // nobody should fight on the spawn
	}

	// the best ones, far away from each other
	const float MinDistance = clamp(min(pNav->Width(), pNav->Height()*2)*32*0.22f, 500.0f, 1100.0f);
	float LastBias = 0; // a place on one side is always followed by one on the other side
	while(m_NumZones < MAX_ZONES)
	{
		int Best = -1;
		const bool Pair = LastBias != 0;
		const float Limit = Pair || m_NumZones >= MAX_ZONES-1 ? 0.08f : gs_MaxBias;
		for(int c = 0; c < Num; c++)
		{
			if(pScores[c] <= 0 || (Best >= 0 && pScores[c] <= pScores[Best]))
				continue;
			if(absolute(pBias[c]+LastBias) > Limit)
				continue;
			bool Close = false;
			for(int i = 0; i < m_NumZones && !Close; i++)
				Close = distance(pNav->CellPos(c), m_aZones[i]) < MinDistance;
			if(!Close)
				Best = c;
		}
		if(Best < 0)
		{
			if(!Pair)
				break;
			// nothing on the other side: this place alone would favour one team
			for(int c = 0; c < Num; c++)
				if(pBias[c]*LastBias > 0 && absolute(pBias[c]) > 0.08f)
					pScores[c] = -1.0f;
			m_NumZones--;
			LastBias = 0;
			continue;
		}
		m_aZones[m_NumZones++] = pNav->CellPos(Best);
		char aBuf[64];
		str_format(aBuf, sizeof(aBuf), "zone %d at %d %d, closer to %s: %d%%", m_NumZones-1, Best%pNav->Width(), Best/pNav->Width(), pBias[Best] < 0 ? "red" : "blue", (int)(absolute(pBias[Best])*100));
		GameServer()->Console()->Print(IConsole::OUTPUT_LEVEL_DEBUG, "game", aBuf);
		LastBias = !Pair && absolute(pBias[Best]) > 0.08f ? pBias[Best] : 0;
	}

	// strange map: anywhere where players can be
	if(!m_NumZones)
	{
		for(int t = 0; t < 3 && !m_NumZones; t++)
			if(m_aNumSpawnPoints[t])
				m_aZones[m_NumZones++] = m_aaSpawnPoints[t][0];
		if(!m_NumZones)
			m_aZones[m_NumZones++] = vec2(pNav->Width()*16.0f, pNav->Height()*16.0f);
	}

	mem_free(pScores);
	mem_free(pBias);
	for(int t = 0; t < 2; t++)
		for(int i = 0; i < aNumWays[t]; i++)
			mem_free(apWays[t][i]);

	char aBuf[64];
	str_format(aBuf, sizeof(aBuf), "%d places for the zone", m_NumZones);
	GameServer()->Console()->Print(IConsole::OUTPUT_LEVEL_DEBUG, "game", aBuf);
}

void CGameControllerZone::SetZone(int Index)
{
	char aBuf[64];
	str_format(aBuf, sizeof(aBuf), "zone moves from %d to %d, score %d:%d", m_Current, Index, m_aTeamscore[TEAM_RED], m_aTeamscore[TEAM_BLUE]);
	GameServer()->Console()->Print(IConsole::OUTPUT_LEVEL_DEBUG, "game", aBuf);
	m_Current = Index;
	m_Shape.Init(GameServer()->Collision(), m_aZones[Index]);
	m_State = AEZONE_FREE;
	m_HoldTicks = 0;
	m_MoveTick = Config()->m_SvAeZoneTime && m_NumZones > 1 ? Server()->Tick()+Config()->m_SvAeZoneTime*Server()->TickSpeed() : 0;
}

void CGameControllerZone::OnReset()
{
	IGameController::OnReset();
	if(m_NumZones)
	{
		m_Current = -1;
		SetZone(0);
	}
}

bool CGameControllerZone::AeZone(vec2 *pPos, float *pRadius) const
{
	if(m_Current < 0)
		return false;
	*pPos = m_Shape.m_Pos;
	*pRadius = CAeZoneShape::RADIUS;
	return true;
}

void CGameControllerZone::Tick()
{
	IGameController::Tick();

	if(!m_NumZones)
	{
		FindZones();
		SetZone(0);
	}

	if(GameServer()->m_World.m_ResetRequested || GameServer()->m_World.m_Paused)
	{
		if(m_MoveTick)
			m_MoveTick++;
		return;
	}

	// the setting can be changed at any time
	if(!Config()->m_SvAeZoneTime || m_NumZones < 2)
		m_MoveTick = 0;
	else if(!m_MoveTick || m_MoveTick > Server()->Tick()+Config()->m_SvAeZoneTime*Server()->TickSpeed())
		m_MoveTick = Server()->Tick()+Config()->m_SvAeZoneTime*Server()->TickSpeed();
	if(m_MoveTick && Server()->Tick() >= m_MoveTick)
		SetZone((m_Current+1)%m_NumZones);

	// who is there?
	bool aInside[MAX_CLIENTS] = {0};
	int aCount[NUM_TEAMS] = {0, 0};
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		CCharacter *pChr = GameServer()->GetPlayerChar(i);
		if(!pChr || pChr->GetPlayer()->GetTeam() == TEAM_SPECTATORS || !m_Shape.Contains(pChr->GetPos()))
			continue;
		aInside[i] = true;
		aCount[pChr->GetPlayer()->GetTeam()]++;
	}

	int State = AEZONE_FREE;
	if(aCount[TEAM_RED] && aCount[TEAM_BLUE])
		State = AEZONE_CONTESTED;
	else if(aCount[TEAM_RED] || aCount[TEAM_BLUE])
		State = aCount[TEAM_RED] ? AEZONE_RED : AEZONE_BLUE;
	if(State != m_State)
	{
		// a short visit of the enemy doesn't cost the time that was already held
		if(State == AEZONE_FREE || (State != AEZONE_CONTESTED && m_State != AEZONE_CONTESTED))
			m_HoldTicks = 0;
		m_State = State;
	}

	if((State == AEZONE_RED || State == AEZONE_BLUE) && IsGameRunning())
	{
		for(int i = 0; i < MAX_CLIENTS; i++)
		{
			if(!aInside[i])
				continue;
			CPlayer *pPlayer = GameServer()->m_apPlayers[i];
			// one point for five seconds
			if(++pPlayer->m_AeStats.m_ZoneTicks%(Server()->TickSpeed()*5) == 0)
				pPlayer->m_Score++;
		}
		if(++m_HoldTicks >= Server()->TickSpeed())
		{
			m_HoldTicks = 0;
			m_aTeamscore[State == AEZONE_RED ? TEAM_RED : TEAM_BLUE]++;
		}
	}
}

void CGameControllerZone::Snap(int SnappingClient)
{
	IGameController::Snap(SnappingClient);
	if(m_Current < 0)
		return;

	if(!GameServer()->AeIsAeClient(SnappingClient))
	{
		// a circle for the original clients
		for(int i = 0; i < NUM_MARKS; i++)
		{
			CNetObj_Laser *pLaser = static_cast<CNetObj_Laser *>(Server()->SnapNewItem(NETOBJTYPE_LASER, m_aMarkIDs[i], sizeof(CNetObj_Laser)));
			if(!pLaser)
				return;
			const float a = i*2*pi/NUM_MARKS, b = (i+1)*2*pi/NUM_MARKS;
			pLaser->m_X = round_to_int(m_Shape.m_Pos.x+cosf(a)*CAeZoneShape::RADIUS);
			pLaser->m_Y = round_to_int(m_Shape.m_Pos.y+sinf(a)*CAeZoneShape::RADIUS);
			pLaser->m_FromX = round_to_int(m_Shape.m_Pos.x+cosf(b)*CAeZoneShape::RADIUS);
			pLaser->m_FromY = round_to_int(m_Shape.m_Pos.y+sinf(b)*CAeZoneShape::RADIUS);
			pLaser->m_StartTick = Server()->Tick();
		}
		return;
	}

	CNetObj_AeZone *pZone = static_cast<CNetObj_AeZone *>(Server()->SnapNewItem(NETOBJTYPE_AEZONE, 0, sizeof(CNetObj_AeZone)));
	if(!pZone)
		return;
	pZone->m_X = round_to_int(m_Shape.m_Pos.x);
	pZone->m_Y = round_to_int(m_Shape.m_Pos.y);
	pZone->m_State = m_State;
	pZone->m_MoveTick = m_MoveTick;
}
