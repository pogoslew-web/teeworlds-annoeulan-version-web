/* AnnoeuLan Edition - the tournament in the game: next match, ranking and podium */
#include <base/math.h>
#include <engine/graphics.h>
#include <engine/textrender.h>
#include <engine/shared/config.h>

#include <generated/client_data.h>
#include <generated/protocol.h>

#include <game/client/ae_theme.h>
#include <game/client/animstate.h>
#include <game/client/gameclient.h>
#include <game/client/render.h>

#include "ae_classmenu.h"
#include "ae_tour.h"
#include "menus.h"
#include "motd.h"
#include "scoreboard.h"
#include "sounds.h"
#include "stats.h"

void CAeTour::Clear()
{
	m_Kind = KIND_NONE;
	m_Side = -1;
	m_Teams = false;
	m_NumRows = m_Received = 0;
	m_aTitle[0] = m_aText[0] = m_aaSides[0][0] = m_aaSides[1][0] = 0;
	m_Start = 0.0f;
	m_aNotice[0] = m_aNoticeTitle[0] = 0;
	m_NoticeStart = 0.0f;
}

bool CAeTour::ShowsPanel() const
{
	return m_Kind >= KIND_RANKING && m_Received == m_NumRows;
}

void CAeTour::OnMessage(int MsgType, void *pRawMsg)
{
	if(MsgType == NETMSGTYPE_SV_AETOUR)
	{
		const CNetMsg_Sv_AeTour *pMsg = (const CNetMsg_Sv_AeTour *)pRawMsg;
		if(pMsg->m_Kind == KIND_NOTICE)
		{
			str_copy(m_aNoticeTitle, pMsg->m_pTitle, sizeof(m_aNoticeTitle));
			str_copy(m_aNotice, pMsg->m_pText, sizeof(m_aNotice));
			m_NoticeStart = Client()->LocalTime();
			m_pClient->m_pSounds->Enqueue(CSounds::CHN_GLOBAL, SOUND_AE_AWARD);
			return;
		}
		if(pMsg->m_Kind != m_Kind)
		{
			m_Start = Client()->LocalTime();
			// also for those who have to play now
			if(pMsg->m_Kind >= KIND_RANKING || (pMsg->m_Kind == KIND_MATCH && pMsg->m_Side >= 0))
				m_pClient->m_pSounds->Enqueue(CSounds::CHN_GLOBAL, SOUND_AE_AWARD);
		}
		m_Kind = pMsg->m_Kind;
		m_Side = pMsg->m_Side;
		m_Teams = pMsg->m_Teams;
		m_NumRows = pMsg->m_NumRows;
		m_Received = 0;
		str_copy(m_aTitle, pMsg->m_pTitle, sizeof(m_aTitle));
		str_copy(m_aText, pMsg->m_pText, sizeof(m_aText));
		str_copy(m_aaSides[0], pMsg->m_pRed, sizeof(m_aaSides[0]));
		str_copy(m_aaSides[1], pMsg->m_pBlue, sizeof(m_aaSides[1]));
	}
	else if(MsgType == NETMSGTYPE_SV_AETOURROW)
	{
		// they come one after the other
		const CNetMsg_Sv_AeTourRow *pMsg = (const CNetMsg_Sv_AeTourRow *)pRawMsg;
		if(pMsg->m_Index != m_Received || m_Received >= m_NumRows)
			return;
		CRow *pRow = &m_aRows[m_Received++];
		pRow->m_Rank = pMsg->m_Rank;
		pRow->m_ClientID = pMsg->m_ClientID;
		pRow->m_Team = pMsg->m_Team;
		pRow->m_Own = pMsg->m_Own;
		pRow->m_Points = pMsg->m_Points;
		pRow->m_Gain = pMsg->m_Gain;
		str_copy(pRow->m_aName, pMsg->m_pName, sizeof(pRow->m_aName));
	}
}

