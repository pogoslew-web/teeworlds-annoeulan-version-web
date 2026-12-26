/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#include <engine/graphics.h>
#include <engine/demo.h>
#include <generated/protocol.h>
#include <generated/client_data.h>

#include <game/annoeulan.h>
#include <game/client/gameclient.h>
#include <game/client/ae_theme.h>
#include <game/client/ui.h>
#include <game/client/render.h>

#include <game/client/components/flow.h>
#include <game/client/components/ae_effects.h>
#include <game/client/components/effects.h>

#include <game/ae_zone.h>
#include <game/client/ae_theme.h>

#include "items.h"

// light on the texture of AnnoeuLan, between QuadsBegin and QuadsEnd.
void CItems::AeGlow(vec2 Pos, float Size, vec3 Color, float Strength)
{
	RenderTools()->SelectSprite(SPRITE_AE_GLOW);
	Graphics()->QuadsSetRotation(0);
	Graphics()->SetColor(Color.r*Strength, Color.g*Strength, Color.b*Strength, Strength*AE_LIGHT_ALPHA);
	IGraphics::CQuadItem Quad(Pos.x, Pos.y, Size, Size);
	Graphics()->QuadsDraw(&Quad, 1);
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
}

void CItems::AeShadow(vec2 Pos, float Width)
{
	RenderTools()->SelectSprite(SPRITE_AE_SHADOW);
	Graphics()->SetColor(0.0f, 0.0f, 0.0f, 0.5f);
	IGraphics::CQuadItem Quad(Pos.x, Pos.y, Width, Width*0.18f);
	Graphics()->QuadsDraw(&Quad, 1);
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
}

// a ray with soft edges. A low alpha is only light, 1 covers the background
void CItems::AeBeam(vec2 From, vec2 To, float Width0, float Width1, vec3 Color, float Strength, float Alpha)
{
	const float Length = distance(From, To);
	if(Length < 0.1f)
		return;
	const vec2 Dir = (To-From)/Length;
	const vec2 Out(-Dir.y, Dir.x);
	const vec2 a = Out*Width0, b = Out*Width1;
	RenderTools()->SelectSprite(SPRITE_AE_BEAM);
	Graphics()->SetColor(Color.r*Strength, Color.g*Strength, Color.b*Strength, Alpha*Strength);
	IGraphics::CFreeformItem Item(From.x-a.x, From.y-a.y, To.x-b.x, To.y-b.y, From.x+a.x, From.y+a.y, To.x+b.x, To.y+b.y);
	Graphics()->QuadsDrawFreeform(&Item, 1);
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
}

void CItems::RenderProjectile(const CNetObj_Projectile *pCurrent, int ItemID)
{
	// get positions
	float Curvature = 0;
	float Speed = 0;
	if(pCurrent->m_Type == WEAPON_GRENADE || pCurrent->m_Type == WEAPON_CHEMIST)
	{
		Curvature = m_pClient->m_Tuning.m_GrenadeCurvature;
		Speed = m_pClient->m_Tuning.m_GrenadeSpeed;
	}
	else if(pCurrent->m_Type == WEAPON_SHOTGUN)
	{
		Curvature = m_pClient->m_Tuning.m_ShotgunCurvature;
		Speed = m_pClient->m_Tuning.m_ShotgunSpeed;
	}
	else if(pCurrent->m_Type == WEAPON_GUN)
	{
		Curvature = m_pClient->m_Tuning.m_GunCurvature;
		Speed = m_pClient->m_Tuning.m_GunSpeed;
	}

	static float s_LastGameTickTime = Client()->GameTickTime();
	if(m_pClient->m_Snap.m_pGameData && !(m_pClient->m_Snap.m_pGameData->m_GameStateFlags&GAMESTATEFLAG_PAUSED))
		s_LastGameTickTime = Client()->GameTickTime();
	float Ct = (Client()->PrevGameTick()-pCurrent->m_StartTick)/(float)SERVER_TICK_SPEED + s_LastGameTickTime;
	if(Ct < 0)
		return; // projectile haven't been shot yet

	vec2 StartPos(pCurrent->m_X, pCurrent->m_Y);
	vec2 StartVel(pCurrent->m_VelX/100.0f, pCurrent->m_VelY/100.0f);
	vec2 Pos = CalcPos(StartPos, StartVel, Curvature, Speed, Ct);
	vec2 PrevPos = CalcPos(StartPos, StartVel, Curvature, Speed, Ct-0.001f);


	vec2 Vel = Pos-PrevPos;

	if(pCurrent->m_Type == WEAPON_CHEMIST)
	{
		// toxic blob
		CAeEffects *pEffects = m_pClient->m_pAeEffects;
		if(pEffects->Chance(55.0f))
			pEffects->Float(SPRITE_AE_BUBBLE, Pos+vec2(frandom()-0.5f, frandom()-0.5f)*20.0f, Vel*9000.0f, 7.0f+frandom()*8.0f, vec3(0.68f, 1.0f, 0.25f), 0.3f+frandom()*0.4f);
		if(pEffects->Chance(22.0f))
			pEffects->Smoke(Pos, vec2(0, 0), 20.0f, 1, 30.0f, vec3(0.55f, 0.90f, 0.25f), 0.35f);
		Graphics()->BlendNormal();
		Graphics()->TextureSet(g_pData->m_aImages[IMAGE_ANNOEULAN].m_Id);
		Graphics()->QuadsBegin();
		AeGlow(Pos, 104.0f, vec3(0.50f, 1.0f, 0.12f), 0.60f);
		RenderTools()->SelectSprite(SPRITE_AE_TOXIC);
		Graphics()->QuadsSetRotation(length(Vel) > 0.00001f ? angle(Vel) : 0);
		// the blob wobbles
		const float Wobble = 0.09f*sinf(Client()->LocalTime()*22.0f+ItemID);
		IGraphics::CQuadItem Blob(Pos.x, Pos.y, 40.0f*(1.0f+Wobble), 27.0f*(1.0f-Wobble));
		Graphics()->QuadsDraw(&Blob, 1);
		Graphics()->QuadsSetRotation(0);
		Graphics()->QuadsEnd();
		return;
	}

	Graphics()->TextureSet(g_pData->m_aImages[IMAGE_GAME].m_Id);
	Graphics()->QuadsBegin();

	RenderTools()->SelectSprite(g_pData->m_Weapons.m_aId[clamp(pCurrent->m_Type, 0, NUM_WEAPONS-1)].m_pSpriteProj);
	//vec2 pos = mix(vec2(prev->x, prev->y), vec2(current->x, current->y), Client()->IntraGameTick());


	// add particle for this projectile
	if(pCurrent->m_Type == WEAPON_GRENADE)
	{
		m_pClient->m_pEffects->SmokeTrail(Pos, Vel*-1);
		static float s_Time = 0.0f;
		static float s_LastLocalTime = Client()->LocalTime();

		if(Client()->State() == IClient::STATE_DEMOPLAYBACK)
		{
			const IDemoPlayer::CInfo *pInfo = DemoPlayer()->BaseInfo();
			if(!pInfo->m_Paused)
				s_Time += (Client()->LocalTime()-s_LastLocalTime)*pInfo->m_Speed;
		}
		else
		{
			if(m_pClient->m_Snap.m_pGameData && !(m_pClient->m_Snap.m_pGameData->m_GameStateFlags&GAMESTATEFLAG_PAUSED))
				s_Time += Client()->LocalTime()-s_LastLocalTime;
		}

		Graphics()->QuadsSetRotation(s_Time*pi*2*2 + ItemID);
		s_LastLocalTime = Client()->LocalTime();
	}
	else
	{
		m_pClient->m_pEffects->BulletTrail(Pos);

		if(length(Vel) > 0.00001f)
			Graphics()->QuadsSetRotation(angle(Vel));
		else
			Graphics()->QuadsSetRotation(0);

	}

	IGraphics::CQuadItem QuadItem(Pos.x, Pos.y, 32, 32);
	Graphics()->QuadsDraw(&QuadItem, 1);
	Graphics()->QuadsSetRotation(0);
	Graphics()->QuadsEnd();
}

