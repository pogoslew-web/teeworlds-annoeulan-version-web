/* AnnoeuLan Edition - way finding for the bots */
#include <base/math.h>
#include <base/system.h>

#include <game/collision.h>

#include "ae_nav.h"

// straight neighbours first, they need less checks
static const int gs_aaDirs[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, 1}, {1, -1}, {-1, -1}};

CAeNav::CAeNav(const CCollision *pCollision)
{
	m_Width = pCollision->GetWidth();
	m_Height = pCollision->GetHeight();
	m_LastFieldTick = -1;

	const int Num = NumCells();
	m_pFlags = (unsigned char *)mem_alloc(Num, 1);
	m_pDrop = (unsigned char *)mem_alloc(Num, 1);
	mem_zero(m_pFlags, Num);
	mem_zero(m_pDrop, Num);
	// every cell can only be improved by its eight neighbours
	m_pEntries = (CEntry *)mem_alloc(sizeof(CEntry)*(Num*8+1), 1);
	for(int i = 0; i < NUM_FIELDS; i++)
	{
		m_aFields[i].m_Goal = -1;
		m_aFields[i].m_LastUse = -1;
		m_aFields[i].m_pCost = 0;
	}

	for(int y = 0; y < m_Height; y++)
		for(int x = 0; x < m_Width; x++)
			if(!pCollision->CheckPoint(x*32+16, y*32+16) && !pCollision->CheckPoint(x*32+16, y*32+16, CCollision::COLFLAG_DEATH))
				m_pFlags[y*m_Width+x] = FLAG_FREE;

	for(int y = m_Height-1; y >= 0; y--)
		for(int x = 0; x < m_Width; x++)
		{
			const int Cell = y*m_Width+x;
			if(!(m_pFlags[Cell]&FLAG_FREE))
				continue;

			for(int i = 0; i < 8; i++)
				if(pCollision->CheckPoint((x+gs_aaDirs[i][0])*32+16, (y+gs_aaDirs[i][1])*32+16, CCollision::COLFLAG_DEATH))
					m_pFlags[Cell] |= FLAG_NEARDEATH;

			// free fall
			if(IsFree(x, y+1))
			{
				m_pDrop[Cell] = min(250, m_pDrop[Cell+m_Width]+1);
				m_pFlags[Cell] |= m_pFlags[Cell+m_Width]&FLAG_PIT;
			}
			else if(y+1 >= m_Height || pCollision->CheckPoint(x*32+16, (y+1)*32+16, CCollision::COLFLAG_DEATH))
				m_pFlags[Cell] |= FLAG_PIT;

			// jump and double jump
			if(m_pDrop[Cell] <= 8 && !(m_pFlags[Cell]&FLAG_PIT))
				m_pFlags[Cell] |= FLAG_CLIMB;

			// something to hook at, straight above or to the sides
			static const vec2 s_aUp[5] = {vec2(0, -340), vec2(-170, -300), vec2(170, -300), vec2(-280, -220), vec2(280, -220)};
			const vec2 Pos(x*32+16, y*32+16);
			for(int i = 0; i < 5; i++)
			{
				int Hit = pCollision->IntersectLine(Pos, Pos+s_aUp[i], 0, 0);
				if(Hit && !(Hit&CCollision::COLFLAG_NOHOOK))
				{
					m_pFlags[Cell] |= FLAG_HOOK;
					break;
				}
			}
		}
}

CAeNav::~CAeNav()
{
	mem_free(m_pFlags);
	mem_free(m_pDrop);
	mem_free(m_pEntries);
	for(int i = 0; i < NUM_FIELDS; i++)
		if(m_aFields[i].m_pCost)
			mem_free(m_aFields[i].m_pCost);
}

int CAeNav::CellAt(vec2 Pos) const
{
	const int X = clamp(round_to_int(Pos.x)/32, 0, m_Width-1);
	const int Y = clamp(round_to_int(Pos.y)/32, 0, m_Height-1);
	if(IsFree(X, Y))
		return Y*m_Width+X;
	int Best = -1;
	float BestDistance = 0;
	for(int y = Y-2; y <= Y+2; y++)
		for(int x = X-2; x <= X+2; x++)
			if(IsFree(x, y))
			{
				const float Distance = distance(Pos, vec2(x*32+16, y*32+16));
				if(Best < 0 || Distance < BestDistance)
				{
					Best = y*m_Width+x;
					BestDistance = Distance;
				}
			}
	return Best;
}

int CAeNav::MoveCost(int From, int Dx, int Dy) const
{
	const int Flags = m_pFlags[From];
	int Cost;
	if(Dy < 0)
	{
		Cost = Dx ? 18 : 14;
		if(!(Flags&FLAG_CLIMB))
			Cost += Flags&FLAG_HOOK ? 6 : 150;
	}
	else if(Dy > 0)
		Cost = Dx ? 12 : 9;
	else
	{
		Cost = TILE_COST;
		// long ways through the air need the hook
		if(m_pDrop[From] > 8 || (Flags&FLAG_PIT))
			Cost += Flags&FLAG_HOOK ? 4 : 40;
	}
	if(Flags&FLAG_NEARDEATH)
		Cost += 40;
	return Cost;
}

