/* AnnoeuLan Edition - mini-map: the player and the teammates, never the enemies */
#include <base/math.h>

#include <engine/graphics.h>
#include <engine/map.h>
#include <engine/storage.h>
#include <engine/textrender.h>
#include <engine/shared/config.h>

#include <generated/client_data.h>
#include <generated/protocol.h>

#include <game/collision.h>
#include <game/layers.h>
#include <game/mapitems.h>
#include <game/client/ae_theme.h>
#include <game/client/animstate.h>
#include <game/client/gameclient.h>
#include <game/client/render.h>

#include "ae_minimap.h"
#include "camera.h"
#include "controls.h"
#include "menus.h"
#include "scoreboard.h"

static const float s_Margin = 5.0f, s_Padding = 1.6f;
static const float s_MaxWidth = 92.0f, s_MaxHeight = 56.0f;
static const float s_DeathTime = 2.5f;

CAeMinimap::CAeMinimap()
{
	m_X = m_Y = m_W = m_H = 0;
	OnReset();
}

void CAeMinimap::ConKeyMap(IConsole::IResult *pResult, void *pUserData)
{
	((CAeMinimap *)pUserData)->m_KeyDown = pResult->GetInteger(0) != 0;
}

void CAeMinimap::OnConsoleInit()
{
	Console()->Register("+ae_map", "", CFGFLAG_CLIENT, ConKeyMap, this, "Large map (you and your teammates)");
}

void CAeMinimap::OnReset()
{
	mem_zero(m_aMates, sizeof(m_aMates));
	m_KeyDown = false;
	m_Big = 0.0f;
}

void CAeMinimap::OnRelease()
{
	m_KeyDown = false;
}

// puts the tiles of a layer on the picture, each one reduced to Detail*Detail points
void CAeMinimap::DrawLayer(const CMapItemGroup *pGroup, const CMapItemLayerTilemap *pLayer, unsigned char *pData, int Width, int Height, int Detail)
{
	IMap *pMap = Layers()->Map();
	int Start, Num;
	pMap->GetType(MAPITEMTYPE_IMAGE, &Start, &Num);
	if(pLayer->m_Image < 0 || pLayer->m_Image >= Num)
		return;

	const CMapItemImage *pItem = (const CMapItemImage *)pMap->GetItem(Start+pLayer->m_Image, 0, 0);
	CImageInfo Image;
	mem_zero(&Image, sizeof(Image));
	const bool External = pItem->m_External || (pItem->m_Version > 1 && pItem->m_Format != CImageInfo::FORMAT_RGB && pItem->m_Format != CImageInfo::FORMAT_RGBA);
	if(External)
	{
		char aPath[IO_MAX_PATH_LENGTH];
		str_format(aPath, sizeof(aPath), "mapres/%s.png", (const char *)pMap->GetData(pItem->m_ImageName));
		if(!Graphics()->LoadPNG(&Image, aPath, IStorage::TYPE_ALL))
			return;
	}
	else
	{
		Image.m_Width = pItem->m_Width;
		Image.m_Height = pItem->m_Height;
		Image.m_Format = pItem->m_Version == 1 ? (int)CImageInfo::FORMAT_RGBA : pItem->m_Format;
		Image.m_pData = pMap->GetData(pItem->m_ImageData);
	}

	const int Bytes = Image.m_Format == CImageInfo::FORMAT_RGBA ? 4 : 3;
	const int Side = 16*Detail, CellW = Image.m_Width/Side, CellH = Image.m_Height/Side;
	if(Image.m_pData && CellW > 0 && CellH > 0)
	{
		// reduced tile set
		unsigned char *pSmall = (unsigned char *)mem_alloc(Side*Side*4, 1);
		const int StepX = max(CellW/4, 1), StepY = max(CellH/4, 1);
		for(int y = 0; y < Side; y++)
			for(int x = 0; x < Side; x++)
			{
				int r = 0, g = 0, b = 0, a = 0, n = 0;
				for(int py = 0; py < CellH; py += StepY)
					for(int px = 0; px < CellW; px += StepX, n++)
					{
						const unsigned char *p = (const unsigned char *)Image.m_pData+((y*CellH+py)*Image.m_Width+x*CellW+px)*Bytes;
						const int Alpha = Bytes == 4 ? p[3] : 255;
						r += p[0]*Alpha; g += p[1]*Alpha; b += p[2]*Alpha; a += Alpha;
					}
				unsigned char *q = pSmall+(y*Side+x)*4;
				q[0] = a ? r/a : 0; q[1] = a ? g/a : 0; q[2] = a ? b/a : 0; q[3] = a/n;
			}

		const CTile *pTiles = (const CTile *)pMap->GetData(pLayer->m_Data);
		const int OffX = -pGroup->m_OffsetX*Detail/32-m_X*Detail, OffY = -pGroup->m_OffsetY*Detail/32-m_Y*Detail;
		for(int ty = 0; pTiles && ty < pLayer->m_Height; ty++)
			for(int tx = 0; tx < pLayer->m_Width; tx++)
			{
				const CTile &Tile = pTiles[ty*pLayer->m_Width+tx];
				const int x0 = tx*Detail+OffX, y0 = ty*Detail+OffY;
				if(!Tile.m_Index || x0+Detail <= 0 || y0+Detail <= 0 || x0 >= Width || y0 >= Height)
					continue;
				for(int y = 0; y < Detail; y++)
					for(int x = 0; x < Detail; x++)
					{
						if(x0+x < 0 || y0+y < 0 || x0+x >= Width || y0+y >= Height)
							continue;
						int sx = x, sy = y;
						if(Tile.m_Flags&TILEFLAG_ROTATE)
						{
							sx = y;
							sy = Detail-1-x;
						}
						if(Tile.m_Flags&TILEFLAG_VFLIP)
							sx = Detail-1-sx;
						if(Tile.m_Flags&TILEFLAG_HFLIP)
							sy = Detail-1-sy;
						const unsigned char *s = pSmall+(((Tile.m_Index/16)*Detail+sy)*Side+(Tile.m_Index%16)*Detail+sx)*4;
						const float a = s[3]/255.0f*clamp(pLayer->m_Color.a, 0, 255)/255.0f;
						if(a <= 0.0f)
							continue;
						unsigned char *d = pData+((y0+y)*Width+x0+x)*4;
						const float Old = d[3]/255.0f*(1.0f-a), All = a+Old;
						const int aColor[3] = {pLayer->m_Color.r, pLayer->m_Color.g, pLayer->m_Color.b};
						for(int c = 0; c < 3; c++)
							d[c] = (unsigned char)clamp((s[c]*clamp(aColor[c], 0, 255)/255.0f*a+d[c]*Old)/All, 0.0f, 255.0f);
						d[3] = (unsigned char)clamp(All*255.0f, 0.0f, 255.0f);
					}
			}
		mem_free(pSmall);
	}
	if(External)
		mem_free(Image.m_pData);
}

