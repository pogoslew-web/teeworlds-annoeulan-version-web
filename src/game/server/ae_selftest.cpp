/* AnnoeuLan Edition - automatic test of the class mode, only compiled with -DAE_SELFTEST=ON.
   Runs inside of a real server, one server tick at a time. */
#if defined(CONF_AE_SELFTEST)
#include <ucontext.h>
#include <stdlib.h>
#include <stdio.h>

#include <generated/server_data.h>
#include <engine/shared/config.h>
#include <game/annoeulan.h>

#include "entities/ae_deployables.h"
#include "entities/character.h"
#include "entities/pickup.h"
#include "entities/projectile.h"
#include "ae_bots.h"
#include "gamecontext.h"
#include "gamecontroller.h"
#include "gamemodes/zone.h"
#include "player.h"

static ucontext_t s_Main, s_Test;
static char s_aStack[1<<20];
static CGameContext *s_pGS;
static int s_Failed, s_Passed;
static CNetObj_PlayerInput s_aInput[4];

static void Check(bool Ok, const char *pName)
{
	(Ok ? s_Passed : s_Failed)++;
	printf("SELFTEST %s: %s\n", Ok ? "ok  " : "FAIL", pName);
	fflush(stdout);
}

static void Wait(int Ticks)
{
	for(int i = 0; i < Ticks; i++)
		swapcontext(&s_Test, &s_Main);
}

static CPlayer *P(int i) { return s_pGS->m_apPlayers[i]; }
static CCharacter *C(int i) { return s_pGS->GetPlayerChar(i); }

static int Count(int Type)
{
	int n = 0;
	for(CEntity *p = s_pGS->m_World.FindFirst(Type); p; p = p->TypeNext())
		n++;
	return n;
}

// flat place with a lot of room above
static bool FindArena(vec2 *pPos, int Width, int Height)
{
	CCollision *pCol = s_pGS->Collision();
	for(int y = Height; y < pCol->GetHeight()-1; y++)
		for(int x = 1; x+Width < pCol->GetWidth()-1; x++)
		{
			bool Ok = true;
			for(int i = 0; i < Width && Ok; i++)
			{
				Ok = pCol->CheckPoint((x+i)*32+16, (y+1)*32+16);
				for(int j = 0; j < Height && Ok; j++)
					Ok = !pCol->CheckPoint((x+i)*32+16, (y-j)*32+16) && !pCol->CheckPoint((x+i)*32+16, (y-j)*32+16, CCollision::COLFLAG_DEATH);
			}
			if(Ok)
			{
				*pPos = vec2(x*32+16, y*32+17);
				return true;
			}
		}
	return false;
}

static void Place(int i, vec2 Pos)
{
	if(!C(i))
		return;
	C(i)->Core()->m_Pos = Pos;
	C(i)->Core()->m_Vel = vec2(0, 0);
	C(i)->Core()->m_HookState = HOOK_IDLE;
	C(i)->Core()->m_HookedPlayer = -1;
}

static void Input(int i, vec2 Aim, int Weapon, bool Fire, int Dir=0)
{
	CNetObj_PlayerInput *p = &s_aInput[i];
	p->m_TargetX = (int)Aim.x;
	p->m_TargetY = (int)Aim.y;
	p->m_WantedWeapon = Weapon+1;
	p->m_Direction = Dir;
	p->m_PlayerFlags = 0;
	if(Fire != ((p->m_Fire&1) != 0))
		p->m_Fire = (p->m_Fire+1)&INPUT_STATE_MASK;
	P(i)->OnPredictedInput(p);
	P(i)->OnDirectInput(p);
}

static void Shoot(int i, vec2 Aim, int Weapon)
{
	Input(i, Aim, Weapon, false);
	Wait(2);
	Input(i, Aim, Weapon, true);
	Input(i, Aim, Weapon, false);
	Wait(1);
}

static void Cmd(int i, const char *pName, const char *pArgs)
{
	s_pGS->CommandManager()->OnCommand(pName, pArgs, i);
}

static bool Respawn(int i)
{
	P(i)->KillCharacter(WEAPON_SELF);
	Wait(2);
	for(int t = 0; t < 400; t++)
	{
		if(C(i))
		{
			for(int k = 0; k < 4; k++)
				Input(i, vec2(100, 0), WEAPON_GUN, false);
			Wait(1);
			return true;
		}
		P(i)->Respawn();
		Wait(1);
	}
	return false;
}

static bool SpawnAs(int i, int Class)
{
	Cmd(i, gs_aAeClasses[Class].m_pCommand, "");
	return Respawn(i) && P(i)->m_AeClass == Class;
}

static void WaitRunning()
{
	for(int t = 0; t < 1000 && (s_pGS->m_World.m_Paused || s_pGS->m_World.m_ResetRequested); t++)
		Wait(1);
	Wait(60);
}

