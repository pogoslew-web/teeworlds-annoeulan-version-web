/* AnnoeuLan Edition - computer players.
   The bots use the same input as the players, they can't do anything that a player can't do.
   Moving: a field (ae_nav.h) tells how far the goal is from everywhere. Several times per second
   a bot tries some key combinations with the real physics and keeps the one that gets it closest. */
#include <math.h>

#include <base/math.h>
#include <engine/shared/config.h>
#include <generated/server_data.h>
#include <game/annoeulan.h>

#include "entities/ae_deployables.h"
#include "entities/character.h"
#include "entities/flag.h"
#include "entities/pickup.h"
#include "ae_bots.h"
#include "ae_nav.h"
#include "ae_tourhost.h"
#include "gamecontext.h"
#include "gamecontroller.h"
#include "player.h"

enum
{
	THINK_INTERVAL=6, // ticks between two decisions
	SIM_TICKS=30, // look ahead
	GOAL_INTERVAL=25,
	VIEW_X=900,
	VIEW_Y=600,
};

static const struct
{
	const char *m_pName;
	const char *m_apParts[NUM_SKINPARTS];
	int m_aUseColors[NUM_SKINPARTS];
	unsigned m_aColors[NUM_SKINPARTS];
} gs_aAppearances[] = {
	{"Biscotte", {"kitty", "whisker", "", "standard", "standard", "standard"}, {1, 1, 0, 1, 1, 0}, {0x8476b8u, 0xff826ddbu, 0x0u, 0x7852ebu, 0x7852ebu, 0x0u}},
	{"Caramel", {"bear", "bear", "hair", "standard", "standard", "standard"}, {1, 1, 0, 1, 1, 0}, {0x108579u, 0xff116ea8u, 0x0u, 0x108579u, 0x118126u, 0x0u}},
	{"Bourdon", {"raccoon", "setisu", "", "standard", "standard", "colorable"}, {1, 1, 0, 1, 1, 1}, {0x96101du, 0x6022b7dcu, 0x0u, 0x1b8a9eu, 0x1c678fu, 0x1c6b36u}},
	{"Crouton", {"standard", "cammo2", "", "standard", "standard", "standard"}, {1, 1, 0, 1, 1, 0}, {0x516546u, 0xff4c612du, 0x0u, 0xb7500u, 0x1dad57u, 0x0u}},
	{"Filou", {"fox", "fox", "", "standard", "standard", "colorable"}, {1, 1, 0, 1, 1, 1}, {0x10d26bu, 0xe310fff2u, 0x0u, 0x10b463u, 0x10d272u, 0x15ff60u}},
	{"Gribouille", {"raccoon", "coonfluff", "", "standard", "standard", "standard"}, {1, 1, 0, 1, 1, 1}, {0xe0093u, 0xff170069u, 0x0u, 0x1b00abu, 0x130098u, 0x108f32u}},
	{"Bouboule", {"hippo", "hipbel", "hair", "standard", "standard", "standard"}, {1, 1, 0, 1, 1, 1}, {0xaeb0b7u, 0xb2bf00ffu, 0x0u, 0xbd48a0u, 0xd13224u, 0xc6c42du}},
	{"Réglisse", {"koala", "twinbelly", "", "standard", "standard", "standard"}, {1, 1, 0, 1, 1, 0}, {0xb8u, 0xff150ce2u, 0x0u, 0xb8u, 0x950447u, 0x0u}},
	{"Zigoto", {"dog", "whisker", "", "standard", "standard", "negative"}, {1, 1, 0, 1, 1, 1}, {0x24b9a9u, 0xff0099ffu, 0x0u, 0xcb288u, 0xecd70u, 0x13ff19u}},
	{"Pistache", {"kitty", "whisker", "", "standard", "standard", "standard"}, {1, 1, 0, 1, 1, 0}, {0x4662c3u, 0xff4562e0u, 0x0u, 0x3a68efu, 0x3a68efu, 0x0u}},
	{"Cacahuète", {"monkey", "monkey", "hair", "standard", "standard", "standard"}, {1, 1, 1, 1, 1, 0}, {0x15afc4u, 0xff168432u, 0x23e69bu, 0x195290u, 0x1371afu, 0x0u}},
	{"Nougat", {"bear", "panda1", "hair", "standard", "standard", "standard"}, {1, 1, 0, 1, 1, 1}, {0x96104eu, 0xff9e2ae9u, 0x0u, 0x1b009eu, 0x1c003eu, 0xa0ffu}},
	{"Moustache", {"kitty", "wildpaint", "", "standard", "standard", "negative"}, {1, 1, 0, 1, 1, 1}, {0xa50000u, 0x2b00ffffu, 0x0u, 0x1b0010u, 0x1c0036u, 0x20ff3bu}},
	{"Tartine", {"piglet", "hipbel", "", "standard", "standard", "colorable"}, {1, 1, 0, 1, 1, 1}, {0xfbdcb4u, 0xab036570u, 0x0u, 0xf9bd93u, 0xfcb48fu, 0xff80u}},
	{"Noisette", {"raccoon", "coonfluff", "", "standard", "standard", "standard"}, {1, 1, 0, 1, 1, 1}, {0x108579u, 0xff116e36u, 0x0u, 0x108579u, 0x118126u, 0x17c42du}},
	{"Praline", {"standard", "stripe", "", "standard", "standard", "standard"}, {1, 0, 0, 1, 1, 0}, {0xf8d67bu, 0x0u, 0x0u, 0xb8u, 0x950447u, 0x0u}},
	{"Chouquette", {"kitty", "tiger2", "", "standard", "standard", "colorable"}, {1, 1, 0, 1, 1, 1}, {0x1700ffu, 0xcc1c6b00u, 0x0u, 0x1600adu, 0x1600c0u, 0x1c932au}},
	{"Mirabelle", {"kitty", "tiger1", "", "standard", "standard", "colorable"}, {1, 1, 0, 1, 1, 1}, {0x16d26bu, 0xdc13ffdbu, 0x0u, 0x16b463u, 0x16d272u, 0x1cff00u}},
	{"Pépin", {"standard", "toptri", "", "standard", "standard", "standard"}, {1, 0, 0, 1, 1, 0}, {0x5d5fa3u, 0x0u, 0x0u, 0x378daau, 0x586177u, 0x0u}},
	{"Myrtille", {"standard", "duodonny", "twinbopp", "standard", "standard", "standard"}, {1, 1, 1, 1, 1, 0}, {0xe99eb7u, 0xffe792dau, 0xe99eb7u, 0xe99eb7u, 0x92e0u, 0x0u}},
};
static const int gs_NumAppearances = sizeof(gs_aAppearances)/sizeof(gs_aAppearances[0]);