void CItems::RenderPickup(const CNetObj_Pickup *pPrev, const CNetObj_Pickup *pCurrent)
{
	vec2 Pos = mix(vec2(pPrev->m_X, pPrev->m_Y), vec2(pCurrent->m_X, pCurrent->m_Y), Client()->IntraGameTick());
	float Angle = 0.0f;
	float Size = 64.0f;
	const int c[] = {
		SPRITE_PICKUP_HEALTH,
		SPRITE_PICKUP_ARMOR,
		SPRITE_AE_GRENADE,
		SPRITE_AE_SHOTGUN,
		SPRITE_AE_LASER,
		SPRITE_AE_NINJA,
		SPRITE_AE_GUN,
		SPRITE_AE_HAMMER,
		SPRITE_AE_CRATE
		};
	if(pCurrent->m_Type == PICKUP_AMMO)
	{
		Graphics()->TextureSet(g_pData->m_aImages[IMAGE_ANNOEULAN].m_Id);
		Graphics()->QuadsBegin();
		AeGlow(Pos, 118.0f, vec3(1.0f, 0.72f, 0.20f), 0.34f+0.12f*sinf(Client()->LocalTime()*3.0f+Pos.x));
		Graphics()->QuadsEnd();
	}
	CDataSprite Sprite = g_pData->m_aSprites[c[pCurrent->m_Type]];
	Graphics()->TextureSet(Sprite.m_pSet->m_pImage->m_Id);
	Graphics()->QuadsBegin();
	RenderTools()->SelectSprite(&Sprite);

	switch(pCurrent->m_Type)
	{
	case PICKUP_GRENADE:
		Size = g_pData->m_Weapons.m_aId[WEAPON_GRENADE].m_VisualSize;
		break;
	case PICKUP_SHOTGUN:
		Size = g_pData->m_Weapons.m_aId[WEAPON_SHOTGUN].m_VisualSize;
		break;
	case PICKUP_LASER:
		Size = g_pData->m_Weapons.m_aId[WEAPON_LASER].m_VisualSize;
		break;
	case PICKUP_NINJA:
		m_pClient->m_pEffects->PowerupShine(Pos, vec2(96,18));
		Size *= 2.0f;
		Pos.x -= 10.0f;
		break;
	case PICKUP_GUN:
		Size = g_pData->m_Weapons.m_aId[WEAPON_GUN].m_VisualSize;
		break;
	case PICKUP_HAMMER:
		Size = g_pData->m_Weapons.m_aId[WEAPON_HAMMER].m_VisualSize;
		break;
	}
	

	Graphics()->QuadsSetRotation(Angle);

	static float s_Time = 0.0f;
	static float s_LastLocalTime = Client()->LocalTime();
	float Offset = Pos.y/32.0f + Pos.x/32.0f;
	if(Client()->State() == IClient::STATE_DEMOPLAYBACK)
	{
		const IDemoPlayer::CInfo *pInfo = DemoPlayer()->BaseInfo();
		if(!pInfo->m_Paused)
			s_Time += (Client()->LocalTime()-s_LastLocalTime)*pInfo->m_Speed;
	}
	else
	{
		if(m_pClient->m_Snap.m_pGameData && !(m_pClient->m_Snap.m_pGameData->m_GameStateFlags&GAMESTATEFLAG_PAUSED))
			s_Time += Client()->LocalTime()-s_LastLocalTime;
 	}
	Pos.x += cosf(s_Time*2.0f+Offset)*2.5f;
	Pos.y += sinf(s_Time*2.0f+Offset)*2.5f;
	s_LastLocalTime = Client()->LocalTime();
	RenderTools()->DrawSprite(Pos.x, Pos.y, Size);
	Graphics()->QuadsEnd();
}

