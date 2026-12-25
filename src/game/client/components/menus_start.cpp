/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#include <engine/graphics.h>
#include <engine/keys.h>
#include <engine/textrender.h>

#include <engine/shared/ae_process.h>
#include <engine/shared/config.h>

#include <game/version.h>
#include <game/client/ae_theme.h>
#include <game/client/animstate.h>
#include <game/client/gameclient.h>
#include <game/client/render.h>
#include <game/client/ui.h>

#include <generated/client_data.h>

#include "menus.h"
#include "skins.h"

// the look of the player as chosen in the settings
void CMenus::AeOwnTee(CTeeRenderInfo *pInfo)
{
	char aaParts[NUM_SKINPARTS][24];
	char *apParts[NUM_SKINPARTS];
	int aUseColors[NUM_SKINPARTS];
	int aColors[NUM_SKINPARTS];
	for(int p = 0; p < NUM_SKINPARTS; p++)
	{
		str_copy(aaParts[p], CSkins::ms_apSkinVariables[p], sizeof(aaParts[p]));
		apParts[p] = aaParts[p];
		aUseColors[p] = *CSkins::ms_apUCCVariables[p];
		aColors[p] = *CSkins::ms_apColorVariables[p];
	}
	m_pClient->m_pSkins->ValidateSkinParts(apParts, aUseColors, aColors, 0);
	for(int p = 0; p < NUM_SKINPARTS; p++)
	{
		const CSkins::CSkinPart *pPart = m_pClient->m_pSkins->GetSkinPart(p, m_pClient->m_pSkins->FindSkinPart(p, apParts[p], false));
		pInfo->m_aTextures[p] = aUseColors[p] ? pPart->m_ColorTexture : pPart->m_OrgTexture;
		pInfo->m_aColors[p] = aUseColors[p] ? m_pClient->m_pSkins->GetColorV4(aColors[p], p == SKINPART_MARKING) : vec4(1.0f, 1.0f, 1.0f, 1.0f);
	}
}

// opens the server window in its own process
void CMenus::AeHostGame()
{
	static int64 s_LastStart = 0;
	const int64 Now = time_get();
	if(s_LastStart && Now < s_LastStart+3*time_freq())
		return;
	s_LastStart = Now;
	if(m_AeHost.Forbidden())
	{
		PopupMessage("Héberger une partie", CAeHostPolicy::ForbiddenText(), Localize("Ok"));
		return;
	}
	const char *pArg = "cl_ae_server_ui 1";
	if(!CAeProcess::Launch("teeworlds", &pArg, 1))
		PopupMessage("Héberger une partie", "La fenêtre du serveur ne s'ouvre pas. Lance teeworlds_srv.exe dans le dossier du jeu.", Localize("Ok"));
}

bool CMenus::AeOutdated() const
{
	return m_AeHost.PanelBuild() > AE_BUILD;
}

// the server PC offers a newer zip: tell the player where to get it
void CMenus::AeRenderOutdated(CUIRect Rect)
{
	CUIRect Icon, Line;
	RenderTools()->DrawUIRect(&Rect, vec4(0.95f, 0.62f, 0.15f, 0.9f), CUI::CORNER_ALL, 10.0f);
	Rect.Margin(10.0f, &Rect);
	Rect.VSplitLeft(30.0f, &Icon, &Rect);
	TextRender()->TextColor(AE_COLOR_DARKTEXT.r, AE_COLOR_DARKTEXT.g, AE_COLOR_DARKTEXT.b, 1.0f);
	TextRender()->TextOutlineColor(1.0f, 1.0f, 1.0f, 0.0f);
	AeLabel(&Icon, "!", 26.0f, CUI::ALIGN_CENTER);
	Rect.HSplitTop(Rect.h/2, &Line, &Rect);
	AeLabel(&Line, "Ta version est ancienne : télécharge la nouvelle", 14.0f, CUI::ALIGN_LEFT);
	char aBuf[128];
	str_format(aBuf, sizeof(aBuf), "sur le site de la LAN, %s", m_AeHost.PanelSite());
	AeLabel(&Rect, aBuf, 14.0f, CUI::ALIGN_LEFT);
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
	TextRender()->TextOutlineColor(0.0f, 0.0f, 0.0f, 0.3f);
}