IServer *CAeBots::Server() const { return m_pGameServer->Server(); }

CAeBots::CAeBots(CGameContext *pGameServer)
{
	m_pGameServer = pGameServer;
	mem_zero(m_apBots, sizeof(m_apBots));
	m_NumBots = 0;
	m_Random = (unsigned)time_get()|1;
#if defined(CONF_AE_SELFTEST)
	m_Time = 0;
	m_Ticks = 0;
	m_Stuck = 0;
#endif
}

CAeBots::~CAeBots()
{
	for(int i = 0; i < MAX_CLIENTS; i++)
		if(m_apBots[i])
		{
			Server()->AeSetBot(i, 0, 0);
			delete m_apBots[i];
		}
}

int CAeBots::Rand(int Max)
{
	// xorshift
	m_Random ^= m_Random<<13;
	m_Random ^= m_Random>>17;
	m_Random ^= m_Random<<5;
	return (m_Random>>4)%Max;
}

const CAeBots::CLevel *CAeBots::Level() const
{
	static const CLevel s_aLevels[3] = {
		{0.10f, 0.150f, 30, 16, 5},
		{0.20f, 0.075f, 16, 10, 7},
		{0.40f, 0.030f, 7, 7, 9},
	};
	return &s_aLevels[clamp(GameServer()->Config()->m_SvAeBotLevel, 1, 3)-1];
}

int CAeBots::NumInTeam(int Team) const
{
	int Num = 0;
	for(int i = 0; i < MAX_CLIENTS; i++)
		if(m_apBots[i] && GameServer()->m_apPlayers[i]->GetTeam() == Team)
			Num++;
	return Num;
}

//////////////////////////////////////////////////
// coming and going
//////////////////////////////////////////////////
// the test of the tournament uses them as players
static bool TourBots()
{
#if defined(CONF_AE_SELFTEST)
	return getenv("AE_TOURBOTS") != 0;
#else
	return false;
#endif
}

int CAeBots::Wanted(int *pHumans) const
{
	int Humans = 0, Watching = 0;
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		const CPlayer *pPlayer = GameServer()->m_apPlayers[i];
		if(!pPlayer || m_apBots[i])
			continue;
		Watching++;
		if(pPlayer->GetTeam() != TEAM_SPECTATORS)
			Humans++;
	}
	*pHumans = Humans;
#if defined(CONF_AE_SELFTEST)
	if(getenv("AE_BOTS_ALONE") || TourBots())
		Watching = 1;
#endif
#if defined(CONF_AE_SELFTEST)
	// for a look at the server window
	if(TourBots() && str_toint(getenv("AE_TOURBOTS")) > 1)
		return min(str_toint(getenv("AE_TOURBOTS")), GameServer()->Config()->m_SvPlayerSlots)-Humans;
#endif
	// an empty server doesn't have to work
	if(!Watching || GameServer()->Config()->m_SvTournamentMode || (GameServer()->m_pAeTour->Enabled() && !TourBots()))
		return 0;
	return max(0, min(GameServer()->Config()->m_SvAeBots, GameServer()->Config()->m_SvPlayerSlots)-Humans);
}

int CAeBots::FindRemovable(int Team) const
{
	// the bot with the lowest score, somebody who carries a flag comes last
	int Best = -1, BestScore = 0;
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		if(!m_apBots[i])
			continue;
		CPlayer *pPlayer = GameServer()->m_apPlayers[i];
		if(Team != TEAM_SPECTATORS && pPlayer->GetTeam() != Team)
			continue;
		int Score = pPlayer->m_Score;
		for(int f = 0; f < 2; f++)
		{
			CFlag *pFlag = GameServer()->m_pController->AeFlag(f);
			if(pFlag && pFlag->GetCarrier() && pFlag->GetCarrier()->GetPlayer() == pPlayer)
				Score += 100000;
		}
		if(Best < 0 || Score < BestScore)
		{
			Best = i;
			BestScore = Score;
		}
	}
	return Best;
}

bool CAeBots::Add()
{
	// the last slots, new players get the first ones
	for(int i = MAX_CLIENTS-1; i >= 0; i--)
	{
		if(GameServer()->m_apPlayers[i])
			continue;

		// a name that nobody has got
		int Index = TourBots() ? i%gs_NumAppearances : Rand(gs_NumAppearances);
		for(int n = 0; n < gs_NumAppearances; n++, Index = (Index+1)%gs_NumAppearances)
		{
			bool Used = false;
			for(int c = 0; c < MAX_CLIENTS && !Used; c++)
				Used = GameServer()->m_apPlayers[c] && str_comp(Server()->ClientName(c), gs_aAppearances[Index].m_pName) == 0;
			if(!Used)
				break;
		}
		if(!Server()->AeSetBot(i, gs_aAppearances[Index].m_pName, "BOT"))
			continue;

		CBot *pBot = new CBot;
		mem_zero(pBot, sizeof(*pBot));
		pBot->m_ClientID = i;
		pBot->m_NameIndex = Index;
		pBot->m_Goal = pBot->m_LastGoal = pBot->m_WanderGoal = -1;
		pBot->m_Target = -1;
		pBot->m_Input.m_TargetX = 100;
		pBot->m_Plan.m_Jump = pBot->m_Plan.m_Jump2 = pBot->m_Plan.m_HookStart = -1;
		m_apBots[i] = pBot;
		m_NumBots++;

		GameServer()->OnClientConnected(i, true, false);
		CPlayer *pPlayer = GameServer()->m_apPlayers[i];
		for(int p = 0; p < NUM_SKINPARTS; p++)
		{
			str_copy(pPlayer->m_TeeInfos.m_aaSkinPartNames[p], gs_aAppearances[Index].m_apParts[p], sizeof(pPlayer->m_TeeInfos.m_aaSkinPartNames[p]));
			pPlayer->m_TeeInfos.m_aUseCustomColors[p] = gs_aAppearances[Index].m_aUseColors[p];
			pPlayer->m_TeeInfos.m_aSkinPartColors[p] = (int)gs_aAppearances[Index].m_aColors[p];
		}
		pPlayer->m_IsReadyToEnter = true;
		pPlayer->m_IsReadyToPlay = true;
		pPlayer->m_AeChosen = true;
		ChooseClass(pBot);
		GameServer()->OnClientEnter(i);
		return true;
	}
	return false;
}