void CItems::RenderFlag(const CNetObj_Flag *pPrev, const CNetObj_Flag *pCurrent, const CNetObj_GameDataFlag *pPrevGameDataFlag, const CNetObj_GameDataFlag *pCurGameDataFlag)
{
	float Angle = 0.0f;
	float Size = 42.0f;

	Graphics()->BlendNormal();
	Graphics()->TextureSet(g_pData->m_aImages[IMAGE_GAME].m_Id);
	Graphics()->QuadsBegin();

	if(pCurrent->m_Team == TEAM_RED)
		RenderTools()->SelectSprite(SPRITE_FLAG_RED);
	else
		RenderTools()->SelectSprite(SPRITE_FLAG_BLUE);

	Graphics()->QuadsSetRotation(Angle);

	vec2 Pos = mix(vec2(pPrev->m_X, pPrev->m_Y), vec2(pCurrent->m_X, pCurrent->m_Y), Client()->IntraGameTick());

	if(pCurGameDataFlag)
	{
		// make sure that the flag isn't interpolated between capture and return
		if(pPrevGameDataFlag &&
			((pCurrent->m_Team == TEAM_RED && pPrevGameDataFlag->m_FlagCarrierRed != pCurGameDataFlag->m_FlagCarrierRed) ||
			(pCurrent->m_Team == TEAM_BLUE && pPrevGameDataFlag->m_FlagCarrierBlue != pCurGameDataFlag->m_FlagCarrierBlue)))
			Pos = vec2(pCurrent->m_X, pCurrent->m_Y);

		// make sure to use predicted position if we are the carrier
		if(m_pClient->m_LocalClientID != -1 &&
			((pCurrent->m_Team == TEAM_RED && pCurGameDataFlag->m_FlagCarrierRed == m_pClient->m_LocalClientID) ||
			(pCurrent->m_Team == TEAM_BLUE && pCurGameDataFlag->m_FlagCarrierBlue == m_pClient->m_LocalClientID)))
			Pos = m_pClient->m_LocalCharacterPos;
	}

	IGraphics::CQuadItem QuadItem(Pos.x, Pos.y-Size*0.75f, Size, Size*2);
	Graphics()->QuadsDraw(&QuadItem, 1);
	Graphics()->QuadsEnd();
}


void CItems::RenderLaser(const struct CNetObj_Laser *pCurrent)
{
	vec2 Pos = vec2(pCurrent->m_X, pCurrent->m_Y);
	vec2 From = vec2(pCurrent->m_FromX, pCurrent->m_FromY);
	vec2 Dir = normalize(Pos-From);

	float Ticks = (Client()->GameTick() - pCurrent->m_StartTick) + Client()->IntraGameTick();
	float Ms = (Ticks/50.0f) * 1000.0f;
	float a = Ms / m_pClient->m_Tuning.m_LaserBounceDelay;
	a = clamp(a, 0.0f, 1.0f);
	float Ia = 1-a;

	vec2 Out, Border;

	Graphics()->BlendNormal();
	Graphics()->TextureClear();
	Graphics()->QuadsBegin();

	//vec4 inner_color(0.15f,0.35f,0.75f,1.0f);
	//vec4 outer_color(0.65f,0.85f,1.0f,1.0f);

	// do outline
	vec4 OuterColor(0.075f, 0.075f, 0.25f, 1.0f);
	Graphics()->SetColor(OuterColor.r, OuterColor.g, OuterColor.b, 1.0f);
	Out = vec2(Dir.y, -Dir.x) * (7.0f*Ia);

	IGraphics::CFreeformItem Freeform(
			From.x-Out.x, From.y-Out.y,
			From.x+Out.x, From.y+Out.y,
			Pos.x-Out.x, Pos.y-Out.y,
			Pos.x+Out.x, Pos.y+Out.y);
	Graphics()->QuadsDrawFreeform(&Freeform, 1);

	// do inner
	vec4 InnerColor(0.5f, 0.5f, 1.0f, 1.0f);
	Out = vec2(Dir.y, -Dir.x) * (5.0f*Ia);
	Graphics()->SetColor(InnerColor.r, InnerColor.g, InnerColor.b, 1.0f); // center

	Freeform = IGraphics::CFreeformItem(
			From.x-Out.x, From.y-Out.y,
			From.x+Out.x, From.y+Out.y,
			Pos.x-Out.x, Pos.y-Out.y,
			Pos.x+Out.x, Pos.y+Out.y);
	Graphics()->QuadsDrawFreeform(&Freeform, 1);

	Graphics()->QuadsEnd();

	// render head
	{
		Graphics()->BlendNormal();
		Graphics()->TextureSet(g_pData->m_aImages[IMAGE_PARTICLES].m_Id);
		Graphics()->QuadsBegin();

		int Sprites[] = {SPRITE_PART_SPLAT01, SPRITE_PART_SPLAT02, SPRITE_PART_SPLAT03};
		RenderTools()->SelectSprite(Sprites[Client()->GameTick()%3]);
		Graphics()->QuadsSetRotation(Client()->GameTick());
		Graphics()->SetColor(OuterColor.r, OuterColor.g, OuterColor.b, 1.0f);
		IGraphics::CQuadItem QuadItem(Pos.x, Pos.y, 24, 24);
		Graphics()->QuadsDraw(&QuadItem, 1);
		Graphics()->SetColor(InnerColor.r, InnerColor.g, InnerColor.b, 1.0f);
		QuadItem = IGraphics::CQuadItem(Pos.x, Pos.y, 20, 20);
		Graphics()->QuadsDraw(&QuadItem, 1);
		Graphics()->QuadsEnd();
	}

	Graphics()->BlendNormal();
}

