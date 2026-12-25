/* AnnoeuLan Edition - class selection */
#include <engine/graphics.h>
#include <engine/keys.h>
#include <engine/textrender.h>
#include <engine/shared/config.h>
#include <generated/protocol.h>
#include <generated/client_data.h>

#include <game/annoeulan.h>
#include <game/client/ae_theme.h>
#include <game/client/gameclient.h>
#include <game/client/render.h>
#include <game/client/ui.h>

#include "ae_classmenu.h"
#include "ae_tour.h"
#include "binds.h"
#include "chat.h"
#include "controls.h"
#include "menus.h"
#include "motd.h"

CAeClassMenu::CAeClassMenu()
{
	m_AutoOpened = false;
	m_KeepClass = false;
	m_Selected = -1;
	m_Active = false;
}

void CAeClassMenu::ConClassMenu(IConsole::IResult *pResult, void *pUserData)
{
	CAeClassMenu *pSelf = (CAeClassMenu *)pUserData;
	if(pSelf->m_Active)
		pSelf->m_Active = false;
	else
		pSelf->Open();
}

void CAeClassMenu::ConClass(IConsole::IResult *pResult, void *pUserData)
{
	int Class = AeFindClass(pResult->GetString(0));
	if(Class >= 0)
		((CAeClassMenu *)pUserData)->Select(Class);
}

void CAeClassMenu::OnConsoleInit()
{
	Console()->Register("class_menu", "", CFGFLAG_CLIENT, ConClassMenu, this, "Open the class selection");
	Console()->Register("class", "r[name]", CFGFLAG_CLIENT, ConClass, this, "Select a class: sniper, medecin, ingenieur, soutien, chimiste, assaut");
}

bool CAeClassMenu::Available() const
{
	return m_pClient->Client()->State() == IClient::STATE_ONLINE && m_pClient->m_Snap.m_AeActive && m_pClient->m_LocalClientID >= 0 &&
		m_pClient->m_aClients[m_pClient->m_LocalClientID].m_Team != TEAM_SPECTATORS;
}

// taken by the others in the team
bool CAeClassMenu::Full(int Class) const
{
	const CNetObj_AePlayer *pLocal = m_pClient->m_LocalClientID >= 0 ? m_pClient->m_Snap.m_apAePlayers[m_pClient->m_LocalClientID] : 0;
	return pLocal && pLocal->m_Flags&(AEPLAYERFLAG_FULL_SNIPER<<Class);
}

void CAeClassMenu::Open()
{
	if(!Available())
		return;
	m_Active = true;
	m_Selected = -1;
	m_OpenTime = Client()->LocalTime();
	mem_zero(m_aHover, sizeof(m_aHover));
	m_Mouse = vec2(UI()->Screen()->w/2, UI()->Screen()->h/2);
}

void CAeClassMenu::Select(int Class)
{
	if(!Available())
		return;

	CNetMsg_Cl_Command Msg;
	Msg.m_Name = "classe";
	Msg.m_Arguments = gs_aAeClasses[Class].m_pCommand;
	Client()->SendPackMsg(&Msg, MSGFLAG_VITAL);
	Config()->m_ClAeClass = Class;
	m_KeepClass = true;

	// take the new weapon in hand, this is the key of the class weapon
	const CNetObj_AePlayer *pLocal = m_pClient->m_Snap.m_apAePlayers[m_pClient->m_LocalClientID];
	if(pLocal && (pLocal->m_Flags&AEPLAYERFLAG_INSTANT || !(pLocal->m_Flags&AEPLAYERFLAG_CHOSEN)))
		m_pClient->m_pControls->m_InputData.m_WantedWeapon = WEAPON_SHOTGUN+1;
}

void CAeClassMenu::OnReset()
{
	m_Active = false;
	m_Selected = -1;
}

void CAeClassMenu::OnStateChange(int NewState, int OldState)
{
	// ask once per server, the class stays the same on the next maps
	if(NewState == IClient::STATE_OFFLINE)
		m_KeepClass = false;
	if(NewState != IClient::STATE_ONLINE)
	{
		m_AutoOpened = false;
		m_Active = false;
	}
}

void CAeClassMenu::OnRelease()
{
	m_Active = false;
}

bool CAeClassMenu::OnMouseMove(float x, float y)
{
	if(!m_Active)
		return false;

	UI()->ConvertMouseMove(&x, &y);
	m_Mouse.x = clamp(m_Mouse.x+x, 0.0f, UI()->Screen()->w);
	m_Mouse.y = clamp(m_Mouse.y+y, 0.0f, UI()->Screen()->h);
	return true;
}

