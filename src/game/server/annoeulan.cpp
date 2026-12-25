/* AnnoeuLan Edition - server side rules of the class mode */
#include <engine/shared/ae_process.h>
#include <generated/server_data.h>
#include <engine/shared/config.h>
#include <game/annoeulan.h>
#include <game/version.h>

#include "entities/ae_deployables.h"
#include "entities/character.h"
#include "entities/projectile.h"
#include "ae_bots.h"
#include "ae_nav.h"
#include "ae_tourhost.h"
#include "gamecontext.h"
#include "gamecontroller.h"
#include "player.h"

//////////////////////////////////////////////////
// mode
//////////////////////////////////////////////////
void CGameContext::AeUpdateMode(bool Restart)
{
	const char *pType = m_pController->GetGameType();
	bool Active = Config()->m_SvAeClasses && (str_comp(pType, "DM") == 0 || str_comp(pType, "TDM") == 0 || str_comp(pType, "CTF") == 0 || str_comp(pType, "ZONE") == 0);
	if(Active == m_AeActive)
		return;

	m_AeActive = Active;
	if(Active)
	{
		CommandManager()->AddCommand("classe", "Choisir sa classe (ex: /classe sniper)", "?r", ComAeClass, this);
		for(int i = 0; i < NUM_AE_CLASSES; i++)
		{
			char aHelp[64];
			str_format(aHelp, sizeof(aHelp), "Classe %s", gs_aAeClasses[i].m_pName);
			CommandManager()->AddCommand(gs_aAeClasses[i].m_pCommand, aHelp, "", ComAeClassShort, this);
		}
	}
	else
	{
		CommandManager()->RemoveCommand("classe");
		for(int i = 0; i < NUM_AE_CLASSES; i++)
			CommandManager()->RemoveCommand(gs_aAeClasses[i].m_pCommand);
	}

	if(Restart)
	{
		// start again with the right equipment
		SendChat(-1, CHAT_ALL, -1, Active ? "Mode classes activé" : "Mode classes désactivé : jeu classique");
		m_pController->DoWarmup(0);
	}
}

bool CGameContext::AeIsAeClient(int ClientID)
{
	// demos are always recorded with all objects
	return ClientID < 0 || (Server()->GetClientVersion(ClientID)&AE_CLIENT_FLAG) != 0;
}

bool CGameContext::AeCanHit(int Owner, int OwnerTeam, int ClientID)
{
	if(Owner == ClientID || !m_apPlayers[ClientID])
		return false;
	return Config()->m_SvTeamdamage || AeIsEnemy(Owner, OwnerTeam, ClientID);
}

bool CGameContext::AeFromServerPc(int ClientID)
{
	char aAddr[NETADDR_MAXSTRSIZE] = {0};
	Server()->GetClientAddr(ClientID, aAddr, sizeof(aAddr));
	if(!aAddr[0])
		return false;
	// 127.x.y.z is a player of the browser version, on another PC (web/pont)
	if(str_comp(aAddr, "127.0.0.1") == 0 || str_comp(aAddr, "[::1]") == 0 || str_comp(aAddr, "::1") == 0)
		return true;
	char aaLocal[8][32];
	int Num = AeLocalAddresses(aaLocal, 8);
	for(int i = 0; i < Num; i++)
		if(str_comp(aAddr, aaLocal[i]) == 0)
			return true;
	return false;
}

static bool AeKillPlayer(CGameContext *pGame, int Target)
{
	if(Target < 0 || Target >= MAX_CLIENTS || !pGame->m_apPlayers[Target] || !pGame->m_apPlayers[Target]->GetCharacter())
		return false;
	// as a world death: no point lost, no kill counted, back in the game at once
	pGame->m_apPlayers[Target]->KillCharacter(WEAPON_GAME);
	char aBuf[128];
	str_format(aBuf, sizeof(aBuf), "%s a été tué par l'organisateur", pGame->Server()->ClientName(Target));
	pGame->SendChat(-1, CHAT_ALL, -1, aBuf);
	return true;
}

void CGameContext::AeKill(int From, const char *pArgs)
{
	if(!AeFromServerPc(From))
	{
		AeSendTo(From, "Seul le PC serveur peut faire ça.");
		return;
	}
	if(!AeKillPlayer(this, str_toint(pArgs)))
		AeSendTo(From, "Ce joueur n'est pas en vie en ce moment (il réapparaît).");
}