void CAeBots::Remove(int ClientID)
{
	if(ClientID >= 0 && m_apBots[ClientID])
		GameServer()->OnClientDrop(ClientID, "");
}

void CAeBots::OnDrop(int ClientID)
{
	if(m_apBots[ClientID])
	{
		Server()->AeSetBot(ClientID, 0, 0);
		delete m_apBots[ClientID];
		m_apBots[ClientID] = 0;
		m_NumBots--;
	}
	for(int i = 0; i < MAX_CLIENTS; i++)
		if(m_apBots[i] && m_apBots[i]->m_Target == ClientID)
			m_apBots[i]->m_Target = -1;
}

void CAeBots::MakeRoom()
{
	// called right before somebody joins
	if(m_NumBots && GameServer()->m_pController->GetRealPlayerNum() >= GameServer()->Config()->m_SvPlayerSlots)
		Remove(FindRemovable(TEAM_SPECTATORS));
}

void CAeBots::Balance()
{
	if(!m_NumBots || !GameServer()->m_pController->IsTeamplay() || TourBots())
		return;
	const int Red = GameServer()->m_pController->AeTeamSize(TEAM_RED), Blue = GameServer()->m_pController->AeTeamSize(TEAM_BLUE);
	if(absolute(Red-Blue) < 2)
		return;
	const int Move = FindRemovable(Red > Blue ? TEAM_RED : TEAM_BLUE);
	if(Move >= 0)
		GameServer()->m_pController->DoTeamChange(GameServer()->m_apPlayers[Move], Red > Blue ? TEAM_BLUE : TEAM_RED, false);
}

void CAeBots::Manage()
{
	// an admin can move them to the spectators, there they are of no use
	for(int i = 0; i < MAX_CLIENTS; i++)
		if(m_apBots[i] && GameServer()->m_apPlayers[i]->GetTeam() == TEAM_SPECTATORS && !TourBots())
		{
			Remove(i);
			return;
		}

	int Humans;
	const int NumWanted = Wanted(&Humans);
	if(m_NumBots < NumWanted)
		Add();
	else if(m_NumBots > NumWanted)
	{
		// out of the bigger team
		int Team = TEAM_SPECTATORS;
		if(GameServer()->m_pController->IsTeamplay())
		{
			const int Red = GameServer()->m_pController->AeTeamSize(TEAM_RED), Blue = GameServer()->m_pController->AeTeamSize(TEAM_BLUE);
			if(Red != Blue)
				Team = Red > Blue ? TEAM_RED : TEAM_BLUE;
		}
		int ClientID = FindRemovable(Team);
		if(ClientID < 0)
			ClientID = FindRemovable(TEAM_SPECTATORS);
		Remove(ClientID);
	}
	else
		Balance();
}

void CAeBots::ChooseClass(CBot *pBot)
{
	CPlayer *pPlayer = GameServer()->m_apPlayers[pBot->m_ClientID];
	const bool Teams = GameServer()->m_pController->IsTeamplay();
	int aCount[NUM_AE_CLASSES] = {0};
	int Defenders = 0, Mates = 0;
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		const CPlayer *p = GameServer()->m_apPlayers[i];
		if(!p || p == pPlayer || p->GetTeam() == TEAM_SPECTATORS || (Teams && p->GetTeam() != pPlayer->GetTeam()))
			continue;
		aCount[p->m_AeNextClass]++;
		if(m_apBots[i])
		{
			Mates++;
			Defenders += m_apBots[i]->m_Defender;
		}
	}
	// a mixed team, a doctor alone is no help
	if(!Teams)
		aCount[AE_CLASS_MEDIC] += 100;
	int Best = -1, BestScore = 0;
	for(int i = 0; i < NUM_AE_CLASSES; i++)
	{
		const int Score = aCount[i]*100+Rand(100)+(GameServer()->AeClassFull(pBot->m_ClientID, i) ? 100000 : 0);
		if(Best < 0 || Score < BestScore)
		{
			Best = i;
			BestScore = Score;
		}
	}
	pPlayer->m_AeNextClass = Best;
	pBot->m_Defender = Mates > 0 && Defenders*3 < Mates;
}

//////////////////////////////////////////////////
// main loop
//////////////////////////////////////////////////
void CAeBots::Tick()
{
	const int Now = Server()->Tick();
	if(Now%10 == 0 && !GameServer()->m_World.m_ResetRequested)
		Manage();
	if(!m_NumBots || GameServer()->m_World.m_Paused)
		return;

#if defined(CONF_AE_SELFTEST)
	const int64 Start = time_get();
#endif
	// the forecast doesn't know other players
	m_SimWorld.m_Tuning = *GameServer()->Tuning();
	m_SimWorld.m_Tuning.m_PlayerCollision = 0;
	m_SimWorld.m_Tuning.m_PlayerHooking = 0;

	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		CBot *pBot = m_apBots[i];
		if(!pBot)
			continue;
		CPlayer *pPlayer = GameServer()->m_apPlayers[i];
		CCharacter *pChr = pPlayer->GetCharacter();
		if(!pChr)
		{
			if(pBot->m_WasAlive)
			{
				pBot->m_WasAlive = false;
				pBot->m_Target = -1;
				pBot->m_Object = false;
				pBot->m_Goal = pBot->m_LastGoal = -1;
				pBot->m_WanderUntil = 0;
				if(Rand(4) == 0)
					ChooseClass(pBot);
			}
			// back into the game, but not faster than a player
			mem_zero(&pBot->m_Input, sizeof(pBot->m_Input));
			pBot->m_Input.m_TargetX = 100;
			if(pPlayer->GetTeam() != TEAM_SPECTATORS && !pPlayer->m_RespawnDisabled && Now > pPlayer->m_DieTick+Server()->TickSpeed()*3/2)
				pPlayer->Respawn();
			continue;
		}
		if(!pBot->m_WasAlive)
		{
			pBot->m_WasAlive = true;
			pBot->m_BestCost = 1e9f;
			pBot->m_BestTick = Now;
			pBot->m_PlanTick = Now-SIM_TICKS;
			pBot->m_GoalTick = Now-GOAL_INTERVAL;
			pBot->m_LastPlaced = Now;
			pBot->m_Weapon = pChr->GetActiveWeapon();
		}

		// the bots take turns
		if((Now+i)%THINK_INTERVAL == 0)
			Think(pBot, pChr);

		ApplyPlan(&pBot->m_Plan, Now-pBot->m_PlanTick, &pBot->m_Input);
		Fight(pBot, pChr);

		pPlayer->OnDirectInput(&pBot->m_Input);
		// the shot could have ended the life of the bot
		if(pPlayer->GetCharacter())
			pPlayer->OnPredictedInput(&pBot->m_Input);
	}
