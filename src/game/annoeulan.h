/* AnnoeuLan Edition - class mode definitions shared by the client and the server */
#ifndef GAME_ANNOEULAN_H
#define GAME_ANNOEULAN_H

#include <base/system.h>
#include <generated/protocol.h>

enum
{
	AE_CLASS_SNIPER=0,
	AE_CLASS_MEDIC,
	AE_CLASS_ENGINEER,
	AE_CLASS_SUPPORT,
	AE_CLASS_CHEMIST,
	AE_CLASS_ASSAULT,
	NUM_AE_CLASSES,

	// set in the client version, so the server knows that the client has the class mode
	AE_CLIENT_FLAG=0x10000,

	// mine placement
	AE_SIDE_FLOOR=0,
	AE_SIDE_CEILING,
	AE_SIDE_LEFT, // attached to a wall on the left
	AE_SIDE_RIGHT,

	// balancing, times are in milliseconds
	AE_SNIPER_REACH=1400,
	AE_HEAL_REACH=420,
	AE_HEAL_AIM_RADIUS=45,
	AE_TURRET_HEALTH=10,
	AE_TURRET_REACH=480,
	AE_TURRET_DELAY=350,
	AE_TURRET_BUILDTIME=500,
	AE_MINE_MAX=3,
	AE_MINE_RADIUS=75,
	AE_MINE_ARMTIME=700,
	AE_TOXIC_RADIUS=80,
	AE_TOXIC_DURATION=4000,
	AE_POISON_DURATION=3000,
	AE_POISON_INTERVAL=1000,
	AE_WAVE_REACH=270,
	AE_CHANGE_DELAY=3000, // between two class changes during a life
	AE_CHOICE_TIME=15, // seconds to choose a class before the first spawn

	// CNetObj_AePlayer::m_Status = recharge progress in percent | deployed objects<<8
	AE_STATUS_DEPLOYED_SHIFT=8,
};

// strength of the slow down of poisoned players
#define AE_SLOW_FACTOR 0.55f

struct CAeClassInfo
{
	const char *m_pName;
	const char *m_pCommand;
	const char *m_pWeapon;
	const char *m_pDescription1;
	const char *m_pDescription2;
	int m_RechargeTime; // time to get one unit of ammunition back
	float m_aColor[3];
};

static const CAeClassInfo gs_aAeClasses[NUM_AE_CLASSES] = {
	{"Sniper", "sniper", "Fusil de précision", "Tir puissant et précis.", "Idéal pour les longues distances.", 4000, {0.96f, 0.45f, 0.45f}},
	{"Médecin", "medecin", "Pistolet de soin", "Soigne les coéquipiers à distance.", "Un rayon simple et efficace.", 700, {0.60f, 0.92f, 0.62f}},
	{"Ingénieur", "ingenieur", "Tourelle déployable", "Déploie une tourelle automatique", "pour couvrir une zone.", 10000, {1.00f, 0.61f, 0.30f}},
	{"Soutien", "soutien", "Lance-mine", "Lance des mines de proximité.", "Idéal pour contrôler des zones clés.", 5000, {0.99f, 0.80f, 0.32f}},
	{"Chimiste", "chimiste", "Lanceur toxique", "Projette des éclaboussures toxiques.", "Ralentit et affaiblit les ennemis.", 1800, {0.47f, 0.85f, 0.40f}},
	{"Assaut", "assaut", "Canon de répulsion", "Repousse avec une onde de choc.", "Parfait pour le contrôle de terrain.", 1500, {0.49f, 0.75f, 1.00f}},
};

inline int AeClassWeapon(int Class) { return WEAPON_SNIPER+Class; }
inline bool AeIsClassWeapon(int Weapon) { return Weapon >= WEAPON_SNIPER && Weapon <= WEAPON_ASSAULT; }

// accepts the command names, the names with accents, english names and the numbers 1 to 6
inline int AeFindClass(const char *pName)
{
	static const char *s_apAliases[NUM_AE_CLASSES][2] = {
		{"tireur", "sniper"}, {"médecin", "medic"}, {"ingénieur", "engineer"}, {"support", "mine"}, {"chemist", "toxique"}, {"assault", "repulsion"}
	};
	for(int i = 0; i < NUM_AE_CLASSES; i++)
	{
		if(str_comp_nocase(pName, gs_aAeClasses[i].m_pCommand) == 0 || str_comp_nocase(pName, gs_aAeClasses[i].m_pName) == 0 ||
			str_comp_nocase(pName, s_apAliases[i][0]) == 0 || str_comp_nocase(pName, s_apAliases[i][1]) == 0 ||
			(pName[0] == '1'+i && pName[1] == 0))
			return i;
	}
	return -1;
}

#endif