// one line which gets smaller until it fits
void CAeTour::Text(const CUIRect *pRect, const char *pText, float Size, int Align, float Alpha, bool Dark)
{
	float Width = TextRender()->TextWidth(0, Size, pText, -1, -1.0f);
	if(Width > pRect->w && Width > 0.0f)
	{
		Size *= pRect->w/Width;
		Width = pRect->w;
	}
	if(Dark)
	{
		TextRender()->TextColor(AE_COLOR_DARKTEXT.r, AE_COLOR_DARKTEXT.g, AE_COLOR_DARKTEXT.b, Alpha);
		TextRender()->TextOutlineColor(1.0f, 1.0f, 1.0f, 0.2f*Alpha);
	}
	else
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, Alpha);
	const float x = Align < 0 ? pRect->x : Align > 0 ? pRect->x+pRect->w-Width : pRect->x+(pRect->w-Width)/2;
	TextRender()->Text(0, x, pRect->y+(pRect->h-Size*1.35f)/2, Size, pText, -1.0f);
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
	TextRender()->TextOutlineColor(0.0f, 0.0f, 0.0f, 0.3f);
}

void CAeTour::Tee(int ClientID, float x, float y, float Size)
{
	if(ClientID < 0 || !m_pClient->m_aClients[ClientID].m_Active)
		return;
	CTeeRenderInfo Info = m_pClient->m_aClients[ClientID].m_RenderInfo;
	Info.m_Size = Size;
	RenderTools()->RenderTee(CAnimState::GetIdle(), &Info, EMOTE_HAPPY, vec2(1.0f, 0.0f), vec2(x, y));
	Graphics()->BlendNormal();
}

// before the match: who plays against whom
void CAeTour::RenderMatch()
{
	const CUIRect Screen = *UI()->Screen();
	const float t = AeSmooth((Client()->LocalTime()-m_Start)/0.35f);
	const bool Versus = m_aaSides[0][0] && m_aaSides[1][0];
	CUIRect Box = {Screen.w/2-170.0f, 34.0f-(1.0f-t)*90.0f, 340.0f, 62.0f}, Title, Row, Left, Middle, Right;
	Graphics()->BlendNormal();
	RenderTools()->DrawUIRect(&Box, vec4(0.05f, 0.11f, 0.20f, 0.90f), CUI::CORNER_ALL, 8.0f);
	Box.HSplitTop(17.0f, &Title, &Box);
	RenderTools()->DrawUIRect(&Title, AE_COLOR_ACCENT, CUI::CORNER_T, 8.0f);
	Text(&Title, m_aTitle, 11.0f, 0, 1.0f, true);
	Box.HSplitTop(27.0f, &Row, &Box);
	Row.VMargin(8.0f, &Row);
	Row.HSplitTop(4.0f, 0, &Row);
	if(Versus)
	{
		Row.VSplitLeft(Row.w/2-26.0f, &Left, &Middle);
		Middle.VSplitLeft(52.0f, &Middle, &Right);
		RenderTools()->DrawUIRect(&Left, vec4(0.80f, 0.15f, 0.15f, 0.75f), CUI::CORNER_ALL, 5.0f);
		RenderTools()->DrawUIRect(&Right, vec4(0.15f, 0.30f, 0.90f, 0.75f), CUI::CORNER_ALL, 5.0f);
		Left.VMargin(5.0f, &Left);
		Right.VMargin(5.0f, &Right);
		Text(&Left, m_aaSides[0], 14.0f, 0);
		Text(&Middle, "contre", 10.0f, 0, 0.7f);
		Text(&Right, m_aaSides[1], 14.0f, 0);
	}
	else
		Text(&Row, m_aText, 15.0f, 0);
	char aBuf[128];
	if(m_Side < 0)
		str_copy(aBuf, "Tu regardes ce match", sizeof(aBuf));
	else if(Versus)
		str_format(aBuf, sizeof(aBuf), "Tu joues avec %s", m_aaSides[m_Side]);
	else
		str_copy(aBuf, "Marque le plus de points", sizeof(aBuf));
	Text(&Box, aBuf, 10.0f, 0, 0.85f);
}

