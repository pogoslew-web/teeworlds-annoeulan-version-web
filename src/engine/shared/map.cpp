/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#include <stddef.h>
#include <string.h>
#include <base/system.h>
#include <engine/graphics.h>
#include <engine/map.h>
#include <engine/storage.h>
#include <game/mapitems.h>
#include "datafile.h"

class CMap : public IEngineMap
{
	CDataFileReader m_DataFile;

	bool ValidData(int Index, int64 MinSize) const
	{
		return Index >= 0 && Index < m_DataFile.NumData() && m_DataFile.GetDataSize(Index) >= MinSize;
	}

	static bool ValidTilemapSize(const CMapItemLayerTilemap *pTilemap)
	{
		return pTilemap->m_Width > 0 && pTilemap->m_Height > 0 && (int64)pTilemap->m_Width*pTilemap->m_Height <= MAX_TILES;
	}

	// maps are downloaded from servers, make sure that the game never reads past the end of an item
	bool ValidateItems()
	{
		int GroupsStart, GroupsNum, LayersStart, LayersNum, Start, Num;
		m_DataFile.GetType(MAPITEMTYPE_GROUP, &GroupsStart, &GroupsNum);
		m_DataFile.GetType(MAPITEMTYPE_LAYER, &LayersStart, &LayersNum);

		bool GameLayer = false;
		for(int i = 0; i < LayersNum; i++)
		{
			const int Size = m_DataFile.GetItemSize(LayersStart+i);
			const CMapItemLayer *pLayer = static_cast<CMapItemLayer *>(m_DataFile.GetItem(LayersStart+i, 0, 0));
			if(Size < (int)sizeof(CMapItemLayer))
				return false;
			if(pLayer->m_Type == LAYERTYPE_TILES)
			{
				const CMapItemLayerTilemap *pTilemap = reinterpret_cast<const CMapItemLayerTilemap *>(pLayer);
				if(Size < (int)offsetof(CMapItemLayerTilemap, m_aName) || !ValidTilemapSize(pTilemap) || !ValidData(pTilemap->m_Data, 0))
					return false;
			}
			else if(pLayer->m_Type == LAYERTYPE_QUADS)
			{
				const CMapItemLayerQuads *pQuads = reinterpret_cast<const CMapItemLayerQuads *>(pLayer);
				if(Size < (int)offsetof(CMapItemLayerQuads, m_aName) || pQuads->m_NumQuads < 0 ||
					(pQuads->m_NumQuads > 0 && !ValidData(pQuads->m_Data, pQuads->m_NumQuads*(int64)sizeof(CQuad))))
					return false;
			}
		}

		for(int i = 0; i < GroupsNum; i++)
		{
			const int Size = m_DataFile.GetItemSize(GroupsStart+i);
			const CMapItemGroup *pGroup = static_cast<CMapItemGroup *>(m_DataFile.GetItem(GroupsStart+i, 0, 0));
			if(Size < (int)sizeof(CMapItemGroup_v1) || (pGroup->m_Version >= 2 && Size < (int)offsetof(CMapItemGroup, m_aName)))
				return false;
			if(pGroup->m_StartLayer < 0 || pGroup->m_NumLayers < 0 || pGroup->m_StartLayer > LayersNum || pGroup->m_NumLayers > LayersNum-pGroup->m_StartLayer)
				return false;
			for(int l = 0; l < pGroup->m_NumLayers; l++)
			{
				const CMapItemLayer *pLayer = static_cast<CMapItemLayer *>(m_DataFile.GetItem(LayersStart+pGroup->m_StartLayer+l, 0, 0));
				if(pLayer->m_Type == LAYERTYPE_TILES && reinterpret_cast<const CMapItemLayerTilemap *>(pLayer)->m_Flags&TILESLAYERFLAG_GAME)
					GameLayer = true;
			}
		}
		if(!GameLayer)
			return false;

		m_DataFile.GetType(MAPITEMTYPE_IMAGE, &Start, &Num);
		for(int i = 0; i < Num; i++)
		{
			const int Size = m_DataFile.GetItemSize(Start+i);
			const CMapItemImage *pImage = static_cast<CMapItemImage *>(m_DataFile.GetItem(Start+i, 0, 0));
			if(Size < (int)sizeof(CMapItemImage_v1) || (pImage->m_Version > 1 && Size < (int)sizeof(CMapItemImage)))
				return false;
			if(pImage->m_External || (pImage->m_Version > 1 && pImage->m_Format != CImageInfo::FORMAT_RGB && pImage->m_Format != CImageInfo::FORMAT_RGBA))
			{
				if(!ValidData(pImage->m_ImageName, 1))
					return false;
				const char *pName = static_cast<char *>(m_DataFile.GetData(pImage->m_ImageName));
				if(!pName || !memchr(pName, 0, m_DataFile.GetDataSize(pImage->m_ImageName)))
					return false;
			}
			else
			{
				const int PixelSize = pImage->m_Version > 1 && pImage->m_Format == CImageInfo::FORMAT_RGB ? 3 : 4;
				if(pImage->m_Width <= 0 || pImage->m_Height <= 0 || pImage->m_Width > MAX_IMAGE_SIZE || pImage->m_Height > MAX_IMAGE_SIZE ||
					!ValidData(pImage->m_ImageData, (int64)pImage->m_Width*pImage->m_Height*PixelSize))
					return false;
			}
		}

		// envelopes
		int PointsStart, PointsNum;
		m_DataFile.GetType(MAPITEMTYPE_ENVPOINTS, &PointsStart, &PointsNum);
		const int PointsSize = PointsNum ? m_DataFile.GetItemSize(PointsStart) : 0;
		m_DataFile.GetType(MAPITEMTYPE_ENVELOPE, &Start, &Num);
		int64 TotalPoints = 0;
		for(int Pass = 0; Pass < 2; Pass++)
			for(int i = 0; i < Num; i++)
			{
				const int Size = m_DataFile.GetItemSize(Start+i);
				const CMapItemEnvelope *pEnvelope = static_cast<CMapItemEnvelope *>(m_DataFile.GetItem(Start+i, 0, 0));
				if(Size < (int)offsetof(CMapItemEnvelope_v1, m_aName) || (pEnvelope->m_Version >= 2 && Size < (int)sizeof(CMapItemEnvelope_v2)))
					return false;
				if(pEnvelope->m_StartPoint < 0 || pEnvelope->m_NumPoints < 0)
					return false;
				const int64 End = (int64)pEnvelope->m_StartPoint+pEnvelope->m_NumPoints;
				if(Pass == 0)
				{
					if(End > PointsSize/(int)(pEnvelope->m_Version >= 3 ? sizeof(CEnvPoint) : sizeof(CEnvPoint_v1)))
						return false;
					TotalPoints += pEnvelope->m_NumPoints;
				}
				else if(End > TotalPoints)
					return false;
			}
		return true;
	}