static float AeSeconds(IClient *pClient, int StartTick)
{
	return (pClient->GameTick()-StartTick+pClient->IntraGameTick())/(float)SERVER_TICK_SPEED;
}

void CItems::RenderAeTurret(const CNetObj_AeTurret *pPrev, const CNetObj_AeTurret *pCurrent)
{
	const float Unit = 13.0f;
	vec2 Pos = mix(vec2(pPrev->m_X, pPrev->m_Y), vec2(pCurrent->m_X, pCurrent->m_Y), Client()->IntraGameTick());
	const float Ground = Pos.y+15.0f;

	// the head turns the shorter way
	const float From = pPrev->m_Angle/256.0f, To = pCurrent->m_Angle/256.0f;
	const float Turn = atan2f(sinf(To-From), cosf(To-From));
	vec2 Dir = direction(From+Turn*Client()->IntraGameTick());
	const bool Left = Dir.x < 0;

	// it unfolds when it's built. Everybody has one turret at most
	static float s_aBuilt[MAX_CLIENTS] = {0}, s_aSeen[MAX_CLIENTS] = {0};
	static vec2 s_aPos[MAX_CLIENTS];
	const int Owner = clamp(pCurrent->m_Owner, 0, MAX_CLIENTS-1);
	const float Now = Client()->LocalTime();
	if(Now-s_aSeen[Owner] > 0.25f || distance(s_aPos[Owner], Pos) > 200.0f)
		s_aBuilt[Owner] = Now;
	s_aSeen[Owner] = Now;
	s_aPos[Owner] = Pos;
	const float Built = clamp((Now-s_aBuilt[Owner])/0.30f, 0.0f, 1.0f);
	const float LegSize = AeSmooth(Built*1.6f);
	const float HeadSize = AeSmooth((Built-0.3f)/0.7f)*(1.0f+0.18f*sinf(Built*pi));
	float Recoil = 0.0f;
	float a = AeSeconds(Client(), pCurrent->m_AttackTick)/0.12f;
	if(a >= 0 && a < 1)
		Recoil = sinf(a*pi)*4.0f;

	Graphics()->BlendNormal();
	Graphics()->TextureSet(g_pData->m_aImages[IMAGE_ANNOEULAN].m_Id);
	Graphics()->QuadsBegin();
	AeShadow(vec2(Pos.x, Ground+1.0f), 74.0f*LegSize);
	RenderTools()->SelectSprite(SPRITE_AE_TURRET_LEGS);
	IGraphics::CQuadItem Legs(Pos.x, Ground+9.5f-19.5f*LegSize, 5*Unit, 3*Unit*LegSize);
	Graphics()->QuadsDraw(&Legs, 1);

	RenderTools()->SelectSprite(SPRITE_AE_TURRET_HEAD, Left ? SPRITE_FLAG_FLIP_Y : 0);
	Graphics()->QuadsSetRotation(angle(Dir));
	const vec2 HeadPos(Pos.x-Dir.x*Recoil, Ground-35.0f+20.0f*(1.0f-LegSize)-Dir.y*Recoil);
	IGraphics::CQuadItem Head(HeadPos.x, HeadPos.y, 5*Unit*HeadSize, 4*Unit*HeadSize);
	Graphics()->QuadsDraw(&Head, 1);

	// the eye shines, brighter when it has just fired
	const vec2 Eye = HeadPos+Dir*11.5f+vec2(-Dir.y, Dir.x)*(Left ? -2.0f : 2.0f);
	const float Alert = a >= 0 && a < 6 ? 1.0f-a/6 : 0.0f;
	AeGlow(Eye, (34.0f+16.0f*Alert)*HeadSize, vec3(1.0f, 0.22f, 0.14f), 0.6f+0.2f*sinf(Now*5.0f)+0.4f*Alert);

	if(a >= 0 && a < 1)
	{
		// muzzle flash
		const float f = 1.0f-a*a;
		const vec2 Muzzle(Pos.x+Dir.x*37.0f, Ground-35.0f+Dir.y*37.0f);
		AeGlow(Muzzle, 96.0f, vec3(1.0f, 0.58f, 0.18f), 0.8f*f);
		RenderTools()->SelectSprite(SPRITE_AE_FLASH);
		Graphics()->QuadsSetRotation(angle(Dir)+(pCurrent->m_AttackTick%5-2)*0.15f);
		Graphics()->SetColor(f, 0.70f*f, 0.25f*f, 0.4f*f);
		IGraphics::CQuadItem Flash(Muzzle.x+Dir.x*8.0f, Muzzle.y+Dir.y*8.0f, 58, 40);
		Graphics()->QuadsDraw(&Flash, 1);
		Graphics()->SetColor(f, f, f, f);
		IGraphics::CQuadItem Core(Muzzle.x+Dir.x*4.0f, Muzzle.y+Dir.y*4.0f, 30, 19);
		Graphics()->QuadsDraw(&Core, 1);
		if(m_pClient->m_pAeEffects->IsNew(pCurrent->m_AttackTick, pCurrent->m_X, pCurrent->m_Y))
			m_pClient->m_pAeEffects->Sparks(Muzzle, Dir, 0.7f, 5, 620.0f, 14.0f, vec3(1.0f, 0.62f, 0.2f));
	}
	Graphics()->QuadsSetRotation(0);
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	Graphics()->QuadsEnd();

	// a damaged turret smokes and sparks
	const float Damage = 1.0f-pCurrent->m_Health/(float)AE_TURRET_HEALTH;
	if(Damage >= 0.4f)
	{
		if(m_pClient->m_pAeEffects->Chance(9.0f*Damage))
			m_pClient->m_pAeEffects->Smoke(HeadPos+vec2(0, -14.0f), vec2(0, -70.0f), 22.0f, 1, 34.0f, vec3(0.35f, 0.34f, 0.36f), 0.55f);
		if(m_pClient->m_pAeEffects->Chance(4.0f*Damage))
			m_pClient->m_pAeEffects->Sparks(HeadPos, vec2(0, -1), 3.0f, 4, 380.0f, 13.0f, vec3(1.0f, 0.75f, 0.35f));
	}

	if(Built < 1.0f)
		return;

	// health, coloured from the point of view of the local player
	const int Local = m_pClient->m_LocalClientID;
	const bool Friendly = pCurrent->m_Owner == Local || (Local >= 0 && m_pClient->m_GameInfo.m_GameFlags&GAMEFLAG_TEAMS &&
		m_pClient->m_aClients[pCurrent->m_Owner].m_Team == m_pClient->m_aClients[Local].m_Team);
	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	Graphics()->SetColor(0.0f, 0.0f, 0.0f, 0.6f);
	IGraphics::CQuadItem Back(Pos.x-21.0f, Ground-71.0f, 42.0f, 7.0f);
	Graphics()->QuadsDrawTL(&Back, 1);
	if(Friendly)
		Graphics()->SetColor(0.35f, 0.9f, 0.4f, 1.0f);
	else
		Graphics()->SetColor(0.95f, 0.25f, 0.25f, 1.0f);
	IGraphics::CQuadItem Bar(Pos.x-20.0f, Ground-70.0f, 40.0f*clamp(pCurrent->m_Health/(float)AE_TURRET_HEALTH, 0.0f, 1.0f), 5.0f);
	Graphics()->QuadsDrawTL(&Bar, 1);
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	Graphics()->QuadsEnd();
}

