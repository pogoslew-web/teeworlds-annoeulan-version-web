/* AnnoeuLan Edition - objects created by the class weapons */
#include <generated/server_data.h>
#include <game/annoeulan.h>
#include <game/server/gamecontext.h>
#include <game/server/gamecontroller.h>
#include <game/server/player.h>

#include "ae_deployables.h"
#include "character.h"
#include "projectile.h"

//////////////////////////////////////////////////
// common part
//////////////////////////////////////////////////
CAeDeployable::CAeDeployable(CGameWorld *pGameWorld, int ObjType, int Owner, vec2 Pos, int Size)
: CEntity(pGameWorld, ObjType, Pos, Size)
{
	m_Owner = Owner;
	m_OwnerTeam = GameServer()->m_apPlayers[Owner]->GetTeam();
}

bool CAeDeployable::OwnerAlive()
{
	return GameServer()->GetPlayerChar(m_Owner) != 0;
}

void CAeDeployable::Reset()
{
	GameWorld()->DestroyEntity(this);
}

//////////////////////////////////////////////////
// turret
//////////////////////////////////////////////////
CAeTurret::CAeTurret(CGameWorld *pGameWorld, int Owner, vec2 Pos, vec2 Aim)
: CAeDeployable(pGameWorld, CGameWorld::ENTTYPE_AE_TURRET, Owner, Pos, SIZE)
{
	m_Vel = vec2(0, 0);
	m_Aim = vec2(Aim.x < 0 ? -1.0f : 1.0f, 0);
	m_Health = AE_TURRET_HEALTH;
	m_Reload = AE_TURRET_BUILDTIME*Server()->TickSpeed()/1000;
	m_AttackTick = 0;
	GameWorld()->InsertEntity(this);
}

void CAeTurret::Repair()
{
	m_Health = AE_TURRET_HEALTH;
}

void CAeTurret::TakeDamage(int Dmg, int From)
{
	if(IsMarkedForDestroy() || Dmg <= 0)
		return;

	m_Health -= Dmg;
	GameServer()->CreateHammerHit(m_Pos);
	if(m_Health <= 0)
	{
		// the wreck explodes, but doesn't hurt anyone
		GameServer()->CreateExplosion(m_Pos, m_Owner, WEAPON_ENGINEER, 0);
		GameServer()->CreateSound(m_Pos, SOUND_GRENADE_EXPLODE);
		GameWorld()->DestroyEntity(this);
	}
}

CCharacter *CAeTurret::FindTarget()
{
	CCharacter *pBest = 0;
	float BestDistance = AE_TURRET_REACH;
	CCharacter *pChr = (CCharacter *)GameWorld()->FindFirst(CGameWorld::ENTTYPE_CHARACTER);
	for(; pChr; pChr = (CCharacter *)pChr->TypeNext())
	{
		if(!GameServer()->AeIsEnemy(m_Owner, m_OwnerTeam, pChr->GetPlayer()->GetCID()))
			continue;
		float Distance = distance(m_Pos, pChr->GetPos());
		if(Distance >= BestDistance || GameServer()->Collision()->IntersectLine(m_Pos, pChr->GetPos(), 0, 0))
			continue;
		BestDistance = Distance;
		pBest = pChr;
	}
	return pBest;
}