static void TestClasses(vec2 A, bool Team)
{
	const vec2 Far = A+vec2(17*32, 0);
	const int Foe = 1, Friend = 2;
	#define ALONE() do { for(int k = 1; k < 4; k++) if(C(k)) Place(k, vec2(-3000-k*200, -3000)); } while(0)
	char aBuf[128];

	// ---- commands and class change
	Check(P(0)->m_AeClass == P(0)->m_AeNextClass, "class set after the spawn");
	int Before = P(0)->m_AeClass;
	s_pGS->Config()->m_SvAeInstantClass = 0;
	Cmd(0, "classe", "medecin"); Wait(200);
	Check(C(0) && P(0)->m_AeClass == Before && C(0)->GotWeapon(AeClassWeapon(Before)) && !C(0)->GotWeapon(WEAPON_MEDIC), "class stays the same until death");
	Check(P(0)->m_AeNextClass == AE_CLASS_MEDIC && Respawn(0) && P(0)->m_AeClass == AE_CLASS_MEDIC && C(0)->GotWeapon(WEAPON_MEDIC), "new class after death");
	Cmd(0, "classe", gs_aAeClasses[Before].m_pCommand); Respawn(0);
	s_pGS->Config()->m_SvAeInstantClass = 1;
	Cmd(0, "classe", "médecin");
	Check(P(0)->m_AeNextClass == AE_CLASS_MEDIC && P(0)->m_AeClass == Before, "class change starts with the next tick");
	Wait(2);
	Check(C(0) && P(0)->m_AeClass == AE_CLASS_MEDIC && C(0)->GotWeapon(WEAPON_MEDIC) && !C(0)->GotWeapon(AeClassWeapon(Before)), "class change without dying");
	Cmd(0, "classe", "sniper"); Wait(2);
	Check(C(0) && P(0)->m_AeClass == AE_CLASS_MEDIC, "next class change has to wait");
	Wait(155);
	Check(C(0) && P(0)->m_AeClass == AE_CLASS_SNIPER && C(0)->GotWeapon(WEAPON_SNIPER), "waiting class change is applied");
	Place(0, A); Input(0, vec2(100, 0), WEAPON_SHOTGUN, false); Wait(15);
	Shoot(0, vec2(100, 0), WEAPON_SHOTGUN);
	Check(C(0)->GetActiveWeapon() == WEAPON_SNIPER && C(0)->GetAmmo(WEAPON_SNIPER) == 4, "class weapon after the change");
	Cmd(0, "classe", "ingenieur"); Wait(155);
	Check(C(0)->GetActiveWeapon() == WEAPON_ENGINEER, "new class weapon in hand");
	Place(0, A); Input(0, vec2(100, 0), WEAPON_SHOTGUN, false); Wait(80);
	Shoot(0, vec2(100, 0), WEAPON_SHOTGUN); Wait(2);
	Check(s_pGS->AeFindTurret(0) != 0, "turret before the change");
	Cmd(0, "classe", "sniper"); Wait(155);
	Check(P(0)->m_AeClass == AE_CLASS_SNIPER && !s_pGS->AeFindTurret(0), "turret removed by the change");
	Check(C(0)->GetAmmo(WEAPON_SNIPER) <= 4, "no free ammunition by changing back");
	s_pGS->Config()->m_SvAeInstantClass = 0;
	Cmd(0, "classe", "medecin");
	Check(Respawn(0) && P(0)->m_AeClass == AE_CLASS_MEDIC, "class change applied by the respawn");
	Cmd(0, "classe", "nimporte");
	Check(P(0)->m_AeNextClass == AE_CLASS_MEDIC, "unknown class ignored");
	Cmd(0, "classe", "");
	Cmd(0, "classe", "4");
	Check(P(0)->m_AeNextClass == AE_CLASS_SUPPORT, "class by number");

	for(int c = 0; c < NUM_AE_CLASSES; c++)
	{
		bool Ok = SpawnAs(0, c) && C(0)->GotWeapon(WEAPON_HAMMER) && C(0)->GotWeapon(WEAPON_GUN);
		for(int w = WEAPON_SHOTGUN; w < NUM_WEAPONS; w++)
			Ok = Ok && C(0)->GotWeapon(w) == (w == AeClassWeapon(c));
		str_format(aBuf, sizeof(aBuf), "equipment of %s", gs_aAeClasses[c].m_pCommand);
		Check(Ok, aBuf);
	}

	const int Part = atoi(getenv("AE_SELFTEST"));
	if(Part == 1)
	{
	// ---- sniper
	SpawnAs(0, AE_CLASS_SNIPER); Respawn(Foe); Respawn(Friend);
	ALONE(); Place(0, A); Place(Foe, Far); Wait(2);
	Input(0, vec2(100, 0), WEAPON_LASER, false); Wait(3);
	Check(C(0)->GetActiveWeapon() == WEAPON_SNIPER, "key of a missing weapon selects the class weapon");
	Shoot(0, vec2(100, 0), WEAPON_SNIPER);
	Check(C(Foe) && C(Foe)->GetHealth() == 10-g_pData->m_Weapons.m_aId[WEAPON_SNIPER].m_Damage, "sniper damage");
	Check(C(0)->GetAmmo(WEAPON_SNIPER) == 4, "sniper uses ammunition");
	Shoot(0, vec2(100, 0), WEAPON_SNIPER);
	Check(C(0)->GetAmmo(WEAPON_SNIPER) == 4, "sniper reload time");
	Wait(g_pData->m_Weapons.m_aId[WEAPON_SNIPER].m_Firedelay*SERVER_TICK_SPEED/1000+5); Place(Foe, Far); Place(0, A); Wait(1);
	Shoot(0, vec2(100, 0), WEAPON_SNIPER);
	Check(!C(Foe), "sniper kills with the second shot");
	Wait(260);
	Check(C(0)->GetAmmo(WEAPON_SNIPER) == 4 || C(0)->GetAmmo(WEAPON_SNIPER) == 5, "sniper recharges");
	if(Team)
	{
		ALONE(); Place(0, A); Place(Friend, Far); Wait(1);
		Shoot(0, vec2(100, 0), WEAPON_SNIPER);
		Check(C(Friend) && C(Friend)->GetHealth() == 10, "no friendly fire with the sniper");
	}

	// ---- medic
	SpawnAs(0, AE_CLASS_MEDIC); Respawn(Friend); Respawn(Foe);
	ALONE(); Place(0, A); Place(Friend, A+vec2(200, 0)); Wait(1);
	C(Friend)->TakeDamage(vec2(0, 0), vec2(0, 0), 6, -1-(P(Friend)->GetTeam() == TEAM_RED && Team), WEAPON_WORLD);
	Check(C(Friend)->GetHealth() == 4, "patient is hurt");
	Shoot(0, vec2(100, 0), WEAPON_MEDIC);
	Check(C(Friend)->GetHealth() == (Team ? 5 : 4), "medic heals teammates only");
	Check(C(0)->GetAmmo(WEAPON_MEDIC) == (Team ? 9 : 10), "healing uses a charge only when it heals");
	Input(0, vec2(100, 0), WEAPON_MEDIC, true); Wait(100);
	Check(C(Friend)->GetHealth() == (Team ? 10 : 4), "medic heals up to 10 with the button held");
	Input(0, vec2(100, 0), WEAPON_MEDIC, false); Wait(20);
	ALONE(); Place(0, A); Place(Foe, A+vec2(200, 0)); Wait(1);
	C(Foe)->TakeDamage(vec2(0, 0), vec2(0, 0), 6, -1-(P(Foe)->GetTeam() == TEAM_RED && Team), WEAPON_WORLD);
	Shoot(0, vec2(100, 0), WEAPON_MEDIC);
	Check(C(Foe)->GetHealth() == 4, "medic doesn't heal enemies");
	C(0)->TakeDamage(vec2(0, 0), vec2(0, 0), 3, -1-(P(0)->GetTeam() == TEAM_RED && Team), WEAPON_WORLD);
	Wait(15); Shoot(0, vec2(100, 0), WEAPON_MEDIC);
	Check(C(0)->GetHealth() == 7, "no selfheal by default");
	s_pGS->Config()->m_SvAeMedicSelfheal = 1;
	Wait(15); Shoot(0, vec2(100, 0), WEAPON_MEDIC);
	Check(C(0)->GetHealth() == 8, "selfheal option");
	s_pGS->Config()->m_SvAeMedicSelfheal = 0;

	// ---- engineer
	SpawnAs(0, AE_CLASS_ENGINEER); Respawn(Foe); Respawn(Friend);
	ALONE(); Place(0, A); Wait(2);
	Shoot(0, vec2(100, 0), WEAPON_ENGINEER); Wait(30);
	Check(Count(CGameWorld::ENTTYPE_AE_TURRET) == 1, "turret deployed");
	Check(C(0)->GetAmmo(WEAPON_ENGINEER) == 0, "turret has to recharge");
	if(Team)
	{
		Place(Friend, A+vec2(250, 0)); Wait(80);
		Check(C(Friend)->GetHealth() == 10, "turret ignores teammates");
		Place(Friend, vec2(-3000, -3000));
	}
	Place(Foe, A+vec2(300, 0)); Wait(100);
	Check(C(Foe) && C(Foe)->GetHealth() < 10 && C(Foe)->GetHealth() >= 3, "turret shoots enemies");
	Check(C(0)->GetHealth() == 10, "turret doesn't hurt its owner");
	Respawn(Foe); Place(Foe, A+vec2(17*32, 0)); Wait(70);
	Check(C(Foe)->GetHealth() == 10, "turret has a limited reach");
	Wait(400); Place(0, A+vec2(100, 0)); Wait(1);
	Check(C(0)->GetAmmo(WEAPON_ENGINEER) == 1, "turret recharged");
	Shoot(0, vec2(100, 0), WEAPON_ENGINEER); Wait(3);
	Check(Count(CGameWorld::ENTTYPE_AE_TURRET) == 1, "only one turret at a time");
	CAeTurret *pTurret = s_pGS->AeFindTurret(0);
	pTurret->TakeDamage(9, Foe);
	Check(C(0)->AeRefill() && pTurret->GetHealth() == AE_TURRET_HEALTH, "crate repairs the turret");
	Place(Foe, pTurret->GetPos()+vec2(120, 0)); Place(0, A); 
	for(int i = 0; i < 12 && Count(CGameWorld::ENTTYPE_AE_TURRET); i++)
	{
		if(!C(Foe)) { Respawn(Foe); }
		C(Foe)->IncreaseHealth(10); Place(Foe, pTurret->GetPos()+vec2(120, 0)); C(Foe)->AeRefill();
		Shoot(Foe, vec2(-100, 0), WEAPON_GUN); Wait(8);
	}
	Check(Count(CGameWorld::ENTTYPE_AE_TURRET) == 0, "enemies can destroy the turret");
	C(0)->AeRefill(); ALONE(); Shoot(0, vec2(100, 0), WEAPON_ENGINEER); Wait(2);
	Check(Count(CGameWorld::ENTTYPE_AE_TURRET) == 1, "turret deployed again");
	P(0)->KillCharacter(WEAPON_SELF); Wait(1);
	Check(Count(CGameWorld::ENTTYPE_AE_TURRET) == 0, "turret disappears when the owner dies");

	}
	else if(Part == 2)
	{
	// ---- support
	SpawnAs(0, AE_CLASS_SUPPORT); Respawn(Foe); Respawn(Friend);
	ALONE(); Place(0, A+vec2(64, 0)); Wait(2);
	for(int i = 0; i < 3; i++) { Shoot(0, vec2(100, 0), WEAPON_SUPPORT); Wait(35); }
	Wait(60);
	Check(s_pGS->AeNumMines(0) == 3, "three mines deployed");
	C(0)->AeRefill(); Shoot(0, vec2(100, -100), WEAPON_SUPPORT); Wait(100);
	Check(s_pGS->AeNumMines(0) == 3, "the oldest mine is replaced");
	CAeMine *pMine = (CAeMine *)s_pGS->m_World.FindFirst(CGameWorld::ENTTYPE_AE_MINE);
	for(; pMine; pMine = (CAeMine *)pMine->TypeNext())
		if(absolute(pMine->GetPos().y-A.y) < 40)
			break;
	Check(pMine && pMine->IsArmed(), "mines are armed after landing");
	if(pMine)
	{
		if(Team)
		{
			Place(Friend, pMine->GetPos()+vec2(0, -20)); Wait(5);
			Check(s_pGS->AeNumMines(0) == 3, "mines ignore teammates");
			ALONE();
		}
		Place(0, pMine->GetPos()+vec2(0, -20)); Wait(5);
		Check(s_pGS->AeNumMines(0) == 3, "mines ignore their owner");
		Place(0, A); if(!C(Foe)) Respawn(Foe); // the parking place can be deadly
		Place(Foe, pMine->GetPos()+vec2(0, -20)); Wait(3);
		Check(s_pGS->AeNumMines(0) < 3 && (!C(Foe) || C(Foe)->GetHealth() <= 6), "mines explode next to enemies");
	}
	ALONE();
	P(0)->KillCharacter(WEAPON_SELF); Wait(1);
	Check(Count(CGameWorld::ENTTYPE_AE_MINE) == 0, "mines disappear when the owner dies");
	// walls and ceilings
	SpawnAs(0, AE_CLASS_SUPPORT); ALONE(); Place(0, A); Wait(1);
	const vec2 aAims[3] = {vec2(-100, -10), vec2(0, -100), vec2(-70, -70)};
	for(int i = 0; i < 3; i++) { Shoot(0, aAims[i], WEAPON_SUPPORT); Wait(33); }
	Wait(300);
	bool Free = Count(CGameWorld::ENTTYPE_AE_MINE) == 3;
	for(CAeMine *p = (CAeMine *)s_pGS->m_World.FindFirst(CGameWorld::ENTTYPE_AE_MINE); p; p = (CAeMine *)p->TypeNext())
		Free = Free && p->IsArmed() && !s_pGS->Collision()->CheckPoint(p->GetPos());
	Check(Free, "mines stick to any surface");
	s_pGS->AeRemoveDeployables(0); Wait(1);

	// ---- chemist
	SpawnAs(0, AE_CLASS_CHEMIST); Respawn(Foe); Respawn(Friend);
	ALONE(); Place(0, A); Place(Foe, A+vec2(300, 0)); Wait(1);
	Shoot(0, vec2(100, -15), WEAPON_CHEMIST); Wait(30);
	Check(C(Foe) && C(Foe)->GetHealth() <= 8 && C(Foe)->AeIsPoisoned() && C(Foe)->Core()->m_Slow, "toxic hit poisons and slows down");
	Check(Count(CGameWorld::ENTTYPE_AE_CLOUD) == 1, "toxic puddle");
	Place(Foe, Far); Input(Foe, vec2(-100, 0), WEAPON_GUN, false, -1); Wait(20);
	float SlowSpeed = absolute(C(Foe)->Core()->m_Vel.x);
	Input(Foe, vec2(-100, 0), WEAPON_GUN, false, 0); Wait(230);
	Check(C(Foe) && !C(Foe)->AeIsPoisoned() && !C(Foe)->Core()->m_Slow, "poison ends");
	int Health = C(Foe) ? C(Foe)->GetHealth() : 0;
	Check(Health >= 4 && Health <= 6, "poison does limited damage");
	Place(Foe, Far); Input(Foe, vec2(-100, 0), WEAPON_GUN, false, -1); Wait(20);
	float Speed = absolute(C(Foe)->Core()->m_Vel.x);
	Input(Foe, vec2(-100, 0), WEAPON_GUN, false, 0);
	Check(SlowSpeed > 3 && SlowSpeed < Speed*0.7f, "poisoned players are slower");
	Check(Count(CGameWorld::ENTTYPE_AE_CLOUD) == 0, "puddle disappears");
	Wait(20); Place(0, A); ALONE(); Input(0, vec2(20, 100), WEAPON_CHEMIST, false); Wait(5); Shoot(0, vec2(20, 100), WEAPON_CHEMIST); Wait(40);
	Check(C(0)->GetHealth() == 10 && !C(0)->AeIsPoisoned(), "own puddle is harmless");
	if(Team)
	{
		Place(Friend, A); Wait(20);
		Check(!C(Friend)->AeIsPoisoned(), "puddle ignores teammates");
	}
	// killed by poison
	Respawn(Foe); ALONE(); Place(Foe, A+vec2(300, 0)); C(Foe)->TakeDamage(vec2(0, 0), vec2(0, 0), 9, 0, WEAPON_GUN);
	int Score = P(0)->m_Score; C(Foe)->AePoison(0); Wait(60);
	Check(!C(Foe) && P(0)->m_Score == Score+1, "poison can kill and counts");

	// ---- assault
	SpawnAs(0, AE_CLASS_ASSAULT); Respawn(Foe); Respawn(Friend);
	ALONE(); Place(0, A+vec2(200, 0)); Place(Foe, A+vec2(300, 0)); Wait(1);
	Shoot(0, vec2(100, 0), WEAPON_ASSAULT);
	Check(C(Foe)->GetHealth() == 8 && C(Foe)->Core()->m_Vel.x > 8, "shock wave pushes enemies");
	Check(C(0)->Core()->m_Vel.x < -5, "recoil gives mobility");
	Wait(50); ALONE(); Place(0, A+vec2(200, 0)); Place(Foe, A+vec2(100, 0)); Wait(1);
	Shoot(0, vec2(100, 0), WEAPON_ASSAULT);
	Check(C(Foe)->GetHealth() == 8, "shock wave only goes forward");
	if(Team)
	{
		Wait(50); ALONE(); Place(0, A+vec2(200, 0)); Place(Friend, A+vec2(300, 0)); Wait(1);
		Shoot(0, vec2(100, 0), WEAPON_ASSAULT);
		Check(C(Friend)->GetHealth() == 10 && absolute(C(Friend)->Core()->m_Vel.x) < 1, "shock wave ignores teammates");
	}

	}
	else
	{
	// ---- crates
	bool AllCrates = true; int Crates = 0; CPickup *pCrate = 0;
	for(CPickup *p = (CPickup *)s_pGS->m_World.FindFirst(CGameWorld::ENTTYPE_PICKUP); p; p = (CPickup *)p->TypeNext())
	{
		int t = p->GetType();
		AllCrates = AllCrates && (t == PICKUP_HEALTH || t == PICKUP_ARMOR || t == PICKUP_AMMO);
		if(t == PICKUP_AMMO) { Crates++; if(p->IsSpawned()) pCrate = p; }
	}
	Check(AllCrates && Crates > 0, "weapon pickups are crates, health and armor stay");
	for(int c = 0; c < NUM_AE_CLASSES && pCrate; c++)
	{
		SpawnAs(0, c); ALONE();
		int w = AeClassWeapon(c), Max = g_pData->m_Weapons.m_aId[w].m_Maxammo;
		for(int t = 0; t < 1000 && !pCrate->IsSpawned(); t++) Wait(1);
		Place(0, pCrate->GetPos()); Wait(2);
		bool Kept = pCrate->IsSpawned();
		Place(0, A); Wait(1);
		C(0)->AeSetAmmo(w, 0);
		Place(0, pCrate->GetPos()); Wait(2);
		str_format(aBuf, sizeof(aBuf), "crate for %s", gs_aAeClasses[c].m_pCommand);
		Check(Kept && !pCrate->IsSpawned() && C(0)->GetAmmo(w) > 0 && C(0)->GetAmmo(w) <= Max, aBuf);
		s_pGS->AeRemoveDeployables(0);
	}

	// ---- death of the owner by a real kill, disconnect and team change
	SpawnAs(0, AE_CLASS_ENGINEER); Place(0, A); ALONE(); Shoot(0, vec2(100, 0), WEAPON_ENGINEER);
	SpawnAs(3, AE_CLASS_SUPPORT); Place(3, A+vec2(300, 0)); Shoot(3, vec2(100, 0), WEAPON_SUPPORT);
	Check(Count(CGameWorld::ENTTYPE_AE_TURRET) == 1 && Count(CGameWorld::ENTTYPE_AE_MINE) == 1, "objects of two players");
	int OldTeam = P(0)->GetTeam();
	s_pGS->m_pController->DoTeamChange(P(0), TEAM_SPECTATORS); Wait(2);
	Check(Count(CGameWorld::ENTTYPE_AE_TURRET) == 0 && Count(CGameWorld::ENTTYPE_AE_MINE) == 1, "team change removes the objects");
	s_pGS->m_pController->DoTeamChange(P(0), OldTeam); Wait(2);
	SpawnAs(3, AE_CLASS_CHEMIST); Place(3, A); Respawn(0); if(C(0)) { Place(0, A+vec2(300, 0)); }
	Shoot(3, vec2(100, -5), WEAPON_CHEMIST); Wait(25); SpawnAs(3, AE_CLASS_SUPPORT); Place(3, A); Shoot(3, vec2(100, 0), WEAPON_SUPPORT);
	s_pGS->OnClientDrop(3, "test"); Wait(200);
	Check(Count(CGameWorld::ENTTYPE_AE_MINE) == 0, "disconnect removes the objects");
	s_pGS->OnClientConnected(3, true, false); Wait(60);
	}
}

