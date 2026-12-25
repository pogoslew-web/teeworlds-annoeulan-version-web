/* AnnoeuLan Edition - zone mode: the team that is alone in the zone scores every second */
#ifndef GAME_SERVER_GAMEMODES_ZONE_H
#define GAME_SERVER_GAMEMODES_ZONE_H
#include <game/ae_zone.h>
#include <game/server/entity.h>
#include <game/server/gamecontroller.h>

class CGameControllerZone : public IGameController
{
	enum
	{
		MAX_ZONES=6,
		NUM_MARKS=12, // for the original clients
	};

	vec2 m_aZones[MAX_ZONES];
	int m_NumZones;
	int m_Current;
	int m_MoveTick; // the zone moves at this tick, 0 = never
	int m_State;
	int m_HoldTicks;
	CAeZoneShape m_Shape;
	int m_aMarkIDs[NUM_MARKS];

	void FindZones();
	void SetZone(int Index);

public:
	CGameControllerZone(class CGameContext *pGameServer);
	virtual ~CGameControllerZone();

	virtual void OnReset();
	virtual void Snap(int SnappingClient);
	virtual void Tick();
	virtual bool AeZone(vec2 *pPos, float *pRadius) const;

	int NumZones() const { return m_NumZones; }
	const CAeZoneShape *Shape() const { return &m_Shape; }
	int State() const { return m_State; }
};

#endif