void CItems::RenderAeMine(const CNetObj_AeMine *pPrev, const CNetObj_AeMine *pCurrent, int ItemID)
{
	vec2 Pos = mix(vec2(pPrev->m_X, pPrev->m_Y), vec2(pCurrent->m_X, pCurrent->m_Y), Client()->IntraGameTick());

	// the feet of the mine stand on the surface
	static const float s_aAngle[4] = {0.0f, pi, pi/2, -pi/2};
	const float Angle = s_aAngle[pCurrent->m_Side];
	const vec2 Up(sinf(Angle), -cosf(Angle));
	const vec2 Center = Pos+Up*14.0f;

	const vec2 Lamp = Center+Up*12.4f;
	const bool Flying = distance(vec2(pPrev->m_X, pPrev->m_Y), vec2(pCurrent->m_X, pCurrent->m_Y)) > 1.0f;
	const float Now = Client()->LocalTime();

	Graphics()->BlendNormal();
	Graphics()->TextureSet(g_pData->m_aImages[IMAGE_ANNOEULAN].m_Id);
	Graphics()->QuadsBegin();
	Graphics()->QuadsSetRotation(Angle);
	if(!Flying)
		AeShadow(Pos, 44.0f);
	RenderTools()->SelectSprite(SPRITE_AE_MINE);
	IGraphics::CQuadItem Mine(Center.x, Center.y, 36, 36);
	Graphics()->QuadsDraw(&Mine, 1);
	if(pCurrent->m_Armed)
	{
		// armed mines blink, a ring of light runs outwards with it
		const float t = fmodf(Now*1.15f+ItemID*0.37f, 1.0f);
		const float Blink = powf(1.0f-t, 2.5f);
		AeGlow(Lamp, 78.0f, vec3(1.0f, 0.16f, 0.10f), 0.25f+0.75f*Blink);
		AeGlow(Lamp, 26.0f, vec3(1.0f, 0.75f, 0.65f), 0.8f*Blink);
		RenderTools()->SelectSprite(SPRITE_AE_RING);
		const float a = 0.55f*(1.0f-t)*(1.0f-t);
		Graphics()->SetColor(a, 0.22f*a, 0.16f*a, a*AE_LIGHT_ALPHA);
		IGraphics::CQuadItem Ring(Lamp.x, Lamp.y, 14.0f+74.0f*t, 14.0f+74.0f*t);
		Graphics()->QuadsDraw(&Ring, 1);
	}
	else
		AeGlow(Lamp, 34.0f, vec3(1.0f, 0.60f, 0.15f), 0.5f);
	Graphics()->QuadsSetRotation(0);
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	Graphics()->QuadsEnd();

	if(Flying && m_pClient->m_pAeEffects->Chance(45.0f))
		m_pClient->m_pAeEffects->Smoke(Center, vec2(0, 0), 14.0f, 1, 20.0f, vec3(0.92f, 0.90f, 0.86f), 0.45f);
}