// a small picture of the real map, made once when the map is loaded
void CAeMinimap::OnMapLoad()
{
	OnReset();
	if(m_Texture.IsValid())
		Graphics()->UnloadTexture(&m_Texture);
	m_W = m_H = 0;
	const int Width = Collision()->GetWidth(), Height = Collision()->GetHeight();
	if(Width <= 0 || Height <= 0)
		return;

	#define TILE(x, y) Collision()->GetCollisionAt((x)*32.0f+16.0f, (y)*32.0f+16.0f)
	// without the borders: lines and columns which are the same everywhere
	int x0 = 0, y0 = 0, x1 = Width-1, y1 = Height-1;
	const int Edge = TILE(0, 0);
	for(bool Same = true; Same && y0 < y1;)
	{
		for(int x = 0; x < Width && Same; x++)
			Same = TILE(x, y0) == Edge;
		y0 += Same;
	}
	for(bool Same = true; Same && y1 > y0;)
	{
		for(int x = 0; x < Width && Same; x++)
			Same = TILE(x, y1) == Edge;
		y1 -= Same;
	}
	for(bool Same = true; Same && x0 < x1;)
	{
		for(int y = 0; y < Height && Same; y++)
			Same = TILE(x0, y) == Edge;
		x0 += Same;
	}
	for(bool Same = true; Same && x1 > x0;)
	{
		for(int y = 0; y < Height && Same; y++)
			Same = TILE(x1, y) == Edge;
		x1 -= Same;
	}
	m_X = max(x0-2, 0);
	m_Y = max(y0-7, 0); // players stand and jump above the highest ground
	m_W = min(x1+2, Width-1)-m_X+1;
	m_H = min(y1+2, Height-1)-m_Y+1;

	int Detail = 4;
	while(Detail > 1 && max(m_W, m_H)*Detail > 2048)
		Detail /= 2;
	const int w = m_W*Detail, h = m_H*Detail;
	unsigned char *pData = (unsigned char *)mem_alloc(w*h*4, 1);
	mem_zero(pData, w*h*4);

	// the layers which move with the game
	for(int g = 0; g < Layers()->NumGroups(); g++)
	{
		const CMapItemGroup *pGroup = Layers()->GetGroup(g);
		if(!pGroup || pGroup->m_ParallaxX != 100 || pGroup->m_ParallaxY != 100)
			continue;
		for(int l = 0; l < pGroup->m_NumLayers; l++)
		{
			const CMapItemLayer *pLayer = Layers()->GetLayer(pGroup->m_StartLayer+l);
			if(pLayer && pLayer->m_Type == LAYERTYPE_TILES && (const void *)pLayer != (const void *)Layers()->GameLayer())
				DrawLayer(pGroup, (const CMapItemLayerTilemap *)pLayer, pData, w, h, Detail);
		}
	}

	// what is solid stands out: the rest is darker, the edges are lit
	for(int y = 0; y < h; y++)
		for(int x = 0; x < w; x++)
		{
			unsigned char *p = pData+(y*w+x)*4;
			const int Tile = TILE(m_X+x/Detail, m_Y+y/Detail);
			if(Tile&CCollision::COLFLAG_SOLID)
			{
				static const int s_aRock[3] = {96, 120, 158};
				bool Lit = false;
				for(int i = 0; i < 4 && !Lit; i++)
				{
					const int nx = m_X*Detail+x+(i == 0)-(i == 1), ny = m_Y*Detail+y+(i == 2)-(i == 3);
					Lit = nx >= 0 && ny >= 0 && nx < Width*Detail && ny < Height*Detail && !(TILE(nx/Detail, ny/Detail)&CCollision::COLFLAG_SOLID);
				}
				for(int c = 0; c < 3; c++)
				{
					float v = (p[c]*p[3]+s_aRock[c]*(255-p[3]))/255.0f;
					v = Lit ? v*0.45f+255*0.55f : v*1.08f;
					p[c] = (unsigned char)clamp(v, 0.0f, 255.0f);
				}
				p[3] = 255;
			}
			else if(Tile&CCollision::COLFLAG_DEATH)
			{
				p[0] = 224; p[1] = 74; p[2] = 62; p[3] = 210;
			}
			else
			{
				for(int c = 0; c < 3; c++)
					p[c] = (unsigned char)(p[c]*0.5f);
				p[3] = (unsigned char)(p[3]*0.7f);
			}
		}
	#undef TILE
	m_Texture = Graphics()->LoadTextureRaw(w, h, CImageInfo::FORMAT_RGBA, pData, CImageInfo::FORMAT_RGBA, IGraphics::TEXLOAD_LINEARMIPMAPS);
	mem_free(pData);
}