#if defined(CONF_AE_SELFTEST)
	m_Time += time_get()-Start;
	m_Ticks++;
#endif
}

void CAeBots::Think(CBot *pBot, CCharacter *pChr)
{
	const int Now = Server()->Tick();
	FindTarget(pBot, pChr);
	if(Now >= pBot->m_GoalTick+GOAL_INTERVAL || pBot->m_Goal < 0)
	{
		pBot->m_GoalTick = Now;
		ChooseGoal(pBot, pChr);
	}
	Move(pBot, pChr);
}

//////////////////////////////////////////////////
// where to go
//////////////////////////////////////////////////
void CAeBots::SetGoal(CBot *pBot, vec2 Pos, int Radius, bool Static)
{
	CAeNav *pNav = GameServer()->AeNav();
	pBot->m_GoalRadius = Radius;
	// moving goals keep their field as long as it's good enough
	if(!Static && pBot->m_Goal >= 0 && !pBot->m_GoalStatic)
	{
		CCharacter *pChr = GameServer()->GetPlayerChar(pBot->m_ClientID);
		const float Error = distance(pNav->CellPos(pBot->m_Goal), Pos);
		if(Error < 96.0f || Error < distance(pChr->GetPos(), Pos)*0.25f)
			return;
	}
	const int Cell = pNav->CellAt(Pos);
	if(Cell < 0 || Cell == pBot->m_Goal)
		return;
	pBot->m_Goal = Cell;
	pBot->m_GoalStatic = Static;
	pBot->m_BestCost = 1e9f;
	pBot->m_BestTick = Server()->Tick();
}

bool CAeBots::IsTaken(CBot *pBot, vec2 Pos) const
{
	// another bot of the team is already on its way
	if(!GameServer()->m_pController->IsTeamplay())
		return false;
	const int Cell = GameServer()->AeNav()->CellAt(Pos);
	for(int i = 0; i < MAX_CLIENTS; i++)
		if(m_apBots[i] && m_apBots[i] != pBot && m_apBots[i]->m_Goal == Cell && GameServer()->m_apPlayers[i]->GetTeam() == GameServer()->m_apPlayers[pBot->m_ClientID]->GetTeam())
			return true;
	return false;
}

bool CAeBots::GoalPickup(CBot *pBot, CCharacter *pChr, float MaxDistance)
{
	CPickup *pBest = 0;
	float Best = MaxDistance;
	const int ClassWeapon = GameServer()->AeActive() ? AeClassWeapon(pChr->GetPlayer()->m_AeClass) : -1;
	for(CPickup *p = (CPickup *)GameServer()->m_World.FindFirst(CGameWorld::ENTTYPE_PICKUP); p; p = (CPickup *)p->TypeNext())
	{
		if(!p->IsSpawned())
			continue;
		float Need = 0; // how far the bot would go for it
		switch(p->GetType())
		{
		case PICKUP_HEALTH: Need = (10-pChr->GetHealth())/8.0f; break;
		case PICKUP_ARMOR: Need = (10-pChr->GetArmor())/14.0f; break;
		case PICKUP_GRENADE: Need = !pChr->GotWeapon(WEAPON_GRENADE) || pChr->GetAmmo(WEAPON_GRENADE) < 3 ? 1.0f : 0; break;
		case PICKUP_SHOTGUN: Need = !pChr->GotWeapon(WEAPON_SHOTGUN) || pChr->GetAmmo(WEAPON_SHOTGUN) < 3 ? 1.0f : 0; break;
		case PICKUP_LASER: Need = !pChr->GotWeapon(WEAPON_LASER) || pChr->GetAmmo(WEAPON_LASER) < 3 ? 1.0f : 0; break;
		case PICKUP_NINJA: Need = 1.2f; break;
		case PICKUP_AMMO: Need = ClassWeapon >= 0 && pChr->GetAmmo(ClassWeapon) == 0 ? 0.7f : 0; break;
		}
		if(Need <= 0.15f)
			continue;
		const float Distance = distance(p->GetPos(), pChr->GetPos())/Need;
		if(Distance < Best && !IsTaken(pBot, p->GetPos()))
		{
			Best = Distance;
			pBest = p;
		}
	}
	if(!pBest)
		return false;
	SetGoal(pBot, pBest->GetPos(), 0, true);
	return true;
}