void CItems::RenderAeCloud(const CNetObj_AeCloud *pCurrent, int ItemID)
{
	const float Age = AeSeconds(Client(), pCurrent->m_StartTick);
	const float Left = -AeSeconds(Client(), pCurrent->m_EndTick);
	const float Grow = clamp(Age/0.2f, 0.1f, 1.0f);
	const float Alpha = clamp(Left/0.6f, 0.0f, 1.0f);
	const vec2 Pos(pCurrent->m_X, pCurrent->m_Y);

	Graphics()->BlendNormal();
	Graphics()->TextureSet(g_pData->m_aImages[IMAGE_ANNOEULAN].m_Id);
	Graphics()->QuadsBegin();
	// light on the ground, then the puddle which moves like a slow wave
	const float Now = Client()->LocalTime();
	const float Width = (AE_TOXIC_RADIUS+8)*2*Grow;
	RenderTools()->SelectSprite(SPRITE_AE_GLOW);
	const float Light = (0.46f+0.10f*sinf(Now*3.0f+ItemID))*Alpha*Grow;
	Graphics()->SetColor(0.45f*Light, Light, 0.10f*Light, Light*AE_LIGHT_ALPHA);
	IGraphics::CQuadItem Shine(Pos.x, Pos.y-10.0f, Width*1.35f, 120.0f*Grow);
	Graphics()->QuadsDraw(&Shine, 1);
	Graphics()->SetColor(Alpha, Alpha, Alpha, Alpha);
	RenderTools()->SelectSprite(SPRITE_AE_PUDDLE);
	const float Height = (44.0f+3.0f*sinf(Now*4.0f+ItemID))*Grow;
	IGraphics::CQuadItem Puddle(Pos.x+1.5f*sinf(Now*2.3f+ItemID), Pos.y+8.0f-Height/2, Width, Height);
	Graphics()->QuadsDraw(&Puddle, 1);
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	Graphics()->QuadsEnd();

	// bubbles and vapour
	CAeEffects *pEffects = m_pClient->m_pAeEffects;
	if(pEffects->Chance(12.0f*Alpha))
		pEffects->Float(SPRITE_AE_BUBBLE, Pos+vec2((frandom()-0.5f)*1.7f*AE_TOXIC_RADIUS, -6.0f), vec2((frandom()-0.5f)*24.0f, -60.0f-frandom()*50.0f), 8.0f+frandom()*10.0f, vec3(0.68f, 1.0f, 0.25f), 0.6f+frandom()*0.6f);
	if(pEffects->Chance(6.0f*Alpha))
		pEffects->Smoke(Pos+vec2((frandom()-0.5f)*1.5f*AE_TOXIC_RADIUS, -10.0f), vec2(0, -40.0f), 16.0f, 1, 58.0f, vec3(0.55f, 0.90f, 0.25f), 0.24f);
}

void CItems::RenderAeZone(const CNetObj_AeZone *pCurrent)
{
	const float Radius = CAeZoneShape::RADIUS;
	const float Now = Client()->LocalTime();
	const vec3 Color = AeZoneColor(pCurrent->m_State);
	const float Pulse = 0.5f+0.5f*sinf(Now*(pCurrent->m_State == AEZONE_CONTESTED ? 11.0f : 3.0f));
	CAeZoneShape Shape;
	Shape.Init(Collision(), vec2(pCurrent->m_X, pCurrent->m_Y));

	// the area, in slices to get a round edge
	const int Slice = 8;
	const float Alpha = 0.13f+0.05f*Pulse;
	Graphics()->BlendNormal();
	Graphics()->TextureClear();
	Graphics()->QuadsBegin();
	Graphics()->SetColor(Color.r*Alpha, Color.g*Alpha, Color.b*Alpha, Alpha);
	for(int y = 0; y < CAeZoneShape::SIZE; y++)
		for(int x = 0; x < CAeZoneShape::SIZE; x++)
		{
			if(!Shape.m_aaInside[y][x])
				continue;
			int End = x;
			while(End < CAeZoneShape::SIZE && Shape.m_aaInside[y][End])
				End++;
			for(int s = 0; s < 32; s += Slice)
			{
				const float y0 = (Shape.m_Y+y)*32+s, y1 = y0+Slice;
				const float w0 = sqrtf(max(0.0f, Radius*Radius-(y0-Shape.m_Pos.y)*(y0-Shape.m_Pos.y)));
				const float w1 = sqrtf(max(0.0f, Radius*Radius-(y1-Shape.m_Pos.y)*(y1-Shape.m_Pos.y)));
				const float Left = (Shape.m_X+x)*32, Right = (Shape.m_X+End)*32;
				const float l0 = clamp(Shape.m_Pos.x-w0, Left, Right), r0 = clamp(Shape.m_Pos.x+w0, Left, Right);
				const float l1 = clamp(Shape.m_Pos.x-w1, Left, Right), r1 = clamp(Shape.m_Pos.x+w1, Left, Right);
				if(r0 <= l0 && r1 <= l1)
					continue;
				IGraphics::CFreeformItem Item(l0, y0, r0, y0, l1, y1, r1, y1);
				Graphics()->QuadsDrawFreeform(&Item, 1);
			}
			x = End;
		}

	// the edge, with dashes which go round. Not in the walls
	const int Segments = 96;
	for(int i = 0; i < Segments; i++)
	{
		const float a = i*2*pi/Segments, b = (i+1)*2*pi/Segments;
		const vec2 A(cosf(a), sinf(a)), B(cosf(b), sinf(b));
		const vec2 Middle = Shape.m_Pos+normalize(A+B)*(Radius-2.0f);
		if(!Shape.Contains(Middle))
			continue;
		const float Dash = 0.5f+0.5f*sinf((i/(float)Segments)*2*pi*12-Now*2.5f);
		for(int k = 0; k < 2; k++)
		{
			const float Width = k == 0 ? 14.0f : 3.5f;
			const float Strength = k == 0 ? 0.10f+0.08f*Pulse : 0.45f+0.45f*Dash;
			const vec2 a0 = Shape.m_Pos+A*Radius, a1 = Shape.m_Pos+A*(Radius-Width);
			const vec2 b0 = Shape.m_Pos+B*Radius, b1 = Shape.m_Pos+B*(Radius-Width);
			Graphics()->SetColor(Color.r*Strength, Color.g*Strength, Color.b*Strength, Strength);
			IGraphics::CFreeformItem Item(a0.x, a0.y, b0.x, b0.y, a1.x, a1.y, b1.x, b1.y);
			Graphics()->QuadsDrawFreeform(&Item, 1);
		}
	}
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	Graphics()->QuadsEnd();
}