bool CAeMinimap::Visible() const
{
	if(!Config()->m_ClShowhud || !Config()->m_ClAeMinimap || !m_W || !m_pClient->m_Snap.m_pGameData || m_pClient->m_pMenus->IsActive())
		return false;
	if(m_pClient->m_Snap.m_pGameData->m_GameStateFlags&(GAMESTATEFLAG_ROUNDOVER|GAMESTATEFLAG_GAMEOVER))
		return false;
	// spectators see the whole game already
	const int Local = m_pClient->m_LocalClientID;
	return Local >= 0 && m_pClient->m_aClients[Local].m_Team != TEAM_SPECTATORS;
}

void CAeMinimap::Fit(float MaxWidth, float MaxHeight, CUIRect *pRect) const
{
	const float Scale = min(MaxWidth/m_W, MaxHeight/m_H);
	pRect->w = m_W*Scale;
	pRect->h = m_H*Scale;
}

float CAeMinimap::Bottom() const
{
	if(!Visible())
		return 0.0f;
	CUIRect Rect;
	Fit(s_MaxWidth, s_MaxHeight, &Rect);
	return s_Margin+Rect.h+2*s_Padding;
}

float CAeMinimap::Left() const
{
	if(!Visible())
		return 0.0f;
	CUIRect Rect;
	Fit(s_MaxWidth, s_MaxHeight, &Rect);
	return s_Margin+Rect.w+2*s_Padding;
}