void CGameContext::ConAeKill(IConsole::IResult *pResult, void *pUserData)
{
	CGameContext *pSelf = (CGameContext *)pUserData;
	if(!AeKillPlayer(pSelf, pResult->GetInteger(0)))
		pSelf->Console()->Print(IConsole::OUTPUT_LEVEL_STANDARD, "server", "no living player with this id");
}

int CGameContext::AeWeaponFor(int ClientID, int Weapon)
{
	// clients of the original game only know the original weapons
	static const int s_aReplacement[NUM_AE_CLASSES] = {WEAPON_LASER, WEAPON_LASER, WEAPON_GRENADE, WEAPON_GRENADE, WEAPON_GRENADE, WEAPON_SHOTGUN};
	if(!AeIsClassWeapon(Weapon) || AeIsAeClient(ClientID))
		return Weapon;
	return s_aReplacement[Weapon-WEAPON_SNIPER];
}

int CGameContext::AeSoundFor(int ClientID, int Sound)
{
	if(Sound < SOUND_AE_SNIPER_FIRE || AeIsAeClient(ClientID))
		return Sound;
	switch(Sound)
	{
	case SOUND_AE_SNIPER_FIRE: return SOUND_LASER_FIRE;
	case SOUND_AE_HEAL: return SOUND_PICKUP_HEALTH;
	case SOUND_AE_HEAL_EMPTY: return SOUND_HOOK_LOOP;
	case SOUND_AE_TURRET_BUILD: return SOUND_PICKUP_GRENADE;
	case SOUND_AE_TURRET_FIRE: return SOUND_GUN_FIRE;
	case SOUND_AE_TURRET_BREAK: return SOUND_GRENADE_EXPLODE;
	case SOUND_AE_MINE_THROW: return SOUND_GRENADE_FIRE;
	case SOUND_AE_MINE_LAND: return SOUND_HOOK_ATTACH_GROUND;
	case SOUND_AE_MINE_ARM: return SOUND_WEAPON_SWITCH;
	case SOUND_AE_MINE_EXPLODE: return SOUND_GRENADE_EXPLODE;
	case SOUND_AE_TOXIC_FIRE: return SOUND_HOOK_ATTACH_PLAYER;
	case SOUND_AE_TOXIC_SPLASH: return SOUND_PLAYER_SPAWN;
	case SOUND_AE_WAVE: return SOUND_SHOTGUN_FIRE;
	}
	return SOUND_WEAPON_SPAWN;
}

float CGameContext::AeViewScale(int ClientID)
{
	if(!m_AeActive || !m_apPlayers[ClientID])
		return 1.0f;
	int Watched = ClientID;
	if(!m_apPlayers[ClientID]->GetCharacter() && m_apPlayers[ClientID]->GetSpectatorID() >= 0)
		Watched = m_apPlayers[ClientID]->GetSpectatorID();
	CCharacter *pChr = GetPlayerChar(Watched);
	return pChr && pChr->GetActiveWeapon() == WEAPON_SNIPER ? 1.5f : 1.0f;
}

bool CGameContext::AeIsEnemy(int Owner, int OwnerTeam, int ClientID)
{
	if(Owner == ClientID || !m_apPlayers[ClientID])
		return false;
	return !m_pController->IsTeamplay() || m_apPlayers[ClientID]->GetTeam() != OwnerTeam;
}

CAeNav *CGameContext::AeNav()
{
	if(!m_pAeNav)
		m_pAeNav = new CAeNav(&m_Collision);
	return m_pAeNav;
}

#if defined(CONF_AE_SELFTEST)
int g_aaAeBench[NUM_AE_CLASSES][5]; // kills, deaths, damage, healed, ticks alive
int g_aAeBenchWeapons[NUM_WEAPONS];
#endif

void CGameContext::AeCountDamage(int From, CPlayer *pVictim, int Amount)
{
	if(From < 0 || !m_apPlayers[From] || m_apPlayers[From] == pVictim || Amount <= 0)
		return;
	m_apPlayers[From]->m_AeStats.m_Damage += Amount;
#if defined(CONF_AE_SELFTEST)
	g_aaAeBench[m_apPlayers[From]->m_AeClass][2] += Amount;
#endif
}