void CAeNav::Calculate(int Goal, unsigned short *pCost)
{
	const int Num = NumCells();
	for(int i = 0; i < Num; i++)
		pCost[i] = UNREACHABLE;

	// shortest way from everywhere, all costs are lower than the number of buckets
	int aBuckets[NUM_BUCKETS];
	for(int i = 0; i < NUM_BUCKETS; i++)
		aBuckets[i] = -1;

	int NumEntries = 0;
	int Open = 1;
	pCost[Goal] = 0;
	m_pEntries[NumEntries].m_Cell = Goal;
	m_pEntries[NumEntries].m_Next = -1;
	aBuckets[0] = NumEntries++;

	for(int Current = 0; Open > 0 && Current < UNREACHABLE-NUM_BUCKETS; Current++)
	{
		int *pBucket = &aBuckets[Current%NUM_BUCKETS];
		while(*pBucket >= 0)
		{
			const int Cell = m_pEntries[*pBucket].m_Cell;
			*pBucket = m_pEntries[*pBucket].m_Next;
			Open--;
			if(pCost[Cell] != Current)
				continue; // a shorter way has been found in the meantime

			const int x = Cell%m_Width, y = Cell/m_Width;
			for(int i = 0; i < 8; i++)
			{
				// the way leads from the neighbour to this cell
				const int Dx = gs_aaDirs[i][0], Dy = gs_aaDirs[i][1];
				if(!IsFree(x-Dx, y-Dy))
					continue;
				if(i >= 4 && (!IsFree(x-Dx, y) || !IsFree(x, y-Dy)))
					continue;
				const int From = Cell-Dy*m_Width-Dx;
				const int Cost = Current+MoveCost(From, Dx, Dy);
				if(Cost < pCost[From])
				{
					pCost[From] = Cost;
					m_pEntries[NumEntries].m_Cell = From;
					m_pEntries[NumEntries].m_Next = aBuckets[Cost%NUM_BUCKETS];
					aBuckets[Cost%NUM_BUCKETS] = NumEntries++;
					Open++;
				}
			}
		}
	}
}

const unsigned short *CAeNav::Field(int Goal, int Tick, bool Force)
{
	if(Goal < 0 || Goal >= NumCells() || !(m_pFlags[Goal]&FLAG_FREE))
		return 0;

	CField *pOldest = &m_aFields[0];
	for(int i = 0; i < NUM_FIELDS; i++)
	{
		if(m_aFields[i].m_Goal == Goal)
		{
			m_aFields[i].m_LastUse = Tick;
			return m_aFields[i].m_pCost;
		}
		if(m_aFields[i].m_LastUse < pOldest->m_LastUse)
			pOldest = &m_aFields[i];
	}

	// not more than one per tick, so the work never piles up
	if(m_LastFieldTick == Tick && !Force)
		return 0;
	m_LastFieldTick = Tick;

	if(!pOldest->m_pCost)
		pOldest->m_pCost = (unsigned short *)mem_alloc(sizeof(unsigned short)*NumCells(), 1);
	pOldest->m_Goal = Goal;
	pOldest->m_LastUse = Tick;
	Calculate(Goal, pOldest->m_pCost);
	return pOldest->m_pCost;
}

float CAeNav::Cost(const unsigned short *pField, vec2 Pos) const
{
	// weighted average of the four closest cells, walls don't count
	const float Fx = (Pos.x-16.0f)/32.0f, Fy = (Pos.y-16.0f)/32.0f;
	const int X = (int)floorf(Fx), Y = (int)floorf(Fy);
	const float Ax = Fx-X, Ay = Fy-Y;
	float Sum = 0, Weights = 0;
	for(int i = 0; i < 4; i++)
	{
		const int x = X+(i&1), y = Y+(i>>1);
		if(!IsFree(x, y) || pField[y*m_Width+x] >= UNREACHABLE)
			continue;
		const float Weight = (i&1 ? Ax : 1-Ax)*(i>>1 ? Ay : 1-Ay)+0.001f;
		Sum += pField[y*m_Width+x]*Weight;
		Weights += Weight;
	}
	return Weights > 0.02f ? Sum/Weights : (float)UNREACHABLE;
}

int CAeNav::Next(const unsigned short *pField, int Cell) const
{
	const int x = Cell%m_Width, y = Cell/m_Width;
	int Best = Cell;
	int BestCost = 1<<30;
	for(int i = 0; i < 8; i++)
	{
		const int Dx = gs_aaDirs[i][0], Dy = gs_aaDirs[i][1];
		if(!IsFree(x+Dx, y+Dy) || (i >= 4 && (!IsFree(x+Dx, y) || !IsFree(x, y+Dy))))
			continue;
		const int To = Cell+Dy*m_Width+Dx;
		const int Cost = pField[To]+MoveCost(Cell, Dx, Dy);
		if(Cost < BestCost)
		{
			BestCost = Cost;
			Best = To;
		}
	}
	return pField[Cell] == 0 ? Cell : Best;
}
