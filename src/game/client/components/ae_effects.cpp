/* AnnoeuLan Edition - light, sparks and smoke of the class weapons */
#include <base/math.h>
#include <engine/demo.h>
#include <engine/graphics.h>
#include <generated/protocol.h>
#include <generated/client_data.h>

#include <game/annoeulan.h>
#include <game/client/ae_theme.h>
#include <game/client/gameclient.h>
#include <game/client/render.h>
#include <game/collision.h>

#include "ae_effects.h"

static const vec3 FIRE(1.0f, 0.58f, 0.18f);
static const vec3 LASER(1.0f, 0.24f, 0.18f);
static const vec3 HEAL(0.18f, 1.0f, 0.60f);
static const vec3 TOXIC(0.50f, 1.0f, 0.12f);
static const vec3 WAVE(0.25f, 0.65f, 1.0f);

static vec2 RandomDir() { return direction(frandom()*2*pi); }

CAeEffects::CAeEffects()
{
	OnReset();
}

void CAeEffects::OnReset()
{
	m_NumParticles = 0;
	m_NextSeen = 0;
	mem_zero(m_aSeen, sizeof(m_aSeen));
	mem_zero(m_aLastShot, sizeof(m_aLastShot));
}

bool CAeEffects::Paused() const
{
	if(Client()->State() == IClient::STATE_DEMOPLAYBACK)
		return DemoPlayer()->BaseInfo()->m_Paused;
	return !m_pClient->m_Snap.m_pGameData || m_pClient->m_Snap.m_pGameData->m_GameStateFlags&GAMESTATEFLAG_PAUSED;
}

bool CAeEffects::Chance(float PerSecond) const
{
	return !Paused() && frandom() < PerSecond*Client()->RenderFrameTime();
}

bool CAeEffects::IsNew(int StartTick, int x, int y)
{
	for(int i = 0; i < NUM_SEEN; i++)
		if(m_aSeen[i].m_Tick == StartTick && m_aSeen[i].m_X == x && m_aSeen[i].m_Y == y)
			return false;
	m_aSeen[m_NextSeen].m_Tick = StartTick;
	m_aSeen[m_NextSeen].m_X = x;
	m_aSeen[m_NextSeen].m_Y = y;
	m_NextSeen = (m_NextSeen+1)%NUM_SEEN;
	return true;
}

CAeEffects::CParticle *CAeEffects::Add(int Sprite, vec2 Pos, vec2 Vel, vec3 Color, float LifeSpan, float StartSize, float EndSize, bool Glow)
{
	// the last one is reused when it's full
	CParticle *p = &m_aParticles[m_NumParticles < MAX_PARTICLES ? m_NumParticles++ : MAX_PARTICLES-1];
	p->m_Pos = Pos;
	p->m_Vel = Vel;
	p->m_Color = Color;
	p->m_Alpha = 1.0f;
	p->m_Life = 0.0f;
	p->m_LifeSpan = LifeSpan;
	p->m_StartSize = StartSize;
	p->m_EndSize = EndSize;
	p->m_Rot = 0.0f;
	p->m_RotSpeed = 0.0f;
	p->m_Gravity = 0.0f;
	p->m_Drag = 0.0f;
	p->m_Sprite = Sprite;
	p->m_Glow = Glow;
	p->m_Streak = false;
	p->m_Solid = false;
	return p;
}

void CAeEffects::Glow(vec2 Pos, float Size, vec3 Color, float LifeSpan)
{
	Add(SPRITE_AE_GLOW, Pos, vec2(0, 0), Color, LifeSpan, Size, Size*0.7f, true);
}

void CAeEffects::Ring(vec2 Pos, float From, float To, vec3 Color, float LifeSpan)
{
	Add(SPRITE_AE_RING, Pos, vec2(0, 0), Color, LifeSpan, From, To, true);
}