void CGameContext::AeCountKill(int Killer, CPlayer *pVictim, int Weapon)
{
	if(Weapon == WEAPON_GAME)
		return; // changed the team or left
	pVictim->m_AeStats.m_Deaths++;
	pVictim->m_AeStats.m_Streak = 0;
#if defined(CONF_AE_SELFTEST)
	g_aaAeBench[pVictim->m_AeClass][1]++;
#endif
	if(Killer < 0 || !m_apPlayers[Killer] || m_apPlayers[Killer] == pVictim || (m_pController->IsTeamplay() && m_apPlayers[Killer]->GetTeam() == pVictim->GetTeam()))
		return;
	CPlayer::CAeStats *pStats = &m_apPlayers[Killer]->m_AeStats;
	pStats->m_Kills++;
	pStats->m_Streak++;
	pStats->m_BestStreak = max(pStats->m_BestStreak, pStats->m_Streak);
	if(Weapon >= 0 && Weapon < NUM_WEAPONS)
		pStats->m_aWeaponKills[Weapon]++;
#if defined(CONF_AE_SELFTEST)
	g_aaAeBench[m_apPlayers[Killer]->m_AeClass][0]++;
	if(Weapon >= 0 && Weapon < NUM_WEAPONS)
		g_aAeBenchWeapons[Weapon]++;
#endif
}

int CGameContext::AeNumBots() const { return m_pAeBots ? m_pAeBots->Num() : 0; }

//////////////////////////////////////////////////
// class selection
//////////////////////////////////////////////////
void CGameContext::AeSendTo(int ClientID, const char *pText)
{
	CNetMsg_Sv_Chat Msg;
	Msg.m_Mode = CHAT_ALL;
	Msg.m_ClientID = -1;
	Msg.m_TargetID = -1;
	Msg.m_pMessage = pText;
	Server()->SendPackMsg(&Msg, MSGFLAG_VITAL|MSGFLAG_NORECORD, ClientID);
}

void CGameContext::AeTourState(void (*pfnLine)(const char *pLine, void *pUser), void *pUser) const
{
	m_pAeTour->WriteState(pfnLine, pUser);
}

void CGameContext::AeClientInfo(int ClientID, int *pTeam, int *pClass) const
{
	const CPlayer *pPlayer = m_apPlayers[ClientID];
	*pTeam = pPlayer ? m_apPlayers[ClientID]->GetTeam() : TEAM_SPECTATORS;
	*pClass = pPlayer && m_AeActive && pPlayer->m_AeChosen && *pTeam != TEAM_SPECTATORS ? pPlayer->m_AeClass : -1;
}

int CGameContext::AeClassPlaces(int ClientID) const
{
	const CPlayer *pPlayer = m_apPlayers[ClientID];
	if(!m_AeActive || !m_pConfig->m_SvAeClassLimit || !pPlayer || pPlayer->GetTeam() == TEAM_SPECTATORS || !m_pController->IsTeamplay())
		return 0;
	int Size = 0;
	for(int i = 0; i < MAX_CLIENTS; i++)
		Size += m_apPlayers[i] && m_apPlayers[i]->GetTeam() == pPlayer->GetTeam();
	// there has to be a class for everybody
	return max(m_pConfig->m_SvAeClassLimit, (Size+NUM_AE_CLASSES-1)/NUM_AE_CLASSES);
}

bool CGameContext::AeClassFull(int ClientID, int Class) const
{
	const int Places = AeClassPlaces(ClientID);
	int Num = 0;
	if(Places)
		for(int i = 0; i < MAX_CLIENTS; i++)
		{
			CPlayer *p = m_apPlayers[i];
			Num += p && i != ClientID && p->GetTeam() == m_apPlayers[ClientID]->GetTeam() && (p->m_AeChosen || p->GetCharacter()) && p->m_AeNextClass == Class;
		}
	return Places && Num >= Places;
}

int CGameContext::AeFreeClass(int ClientID, int Class) const
{
	for(int i = 0; i < NUM_AE_CLASSES; i++)
		if(!AeClassFull(ClientID, (Class+i)%NUM_AE_CLASSES))
			return (Class+i)%NUM_AE_CLASSES;
	return Class;
}