void CAeTurret::Tick()
{
	if(IsMarkedForDestroy())
		return;

	// the turret disappears with its owner
	if(!OwnerAlive())
	{
		GameWorld()->DestroyEntity(this);
		return;
	}

	// falls down until it stands on the ground
	bool Death = false;
	m_Vel.y = min(m_Vel.y+0.5f, 20.0f);
	GameServer()->Collision()->MoveBox(&m_Pos, &m_Vel, vec2(SIZE, SIZE), 0.0f, &Death);
	if(Death || GameLayerClipped(m_Pos))
	{
		GameWorld()->DestroyEntity(this);
		return;
	}

	if(m_Reload > 0)
	{
		m_Reload--;
		return;
	}

	CCharacter *pTarget = FindTarget();
	if(!pTarget)
		return;

	m_Aim = distance(pTarget->GetPos(), m_Pos) > 1.0f ? normalize(pTarget->GetPos()-m_Pos) : vec2(0, -1);
	new CProjectile(GameWorld(), WEAPON_GUN, m_Owner, m_Pos, m_Aim,
		(int)(Server()->TickSpeed()*GameServer()->Tuning()->m_GunLifetime),
		g_pData->m_Weapons.m_aId[WEAPON_ENGINEER].m_Damage, false, 0, -1, WEAPON_ENGINEER);
	GameServer()->CreateSound(m_Pos, SOUND_GUN_FIRE);
	m_AttackTick = Server()->Tick();
	m_Reload = AE_TURRET_DELAY*Server()->TickSpeed()/1000;
}

void CAeTurret::TickPaused()
{
	++m_AttackTick;
}

void CAeTurret::Snap(int SnappingClient)
{
	if(NetworkClipped(SnappingClient))
		return;

	if(!GameServer()->AeIsAeClient(SnappingClient))
	{
		// best effort for the original client
		CNetObj_Pickup *pPickup = static_cast<CNetObj_Pickup *>(Server()->SnapNewItem(NETOBJTYPE_PICKUP, GetID(), sizeof(CNetObj_Pickup)));
		if(pPickup)
		{
			pPickup->m_X = round_to_int(m_Pos.x);
			pPickup->m_Y = round_to_int(m_Pos.y);
			pPickup->m_Type = PICKUP_LASER;
		}
		return;
	}

	CNetObj_AeTurret *pObj = static_cast<CNetObj_AeTurret *>(Server()->SnapNewItem(NETOBJTYPE_AETURRET, GetID(), sizeof(CNetObj_AeTurret)));
	if(!pObj)
		return;

	pObj->m_X = round_to_int(m_Pos.x);
	pObj->m_Y = round_to_int(m_Pos.y);
	pObj->m_Angle = (int)(angle(m_Aim)*256.0f);
	pObj->m_Owner = m_Owner;
	pObj->m_Health = clamp(m_Health, 0, (int)AE_TURRET_HEALTH);
	pObj->m_AttackTick = m_AttackTick;
}

//////////////////////////////////////////////////
// proximity mine
//////////////////////////////////////////////////
CAeMine::CAeMine(CGameWorld *pGameWorld, int Owner, vec2 Pos, vec2 Vel)
: CAeDeployable(pGameWorld, CGameWorld::ENTTYPE_AE_MINE, Owner, Pos, SIZE)
{
	m_Vel = Vel;
	m_Side = AE_SIDE_FLOOR;
	m_ArmTicks = AE_MINE_ARMTIME*Server()->TickSpeed()/1000;
	m_Landed = false;
	GameWorld()->InsertEntity(this);
}

void CAeMine::Explode()
{
	if(IsMarkedForDestroy())
		return;

	GameWorld()->DestroyEntity(this);
	GameServer()->CreateSound(m_Pos, SOUND_GRENADE_EXPLODE);
	GameServer()->CreateExplosion(m_Pos, m_Owner, WEAPON_SUPPORT, g_pData->m_Weapons.m_aId[WEAPON_SUPPORT].m_Damage);
}

void CAeMine::TakeDamage(int Dmg, int From)
{
	if(Dmg > 0)
		Explode();
}

