/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#ifndef GAME_CLIENT_COMPONENTS_ITEMS_H
#define GAME_CLIENT_COMPONENTS_ITEMS_H
#include <game/client/component.h>

class CItems : public CComponent
{
	void RenderProjectile(const CNetObj_Projectile *pCurrent, int ItemID);
	void AeGlow(vec2 Pos, float Size, vec3 Color, float Strength);
	void AeShadow(vec2 Pos, float Width);
	void AeBeam(vec2 From, vec2 To, float Width0, float Width1, vec3 Color, float Strength, float Alpha);
	void RenderAeTurret(const CNetObj_AeTurret *pPrev, const CNetObj_AeTurret *pCurrent);
	void RenderAeMine(const CNetObj_AeMine *pPrev, const CNetObj_AeMine *pCurrent, int ItemID);
	void RenderAeCloud(const CNetObj_AeCloud *pCurrent, int ItemID);
	void RenderAeZone(const CNetObj_AeZone *pCurrent);
	void RenderAeEffect(const CNetObj_AeEffect *pCurrent);
	void RenderPickup(const CNetObj_Pickup *pPrev, const CNetObj_Pickup *pCurrent);
	void RenderFlag(const CNetObj_Flag *pPrev, const CNetObj_Flag *pCurrent, const CNetObj_GameDataFlag *pPrevGameDataFlag, const CNetObj_GameDataFlag *pCurGameDataFlag);
	void RenderLaser(const struct CNetObj_Laser *pCurrent);

public:
	virtual void OnRender();
};

#endif