void CAeTour::RenderNotice()
{
	const float Time = Client()->LocalTime()-m_NoticeStart;
	const float t = min(AeSmooth(Time/0.35f), AeSmooth((NOTICE_TIME-Time)/0.35f));
	const CUIRect Screen = *UI()->Screen();
	Graphics()->MapScreen(Screen.x, Screen.y, Screen.w, Screen.h);
	Graphics()->BlendNormal();
	CUIRect Box = {Screen.w/2-190.0f, 34.0f-(1.0f-t)*90.0f, 380.0f, 48.0f}, Title;
	RenderTools()->DrawUIRect(&Box, vec4(0.05f, 0.11f, 0.20f, 0.92f), CUI::CORNER_ALL, 8.0f);
	Box.HSplitTop(20.0f, &Title, &Box);
	RenderTools()->DrawUIRect(&Title, AE_COLOR_ACCENT, CUI::CORNER_T, 8.0f);
	Text(&Title, m_aNoticeTitle, 13.0f, 0, 1.0f, true);
	Box.VMargin(8.0f, &Box);
	Text(&Box, m_aNotice, 13.0f, 0);
}

void CAeTour::RenderRow(const CRow *pRow, const CUIRect *pRect)
{
	CUIRect Row = *pRect, Label, TeeBox;
	const float h = Row.h;
	const bool Team = pRow->m_Team >= 0;
	Graphics()->BlendNormal();
	RenderTools()->DrawUIRect(&Row, Team ? AeTeamColor(pRow->m_Team, 0.45f) : pRow->m_Own ? vec4(AE_COLOR_ACCENT.r, AE_COLOR_ACCENT.g, AE_COLOR_ACCENT.b, 0.35f) : AE_COLOR_FIELD, CUI::CORNER_ALL, 5.0f);
	if(Team && pRow->m_Own)
	{
		CUIRect Bar = {Row.x, Row.y+3.0f, 4.0f, Row.h-6.0f};
		RenderTools()->DrawUIRect(&Bar, AE_COLOR_ACCENT, CUI::CORNER_ALL, 2.0f);
	}
	const float Size = min(17.0f, h*0.62f);
	char aBuf[32];
	Row.VSplitLeft(34.0f, &Label, &Row);
	str_format(aBuf, sizeof(aBuf), "%d.", pRow->m_Rank);
	Text(&Label, aBuf, Size, 0);
	Row.VSplitLeft(h+4.0f, &TeeBox, &Row);
	Tee(pRow->m_ClientID, TeeBox.x+TeeBox.w/2-2.0f, TeeBox.y+h/2+1.0f, h*0.85f);
	Row.VSplitRight(10.0f, &Row, 0);
	Row.VSplitRight(64.0f, &Row, &Label);
	str_format(aBuf, sizeof(aBuf), "%d pts", pRow->m_Points);
	Text(&Label, aBuf, Size, 1);
	Row.VSplitRight(38.0f, &Row, &Label);
	if(pRow->m_Gain)
	{
		str_format(aBuf, sizeof(aBuf), "+%d", pRow->m_Gain);
		Text(&Label, aBuf, Size*0.8f, 1, 0.65f);
	}
	Text(&Row, pRow->m_aName, Size, -1);
}