void CAeMine::Tick()
{
	if(IsMarkedForDestroy())
		return;

	// the mines disappear with their owner
	if(!OwnerAlive() || GameLayerClipped(m_Pos))
	{
		GameWorld()->DestroyEntity(this);
		return;
	}

	if(!m_Landed)
	{
		m_Vel.y = min(m_Vel.y+0.5f, 25.0f);
		vec2 To = m_Pos+m_Vel;
		vec2 Before;
		if(GameServer()->Collision()->IntersectLine(m_Pos, To, 0, &Before))
		{
			// stick to the surface that has been hit
			m_Landed = true;
			m_Pos = Before;
			const CCollision *pCollision = GameServer()->Collision();
			if(pCollision->CheckPoint(m_Pos.x, m_Pos.y+3))
				m_Side = AE_SIDE_FLOOR;
			else if(pCollision->CheckPoint(m_Pos.x-3, m_Pos.y))
				m_Side = AE_SIDE_LEFT;
			else if(pCollision->CheckPoint(m_Pos.x+3, m_Pos.y))
				m_Side = AE_SIDE_RIGHT;
			else if(pCollision->CheckPoint(m_Pos.x, m_Pos.y-3))
				m_Side = AE_SIDE_CEILING;
			GameServer()->CreateSound(m_Pos, SOUND_HOOK_ATTACH_GROUND);
		}
		else
			m_Pos = To;

		if(GameServer()->Collision()->CheckPoint(m_Pos, CCollision::COLFLAG_DEATH))
			GameWorld()->DestroyEntity(this);
		return;
	}

	if(m_ArmTicks > 0)
	{
		if(--m_ArmTicks == 0)
			GameServer()->CreateSound(m_Pos, SOUND_WEAPON_SWITCH);
		return;
	}

	CCharacter *pChr = (CCharacter *)GameWorld()->FindFirst(CGameWorld::ENTTYPE_CHARACTER);
	for(; pChr; pChr = (CCharacter *)pChr->TypeNext())
	{
		if(distance(pChr->GetPos(), m_Pos) < AE_MINE_RADIUS &&
			GameServer()->AeIsEnemy(m_Owner, m_OwnerTeam, pChr->GetPlayer()->GetCID()) &&
			!GameServer()->Collision()->IntersectLine(m_Pos, pChr->GetPos(), 0, 0))
		{
			Explode();
			return;
		}
	}
}

void CAeMine::Snap(int SnappingClient)
{
	if(NetworkClipped(SnappingClient))
		return;

	if(!GameServer()->AeIsAeClient(SnappingClient))
	{
		CNetObj_Pickup *pPickup = static_cast<CNetObj_Pickup *>(Server()->SnapNewItem(NETOBJTYPE_PICKUP, GetID(), sizeof(CNetObj_Pickup)));
		if(pPickup)
		{
			pPickup->m_X = round_to_int(m_Pos.x);
			pPickup->m_Y = round_to_int(m_Pos.y);
			pPickup->m_Type = PICKUP_GRENADE;
		}
		return;
	}

	CNetObj_AeMine *pObj = static_cast<CNetObj_AeMine *>(Server()->SnapNewItem(NETOBJTYPE_AEMINE, GetID(), sizeof(CNetObj_AeMine)));
	if(!pObj)
		return;

	pObj->m_X = round_to_int(m_Pos.x);
	pObj->m_Y = round_to_int(m_Pos.y);
	pObj->m_Side = m_Side;
	pObj->m_Owner = m_Owner;
	pObj->m_Armed = IsArmed();
}

//////////////////////////////////////////////////
// toxic puddle
//////////////////////////////////////////////////
CAeCloud::CAeCloud(CGameWorld *pGameWorld, int Owner, int OwnerTeam, vec2 Pos)
: CEntity(pGameWorld, CGameWorld::ENTTYPE_AE_CLOUD, Pos)
{
	m_Owner = Owner;
	m_OwnerTeam = OwnerTeam;
	m_StartTick = Server()->Tick();
	m_EndTick = m_StartTick + AE_TOXIC_DURATION*Server()->TickSpeed()/1000;
	GameWorld()->InsertEntity(this);
}

void CAeCloud::LoseOwner()
{
	m_Owner = m_OwnerTeam == TEAM_BLUE ? PLAYER_TEAM_BLUE : PLAYER_TEAM_RED;
}

void CAeCloud::Reset()
{
	GameWorld()->DestroyEntity(this);
}