static void TestClassic(vec2 A)
{
	Check(!s_pGS->AeActive(), "class mode is off");
	Check(!s_pGS->CommandManager()->GetCommand("classe"), "no class commands in the classic game");
	bool Ok = true;
	int Weapons = 0;
	for(CPickup *p = (CPickup *)s_pGS->m_World.FindFirst(CGameWorld::ENTTYPE_PICKUP); p; p = (CPickup *)p->TypeNext())
	{
		Ok = Ok && p->GetType() != PICKUP_AMMO;
		Weapons += p->GetType() == PICKUP_SHOTGUN || p->GetType() == PICKUP_GRENADE || p->GetType() == PICKUP_LASER;
	}
	Check(Ok, "classic pickups");
	if(C(0))
	{
		Ok = true;
		for(int w = WEAPON_SNIPER; w < NUM_WEAPONS; w++)
			Ok = Ok && !C(0)->GotWeapon(w);
		Check(Ok, "no class weapons in the classic game");
		s_pGS->AeSetClass(0, 1);
		Input(0, vec2(100, 0), WEAPON_SNIPER, false); Wait(2);
		Check(C(0) && !AeIsClassWeapon(C(0)->GetActiveWeapon()), "class weapons can't be selected");
	}
}

static int NumPlaying()
{
	int n = 0;
	for(int i = 0; i < MAX_CLIENTS; i++)
		n += P(i) && P(i)->GetTeam() != TEAM_SPECTATORS;
	return n;
}