void CGameContext::AeSetClass(int ClientID, int Class)
{
	CPlayer *pPlayer = m_apPlayers[ClientID];
	if(!m_AeActive || !pPlayer || Class < 0 || Class >= NUM_AE_CLASSES)
		return;

	char aBuf[256];
	const int Wish = Class;
	Class = AeFreeClass(ClientID, Wish);
	if(Class != Wish && (pPlayer->m_AeChosen || pPlayer->GetCharacter()))
	{
		str_format(aBuf, sizeof(aBuf), "Classe %s : complète dans ton équipe (%d au plus)", gs_aAeClasses[Wish].m_pName, AeClassPlaces(ClientID));
		AeSendTo(ClientID, aBuf);
		return;
	}
	pPlayer->m_AeNextClass = Class;

	// new players enter the game right after their choice
	if(!pPlayer->m_AeChosen && !pPlayer->GetCharacter() && pPlayer->GetTeam() != TEAM_SPECTATORS)
		pPlayer->Respawn();
	pPlayer->m_AeChosen = true;

	CCharacter *pChr = pPlayer->GetCharacter();
	if(Class != Wish)
		str_format(aBuf, sizeof(aBuf), "Classe %s complète dans ton équipe : tu joues %s", gs_aAeClasses[Wish].m_pName, gs_aAeClasses[Class].m_pName);
	else if(pChr && pPlayer->m_AeClass != Class && !Config()->m_SvAeInstantClass)
		str_format(aBuf, sizeof(aBuf), "Classe %s : active à ta prochaine réapparition", gs_aAeClasses[Class].m_pName);
	else if(pChr && pPlayer->m_AeClass != Class && pChr->AeChangeWait() > 0)
		str_format(aBuf, sizeof(aBuf), "Classe %s : active dans %d s", gs_aAeClasses[Class].m_pName, pChr->AeChangeWait());
	else
		str_format(aBuf, sizeof(aBuf), "Classe %s sélectionnée", gs_aAeClasses[Class].m_pName);
	AeSendTo(ClientID, aBuf);
}

void CGameContext::ComAeClass(IConsole::IResult *pResult, void *pContext)
{
	CCommandManager::SCommandContext *pCom = (CCommandManager::SCommandContext *)pContext;
	CGameContext *pSelf = (CGameContext *)pCom->m_pContext;

	int Class = -1;
	if(pResult->NumArguments())
	{
		char aName[32];
		str_copy(aName, pResult->GetString(0), sizeof(aName));
		for(int i = str_length(aName)-1; i >= 0 && aName[i] == ' '; i--)
			aName[i] = 0;
		Class = AeFindClass(aName);
	}

	if(Class >= 0)
		pSelf->AeSetClass(pCom->m_ClientID, Class);
	else
		pSelf->AeSendTo(pCom->m_ClientID, "Classes : /sniper /medecin /ingenieur /soutien /chimiste /assaut");
}

void CGameContext::ComAeClassShort(IConsole::IResult *pResult, void *pContext)
{
	CCommandManager::SCommandContext *pCom = (CCommandManager::SCommandContext *)pContext;
	((CGameContext *)pCom->m_pContext)->AeSetClass(pCom->m_ClientID, AeFindClass(pCom->m_pCommand));
}

//////////////////////////////////////////////////
// turrets, mines and poison
//////////////////////////////////////////////////
static const int gs_aAeDeployables[2] = {CGameWorld::ENTTYPE_AE_TURRET, CGameWorld::ENTTYPE_AE_MINE};

void CGameContext::AeRemoveDeployables(int ClientID)
{
	for(int t = 0; t < 2; t++)
		for(CAeDeployable *p = (CAeDeployable *)m_World.FindFirst(gs_aAeDeployables[t]); p; p = (CAeDeployable *)p->TypeNext())
			if(p->GetOwner() == ClientID && !p->IsMarkedForDestroy())
			{
				CreateHammerHit(p->GetPos());
				m_World.DestroyEntity(p);
			}
}

void CGameContext::AeLoseOwner(int ClientID)
{
	AeRemoveDeployables(ClientID);

	int NewOwner = PLAYER_TEAM_RED;
	for(CAeCloud *p = (CAeCloud *)m_World.FindFirst(CGameWorld::ENTTYPE_AE_CLOUD); p; p = (CAeCloud *)p->TypeNext())
		if(p->GetOwner() == ClientID)
			p->LoseOwner();
	for(CCharacter *p = (CCharacter *)m_World.FindFirst(CGameWorld::ENTTYPE_CHARACTER); p; p = (CCharacter *)p->TypeNext())
		p->AeReplaceOwner(ClientID, NewOwner);
}

int CGameContext::AeNumMines(int ClientID)
{
	int Num = 0;
	for(CAeMine *p = (CAeMine *)m_World.FindFirst(CGameWorld::ENTTYPE_AE_MINE); p; p = (CAeMine *)p->TypeNext())
		if(p->GetOwner() == ClientID && !p->IsMarkedForDestroy())
			Num++;
	return Num;
}