bool CAeClassMenu::OnInput(IInput::CEvent Event)
{
	// releases always go on to the binds, otherwise keys would get stuck
	if(!m_Active || !(Event.m_Flags&IInput::FLAG_PRESS))
		return false;

	if(Event.m_Key == KEY_ESCAPE)
	{
		m_Active = false;
		return true;
	}
	const int Number = Event.m_Key >= KEY_KP_1 ? Event.m_Key-KEY_KP_1 : Event.m_Key-KEY_1;
	if(Number >= 0 && Number < NUM_AE_CLASSES)
	{
		if(Full(Number))
			return true;
		Select(Number);
		m_Active = false;
		return true;
	}
	if(Event.m_Key == KEY_MOUSE_1 || Event.m_Key == KEY_RETURN)
	{
		int Class = m_Selected;
		if(Class < 0 && Event.m_Key == KEY_RETURN)
			Class = clamp(Config()->m_ClAeClass, 0, NUM_AE_CLASSES-1);
		if(Class >= 0 && !Full(Class))
		{
			Select(Class);
			m_Active = false;
		}
		return true;
	}
	return Event.m_Key == KEY_MOUSE_2;
}

void CAeClassMenu::OnRender()
{
	// the ranking of a tournament comes first
	if(!Available() || m_pClient->m_pAeTour->ShowsPanel())
	{
		m_Active = false;
		return;
	}

	const CNetObj_AePlayer *pLocal = m_pClient->m_Snap.m_apAePlayers[m_pClient->m_LocalClientID];
	const bool Chosen = pLocal && pLocal->m_Flags&AEPLAYERFLAG_CHOSEN;

	// new players have to choose
	if(!m_AutoOpened && pLocal && !m_pClient->m_pMotd->IsActive() && !m_pClient->m_pMenus->IsActive())
	{
		m_AutoOpened = true;
		if(!Chosen && m_KeepClass)
			Select(clamp(Config()->m_ClAeClass, 0, NUM_AE_CLASSES-1));
		else if(!Chosen)
			Open();
	}
	if(!m_Active || m_pClient->m_pMenus->IsActive())
		return;

	CUIRect Screen = *UI()->Screen();
	Graphics()->MapScreen(Screen.x, Screen.y, Screen.w, Screen.h);
	Graphics()->BlendNormal();
	const float OpenTime = Client()->LocalTime()-m_OpenTime;
	RenderTools()->DrawUIRect(&Screen, vec4(0.0f, 0.02f, 0.06f, 0.45f*AeSmooth(OpenTime/0.2f)), 0, 0.0f);

	const float CardW = 200.0f, CardH = 178.0f, Space = 10.0f;
	const float TotalW = 3*CardW+2*Space;
	const float TotalH = 2*CardH+Space;
	const float Slide = 24.0f*(1.0f-AeSmooth(OpenTime/0.2f));
	CUIRect Box = {Screen.w/2-TotalW/2-14.0f, Screen.h/2-TotalH/2-54.0f+Slide, TotalW+28.0f, TotalH+94.0f};
	RenderTools()->DrawUIRect(&Box, vec4(0.05f, 0.11f, 0.20f, 0.92f), CUI::CORNER_ALL, 12.0f);

	CUIRect Label = {Box.x, Box.y+10.0f, Box.w, 30.0f};
	TextRender()->TextColor(AE_COLOR_ACCENT.r, AE_COLOR_ACCENT.g, AE_COLOR_ACCENT.b, 1.0f);
	UI()->DoLabel(&Label, "Choisis ta classe", 26.0f, CUI::ALIGN_CENTER);
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);

	m_Selected = -1;
	for(int i = 0; i < NUM_AE_CLASSES; i++)
	{
		const CAeClassInfo *pClass = &gs_aAeClasses[i];
		const vec4 Color(pClass->m_aColor[0], pClass->m_aColor[1], pClass->m_aColor[2], 1.0f);
		CUIRect Card = {Screen.w/2-TotalW/2+(i%3)*(CardW+Space), Box.y+50.0f+(i/3)*(CardH+Space), CardW, CardH};
		const bool Hover = m_Mouse.x >= Card.x && m_Mouse.x < Card.x+Card.w && m_Mouse.y >= Card.y && m_Mouse.y < Card.y+Card.h;
		const bool Current = Chosen ? pLocal->m_NextClass == i : Config()->m_ClAeClass == i;
		if(Hover)
			m_Selected = i;

		// the card under the cursor rises softly
		m_aHover[i] = clamp(m_aHover[i]+(Hover ? 1.0f : -1.0f)*Client()->RenderFrameTime()/0.12f, 0.0f, 1.0f);
		const float Lift = AeSmooth(m_aHover[i]);
		Card.y -= 3.0f*Lift;
		if((m_aHover[i] > 0.0f && !Full(i)) || Current)
		{
			CUIRect Frame = {Card.x-3.0f, Card.y-3.0f, Card.w+6.0f, Card.h+6.0f};
			RenderTools()->DrawUIRect(&Frame, Current ? mix(Color, AE_COLOR_ACCENT, Lift) : vec4(AE_COLOR_ACCENT.r, AE_COLOR_ACCENT.g, AE_COLOR_ACCENT.b, Lift), CUI::CORNER_ALL, 11.0f);
		}
		RenderTools()->DrawUIRect(&Card, vec4(0.94f, 0.94f, 0.92f, 1.0f), CUI::CORNER_ALL, 9.0f);
		CUIRect Head = {Card.x, Card.y, Card.w, 28.0f};
		RenderTools()->DrawUIRect(&Head, vec4(Color.r*0.62f, Color.g*0.62f, Color.b*0.62f, 1.0f), CUI::CORNER_T, 9.0f);

		Graphics()->TextureSet(g_pData->m_aImages[IMAGE_ANNOEULAN].m_Id);
		Graphics()->QuadsBegin();
		RenderTools()->SelectSprite(SPRITE_AE_BADGE_SNIPER+i);
		IGraphics::CQuadItem Badge(Card.x+4.0f, Card.y+3.0f, 22.0f, 22.0f);
		Graphics()->QuadsDrawTL(&Badge, 1);
		RenderTools()->SelectSprite(SPRITE_AE_TILE_SNIPER+i);
		const float Zoom = 1.0f+0.04f*Lift;
		IGraphics::CQuadItem Tile(Card.x+Card.w/2-53.0f*Zoom, Card.y+73.0f-40.0f*Zoom, 106.0f*Zoom, 80.0f*Zoom);
		Graphics()->QuadsDrawTL(&Tile, 1);
		Graphics()->QuadsEnd();

		CUIRect Text = {Card.x+32.0f, Card.y+3.0f, Card.w-60.0f, 22.0f};
		UI()->DoLabel(&Text, pClass->m_pName, 17.0f, CUI::ALIGN_LEFT);
		char aNumber[8];
		str_format(aNumber, sizeof(aNumber), "%d", i+1);
		// looks like a key
		CUIRect Key = {Card.x+Card.w-26.0f, Card.y+4.0f, 20.0f, 20.0f};
		RenderTools()->DrawUIRect(&Key, vec4(0.0f, 0.0f, 0.0f, 0.35f), CUI::CORNER_ALL, 4.0f);
		Key.y += 1.0f;
		UI()->DoLabel(&Key, aNumber, 14.0f, CUI::ALIGN_CENTER);

		TextRender()->TextColor(0.10f, 0.12f, 0.16f, 1.0f);
		TextRender()->TextOutlineColor(1.0f, 1.0f, 1.0f, 0.0f);
		Text.x = Card.x+4.0f; Text.w = Card.w-8.0f; Text.h = 18.0f;
		Text.y = Card.y+116.0f;
		UI()->DoLabel(&Text, pClass->m_pWeapon, 14.0f, CUI::ALIGN_CENTER);
		const char *apLines[2] = {pClass->m_pDescription1, pClass->m_pDescription2};
		for(int k = 0; k < 2; k++)
		{
			float FontSize = 10.0f;
			float Width = TextRender()->TextWidth(0, FontSize, apLines[k], -1, -1.0f);
			if(Width > Text.w-4.0f)
				FontSize *= (Text.w-4.0f)/Width;
			Text.y = Card.y+138.0f+k*14.0f;
			UI()->DoLabel(&Text, apLines[k], FontSize, CUI::ALIGN_CENTER);
		}
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
		TextRender()->TextOutlineColor(0.0f, 0.0f, 0.0f, 0.3f);
		if(Full(i))
		{
			RenderTools()->DrawUIRect(&Card, vec4(0.03f, 0.07f, 0.13f, 0.72f), CUI::CORNER_ALL, 9.0f);
			CUIRect Note = {Card.x+30.0f, Card.y+Card.h/2-24.0f, Card.w-60.0f, 48.0f};
			RenderTools()->DrawUIRect(&Note, vec4(0.05f, 0.11f, 0.20f, 0.95f), CUI::CORNER_ALL, 7.0f);
			CUIRect Line = {Note.x, Note.y+4.0f, Note.w, 22.0f};
			UI()->DoLabel(&Line, "Complet", 17.0f, CUI::ALIGN_CENTER);
			Line.y += 21.0f;
			UI()->DoLabel(&Line, "dans ton équipe", 11.0f, CUI::ALIGN_CENTER);
		}
	}

	// help
	char aKey[64], aBuf[256];
	m_pClient->m_pBinds->GetKey("class_menu", aKey, sizeof(aKey));
	Label.y = Box.y+Box.h-32.0f;
	Label.h = 24.0f;
	const char *pWhen = !Chosen ? "tu entres en jeu dès ton choix" :
		pLocal->m_Flags&AEPLAYERFLAG_INSTANT ? "changement immédiat" : "la nouvelle classe est active à ta prochaine réapparition";
	str_format(aBuf, sizeof(aBuf), "Clique ou touches 1 à 6 : %s (menu : %s)", pWhen, aKey);
	UI()->DoLabel(&Label, aBuf, 12.0f, CUI::ALIGN_CENTER);

	Graphics()->TextureSet(g_pData->m_aImages[IMAGE_CURSOR].m_Id);
	Graphics()->WrapClamp();
	Graphics()->QuadsBegin();
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	IGraphics::CQuadItem Cursor(m_Mouse.x, m_Mouse.y, 24.0f, 24.0f);
	Graphics()->QuadsDrawTL(&Cursor, 1);
	Graphics()->QuadsEnd();
	Graphics()->WrapNormal();
}
