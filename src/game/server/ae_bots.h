/* AnnoeuLan Edition - computer players */
#ifndef GAME_SERVER_AE_BOTS_H
#define GAME_SERVER_AE_BOTS_H

#include <base/vmath.h>
#include <generated/protocol.h>
#include <game/gamecore.h>
#include <engine/shared/protocol.h>

class CAeBots
{
public:
	CAeBots(class CGameContext *pGameServer);
	~CAeBots();

	void Tick();
	void OnDrop(int ClientID); // called for every player that leaves
	int Num() const { return m_NumBots; }
	int NumInTeam(int Team) const;
	bool IsBot(int ClientID) const { return m_apBots[ClientID] != 0; }

	// a player wants to join: nobody has to wait because of a bot
	void MakeRoom();
	void Balance();

private:
	// a short sequence of keys, tried out in advance and then used for real
	struct CPlan
	{
		int m_Direction;
		int m_Stop; // the direction key is released then
		int m_Jump; // tick of the jump, -1 = none
		int m_Jump2;
		int m_HookStart; // -1 = no new hook
		int m_HookEnd; // the hook is held until then
		vec2 m_HookDir;
	};

	struct CLevel
	{
		float m_Turn; // radians per tick
		float m_Error; // radians
		int m_Reaction; // ticks until a new enemy is noticed
		int m_Click; // ticks between two shots of the pistol
		int m_Tries; // number of plans per decision
	};

	struct CBot
	{
		int m_ClientID;
		int m_NameIndex;
		CNetObj_PlayerInput m_Input;

		// movement
		CPlan m_Plan;
		int m_PlanTick;
		int m_Goal; // cell
		int m_GoalRadius; // way costs which are close enough
		int m_GoalTick;
		bool m_GoalStatic;
		int m_LastGoal; // the way to it is known
		int m_WanderUntil;
		int m_WanderGoal;
		float m_BestCost;
		int m_BestTick;
		bool m_Waiting; // arrived

		// fight
		int m_Target; // client id or -1
		int m_SeenTick;
		vec2 m_ObjectPos; // turret or mine to destroy
		bool m_Object;
		float m_Angle;
		float m_Error;
		float m_ErrorTarget;
		int m_ErrorTick;
		int m_LastShot;
		int m_LastPlaced;
		int m_Weapon;

		bool m_WasAlive;
		bool m_Defender;
	};

	class CGameContext *m_pGameServer;
	CGameContext *GameServer() const { return m_pGameServer; }
	class IServer *Server() const;

	CBot *m_apBots[MAX_CLIENTS];
	int m_NumBots;
	unsigned m_Random;
	CWorldCore m_SimWorld;

	int Rand(int Max); // 0..Max-1
	float RandF() { return Rand(1<<20)/(float)(1<<20); }
	const CLevel *Level() const;

	void Manage();
	bool Add();
	void Remove(int ClientID);
	int FindRemovable(int Team) const;
	int Wanted(int *pHumans) const;
	void ChooseClass(CBot *pBot);

	void Think(CBot *pBot, class CCharacter *pChr);
	void ChooseGoal(CBot *pBot, class CCharacter *pChr);
	bool GoalPickup(CBot *pBot, class CCharacter *pChr, float MaxDistance);
	bool IsTaken(CBot *pBot, vec2 Pos) const;
	void SetGoal(CBot *pBot, vec2 Pos, int Radius, bool Static);
	void FindTarget(CBot *pBot, class CCharacter *pChr);
	void Move(CBot *pBot, class CCharacter *pChr);
	void Fight(CBot *pBot, class CCharacter *pChr);
	bool AimAt(CBot *pBot, class CCharacter *pChr, vec2 Pos, vec2 Vel, int Weapon, float *pAngle);
	static void ApplyPlan(const CPlan *pPlan, int Tick, CNetObj_PlayerInput *pInput);

#if defined(CONF_AE_SELFTEST)
public:
	int64 m_Time; // for the measurements
	int m_Ticks;
	int m_Stuck;
#endif
};

#endif