CAeTurret *CGameContext::AeFindTurret(int ClientID)
{
	for(CAeTurret *p = (CAeTurret *)m_World.FindFirst(CGameWorld::ENTTYPE_AE_TURRET); p; p = (CAeTurret *)p->TypeNext())
		if(p->GetOwner() == ClientID && !p->IsMarkedForDestroy())
			return p;
	return 0;
}

CAeDeployable *CGameContext::AeIntersectDeployable(vec2 Pos0, vec2 Pos1, float Radius, int From, int FromTeam, vec2 *pHitPos)
{
	if(!m_AeActive || !Config()->m_SvAeDestructible)
		return 0;

	CAeDeployable *pClosest = 0;
	float ClosestLen = distance(Pos0, Pos1)+1.0f;
	for(int t = 0; t < 2; t++)
		for(CAeDeployable *p = (CAeDeployable *)m_World.FindFirst(gs_aAeDeployables[t]); p; p = (CAeDeployable *)p->TypeNext())
		{
			if(p->IsMarkedForDestroy() || p->GetOwner() == From || (m_pController->IsTeamplay() && p->GetOwnerTeam() == FromTeam))
				continue;
			vec2 At = Pos0 == Pos1 ? Pos0 : closest_point_on_line(Pos0, Pos1, p->GetPos());
			float Len = distance(Pos0, At);
			if(distance(p->GetPos(), At) < p->GetProximityRadius()+Radius && Len < ClosestLen)
			{
				ClosestLen = Len;
				pClosest = p;
				*pHitPos = At;
			}
		}
	return pClosest;
}

bool CGameContext::AeDamageDeployables(vec2 Pos, float Radius, int Damage, int From, int FromTeam)
{
	if(!m_AeActive || !Config()->m_SvAeDestructible)
		return false;

	bool Hit = false;
	for(int t = 0; t < 2; t++)
		for(CAeDeployable *p = (CAeDeployable *)m_World.FindFirst(gs_aAeDeployables[t]); p; p = (CAeDeployable *)p->TypeNext())
		{
			if(p->IsMarkedForDestroy() || p->GetOwner() == From || (m_pController->IsTeamplay() && p->GetOwnerTeam() == FromTeam))
				continue;
			if(distance(p->GetPos(), Pos) < p->GetProximityRadius()+Radius && !Collision()->IntersectLine(Pos, p->GetPos(), 0, 0))
			{
				p->TakeDamage(Damage, From);
				Hit = true;
			}
		}
	return Hit;
}

void CGameContext::AeToxicSplash(vec2 Pos, int Owner, int OwnerTeam, int Damage)
{
	CreateSound(Pos, SOUND_AE_TOXIC_SPLASH);

	// direct splash
	CCharacter *apEnts[MAX_CLIENTS];
	int Num = m_World.FindEntities(Pos, 45.0f, (CEntity**)apEnts, MAX_CLIENTS, CGameWorld::ENTTYPE_CHARACTER);
	for(int i = 0; i < Num; i++)
	{
		if(!AeCanHit(Owner, OwnerTeam, apEnts[i]->GetPlayer()->GetCID()) || Collision()->IntersectLine(Pos, apEnts[i]->GetPos(), 0, 0))
			continue;
		apEnts[i]->AePoison(Owner);
		apEnts[i]->TakeDamage(vec2(0, 0), Pos-apEnts[i]->GetPos(), Damage, Owner, WEAPON_CHEMIST);
	}
	AeDamageDeployables(Pos, 30.0f, Damage, Owner, OwnerTeam);

	// puddle on the ground below
	vec2 Ground;
	if(Collision()->IntersectLine(Pos, Pos+vec2(0, 250), 0, &Ground))
		new CAeCloud(&m_World, Owner, OwnerTeam, Ground);
}

//////////////////////////////////////////////////
// character
//////////////////////////////////////////////////
void CCharacter::AeEquip()
{
	// maybe the class is full in a new team
	const int Wish = m_pPlayer->m_AeNextClass;
	const int Class = GameServer()->AeFreeClass(m_pPlayer->GetCID(), Wish);
	if(Class != Wish)
	{
		m_pPlayer->m_AeNextClass = Class;
		if(!m_pPlayer->IsDummy())
		{
			char aBuf[256];
			str_format(aBuf, sizeof(aBuf), "Classe %s complète dans ton équipe : tu joues %s", gs_aAeClasses[Wish].m_pName, gs_aAeClasses[Class].m_pName);
			GameServer()->AeSendTo(m_pPlayer->GetCID(), aBuf);
		}
	}
	m_pPlayer->m_AeClass = Class;
	int Weapon = AeClassWeapon(m_pPlayer->m_AeClass);
	GiveWeapon(Weapon, g_pData->m_Weapons.m_aId[Weapon].m_Maxammo);
	m_AeKnownClasses = 1<<m_pPlayer->m_AeClass;
	m_AeChangeTick = 0;
	m_AeRechargeTicks = 0;
}

