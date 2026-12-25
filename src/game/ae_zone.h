/* AnnoeuLan Edition - shape of the zone, the same for the server and the clients */
#ifndef GAME_AE_ZONE_H
#define GAME_AE_ZONE_H

#include <base/math.h>
#include <base/system.h>
#include <base/vmath.h>
#include "collision.h"

// all tiles around the middle which can be reached without leaving the circle,
// so the zone never goes through walls
class CAeZoneShape
{
public:
	enum
	{
		RADIUS=208,
		SIZE=15, // tiles
	};

	bool m_aaInside[SIZE][SIZE];
	int m_X; // tile in the upper left corner
	int m_Y;
	int m_NumTiles;
	vec2 m_Pos;

	void Init(const CCollision *pCollision, vec2 Pos)
	{
		mem_zero(m_aaInside, sizeof(m_aaInside));
		m_Pos = Pos;
		m_X = round_to_int(Pos.x)/32-SIZE/2;
		m_Y = round_to_int(Pos.y)/32-SIZE/2;
		m_NumTiles = 0;

		int aQueue[SIZE*SIZE];
		int Num = 0;
		aQueue[Num++] = SIZE/2*SIZE+SIZE/2;
		m_aaInside[SIZE/2][SIZE/2] = true;
		for(int i = 0; i < Num; i++)
		{
			static const int s_aaDirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
			for(int d = 0; d < 4; d++)
			{
				const int x = aQueue[i]%SIZE+s_aaDirs[d][0], y = aQueue[i]/SIZE+s_aaDirs[d][1];
				if(x < 0 || y < 0 || x >= SIZE || y >= SIZE || m_aaInside[y][x])
					continue;
				const vec2 Middle((m_X+x)*32+16, (m_Y+y)*32+16);
				if(distance(Middle, Pos) > RADIUS+16 || pCollision->CheckPoint(Middle))
					continue;
				m_aaInside[y][x] = true;
				aQueue[Num++] = y*SIZE+x;
			}
		}
		m_NumTiles = Num;
	}

	bool Contains(vec2 Pos) const
	{
		if(distance(Pos, m_Pos) > RADIUS)
			return false;
		const int x = round_to_int(Pos.x)/32-m_X, y = round_to_int(Pos.y)/32-m_Y;
		return x >= 0 && y >= 0 && x < SIZE && y < SIZE && m_aaInside[y][x];
	}
};

#endif