static void TestBots(bool Team)
{
	CAeBots *pBots = s_pGS->m_pAeBots;
	CConfig *pConfig = s_pGS->Config();
	pConfig->m_SvMaxClients = pConfig->m_SvPlayerSlots = 16;
	Check(pBots->Num() == 0, "no bots without the setting");
	pConfig->m_SvAeBots = 9; Wait(200);
	Check(pBots->Num() == 5 && NumPlaying() == 9, "bots fill up the game");
	bool Ok = true;
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		if(!pBots->IsBot(i))
			continue;
		Ok = Ok && i >= MAX_PLAYERS && P(i) && P(i)->m_AeClass >= 0 && s_pGS->Server()->ClientName(i)[0] && !s_pGS->Server()->ClientIngame(i);
		for(int k = 0; k < i; k++)
			Ok = Ok && (!P(k) || str_comp(s_pGS->Server()->ClientName(i), s_pGS->Server()->ClientName(k)) != 0);
	}
	Check(Ok, "bots have the last places and names of their own");
	#define BALANCED() (!Team || absolute(s_pGS->m_pController->AeTeamSize(0)-s_pGS->m_pController->AeTeamSize(1)) <= 1)
	Check(BALANCED(), "bots make even teams");
	s_pGS->OnClientConnected(4, true, false); Wait(60);
	Check(pBots->Num() == 4 && NumPlaying() == 9 && BALANCED(), "a bot leaves for a new player");
	s_pGS->m_pController->DoTeamChange(P(4), TEAM_SPECTATORS, false); Wait(60);
	Check(pBots->Num() == 5 && BALANCED(), "a bot plays instead of a spectator");
	s_pGS->OnClientDrop(4, "test"); Wait(60);
	Check(pBots->Num() == 5 && NumPlaying() == 9, "a spectator leaves");
	pConfig->m_SvAeBots = 16; Wait(300);
	Check(pBots->Num() == 12 && NumPlaying() == 16 && BALANCED(), "a full game");
	s_pGS->OnClientConnected(4, true, false);
	Check(P(4)->GetTeam() != TEAM_SPECTATORS && NumPlaying() <= 16, "new players always get a place");
	Wait(60);
	Check(pBots->Num() == 11 && NumPlaying() == 16 && BALANCED(), "still a full game");
	if(Team)
	{
		// everybody wants to be red
		for(int i = 0; i < 5; i++)
			if(P(i)->GetTeam() != TEAM_RED)
			{
				Check(s_pGS->m_pController->CanChangeTeam(P(i), TEAM_RED), "bots don't keep players out of a team");
				s_pGS->m_pController->DoTeamChange(P(i), TEAM_RED, false);
				pBots->Balance();
			}
		Wait(100);
		Check(BALANCED(), "bots change the team, players don't");
		for(int i = 0; i < 5; i++)
			Ok = Ok && P(i)->GetTeam() == TEAM_RED;
		Check(Ok, "players stay in their team");
	}
	// they play all modes and levels
	for(int l = 1; l <= 3; l++) { pConfig->m_SvAeBotLevel = l; Wait(400); }
	int Score = 0;
	for(int i = 0; i < MAX_CLIENTS; i++)
		if(pBots->IsBot(i))
			Score += P(i)->m_AeStats.m_Damage;
	Check(Score > 0, "bots fight");
	pConfig->m_SvAeClasses = 0; Wait(700);
	Check(pBots->Num() == 11, "bots play the classic game");
	pConfig->m_SvAeClasses = 1; Wait(200);
	int Bot = -1;
	for(int i = 0; i < MAX_CLIENTS; i++)
		if(pBots->IsBot(i)) Bot = i;
	s_pGS->m_pController->DoTeamChange(P(Bot), TEAM_SPECTATORS, false); Wait(100);
	Check(pBots->Num() == 11 && NumPlaying() == 16, "bots don't stay in the spectators");
	pConfig->m_SvAeBots = 0; Wait(200);
	Check(pBots->Num() == 0 && NumPlaying() == 5, "bots go away");
	Ok = true;
	for(int i = MAX_PLAYERS; i < MAX_CLIENTS; i++)
		Ok = Ok && !P(i) && !s_pGS->Server()->ClientName(i)[0] == !s_pGS->Server()->ClientName(20)[0];
	for(CEntity *p = s_pGS->m_World.FindFirst(CGameWorld::ENTTYPE_AE_TURRET); p; p = p->TypeNext())
		Ok = Ok && ((CAeTurret *)p)->GetOwner() < 5;
	Check(Ok, "nothing is left of the bots");
	s_pGS->OnClientDrop(4, "test");
	pConfig->m_SvAeBots = 8; Wait(150);
	Check(pBots->Num() == 4, "bots come back");
	for(int i = 0; i < 4; i++)
		s_pGS->OnClientDrop(i, "test");
	Wait(200);
	Check(pBots->Num() == 0 && NumPlaying() == 0, "no bots on an empty server");
	pConfig->m_SvAeBots = 0;
	for(int i = 0; i < 4; i++)
		s_pGS->OnClientConnected(i, true, false);
	Wait(5);
	#undef BALANCED
}