int CCharacter::AeChangeWait()
{
	int Ticks = m_AeChangeTick-Server()->Tick();
	return Ticks <= 0 ? 0 : (Ticks+Server()->TickSpeed()-1)/Server()->TickSpeed();
}

void CCharacter::AeChangeClass()
{
	const int OldWeapon = AeClassWeapon(m_pPlayer->m_AeClass);
	const int Class = m_pPlayer->m_AeNextClass;
	const int Weapon = AeClassWeapon(Class);

	// turrets and mines only belong to the class which made them
	GameServer()->AeRemoveDeployables(m_pPlayer->GetCID());
	m_pPlayer->m_AeClass = Class;

	// a class that was already played in this life keeps its ammunition,
	// so changing back and forth doesn't refill anything
	m_aWeapons[OldWeapon].m_Got = false;
	m_aWeapons[Weapon].m_Got = true;
	if(!(m_AeKnownClasses&(1<<Class)))
		m_aWeapons[Weapon].m_Ammo = g_pData->m_Weapons.m_aId[Weapon].m_Maxammo;
	m_AeKnownClasses |= 1<<Class;
	m_AeRechargeTicks = 0;
	m_AeChangeTick = Server()->Tick()+AE_CHANGE_DELAY*Server()->TickSpeed()/1000;

	// take the new weapon in hand
	if(m_QueuedWeapon == OldWeapon)
		m_QueuedWeapon = Weapon;
	if(m_ActiveWeapon == OldWeapon)
		SetWeapon(Weapon);
	if(m_LastWeapon == OldWeapon)
		m_LastWeapon = WEAPON_HAMMER;
	m_ReloadTimer = max(m_ReloadTimer, Server()->TickSpeed()/5);
}

bool CCharacter::AeRefill()
{
	// every class gets something else out of the universal ammunition crate
	static const int s_aAmount[NUM_AE_CLASSES] = {3, 10, 1, 3, 4, 4};
	int Class = m_pPlayer->m_AeClass;
	int Weapon = AeClassWeapon(Class);
	bool Used = false;

	// the crate also repairs the turret
	if(Class == AE_CLASS_ENGINEER)
	{
		CAeTurret *pTurret = GameServer()->AeFindTurret(m_pPlayer->GetCID());
		if(pTurret && pTurret->GetHealth() < AE_TURRET_HEALTH)
		{
			pTurret->Repair();
			Used = true;
		}
	}

	if(GiveWeapon(Weapon, m_aWeapons[Weapon].m_Ammo+s_aAmount[Class]))
	{
		m_AeRechargeTicks = 0;
		Used = true;
	}

	// ammunition for the pistol
	if(GiveWeapon(WEAPON_GUN, 10))
		Used = true;
	return Used;
}

int CCharacter::AeStatus()
{
	int Class = m_pPlayer->m_AeClass;
	int Percent = m_AeRechargeTicks*100/max(1, gs_aAeClasses[Class].m_RechargeTime*Server()->TickSpeed()/1000);
	int Deployed = 0;
	if(Class == AE_CLASS_SUPPORT)
		Deployed = GameServer()->AeNumMines(m_pPlayer->GetCID());
	else if(Class == AE_CLASS_ENGINEER && GameServer()->AeFindTurret(m_pPlayer->GetCID()))
		Deployed = max(1, GameServer()->AeFindTurret(m_pPlayer->GetCID())->GetHealth());
	return clamp(Percent, 0, 100) | (Deployed<<AE_STATUS_DEPLOYED_SHIFT);
}

void CCharacter::AeReplaceOwner(int ClientID, int NewOwner)
{
	if(m_AePoisonFrom == ClientID)
		m_AePoisonFrom = m_pPlayer->GetTeam() == TEAM_RED && GameServer()->m_pController->IsTeamplay() ? (int)PLAYER_TEAM_BLUE : NewOwner;
}

