/* AnnoeuLan Edition - who may host a game on the LAN, see ae_hostpolicy.h */
#include "ae_hostpolicy.h"
#include "ae_process.h"

#include <stdlib.h>

enum
{
	ASK_INTERVAL=2, // seconds
	FORGET=7, // seconds without an answer: the panel is gone
	SEARCH_TIME=1500, // milliseconds to wait for the first answer
};

CAeHostPolicy::CAeHostPolicy() : m_Open(false), m_Start(0), m_LastAsk(0), m_LastLocal(0), m_LastAllow(0), m_LastForbid(0), m_NumAddresses(0), m_PanelBuild(0), m_LastBuild(0), m_TestRemote(false)
{
	m_aPanelSite[0] = 0;
	mem_zero(&m_Socket, sizeof(m_Socket));
}

CAeHostPolicy::~CAeHostPolicy()
{
	if(m_Open)
		net_udp_close(m_Socket);
}

void CAeHostPolicy::Init()
{
	if(m_Open)
		return;
#if defined(CONF_PLATFORM_WEB)
	return; // see State()
#endif
	NETADDR Bind;
	mem_zero(&Bind, sizeof(Bind));
	Bind.type = NETTYPE_IPV4;
	m_Socket = net_udp_create(Bind, 0);
	m_TestRemote = getenv("AE_HOSTTEST") != 0;
	m_Open = m_Socket.type != NETTYPE_INVALID;
	m_NumAddresses = AeLocalAddresses(m_aaAddresses, MAX_ADDRESSES);
	m_Start = time_get();
}

bool CAeHostPolicy::IsThisComputer(const NETADDR *pAddr) const
{
	if(m_TestRemote)
		return false;
	if(pAddr->ip[0] == 127)
		return true;
	char aBuf[32];
	str_format(aBuf, sizeof(aBuf), "%d.%d.%d.%d", pAddr->ip[0], pAddr->ip[1], pAddr->ip[2], pAddr->ip[3]);
	for(int i = 0; i < m_NumAddresses; i++)
		if(str_comp(m_aaAddresses[i], aBuf) == 0)
			return true;
	return false;
}

bool CAeHostPolicy::Recent(int64 Time) const
{
	return Time && time_get() < Time+FORGET*time_freq();
}

void CAeHostPolicy::Update()
{
	if(!m_Open)
		return;
	const int64 Now = time_get();
	if(!m_LastAsk || Now > m_LastAsk+ASK_INTERVAL*time_freq())
	{
		m_LastAsk = Now;
		static const char s_aAsk[] = "AELAN?";
		NETADDR Addr;
		// the panel of this PC
		net_addr_from_str(&Addr, "127.0.0.1");
		Addr.port = PORT;
		net_udp_send(m_Socket, &Addr, s_aAsk, sizeof(s_aAsk)-1);
		// the panel of the LAN
		mem_zero(&Addr, sizeof(Addr));
		Addr.type = NETTYPE_IPV4|NETTYPE_LINK_BROADCAST;
		Addr.port = PORT;
		net_udp_send(m_Socket, &Addr, s_aAsk, sizeof(s_aAsk)-1);
		// new cable, new address
		m_NumAddresses = AeLocalAddresses(m_aaAddresses, MAX_ADDRESSES);
	}
	for(int i = 0; i < 16; i++)
	{
		NETADDR From;
		char aData[64];
		const int Size = net_udp_recv(m_Socket, &From, aData, sizeof(aData)-1);
		if(Size <= 0)
			break;
		if(From.port != PORT || Size < 13 || mem_comp(aData, "AELAN1 host=", 12) != 0)
			continue;
		aData[Size] = 0;
		const bool Here = IsThisComputer(&From);
		// " tw=N": the release the server PC offers
		if(const char *pBuild = str_find(aData+13, " tw="))
		{
			const int Build = str_toint(pBuild+4);
			if(Build > 0 && Build < 1000000 && (Build >= m_PanelBuild || !Recent(m_LastBuild)))
			{
				m_PanelBuild = Build;
				m_LastBuild = Now;
				if(Here && !m_TestRemote)
					str_copy(m_aPanelSite, "http://localhost/", sizeof(m_aPanelSite));
				else
					str_format(m_aPanelSite, sizeof(m_aPanelSite), "http://%d.%d.%d.%d/", From.ip[0], From.ip[1], From.ip[2], From.ip[3]);
			}
		}
		if(Here)
			m_LastLocal = Now;
		else if(aData[12] == '1')
			m_LastAllow = Now;
		else
			m_LastForbid = Now;
	}
}

int CAeHostPolicy::State() const
{
#if defined(CONF_PLATFORM_WEB)
	return STATE_FORBIDDEN; // a page can't host a game
#endif
	if(!m_Open)
		return STATE_FREE;
	if(Recent(m_LastLocal))
		return STATE_SERVER_PC;
	if(Recent(m_LastForbid) && (!m_LastAllow || m_LastForbid >= m_LastAllow))
		return STATE_FORBIDDEN;
	if(Recent(m_LastAllow))
		return STATE_ALLOWED;
	if(time_get() < m_Start+SEARCH_TIME*time_freq()/1000)
		return STATE_SEARCHING;
	return STATE_FREE;
}

void CAeHostPolicy::WaitForAnswer()
{
	Init();
	while(State() == STATE_SEARCHING)
	{
		Update();
		if(State() != STATE_SEARCHING)
			break;
		thread_sleep(20);
	}
}