void CAeEffects::Sparks(vec2 Pos, vec2 Dir, float Spread, int Num, float Speed, float Size, vec3 Color, float Gravity)
{
	const float Angle = angle(Dir);
	for(int i = 0; i < Num; i++)
	{
		const vec2 Vel = direction(Angle+(frandom()-0.5f)*Spread)*(Speed*(0.35f+0.65f*frandom()));
		CParticle *p = Add(SPRITE_AE_SPARK, Pos, Vel, mix(Color, vec3(1, 1, 1), frandom()*0.45f), 0.18f+frandom()*0.32f, Size*(0.7f+0.6f*frandom()), Size*0.2f, true);
		p->m_Gravity = Gravity;
		p->m_Drag = 2.5f;
		p->m_Streak = true;
		p->m_Solid = true;
	}
}

void CAeEffects::Smoke(vec2 Pos, vec2 Vel, float Spread, int Num, float Size, vec3 Color, float Alpha)
{
	for(int i = 0; i < Num; i++)
	{
		CParticle *p = Add(random_int()%2 ? SPRITE_AE_SMOKE1 : SPRITE_AE_SMOKE2, Pos, Vel*(0.4f+0.6f*frandom())+RandomDir()*(Spread*frandom()),
			Color, 0.45f+frandom()*0.55f, Size*0.45f, Size*(0.9f+0.5f*frandom()), false);
		p->m_Alpha = Alpha;
		p->m_Rot = frandom()*2*pi;
		p->m_RotSpeed = (frandom()-0.5f)*2.5f;
		p->m_Gravity = -70.0f;
		p->m_Drag = 3.0f;
	}
}

void CAeEffects::Shards(vec2 Pos, int Num, float Speed)
{
	for(int i = 0; i < Num; i++)
	{
		vec2 Vel = RandomDir()*(Speed*(0.4f+0.6f*frandom()));
		Vel.y -= Speed*0.35f;
		CParticle *p = Add(SPRITE_AE_SHARD, Pos, Vel, vec3(1, 1, 1), 0.6f+frandom()*0.5f, 9.0f+frandom()*8.0f, 6.0f, false);
		p->m_Rot = frandom()*2*pi;
		p->m_RotSpeed = (frandom()-0.5f)*24.0f;
		p->m_Gravity = 1100.0f;
		p->m_Drag = 0.6f;
		p->m_Solid = true;
	}
}

void CAeEffects::Float(int Sprite, vec2 Pos, vec2 Vel, float Size, vec3 Color, float LifeSpan)
{
	CParticle *p = Add(Sprite, Pos, Vel, Color, LifeSpan, Size*0.6f, Size, false);
	p->m_Drag = 1.2f;
}

void CAeEffects::Shot(int ClientID, int AttackTick, int Weapon, vec2 Muzzle, vec2 Dir)
{
	if(ClientID < 0 || ClientID >= MAX_CLIENTS || m_aLastShot[ClientID] == AttackTick)
		return;
	m_aLastShot[ClientID] = AttackTick;

	switch(Weapon)
	{
	case WEAPON_SNIPER:
		Glow(Muzzle, 170.0f, FIRE*0.9f, 0.16f);
		Sparks(Muzzle, Dir, 0.6f, 12, 900.0f, 20.0f, FIRE);
		Smoke(Muzzle, Dir*130.0f, 40.0f, 4, 30.0f, vec3(0.92f, 0.92f, 0.95f), 0.45f);
		break;
	case WEAPON_MEDIC:
		Glow(Muzzle, 80.0f, HEAL*0.8f, 0.18f);
		Sparks(Muzzle, Dir, 0.9f, 4, 380.0f, 13.0f, HEAL, 0.0f);
		break;
	case WEAPON_SUPPORT:
		Glow(Muzzle, 130.0f, FIRE*0.8f, 0.16f);
		Sparks(Muzzle, Dir, 0.8f, 9, 620.0f, 17.0f, FIRE);
		Smoke(Muzzle, Dir*170.0f, 55.0f, 6, 38.0f, vec3(0.80f, 0.79f, 0.78f), 0.55f);
		break;
	case WEAPON_CHEMIST:
		Glow(Muzzle, 115.0f, TOXIC*0.8f, 0.20f);
		Smoke(Muzzle, Dir*140.0f, 45.0f, 3, 30.0f, vec3(0.62f, 0.95f, 0.30f), 0.40f);
		for(int i = 0; i < 7; i++)
		{
			CParticle *p = Add(SPRITE_AE_BUBBLE, Muzzle, direction(angle(Dir)+(frandom()-0.5f)*0.9f)*(180.0f+frandom()*320.0f), vec3(0.68f, 1.0f, 0.25f), 0.35f+frandom()*0.35f, 9.0f+frandom()*8.0f, 3.0f, false);
			p->m_Gravity = 700.0f;
			p->m_Drag = 1.5f;
			p->m_Solid = true;
		}
		break;
	case WEAPON_ASSAULT:
		Glow(Muzzle, 180.0f, WAVE*0.9f, 0.22f);
		Ring(Muzzle, 16.0f, 120.0f, WAVE*0.8f, 0.22f);
		Sparks(Muzzle, Dir, 1.3f, 14, 950.0f, 20.0f, WAVE, 0.0f);
		break;
	}
}