vec2 CAeMinimap::OnMap(vec2 Pos) const
{
	return vec2(clamp(m_Map.x+(Pos.x/32.0f-m_X)*m_Map.w/m_W, m_Map.x, m_Map.x+m_Map.w),
		clamp(m_Map.y+(Pos.y/32.0f-m_Y)*m_Map.h/m_H, m_Map.y, m_Map.y+m_Map.h));
}

void CAeMinimap::Disc(vec2 Pos, float Radius, vec4 Color) const
{
	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	Graphics()->SetColor(Color.r*Color.a, Color.g*Color.a, Color.b*Color.a, Color.a);
	const int Segments = 24;
	for(int i = 0; i < Segments; i += 2)
	{
		const vec2 a = direction(i*2*pi/Segments)*Radius, b = direction((i+1)*2*pi/Segments)*Radius, c = direction((i+2)*2*pi/Segments)*Radius;
		IGraphics::CFreeformItem Item(Pos.x, Pos.y, Pos.x+a.x, Pos.y+a.y, Pos.x+c.x, Pos.y+c.y, Pos.x+b.x, Pos.y+b.y);
		Graphics()->QuadsDrawFreeform(&Item, 1);
	}
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	Graphics()->QuadsEnd();
}

void CAeMinimap::Ring(vec2 Pos, float Radius, float Thickness, vec4 Color) const
{
	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	Graphics()->SetColor(Color.r*Color.a, Color.g*Color.a, Color.b*Color.a, Color.a);
	const int Segments = 28;
	for(int i = 0; i < Segments; i++)
	{
		const vec2 a = direction(i*2*pi/Segments), b = direction((i+1)*2*pi/Segments);
		const vec2 a0 = Pos+a*Radius, a1 = Pos+a*(Radius+Thickness), b0 = Pos+b*Radius, b1 = Pos+b*(Radius+Thickness);
		IGraphics::CFreeformItem Item(a0.x, a0.y, a1.x, a1.y, b0.x, b0.y, b1.x, b1.y);
		Graphics()->QuadsDrawFreeform(&Item, 1);
	}
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	Graphics()->QuadsEnd();
}

// light passing over the map, and a soft shine at the top
void CAeMinimap::RenderEffects(vec4 Color) const
{
	const float Sweep = fmod(Client()->LocalTime()/3.5f, 1.35f), Tail = m_Map.w*0.30f;
	const float Head = m_Map.x+m_Map.w*Sweep;
	const float x0 = clamp(Head-Tail, m_Map.x, m_Map.x+m_Map.w), x1 = min(Head, m_Map.x+m_Map.w);
	if(x1 > x0)
	{
		// the gradients need colours already multiplied by their alpha
		const float a0 = 0.26f*(x0-(Head-Tail))/Tail, a1 = 0.26f*(x1-(Head-Tail))/Tail;
		const vec4 Start(Color.r*a0, Color.g*a0, Color.b*a0, a0), End(Color.r*a1, Color.g*a1, Color.b*a1, a1);
		const CUIRect Light = {x0, m_Map.y, x1-x0, m_Map.h};
		RenderTools()->DrawUIRect4(&Light, Start, End, Start, End, 0, 0.0f);
		if(Head < m_Map.x+m_Map.w)
		{
			const CUIRect Line = {Head-0.3f, m_Map.y, 0.6f, m_Map.h};
			RenderTools()->DrawUIRect(&Line, vec4(Color.r, Color.g, Color.b, 0.55f), 0, 0.0f);
		}
	}
	const CUIRect Shine = {m_Map.x, m_Map.y, m_Map.w, m_Map.h*0.35f}, Shade = {m_Map.x, m_Map.y+m_Map.h*0.7f, m_Map.w, m_Map.h*0.3f};
	const vec4 White(0.10f, 0.10f, 0.10f, 0.10f), NoWhite(0.0f, 0.0f, 0.0f, 0.0f), Black(0.0f, 0.0f, 0.0f, 0.28f), NoBlack(0.0f, 0.0f, 0.0f, 0.0f);
	RenderTools()->DrawUIRect4(&Shine, White, White, NoWhite, NoWhite, 0, 0.0f);
	RenderTools()->DrawUIRect4(&Shade, NoBlack, NoBlack, Black, Black, 0, 0.0f);
}