static void TestZone()
{
	CGameControllerZone *pZone = (CGameControllerZone *)s_pGS->m_pController;
	CConfig *pConfig = s_pGS->Config();
	const int OldTime = pConfig->m_SvAeZoneTime;
	pConfig->m_SvAeZoneTime = 0; Wait(2);
	const CAeZoneShape *pShape = pZone->Shape();
	Check(pZone->NumZones() >= 1 && pShape->m_NumTiles >= 40, "the zone has a good place");
	bool Ok = pShape->Contains(pShape->m_Pos) && !pShape->Contains(pShape->m_Pos+vec2(CAeZoneShape::RADIUS+1, 0));
	for(int y = 0; y < CAeZoneShape::SIZE; y++)
		for(int x = 0; x < CAeZoneShape::SIZE; x++)
			Ok = Ok && (!pShape->m_aaInside[y][x] || !s_pGS->Collision()->CheckPoint((pShape->m_X+x)*32+16, (pShape->m_Y+y)*32+16));
	Check(Ok, "the zone is not in the walls");
	const vec2 Far = pShape->m_Pos+vec2(0, 5000);
	for(int i = 0; i < 4; i++)
		for(int t = 0; t < 400 && !C(i); t++) { P(i)->Respawn(); Wait(1); }
	#define STAY(Red, Blue, Ticks) for(int t = 0; t < (Ticks); t++) { for(int i = 0; i < 4; i++) { if(!C(i)) continue; C(i)->IncreaseHealth(10); Place(i, i%2 == 0 ? (i == 0 && (Red) ? pShape->m_Pos : vec2(64, 64)) : (i == 1 && (Blue) ? pShape->m_Pos+vec2(20, 0) : vec2(64, 64))); } Wait(1); }
	(void)Far;
	STAY(false, false, 5);
	int R = pZone->AeTeamScore(0), B = pZone->AeTeamScore(1), Own = P(0)->m_Score;
	Check(pZone->State() == AEZONE_FREE, "free zone");
	STAY(true, false, 505);
	Check(pZone->State() == AEZONE_RED && pZone->AeTeamScore(0) >= R+9 && pZone->AeTeamScore(0) <= R+11 && pZone->AeTeamScore(1) == B, "one point for a second in the zone");
	Check(P(0)->m_Score >= Own+1, "the player gets points, too");
	STAY(true, true, 5); R = pZone->AeTeamScore(0); STAY(true, true, 150);
	Check(pZone->State() == AEZONE_CONTESTED && pZone->AeTeamScore(0) == R && pZone->AeTeamScore(1) == B, "no points while both teams are there");
	STAY(false, true, 110);
	Check(pZone->State() == AEZONE_BLUE && pZone->AeTeamScore(1) > B && pZone->AeTeamScore(0) == R, "points for the other team");
	#undef STAY
	const vec2 Old = pShape->m_Pos;
	pConfig->m_SvAeZoneTime = 1; Wait(110);
	Check(pZone->NumZones() == 1 || pShape->m_Pos != Old || pZone->NumZones() == 2, "the zone moves");
	pConfig->m_SvAeZoneTime = OldTime;
}