void CAeBots::ChooseGoal(CBot *pBot, CCharacter *pChr)
{
	IGameController *pController = GameServer()->m_pController;
	CPlayer *pPlayer = pChr->GetPlayer();
	const int Team = pPlayer->GetTeam();
	const vec2 Pos = pChr->GetPos();

	// got stuck: something else for a moment
	if(Server()->Tick() < pBot->m_WanderUntil)
	{
		SetGoal(pBot, GameServer()->AeNav()->CellPos(pBot->m_WanderGoal), 0, true);
		return;
	}

	CFlag *pMine = pController->AeFlag(Team&1), *pTheirs = pController->AeFlag((Team&1)^1);
	if(pMine && pTheirs)
	{
		// bring the flag home
		if(pTheirs->GetCarrier() == pChr)
		{
			SetGoal(pBot, pMine->GetStandPos(), 0, true);
			return;
		}
		if(GoalPickup(pBot, pChr, pBot->m_Defender ? 350.0f : 450.0f))
			return;
		if(!pMine->IsAtStand())
		{
			// the closest ones get our flag back
			if(pBot->m_Defender || distance(pMine->GetPos(), Pos) < 700.0f || pTheirs->GetCarrier())
			{
				SetGoal(pBot, pMine->GetPos(), 0, false);
				return;
			}
		}
		else if(pBot->m_Defender)
		{
			SetGoal(pBot, pMine->GetStandPos(), 60, true);
			return;
		}
		if(pTheirs->GetCarrier())
			SetGoal(pBot, pTheirs->GetPos(), 40, false); // escort
		else
			SetGoal(pBot, pTheirs->GetPos(), 0, pTheirs->IsAtStand());
		return;
	}

	vec2 ZonePos;
	float ZoneRadius;
	if(pController->AeZone(&ZonePos, &ZoneRadius))
	{
		const bool Inside = distance(ZonePos, Pos) < ZoneRadius;
		if(!GoalPickup(pBot, pChr, Inside ? 250.0f : 450.0f))
			SetGoal(pBot, ZonePos, (int)(ZoneRadius/32.0f*CAeNav::TILE_COST*0.6f), true);
		return;
	}

	if(GoalPickup(pBot, pChr, GameServer()->AeActive() ? 500.0f : 900.0f))
		return;

	// look for a fight, a doctor stays with the others
	const bool Medic = GameServer()->AeActive() && pPlayer->m_AeClass == AE_CLASS_MEDIC && pController->IsTeamplay();
	CCharacter *pBest = 0;
	float Best = 1e9f;
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		CCharacter *p = GameServer()->GetPlayerChar(i);
		if(!p || p == pChr || GameServer()->AeIsEnemy(pPlayer->GetCID(), Team, i) == Medic)
			continue;
		float Distance = distance(p->GetPos(), Pos);
		if(pBot->m_Goal >= 0 && !pBot->m_GoalStatic && distance(p->GetPos(), GameServer()->AeNav()->CellPos(pBot->m_Goal)) < 200.0f)
			Distance *= 0.7f; // don't change the mind all the time
		if(Distance < Best)
		{
			Best = Distance;
			pBest = p;
		}
	}
	if(pBest)
		SetGoal(pBot, pBest->GetPos(), Medic ? 60 : 0, false);
	else if(pBot->m_Goal < 0 || pBot->m_Waiting)
	{
		// nobody there
		CAeNav *pNav = GameServer()->AeNav();
		for(int i = 0; i < 50; i++)
		{
			const int Cell = Rand(pNav->NumCells());
			if(pNav->IsFree(Cell%pNav->Width(), Cell/pNav->Width()) && pNav->Drop(Cell) < 2 && !pNav->NearDeath(Cell))
			{
				SetGoal(pBot, pNav->CellPos(Cell), 0, true);
				break;
			}
		}
	}
}

//////////////////////////////////////////////////
// movement
//////////////////////////////////////////////////
void CAeBots::ApplyPlan(const CPlan *pPlan, int Tick, CNetObj_PlayerInput *pInput)
{
	pInput->m_Direction = Tick < pPlan->m_Stop ? pPlan->m_Direction : 0;
	pInput->m_Jump = (pPlan->m_Jump >= 0 && Tick >= pPlan->m_Jump && Tick < pPlan->m_Jump+3) || (pPlan->m_Jump2 >= 0 && Tick >= pPlan->m_Jump2 && Tick < pPlan->m_Jump2+3);
	pInput->m_Hook = Tick < pPlan->m_HookEnd && Tick >= pPlan->m_HookStart;
	if(Tick == pPlan->m_HookStart && pInput->m_Hook)
	{
		// the hook flies to the crosshair, afterwards it's free again
		pInput->m_TargetX = round_to_int(pPlan->m_HookDir.x*1000.0f);
		pInput->m_TargetY = round_to_int(pPlan->m_HookDir.y*1000.0f);
	}
}