void CAeMinimap::RenderFrame(vec4 Color) const
{
	#define GROW(n) {m_Map.x-(n), m_Map.y-(n), m_Map.w+2*(n), m_Map.h+2*(n)}
	const CUIRect Shadow = {m_Map.x-s_Padding-1.2f, m_Map.y-s_Padding-0.4f, m_Map.w+2*s_Padding+2.4f, m_Map.h+2*s_Padding+2.6f};
	const CUIRect Border = GROW(s_Padding), Dark = GROW(s_Padding-0.7f);
	RenderTools()->DrawUIRect(&Shadow, vec4(0.0f, 0.0f, 0.0f, 0.30f), CUI::CORNER_ALL, 4.0f);
	RenderTools()->DrawUIRect(&Border, Color, CUI::CORNER_ALL, 3.0f);
	RenderTools()->DrawUIRect(&Dark, vec4(0.04f, 0.08f, 0.15f, 1.0f), CUI::CORNER_ALL, 2.5f);
	#undef GROW
	// sky
	const vec4 Top(0.15f, 0.24f, 0.40f, 1.0f), Down(0.07f, 0.12f, 0.22f, 1.0f);
	RenderTools()->DrawUIRect4(&m_Map, Top, Top, Down, Down, 0, 0.0f);

	Graphics()->WrapClamp();
	Graphics()->TextureSet(m_Texture);
	Graphics()->QuadsBegin();
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	IGraphics::CQuadItem Quad(m_Map.x, m_Map.y, m_Map.w, m_Map.h);
	Graphics()->QuadsDrawTL(&Quad, 1);
	Graphics()->QuadsEnd();
	Graphics()->WrapNormal();
}

// the part of the map which is on the screen
void CAeMinimap::RenderView() const
{
	float aPoints[4];
	const vec2 Center = *m_pClient->m_pCamera->GetCenter();
	RenderTools()->MapScreenToWorld(Center.x, Center.y, 1.0f, 1.0f, 0.0f, 0.0f, Graphics()->ScreenAspect(), m_pClient->m_pCamera->GetZoom(), aPoints);
	const vec2 a = OnMap(vec2(aPoints[0], aPoints[1])), b = OnMap(vec2(aPoints[2], aPoints[3]));
	const CUIRect View = {a.x, a.y, b.x-a.x, b.y-a.y};
	if(View.w < 1.0f || View.h < 1.0f)
		return;
	RenderTools()->DrawUIRect(&View, vec4(1.0f, 1.0f, 1.0f, 0.10f), 0, 0.0f);
	// only the corners
	const float l = min(min(View.w, View.h)*0.28f, 6.0f), t = 0.55f;
	for(int i = 0; i < 4; i++)
	{
		const float x = i&1 ? b.x : a.x, y = i&2 ? b.y : a.y;
		const CUIRect Flat = {i&1 ? x-l : x, i&2 ? y-t : y, l, t}, Tall = {i&1 ? x-t : x, i&2 ? y-l : y, t, l};
		RenderTools()->DrawUIRect(&Flat, vec4(1.0f, 1.0f, 1.0f, 0.75f), 0, 0.0f);
		RenderTools()->DrawUIRect(&Tall, vec4(1.0f, 1.0f, 1.0f, 0.75f), 0, 0.0f);
	}
}

