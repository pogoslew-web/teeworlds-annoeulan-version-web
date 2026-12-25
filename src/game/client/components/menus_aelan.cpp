/* AnnoeuLan Edition - the page "Jouer": the games of the LAN */
#include <base/math.h>
#include <base/system.h>

#include <engine/graphics.h>
#include <engine/keys.h>
#include <engine/serverbrowser.h>
#include <engine/storage.h>
#include <engine/textrender.h>
#include <engine/shared/config.h>

#include <generated/client_data.h>
#include <game/ae_maps.h>

#include <game/client/ae_theme.h>
#include <game/client/animstate.h>
#include <game/client/gameclient.h>
#include <game/client/render.h>
#include <game/client/ui.h>

#include "menus.h"

// found in menus_aeserver.cpp
bool AeLoadMapPicture(const char *pName, IStorage *pStorage, IGraphics *pGraphics, IGraphics::CTextureHandle *pTexture, float *pAspect);
const char *AeModeName(const char *pType);

enum
{
	MAX_LAN_SERVERS=32,
	MAX_PICTURES=16,
	SEARCH_INTERVAL=3, // seconds
	MAX_MISSED=3, // searches without an answer until a server is gone
};

struct CAeLanServer
{
	CServerInfo m_Info;
	int m_LastSearch;
	int m_ButtonID;
};

struct CAePicture
{
	char m_aMap[32];
	IGraphics::CTextureHandle m_Texture;
	float m_Aspect;
	bool m_Valid;
	int64 m_LastUse;
};

// The server browser forgets everything with each search. This is a copy which stays, so that the
// list doesn't flicker while the number of players is kept up to date.
static CAeLanServer s_aServers[MAX_LAN_SERVERS];
static int s_NumServers = 0;
static int s_Search = 0;
static int64 s_LastSearch = 0;
static bool s_Select = false;
static CAePicture s_aPictures[MAX_PICTURES];
static int s_NumPictures = 0;

static bool Before(const CServerInfo *pA, const CServerInfo *pB)
{
	const int Name = str_comp_nocase(pA->m_aName, pB->m_aName);
	return Name ? Name < 0 : str_comp(pA->m_aAddress, pB->m_aAddress) < 0;
}

static int FindServer(const char *pAddress)
{
	for(int i = 0; i < s_NumServers; i++)
		if(str_comp(s_aServers[i].m_Info.m_aAddress, pAddress) == 0)
			return i;
	return -1;
}

void CMenus::AeSearchLan()
{
	static bool s_WasVisible = false;
	const bool Visible = (Client()->State() == IClient::STATE_OFFLINE && m_MenuPage == PAGE_LAN) || (Client()->State() == IClient::STATE_ONLINE && IsActive() && m_GamePage == PAGE_LAN);
	if(!Visible || m_Popup != POPUP_NONE)
	{
		s_WasVisible = false;
		return;
	}
	if(!s_WasVisible)
	{
		ServerBrowser()->SetType(IServerBrowser::TYPE_LAN);
		s_Select = true;
		s_LastSearch = 0;
		s_NumServers = 0;
	}
	s_WasVisible = true;

	// take over the answers
	for(int i = 0; i < ServerBrowser()->NumServers(); i++)
	{
		const CServerInfo *pInfo = ServerBrowser()->Get(i);
		if(!pInfo || !pInfo->m_aAddress[0])
			continue;
		int Pos = FindServer(pInfo->m_aAddress);
		if(Pos < 0)
		{
			if(s_NumServers == MAX_LAN_SERVERS)
				continue;
			for(Pos = s_NumServers++; Pos > 0 && Before(pInfo, &s_aServers[Pos-1].m_Info); Pos--)
				s_aServers[Pos] = s_aServers[Pos-1];
		}
		s_aServers[Pos].m_Info = *pInfo;
		s_aServers[Pos].m_LastSearch = s_Search;
	}

	const int64 Now = time_get();
	if(!s_LastSearch || Now > s_LastSearch+SEARCH_INTERVAL*time_freq())
	{
		int Num = 0;
		for(int i = 0; i < s_NumServers; i++)
			if(s_Search-s_aServers[i].m_LastSearch < MAX_MISSED)
			{
				if(Num != i)
					s_aServers[Num] = s_aServers[i];
				Num++;
			}
		s_NumServers = Num;
		s_Search++;
		s_LastSearch = Now;
		ServerBrowser()->Refresh(IServerBrowser::REFRESHFLAG_LAN);
	}

	// choose the first server that was found, so that one click is enough
	if(s_Select && s_NumServers && UI()->LastActiveItem() != Config()->m_UiServerAddressLan)
	{
		s_Select = false;
		if(FindServer(Config()->m_UiServerAddressLan) < 0)
			SetServerBrowserAddress(s_aServers[0].m_Info.m_aAddress);
	}
}

