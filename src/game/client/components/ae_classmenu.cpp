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
#include "ae_effects.h"
#include "ae_tour.h"
#include "binds.h"
#include "chat.h"
#include "controls.h"
#include "menus.h"
#include "motd.h"

#if defined(CONF_PLATFORM_WEB)
	#include <emscripten.h>
#endif

CAeClassMenu::CAeClassMenu()
{
	m_AutoOpened = false;
	m_KeepClass = false;
	m_Selected = -1;
	m_Active = false;
	m_aKey[0] = 0;
	m_aKeyShown[0] = 0;
	m_KeyTime = -1.0f;
	m_KeyHover = false;
	m_KeyWait = false;
	m_aKeyNote[0] = 0;
}

// the binds can also change in the settings
void CAeClassMenu::UpdateKey()
{
	m_KeyTime = Client()->LocalTime();
	char aKey[64];
	aKey[0] = 0;
	int KeyID, Modifier;
	m_pClient->m_pBinds->GetKeyID("class_menu", KeyID, Modifier);
	if(KeyID < KEY_LAST)
		m_pClient->m_pBinds->GetKey("class_menu", aKey, sizeof(aKey), KeyID, Modifier);
	if(str_comp(aKey, m_aKey) == 0)
		return;
	str_copy(m_aKey, aKey, sizeof(m_aKey));
	str_copy(m_aKeyShown, aKey, sizeof(m_aKeyShown));
	if(aKey[0] >= 'a' && aKey[0] <= 'z' && !aKey[1])
		m_aKeyShown[0] += 'A'-'a';
#if defined(CONF_PLATFORM_WEB)
	EM_ASM({ if(Module.aeClassKey) Module.aeClassKey(UTF8ToString($0)); }, m_aKey); // the page remembers it
#endif
}

