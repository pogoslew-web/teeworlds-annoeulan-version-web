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
#include <game/client/components/effects.h>

#include <game/ae_zone.h>
#include <game/client/ae_theme.h>

#include "items.h"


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
		m_pClient->m_pEffects->AeToxicDrop(Pos, Vel*200.0f, 1.0f);
		Graphics()->BlendNormal();
		Graphics()->TextureSet(g_pData->m_aImages[IMAGE_ANNOEULAN].m_Id);
		Graphics()->QuadsBegin();
		RenderTools()->SelectSprite(SPRITE_AE_TOXIC);
		Graphics()->QuadsSetRotation(length(Vel) > 0.00001f ? angle(Vel) : 0);
		RenderTools()->DrawSprite(Pos.x, Pos.y, 44.0f);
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
	Graphics()->TextureSet(g_pData->m_aImages[pCurrent->m_Type == PICKUP_AMMO ? IMAGE_ANNOEULAN : IMAGE_GAME].m_Id);
	Graphics()->QuadsBegin();
	vec2 Pos = mix(vec2(pPrev->m_X, pPrev->m_Y), vec2(pCurrent->m_X, pCurrent->m_Y), Client()->IntraGameTick());
	float Angle = 0.0f;
	float Size = 64.0f;
	const int c[] = {
		SPRITE_PICKUP_HEALTH,
		SPRITE_PICKUP_ARMOR,
		SPRITE_PICKUP_GRENADE,
		SPRITE_PICKUP_SHOTGUN,
		SPRITE_PICKUP_LASER,
		SPRITE_PICKUP_NINJA,
		SPRITE_PICKUP_GUN,
		SPRITE_PICKUP_HAMMER,
		SPRITE_AE_CRATE
		};
	RenderTools()->SelectSprite(c[pCurrent->m_Type]);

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
	RenderTools()->SelectSprite(SPRITE_AE_TURRET_LEGS);
	IGraphics::CQuadItem Legs(Pos.x, Ground+9.5f-19.5f*LegSize, 5*Unit, 3*Unit*LegSize);
	Graphics()->QuadsDraw(&Legs, 1);

	RenderTools()->SelectSprite(SPRITE_AE_TURRET_HEAD, Left ? SPRITE_FLAG_FLIP_Y : 0);
	Graphics()->QuadsSetRotation(angle(Dir));
	IGraphics::CQuadItem Head(Pos.x-Dir.x*Recoil, Ground-35.0f+20.0f*(1.0f-LegSize)-Dir.y*Recoil, 5*Unit*HeadSize, 4*Unit*HeadSize);
	Graphics()->QuadsDraw(&Head, 1);
	Graphics()->QuadsSetRotation(0);
	Graphics()->QuadsEnd();

	if(a >= 0 && a < 1)
	{
		// muzzle flash
		Graphics()->TextureSet(g_pData->m_aImages[IMAGE_PARTICLES].m_Id);
		Graphics()->QuadsBegin();
		RenderTools()->SelectSprite(SPRITE_PART_SPLAT01+pCurrent->m_AttackTick%3);
		Graphics()->QuadsSetRotation(pCurrent->m_AttackTick);
		Graphics()->SetColor(1.0f*(1.0f-a), 0.75f*(1.0f-a), 0.2f*(1.0f-a), 1.0f-a);
		IGraphics::CQuadItem Flash(Pos.x+Dir.x*38.0f, Ground-35.0f+Dir.y*38.0f, 26, 26);
		Graphics()->QuadsDraw(&Flash, 1);
		Graphics()->QuadsEnd();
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

	Graphics()->BlendNormal();
	Graphics()->TextureSet(g_pData->m_aImages[IMAGE_ANNOEULAN].m_Id);
	Graphics()->QuadsBegin();
	Graphics()->QuadsSetRotation(Angle);
	RenderTools()->SelectSprite(SPRITE_AE_MINE);
	IGraphics::CQuadItem Mine(Center.x, Center.y, 36, 36);
	Graphics()->QuadsDraw(&Mine, 1);
	Graphics()->QuadsSetRotation(0);
	Graphics()->QuadsEnd();

	// armed mines blink
	if(pCurrent->m_Armed)
	{
		float Glow = 0.5f+0.5f*sinf(Client()->LocalTime()*9.0f+ItemID);
		Graphics()->TextureSet(g_pData->m_aImages[IMAGE_PARTICLES].m_Id);
		Graphics()->BlendAdditive();
		Graphics()->QuadsBegin();
		RenderTools()->SelectSprite(SPRITE_PART_BALL);
		Graphics()->SetColor(1.0f*Glow, 0.15f*Glow, 0.1f*Glow, Glow);
		IGraphics::CQuadItem Light(Center.x+Up.x*11.0f, Center.y+Up.y*11.0f, 26, 26);
		Graphics()->QuadsDraw(&Light, 1);
		Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
		Graphics()->QuadsEnd();
		Graphics()->BlendNormal();
	}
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
	Graphics()->SetColor(Alpha, Alpha, Alpha, Alpha);
	RenderTools()->SelectSprite(SPRITE_AE_PUDDLE);
	const float Height = (44.0f+2.0f*sinf(Client()->LocalTime()*4.0f+ItemID))*Grow;
	IGraphics::CQuadItem Puddle(Pos.x, Pos.y+8.0f-Height/2, (AE_TOXIC_RADIUS+8)*2*Grow, Height);
	Graphics()->QuadsDraw(&Puddle, 1);
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	Graphics()->QuadsEnd();

	m_pClient->m_pEffects->AeToxicDrop(Pos+vec2((frandom()-0.5f)*2*AE_TOXIC_RADIUS, -4.0f), vec2(0, -60.0f), 0.3f*Alpha);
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

	Graphics()->BlendNormal();
	if(pCurrent->m_Type == AEEFFECT_SNIPER)
	{
		const float a = 1.0f-clamp(Time/0.35f, 0.0f, 1.0f);
		const vec3 aColors[2] = {vec3(0.95f, 0.2f, 0.2f), vec3(1.0f, 0.95f, 0.85f)};
		const float aWidth[2] = {5.0f, 2.0f};
		Graphics()->TextureClear();
		Graphics()->QuadsBegin();
		for(int i = 0; i < 2; i++)
		{
			vec2 Out = Side*(aWidth[i]*a);
			Graphics()->SetColor(aColors[i].r*a, aColors[i].g*a, aColors[i].b*a, a);
			IGraphics::CFreeformItem Freeform(
				From.x-Out.x*0.4f, From.y-Out.y*0.4f, From.x+Out.x*0.4f, From.y+Out.y*0.4f,
				Pos.x-Out.x, Pos.y-Out.y, Pos.x+Out.x, Pos.y+Out.y);
			Graphics()->QuadsDrawFreeform(&Freeform, 1);
		}
		Graphics()->QuadsEnd();

		Graphics()->TextureSet(g_pData->m_aImages[IMAGE_PARTICLES].m_Id);
		Graphics()->QuadsBegin();
		RenderTools()->SelectSprite(SPRITE_PART_SPLAT01+pCurrent->m_StartTick%3);
		Graphics()->QuadsSetRotation(pCurrent->m_StartTick);
		Graphics()->SetColor(a, a*0.7f, a*0.4f, a);
		IGraphics::CQuadItem Impact(Pos.x, Pos.y, 40*a, 40*a);
		Graphics()->QuadsDraw(&Impact, 1);
		Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
		Graphics()->QuadsEnd();
	}
	else if(pCurrent->m_Type == AEEFFECT_HEAL)
	{
		const float a = 1.0f-clamp(Time/0.3f, 0.0f, 1.0f);
		// waving ray, starts at the muzzle
		const vec2 Start = From+Dir*min(64.0f, Length*0.5f);
		const float RayLength = distance(Pos, Start);
		Graphics()->TextureClear();
		Graphics()->QuadsBegin();
		const int Segments = clamp((int)(RayLength/14.0f), 1, 40);
		for(int k = 0; k < 2; k++)
		{
			const float Width = k == 0 ? 5.0f : 2.0f;
			if(k == 0)
				Graphics()->SetColor(0.24f*a, 0.84f*a, 0.59f*a, a);
			else
				Graphics()->SetColor(0.94f*a, a, 0.97f*a, a);
			for(int i = 0; i < Segments; i++)
			{
				float t0 = i/(float)Segments, t1 = (i+1)/(float)Segments;
				vec2 p0 = mix(Start, Pos, t0)+Side*(sinf(t0*RayLength*0.06f-Client()->LocalTime()*18.0f)*5.0f*sinf(t0*pi));
				vec2 p1 = mix(Start, Pos, t1)+Side*(sinf(t1*RayLength*0.06f-Client()->LocalTime()*18.0f)*5.0f*sinf(t1*pi));
				vec2 Out = Side*Width;
				IGraphics::CFreeformItem Freeform(p0.x-Out.x, p0.y-Out.y, p0.x+Out.x, p0.y+Out.y, p1.x-Out.x, p1.y-Out.y, p1.x+Out.x, p1.y+Out.y);
				Graphics()->QuadsDrawFreeform(&Freeform, 1);
			}
		}
		Graphics()->QuadsEnd();

		// crosses rise at the end of the ray
		Graphics()->TextureSet(g_pData->m_aImages[IMAGE_ANNOEULAN].m_Id);
		Graphics()->QuadsBegin();
		RenderTools()->SelectSprite(SPRITE_AE_CROSS);
		Graphics()->SetColor(a, a, a, a);
		for(int i = 0; i < 3; i++)
		{
			float Size = 22.0f-i*4.0f;
			IGraphics::CQuadItem Cross(Pos.x+(i-1)*20.0f, Pos.y-24.0f-(1.0f-a)*(24.0f+i*8.0f)-(i == 1 ? 10.0f : 0.0f), Size, Size);
			Graphics()->QuadsDraw(&Cross, 1);
		}
		Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
		Graphics()->QuadsEnd();
	}
	else
	{
		// shock wave: three arcs run through the cone
		Graphics()->TextureSet(g_pData->m_aImages[IMAGE_ANNOEULAN].m_Id);
		Graphics()->QuadsBegin();
		RenderTools()->SelectSprite(SPRITE_AE_WAVE);
		Graphics()->QuadsSetRotation(angle(Dir));
		for(int i = 0; i < 3; i++)
		{
			float t = (Time-i*0.05f)/0.28f;
			if(t < 0 || t > 1)
				continue;
			float a = 1.0f-t*t;
			float Reach = 40.0f+(Length-40.0f)*t;
			float Size = 40.0f+Reach*1.1f;
			vec2 p = From+Dir*(Reach-Size*0.2f);
			Graphics()->SetColor(a, a, a, a);
			IGraphics::CQuadItem Wave(p.x, p.y, Size/2, Size);
			Graphics()->QuadsDraw(&Wave, 1);
		}
		Graphics()->QuadsSetRotation(0);
		Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
		Graphics()->QuadsEnd();
	}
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
			m_pClient->m_pEffects->AeToxicDrop(m_pClient->m_Snap.m_aCharacters[i].m_Position+vec2((frandom()-0.5f)*40.0f, (frandom()-0.5f)*40.0f), vec2(0, -30.0f), 0.35f);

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

