/* AnnoeuLan Edition - way finding for the bots.
   The map is a grid of tiles. A field holds the cost of the way from every tile to one goal,
   so all bots that want to go to the same place share the work. */
#ifndef GAME_SERVER_AE_NAV_H
#define GAME_SERVER_AE_NAV_H

#include <base/vmath.h>

class CAeNav
{
public:
	enum
	{
		TILE_COST=10, // cost of one tile on flat ground
		UNREACHABLE=60000,
	};

	CAeNav(const class CCollision *pCollision);
	~CAeNav();

	int Width() const { return m_Width; }
	int Height() const { return m_Height; }
	int NumCells() const { return m_Width*m_Height; }
	vec2 CellPos(int Cell) const { return vec2((Cell%m_Width)*32+16, (Cell/m_Width)*32+16); }
	int CellAt(vec2 Pos) const; // closest free cell or -1
	bool IsFree(int x, int y) const { return x >= 0 && y >= 0 && x < m_Width && y < m_Height && (m_pFlags[y*m_Width+x]&FLAG_FREE); }
	bool NearDeath(int Cell) const { return (m_pFlags[Cell]&FLAG_NEARDEATH) != 0; }
	int Drop(int Cell) const { return m_pDrop[Cell]; } // free tiles below

	// returns 0 if the field has to be calculated and that already happened too often in this tick
	const unsigned short *Field(int Goal, int Tick, bool Force=false);
	float Cost(const unsigned short *pField, vec2 Pos) const; // smooth between the tiles
	int Next(const unsigned short *pField, int Cell) const; // next cell on the way to the goal

private:
	enum
	{
		FLAG_FREE=1,
		FLAG_NEARDEATH=2, // spikes next to it
		FLAG_CLIMB=4, // jumps reach higher tiles
		FLAG_HOOK=8, // there is something above to hook at
		FLAG_PIT=16, // spikes below

		NUM_FIELDS=24,
		NUM_BUCKETS=256,
	};

	struct CField
	{
		int m_Goal;
		int m_LastUse;
		unsigned short *m_pCost;
	};

	struct CEntry
	{
		int m_Cell;
		int m_Next;
	};

	int m_Width;
	int m_Height;
	unsigned char *m_pFlags;
	unsigned char *m_pDrop;
	CField m_aFields[NUM_FIELDS];
	CEntry *m_pEntries;
	int m_LastFieldTick;

	int MoveCost(int From, int Dx, int Dy) const;
	void Calculate(int Goal, unsigned short *pCost);
};

#endif