void CAeEffects::SniperHit(vec2 From, vec2 To)
{
	const float Length = distance(From, To);
	const vec2 Dir = Length > 1.0f ? (To-From)/Length : vec2(1, 0);
	Glow(To, 150.0f, LASER, 0.22f);
	Ring(To, 10.0f, 92.0f, vec3(1.0f, 0.62f, 0.36f), 0.26f);
	Sparks(To, -Dir, 2.4f, 14, 620.0f, 18.0f, FIRE);
	Smoke(To, -Dir*70.0f, 45.0f, 3, 30.0f, vec3(0.85f, 0.84f, 0.84f), 0.45f);
	// thin smoke stays on the way of the bullet
	const int Num = clamp((int)(Length/70.0f), 1, 14);
	for(int i = 0; i < Num; i++)
	{
		CParticle *p = Add(SPRITE_AE_SMOKE1, mix(From, To, (i+frandom())/Num), Dir*25.0f, vec3(1.0f, 0.86f, 0.84f), 0.5f+frandom()*0.4f, 7.0f, 24.0f, false);
		p->m_Alpha = 0.32f;
		p->m_Rot = frandom()*2*pi;
		p->m_Gravity = -40.0f;
	}
}

void CAeEffects::Heal(vec2 Pos)
{
	Glow(Pos, 120.0f, HEAL*0.7f, 0.28f);
	Ring(Pos, 34.0f, 92.0f, HEAL*0.7f, 0.34f);
	for(int i = 0; i < 3; i++)
		Float(SPRITE_AE_CROSS, Pos+vec2((frandom()-0.5f)*58.0f, -4.0f-frandom()*24.0f), vec2((frandom()-0.5f)*30.0f, -95.0f-frandom()*60.0f), 14.0f+frandom()*10.0f, vec3(1, 1, 1), 0.6f+frandom()*0.35f);
}

void CAeEffects::Wave(vec2 Pos, vec2 Dir)
{
	// air which is carried along
	const vec2 Side(-Dir.y, Dir.x);
	for(int i = 0; i < 14; i++)
	{
		const float t = (frandom()-0.5f)*2.0f;
		CParticle *p = Add(SPRITE_AE_SPARK, Pos+Dir*(50.0f+frandom()*60.0f)+Side*(t*40.0f), (Dir+Side*(t*0.45f))*(620.0f+frandom()*420.0f), mix(WAVE, vec3(1, 1, 1), frandom()*0.6f)*0.8f, 0.22f+frandom()*0.20f, 34.0f, 16.0f, true);
		p->m_Drag = 2.0f;
		p->m_Streak = true;
	}
	Smoke(Pos+Dir*70.0f, Dir*330.0f, 80.0f, 4, 40.0f, vec3(0.80f, 0.92f, 1.0f), 0.30f);
}