void CItems::RenderAeEffect(const CNetObj_AeEffect *pCurrent)
{
	const float Time = AeSeconds(Client(), pCurrent->m_StartTick);
	const vec2 Pos(pCurrent->m_X, pCurrent->m_Y);
	const vec2 From(pCurrent->m_FromX, pCurrent->m_FromY);
	const float Length = distance(Pos, From);
	const vec2 Dir = Length > 0.1f ? (Pos-From)/Length : vec2(1, 0);
	const vec2 Side(Dir.y, -Dir.x);
	if(Time < 0)
		return;

	CAeEffects *pEffects = m_pClient->m_pAeEffects;
	const bool New = Time < 0.2f && pEffects->IsNew(pCurrent->m_StartTick, pCurrent->m_X, pCurrent->m_Y);

	Graphics()->BlendNormal();
	Graphics()->TextureSet(g_pData->m_aImages[IMAGE_ANNOEULAN].m_Id);
	Graphics()->QuadsBegin();
	if(pCurrent->m_Type == AEEFFECT_SNIPER)
	{
		if(New)
			pEffects->SniperHit(From, Pos);
		// a wide glow, the ray and a white core which gets thin
		const float a = 1.0f-clamp(Time/0.38f, 0.0f, 1.0f);
		AeBeam(From, Pos, 14.0f, 26.0f, vec3(1.0f, 0.16f, 0.12f), 0.75f*a, 0.15f);
		AeBeam(From, Pos, 4.0f*a+1.0f, 9.0f*a+1.5f, vec3(1.0f, 0.30f, 0.22f), a, 0.7f);
		AeBeam(From, Pos, 1.5f*a+0.5f, 4.5f*a+0.8f, vec3(1.0f, 0.96f, 0.90f), a, 1.0f);
		// light runs along the ray to the target
		const float t = Time/0.09f;
		if(t < 1.0f)
			AeGlow(mix(From, Pos, t), 90.0f, vec3(1.0f, 0.72f, 0.45f), 0.9f);
		// flare at the impact
		RenderTools()->SelectSprite(SPRITE_AE_FLASH);
		Graphics()->QuadsSetRotation(pCurrent->m_StartTick);
		Graphics()->SetColor(a*a, 0.72f*a*a, 0.42f*a*a, 0.3f*a*a);
		IGraphics::CQuadItem Impact(Pos.x, Pos.y, 86.0f*(1.2f-0.2f*a), 86.0f*(1.2f-0.2f*a));
		Graphics()->QuadsDraw(&Impact, 1);
		Graphics()->QuadsSetRotation(0);
	}
	else if(pCurrent->m_Type == AEEFFECT_HEAL)
	{
		if(New)
			pEffects->Heal(Pos);
		const float a = 1.0f-clamp(Time/0.3f, 0.0f, 1.0f);
		// two rays wind around each other, starting at the muzzle
		const vec2 Start = From+Dir*min(64.0f, Length*0.5f);
		const float RayLength = distance(Pos, Start);
		const float Now = Client()->LocalTime();
		AeBeam(Start, Pos, 14.0f, 22.0f, vec3(0.10f, 0.95f, 0.55f), 0.55f*a, 0.1f);
		const int Segments = clamp((int)(RayLength/16.0f), 1, 32);
		for(int k = 0; k < 2; k++)
		{
			const float Way = k ? -1.0f : 1.0f;
			vec2 Last = Start;
			for(int i = 1; i <= Segments; i++)
			{
				const float t = i/(float)Segments;
				const vec2 p = mix(Start, Pos, t)+Side*(Way*sinf(t*RayLength*0.05f-Now*16.0f)*8.0f*sinf(t*pi));
				AeBeam(Last, p, 5.0f, 5.0f, vec3(0.20f, 1.0f, 0.62f), a, 0.5f);
				Last = p;
			}
		}
		AeBeam(Start, Pos, 3.5f, 3.5f, vec3(0.92f, 1.0f, 0.96f), a, 0.9f);
		// crosses run along the ray
		RenderTools()->SelectSprite(SPRITE_AE_CROSS);
		Graphics()->SetColor(a, a, a, a);
		for(int i = 0; i < 3; i++)
		{
			const float t = fmodf(Now*1.9f+i/3.0f, 1.0f);
			const vec2 p = mix(Start, Pos, t);
			const float Size = 10.0f+8.0f*sinf(t*pi);
			IGraphics::CQuadItem Cross(p.x, p.y, Size, Size);
			Graphics()->QuadsDraw(&Cross, 1);
		}
		AeGlow(Pos, 90.0f, vec3(0.15f, 1.0f, 0.58f), 0.6f*a);
	}
	else
	{
		if(New)
			pEffects->Wave(From, Dir);
		// shock wave: four crescents of light run through the cone
		for(int i = 0; i < 4; i++)
		{
			const float t = (Time-i*0.045f)/0.30f;
			if(t < 0 || t > 1)
				continue;
			const float a = (1.0f-t*t)*(1.0f-i*0.17f);
			const float Reach = 40.0f+(Length-40.0f)*t;
			const float Size = 44.0f+Reach*1.15f;
			const vec2 p = From+Dir*(Reach-Size*0.2f);
			if(i == 0)
				AeGlow(p, Size*1.5f, vec3(0.20f, 0.58f, 1.0f), 0.65f*a);
			RenderTools()->SelectSprite(SPRITE_AE_WAVE);
			Graphics()->QuadsSetRotation(angle(Dir));
			Graphics()->SetColor(a, a, a, 0.55f*a);
			IGraphics::CQuadItem Wave(p.x, p.y, Size/2, Size);
			Graphics()->QuadsDraw(&Wave, 1);
		}
		Graphics()->QuadsSetRotation(0);
	}
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	Graphics()->QuadsEnd();
}