void CAeMinimap::RenderPlayer(int ClientID, vec2 Pos, vec2 Dir, vec4 Color, bool Local) const
{
	const float Radius = mix(3.3f, 6.0f, m_Big);
	if(Local)
	{
		// a wave shows where you are
		const float Wave = fmod(Client()->LocalTime()*0.8f, 1.0f);
		Disc(Pos, Radius*(1.0f+Wave*1.1f), vec4(Color.r, Color.g, Color.b, 0.45f*(1.0f-Wave)));

		// where you aim
		const vec2 Side(-Dir.y, Dir.x);
		const vec2 Tip = Pos+Dir*Radius*2.0f, Left = Pos+Dir*Radius*1.05f+Side*Radius*0.65f, Right = Pos+Dir*Radius*1.05f-Side*Radius*0.65f, Back = Pos+Dir*Radius*1.05f;
		Graphics()->TextureClear();
		Graphics()->QuadsBegin();
		Graphics()->SetColor(Color.r, Color.g, Color.b, 1.0f);
		IGraphics::CFreeformItem Item(Left.x, Left.y, Tip.x, Tip.y, Back.x, Back.y, Right.x, Right.y);
		Graphics()->QuadsDrawFreeform(&Item, 1);
		Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
		Graphics()->QuadsEnd();
	}
	Disc(Pos, Radius+0.7f, vec4(0.0f, 0.0f, 0.0f, 0.55f));
	Disc(Pos, Radius, Color);
	Disc(Pos, Radius*0.80f, vec4(0.10f, 0.16f, 0.27f, 1.0f));

	CTeeRenderInfo Info = m_pClient->m_aClients[ClientID].m_RenderInfo;
	Info.m_Size = Radius*1.75f;
	RenderTools()->RenderTee(CAnimState::GetIdle(), &Info, EMOTE_NORMAL, Dir, Pos+vec2(0.0f, Radius*0.12f));

	const CNetObj_GameDataFlag *pFlag = m_pClient->m_Snap.m_pGameDataFlag;
	const int Flag = !pFlag ? -1 : pFlag->m_FlagCarrierRed == ClientID ? SPRITE_FLAG_RED : pFlag->m_FlagCarrierBlue == ClientID ? SPRITE_FLAG_BLUE : -1;
	if(Flag != -1)
	{
		Graphics()->TextureSet(g_pData->m_aImages[IMAGE_GAME].m_Id);
		Graphics()->QuadsBegin();
		RenderTools()->SelectSprite(Flag);
		IGraphics::CQuadItem Quad(Pos.x+Radius*0.35f, Pos.y-Radius*2.3f, Radius*1.1f, Radius*2.2f);
		Graphics()->QuadsDrawTL(&Quad, 1);
		Graphics()->QuadsEnd();
	}

	// the large map has room for the names
	if(m_Big > 0.5f && !Local && Config()->m_ClShowsocial)
	{
		const char *pName = m_pClient->m_aClients[ClientID].m_aName;
		const float Alpha = (m_Big-0.5f)*2.0f, Size = 6.5f, w = TextRender()->TextWidth(0, Size, pName, -1, -1.0f);
		TextRender()->TextOutlineColor(0.0f, 0.0f, 0.0f, 0.8f*Alpha);
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, Alpha);
		TextRender()->Text(0, clamp(Pos.x-w/2, m_Map.x, m_Map.x+m_Map.w-w), Pos.y+Radius+0.5f, Size, pName, -1.0f);
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
		TextRender()->TextOutlineColor(0.0f, 0.0f, 0.0f, 0.3f);
	}
}

// a cross where a teammate died, it fades away
void CAeMinimap::RenderDeath(vec2 Pos, float Time, vec4 Color) const
{
	const float Alpha = clamp((s_DeathTime-Time)/0.8f, 0.0f, 1.0f);
	if(Time < 0.7f)
		Ring(Pos, mix(2.0f, 14.0f, Time/0.7f), 1.0f, vec4(Color.r, Color.g, Color.b, 0.9f*(1.0f-Time/0.7f)));
	const float Length = mix(2.6f, 4.6f, m_Big)*(1.0f+0.7f*clamp(1.0f-Time*5.0f, 0.0f, 1.0f));
	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	for(int k = 0; k < 2; k++)
		for(int i = 0; i < 2; i++)
		{
			const vec2 Dir = normalize(vec2(1.0f, i ? 1.0f : -1.0f))*(Length+(k ? 0.0f : 0.6f));
			const vec2 Side = normalize(vec2(-Dir.y, Dir.x))*(k ? 0.65f : 1.25f);
			if(k)
				Graphics()->SetColor(Color.r*Alpha, Color.g*Alpha, Color.b*Alpha, Alpha);
			else
				Graphics()->SetColor(0.0f, 0.0f, 0.0f, 0.6f*Alpha);
			IGraphics::CFreeformItem Item(Pos.x-Dir.x-Side.x, Pos.y-Dir.y-Side.y, Pos.x+Dir.x-Side.x, Pos.y+Dir.y-Side.y, Pos.x-Dir.x+Side.x, Pos.y-Dir.y+Side.y, Pos.x+Dir.x+Side.x, Pos.y+Dir.y+Side.y);
			Graphics()->QuadsDrawFreeform(&Item, 1);
		}
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	Graphics()->QuadsEnd();
}

