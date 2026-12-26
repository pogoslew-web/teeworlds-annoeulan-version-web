/* AnnoeuLan Edition - mini-map: the player and the teammates, never the enemies */
#ifndef GAME_CLIENT_COMPONENTS_AE_MINIMAP_H
#define GAME_CLIENT_COMPONENTS_AE_MINIMAP_H
#include <base/vmath.h>
#include <engine/graphics.h>
#include <game/client/component.h>
#include <game/client/ui.h>

class CAeMinimap : public CComponent
{
	IGraphics::CTextureHandle m_Texture;
	int m_X, m_Y, m_W, m_H; // drawn part of the map, in tiles
	bool m_KeyDown;
	float m_Big; // 0 = in the corner, 1 = large map

	struct CMate
	{
		vec2 m_Pos;
		float m_Dir;
		bool m_Alive;
		float m_DeathTime;
		float m_BirthTime;
	};
	CMate m_aMates[MAX_CLIENTS];
	CUIRect m_Map; // where the map is on the screen

	static void ConKeyMap(IConsole::IResult *pResult, void *pUserData);
	void DrawLayer(const struct CMapItemGroup *pGroup, const struct CMapItemLayerTilemap *pLayer, unsigned char *pData, int Width, int Height, int Detail);
	bool Visible() const;
	void Fit(float MaxWidth, float MaxHeight, CUIRect *pRect) const;
	vec2 OnMap(vec2 Pos) const;
	void Disc(vec2 Pos, float Radius, vec4 Color) const;
	void RenderFrame(vec4 Color) const;
	void RenderView() const;
	void RenderPlayer(int ClientID, vec2 Pos, vec2 Dir, vec4 Color, bool Local) const;
	void Ring(vec2 Pos, float Radius, float Thickness, vec4 Color) const;
	void RenderEffects(vec4 Color) const;
	void RenderDeath(vec2 Pos, float Time, vec4 Color) const;

public:
	CAeMinimap();

	// space taken in the corner of a screen which is 300 high
	float Bottom() const;
	float Left() const;

	virtual void OnConsoleInit();
	virtual void OnReset();
	virtual void OnRelease();
	virtual void OnMapLoad();
	virtual void OnRender();
};

#endif