static const CAePicture *GetPicture(const char *pMap, IStorage *pStorage, IGraphics *pGraphics)
{
	const int64 Now = time_get();
	int Oldest = 0;
	for(int i = 0; i < s_NumPictures; i++)
	{
		if(str_comp(s_aPictures[i].m_aMap, pMap) == 0)
		{
			s_aPictures[i].m_LastUse = Now;
			return &s_aPictures[i];
		}
		if(s_aPictures[i].m_LastUse < s_aPictures[Oldest].m_LastUse)
			Oldest = i;
	}
	CAePicture *pPicture;
	if(s_NumPictures < MAX_PICTURES)
		pPicture = &s_aPictures[s_NumPictures++];
	else
	{
		pPicture = &s_aPictures[Oldest];
		if(pPicture->m_Texture.IsValid())
			pGraphics->UnloadTexture(&pPicture->m_Texture);
	}
	str_copy(pPicture->m_aMap, pMap, sizeof(pPicture->m_aMap));
	pPicture->m_Texture.Invalidate();
	pPicture->m_Aspect = 0.0f;
	pPicture->m_LastUse = Now;
	pPicture->m_Valid = AeLoadMapPicture(pMap, pStorage, pGraphics, &pPicture->m_Texture, &pPicture->m_Aspect);
	return pPicture;
}