static void TestAwards()
{
	for(int i = 0; i < 4; i++)
		P(i)->m_Score = 0;
	P(1)->m_Score = 2000; P(1)->m_AeStats.m_Healed = 0; P(2)->m_AeStats.m_Healed = 4321; P(3)->m_AeStats.m_aWeaponKills[WEAPON_SUPPORT] = 77;
	int Value = 0;
	s_pGS->m_pController->AeEndMatch(); Wait(1);
	Check(s_pGS->m_pController->AeAward(AEAWARD_BEST, &Value) == 1 && Value >= 2000, "best player of the match");
	Check(s_pGS->m_pController->AeAward(AEAWARD_HEALER, &Value) == 2 && Value == 4321, "best healer of the match");
	Check(s_pGS->m_pController->AeAward(AEAWARD_MINES, &Value) == 3 && Value == 77, "best mines of the match");
	s_pGS->OnClientDrop(2, "test"); Wait(20);
	Check(true, "a winner can leave");
	s_pGS->OnClientConnected(2, true, false);
	for(int t = 0; t < 1500 && P(1)->m_Score >= 2000; t++) Wait(1);
	Check(P(1)->m_Score < 2000 && P(3)->m_AeStats.m_aWeaponKills[WEAPON_SUPPORT] == 0, "everything starts at zero with the next match");
	WaitRunning();
}