bool CAeClassMenu::SetKey(int Key)
{
	CBinds *pBinds = m_pClient->m_pBinds;
	const char *pOld = pBinds->Get(Key, CBinds::MODIFIER_NONE);
	// keys which this menu or the browser needs
	if((Key >= KEY_1 && Key < KEY_1+NUM_AE_CLASSES) || Key == KEY_RETURN || Key == KEY_MOUSE_1 || Key == KEY_F5 || Key == KEY_F11 || Key == KEY_F12)
	{
		str_format(m_aKeyNote, sizeof(m_aKeyNote), "La touche %s ne peut pas servir ici : choisis-en une autre", Input()->KeyName(Key));
		return false;
	}
	if(pOld[0] && str_comp(pOld, "class_menu") != 0)
	{
		str_format(m_aKeyNote, sizeof(m_aKeyNote), "La touche %s sert déjà à autre chose : choisis-en une autre", Input()->KeyName(Key));
		return false;
	}
	for(int i = 0; i < KEY_LAST; i++)
		for(int m = 0; m < CBinds::MODIFIER_COUNT; m++)
			if(str_comp(pBinds->Get(i, m), "class_menu") == 0)
				pBinds->Bind(i, m, "");
	pBinds->Bind(Key, CBinds::MODIFIER_NONE, "class_menu");
	UpdateKey();
	return true;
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
	m_KeyWait = false;
	m_KeyHover = false;
	m_aKeyNote[0] = 0;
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

	if(m_KeyWait)
	{
		if(Event.m_Key == KEY_ESCAPE || SetKey(Event.m_Key))
		{
			m_KeyWait = false;
			m_aKeyNote[0] = 0;
		}
		return true;
	}
	if(Event.m_Key == KEY_MOUSE_1 && m_KeyHover)
	{
		m_KeyWait = true;
		m_aKeyNote[0] = 0;
		return true;
	}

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

static float Fraction(float v) { return v-floorf(v); }
static float Noise(int i) { return Fraction(sinf(i*12.9898f)*43758.547f); } // always the same for the same number

// The weapon in high resolution with light and moving effects. Everything comes from the time,
// one texture and one batch: nothing has to be stored or loaded. Scale: units per pixel of the picture
void CAeClassMenu::RenderWeapon(int Class, vec2 Center, float Scale, float Time, float Lift)
{
	static const float s_aTilt[NUM_AE_CLASSES] = {-0.27f, -0.10f, 0.0f, -0.12f, -0.09f, -0.10f};
	static const vec3 s_aGlow[NUM_AE_CLASSES] = {vec3(1.0f, 0.22f, 0.20f), vec3(0.15f, 0.95f, 0.55f), vec3(1.0f, 0.52f, 0.12f),
		vec3(1.0f, 0.72f, 0.12f), vec3(0.45f, 1.0f, 0.12f), vec3(0.22f, 0.60f, 1.0f)};
	const vec3 Color = s_aGlow[Class];
	const float Power = 0.75f+0.45f*Lift;
	const float Angle = s_aTilt[Class]+0.025f*sinf(Time*1.3f+Class)+0.03f*Lift*sinf(Time*5.0f);
	const vec2 Along = direction(Angle), Down(-Along.y, Along.x);
	const float Bob = 3.0f*sinf(Time*1.7f+Class*0.9f);

	Graphics()->TextureSet(g_pData->m_aImages[IMAGE_ANNOEULAN].m_Id);
	Graphics()->QuadsBegin();

	// light behind the weapon: two layers of rays turn against each other
	for(int k = 0; k < 2; k++)
	{
		const float a = (k ? 0.20f : 0.30f)*Power;
		RenderTools()->SelectSprite(SPRITE_AE_RAYS);
		Graphics()->QuadsSetRotation(k ? -Time*0.17f+Class : Time*0.12f+Class);
		Graphics()->SetColor(Color.r*a, Color.g*a, Color.b*a, a*AE_LIGHT_ALPHA);
		IGraphics::CQuadItem Rays(Center.x, Center.y, k ? 190.0f : 300.0f, k ? 190.0f : 300.0f);
		Graphics()->QuadsDraw(&Rays, 1);
	}
	Graphics()->QuadsSetRotation(0);
	RenderTools()->SelectSprite(SPRITE_AE_GLOW);
	{
		const float a = (0.50f+0.05f*sinf(Time*2.2f+Class))*Power;
		Graphics()->SetColor(Color.r*a, Color.g*a, Color.b*a, a*AE_LIGHT_ALPHA);
		IGraphics::CQuadItem Back(Center.x, Center.y, 250.0f, 176.0f);
		Graphics()->QuadsDraw(&Back, 1);
	}

	// platform of light
	const float FloorY = Center.y+63.0f;
	RenderTools()->SelectSprite(SPRITE_AE_SHADOW);
	Graphics()->SetColor(0.0f, 0.0f, 0.0f, 0.55f);
	IGraphics::CQuadItem Shadow(Center.x, FloorY, 178.0f-Bob*3.0f, 26.0f);
	Graphics()->QuadsDraw(&Shadow, 1);
	RenderTools()->SelectSprite(SPRITE_AE_RING);
	for(int k = 0; k < 2; k++)
	{
		const float t = k ? Fraction(Time*0.45f+Class*0.17f) : 0.0f;
		const float a = (k ? (1.0f-t)*0.7f : 0.55f)*Power;
		Graphics()->SetColor(Color.r*a, Color.g*a, Color.b*a, a*AE_LIGHT_ALPHA);
		IGraphics::CQuadItem Ring(Center.x, FloorY, 176.0f+44.0f*t, 27.0f+8.0f*t);
		Graphics()->QuadsDraw(&Ring, 1);
	}

	const vec2 Weapon = Center+vec2(0, Bob-2.0f*Lift);
	const vec2 Muzzle = Weapon+(Along*(Class == AE_CLASS_ENGINEER ? 228.0f : 300.0f)+Down*(Class == AE_CLASS_CHEMIST ? 41.0f : Class == AE_CLASS_ASSAULT ? -11.0f : -52.0f))*Scale;

	// what the weapon does, behind it
	if(Class == AE_CLASS_ASSAULT)
	{
		RenderTools()->SelectSprite(SPRITE_AE_WAVE);
		Graphics()->QuadsSetRotation(Angle);
		for(int i = 0; i < 3; i++)
		{
			const float t = Fraction(Time*0.8f+i/3.0f);
			const float a = sinf(t*pi)*0.85f*Power;
			const vec2 p = Muzzle+Along*(-16.0f+34.0f*t);
			const float Size = 64.0f+42.0f*t;
			Graphics()->SetColor(a, a, a, 0.4f*a);
			IGraphics::CQuadItem Wave(p.x, p.y, Size*0.5f, Size);
			Graphics()->QuadsDraw(&Wave, 1);
		}
		Graphics()->QuadsSetRotation(0);
	}
	else if(Class == AE_CLASS_SNIPER)
	{
		// laser of the scope
		const float a = (0.40f+0.10f*sinf(Time*21.0f))*Power;
		const vec2 p = Weapon+(Along*50.0f-Down*59.0f)*Scale+Along*150.0f;
		RenderTools()->SelectSprite(SPRITE_AE_BEAM);
		Graphics()->QuadsSetRotation(Angle);
		Graphics()->SetColor(a, 0.12f*a, 0.10f*a, a*AE_LIGHT_ALPHA);
		IGraphics::CQuadItem Wide(p.x, p.y, 300.0f, 15.0f);
		Graphics()->QuadsDraw(&Wide, 1);
		Graphics()->SetColor(1.6f*a, 0.9f*a, 0.8f*a, a*AE_LIGHT_ALPHA);
		IGraphics::CQuadItem Core(p.x, p.y, 300.0f, 3.5f);
		Graphics()->QuadsDraw(&Core, 1);
		Graphics()->QuadsSetRotation(0);
	}
	else if(Class == AE_CLASS_SUPPORT || Class == AE_CLASS_ENGINEER)
	{
		// smoke from the barrel
		for(int i = 0; i < 4; i++)
		{
			const float t = Fraction(Time*0.35f+i*0.25f);
			const float a = 0.34f*sinf(t*pi);
			RenderTools()->SelectSprite(i%2 ? SPRITE_AE_SMOKE1 : SPRITE_AE_SMOKE2);
			Graphics()->QuadsSetRotation(t*1.5f+i);
			Graphics()->SetColor(a, 0.95f*a, 0.85f*a, a);
			IGraphics::CQuadItem Smoke(Muzzle.x+4.0f+9.0f*sinf(t*4.0f+i), Muzzle.y-48.0f*t, 14.0f+28.0f*t, 14.0f+28.0f*t);
			Graphics()->QuadsDraw(&Smoke, 1);
		}
		Graphics()->QuadsSetRotation(0);
	}

	// the weapon and its lights
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	RenderTools()->SelectSprite(SPRITE_AE_ART_SNIPER+Class);
	Graphics()->QuadsSetRotation(Angle);
	IGraphics::CQuadItem Art(Weapon.x, Weapon.y, 640.0f*Scale, 448.0f*Scale);
	Graphics()->QuadsDraw(&Art, 1);
	const CAeLight *pLights;
	const int NumLights = CAeEffects::ArtLights(Class, &pLights);
	for(int i = 0; i < NumLights; i++)
	{
		const float a = 0.62f*CAeEffects::Pulse(&pLights[i], Time)*Power;
		const vec2 p = Weapon+(Along*pLights[i].m_X+Down*pLights[i].m_Y)*Scale;
		const float Size = pLights[i].m_Size*Scale;
		Graphics()->SetColor(pLights[i].m_Color.r*a, pLights[i].m_Color.g*a, pLights[i].m_Color.b*a, a*AE_LIGHT_ALPHA);
		RenderTools()->SelectSprite(SPRITE_AE_GLOW);
		IGraphics::CQuadItem Light(p.x, p.y, Size, Size);
		Graphics()->QuadsDraw(&Light, 1);
		if(i == 0)
		{
			// lens flare
			RenderTools()->SelectSprite(SPRITE_AE_FLARE);
			Graphics()->QuadsSetRotation(0);
			IGraphics::CQuadItem Flare(p.x, p.y, Size*1.9f+30.0f*Lift, 14.0f);
			Graphics()->QuadsDraw(&Flare, 1);
		}
	}
	Graphics()->QuadsSetRotation(0);

	// small things which fly around
	const int Num = 11;
	for(int i = 0; i < Num; i++)
	{
		const int Seed = Class*31+i*7+1;
		const float t = Fraction(Time*(0.16f+0.16f*Noise(Seed))*(1.0f+0.5f*Lift)+Noise(Seed+100));
		const float a = sinf(t*pi)*Power;
		const float x = Center.x+(Noise(Seed+200)-0.5f)*206.0f+7.0f*sinf(Time*1.6f+i);
		const float y = Center.y+72.0f-140.0f*t;
		if(Class == AE_CLASS_MEDIC && i%2)
		{
			RenderTools()->SelectSprite(SPRITE_AE_CROSS);
			const float Size = 8.0f+9.0f*Noise(Seed+300);
			Graphics()->SetColor(0.9f*a, 0.9f*a, 0.9f*a, 0.9f*a);
			IGraphics::CQuadItem Cross(x, y, Size, Size);
			Graphics()->QuadsDraw(&Cross, 1);
		}
		else if(Class == AE_CLASS_CHEMIST && i%3)
		{
			RenderTools()->SelectSprite(SPRITE_AE_BUBBLE);
			const float Size = 7.0f+12.0f*Noise(Seed+300);
			Graphics()->SetColor(0.65f*a, a, 0.25f*a, a);
			IGraphics::CQuadItem Bubble(x, y, Size, Size);
			Graphics()->QuadsDraw(&Bubble, 1);
		}
		else
		{
			// embers
			RenderTools()->SelectSprite(SPRITE_AE_GLOW);
			const float Size = 6.0f+8.0f*Noise(Seed+300);
			Graphics()->SetColor((0.3f+Color.r*0.7f)*a, (0.3f+Color.g*0.7f)*a, (0.3f+Color.b*0.7f)*a, a*AE_LIGHT_ALPHA);
			IGraphics::CQuadItem Ember(x, y, Size, Size);
			Graphics()->QuadsDraw(&Ember, 1);
		}
	}

	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	Graphics()->QuadsEnd();
}

void CAeClassMenu::OnRender()
{
	if(m_KeyTime < 0.0f || Client()->LocalTime() > m_KeyTime+1.0f)
		UpdateKey();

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
#if defined(CONF_PLATFORM_WEB)
	vec2 Pos(0.5f, 0.5f);
	if(m_Active && Input()->MousePosition(&Pos.x, &Pos.y))
		m_Mouse = vec2(Pos.x*UI()->Screen()->w, Pos.y*UI()->Screen()->h);
#endif
	if(!m_Active || m_pClient->m_pMenus->IsActive())
		return;

	CUIRect Screen = *UI()->Screen();
	Graphics()->MapScreen(Screen.x, Screen.y, Screen.w, Screen.h);
	Graphics()->BlendNormal();
	const float OpenTime = Client()->LocalTime()-m_OpenTime;
	RenderTools()->DrawUIRect(&Screen, vec4(0.0f, 0.02f, 0.06f, 0.45f*AeSmooth(OpenTime/0.2f)), 0, 0.0f);

	const float CardW = 236.0f, CardH = 206.0f, Space = 10.0f;
	const float TotalW = 3*CardW+2*Space;
	const float TotalH = 2*CardH+Space;
	const float Slide = 24.0f*(1.0f-AeSmooth(OpenTime/0.2f));
	CUIRect Box = {Screen.w/2-TotalW/2-14.0f, Screen.h/2-TotalH/2-47.0f+Slide, TotalW+28.0f, TotalH+94.0f};
	RenderTools()->DrawUIRect4(&Box, vec4(0.07f, 0.15f, 0.28f, 0.95f), vec4(0.07f, 0.15f, 0.28f, 0.95f), vec4(0.02f, 0.04f, 0.09f, 0.95f), vec4(0.02f, 0.04f, 0.09f, 0.95f), CUI::CORNER_ALL, 12.0f);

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
			RenderTools()->DrawUIRect(&Frame, Current ? mix(Color, AE_COLOR_ACCENT, Lift) : vec4(AE_COLOR_ACCENT.r, AE_COLOR_ACCENT.g, AE_COLOR_ACCENT.b, Lift), CUI::CORNER_ALL, 12.0f);
		}
		const vec4 Top(Color.r*0.34f, Color.g*0.34f, Color.b*0.36f, 1.0f), Bottom(0.035f+Color.r*0.05f, 0.05f+Color.g*0.05f, 0.09f+Color.b*0.05f, 1.0f);
		RenderTools()->DrawUIRect4(&Card, Top, Top, Bottom, Bottom, CUI::CORNER_ALL, 10.0f);

		// bar of the name, the weapon stands in front of it
		CUIRect Head = {Card.x, Card.y, Card.w, 28.0f};
		const vec4 HeadLeft(Color.r*0.72f, Color.g*0.72f, Color.b*0.72f, 0.95f), HeadRight(Color.r*0.30f, Color.g*0.30f, Color.b*0.34f, 0.55f);
		RenderTools()->DrawUIRect4(&Head, HeadLeft, HeadRight, HeadLeft, HeadRight, CUI::CORNER_T, 10.0f);

		// weapon
		const float Appear = AeSmooth((OpenTime-0.04f*i)/0.28f);
		CUIRect View = {Card.x+2.0f, Card.y+2.0f, Card.w-4.0f, Card.h-4.0f};
		UI()->ClipEnable(&View);
		static const float s_aScale[NUM_AE_CLASSES] = {0.345f, 0.300f, 0.305f, 0.305f, 0.300f, 0.300f};
		RenderWeapon(i, vec2(Card.x+Card.w/2, Card.y+88.0f), s_aScale[i]*(0.80f+0.20f*Appear)*(1.0f+0.07f*Lift), Client()->LocalTime(), Lift);
		// a reflection runs over the card when the cursor comes
		if(Hover && m_aHover[i] < 1.0f)
		{
			Graphics()->TextureSet(g_pData->m_aImages[IMAGE_ANNOEULAN].m_Id);
			Graphics()->QuadsBegin();
			RenderTools()->SelectSprite(SPRITE_AE_BEAM);
			Graphics()->QuadsSetRotation(1.9f);
			Graphics()->SetColor(0.45f, 0.45f, 0.45f, 0.10f);
			IGraphics::CQuadItem Reflection(Card.x-40.0f+(Card.w+80.0f)*m_aHover[i], Card.y+Card.h/2, 340.0f, 60.0f);
			Graphics()->QuadsDraw(&Reflection, 1);
			Graphics()->QuadsSetRotation(0);
			Graphics()->QuadsEnd();
		}
		UI()->ClipDisable();

		CUIRect Foot = {Card.x, Card.y+Card.h-50.0f, Card.w, 50.0f};
		RenderTools()->DrawUIRect(&Foot, vec4(0.015f, 0.03f, 0.06f, 0.80f), CUI::CORNER_B, 10.0f);
		CUIRect Edge = {Card.x, Foot.y-1.5f, Card.w, 1.5f};
		RenderTools()->DrawUIRect(&Edge, vec4(Color.r, Color.g, Color.b, 0.85f), 0, 0.0f);

		Graphics()->TextureSet(g_pData->m_aImages[IMAGE_ANNOEULAN].m_Id);
		Graphics()->QuadsBegin();
		RenderTools()->SelectSprite(SPRITE_AE_BADGE_SNIPER+i);
		IGraphics::CQuadItem Badge(Card.x+4.0f, Card.y+2.0f, 24.0f, 24.0f);
		Graphics()->QuadsDrawTL(&Badge, 1);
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

		TextRender()->TextColor(mix(Color.r, 1.0f, 0.25f), mix(Color.g, 1.0f, 0.25f), mix(Color.b, 1.0f, 0.25f), 1.0f);
		Text.x = Card.x+4.0f; Text.w = Card.w-8.0f; Text.h = 18.0f;
		Text.y = Foot.y+1.0f;
		UI()->DoLabel(&Text, pClass->m_pWeapon, 14.0f, CUI::ALIGN_CENTER);
		TextRender()->TextColor(0.88f, 0.92f, 0.97f, 1.0f);
		const char *apLines[2] = {pClass->m_pDescription1, pClass->m_pDescription2};
		for(int k = 0; k < 2; k++)
		{
			float FontSize = 10.0f;
			float Width = TextRender()->TextWidth(0, FontSize, apLines[k], -1, -1.0f);
			if(Width > Text.w-4.0f)
				FontSize *= (Text.w-4.0f)/Width;
			Text.y = Foot.y+19.0f+k*13.0f;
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
	char aBuf[256];
	Label.x = Box.x+14.0f;
	Label.w = Box.w-28.0f-250.0f;
	Label.y = Box.y+Box.h-32.0f;
	Label.h = 24.0f;
	const char *pWhen = !Chosen ? "tu entres en jeu dès ton choix" :
		pLocal->m_Flags&AEPLAYERFLAG_INSTANT ? "changement immédiat" : "active à ta prochaine réapparition";
	str_format(aBuf, sizeof(aBuf), "Clique ou touches 1 à 6 : %s", pWhen);
	if(m_aKeyNote[0])
		TextRender()->TextColor(1.0f, 0.62f, 0.55f, 1.0f);
	UI()->DoLabel(&Label, m_aKeyNote[0] ? m_aKeyNote : aBuf, 12.0f, CUI::ALIGN_LEFT);
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);

	// key of this menu
	CUIRect Button = {Box.x+Box.w-14.0f-240.0f, Label.y-4.0f, 240.0f, 24.0f};
	m_KeyHover = m_Mouse.x >= Button.x && m_Mouse.x < Button.x+Button.w && m_Mouse.y >= Button.y && m_Mouse.y < Button.y+Button.h;
	RenderTools()->DrawUIRect(&Button, m_KeyWait ? AE_COLOR_ACCENT : m_KeyHover ? vec4(0.24f, 0.38f, 0.58f, 1.0f) : vec4(0.14f, 0.24f, 0.40f, 1.0f), CUI::CORNER_ALL, 5.0f);
	if(m_KeyWait)
		str_copy(aBuf, "Appuie sur une touche…", sizeof(aBuf));
	else if(m_aKey[0])
		str_format(aBuf, sizeof(aBuf), "Touche de ce menu : %s  -  changer", m_aKeyShown);
	else
		str_copy(aBuf, "Choisir la touche de ce menu", sizeof(aBuf));
	if(m_KeyWait)
	{
		TextRender()->TextColor(0.05f, 0.09f, 0.16f, 1.0f);
		TextRender()->TextOutlineColor(0.0f, 0.0f, 0.0f, 0.0f);
	}
	Button.y += 3.0f;
	UI()->DoLabel(&Button, aBuf, 12.0f, CUI::ALIGN_CENTER);
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
	TextRender()->TextOutlineColor(0.0f, 0.0f, 0.0f, 0.3f);

	Graphics()->TextureSet(g_pData->m_aImages[IMAGE_CURSOR].m_Id);
	Graphics()->WrapClamp();
	Graphics()->QuadsBegin();
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	IGraphics::CQuadItem Cursor(m_Mouse.x, m_Mouse.y, 24.0f, 24.0f);
	Graphics()->QuadsDrawTL(&Cursor, 1);
	Graphics()->QuadsEnd();
	Graphics()->WrapNormal();
}