int CMenus::AeImageButton(CButtonContainer *pBC, const char *pText, const CUIRect *pRect, const char *pImageName, vec4 Color, float Size)
{
	CUIRect Label = *pRect, Image;
	const CMenuImage *pImage = Config()->m_ClShowStartMenuImages ? FindMenuImage(pImageName) : 0;
	const int Result = AeButton(pBC, "", pRect, Color, Size);
	const float Fade = ButtonFade(pBC, 0.2f)/0.2f;
	if(pImage)
	{
		pRect->Margin(3.0f, &Image);
		Image.VSplitRight(Image.h*4.0f, 0, &Image);
		Label.w = Image.x-Label.x;
		Graphics()->TextureSet(pImage->m_OrgTexture);
		Graphics()->WrapClamp();
		Graphics()->QuadsBegin();
		const float Light = 0.82f+0.18f*Fade;
		Graphics()->SetColor(Light, Light, Light, 1.0f);
		IGraphics::CQuadItem Quad(Image.x, Image.y, Image.w, Image.h);
		Graphics()->QuadsDrawTL(&Quad, 1);
		Graphics()->QuadsEnd();
		Graphics()->WrapNormal();
	}
	Label.VMargin(8.0f, &Label);
	const bool Dark = AeIsBright(mix(Color, AE_COLOR_ACCENT, Fade));
	if(Dark)
	{
		TextRender()->TextColor(AE_COLOR_DARKTEXT.r, AE_COLOR_DARKTEXT.g, AE_COLOR_DARKTEXT.b, 1.0f);
		TextRender()->TextOutlineColor(1.0f, 1.0f, 1.0f, 0.2f);
	}
	AeLabel(&Label, pText, Size, CUI::ALIGN_CENTER);
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
	TextRender()->TextOutlineColor(0.0f, 0.0f, 0.0f, 0.3f);
	return Result;
}