void CItems::OnRender()
{
	if(Client()->State() < IClient::STATE_ONLINE)
		return;

	if(m_pClient->m_Snap.m_pAeZone)
		RenderAeZone(m_pClient->m_Snap.m_pAeZone);

	int Num = Client()->SnapNumItems(IClient::SNAP_CURRENT);
	for(int i = 0; i < Num; i++)
	{
		IClient::CSnapItem Item;
		const void *pData = Client()->SnapGetItem(IClient::SNAP_CURRENT, i, &Item);

		if(Item.m_Type == NETOBJTYPE_PROJECTILE)
		{
			RenderProjectile((const CNetObj_Projectile *)pData, Item.m_ID);
		}
		else if(Item.m_Type == NETOBJTYPE_PICKUP)
		{
			const void *pPrev = Client()->SnapFindItem(IClient::SNAP_PREV, Item.m_Type, Item.m_ID);
			if(pPrev)
				RenderPickup((const CNetObj_Pickup *)pPrev, (const CNetObj_Pickup *)pData);
		}
		else if(Item.m_Type == NETOBJTYPE_LASER)
		{
			RenderLaser((const CNetObj_Laser *)pData);
		}
		else if(Item.m_Type == NETOBJTYPE_AETURRET)
		{
			const void *pPrev = Client()->SnapFindItem(IClient::SNAP_PREV, Item.m_Type, Item.m_ID);
			RenderAeTurret((const CNetObj_AeTurret *)(pPrev ? pPrev : pData), (const CNetObj_AeTurret *)pData);
		}
		else if(Item.m_Type == NETOBJTYPE_AEMINE)
		{
			const void *pPrev = Client()->SnapFindItem(IClient::SNAP_PREV, Item.m_Type, Item.m_ID);
			RenderAeMine((const CNetObj_AeMine *)(pPrev ? pPrev : pData), (const CNetObj_AeMine *)pData, Item.m_ID);
		}
		else if(Item.m_Type == NETOBJTYPE_AECLOUD)
		{
			RenderAeCloud((const CNetObj_AeCloud *)pData, Item.m_ID);
		}
		else if(Item.m_Type == NETOBJTYPE_AEEFFECT)
		{
			RenderAeEffect((const CNetObj_AeEffect *)pData);
		}
	}

	// poisoned players drip
	for(int i = 0; i < MAX_CLIENTS; i++)
		if(m_pClient->AeIsPoisoned(i) && m_pClient->m_Snap.m_aCharacters[i].m_Active)
		{
			const vec2 At = m_pClient->m_Snap.m_aCharacters[i].m_Position+vec2((frandom()-0.5f)*44.0f, (frandom()-0.5f)*36.0f);
			if(m_pClient->m_pAeEffects->Chance(16.0f))
				m_pClient->m_pAeEffects->Float(SPRITE_AE_BUBBLE, At, vec2(0, -55.0f), 7.0f+frandom()*8.0f, vec3(0.68f, 1.0f, 0.25f), 0.5f+frandom()*0.5f);
			if(m_pClient->m_pAeEffects->Chance(5.0f))
				m_pClient->m_pAeEffects->Smoke(At, vec2(0, -30.0f), 10.0f, 1, 40.0f, vec3(0.55f, 0.90f, 0.25f), 0.28f);
		}

	// render flag
	for(int i = 0; i < Num; i++)
	{
		IClient::CSnapItem Item;
		const void *pData = Client()->SnapGetItem(IClient::SNAP_CURRENT, i, &Item);

		if(Item.m_Type == NETOBJTYPE_FLAG)
		{
			const void *pPrev = Client()->SnapFindItem(IClient::SNAP_PREV, Item.m_Type, Item.m_ID);
			if (pPrev)
			{
				const void *pPrevGameDataFlag = Client()->SnapFindItem(IClient::SNAP_PREV, NETOBJTYPE_GAMEDATAFLAG, m_pClient->m_Snap.m_GameDataFlagSnapID);
				RenderFlag(static_cast<const CNetObj_Flag *>(pPrev), static_cast<const CNetObj_Flag *>(pData),
							static_cast<const CNetObj_GameDataFlag *>(pPrevGameDataFlag), m_pClient->m_Snap.m_pGameDataFlag);
			}
		}
	}
}