void CAeBots::Move(CBot *pBot, CCharacter *pChr)
{
	CAeNav *pNav = GameServer()->AeNav();
	const int Now = Server()->Tick();
	const CCharacterCore *pCore = pChr->Core();

	// the way to the last goal is used until the new one is calculated
	const unsigned short *pField = pNav->Field(pBot->m_Goal, Now);
	if(pField)
		pBot->m_LastGoal = pBot->m_Goal;
	else if(pBot->m_LastGoal >= 0)
		pField = pNav->Field(pBot->m_LastGoal, Now);
	if(!pField)
		return;

	const int Cell = pNav->CellAt(pCore->m_Pos);
	const float Cost = pNav->Cost(pField, pCore->m_Pos);
	pBot->m_Waiting = Cost <= pBot->m_GoalRadius+5;

	CCharacter *pTarget = pBot->m_Target >= 0 ? GameServer()->GetPlayerChar(pBot->m_Target) : 0;
	const bool Fighting = pTarget != 0;

	// no progress for some time
	if(Cost < pBot->m_BestCost-15 || pBot->m_Waiting || Fighting)
	{
		pBot->m_BestCost = min(Cost, pBot->m_BestCost);
		pBot->m_BestTick = Now;
	}
	else if(Now > pBot->m_BestTick+Server()->TickSpeed()*4)
	{
		pBot->m_BestCost = 1e9f;
		pBot->m_BestTick = Now;
		if(Now >= pBot->m_WanderUntil)
		{
			// go somewhere else in the neighbourhood and try again from there
			for(int i = 0; i < 30; i++)
			{
				const int Other = pNav->CellAt(pCore->m_Pos+vec2(Rand(1200)-600, Rand(800)-400));
				if(Other >= 0 && pNav->Drop(Other) < 3 && pField[Other] < CAeNav::UNREACHABLE)
				{
					pBot->m_WanderGoal = Other;
					pBot->m_WanderUntil = Now+Server()->TickSpeed()*2;
					pBot->m_GoalTick = Now-GOAL_INTERVAL;
					break;
				}
			}
#if defined(CONF_AE_SELFTEST)
			m_Stuck++;
			if(getenv("AE_BOTS_VERBOSE"))
				dbg_msg("bots", "stuck at %d %d goal %d %d cost %.0f", (int)pCore->m_Pos.x/32, (int)pCore->m_Pos.y/32, pBot->m_Goal%pNav->Width(), pBot->m_Goal/pNav->Width(), Cost);
#endif
		}
	}

	// direction of the way some tiles ahead
	vec2 Ahead = pCore->m_Pos;
	if(Cell >= 0)
	{
		int c = Cell;
		for(int i = 0; i < 6; i++)
			c = pNav->Next(pField, c);
		Ahead = pNav->CellPos(c);
	}
	const vec2 Way = Ahead-pCore->m_Pos;
	const bool Up = Way.y < -40.0f;

	// distance that suits the weapon
	float Preferred = 0;
	if(Fighting)
	{
		switch(pBot->m_Weapon)
		{
		case WEAPON_HAMMER: case WEAPON_NINJA: Preferred = 30; break;
		case WEAPON_SHOTGUN: case WEAPON_ASSAULT: Preferred = 140; break;
		case WEAPON_SNIPER: Preferred = 600; break;
		case WEAPON_LASER: Preferred = 400; break;
		default: Preferred = 280; break;
		}
	}
	// with something important to do the enemy only comes second
	const bool Hunting = Fighting && !pBot->m_GoalStatic && !GameServer()->m_pController->AeFlag(0);
	const float GoalWeight = !Fighting ? 1.0f : Hunting ? 0.05f : 0.7f;
	const float FightWeight = !Fighting ? 0.0f : Hunting ? 0.35f : 0.10f;

	// mines of the enemies which can be seen
	vec2 aDanger[4];
	int NumDanger = 0;
	if(GameServer()->AeActive())
		for(CAeMine *p = (CAeMine *)GameServer()->m_World.FindFirst(CGameWorld::ENTTYPE_AE_MINE); p && NumDanger < 4; p = (CAeMine *)p->TypeNext())
			if(distance(p->GetPos(), pCore->m_Pos) < 350.0f && GameServer()->AeIsEnemy(p->GetOwner(), p->GetOwnerTeam(), pBot->m_ClientID))
				aDanger[NumDanger++] = p->GetPos();

	// the others are in the way, their next steps are unknown
	vec2 aOthers[6];
	int NumOthers = 0;
	for(CCharacter *p = (CCharacter *)GameServer()->m_World.FindFirst(CGameWorld::ENTTYPE_CHARACTER); p && NumOthers < 6; p = (CCharacter *)p->TypeNext())
		if(p != pChr && p != pTarget && distance(p->GetPos(), pCore->m_Pos) < 220.0f)
			aOthers[NumOthers++] = p->GetPos();

	CPlan BestPlan = pBot->m_Plan;
	int BestTick = pBot->m_PlanTick;
	float BestScore = 1e30f;
	const int Tries = Level()->m_Tries;
	for(int t = 0; t <= Tries; t++)
	{
		CPlan Plan;
		int StartTick = Now;
		if(t == 0)
		{
			// go on with the current keys
			Plan = pBot->m_Plan;
			StartTick = pBot->m_PlanTick;
			if(Now-StartTick >= SIM_TICKS)
				continue;
		}
		else
		{
			Plan.m_Direction = absolute(Way.x) < 8.0f ? Rand(3)-1 : (Rand(5) ? (Way.x < 0 ? -1 : 1) : Rand(3)-1);
			// short taps to get to a precise place
			Plan.m_Stop = Rand(Cost < pBot->m_GoalRadius+80 ? 2 : 6) ? SIM_TICKS : 2+Rand(16);
			if(pBot->m_Waiting && !Fighting && Rand(2))
				Plan.m_Direction = 0;
			Plan.m_Jump = Plan.m_Jump2 = Plan.m_HookStart = -1;
			Plan.m_HookEnd = 0;
			Plan.m_HookDir = vec2(0, -1);
			if(Rand(Up || Fighting ? 2 : 4) == 0)
			{
				Plan.m_Jump = Rand(3) ? 0 : Rand(8);
				if(Rand(Up ? 2 : 4) == 0)
					Plan.m_Jump2 = Plan.m_Jump+8+Rand(12);
			}
			if(pCore->m_HookState == HOOK_GRABBED && Rand(2))
			{
				// hold on
				Plan.m_HookEnd = 4+Rand(22);
			}
			else if(!(pBot->m_Waiting && !Fighting) && (t == 1 || Rand(Up ? 2 : 3) == 0))
			{
				// somewhere up in the direction of the way
				float Angle = Up ? angle(Way) : (Way.x < 0 ? -2.45f : -0.7f);
				Angle += (RandF()-0.5f)*(Up ? 1.3f : 0.9f);
				const vec2 Dir(cosf(Angle), sinf(Angle));
				const int Hit = GameServer()->Collision()->IntersectLine(pCore->m_Pos, pCore->m_Pos+Dir*(float)m_SimWorld.m_Tuning.m_HookLength, 0, 0);
				if(Hit && !(Hit&CCollision::COLFLAG_NOHOOK))
				{
					Plan.m_HookStart = 1;
					Plan.m_HookEnd = 10+Rand(24);
					Plan.m_HookDir = Dir;
				}
			}
		}

		// try it
		CCharacterCore Sim = *pCore;
		Sim.Init(&m_SimWorld, GameServer()->Collision());
		CNetObj_PlayerInput Input = {0};
		Input.m_TargetX = pBot->m_Input.m_TargetX;
		Input.m_TargetY = pBot->m_Input.m_TargetY;
		float Score = 0;
		for(int i = 0; i < SIM_TICKS; i++)
		{
			ApplyPlan(&Plan, Now-StartTick+i, &Input);
			Sim.m_Input = Input;
			Sim.Tick(true);
			Sim.Move();
			if(Sim.m_Death)
			{
				Score += 50000.0f-i*500.0f;
				break;
			}
			if(i%10 == 9)
			{
				const float Weight = i == SIM_TICKS-1 ? 0.6f : 0.2f;
				Score += max(pNav->Cost(pField, Sim.m_Pos)-pBot->m_GoalRadius, 0.0f)*Weight*GoalWeight;
				if(Fighting)
				{
					const float Distance = distance(Sim.m_Pos, pTarget->GetPos());
					Score += absolute(Distance-Preferred)*Weight*FightWeight;
				}
				for(int d = 0; d < NumDanger; d++)
					if(distance(Sim.m_Pos, aDanger[d]) < AE_MINE_RADIUS+25.0f)
						Score += 300.0f;
				for(int o = 0; o < NumOthers; o++)
				{
					const float Distance = distance(Sim.m_Pos, aOthers[o]);
					if(Distance < 60.0f)
						Score += 60.0f-Distance;
				}
				// give up hopeless ones early
				if(Score > BestScore)
					break;
			}
		}
		if(Fighting)
			Score += RandF()*12.0f; // hard to predict
		else if(t == 0)
			Score -= 2.0f;
		if(Score < BestScore)
		{
			BestScore = Score;
			BestPlan = Plan;
			BestTick = StartTick;
		}
	}
	pBot->m_Plan = BestPlan;
	pBot->m_PlanTick = BestTick;
}