void CAeEffects::WorldSound(int SoundID, vec2 Pos)
{
	switch(SoundID)
	{
	case SOUND_AE_MINE_EXPLODE:
		Glow(Pos, 330.0f, FIRE, 0.30f);
		Glow(Pos, 170.0f, vec3(1.0f, 0.85f, 0.6f), 0.16f);
		Ring(Pos, 30.0f, 250.0f, vec3(1.0f, 0.66f, 0.30f), 0.32f);
		Sparks(Pos, vec2(0, -1), 2*pi, 24, 1000.0f, 26.0f, FIRE);
		Smoke(Pos, vec2(0, -60.0f), 210.0f, 8, 84.0f, vec3(0.40f, 0.38f, 0.40f), 0.60f);
		Shards(Pos, 7, 620.0f);
		break;
	case SOUND_AE_TURRET_BREAK:
		Glow(Pos, 260.0f, FIRE, 0.28f);
		Ring(Pos, 24.0f, 170.0f, FIRE, 0.28f);
		Sparks(Pos, vec2(0, -1), 2*pi, 18, 800.0f, 22.0f, FIRE);
		Smoke(Pos, vec2(0, -60.0f), 140.0f, 6, 66.0f, vec3(0.35f, 0.34f, 0.36f), 0.65f);
		Shards(Pos, 11, 560.0f);
		break;
	case SOUND_AE_TURRET_BUILD:
		Glow(Pos, 150.0f, FIRE*0.7f, 0.35f);
		Ring(Pos, 20.0f, 130.0f, FIRE*0.8f, 0.35f);
		Sparks(Pos, vec2(0, -1), 2.6f, 12, 520.0f, 16.0f, FIRE);
		break;
	case SOUND_AE_MINE_LAND:
		Smoke(Pos, vec2(0, 0), 70.0f, 4, 22.0f, vec3(0.88f, 0.85f, 0.80f), 0.45f);
		break;
	case SOUND_AE_MINE_ARM:
		Glow(Pos, 70.0f, LASER*0.8f, 0.30f);
		Ring(Pos, 12.0f, 74.0f, LASER, 0.40f);
		break;
	case SOUND_AE_TOXIC_SPLASH:
		Glow(Pos, 200.0f, TOXIC*0.7f, 0.30f);
		Ring(Pos, 20.0f, 150.0f, TOXIC*0.55f, 0.28f);
		Smoke(Pos, vec2(0, -50.0f), 110.0f, 5, 62.0f, vec3(0.55f, 0.90f, 0.25f), 0.42f);
		for(int i = 0; i < 13; i++)
		{
			vec2 Vel = RandomDir()*(120.0f+frandom()*360.0f);
			Vel.y -= 170.0f;
			CParticle *p = Add(SPRITE_AE_BUBBLE, Pos+vec2(0, -6.0f), Vel, vec3(0.66f, 1.0f, 0.22f), 0.4f+frandom()*0.45f, 11.0f+frandom()*11.0f, 4.0f, false);
			p->m_Gravity = 900.0f;
			p->m_Drag = 1.0f;
			p->m_Solid = true;
		}
		break;
	}
}

void CAeEffects::Render(bool Glow)
{
	for(int i = 0; i < m_NumParticles; i++)
	{
		const CParticle *p = &m_aParticles[i];
		if(p->m_Glow != Glow)
			continue;
		const float a = p->m_Life/p->m_LifeSpan;
		const float Alpha = p->m_Alpha*(1.0f-a*a);
		// rings and flashes are fast at the beginning
		const float Size = mix(p->m_StartSize, p->m_EndSize, 1.0f-(1.0f-a)*(1.0f-a));
		RenderTools()->SelectSprite(p->m_Sprite);
		// the texture is premultiplied, see AE_LIGHT_ALPHA
		Graphics()->SetColor(p->m_Color.r*Alpha, p->m_Color.g*Alpha, p->m_Color.b*Alpha, Glow ? Alpha*AE_LIGHT_ALPHA : Alpha);
		Graphics()->QuadsSetRotation(p->m_Streak ? angle(p->m_Vel) : p->m_Rot);
		IGraphics::CQuadItem Quad(p->m_Pos.x, p->m_Pos.y, p->m_Streak ? Size*2.0f : Size, p->m_Streak ? Size*0.4f : Size);
		Graphics()->QuadsDraw(&Quad, 1);
	}
}