void CCharacter::AePoison(int From)
{
	if(m_AePoisonTicks <= 0)
		m_ReckoningTick = 0; // the clients have to know that the movement changes
	m_AePoisonTicks = AE_POISON_DURATION*Server()->TickSpeed()/1000 + m_AePoisonTicks%(AE_POISON_INTERVAL*Server()->TickSpeed()/1000);
	m_AePoisonFrom = From;
	m_Core.m_Slow = true;
}

void CCharacter::AeTick()
{
	if(Config()->m_SvAeInstantClass && m_pPlayer->m_AeNextClass != m_pPlayer->m_AeClass && Server()->Tick() >= m_AeChangeTick)
		AeChangeClass();

	// recharge the class weapon, no matter which weapon is in use
	int Class = m_pPlayer->m_AeClass;
	int Weapon = AeClassWeapon(Class);
	if(m_aWeapons[Weapon].m_Got && m_aWeapons[Weapon].m_Ammo < g_pData->m_Weapons.m_aId[Weapon].m_Maxammo)
	{
		if(++m_AeRechargeTicks >= gs_aAeClasses[Class].m_RechargeTime*Server()->TickSpeed()/1000)
		{
			m_AeRechargeTicks = 0;
			m_aWeapons[Weapon].m_Ammo++;
		}
	}
	else
		m_AeRechargeTicks = 0;

	if(m_AePoisonTicks > 0)
	{
		m_AePoisonTicks--;
		if(m_AePoisonTicks == 0)
		{
			m_Core.m_Slow = false;
			m_ReckoningTick = 0;
		}
		if(m_AePoisonTicks%(AE_POISON_INTERVAL*Server()->TickSpeed()/1000) == 0)
			TakeDamage(vec2(0, 0), vec2(0, -1), 1, m_AePoisonFrom, WEAPON_CHEMIST);
	}
}

