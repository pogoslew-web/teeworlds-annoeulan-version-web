/* AnnoeuLan Edition - who may host a game on the LAN

   The "Panneau LAN" of the AnnoeuLan server PC answers on UDP port 8302:
   question "AELAN?", answer "AELAN1 host=0" (only the server PC hosts) or "AELAN1 host=1"
   (players may host too), then " tw=N" when the server PC has the zip of release N. Without a panel on the network, everybody may host as usual. */
#ifndef ENGINE_SHARED_AE_HOSTPOLICY_H
#define ENGINE_SHARED_AE_HOSTPOLICY_H

#include <base/system.h>

class CAeHostPolicy
{
	enum
	{
		PORT=8302,
		MAX_ADDRESSES=8,
	};
	NETSOCKET m_Socket;
	bool m_Open;
	int64 m_Start;
	int64 m_LastAsk;
	int64 m_LastLocal; // an answer from the panel on this PC
	int64 m_LastAllow; // an answer from another PC: players may host
	int64 m_LastForbid; // an answer from another PC: only the server PC hosts
	char m_aaAddresses[MAX_ADDRESSES][32];
	int m_NumAddresses;
	int m_PanelBuild; // newest release on the server PC, 0: unknown
	int64 m_LastBuild;
	char m_aPanelSite[48]; // address of the site of the LAN
	bool m_TestRemote; // test on one PC (AE_HOSTTEST): every answer counts as one from another PC, it can only forbid more

	bool IsThisComputer(const NETADDR *pAddr) const;
	bool Recent(int64 Time) const;

public:
	enum
	{
		STATE_SEARCHING=0, // no answer yet, wait a moment
		STATE_FREE, // no panel on the network
		STATE_SERVER_PC, // this is the server PC
		STATE_ALLOWED, // the panel lets the players host
		STATE_FORBIDDEN, // the panel keeps hosting to the server PC
	};

	CAeHostPolicy();
	~CAeHostPolicy();
	void Init();
	void Update(); // asks the panel every 2 seconds and reads its answers, never waits
	int State() const;
	bool CanHost() const { const int s = State(); return s != STATE_FORBIDDEN && s != STATE_SEARCHING; }
	bool Forbidden() const { return State() == STATE_FORBIDDEN; }
	// the newest release the server PC offers, 0 when there is no panel or it does not say
	int PanelBuild() const { return Recent(m_LastBuild) ? m_PanelBuild : 0; }
	const char *PanelSite() const { return m_aPanelSite; }
	// waits for the answer of the panel (at most a second and a half)
	void WaitForAnswer();

	static const char *ForbiddenText() { return "Sur cette LAN, les parties se lancent depuis le PC serveur (Panneau LAN). L'organisateur peut autoriser les joueurs à héberger."; }
};

#endif