void CAeCloud::Tick()
{
	if(Server()->Tick() >= m_EndTick)
	{
		GameWorld()->DestroyEntity(this);
		return;
	}

	CCharacter *pChr = (CCharacter *)GameWorld()->FindFirst(CGameWorld::ENTTYPE_CHARACTER);
	for(; pChr; pChr = (CCharacter *)pChr->TypeNext())
	{
		// flat area on the ground
		vec2 Diff = pChr->GetPos()-m_Pos;
		if(absolute(Diff.x) < AE_TOXIC_RADIUS && Diff.y > -50.0f && Diff.y < 30.0f &&
			GameServer()->AeIsEnemy(m_Owner, m_OwnerTeam, pChr->GetPlayer()->GetCID()) &&
			!GameServer()->Collision()->IntersectLine(m_Pos, pChr->GetPos(), 0, 0))
			pChr->AePoison(m_Owner);
	}
}

void CAeCloud::TickPaused()
{
	++m_StartTick;
	++m_EndTick;
}

void CAeCloud::Snap(int SnappingClient)
{
	if(NetworkClipped(SnappingClient))
		return;

	if(!GameServer()->AeIsAeClient(SnappingClient))
		return;

	CNetObj_AeCloud *pObj = static_cast<CNetObj_AeCloud *>(Server()->SnapNewItem(NETOBJTYPE_AECLOUD, GetID(), sizeof(CNetObj_AeCloud)));
	if(!pObj)
		return;

	pObj->m_X = round_to_int(m_Pos.x);
	pObj->m_Y = round_to_int(m_Pos.y);
	pObj->m_StartTick = m_StartTick;
	pObj->m_EndTick = m_EndTick;
}

//////////////////////////////////////////////////
// visual effects
//////////////////////////////////////////////////
CAeEffect::CAeEffect(CGameWorld *pGameWorld, int Type, vec2 From, vec2 To)
: CEntity(pGameWorld, CGameWorld::ENTTYPE_AE_EFFECT, To)
{
	m_From = From;
	m_Type = Type;
	m_StartTick = Server()->Tick();
	GameWorld()->InsertEntity(this);
}

void CAeEffect::Reset()
{
	GameWorld()->DestroyEntity(this);
}

void CAeEffect::Tick()
{
	if(Server()->Tick() > m_StartTick+Server()->TickSpeed()*2/5)
		GameWorld()->DestroyEntity(this);
}

void CAeEffect::TickPaused()
{
	++m_StartTick;
}

void CAeEffect::Snap(int SnappingClient)
{
	if(NetworkClipped(SnappingClient) && NetworkClipped(SnappingClient, m_From))
		return;

	if(!GameServer()->AeIsAeClient(SnappingClient))
	{
		CNetObj_Laser *pLaser = m_Type == AEEFFECT_WAVE ? 0 : static_cast<CNetObj_Laser *>(Server()->SnapNewItem(NETOBJTYPE_LASER, GetID(), sizeof(CNetObj_Laser)));
		if(pLaser)
		{
			pLaser->m_X = round_to_int(m_Pos.x);
			pLaser->m_Y = round_to_int(m_Pos.y);
			pLaser->m_FromX = round_to_int(m_From.x);
			pLaser->m_FromY = round_to_int(m_From.y);
			pLaser->m_StartTick = m_StartTick;
		}
		return;
	}

	CNetObj_AeEffect *pObj = static_cast<CNetObj_AeEffect *>(Server()->SnapNewItem(NETOBJTYPE_AEEFFECT, GetID(), sizeof(CNetObj_AeEffect)));
	if(!pObj)
		return;

	pObj->m_X = round_to_int(m_Pos.x);
	pObj->m_Y = round_to_int(m_Pos.y);
	pObj->m_FromX = round_to_int(m_From.x);
	pObj->m_FromY = round_to_int(m_From.y);
	pObj->m_Type = m_Type;
	pObj->m_StartTick = m_StartTick;
}