void CMenus::RenderStartMenu(CUIRect MainView)
{
	const float Width = 400.0f, Space = 8.0f;
	CUIRect Column, Menu, Card, Button, Row;
	MainView.VMargin(MainView.w/2-Width/2, &Column);
	Column.HSplitTop(max(0.0f, Column.h/2-262.0f), 0, &Column);

	// logo
	Graphics()->TextureSet(g_pData->m_aImages[IMAGE_BANNER].m_Id);
	Graphics()->QuadsBegin();
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	IGraphics::CQuadItem Logo(Column.x, Column.y+3.0f*sinf(Client()->LocalTime()*1.3f), Width, Width/2);
	Graphics()->QuadsDrawTL(&Logo, 1);
	Graphics()->QuadsEnd();
	Column.HSplitTop(208.0f, 0, &Column);

	// on an AnnoeuLan LAN, only the server PC hosts, unless the organizer allows the players
	const bool Host = m_AeHost.CanHost();
	Column.HSplitTop(Host ? 222.0f : 222.0f-46.0f-Space, &Menu, &Column);
	AePanel(&Menu, 12.0f);
	Menu.Margin(12.0f, &Menu);

	int NewPage = -1;
	Menu.HSplitTop(56.0f, &Button, &Menu);
	static CButtonContainer s_PlayButton;
	if(AeImageButton(&s_PlayButton, Localize("Play"), &Button, "play_game", AE_COLOR_ACCENT, 26.0f) || m_EnterPressed || CheckHotKey(KEY_P))
		NewPage = Config()->m_UiBrowserPage;

	if(Host)
	{
		Menu.HSplitTop(Space, 0, &Menu);
		Menu.HSplitTop(46.0f, &Button, &Menu);
		static CButtonContainer s_HostButton;
		if(AeImageButton(&s_HostButton, "Héberger une partie", &Button, "local_server", AE_COLOR_BUTTON, 18.0f))
			AeHostGame();
	}

	Menu.HSplitTop(Space, 0, &Menu);
	Menu.HSplitTop(36.0f, &Row, &Menu);
#if defined(CONF_PLATFORM_WEB)
	// nothing can be kept on the PC of the player: no demos, no editor
	const float Third = Row.w;
#else
	const float Third = (Row.w-2*Space)/3;
#endif
	Row.VSplitLeft(Third, &Button, &Row);
	static CButtonContainer s_SettingsButton;
	if(AeButton(&s_SettingsButton, Localize("Settings"), &Button, AE_COLOR_BUTTON, 16.0f) || CheckHotKey(KEY_S))
		NewPage = PAGE_SETTINGS;

#if !defined(CONF_PLATFORM_WEB)
	Row.VSplitLeft(Space, 0, &Row);
	Row.VSplitLeft(Third, &Button, &Row);
	static CButtonContainer s_DemoButton;
	if(AeButton(&s_DemoButton, Localize("Demos"), &Button, AE_COLOR_BUTTON, 16.0f) || CheckHotKey(KEY_D))
	{
		NewPage = PAGE_DEMOS;
		DemolistPopulate();
		DemolistOnUpdate(false);
	}

	static bool EditorHotkeyWasPressed = true;
	static float EditorHotKeyChecktime = 0;
	Row.VSplitLeft(Space, 0, &Button);
	static CButtonContainer s_MapEditorButton;
	if(AeButton(&s_MapEditorButton, Localize("Editor"), &Button, AE_COLOR_BUTTON, 16.0f) || (!EditorHotkeyWasPressed && Client()->LocalTime() - EditorHotKeyChecktime < 0.1f && CheckHotKey(KEY_E)))
	{
		Config()->m_ClEditor = 1;
		Input()->MouseModeRelative();
		EditorHotkeyWasPressed = true;
	}
	if(!Input()->KeyIsPressed(KEY_E))
	{
		EditorHotkeyWasPressed = false;
		EditorHotKeyChecktime = Client()->LocalTime();
	}
#endif

	Menu.HSplitTop(Space, 0, &Menu);
	static CButtonContainer s_QuitButton;
	if(AeButton(&s_QuitButton, Localize("Quit"), &Menu, AE_COLOR_BUTTON, 16.0f) || m_EscapePressed || CheckHotKey(KEY_Q))
		m_Popup = POPUP_QUIT;

	// who is playing?
	Column.HSplitTop(10.0f, 0, &Column);
	Column.HSplitTop(62.0f, &Card, 0);
	AePanel(&Card, 12.0f);
	Card.VSplitLeft(72.0f, &Button, &Card);
	CTeeRenderInfo Info;
	AeOwnTee(&Info);
	Info.m_Size = 48.0f;
	const vec2 TeePos(Button.x+Button.w/2+2.0f, Button.y+Button.h/2+2.0f);
	// it looks at the cursor
	const vec2 Look = vec2(UI()->MouseX(), UI()->MouseY())-TeePos;
	RenderTools()->RenderTee(CAnimState::GetIdle(), &Info, 0, length(Look) > 1.0f ? normalize(Look) : vec2(1.0f, 0.0f), TeePos);
	Card.VSplitRight(136.0f, &Card, &Button);
	Button.Margin(12.0f, &Button);
	Card.HMargin(10.0f, &Card);
	Card.HSplitTop(16.0f, &Row, &Card);
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, 0.65f);
	AeLabel(&Row, "Tu joues avec le pseudo", 11.0f, CUI::ALIGN_LEFT);
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
	AeLabel(&Card, Config()->m_PlayerName, 18.0f, CUI::ALIGN_LEFT);
	static CButtonContainer s_ProfileButton;
	if(AeButton(&s_ProfileButton, "Modifier", &Button, AE_COLOR_BUTTON, 15.0f))
	{
		Config()->m_UiSettingsPage = SETTINGS_PLAYER;
		NewPage = PAGE_SETTINGS;
	}

	// a newer zip on the server PC
	if(AeOutdated())
	{
		Column.HSplitTop(72.0f, 0, &Column);
		Column.HSplitTop(58.0f, &Card, 0);
		AeRenderOutdated(Card);
	}

	// version
	CUIRect Version;
	MainView.HSplitBottom(26.0f, 0, &Version);
	Version.VMargin(16.0f, &Version);
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, 0.6f);
	char aVersion[64];
	str_format(aVersion, sizeof(aVersion), "AnnoeuLan Edition %d - Teeworlds %s", AE_BUILD, GAME_RELEASE_VERSION);
	UI()->DoLabel(&Version, aVersion, 12.0f, CUI::ALIGN_RIGHT);
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);

	if(NewPage != -1)
		SetMenuPage(NewPage);
}