void CMenus::RenderAeLan(CUIRect View)
{
	const bool Offline = Client()->State() == IClient::STATE_OFFLINE;
	CUIRect Head, List, Detail, Bottom, Row, Label, Button;
	char aBuf[256];

	// use more of the screen than the other pages
	const float Width = min(UI()->Screen()->w-40.0f, 900.0f);
	if(Offline)
	{
		View.x = UI()->Screen()->w/2-Width/2;
		View.w = Width;
		View.h += View.y-22.0f;
		View.y = 22.0f;
	}
	else
		View.HSplitTop(8.0f, 0, &View);
	View.HSplitBottom(Offline ? 20.0f : 30.0f, &View, 0);

	// headline
	View.HSplitTop(40.0f, &Head, &View);
	View.HSplitTop(6.0f, 0, &View);
	if(!Offline)
	{
		AePanel(&Head);
		Head.VMargin(12.0f, &Head);
	}
	Head.VSplitMid(&Label, &Row);
	TextRender()->TextColor(AE_COLOR_ACCENT.r, AE_COLOR_ACCENT.g, AE_COLOR_ACCENT.b, 1.0f);
	AeLabel(&Label, "Parties sur la LAN", 28.0f, CUI::ALIGN_LEFT);
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, 0.8f);
	if(Offline)
		Row.VSplitRight(70.0f, &Row, 0); // buttons in the corner
	if(!s_NumServers)
	{
		static const char *s_apDots[4] = {"", ".", "..", "..."};
		str_format(aBuf, sizeof(aBuf), "Recherche%s", s_apDots[(int)(Client()->LocalTime()*2.5f)%4]);
		Row.VSplitRight(100.0f, 0, &Row);
		AeLabel(&Row, aBuf, 15.0f, CUI::ALIGN_LEFT);
	}
	else
	{
		str_format(aBuf, sizeof(aBuf), s_NumServers == 1 ? "%d partie trouvée" : "%d parties trouvées", s_NumServers);
		AeLabel(&Row, aBuf, 15.0f, CUI::ALIGN_RIGHT);
	}
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);

	View.HSplitBottom(44.0f, &View, &Bottom);
	View.HSplitBottom(10.0f, &View, 0);
	// a newer zip on the server PC
	if(AeOutdated())
	{
		View.HSplitTop(58.0f, &Row, &View);
		View.HSplitTop(8.0f, 0, &View);
		AeRenderOutdated(Row);
	}
	View.VSplitRight(View.w*0.36f, &List, &Detail);
	List.VSplitRight(10.0f, &List, 0);

	// address
	AePanel(&List);
	List.Margin(10.0f, &List);
	List.HSplitBottom(26.0f, &List, &Row);
	List.HSplitBottom(8.0f, &List, 0);
	static float s_AddressOffset = 0.0f;
	DoEditBoxOption(Config()->m_UiServerAddressLan, Config()->m_UiServerAddressLan, sizeof(Config()->m_UiServerAddressLan), &Row, "Adresse du serveur", 160.0f, &s_AddressOffset);

	int Selected = FindServer(Config()->m_UiServerAddressLan);
	bool Join = false;

	// keyboard
	if(s_NumServers && UI()->LastActiveItem() != Config()->m_UiServerAddressLan && (m_DownArrowPressed || m_UpArrowPressed))
	{
		Selected = Selected < 0 ? 0 : clamp(Selected+(m_DownArrowPressed ? 1 : -1), 0, s_NumServers-1);
		SetServerBrowserAddress(s_aServers[Selected].m_Info.m_aAddress);
	}

	// list
	if(!s_NumServers)
	{
		CUIRect Help;
		List.HMargin(max(0.0f, List.h/2-86.0f), &Help);
		// a tee waits
		Help.HSplitTop(66.0f, &Row, &Help);
		CTeeRenderInfo Info;
		AeOwnTee(&Info);
		Info.m_Size = 56.0f;
		const float Time = Client()->LocalTime();
		RenderTools()->RenderTee(CAnimState::GetIdle(), &Info, 0, direction(sinf(Time*1.2f)*0.7f), vec2(Row.x+Row.w/2, Row.y+Row.h/2-absolute(sinf(Time*3.0f))*6.0f));
		Help.HSplitTop(28.0f, &Row, &Help);
		AeLabel(&Row, "Aucune partie pour l'instant", 19.0f, CUI::ALIGN_CENTER);
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, 0.75f);
		Help.HSplitTop(20.0f, &Row, &Help);
		AeLabel(&Row, "Elle apparaîtra ici toute seule dès qu'un PC de la LAN la lance.", 13.0f, CUI::ALIGN_CENTER);
		Help.HSplitTop(20.0f, &Row, &Help);
		AeLabel(&Row, "Vérifie que ton câble est branché au même switch.", 13.0f, CUI::ALIGN_CENTER);
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
	}
	else
	{
		static CScrollRegion s_ScrollRegion;
		vec2 Offset(0, 0);
		CScrollRegionParams Params;
		Params.m_ScrollbarWidth = 14.0f;
		Params.m_ScrollSpeed = 10.0f;
		s_ScrollRegion.Begin(&List, &Offset, &Params);
		List.y += Offset.y;
		for(int i = 0; i < s_NumServers; i++)
		{
			const CServerInfo *pInfo = &s_aServers[i].m_Info;
			const void *pID = &s_aServers[i].m_ButtonID;
			CUIRect Card, Icon, Name, Line, Players;
			List.HSplitTop(58.0f, &Card, &List);
			CUIRect Area = Card;
			Area.h += 6.0f;
			s_ScrollRegion.AddRect(Area);
			List.HSplitTop(6.0f, 0, &List);
			if(i == Selected && (m_DownArrowPressed || m_UpArrowPressed))
				s_ScrollRegion.ScrollHere(CScrollRegion::SCROLLHERE_KEEP_IN_VIEW);
			if(s_ScrollRegion.IsRectClipped(Card))
				continue;

			if(UI()->DoButtonLogic(pID, &Card))
			{
				if(i == Selected && Input()->MouseDoubleClick())
					Join = true;
				Selected = i;
				SetServerBrowserAddress(pInfo->m_aAddress);
			}
			const bool Active = i == Selected;
			RenderTools()->DrawUIRect(&Card, Active ? AE_COLOR_ACCENT : UI()->HotItem() == pID ? vec4(0.24f, 0.38f, 0.58f, 0.95f) : AE_COLOR_BUTTON, CUI::CORNER_ALL, 8.0f);
			const vec4 Text = Active ? AE_COLOR_DARKTEXT : vec4(1.0f, 1.0f, 1.0f, 1.0f);
			TextRender()->TextColor(Text.r, Text.g, Text.b, 1.0f);
			if(Active)
				TextRender()->TextOutlineColor(1.0f, 1.0f, 1.0f, 0.2f);

			Card.VMargin(8.0f, &Card);
			Card.VSplitLeft(42.0f, &Icon, &Card);
			Icon.HMargin((Icon.h-Icon.w)/2, &Icon);
			DoGameIcon(pInfo->m_aGameType, &Icon);
			Card.VSplitLeft(8.0f, 0, &Card);
			Card.VSplitRight(96.0f, &Card, &Players);
			Card.HMargin(7.0f, &Card);
			Card.HSplitTop(25.0f, &Name, &Line);
			if(pInfo->m_Flags&IServerBrowser::FLAG_PASSWORD)
			{
				CUIRect Lock;
				Name.VSplitLeft(20.0f, &Lock, &Name);
				Lock.HMargin((Lock.h-18.0f)/2, &Lock);
				Lock.w = 18.0f;
				DoIcon(IMAGE_BROWSEICONS, Active ? SPRITE_BROWSE_LOCK_B : SPRITE_BROWSE_LOCK_A, &Lock);
			}
			AeLabel(&Name, pInfo->m_aName, 18.0f, CUI::ALIGN_LEFT);
			TextRender()->TextColor(Text.r, Text.g, Text.b, 0.8f);
			str_format(aBuf, sizeof(aBuf), "%s - carte %s", AeModeName(pInfo->m_aGameType), CAeMapName(pInfo->m_aMap).Get());
			AeLabel(&Line, aBuf, 13.0f, CUI::ALIGN_LEFT);

			Players.HMargin(7.0f, &Players);
			Players.HSplitTop(25.0f, &Name, &Line);
			TextRender()->TextColor(Text.r, Text.g, Text.b, 1.0f);
			str_format(aBuf, sizeof(aBuf), "%d / %d", pInfo->m_NumPlayers, pInfo->m_MaxPlayers);
			AeLabel(&Name, aBuf, 18.0f, CUI::ALIGN_RIGHT);
			TextRender()->TextColor(Text.r, Text.g, Text.b, 0.8f);
			str_format(aBuf, sizeof(aBuf), "%d ms", pInfo->m_Latency);
			AeLabel(&Line, aBuf, 13.0f, CUI::ALIGN_RIGHT);
			TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
			TextRender()->TextOutlineColor(0.0f, 0.0f, 0.0f, 0.3f);
		}
		s_ScrollRegion.End();
	}

	// details
	AePanel(&Detail);
	Detail.Margin(10.0f, &Detail);
	if(Selected >= 0 && Selected < s_NumServers)
	{
		const CServerInfo *pInfo = &s_aServers[Selected].m_Info;
		Detail.HSplitTop(min(Detail.w*0.52f, Detail.h*0.45f), &Row, &Detail);
		const CAePicture *pPicture = GetPicture(pInfo->m_aMap, Storage(), Graphics());
		AeMapPicture(&Row, pPicture->m_Texture, pPicture->m_Aspect);
		if(!pPicture->m_Valid)
			AeLabel(&Row, "Carte téléchargée à la connexion", 12.0f, CUI::ALIGN_CENTER);
		Detail.HSplitTop(6.0f, 0, &Detail);
		Detail.HSplitTop(24.0f, &Row, &Detail);
		AeLabel(&Row, CAeMapName(pInfo->m_aMap), 18.0f, CUI::ALIGN_LEFT);
		str_format(aBuf, sizeof(aBuf), "Joueurs : %d", pInfo->m_NumClients);
		AeTitle(&Detail, aBuf);
		Detail.HSplitTop(4.0f, 0, &Detail);
		if(!pInfo->m_NumClients)
		{
			Detail.HSplitTop(20.0f, &Row, 0);
			TextRender()->TextColor(1.0f, 1.0f, 1.0f, 0.75f);
			AeLabel(&Row, "Personne pour l'instant : sois le premier !", 13.0f, CUI::ALIGN_LEFT);
			TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
		}
		const int NumClients = clamp(pInfo->m_NumClients, 0, (int)MAX_CLIENTS);
		const float RowHeight = min(22.0f, Detail.h/max(1, NumClients));
		for(int i = 0; i < NumClients; i++)
		{
			const CServerInfo::CClient *pClient = &pInfo->m_aClients[i];
			Detail.HSplitTop(RowHeight, &Row, &Detail);
			Row.HSplitBottom(2.0f, &Row, 0);
			RenderTools()->DrawUIRect(&Row, AE_COLOR_FIELD, CUI::CORNER_ALL, 4.0f);
			Row.VMargin(6.0f, &Row);
			Row.VSplitRight(76.0f, &Row, &Label);
			AeLabel(&Row, pClient->m_aName, min(13.0f, RowHeight*0.7f), CUI::ALIGN_LEFT);
			if(pClient->m_PlayerType&CServerInfo::CClient::PLAYERFLAG_SPEC)
				str_copy(aBuf, "spectateur", sizeof(aBuf));
			else
				str_format(aBuf, sizeof(aBuf), "%d", pClient->m_Score);
			AeLabel(&Label, aBuf, min(13.0f, RowHeight*0.7f), CUI::ALIGN_RIGHT);
		}
	}
	else
	{
		AeTitle(&Detail, "Jouer entre amis");
		static const char *s_apSteps[4] = {
			"1. Un PC clique sur « Héberger une partie ».",
			"2. Il choisit le mode, la carte et les réglages.",
			"3. La partie apparaît ici, sur chaque PC.",
			"4. Chacun clique dessus, puis sur Rejoindre."};
		// the organizer keeps hosting to the server PC
		static const char *s_apServerPc[4] = {
			"1. L'organisateur lance les parties",
			"    depuis le PC serveur (Panneau LAN).",
			"2. Elles apparaissent ici toutes seules.",
			"3. Clique sur une partie, puis sur Rejoindre."};
		const char *const *ppSteps = m_AeHost.CanHost() ? s_apSteps : s_apServerPc;
		Detail.HSplitTop(4.0f, 0, &Detail);
		for(int i = 0; i < 4; i++)
		{
			Detail.HSplitTop(24.0f, &Row, &Detail);
			AeLabel(&Row, ppSteps[i], 14.0f, CUI::ALIGN_LEFT);
		}
	}

	// buttons
	static CButtonContainer s_BackButton, s_HostButton, s_RefreshButton, s_JoinButton;
	if(Offline)
	{
		Bottom.VSplitLeft(110.0f, &Button, &Bottom);
		Bottom.VSplitLeft(8.0f, 0, &Bottom);
		if(AeButton(&s_BackButton, Localize("Back"), &Button, AE_COLOR_BUTTON, 16.0f) || m_EscapePressed)
			SetMenuPage(PAGE_START);
		if(m_AeHost.CanHost())
		{
			Bottom.VSplitLeft(200.0f, &Button, &Bottom);
			Bottom.VSplitLeft(8.0f, 0, &Bottom);
			if(AeButton(&s_HostButton, "Héberger une partie", &Button, AE_COLOR_BUTTON, 16.0f))
				AeHostGame();
		}
	}
	Bottom.VSplitLeft(130.0f, &Button, &Bottom);
	if(AeButton(&s_RefreshButton, Localize("Refresh"), &Button, AE_COLOR_BUTTON, 16.0f) ||
		(Input()->KeyPress(KEY_R) && (Input()->KeyIsPressed(KEY_LCTRL) || Input()->KeyIsPressed(KEY_RCTRL))))
	{
		s_NumServers = 0;
		s_LastSearch = 0;
		s_Select = true;
	}
	Bottom.VSplitRight(View.w*0.36f, 0, &Button);
	const bool CanJoin = Config()->m_UiServerAddressLan[0] != 0;
	if((AeButton(&s_JoinButton, "Rejoindre", &Button, CanJoin ? AE_COLOR_ACCENT : AE_COLOR_BUTTON, 22.0f) || Join || m_EnterPressed) && CanJoin)
	{
		m_EnterPressed = false;
		Client()->Connect(Config()->m_UiServerAddressLan);
	}
}