	bool Fail(const char *pMapName)
	{
		dbg_msg("engine", "damaged map '%s'", pMapName);
		m_DataFile.Close();
		return false;
	}

public:
	enum
	{
		MAX_TILES = 1<<26,
		MAX_IMAGE_SIZE = 1<<14
	};

	CMap() {}

	virtual void *GetData(int Index) { return m_DataFile.GetData(Index); }
	virtual int GetDataSize(int Index) { return m_DataFile.GetDataSize(Index); }
	virtual void *GetDataSwapped(int Index) { return m_DataFile.GetDataSwapped(Index); }
	virtual void UnloadData(int Index) { m_DataFile.UnloadData(Index); }
	virtual void *GetItem(int Index, int *pType, int *pID) { return m_DataFile.GetItem(Index, pType, pID); }
	virtual void GetType(int Type, int *pStart, int *pNum) { m_DataFile.GetType(Type, pStart, pNum); }
	virtual void *FindItem(int Type, int ID) { return m_DataFile.FindItem(Type, ID); }
	virtual int NumItems() { return m_DataFile.NumItems(); }

	virtual void Unload()
	{
		m_DataFile.Close();
	}

	virtual bool Load(const char *pMapName, IStorage *pStorage)
	{
		if(!pStorage)
			pStorage = Kernel()->RequestInterface<IStorage>();
		if(!pStorage)
			return false;
		if(!m_DataFile.Open(pStorage, pMapName, IStorage::TYPE_ALL))
			return false;
		// check version
		CMapItemVersion *pItem = (CMapItemVersion *)m_DataFile.FindItem(MAPITEMTYPE_VERSION, 0);
		if(!pItem || pItem->m_Version != CMapItemVersion::CURRENT_VERSION)
			return false;
		if(!ValidateItems())
			return Fail(pMapName);

		// replace compressed tile layers with uncompressed ones
		int GroupsStart, GroupsNum, LayersStart, LayersNum;
		m_DataFile.GetType(MAPITEMTYPE_GROUP, &GroupsStart, &GroupsNum);
		m_DataFile.GetType(MAPITEMTYPE_LAYER, &LayersStart, &LayersNum);
		for(int g = 0; g < GroupsNum; g++)
		{
			CMapItemGroup *pGroup = static_cast<CMapItemGroup *>(m_DataFile.GetItem(GroupsStart + g, 0, 0));
			for(int l = 0; l < pGroup->m_NumLayers; l++)
			{
				CMapItemLayer *pLayer = static_cast<CMapItemLayer *>(m_DataFile.GetItem(LayersStart + pGroup->m_StartLayer + l, 0, 0));

				if(pLayer->m_Type == LAYERTYPE_TILES)
				{
					CMapItemLayerTilemap *pTilemap = reinterpret_cast<CMapItemLayerTilemap *>(pLayer);
					
					if(pTilemap->m_Version > 3)
					{
						const int TilemapCount = pTilemap->m_Width * pTilemap->m_Height;
						const int TilemapSize = TilemapCount * sizeof(CTile);

						if((TilemapCount / pTilemap->m_Width != pTilemap->m_Height) || (TilemapSize / (int)sizeof(CTile) != TilemapCount))
						{
							dbg_msg("engine", "map layer too big (%d * %d * %u causes an integer overflow)", pTilemap->m_Width, pTilemap->m_Height, unsigned(sizeof(CTile)));
							return false;
						}
						CTile *pTiles = static_cast<CTile *>(mem_alloc(TilemapSize, 1));
						if(!pTiles)
							return false;

						// extract original tile data
						int i = 0;
						CTile *pSavedTiles = static_cast<CTile *>(m_DataFile.GetData(pTilemap->m_Data));
						int SavedLeft = m_DataFile.GetDataSize(pTilemap->m_Data)/(int)sizeof(CTile);
						while(i < TilemapCount)
						{
							if(SavedLeft-- <= 0)
							{
								mem_free(pTiles);
								return Fail(pMapName);
							}
							for(unsigned Counter = 0; Counter <= pSavedTiles->m_Skip && i < TilemapCount; Counter++)
							{
								pTiles[i] = *pSavedTiles;
								pTiles[i++].m_Skip = 0;
							}

							pSavedTiles++;
						}

						m_DataFile.ReplaceData(pTilemap->m_Data, reinterpret_cast<char *>(pTiles), TilemapSize);
					}
				}
			}
			
		}

		// layers can share the same data, so check the final sizes
		for(int i = 0; i < LayersNum; i++)
		{
			CMapItemLayer *pLayer = static_cast<CMapItemLayer *>(m_DataFile.GetItem(LayersStart+i, 0, 0));
			if(pLayer->m_Type != LAYERTYPE_TILES)
				continue;
			const CMapItemLayerTilemap *pTilemap = reinterpret_cast<const CMapItemLayerTilemap *>(pLayer);
			if(!ValidData(pTilemap->m_Data, (int64)pTilemap->m_Width*pTilemap->m_Height*sizeof(CTile)))
			{
				// layers without a group are never used
				bool Used = false;
				for(int g = 0; g < GroupsNum && !Used; g++)
				{
					const CMapItemGroup *pGroup = static_cast<CMapItemGroup *>(m_DataFile.GetItem(GroupsStart+g, 0, 0));
					Used = i >= pGroup->m_StartLayer && i < pGroup->m_StartLayer+pGroup->m_NumLayers;
				}
				if(Used)
					return Fail(pMapName);
			}
		}

		return true;
	}

	virtual bool IsLoaded()
	{
		return m_DataFile.IsOpen();
	}

	virtual SHA256_DIGEST Sha256()
	{
		return m_DataFile.Sha256();
	}

	virtual unsigned Crc()
	{
		return m_DataFile.Crc();
	}
};

extern IEngineMap *CreateEngineMap() { return new CMap; }