void CAeEffects::OnRender()
{
	if(Client()->State() < IClient::STATE_ONLINE || !m_NumParticles)
		return;

	if(!Paused())
	{
		float Time = min(Client()->RenderFrameTime(), 0.1f);
		if(Client()->State() == IClient::STATE_DEMOPLAYBACK)
			Time *= DemoPlayer()->BaseInfo()->m_Speed;
		for(int i = 0; i < m_NumParticles; i++)
		{
			CParticle *p = &m_aParticles[i];
			p->m_Life += Time;
			if(p->m_Life >= p->m_LifeSpan)
			{
				m_aParticles[i--] = m_aParticles[--m_NumParticles];
				continue;
			}
			p->m_Vel.y += p->m_Gravity*Time;
			p->m_Vel *= max(0.0f, 1.0f-p->m_Drag*Time);
			p->m_Rot += p->m_RotSpeed*Time;
			if(p->m_Solid && Time > 0.0f)
			{
				vec2 Move = p->m_Vel*Time;
				Collision()->MovePoint(&p->m_Pos, &Move, 0.45f, NULL);
				p->m_Vel = Move/Time;
			}
			else
				p->m_Pos += p->m_Vel*Time;
		}
	}

	Graphics()->BlendNormal();
	Graphics()->TextureSet(g_pData->m_aImages[IMAGE_ANNOEULAN].m_Id);
	Graphics()->QuadsBegin();
	Render(false);
	Render(true);
	Graphics()->QuadsSetRotation(0);
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	Graphics()->QuadsEnd();
}

// The positions come from the drawings in scripts/annoeulan_art.py
int CAeEffects::WeaponLights(int Class, const CAeLight **ppLights)
{
	static const CAeLight s_aaLights[NUM_AE_CLASSES][2] = {
		{{9.0f, -10.6f, 22.0f, 2.2f, LASER}, {-3.4f, -0.7f, 20.0f, 3.1f, LASER}},
		{{15.2f, 1.8f, 34.0f, 3.0f, HEAL}, {30.0f, -4.9f, 26.0f, 4.0f, HEAL}},
		{{-0.6f, 1.5f, 26.0f, 3.0f, FIRE}, {7.3f, -11.7f, 16.0f, 7.0f, LASER}},
		{{-20.0f, -12.4f, 30.0f, 7.0f, LASER}, {-2.5f, 7.3f, 20.0f, 3.0f, FIRE}},
		{{-11.2f, -5.8f, 54.0f, 2.4f, TOXIC}, {30.0f, 4.7f, 32.0f, 4.0f, TOXIC}},
		{{27.0f, -1.3f, 58.0f, 4.0f, WAVE}, {-14.6f, -0.8f, 30.0f, 4.0f, WAVE}},
	};
	*ppLights = s_aaLights[Class];
	return 2;
}

int CAeEffects::ArtLights(int Class, const CAeLight **ppLights)
{
	static const CAeLight s_aaLights[NUM_AE_CLASSES][3] = {
		{{50, -59, 110, 2.2f, LASER}, {-19, -4, 120, 3.1f, LASER}, {-162, 6, 60, 5.0f, LASER}},
		{{150, 18, 230, 3.0f, HEAL}, {292, -49, 190, 4.0f, HEAL}, {292, -49, 90, 7.0f, HEAL}},
		{{87, -50, 190, 4.0f, LASER}, {-4, -177, 170, 2.6f, FIRE}, {221, -59, 130, 5.0f, FIRE}},
		{{-167, -104, 190, 7.0f, LASER}, {-21, 61, 110, 3.0f, FIRE}, {253, -55, 210, 2.6f, FIRE}},
		{{-99, -51, 370, 2.4f, TOXIC}, {262, 41, 210, 4.0f, TOXIC}, {185, 41, 80, 5.0f, TOXIC}},
		{{241, -11, 420, 3.4f, WAVE}, {-131, -7, 170, 4.0f, WAVE}, {241, -11, 190, 6.0f, vec3(0.6f, 0.85f, 1.0f)}},
	};
	*ppLights = s_aaLights[Class];
	return 3;
}

float CAeEffects::Pulse(const CAeLight *pLight, float Time)
{
	return 0.62f+0.38f*sinf(Time*pLight->m_Speed+pLight->m_X);
}