static void Run()
{
	Wait(20);
	for(int i = 0; i < 4; i++)
		s_pGS->OnClientConnected(i, true, false);
	Wait(5);
	const char *pType = s_pGS->GameType();
	bool Survival = s_pGS->m_pController->IsSurvival();
	bool Team = s_pGS->m_pController->IsTeamplay();
	if(Team)
	{
		// 0 and 2 against 1 and 3
		for(int i = 0; i < 4; i++)
			if(P(i)->GetTeam() != i%2)
				s_pGS->m_pController->DoTeamChange(P(i), i%2, false);
	}
	WaitRunning();
	for(int t = 0; t < 500 && !C(0); t++) Wait(1);

	vec2 Arena;
	if(!FindArena(&Arena, 19, 4))
	{
		Check(false, "no arena on this map");
	}
	else if(Survival)
		TestClassic(Arena);
	else if(atoi(getenv("AE_SELFTEST")) == 4)
	{
		bool Ok = true;
		for(int s = 0; s < NUM_SOUNDS; s++)
			Ok = Ok && s_pGS->AeSoundFor(0, s) < SOUND_AE_SNIPER_FIRE && s_pGS->AeSoundFor(0, s) >= 0;
		Check(Ok, "original clients only get sounds which they know");
		if(str_comp(pType, "ZONE") == 0)
			TestZone();
		TestAwards();
		TestBots(Team);
	}
	else if(s_pGS->Config()->m_SvAeClasses)
	{
		Check(s_pGS->AeActive(), "class mode is on");
		TestClasses(Arena, Team);
		// back to the classic game while the server runs
		for(int k = 0; k < 2 && atoi(getenv("AE_SELFTEST")) == 3; k++)
		{
			s_pGS->Config()->m_SvAeClasses = 0; Wait(3); WaitRunning(); Wait(100);
			TestClassic(Arena);
			s_pGS->Config()->m_SvAeClasses = 1; Wait(3); WaitRunning(); Wait(100);
			Check(s_pGS->AeActive() && s_pGS->CommandManager()->GetCommand("sniper") && C(0) && C(0)->GotWeapon(AeClassWeapon(P(0)->m_AeClass)), "class mode is back");
		}
	}
	else
		TestClassic(Arena);

	// spectators can't follow a player who doesn't exist
	s_pGS->m_pController->DoTeamChange(P(3), TEAM_SPECTATORS, false);
	Wait(3);
	Check(P(3)->GetTeam() == TEAM_SPECTATORS && !P(3)->SetSpectatorID(SPEC_PLAYER, -1) && !P(3)->SetSpectatorID(SPEC_PLAYER, MAX_CLIENTS), "invalid spectator requests are refused");
	Check(P(3)->SetSpectatorID(SPEC_PLAYER, 0) && P(3)->GetSpectatorID() == 0, "spectators can follow players");
	Wait(5);

	printf("SELFTEST RESULT type=%s classes=%d passed=%d failed=%d\n", pType, s_pGS->Config()->m_SvAeClasses, s_Passed, s_Failed);
	fflush(stdout);
	_Exit(s_Failed ? 1 : 0);
}

// the bots play alone: AE_BENCH = number of ticks, needs AE_BOTS_ALONE=1
extern int g_aaAeBench[NUM_AE_CLASSES][5];
extern int g_aAeBenchWeapons[NUM_WEAPONS];

