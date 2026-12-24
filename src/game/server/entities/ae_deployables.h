/* AnnoeuLan Edition - objects created by the class weapons */
#ifndef GAME_SERVER_ENTITIES_AE_DEPLOYABLES_H
#define GAME_SERVER_ENTITIES_AE_DEPLOYABLES_H

#include <game/server/entity.h>

// common part of everything that belongs to a player and can be shot at
class CAeDeployable : public CEntity
{
protected:
	int m_Owner;
	int m_OwnerTeam;

	bool OwnerAlive();

public:
	CAeDeployable(CGameWorld *pGameWorld, int ObjType, int Owner, vec2 Pos, int Size);

	int GetOwner() const { return m_Owner; }
	int GetOwnerTeam() const { return m_OwnerTeam; }
	virtual void TakeDamage(int Dmg, int From) = 0;
	virtual void Reset();
};

class CAeTurret : public CAeDeployable
{
	vec2 m_Vel;
	vec2 m_Aim;
	int m_Health;
	int m_Reload;
	int m_AttackTick;

	class CCharacter *FindTarget();

public:
	enum { SIZE=28 };

	CAeTurret(CGameWorld *pGameWorld, int Owner, vec2 Pos, vec2 Aim);

	int GetHealth() const { return m_Health; }
	void Repair();
	virtual void TakeDamage(int Dmg, int From);
	virtual void Tick();
	virtual void TickPaused();
	virtual void Snap(int SnappingClient);
};

class CAeMine : public CAeDeployable
{
	vec2 m_Vel;
	int m_Side;
	int m_ArmTicks;
	bool m_Landed;

public:
	enum { SIZE=20 };

	CAeMine(CGameWorld *pGameWorld, int Owner, vec2 Pos, vec2 Vel);

	bool IsArmed() const { return m_Landed && m_ArmTicks <= 0; }
	void Explode();
	virtual void TakeDamage(int Dmg, int From);
	virtual void Tick();
	virtual void Snap(int SnappingClient);
};

// toxic puddle
class CAeCloud : public CEntity
{
	int m_Owner;
	int m_OwnerTeam;
	int m_StartTick;
	int m_EndTick;

public:
	CAeCloud(CGameWorld *pGameWorld, int Owner, int OwnerTeam, vec2 Pos);

	int GetOwner() const { return m_Owner; }
	void LoseOwner();
	virtual void Reset();
	virtual void Tick();
	virtual void TickPaused();
	virtual void Snap(int SnappingClient);
};

// short lived visual effect: sniper trace, healing ray and shock wave
class CAeEffect : public CEntity
{
	vec2 m_From;
	int m_Type;
	int m_StartTick;

public:
	CAeEffect(CGameWorld *pGameWorld, int Type, vec2 From, vec2 To);

	virtual void Reset();
	virtual void Tick();
	virtual void TickPaused();
	virtual void Snap(int SnappingClient);
};

#endif