//////////////////////////////////////////////////
// fight
//////////////////////////////////////////////////
void CAeBots::FindTarget(CBot *pBot, CCharacter *pChr)
{
	const vec2 Pos = pChr->GetPos();
	const int Team = pChr->GetPlayer()->GetTeam();
	const float ViewScale = GameServer()->AeViewScale(pBot->m_ClientID);
	int Best = -1;
	float BestDistance = 1e9f;
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		CCharacter *p = GameServer()->GetPlayerChar(i);
		if(!p || !GameServer()->AeIsEnemy(pBot->m_ClientID, Team, i))
			continue;
		const vec2 Diff = p->GetPos()-Pos;
		if(absolute(Diff.x) > VIEW_X*ViewScale || absolute(Diff.y) > VIEW_Y*ViewScale)
			continue;
		float Distance = length(Diff);
		for(int f = 0; f < 2; f++)
		{
			CFlag *pFlag = GameServer()->m_pController->AeFlag(f);
			if(pFlag && pFlag->GetCarrier() == p)
				Distance *= 0.4f;
		}
		if(i == pBot->m_Target)
			Distance *= 0.7f;
		if(Distance < BestDistance && !GameServer()->Collision()->IntersectLine(Pos, p->GetPos(), 0, 0))
		{
			Best = i;
			BestDistance = Distance;
		}
	}
	if(Best != pBot->m_Target)
	{
		pBot->m_Target = Best;
		pBot->m_SeenTick = Server()->Tick();
	}

	// turrets and mines
	pBot->m_Object = false;
	if(!GameServer()->AeActive() || !GameServer()->Config()->m_SvAeDestructible)
		return;
	static const int s_aTypes[2] = {CGameWorld::ENTTYPE_AE_TURRET, CGameWorld::ENTTYPE_AE_MINE};
	for(int t = 0; t < 2; t++)
		for(CAeDeployable *p = (CAeDeployable *)GameServer()->m_World.FindFirst(s_aTypes[t]); p; p = (CAeDeployable *)p->TypeNext())
		{
			const float Distance = distance(p->GetPos(), Pos);
			if(p->IsMarkedForDestroy() || Distance > (t ? 300.0f : 650.0f) || Distance > BestDistance || !GameServer()->AeIsEnemy(p->GetOwner(), p->GetOwnerTeam(), pBot->m_ClientID))
				continue;
			if(t && Distance < 130.0f)
				continue; // too close
			if(GameServer()->Collision()->IntersectLine(Pos, p->GetPos(), 0, 0))
				continue;
			BestDistance = Distance;
			pBot->m_Object = true;
			pBot->m_ObjectPos = p->GetPos();
		}
}

bool CAeBots::AimAt(CBot *pBot, CCharacter *pChr, vec2 Pos, vec2 Vel, int Weapon, float *pAngle)
{
	const CTuningParams *pTuning = GameServer()->Tuning();
	float Speed = 0, Curvature = 0;
	switch(Weapon)
	{
	case WEAPON_GUN: Speed = pTuning->m_GunSpeed; Curvature = pTuning->m_GunCurvature; break;
	case WEAPON_SHOTGUN: Speed = pTuning->m_ShotgunSpeed; Curvature = pTuning->m_ShotgunCurvature; break;
	case WEAPON_GRENADE: case WEAPON_CHEMIST: Speed = pTuning->m_GrenadeSpeed; Curvature = pTuning->m_GrenadeCurvature; break;
	}
	const vec2 From = pChr->GetPos();
	vec2 Aim = Pos;
	if(Speed > 0)
	{
		// lead and drop of the projectile
		float Flight = distance(From, Pos);
		for(int i = 0; i < 2; i++)
		{
			Aim = Pos+Vel*(Flight/Speed*Server()->TickSpeed()*0.8f);
			Flight = distance(From, Aim);
			Aim.y -= Curvature/10000.0f*Flight*Flight;
		}
	}
	const vec2 Diff = Aim-From;
	if(length(Diff) < 1.0f)
		return false;
	*pAngle = angle(Diff);
	return true;
}