void CAeTour::RenderRanking()
{
	const CUIRect Screen = *UI()->Screen();
	const float Time = Client()->LocalTime()-m_Start;
	const float t = AeSmooth(Time/0.3f);
	const float Space = 3.0f;
	const int Num = max(1, m_NumRows);
	const float Height = min(m_NumRows <= 4 ? 40.0f : 28.0f, (Screen.h-210.0f)/Num-Space);
	const float w = 460.0f, h = 30.0f+10.0f+Num*(Height+Space)+(m_aText[0] ? 30.0f : 6.0f);
	CUIRect Box = {Screen.w/2-w/2, max(50.0f, Screen.h/2-h/2-20.0f)+(1.0f-t)*30.0f, w, h}, Title, Row;
	Graphics()->BlendNormal();
	RenderTools()->DrawUIRect(&Box, vec4(0.05f, 0.11f, 0.20f, 0.92f), CUI::CORNER_ALL, 10.0f);
	Box.HSplitTop(30.0f, &Title, &Box);
	RenderTools()->DrawUIRect(&Title, AE_COLOR_ACCENT, CUI::CORNER_T, 10.0f);
	Text(&Title, m_aTitle, 18.0f, 0, 1.0f, true);
	Box.HSplitTop(8.0f, 0, &Box);
	Box.VMargin(8.0f, &Box);
	for(int i = 0; i < m_NumRows; i++)
	{
		Box.HSplitTop(Height, &Row, &Box);
		Box.HSplitTop(Space, 0, &Box);
		// they come in one after the other
		const float a = AeSmooth((Time-0.15f-i*0.05f)/0.25f);
		if(a <= 0.0f)
			break;
		Row.x -= (1.0f-a)*20.0f;
		RenderRow(&m_aRows[i], &Row);
	}
	if(m_aText[0])
	{
		CUIRect Bottom = {Box.x, Title.y+h-28.0f, w-16.0f, 24.0f};
		Text(&Bottom, m_aText, 13.0f, 0, 0.85f);
	}
}

void CAeTour::RenderPodium()
{
	static const vec4 s_aColors[3] = {vec4(1.0f, 0.78f, 0.13f, 1.0f), vec4(0.78f, 0.82f, 0.88f, 1.0f), vec4(0.80f, 0.52f, 0.28f, 1.0f)};
	static const float s_aHeights[3] = {104.0f, 74.0f, 50.0f};
	static const int s_aPlaces[3] = {1, 0, 2};
	const CUIRect Screen = *UI()->Screen();
	const float Time = Client()->LocalTime()-m_Start;
	const float t = AeSmooth(Time/0.3f);
	const int Rest = max(0, m_NumRows-3), RestRows = (Rest+1)/2;
	const float RowHeight = 22.0f;
	const float w = 560.0f, h = 34.0f+212.0f+(m_aText[0] ? 28.0f : 8.0f)+(RestRows ? RestRows*(RowHeight+3.0f)+6.0f : 0.0f);
	CUIRect Box = {Screen.w/2-w/2, max(20.0f, Screen.h/2-h/2)+(1.0f-t)*30.0f, w, h}, Title, Stage, Label;
	Graphics()->BlendNormal();
	RenderTools()->DrawUIRect(&Box, vec4(0.05f, 0.11f, 0.20f, 0.92f), CUI::CORNER_ALL, 10.0f);
	Box.HSplitTop(34.0f, &Title, &Box);
	RenderTools()->DrawUIRect(&Title, AE_COLOR_ACCENT, CUI::CORNER_T, 10.0f);
	Text(&Title, m_aTitle, 20.0f, 0, 1.0f, true);
	Box.HSplitTop(212.0f, &Stage, &Box);
	Box.VMargin(10.0f, &Box);

	const float cw = 150.0f;
	for(int i = 0; i < min(3, m_NumRows); i++)
	{
		// the third one first, the winner last
		const float a = AeSmooth((Time-0.3f-(min(3, m_NumRows)-1-i)*0.6f)/0.4f);
		if(a <= 0.0f)
			continue;
		const CRow *pRow = &m_aRows[i];
		const int Place = clamp(pRow->m_Rank-1, 0, 2);
		const float x = Screen.w/2-(3*cw+20.0f)/2+s_aPlaces[i]*(cw+10.0f), Bottom = Stage.y+Stage.h;
		const float bh = s_aHeights[Place]*a;
		CUIRect Block = {x, Bottom-bh, cw, bh};
		Graphics()->BlendNormal();
		RenderTools()->DrawUIRect(&Block, s_aColors[Place], CUI::CORNER_T, min(8.0f, bh/2));
		if(a >= 1.0f)
		{
			char aBuf[32];
			CUIRect Number = {x, Block.y+3.0f, cw, 28.0f}, Points = {x, Block.y+29.0f, cw, 16.0f};
			str_format(aBuf, sizeof(aBuf), "%d", pRow->m_Rank);
			Text(&Number, aBuf, 24.0f, 0, 1.0f, true);
			str_format(aBuf, sizeof(aBuf), absolute(pRow->m_Points) < 2 ? "%d point" : "%d points", pRow->m_Points);
			Text(&Points, aBuf, 12.0f, 0, 1.0f, true);
		}
		// the winner jumps
		const float Jump = Place == 0 && a >= 1.0f ? absolute(sinf(Time*4.0f))*8.0f : 0.0f;
		Tee(pRow->m_ClientID, x+cw/2, Block.y-22.0f-Jump, 50.0f);
		CUIRect Name = {x+4.0f, Block.y-(pRow->m_ClientID >= 0 ? 78.0f : 26.0f), cw-8.0f, 20.0f};
		if(pRow->m_Team >= 0)
			RenderTools()->DrawUIRect(&Name, AeTeamColor(pRow->m_Team, 0.55f), CUI::CORNER_ALL, 5.0f);
		Text(&Name, pRow->m_aName, 15.0f, 0);
	}
	Box.HSplitTop(m_aText[0] ? 28.0f : 8.0f, &Label, &Box);
	if(m_aText[0])
		Text(&Label, m_aText, 14.0f, 0, 0.9f);
	const float rw = (Box.w-6.0f)/2;
	for(int i = 0; i < Rest; i++)
	{
		const CUIRect Row = {Box.x+(i%2)*(rw+6.0f), Box.y+(i/2)*(RowHeight+3.0f), rw, RowHeight};
		CRow Line = m_aRows[3+i];
		Line.m_Gain = 0;
		RenderRow(&Line, &Row);
	}
}