void CCharacter::AeFire(vec2 Direction)
{
	const int CID = m_pPlayer->GetCID();
	const int Team = m_pPlayer->GetTeam();
	const int Damage = g_pData->m_Weapons.m_aId[m_ActiveWeapon].m_Damage;

	switch(m_ActiveWeapon)
	{
		case WEAPON_SNIPER:
		{
			vec2 To = m_Pos+Direction*(float)AE_SNIPER_REACH;
			GameServer()->Collision()->IntersectLine(m_Pos, To, 0, &To);
			CCharacter *pTarget = GameWorld()->IntersectCharacter(m_Pos, To, 0.0f, To, this);
			CAeDeployable *pDeployable = GameServer()->AeIntersectDeployable(m_Pos, To, 0.0f, CID, Team, &To);
			new CAeEffect(GameWorld(), AEEFFECT_SNIPER, m_Pos+Direction*min(90.0f, distance(m_Pos, To)*0.5f), To);
			GameServer()->CreateSound(m_Pos, SOUND_AE_SNIPER_FIRE);
			if(pDeployable)
				pDeployable->TakeDamage(Damage, CID);
			else if(pTarget)
				pTarget->TakeDamage(Direction*4.0f, Direction*-1, Damage, CID, WEAPON_SNIPER);
		} break;

		case WEAPON_MEDIC:
		{
			// the ray catches the teammate closest to the crosshair
			CCharacter *pTarget = 0;
			float Best = AE_HEAL_AIM_RADIUS;
			vec2 To = m_Pos+Direction*(float)AE_HEAL_REACH;
			if(GameServer()->m_pController->IsTeamplay())
			{
				CCharacter *p = (CCharacter *)GameWorld()->FindFirst(CGameWorld::ENTTYPE_CHARACTER);
				for(; p; p = (CCharacter *)p->TypeNext())
				{
					if(p == this || p->GetPlayer()->GetTeam() != Team || distance(p->GetPos(), m_Pos) > AE_HEAL_REACH || p->m_Health >= 10)
						continue;
					float Distance = distance(p->GetPos(), closest_point_on_line(m_Pos, To, p->GetPos()));
					if(Distance < Best && !GameServer()->Collision()->IntersectLine(m_Pos, p->GetPos(), 0, 0))
					{
						Best = Distance;
						pTarget = p;
					}
				}
			}
			if(!pTarget && Config()->m_SvAeMedicSelfheal && m_Health < 10)
				pTarget = this;

			if(pTarget)
			{
				pTarget->IncreaseHealth(1);
				m_pPlayer->m_AeStats.m_Healed++;
#if defined(CONF_AE_SELFTEST)
				extern int g_aaAeBench[NUM_AE_CLASSES][5];
				g_aaAeBench[AE_CLASS_MEDIC][3]++;
#endif
				pTarget->SetEmote(EMOTE_HAPPY, Server()->Tick()+Server()->TickSpeed()/2);
				To = pTarget->GetPos();
				GameServer()->CreateSound(To, SOUND_AE_HEAL);
			}
			else
			{
				// nobody to heal: doesn't use up any charge
				GameServer()->Collision()->IntersectLine(m_Pos, To, 0, &To);
				GameServer()->CreateSound(m_Pos, SOUND_AE_HEAL_EMPTY);
				m_aWeapons[WEAPON_MEDIC].m_Ammo++;
			}
			new CAeEffect(GameWorld(), AEEFFECT_HEAL, m_Pos, To);
		} break;

		case WEAPON_ENGINEER:
		{
			// only one turret per engineer, the old one is replaced
			GameServer()->AeRemoveDeployables(CID);
			vec2 Pos = m_Pos+vec2(Direction.x < 0 ? -34.0f : 34.0f, 0);
			if(GameServer()->Collision()->TestBox(Pos, vec2(CAeTurret::SIZE, CAeTurret::SIZE)) || GameServer()->Collision()->IntersectLine(m_Pos, Pos, 0, 0))
				Pos = m_Pos;
			new CAeTurret(GameWorld(), CID, Pos, Direction);
			GameServer()->CreateSound(m_Pos, SOUND_AE_TURRET_BUILD);
		} break;

		case WEAPON_SUPPORT:
		{
			// the oldest mine makes room for the new one
			if(GameServer()->AeNumMines(CID) >= AE_MINE_MAX)
			{
				CAeMine *pOldest = 0;
				for(CAeMine *p = (CAeMine *)GameWorld()->FindFirst(CGameWorld::ENTTYPE_AE_MINE); p; p = (CAeMine *)p->TypeNext())
					if(p->GetOwner() == CID && !p->IsMarkedForDestroy())
						pOldest = p; // new entities are added at the front of the list
				if(pOldest)
				{
					GameServer()->CreateHammerHit(pOldest->GetPos());
					GameWorld()->DestroyEntity(pOldest);
				}
			}
			new CAeMine(GameWorld(), CID, m_Pos, Direction*15.0f);
			GameServer()->CreateSound(m_Pos, SOUND_AE_MINE_THROW);
		} break;

		case WEAPON_CHEMIST:
		{
			new CProjectile(GameWorld(), WEAPON_CHEMIST, CID, m_Pos+Direction*GetProximityRadius()*0.75f, Direction,
				(int)(Server()->TickSpeed()*GameServer()->Tuning()->m_GrenadeLifetime), Damage, false, 0, -1, WEAPON_CHEMIST);
			GameServer()->CreateSound(m_Pos, SOUND_AE_TOXIC_FIRE);
		} break;

		case WEAPON_ASSAULT:
		{
			new CAeEffect(GameWorld(), AEEFFECT_WAVE, m_Pos, m_Pos+Direction*(float)AE_WAVE_REACH);
			GameServer()->CreateSound(m_Pos, SOUND_AE_WAVE);

			CCharacter *apEnts[MAX_CLIENTS];
			int Num = GameWorld()->FindEntities(m_Pos, AE_WAVE_REACH, (CEntity**)apEnts, MAX_CLIENTS, CGameWorld::ENTTYPE_CHARACTER);
			for(int i = 0; i < Num; i++)
			{
				CCharacter *p = apEnts[i];
				vec2 Diff = p->GetPos()-m_Pos;
				float Distance = length(Diff);
				if(p == this || !GameServer()->AeCanHit(CID, Team, p->GetPlayer()->GetCID()) || GameServer()->Collision()->IntersectLine(m_Pos, p->GetPos(), 0, 0))
					continue;
				// a cone of 45 degrees to both sides, everybody very close is hit too
				if(Distance > 40.0f && dot(Diff/Distance, Direction) < 0.7f)
					continue;
				vec2 PushDir = normalize((Distance > 1.0f ? Diff/Distance : Direction)+Direction+vec2(0, -0.35f));
				float Strength = mix(24.0f, 14.0f, clamp(Distance/AE_WAVE_REACH, 0.0f, 1.0f));
				p->TakeDamage(PushDir*Strength, Direction*-1, Damage, CID, WEAPON_ASSAULT);
			}
			GameServer()->AeDamageDeployables(m_Pos+Direction*90.0f, 70.0f, Damage, CID, Team);

			// the recoil gives mobility
			m_Core.m_Vel -= Direction*11.0f;
		} break;
	}
}