void CAeBots::Fight(CBot *pBot, CCharacter *pChr)
{
	const int Now = Server()->Tick();
	const CLevel *pLevel = Level();
	const vec2 Pos = pChr->GetPos();
	CPlayer *pPlayer = pChr->GetPlayer();
	const bool Classes = GameServer()->AeActive();
	const int Class = pPlayer->m_AeClass;
	const int ClassWeapon = Classes ? AeClassWeapon(Class) : -1;
	const int ClassAmmo = Classes ? pChr->GetAmmo(ClassWeapon) : 0;
	const bool Hooking = pBot->m_Input.m_Hook && Now-pBot->m_PlanTick == pBot->m_Plan.m_HookStart;

	CCharacter *pTarget = pBot->m_Target >= 0 ? GameServer()->GetPlayerChar(pBot->m_Target) : 0;
	if(pTarget && Now < pBot->m_SeenTick+pLevel->m_Reaction)
		pTarget = 0;

	// unsteady hand
	if(Now >= pBot->m_ErrorTick)
	{
		pBot->m_ErrorTick = Now+8+Rand(12);
		pBot->m_ErrorTarget = (RandF()+RandF()-1.0f)*pLevel->m_Error*1.6f;
	}
	pBot->m_Error += (pBot->m_ErrorTarget-pBot->m_Error)*0.2f;

	int Weapon = WEAPON_GUN;
	float Wanted = pBot->m_Angle;
	float Tolerance = 0.12f;
	bool Fire = false;
	bool Aimed = false;
	const float Distance = pTarget ? distance(pTarget->GetPos(), Pos) : 1e9f;

	// a wounded friend is more important than an enemy far away
	if(Classes && Class == AE_CLASS_MEDIC && ClassAmmo > 0 && Distance > 220.0f)
	{
		CCharacter *pWounded = 0;
		int Lowest = 9;
		if(GameServer()->m_pController->IsTeamplay())
			for(CCharacter *p = (CCharacter *)GameServer()->m_World.FindFirst(CGameWorld::ENTTYPE_CHARACTER); p; p = (CCharacter *)p->TypeNext())
				if(p != pChr && p->GetPlayer()->GetTeam() == pPlayer->GetTeam() && p->GetHealth() < Lowest && distance(p->GetPos(), Pos) < AE_HEAL_REACH-20 &&
					!GameServer()->Collision()->IntersectLine(Pos, p->GetPos(), 0, 0))
				{
					Lowest = p->GetHealth();
					pWounded = p;
				}
		if(pWounded)
		{
			Weapon = WEAPON_MEDIC;
			Aimed = Fire = AimAt(pBot, pChr, pWounded->GetPos(), vec2(0, 0), Weapon, &Wanted);
		}
		else if(GameServer()->Config()->m_SvAeMedicSelfheal && pChr->GetHealth() < 8)
		{
			Weapon = WEAPON_MEDIC;
			Aimed = Fire = true;
		}
	}

	// turrets and mines are prepared where they're needed
	if(!Aimed && Classes && ClassAmmo > 0 && Now > pBot->m_LastPlaced+Server()->TickSpeed() && pChr->IsGrounded())
	{
		const bool Useful = pBot->m_Waiting || (pTarget && Distance < AE_TURRET_REACH);
		if(Class == AE_CLASS_ENGINEER && Useful)
		{
			CAeTurret *pTurret = GameServer()->AeFindTurret(pBot->m_ClientID);
			if(!pTurret || distance(pTurret->GetPos(), Pos) > 900.0f)
			{
				Weapon = WEAPON_ENGINEER;
				Wanted = pTarget && pTarget->GetPos().x < Pos.x ? pi : 0;
				Aimed = Fire = true;
				Tolerance = 1.2f;
			}
		}
		else if(Class == AE_CLASS_SUPPORT && (Useful || Rand(100) == 0) && GameServer()->AeNumMines(pBot->m_ClientID) < AE_MINE_MAX && Now > pBot->m_LastPlaced+Server()->TickSpeed()*2)
		{
			// in front of the enemy or next to the own place
			Weapon = WEAPON_SUPPORT;
			Wanted = pTarget ? angle(pTarget->GetPos()-Pos) : (Now&64 ? 0.5f : pi-0.5f);
			Aimed = Fire = true;
			Tolerance = 0.4f;
		}
	}

	if(!Aimed && (pTarget || pBot->m_Object))
	{
		const bool Object = !pTarget;
		const vec2 At = Object ? pBot->m_ObjectPos : pTarget->GetPos();
		const vec2 Vel = Object ? vec2(0, 0) : pTarget->Core()->m_Vel;
		const float Dist = distance(At, Pos);

		if(pChr->GotWeapon(WEAPON_NINJA))
			Weapon = WEAPON_NINJA;
		else if(Dist < 62.0f)
			Weapon = WEAPON_HAMMER;
		else if(Classes)
		{
			if(ClassAmmo > 0 && Class == AE_CLASS_SNIPER && Dist > 160.0f)
				Weapon = ClassWeapon;
			else if(ClassAmmo > 0 && Class == AE_CLASS_CHEMIST && Dist > 90.0f && Dist < 550.0f)
				Weapon = ClassWeapon;
			else if(ClassAmmo > 0 && Class == AE_CLASS_ASSAULT && Dist < AE_WAVE_REACH*0.85f)
				Weapon = ClassWeapon;
			else if(ClassAmmo > 0 && Class == AE_CLASS_SUPPORT && !Object && Dist < 260.0f && Now > pBot->m_LastPlaced+Server()->TickSpeed()*2)
				Weapon = ClassWeapon;
		}
		else
		{
			if(pChr->GotWeapon(WEAPON_SHOTGUN) && pChr->GetAmmo(WEAPON_SHOTGUN) && Dist < 300.0f)
				Weapon = WEAPON_SHOTGUN;
			else if(pChr->GotWeapon(WEAPON_GRENADE) && pChr->GetAmmo(WEAPON_GRENADE) && Dist > 130.0f && Dist < 550.0f)
				Weapon = WEAPON_GRENADE;
			else if(pChr->GotWeapon(WEAPON_LASER) && pChr->GetAmmo(WEAPON_LASER) && Dist < 750.0f)
				Weapon = WEAPON_LASER;
		}

		Aimed = AimAt(pBot, pChr, At, Vel, Weapon, &Wanted);
		// good enough if the target would be hit
		Tolerance = clamp(26.0f/max(Dist, 1.0f), 0.02f, 0.5f);
		if(Weapon == WEAPON_HAMMER || Weapon == WEAPON_ASSAULT || Weapon == WEAPON_NINJA)
			Tolerance = 0.5f;
		else if(Weapon != WEAPON_SNIPER)
			Tolerance += 0.05f;
		Fire = Aimed && Dist < (Weapon == WEAPON_GUN ? 800.0f : 1500.0f);
		Wanted += pBot->m_Error;
	}

	if(!Aimed)
	{
		// look where it goes
		const float Vx = pChr->Core()->m_Vel.x;
		if(absolute(Vx) > 1.0f)
			Wanted = Vx < 0 ? pi+0.15f : -0.15f;
	}

	// turn the crosshair
	float Diff = Wanted-pBot->m_Angle;
	while(Diff > pi) Diff -= 2*pi;
	while(Diff < -pi) Diff += 2*pi;
	pBot->m_Angle += clamp(Diff*0.5f, -pLevel->m_Turn, pLevel->m_Turn);
	if(pBot->m_Angle > pi) pBot->m_Angle -= 2*pi;
	if(pBot->m_Angle < -pi) pBot->m_Angle += 2*pi;

	pBot->m_Weapon = Weapon;
	pBot->m_Input.m_WantedWeapon = Weapon+1;
	if(Hooking)
	{
		// the crosshair is needed for the hook in this moment
		if(pBot->m_Input.m_Fire&1)
			pBot->m_Input.m_Fire = (pBot->m_Input.m_Fire+1)&INPUT_STATE_MASK;
		return;
	}
	pBot->m_Input.m_TargetX = round_to_int(cosf(pBot->m_Angle)*300.0f);
	pBot->m_Input.m_TargetY = round_to_int(sinf(pBot->m_Angle)*300.0f);

	// release the key after each shot
	if(pBot->m_Input.m_Fire&1)
	{
		pBot->m_Input.m_Fire = (pBot->m_Input.m_Fire+1)&INPUT_STATE_MASK;
		return;
	}
	const bool Slow = Weapon == WEAPON_GUN || Weapon == WEAPON_HAMMER;
	if(Fire && absolute(Diff) < Tolerance+pLevel->m_Error*0.5f && pChr->GetActiveWeapon() == Weapon && Now >= pBot->m_LastShot+(Slow ? pLevel->m_Click : 2))
	{
		pBot->m_Input.m_Fire = (pBot->m_Input.m_Fire+1)&INPUT_STATE_MASK;
		pBot->m_LastShot = Now;
		if(Weapon == WEAPON_ENGINEER || Weapon == WEAPON_SUPPORT)
			pBot->m_LastPlaced = Now;
	}
}
