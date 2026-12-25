/* AnnoeuLan Edition - light, sparks and smoke of the class weapons */
#ifndef GAME_CLIENT_COMPONENTS_AE_EFFECTS_H
#define GAME_CLIENT_COMPONENTS_AE_EFFECTS_H
#include <base/vmath.h>
#include <game/client/component.h>

// a part of a weapon which shines by itself
struct CAeLight
{
	float m_X, m_Y; // from the centre of the picture, y goes down
	float m_Size;
	float m_Speed; // of the pulse, 0 for a steady light
	vec3 m_Color;
};

// All particles share one texture and are drawn at once. Their number is limited,
// so the effects can't slow down the game, no matter how many players shoot.
class CAeEffects : public CComponent
{
	enum
	{
		MAX_PARTICLES=768,
		NUM_SEEN=64,
	};

	struct CParticle
	{
		vec2 m_Pos;
		vec2 m_Vel;
		vec3 m_Color;
		float m_Alpha;
		float m_Life;
		float m_LifeSpan;
		float m_StartSize;
		float m_EndSize;
		float m_Rot;
		float m_RotSpeed;
		float m_Gravity;
		float m_Drag;
		short m_Sprite;
		bool m_Glow; // additive
		bool m_Streak; // long, in the direction of the movement
		bool m_Solid; // bounces off the walls
	};

	CParticle m_aParticles[MAX_PARTICLES];
	int m_NumParticles;

	struct CSeen
	{
		int m_Tick, m_X, m_Y;
	} m_aSeen[NUM_SEEN];
	int m_NextSeen;
	int m_aLastShot[MAX_CLIENTS];

	bool Paused() const;
	CParticle *Add(int Sprite, vec2 Pos, vec2 Vel, vec3 Color, float LifeSpan, float StartSize, float EndSize, bool Glow);
	void Render(bool Glow);

public:
	CAeEffects();

	virtual void OnReset();
	virtual void OnRender();

	// true now and then, on average PerSecond times
	bool Chance(float PerSecond) const;
	// true for the first call only
	bool IsNew(int StartTick, int x, int y);

	void Glow(vec2 Pos, float Size, vec3 Color, float LifeSpan);
	void Ring(vec2 Pos, float From, float To, vec3 Color, float LifeSpan);
	void Sparks(vec2 Pos, vec2 Dir, float Spread, int Num, float Speed, float Size, vec3 Color, float Gravity=500.0f);
	void Smoke(vec2 Pos, vec2 Vel, float Spread, int Num, float Size, vec3 Color, float Alpha);
	void Shards(vec2 Pos, int Num, float Speed);
	void Float(int Sprite, vec2 Pos, vec2 Vel, float Size, vec3 Color, float LifeSpan);

	void Shot(int ClientID, int AttackTick, int Weapon, vec2 Muzzle, vec2 Dir);
	void SniperHit(vec2 From, vec2 To);
	void Heal(vec2 Pos);
	void Wave(vec2 Pos, vec2 Dir);
	void WorldSound(int SoundID, vec2 Pos); // the sounds tell what happened and where

	// lights of the weapon of a class: in the hand (world units) and in the class menu (pixels of the picture)
	static int WeaponLights(int Class, const CAeLight **ppLights);
	static int ArtLights(int Class, const CAeLight **ppLights);
	static float Pulse(const CAeLight *pLight, float Time);
};

#endif
