/* AnnoeuLan Edition - the tournament in the game: next match, ranking and podium */
#ifndef GAME_CLIENT_COMPONENTS_AE_TOUR_H
#define GAME_CLIENT_COMPONENTS_AE_TOUR_H
#include <game/client/component.h>
#include <game/client/ui.h>

class CAeTour : public CComponent
{
	enum
	{
		// kinds of Sv_AeTour
		KIND_NONE=0,
		KIND_MATCH,
		KIND_RANKING,
		KIND_PODIUM,
		KIND_NOTICE, // on top of the others for a few seconds

		MAX_ROWS=32,
		NOTICE_TIME=10, // seconds
	};

	struct CRow
	{
		int m_Rank;
		int m_ClientID;
		int m_Team;
		int m_Own;
		int m_Points;
		int m_Gain;
		char m_aName[64];
	};

	int m_Kind;
	int m_Side;
	bool m_Teams;
	int m_NumRows;
	int m_Received;
	char m_aTitle[64];
	char m_aText[256];
	char m_aaSides[2][64];
	CRow m_aRows[MAX_ROWS];
	float m_Start;
	char m_aNoticeTitle[64];
	char m_aNotice[256];
	float m_NoticeStart;

	void Clear();
	void Text(const CUIRect *pRect, const char *pText, float Size, int Align, float Alpha=1.0f, bool Dark=false); // -1 = left, 0 = center, 1 = right
	void Tee(int ClientID, float x, float y, float Size);
	void RenderMatch();
	void RenderNotice();
	void RenderRow(const CRow *pRow, const CUIRect *pRect);
	void RenderRanking();
	void RenderPodium();

public:
	CAeTour() { Clear(); }
	bool ShowsPanel() const; // instead of the score board
	bool ShowsBanner() const; // next match, at the top
	const char *SideName(int Side) const { return m_Kind != KIND_NONE && m_aaSides[Side][0] ? m_aaSides[Side] : 0; }

	virtual void OnReset() { Clear(); }
	virtual void OnMessage(int MsgType, void *pRawMsg);
	virtual void OnRender();
};

#endif