void CAeMinimap::OnRender()
{
	if(!Visible())
	{
		m_Big = 0.0f;
		return;
	}

	const float Step = Client()->RenderFrameTime()*7.0f;
	m_Big = clamp(m_Big+(m_KeyDown && !m_pClient->m_pScoreboard->IsActive() ? Step : -Step), 0.0f, 1.0f);
	const float Ease = m_Big*m_Big*(3.0f-2.0f*m_Big);

	const float Width = 300.0f*Graphics()->ScreenAspect();
	Graphics()->MapScreen(0.0f, 0.0f, Width, 300.0f);
	CUIRect Small, Large;
	Fit(s_MaxWidth, s_MaxHeight, &Small);
	Fit(Width*0.80f, 200.0f, &Large);
	Small.x = Width-s_Margin-s_Padding-Small.w;
	Small.y = s_Margin+s_Padding;
	Large.x = (Width-Large.w)/2;
	Large.y = (300.0f-Large.h)/2;
	m_Map.x = mix(Small.x, Large.x, Ease);
	m_Map.y = mix(Small.y, Large.y, Ease);
	m_Map.w = mix(Small.w, Large.w, Ease);
	m_Map.h = mix(Small.h, Large.h, Ease);

	const int Local = m_pClient->m_LocalClientID, Team = m_pClient->m_aClients[Local].m_Team;
	const bool Teams = m_pClient->m_GameInfo.m_GameFlags&GAMEFLAG_TEAMS;
	const vec4 Color = !Teams ? AE_COLOR_ACCENT : Team == TEAM_RED ? vec4(1.0f, 0.36f, 0.33f, 1.0f) : vec4(0.36f, 0.62f, 1.0f, 1.0f);

	Graphics()->BlendNormal();
	RenderFrame(Color);
	RenderEffects(Color);
	RenderView();

	// the server only sends the teammates
	const float Now = Client()->LocalTime();
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		CMate &Mate = m_aMates[i];
		const CNetObj_AeMate *pMate = m_pClient->m_Snap.m_apAeMates[i];
		if(!Teams || i == Local || !m_pClient->m_aClients[i].m_Active || m_pClient->m_aClients[i].m_Team != Team)
		{
			Mate.m_Alive = false;
			Mate.m_DeathTime = 0.0f;
			continue;
		}
		if(!pMate)
		{
			if(Mate.m_Alive)
				Mate.m_DeathTime = Now;
			Mate.m_Alive = false;
			if(Mate.m_DeathTime > 0.0f && Now-Mate.m_DeathTime < s_DeathTime)
				RenderDeath(OnMap(Mate.m_Pos), Now-Mate.m_DeathTime, Color);
			continue;
		}
		Mate.m_Pos = vec2(pMate->m_X, pMate->m_Y);
		const CNetObj_AeMate *pPrev = (const CNetObj_AeMate *)Client()->SnapFindItem(IClient::SNAP_PREV, NETOBJTYPE_AEMATE, i);
		if(pPrev && distance(vec2(pPrev->m_X, pPrev->m_Y), Mate.m_Pos) < 600.0f) // not after a teleport or a new life
		{
			if(absolute(pMate->m_X-pPrev->m_X) > 1)
				Mate.m_Dir = pMate->m_X > pPrev->m_X ? 1.0f : -1.0f;
			Mate.m_Pos = mix(vec2(pPrev->m_X, pPrev->m_Y), Mate.m_Pos, Client()->IntraGameTick());
		}
		if(!Mate.m_Alive)
			Mate.m_BirthTime = Now;
		Mate.m_Alive = true;
		Mate.m_DeathTime = 0.0f;
		const float Age = Now-Mate.m_BirthTime;
		if(Age < 0.8f)
			Ring(OnMap(Mate.m_Pos), mix(12.0f, 3.0f, Age/0.8f), 0.9f, vec4(1.0f, 1.0f, 1.0f, 0.8f*(1.0f-Age/0.8f)));
		RenderPlayer(i, OnMap(Mate.m_Pos), vec2(Mate.m_Dir < 0.0f ? -1.0f : 1.0f, 0.0f), Color, false);
	}
	if(m_pClient->m_Snap.m_pLocalCharacter)
	{
		const vec2 Aim = m_pClient->m_pControls->m_MousePos;
		RenderPlayer(Local, OnMap(m_pClient->m_LocalCharacterPos), length(Aim) > 1.0f ? normalize(Aim) : vec2(1.0f, 0.0f), AE_COLOR_ACCENT, true);
	}
}