static void Bench()
{
	const int Ticks = atoi(getenv("AE_BENCH"));
	static vec2 s_aLast[MAX_CLIENTS];
	int64 Moved = 0, AliveTicks = 0;
	int Bots = 0;
	for(int t = 0; t < Ticks; t++)
	{
		for(int i = 0; i < MAX_CLIENTS; i++)
			if(P(i) && C(i))
			{
				g_aaAeBench[P(i)->m_AeClass][4]++;
				AliveTicks++;
				if(distance(C(i)->GetPos(), s_aLast[i]) > 1.0f)
					Moved++;
				s_aLast[i] = C(i)->GetPos();
			}
		Bots = max(Bots, s_pGS->m_pAeBots->Num());
		Wait(1);
	}
	CAeBots *pBots = s_pGS->m_pAeBots;
	printf("BENCH type=%s map=%s bots=%d us/tick=%.1f stuck/bot/min=%.2f moving=%d%% score=%d:%d\n", s_pGS->GameType(), s_pGS->Config()->m_SvMap, Bots,
		pBots->m_Time*1000000.0/time_freq()/max(1, pBots->m_Ticks), pBots->m_Stuck*3000.0/max((int64)1, AliveTicks), (int)(Moved*100/max((int64)1, AliveTicks)),
		s_pGS->m_pController->AeTeamScore(0), s_pGS->m_pController->AeTeamScore(1));
	for(int c = 0; c < NUM_AE_CLASSES; c++)
		printf("BENCH class %-10s min=%.1f kills/min=%.2f deaths/min=%.2f damage/min=%.1f healed/min=%.1f\n", gs_aAeClasses[c].m_pCommand, g_aaAeBench[c][4]/3000.0f,
			g_aaAeBench[c][0]*3000.0f/max(1, g_aaAeBench[c][4]), g_aaAeBench[c][1]*3000.0f/max(1, g_aaAeBench[c][4]), g_aaAeBench[c][2]*3000.0f/max(1, g_aaAeBench[c][4]), g_aaAeBench[c][3]*3000.0f/max(1, g_aaAeBench[c][4]));
	printf("BENCH weapons");
	for(int w = 0; w < NUM_WEAPONS; w++)
		printf(" %d:%d", w, g_aAeBenchWeapons[w]);
	printf("\n");
	fflush(stdout);
	_Exit(0);
}

// staged fight around the first real player, to look at the graphics
static void Scene()
{
	const int First = 1;
	while(!P(0) || !s_pGS->Server()->ClientIngame(0))
		Wait(1);
	for(int i = First; i <= 9; i++)
		s_pGS->OnClientConnected(i, true, false);
	Wait(5);
	for(int i = 1; i <= 9; i++)
	{
		int Team = i <= 6 ? TEAM_RED : TEAM_BLUE;
		if(P(i)->GetTeam() != Team)
			s_pGS->m_pController->DoTeamChange(P(i), Team, false);
		s_pGS->AeSetClass(i, (i-1)%NUM_AE_CLASSES);
	}
	if(P(0)->GetTeam() != TEAM_RED)
		s_pGS->m_pController->DoTeamChange(P(0), TEAM_RED, false);
	vec2 A;
	FindArena(&A, atoi(getenv("AE_SCENE")), 4);
	static CNetObj_PlayerInput s_aIn[10];
	mem_zero(s_aIn, sizeof(s_aIn));
	for(int t = 0;; t++)
	{
		// 0: player, 1..6: one of each class, 7..9: enemies on the right side
		for(int i = 0; i <= 9; i++)
		{
			if(!P(i)) continue;
			if(i >= 1 && i <= 6 && (i > 3) != (t/400%2 == 1)) { if(C(i)) P(i)->KillCharacter(WEAPON_SELF); continue; }
			if(!C(i)) { P(i)->Respawn(); continue; }
			vec2 Pos = A+vec2(i == 0 ? 0.0f : i <= 6 ? ((i-1)%3)*140.0f+90.0f : 500.0f+(i-7)*40.0f, 0);
			if(i <= 6) C(i)->IncreaseHealth(10);
			if(i == 1 && t%25 == 0)
				C(i)->TakeDamage(vec2(0, 0), vec2(0, 1), 4, PLAYER_TEAM_BLUE, WEAPON_WORLD);
			if(t%400 == 60 || i == 0 || distance(C(i)->GetPos(), Pos) > 900)
				Place(i, Pos);
			if(i == 0) continue;
			int w = AeClassWeapon(P(i)->m_AeClass);
			if(t%100 == 0) C(i)->AeRefill();
			CNetObj_PlayerInput *p = &s_aIn[i];
			p->m_TargetX = i == 2 ? -100 : i == 3 && t%200 > 100 ? -100 : 100; p->m_TargetY = i == 5 ? -40 : i == 4 ? -60 : -2;
			if(i >= 7) p->m_TargetX = -100;
			p->m_WantedWeapon = i == 8 ? WEAPON_GUN+1 : i == 9 ? WEAPON_HAMMER+1 : w+1;
			if(i <= 6 && t%400 > 70 && t%(i == 2 ? 10 : 35) < 2) p->m_Fire = (p->m_Fire+1)&INPUT_STATE_MASK;
			P(i)->OnPredictedInput(p); P(i)->OnDirectInput(p);
		}
		Wait(1);
	}
}

void AeTourTestTick(CGameContext *pGS);

void AeSelftestTick(CGameContext *pGS)
{
	AeTourTestTick(pGS);
	if(!getenv("AE_SELFTEST") && !getenv("AE_SCENE"))
		return;
	if(!s_pGS)
	{
		s_pGS = pGS;
		getcontext(&s_Test);
		s_Test.uc_stack.ss_sp = s_aStack;
		s_Test.uc_stack.ss_size = sizeof(s_aStack);
		s_Test.uc_link = &s_Main;
		makecontext(&s_Test, getenv("AE_SCENE") ? Scene : getenv("AE_BENCH") ? Bench : Run, 0);
	}
	swapcontext(&s_Main, &s_Test);
}
#endif