bool CAeTour::ShowsBanner() const
{
	if(m_Kind != KIND_MATCH || !m_pClient->m_Snap.m_pGameData)
		return false;
	const int Flags = m_pClient->m_Snap.m_pGameData->m_GameStateFlags;
	if(m_pClient->m_pAeClassMenu->IsActive() || m_pClient->m_pScoreboard->IsActive() || m_pClient->m_pMotd->IsActive())
		return false;
	// the countdown is also used at the end of a pause
	return Flags&GAMESTATEFLAG_WARMUP || (Flags&GAMESTATEFLAG_STARTCOUNTDOWN && Client()->GameTick() <= m_pClient->m_Snap.m_pGameData->m_GameStartTick+Client()->GameTickSpeed());
}

void CAeTour::OnRender()
{
	if(m_aNotice[0])
	{
		if(Client()->LocalTime() > m_NoticeStart+NOTICE_TIME || m_Kind >= KIND_RANKING)
			m_aNotice[0] = 0;
		else if(!m_pClient->m_pMenus->IsActive() && !m_pClient->m_pStats->IsActive() && !m_pClient->m_pScoreboard->IsActive() && !ShowsBanner())
			RenderNotice();
	}
	if(m_Kind == KIND_NONE || m_Received != m_NumRows || !m_pClient->m_Snap.m_pGameData || m_pClient->m_pMenus->IsActive() || m_pClient->m_pStats->IsActive())
		return;
	const bool Match = m_Kind == KIND_MATCH;
	// the score board can still be opened with its key
	if(Match ? !ShowsBanner() : m_pClient->m_pScoreboard->IsKeyActive())
		return;

	const CUIRect Screen = *UI()->Screen();
	Graphics()->MapScreen(Screen.x, Screen.y, Screen.w, Screen.h);
	if(Match)
		RenderMatch();
	else if(m_Kind == KIND_RANKING)
		RenderRanking();
	else
		RenderPodium();
}
