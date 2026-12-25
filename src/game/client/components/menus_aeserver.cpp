/* AnnoeuLan Edition - the server window: pick a game mode, a map and the settings, then
   run teeworlds_srv in the background and watch it. It's opened by a double click on
   teeworlds_srv.exe, which starts the client with "cl_ae_server_ui 1". */
#include <math.h>
#include <stdlib.h>

#include <base/math.h>
#include <base/system.h>
#include <base/tl/sorted_array.h>
#include <base/tl/string.h>

#include <engine/graphics.h>
#include <engine/map.h>
#include <engine/storage.h>
#include <engine/textrender.h>
#include <engine/shared/config.h>
#include <engine/shared/linereader.h>

#include <generated/client_data.h>
#include <generated/protocol.h>

#include <game/client/ae_theme.h>
#include <game/annoeulan.h>
#include <game/mapitems.h>
#include <game/client/render.h>
#include <game/client/ui.h>

#include "menus.h"
#include "menus_aeserver.h"
#include <game/ae_maps.h>

static const char *s_pServerConfig = "serveur.cfg";
static const char *s_apBotLevels[3] = {"facile", "normal", "difficile"};
static const char *s_pChoiceMark = "#@ "; // lines for this window, comments for the server

const CAeServerMode gs_aAeServerModes[NUM_MODES] = {
	{"dm", "DM", "Chacun pour soi", false, true, "dm1", "Cactorama dm1 dm2 dm3 dm6 dm7 dm8 dm9 Givrefolie", 20, 5},
	{"tdm", "TDM", "Par équipes", true, true, "dm2", "Cactorama dm1 dm2 dm3 dm6 dm7 dm8 dm9 Givrefolie", 50, 10},
	{"ctf", "CTF", "Capture du drapeau", true, true, "ctf1", "ctf1 ctf2 ctf3 ctf4 ctf5 ctf6 ctf7 ctf8 Lianapolis", 600, 100},
	{"lms", "LMS", "Dernier survivant", false, false, "lms1", "lms1", 20, 1},
	{"lts", "LTS", "Dernière équipe", true, false, "lms1", "lms1", 20, 1},
	{"zone", "ZONE", "Garder la zone", true, true, "Lianapolis", "Cactorama ctf2 ctf8 dm1 dm2 dm3 dm6 dm7 dm8 dm9 Givrefolie Lianapolis", 100, 10},
};

// the order of the buttons, the numbers are saved
static const int s_aModeOrder[NUM_MODES] = {0, 1, 2, 5, 3, 4};

bool AeFitsMode(int Mode, bool Flags)
{
	// every map is good for every mode, only the flags need their stands
	return Flags || str_comp(gs_aAeServerModes[Mode].m_pType, "ctf") != 0;
}

// made for this mode, these maps come first
static bool AeMadeForMode(int Mode, const CAeServerMap *pMap)
{
	const char *pType = gs_aAeServerModes[Mode].m_pType;
	if(str_comp(pType, "zone") == 0)
		return true;
	if(str_comp(pType, "lms") == 0 || str_comp(pType, "lts") == 0)
		return str_startswith(pMap->m_aName, "lms") != 0;
	return pMap->m_Flags == (str_comp(pType, "ctf") == 0);
}

//////////////////////////////////////////////////
// helpers
//////////////////////////////////////////////////
static bool ValidMapName(const char *pName)
{
	// the rotation is a list with separators, the rest is special in the console
	if(!pName[0] || pName[0] == '.' || str_length(pName) >= 64)
		return false;
	for(; *pName; pName++)
		if((unsigned char)*pName <= ' ' || *pName == ';' || *pName == ',' || *pName == '"' || *pName == '\\' || *pName == '#' || *pName == '/' || *pName == 127)
			return false;
	return true;
}

static bool InRotation(const char *pRotation, const char *pMap)
{
	const int Length = str_length(pMap);
	while(*pRotation)
	{
		int Word = 0;
		while(pRotation[Word] && pRotation[Word] != ' ')
			Word++;
		if(Word == Length && str_comp_num(pRotation, pMap, Length) == 0)
			return true;
		pRotation += Word;
		while(*pRotation == ' ')
			pRotation++;
	}
	return false;
}

int AeModeIndex(const char *pType)
{
	for(int i = 0; i < NUM_MODES; i++)
		if(str_comp_nocase(pType, gs_aAeServerModes[i].m_pType) == 0)
			return i;
	return -1;
}

// makes a string safe between quotes in a config
const char *AeQuoted(char *pDst, int Size, const char *pSrc)
{
	int k = 0;
	for(; *pSrc && k < Size-2; pSrc++)
	{
		if(*pSrc == '"' || *pSrc == '\\')
			pDst[k++] = '\\';
		pDst[k++] = (unsigned char)*pSrc < ' ' ? ' ' : *pSrc;
	}
	pDst[k] = 0;
	return pDst;
}

static void WriteLine(IOHANDLE File, const char *pLine)
{
	io_write(File, pLine, str_length(pLine));
	io_write_newline(File);
}

static void WriteInt(IOHANDLE File, const char *pName, int Value)
{
	char aBuf[128];
	str_format(aBuf, sizeof(aBuf), "%s %d", pName, Value);
	WriteLine(File, aBuf);
}

static void WriteStr(IOHANDLE File, const char *pName, const char *pValue)
{
	char aValue[MAX_ROTATION*2], aBuf[MAX_ROTATION*2+64];
	str_format(aBuf, sizeof(aBuf), "%s \"%s\"", pName, AeQuoted(aValue, sizeof(aValue), pValue));
	WriteLine(File, aBuf);
}

//////////////////////////////////////////////////
// choices
//////////////////////////////////////////////////
struct CAeChoice
{
	const char *m_pName;
	int *m_pValue;
	int m_Min;
	int m_Max;
};

static int AeChoices(CAeServerWindow *p, CAeChoice *pChoices)
{
	int Num = 0;
	#define CHOICE(Name, Value, Min, Max) { CAeChoice c = {Name, &p->Value, Min, Max}; pChoices[Num++] = c; }
	CHOICE("tab", m_Tab, 0, 1)
	CHOICE("mode", m_Mode, 0, NUM_MODES-1)
	CHOICE("classes", m_Classes, 0, 1)
	CHOICE("score0", m_aScore[0], 0, 1000)
	CHOICE("score1", m_aScore[1], 0, 1000)
	CHOICE("score2", m_aScore[2], 0, 1000)
	CHOICE("score3", m_aScore[3], 0, 1000)
	CHOICE("score4", m_aScore[4], 0, 1000)
	CHOICE("score5", m_aScore[5], 0, 1000)
	CHOICE("time", m_TimeLimit, 0, 120)
	CHOICE("warmup", m_Warmup, 0, 120)
	CHOICE("players", m_MaxPlayers, 2, MAX_PLAYERS)
	CHOICE("teamdamage", m_TeamDamage, 0, 1)
	CHOICE("teambalance", m_TeamBalance, 0, 1)
	CHOICE("powerups", m_Powerups, 0, 1)
	CHOICE("votes", m_Votes, 0, 1)
	CHOICE("instantclass", m_InstantClass, 0, 1)
	CHOICE("classlimit", m_ClassLimit, 0, 8)
	CHOICE("selfheal", m_Selfheal, 0, 1)
	CHOICE("destructible", m_Destructible, 0, 1)
	CHOICE("bots", m_Bots, 0, MAX_PLAYERS)
	CHOICE("botlevel", m_BotLevel, 1, 3)
	CHOICE("zonetime", m_ZoneTime, 0, 300)
	CHOICE("port", m_Port, 1024, 65535)
	#undef CHOICE
	return Num;
}

static void AeLoadChoices(CAeServerWindow *p, IStorage *pStorage)
{
	p->m_Mode = 0;
	p->m_Classes = 1;
	for(int i = 0; i < NUM_MODES; i++)
	{
		str_copy(p->m_aaMap[i], gs_aAeServerModes[i].m_pMap, sizeof(p->m_aaMap[i]));
		str_copy(p->m_aaRotation[i], gs_aAeServerModes[i].m_pRotation, sizeof(p->m_aaRotation[i]));
		p->m_aScore[i] = gs_aAeServerModes[i].m_Score;
	}
	p->m_MaxPlayers = MAX_PLAYERS;
	p->m_TeamBalance = 1;
	p->m_Powerups = 1;
	p->m_Votes = 1;
	p->m_Destructible = 1;
	p->m_ClassLimit = 2;
	p->m_BotLevel = 2;
	p->m_ZoneTime = 60;
	p->m_Port = 8303;
	str_copy(p->m_aName, "AnnoeuLan", sizeof(p->m_aName));

	IOHANDLE File = pStorage->OpenFile(s_pServerConfig, IOFLAG_READ, IStorage::TYPE_SAVE);
	if(!File)
		return;
	CAeChoice aChoices[32];
	const int Num = AeChoices(p, aChoices);
	CLineReader Reader;
	Reader.Init(File);
	while(const char *pLine = Reader.Get())
	{
		const char *pKey = str_startswith(pLine, s_pChoiceMark);
		if(!pKey)
			continue;
		for(int i = 0; i < Num; i++)
		{
			const char *pValue = str_startswith(pKey, aChoices[i].m_pName);
			if(pValue && *pValue == ' ')
				*aChoices[i].m_pValue = clamp(str_toint(pValue+1), aChoices[i].m_Min, aChoices[i].m_Max);
		}
		const struct { const char *m_pName; char *m_pValue; int m_Size; } aTexts[] = {
			{"name ", p->m_aName, sizeof(p->m_aName)},
			{"password ", p->m_aPassword, sizeof(p->m_aPassword)},
			{"admin ", p->m_aAdminPassword, sizeof(p->m_aAdminPassword)},
		};
		for(int i = 0; i < 3; i++)
			if(const char *pValue = str_startswith(pKey, aTexts[i].m_pName))
			{
				if(str_utf8_check(pValue))
				{
					str_copy(aTexts[i].m_pValue, pValue, aTexts[i].m_Size);
					str_sanitize_cc(aTexts[i].m_pValue);
				}
			}
		if(const char *pTour = str_startswith(pKey, "tour "))
			p->m_TourSetup.ReadLine(pTour);
		for(int i = 0; i < NUM_MODES; i++)
		{
			char aName[32];
			str_format(aName, sizeof(aName), "map%d ", i);
			if(const char *pValue = str_startswith(pKey, aName))
				str_copy(p->m_aaMap[i], pValue, sizeof(p->m_aaMap[i]));
			str_format(aName, sizeof(aName), "rotation%d ", i);
			if(const char *pValue = str_startswith(pKey, aName))
				str_copy(p->m_aaRotation[i], pValue, sizeof(p->m_aaRotation[i]));
		}
	}
	io_close(File);
	p->m_TourSetup.m_NumPeople = 0;
	p->m_TourSetup.ClearResults();
}

static void AeWriteTourChoice(const char *pLine, void *pUser)
{
	// the choices, no results
	if(str_startswith(pLine, "person ") || str_startswith(pLine, "played "))
		return;
	char aBuf[CAeTournament::LINE_SIZE+16];
	str_format(aBuf, sizeof(aBuf), "%stour %s", s_pChoiceMark, pLine);
	WriteLine((IOHANDLE)pUser, aBuf);
}

static bool AeSaveChoices(CAeServerWindow *p, IStorage *pStorage, const CAeTournament *pTour = 0)
{
	IOHANDLE File = pStorage->OpenFile(s_pServerConfig, IOFLAG_WRITE, IStorage::TYPE_SAVE);
	if(!File)
		return false;
	const CAeTournament::CMatch *pMatch = pTour ? &pTour->m_aMatches[pTour->m_Current] : 0;
	const int Mode = pTour ? max(0, AeModeIndex(CAeTournament::ModeType(pMatch->m_Mode))) : p->m_Mode;
	const int MaxPlayers = pTour ? (int)MAX_PLAYERS : p->m_MaxPlayers;
	const bool Votes = p->m_Votes && !pTour;
	const bool Classes = pTour ? pTour->m_Classes != 0 : p->m_Classes && gs_aAeServerModes[Mode].m_Classes;
	char aBuf[1024];

	WriteLine(File, "# Ecrit par la fenetre du serveur (teeworlds_srv.exe) a chaque lancement.");
	WriteStr(File, "sv_name", p->m_aName[0] ? p->m_aName : "AnnoeuLan");
	WriteStr(File, "sv_gametype", gs_aAeServerModes[Mode].m_pType);
	WriteInt(File, "sv_ae_classes", Classes);
	WriteStr(File, "sv_map", pTour ? pMatch->m_aMap : p->m_aaMap[Mode]);
	WriteStr(File, "sv_maprotation", pTour ? "" : p->m_aaRotation[Mode]);
	WriteInt(File, "sv_scorelimit", pTour ? 0 : p->m_aScore[Mode]);
	WriteInt(File, "sv_timelimit", pTour ? pTour->m_Minutes : p->m_TimeLimit);
	WriteInt(File, "sv_warmup", p->m_Warmup);
	WriteInt(File, "sv_max_clients", MaxPlayers);
	WriteInt(File, "sv_max_clients_per_ip", 4);
	WriteInt(File, "sv_player_slots", MaxPlayers);
	WriteInt(File, "sv_teamdamage", p->m_TeamDamage);
	WriteInt(File, "sv_teambalance_time", p->m_TeamBalance);
	WriteInt(File, "sv_powerups", p->m_Powerups);
	WriteInt(File, "sv_ae_instant_class", p->m_InstantClass);
	WriteInt(File, "sv_ae_class_limit", pTour ? pTour->m_ClassLimit : p->m_ClassLimit);
	WriteInt(File, "sv_ae_medic_selfheal", p->m_Selfheal);
	WriteInt(File, "sv_ae_destructible", p->m_Destructible);
	WriteInt(File, "sv_ae_bots", pTour ? 0 : p->m_Bots);
	WriteInt(File, "sv_ae_tour", pTour != 0);
	WriteInt(File, "sv_ae_bot_level", p->m_BotLevel);
	WriteInt(File, "sv_ae_zone_time", p->m_ZoneTime);
	WriteStr(File, "password", p->m_aPassword);
	if(p->m_aAdminPassword[0])
		WriteStr(File, "sv_rcon_password", p->m_aAdminPassword);
	WriteInt(File, "sv_port", p->m_Port);
	WriteInt(File, "sv_register", 0);
	WriteInt(File, "sv_ae_lan_only", 1);
	WriteInt(File, "sv_vote_kick", Votes);
	WriteInt(File, "sv_vote_spectate", Votes);
	if(Votes)
	{
		WriteLine(File, "add_vote \"Recommencer la partie\" \"restart\"");
		if(gs_aAeServerModes[Mode].m_Classes)
		{
			WriteLine(File, "add_vote \"Avec les classes\" \"sv_ae_classes 1\"");
			WriteLine(File, "add_vote \"Jeu de base, sans classes\" \"sv_ae_classes 0\"");
		}
		WriteLine(File, "add_vote \"Sans bots\" \"sv_ae_bots 0\"");
		for(int i = 4; i <= p->m_MaxPlayers; i += 4)
		{
			str_format(aBuf, sizeof(aBuf), "add_vote \"Bots : compléter à %d joueurs\" \"sv_ae_bots %d\"", i, i);
			WriteLine(File, aBuf);
		}
		for(int i = 0; i < 3; i++)
		{
			str_format(aBuf, sizeof(aBuf), "add_vote \"Bots : niveau %s\" \"sv_ae_bot_level %d\"", s_apBotLevels[i], i+1);
			WriteLine(File, aBuf);
		}
		for(int i = 0; i < p->m_NumMaps; i++)
			if(InRotation(p->m_aaRotation[Mode], p->m_aMaps[i].m_aName))
			{
				str_format(aBuf, sizeof(aBuf), "add_vote \"Carte %s\" \"change_map %s\"", str_length(p->m_aMaps[i].m_aTitle) < 50 ? p->m_aMaps[i].m_aTitle : p->m_aMaps[i].m_aName, p->m_aMaps[i].m_aName);
				WriteLine(File, aBuf);
			}
	}

	WriteLine(File, "");
	WriteLine(File, "# Choix de la fenetre");
	CAeChoice aChoices[32];
	const int Num = AeChoices(p, aChoices);
	for(int i = 0; i < Num; i++)
	{
		str_format(aBuf, sizeof(aBuf), "%s%s", s_pChoiceMark, aChoices[i].m_pName);
		WriteInt(File, aBuf, *aChoices[i].m_pValue);
	}
	str_format(aBuf, sizeof(aBuf), "%sname %s", s_pChoiceMark, p->m_aName);
	WriteLine(File, aBuf);
	str_format(aBuf, sizeof(aBuf), "%spassword %s", s_pChoiceMark, p->m_aPassword);
	WriteLine(File, aBuf);
	str_format(aBuf, sizeof(aBuf), "%sadmin %s", s_pChoiceMark, p->m_aAdminPassword);
	WriteLine(File, aBuf);
	for(int i = 0; i < NUM_MODES; i++)
	{
		str_format(aBuf, sizeof(aBuf), "%smap%d %s", s_pChoiceMark, i, p->m_aaMap[i]);
		WriteLine(File, aBuf);
		str_format(aBuf, sizeof(aBuf), "%srotation%d %s", s_pChoiceMark, i, p->m_aaRotation[i]);
		WriteLine(File, aBuf);
	}
	p->m_TourSetup.Write(AeWriteTourChoice, File);
	io_close(File);
	return true;
}

//////////////////////////////////////////////////
// maps
//////////////////////////////////////////////////
static int AeMapScan(const char *pName, int IsDir, int DirType, void *pUser)
{
	CAeServerWindow *p = (CAeServerWindow *)pUser;
	const char *pSuffix = str_endswith(pName, ".map");
	if(IsDir || !pSuffix || p->m_NumMaps >= MAX_MAPS)
		return 0;
	CAeServerMap Map;
	mem_zero(&Map, sizeof(Map));
	Map.m_Texture.Invalidate();
	str_truncate(Map.m_aName, sizeof(Map.m_aName), pName, pSuffix-pName);
	if(!ValidMapName(Map.m_aName) || pSuffix-pName >= (int)sizeof(Map.m_aName))
		return 0;
	for(int i = 0; i < p->m_NumMaps; i++)
		if(str_comp(p->m_aMaps[i].m_aName, Map.m_aName) == 0)
			return 0;

	AeMapName(Map.m_aTitle, sizeof(Map.m_aTitle), Map.m_aName);
	Map.m_Custom = AeMapIsCustom(Map.m_aName);

	// keep the list sorted
	int Pos = p->m_NumMaps++;
	for(; Pos > 0 && Map < p->m_aMaps[Pos-1]; Pos--)
		p->m_aMaps[Pos] = p->m_aMaps[Pos-1];
	p->m_aMaps[Pos] = Map;
	return 0;
}

// the colours of the tileset which the map uses
struct CAeMapColors
{
	vec3 m_SkyTop, m_SkyBottom, m_Ground, m_Surface;
};

static CAeMapColors AeMapColors(IEngineMap *pFile, int *pTheme)
{
	static const struct { const char *m_pImage; CAeMapColors m_Colors; } s_aThemes[] = {
		{"grass_main", {vec3(0.42f, 0.62f, 0.85f), vec3(0.72f, 0.85f, 0.96f), vec3(0.50f, 0.33f, 0.18f), vec3(0.42f, 0.74f, 0.16f)}},
		{"winter_main", {vec3(0.24f, 0.36f, 0.56f), vec3(0.56f, 0.72f, 0.86f), vec3(0.46f, 0.54f, 0.58f), vec3(0.96f, 0.98f, 1.00f)}},
		{"desert_main", {vec3(0.93f, 0.62f, 0.36f), vec3(0.99f, 0.86f, 0.58f), vec3(0.66f, 0.34f, 0.16f), vec3(0.96f, 0.80f, 0.48f)}},
		{"jungle_main", {vec3(0.10f, 0.26f, 0.24f), vec3(0.34f, 0.54f, 0.38f), vec3(0.42f, 0.29f, 0.16f), vec3(0.72f, 0.55f, 0.36f)}},
	};
	int Start, Num, Best = 0, BestCount = 0;
	const int NumThemes = sizeof(s_aThemes)/sizeof(s_aThemes[0]);
	int aCount[NumThemes] = {0};
	pFile->GetType(MAPITEMTYPE_LAYER, &Start, &Num);
	int StartImage, NumImages;
	pFile->GetType(MAPITEMTYPE_IMAGE, &StartImage, &NumImages);
	for(int i = 0; i < Num; i++)
	{
		const CMapItemLayerTilemap *pLayer = (const CMapItemLayerTilemap *)pFile->GetItem(Start+i, 0, 0);
		if(pLayer->m_Layer.m_Type != LAYERTYPE_TILES || pLayer->m_Image < 0 || pLayer->m_Image >= NumImages)
			continue;
		const CMapItemImage_v1 *pImage = (const CMapItemImage_v1 *)pFile->GetItem(StartImage+pLayer->m_Image, 0, 0);
		const char *pName = (const char *)pFile->GetData(pImage->m_ImageName);
		const int Size = pFile->GetDataSize(pImage->m_ImageName);
		if(!pName || Size <= 0 || pName[Size-1] != 0)
			continue;
		// the last one is in front
		for(int t = 0; t < NumThemes; t++)
			if(str_comp(pName, s_aThemes[t].m_pImage) == 0 && ++aCount[t] >= BestCount)
			{
				Best = t;
				BestCount = aCount[t];
			}
	}
	*pTheme = BestCount ? Best : (int)NUM_MAP_THEMES-1;
	return s_aThemes[Best].m_Colors;
}

// draws a small picture of the map out of its game layer
static void AeLoadMap(CAeServerMap *pMap, IStorage *pStorage, IGraphics *pGraphics)
{
	pMap->m_Loaded = true;
	char aBuf[128];
	str_format(aBuf, sizeof(aBuf), "maps/%s.map", pMap->m_aName);
	IEngineMap *pFile = CreateEngineMap();
	const CMapItemLayerTilemap *pLayer = 0;
	if(pFile->Load(aBuf, pStorage))
	{
		int Start, Num;
		pFile->GetType(MAPITEMTYPE_LAYER, &Start, &Num);
		for(int i = 0; i < Num && !pLayer; i++)
		{
			const CMapItemLayer *pItem = (const CMapItemLayer *)pFile->GetItem(Start+i, 0, 0);
			if(pItem->m_Type == LAYERTYPE_TILES && ((const CMapItemLayerTilemap *)pItem)->m_Flags&TILESLAYERFLAG_GAME)
				pLayer = (const CMapItemLayerTilemap *)pItem;
		}
	}
	const CTile *pTiles = pLayer ? (const CTile *)pFile->GetData(pLayer->m_Data) : 0;
	if(pTiles && pLayer->m_Width > 0 && pLayer->m_Height > 0)
	{
		const int w = pLayer->m_Width, h = pLayer->m_Height;
		// leave out the solid border
		int x0 = w, y0 = h, x1 = -1, y1 = -1;
		bool Red = false, Blue = false;
		int Room = 0;
		for(int y = 0; y < h; y++)
			for(int x = 0; x < w; x++)
			{
				const int Index = pTiles[y*w+x].m_Index;
				if(Index == TILE_SOLID || Index == TILE_NOHOOK)
					continue;
				Room++;
				x0 = min(x0, x); x1 = max(x1, x);
				y0 = min(y0, y); y1 = max(y1, y);
				Red |= Index == ENTITY_OFFSET+ENTITY_FLAGSTAND_RED;
				Blue |= Index == ENTITY_OFFSET+ENTITY_FLAGSTAND_BLUE;
			}
		if(x1 >= 0)
		{
			pMap->m_Valid = true;
			pMap->m_Flags = Red && Blue;
			pMap->m_Size = Room < 2600 ? 0 : Room < 6000 ? 1 : 2;
			x0 = max(x0-2, 0); x1 = min(x1+2, w-1);
			y0 = max(y0-2, 0); y1 = min(y1+2, h-1);
			const int mw = x1-x0+1, mh = y1-y0+1;
			pMap->m_Aspect = mw/(float)mh;
			const CAeMapColors Colors = AeMapColors(pFile, &pMap->m_Theme);
			// two pixels for a tile, big maps are made smaller
			const float Scale = min(2.0f, 512.0f/max(mw, mh));
			const int tw = max(1, (int)(mw*Scale)), th = max(1, (int)(mh*Scale));
			unsigned char *pData = (unsigned char *)mem_alloc(tw*th*4, 1);
			for(int y = 0; y < th; y++)
				for(int x = 0; x < tw; x++)
				{
					const int mx = x0+min((int)(x/Scale), mw-1), my = y0+min((int)(y/Scale), mh-1);
					const int Index = pTiles[my*w+mx].m_Index;
					const float t = y/(float)th;
					vec3 Color = mix(Colors.m_SkyTop, Colors.m_SkyBottom, t);
					if(Index == TILE_SOLID)
					{
						const int Above = my > 0 ? pTiles[(my-1)*w+mx].m_Index : (int)TILE_SOLID;
						Color = Above == TILE_SOLID || Above == TILE_NOHOOK ? Colors.m_Ground : Colors.m_Surface;
					}
					else if(Index == TILE_NOHOOK)
						Color = vec3(0.34f, 0.36f, 0.42f);
					else if(Index == TILE_DEATH)
						Color = vec3(0.80f, 0.22f, 0.20f);
					pData[(y*tw+x)*4+0] = (unsigned char)(Color.r*255);
					pData[(y*tw+x)*4+1] = (unsigned char)(Color.g*255);
					pData[(y*tw+x)*4+2] = (unsigned char)(Color.b*255);
					pData[(y*tw+x)*4+3] = 255;
				}
			// flags and other things to pick up
			for(int my = y0; my <= y1; my++)
				for(int mx = x0; mx <= x1; mx++)
				{
					const int Entity = pTiles[my*w+mx].m_Index-ENTITY_OFFSET;
					const bool Flag = Entity == ENTITY_FLAGSTAND_RED || Entity == ENTITY_FLAGSTAND_BLUE;
					if(!Flag && (Entity < ENTITY_ARMOR_1 || Entity > ENTITY_WEAPON_LASER))
						continue;
					const int Size = Flag ? 3 : 1;
					const vec3 Color = Entity == ENTITY_FLAGSTAND_RED ? vec3(1.0f, 0.15f, 0.15f) : Entity == ENTITY_FLAGSTAND_BLUE ? vec3(0.1f, 0.25f, 1.0f) :
						Entity == ENTITY_HEALTH_1 ? vec3(0.95f, 0.30f, 0.35f) : Entity == ENTITY_ARMOR_1 ? vec3(0.95f, 0.95f, 0.98f) : vec3(1.0f, 0.80f, 0.15f);
					const int cx = (int)((mx-x0+0.5f)*Scale), cy = (int)((my-y0+0.5f)*Scale);
					for(int y = max(cy-Size, 0); y < min(cy+Size, th); y++)
						for(int x = max(cx-Size, 0); x < min(cx+Size, tw); x++)
						{
							pData[(y*tw+x)*4+0] = (unsigned char)(Color.r*255);
							pData[(y*tw+x)*4+1] = (unsigned char)(Color.g*255);
							pData[(y*tw+x)*4+2] = (unsigned char)(Color.b*255);
						}
				}
			pMap->m_Texture = pGraphics->LoadTextureRaw(tw, th, CImageInfo::FORMAT_RGBA, pData, CImageInfo::FORMAT_RGBA, IGraphics::TEXLOAD_NORESAMPLE);
			mem_free(pData);
		}
	}
	pFile->Unload();
	delete pFile;
}

bool AeLoadMapPicture(const char *pName, IStorage *pStorage, IGraphics *pGraphics, IGraphics::CTextureHandle *pTexture, float *pAspect)
{
	CAeServerMap Map;
	mem_zero(&Map, sizeof(Map));
	Map.m_Texture.Invalidate();
	// the name comes from the network
	if(!ValidMapName(pName))
		return false;
	str_copy(Map.m_aName, pName, sizeof(Map.m_aName));
	AeLoadMap(&Map, pStorage, pGraphics);
	*pTexture = Map.m_Texture;
	*pAspect = Map.m_Aspect;
	return Map.m_Valid;
}

const char *AeModeName(const char *pType)
{
	const int Mode = AeModeIndex(pType);
	return Mode >= 0 ? gs_aAeServerModes[Mode].m_pName : pType;
}

// drops maps which don't exist (any more) and makes sure that there is a first map
static void AeCheckMaps(CAeServerWindow *p)
{
	for(int m = 0; m < NUM_MODES; m++)
	{
		char aRotation[MAX_ROTATION] = {0};
		const CAeServerMap *pFirst = 0;
		bool Found = false;
		for(int i = 0; i < p->m_NumMaps; i++)
		{
			const CAeServerMap *pMap = &p->m_aMaps[i];
			if(!pMap->m_Valid || !AeFitsMode(m, pMap->m_Flags))
				continue;
			if(!pFirst || str_comp(pMap->m_aName, gs_aAeServerModes[m].m_pMap) == 0)
				pFirst = pMap;
			Found |= str_comp(pMap->m_aName, p->m_aaMap[m]) == 0;
			if(InRotation(p->m_aaRotation[m], pMap->m_aName) && str_length(aRotation)+str_length(pMap->m_aName)+2 < MAX_ROTATION)
			{
				if(aRotation[0])
					str_append(aRotation, " ", sizeof(aRotation));
				str_append(aRotation, pMap->m_aName, sizeof(aRotation));
			}
		}
		if(!Found)
			str_copy(p->m_aaMap[m], pFirst ? pFirst->m_aName : "", sizeof(p->m_aaMap[m]));
		str_copy(p->m_aaRotation[m], aRotation, sizeof(p->m_aaRotation[m]));
	}
}

static void AeToggleRotation(CAeServerWindow *p, const char *pMap)
{
	char *pRotation = p->m_aaRotation[p->m_Mode];
	const bool Remove = InRotation(pRotation, pMap);
	char aNew[MAX_ROTATION] = {0};
	for(int i = 0; i < p->m_NumMaps; i++)
	{
		const char *pName = p->m_aMaps[i].m_aName;
		const bool This = str_comp(pName, pMap) == 0;
		if(This ? Remove : !InRotation(pRotation, pName))
			continue;
		if(str_length(aNew)+str_length(pName)+2 >= MAX_ROTATION)
			break;
		if(aNew[0])
			str_append(aNew, " ", sizeof(aNew));
		str_append(aNew, pName, sizeof(aNew));
	}
	str_copy(pRotation, aNew, MAX_ROTATION);
}

//////////////////////////////////////////////////
// server process
//////////////////////////////////////////////////
void AeStart(CAeServerWindow *p, IStorage *pStorage, bool Tournament)
{
	p->m_aMessage[0] = 0;
	if(!Tournament && !p->m_aaMap[p->m_Mode][0])
	{
		str_copy(p->m_aMessage, "Il n'y a aucune carte pour ce mode dans le dossier data/maps.", sizeof(p->m_aMessage));
		return;
	}
	// the server reads its tournament out of the file
	if((Tournament && !p->m_TourSaved.Save(pStorage)) || !AeSaveChoices(p, pStorage, Tournament ? &p->m_TourSaved : 0))
	{
		str_copy(p->m_aMessage, "Impossible d'écrire dans le dossier du jeu : décompresse-le d'abord, par exemple sur le Bureau.", sizeof(p->m_aMessage));
		return;
	}
	const char *apArgs[] = {"--ui-pipe", "-f", s_pServerConfig};
	if(!p->m_Process.Start("teeworlds_srv", apArgs, 3))
	{
		str_copy(p->m_aMessage, "teeworlds_srv.exe est introuvable ou bloqué. Il doit rester dans le même dossier que teeworlds.exe.", sizeof(p->m_aMessage));
		return;
	}
	p->m_Page = PAGE_RUNNING;
	p->m_Online = false;
	p->m_Stopping = false;
	p->m_StartTime = time_get();
	p->m_StartedMode = p->m_Mode;
	p->m_StartedPort = p->m_Port;
	p->m_StartedBots = p->m_Bots;
	p->m_StartedBotLevel = p->m_BotLevel;
	p->m_StartedTour = Tournament;
	p->m_TourOnline = p->m_NewTourOnline = false;
	p->m_TourList = 0;
	p->m_EditMatch = -1;
	if(Tournament)
		p->m_Tour = p->m_TourSaved;
	p->m_StartedClasses = p->m_Classes && gs_aAeServerModes[p->m_Mode].m_Classes;
	p->m_HasPassword = p->m_aPassword[0] != 0;
	p->m_aFailure[0] = 0;
	p->m_NumPlayers = p->m_NumNewPlayers = 0;
	str_copy(p->m_aCurrentMap, Tournament ? p->m_Tour.m_aMatches[p->m_Tour.m_Current].m_aMap : p->m_aaMap[p->m_Mode], sizeof(p->m_aCurrentMap));
	str_copy(p->m_aWantedMap, p->m_aCurrentMap, sizeof(p->m_aWantedMap));
	p->m_AddressTime = 0;
}

void AeStop(CAeServerWindow *p)
{
	if(p->m_Stopping)
		return;
	p->m_Stopping = true;
	p->m_StopTime = time_get();
	p->m_Process.RequestStop();
}

static void AeParseLine(CAeServerWindow *p, char *pLine)
{
	if(pLine[0] == 'T' && pLine[1] == '\t')
	{
		AeTourParseLine(p, pLine+2);
		return;
	}
	// fields are separated by tabs, a name is always the last one
	char *apFields[8];
	int Num = 0;
	const int Max = pLine[0] == 'P' ? 7 : 8;
	for(char *pPos = pLine; Num < Max;)
	{
		apFields[Num++] = pPos;
		if(Num == Max)
			break;
		while(*pPos && *pPos != '\t')
			pPos++;
		if(!*pPos)
			break;
		*pPos++ = 0;
	}
	if(str_comp(apFields[0], "X") == 0 && Num >= 2)
		str_copy(p->m_aFailure, apFields[1], sizeof(p->m_aFailure));
	else if(str_comp(apFields[0], "S") == 0 && Num >= 3)
	{
		str_copy(p->m_aNewMap, apFields[2], sizeof(p->m_aNewMap));
		// the players can vote about the bots
		if(Num >= 5 && time_get() > p->m_BotsTime+2*time_freq())
		{
			p->m_StartedBots = clamp(str_toint(apFields[3]), 0, (int)MAX_PLAYERS);
			p->m_StartedBotLevel = clamp(str_toint(apFields[4]), 1, 3);
		}
		p->m_NumNewPlayers = 0;
	}
	else if(str_comp(apFields[0], "P") == 0 && Num == 7 && p->m_NumNewPlayers < MAX_CLIENTS)
	{
		CAeServerPlayer *pPlayer = &p->m_aNewPlayers[p->m_NumNewPlayers++];
		pPlayer->m_ID = clamp(str_toint(apFields[1]), 0, MAX_CLIENTS-1);
		pPlayer->m_Ingame = str_toint(apFields[2]);
		pPlayer->m_Team = str_toint(apFields[3]);
		pPlayer->m_Class = clamp(str_toint(apFields[4]), -1, NUM_AE_CLASSES-1);
		pPlayer->m_Score = str_toint(apFields[5]);
		str_copy(pPlayer->m_aName, str_utf8_check(apFields[6]) ? apFields[6] : "?", sizeof(pPlayer->m_aName));
	}
	else if(str_comp(apFields[0], "E") == 0)
	{
		// the state is complete
		if(str_comp(p->m_aCurrentMap, p->m_aNewMap) != 0)
		{
			str_copy(p->m_aCurrentMap, p->m_aNewMap, sizeof(p->m_aCurrentMap));
			str_copy(p->m_aWantedMap, p->m_aNewMap, sizeof(p->m_aWantedMap));
		}
		mem_copy(p->m_aPlayers, p->m_aNewPlayers, sizeof(p->m_aPlayers));
		p->m_NumPlayers = p->m_NumNewPlayers;
		p->m_Online = true;
		if(p->m_NewTourOnline)
		{
			p->m_Tour = p->m_NewTour;
			mem_copy(p->m_aLive, p->m_aNewLive, sizeof(p->m_aLive));
			mem_copy(p->m_aTourClient, p->m_aNewTourClient, sizeof(p->m_aTourClient));
			p->m_TourOnline = true;
			p->m_NewTourOnline = false;
		}
	}
}

// real players have the first places on the server, bots the last ones
static bool AeIsBot(const CAeServerPlayer *pPlayer) { return pPlayer->m_ID >= MAX_PLAYERS; }

int AeNumHumans(const CAeServerWindow *p)
{
	int Num = 0;
	for(int i = 0; i < p->m_NumPlayers; i++)
		Num += !AeIsBot(&p->m_aPlayers[i]);
	return Num;
}

static void AeUpdate(CAeServerWindow *p, IStorage *pStorage)
{
	char aLine[AE_PIPE_LINE];
	while(p->m_Process.ReadLine(aLine, sizeof(aLine)))
		AeParseLine(p, aLine);
	if(p->m_Page != PAGE_RUNNING)
		return;

	if(p->m_Process.Running())
	{
		// it doesn't react any more
		if(p->m_Stopping && time_get() > p->m_StopTime+4*time_freq())
			p->m_Process.Stop(0);
		else
			return;
	}
	else
		p->m_Process.Stop(0);

	// the last words
	while(p->m_Process.ReadLine(aLine, sizeof(aLine)))
		AeParseLine(p, aLine);
	p->m_Page = PAGE_SETUP;
	AeTourLoad(p, pStorage);
	if(p->m_Confirm != CONFIRM_CLOSE)
		p->m_Confirm = CONFIRM_NONE;
	if(p->m_Stopping)
		str_copy(p->m_aMessage, "Le serveur est arrêté.", sizeof(p->m_aMessage));
	else if(str_comp(p->m_aFailure, "port") == 0)
		str_format(p->m_aMessage, sizeof(p->m_aMessage), "Le port %d est déjà pris : un autre serveur tourne sur ce PC. Ferme-le ou change de port.", p->m_StartedPort);
	else if(str_comp(p->m_aFailure, "host") == 0)
		str_copy(p->m_aMessage, CAeHostPolicy::ForbiddenText(), sizeof(p->m_aMessage));
	else if(str_comp(p->m_aFailure, "map") == 0)
		str_format(p->m_aMessage, sizeof(p->m_aMessage), "La carte %s ne peut pas être chargée. Choisis-en une autre.", CAeMapName(p->m_aCurrentMap).Get());
	else
		str_format(p->m_aMessage, sizeof(p->m_aMessage), "Le serveur s'est arrêté tout seul (code %d). Relance-le.", p->m_Process.ExitCode());
	p->m_Stopping = false;
}

//////////////////////////////////////////////////
// window
//////////////////////////////////////////////////
void CMenus::AeServerInit()
{
	m_pAeServer = new CAeServerWindow();
	AeLoadChoices(m_pAeServer, Storage());
	Storage()->ListDirectory(IStorage::TYPE_ALL, "maps", AeMapScan, m_pAeServer);
	AeTourLoad(m_pAeServer, Storage());
}

void CMenus::AeServerShutdown()
{
	if(!m_pAeServer)
		return;
	if(m_pAeServer->m_Page == PAGE_SETUP)
		AeSaveChoices(m_pAeServer, Storage());
	m_pAeServer->m_Process.Stop(3000);
	delete m_pAeServer;
	m_pAeServer = 0;
}

bool CMenus::AeServerCloseWindow()
{
	if(!m_pAeServer || m_pAeServer->m_Page != PAGE_RUNNING || !AeNumHumans(m_pAeServer) || m_pAeServer->m_Confirm == CONFIRM_CLOSE)
		return true;
	m_pAeServer->m_Confirm = CONFIRM_CLOSE;
	return false;
}

// a raised box with a soft shadow
void CMenus::AePanel(const CUIRect *pRect, float Rounding, int Corners)
{
	const CUIRect Shadow = {pRect->x-1.5f, pRect->y, pRect->w+3.0f, pRect->h+3.0f};
	RenderTools()->DrawUIRect(&Shadow, vec4(0.0f, 0.0f, 0.0f, 0.22f), Corners, Rounding+1.0f);
	RenderTools()->DrawUIRect(pRect, AePanelColor(Config()->m_ClMenuAlpha), Corners, Rounding);
	const CUIRect Line = {pRect->x+Rounding, pRect->y, pRect->w-2*Rounding, 1.0f};
	RenderTools()->DrawUIRect(&Line, vec4(1.0f, 1.0f, 1.0f, 0.16f), 0, 0.0f);
}

// fits the picture of a map into a box
void CMenus::AeMapPicture(const CUIRect *pRect, IGraphics::CTextureHandle Texture, float Aspect)
{
	RenderTools()->DrawUIRect(pRect, vec4(0.03f, 0.06f, 0.12f, 1.0f), CUI::CORNER_ALL, 4.0f);
	if(!Texture.IsValid() || Aspect <= 0.0f)
		return;
	CUIRect Image;
	pRect->Margin(2.0f, &Image);
	const CUIRect Room = Image;
	if(Aspect > Room.w/Room.h)
	{
		Image.h = Room.w/Aspect;
		Image.y += (Room.h-Image.h)/2;
	}
	else
	{
		Image.w = Room.h*Aspect;
		Image.x += (Room.w-Image.w)/2;
	}
	Graphics()->TextureSet(Texture);
	Graphics()->QuadsBegin();
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	IGraphics::CQuadItem Quad(Image.x, Image.y, Image.w, Image.h);
	Graphics()->QuadsDrawTL(&Quad, 1);
	Graphics()->QuadsEnd();
}

// a label which gets smaller until it fits
void CMenus::AeLabel(const CUIRect *pRect, const char *pText, float Size, CUI::EAlignment Align)
{
	const float Width = TextRender()->TextWidth(0, Size, pText, -1, -1.0f);
	if(Width > pRect->w && Width > 0)
		Size *= pRect->w/Width;
	CUIRect Rect = *pRect;
	Rect.y += (pRect->h-Size*1.25f)/2; // centered
	UI()->DoLabel(&Rect, pText, Size, Align);
}

void CMenus::AeTitle(CUIRect *pView, const char *pText)
{
	CUIRect Label;
	pView->HSplitTop(20.0f, &Label, pView);
	TextRender()->TextColor(1.0f, 0.80f, 0.15f, 1.0f);
	AeLabel(&Label, pText, 14.0f, CUI::ALIGN_LEFT);
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
}

int CMenus::AeButton(CButtonContainer *pBC, const char *pText, const CUIRect *pRect, vec4 Color, float Size, int Corners)
{
	// coloured buttons get brighter, the others get the yellow of the logo
	const float Fade = ButtonFade(pBC, 0.2f)/0.2f;
	const bool Plain = Color.r == AE_COLOR_BUTTON.r && Color.b == AE_COLOR_BUTTON.b;
	const vec4 Hot = Plain ? AE_COLOR_ACCENT : vec4(min(Color.r*1.25f, 1.0f), min(Color.g*1.15f, 1.0f), min(Color.b*1.25f, 1.0f), Color.a);
	const vec4 Mixed = mix(Color, Hot, Fade);
	RenderTools()->DrawUIRect(pRect, Mixed, Corners, 7.0f);
	const CUIRect Shine = {pRect->x+7.0f, pRect->y+1.0f, pRect->w-14.0f, 1.0f};
	RenderTools()->DrawUIRect(&Shine, vec4(1.0f, 1.0f, 1.0f, 0.25f*Color.a), 0, 0.0f);
	CUIRect Label;
	pRect->VMargin(8.0f, &Label);
	if(AeIsBright(Mixed))
	{
		TextRender()->TextColor(AE_COLOR_DARKTEXT.r, AE_COLOR_DARKTEXT.g, AE_COLOR_DARKTEXT.b, 1.0f);
		TextRender()->TextOutlineColor(1.0f, 1.0f, 1.0f, 0.2f);
	}
	AeLabel(&Label, pText, Size, CUI::ALIGN_CENTER);
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
	TextRender()->TextOutlineColor(0.0f, 0.0f, 0.0f, 0.3f);
	return UI()->DoButtonLogic(pBC->GetID(), pRect);
}

// [-] label: value [+]
void CMenus::AeNumber(CButtonContainer *pButtons, const CUIRect *pRect, const char *pLabel, int *pValue, int Min, int Max, int Step, const char *pUnit, bool Infinite, const char *pZero)
{
	RenderTools()->DrawUIRect(pRect, AE_COLOR_FIELD, CUI::CORNER_ALL, 5.0f);
	CUIRect Less, More, Label;
	pRect->VSplitLeft(pRect->h*1.3f, &Less, &Label);
	Label.VSplitRight(pRect->h*1.3f, &Label, &More);
	// always go to a multiple of the step
	if(DoButton_Menu(&pButtons[0], "-", 0, &Less, 0, CUI::CORNER_L))
		*pValue = max(Min, (*pValue-1)/Step*Step);
	if(DoButton_Menu(&pButtons[1], "+", 0, &More, 0, CUI::CORNER_R))
		*pValue = min(Max, (*pValue/Step+1)*Step);
	char aBuf[128];
	if(pZero && *pValue == 0)
		str_copy(aBuf, pZero, sizeof(aBuf));
	else if(Infinite && *pValue == 0)
		str_format(aBuf, sizeof(aBuf), "%s : sans limite", pLabel);
	else
		str_format(aBuf, sizeof(aBuf), "%s : %d%s", pLabel, *pValue, pUnit);
	Label.VMargin(4.0f, &Label);
	AeLabel(&Label, aBuf, 12.0f, CUI::ALIGN_CENTER);
}

// two buttons, one of them is active
void CMenus::AeChoice(CButtonContainer *pButtons, const CUIRect *pRect, const char *pLabel, const char *pOff, const char *pOn, int *pValue)
{
	RenderTools()->DrawUIRect(pRect, AE_COLOR_FIELD, CUI::CORNER_ALL, 5.0f);
	CUIRect Label, Left, Right;
	pRect->VSplitMid(&Label, &Right);
	Right.VSplitMid(&Left, &Right);
	Label.VSplitLeft(8.0f, 0, &Label);
	AeLabel(&Label, pLabel, 12.0f, CUI::ALIGN_LEFT);
	if(DoButton_Menu(&pButtons[0], pOff, !*pValue, &Left, 0, 0, 5.0f, 0.2f))
		*pValue = 0;
	if(DoButton_Menu(&pButtons[1], pOn, *pValue, &Right, 0, CUI::CORNER_R, 5.0f, 0.2f))
		*pValue = 1;
}

// number and level of the bots
bool CMenus::AeBots(const CUIRect *pRect, int *pBots, int *pLevel, int Max)
{
	const int Bots = *pBots, Level = *pLevel;
	CUIRect Number, Levels, Button;
	pRect->VSplitMid(&Number, &Levels, 3.0f);
	static CButtonContainer s_aNumber[2], s_aLevels[3];
	*pBots = min(*pBots, Max);
	// a single player is always there
	if(*pBots == 1)
		*pBots = 0;
	AeNumber(s_aNumber, &Number, "Compléter à", pBots, 0, Max, 1, " joueurs", false, "Aucun bot");
	if(*pBots == 1)
		*pBots = Bots > 1 ? 0 : 2;
	const float w = Levels.w/3;
	for(int i = 0; i < 3; i++)
	{
		static const char *s_apNames[3] = {"Facile", "Normal", "Difficile"};
		Levels.VSplitLeft(w, &Button, &Levels);
		if(DoButton_Menu(&s_aLevels[i], s_apNames[i], *pLevel == i+1, &Button, 0, i == 0 ? CUI::CORNER_L : i == 2 ? CUI::CORNER_R : 0, 5.0f, 0.2f))
			*pLevel = i+1;
	}
	return Bots != *pBots || Level != *pLevel;
}

static const char *s_aapFilterNames[NUM_MAP_FILTERS][NUM_MAP_THEMES+1] = {
	{"Toutes", "Originales", "Custom"},
	{"Taille : toutes", "Petites", "Moyennes", "Grandes"},
	{"Décor : tous", "Prairie", "Neige", "Désert", "Jungle", "Autre décor"},
	{"Type : tous", "Arènes", "Avec drapeaux"},
};

// Ignore: a filter which doesn't count
static bool AeFilterMap(const CAeServerWindow *p, const CAeServerMap *pMap, int Mode, int Ignore = -1)
{
	if(!pMap->m_Valid || !AeFitsMode(Mode, pMap->m_Flags))
		return false;
	const int aValues[NUM_MAP_FILTERS] = {pMap->m_Custom, pMap->m_Size, pMap->m_Theme, pMap->m_Flags};
	for(int i = 0; i < NUM_MAP_FILTERS; i++)
		if(i != Ignore && p->m_aMapFilter[i] && p->m_aMapFilter[i]-1 != aValues[i])
			return false;
	return true;
}

void CMenus::AeMapFilters(CUIRect *pView, int Mode)
{
	CAeServerWindow *p = m_pAeServer;
	static CButtonContainer s_aOrigin[3], s_aOthers[NUM_MAP_FILTERS];
	CUIRect Row, Button;
	char aBuf[64];
	// only maps with flags are left, the type is clear
	const bool Flags = !AeFitsMode(Mode, false);
	if(Flags)
		p->m_aMapFilter[MAP_FILTER_TYPE] = 0;

	pView->HSplitTop(23.0f, &Row, pView);
	pView->HSplitTop(4.0f, 0, pView);
	const float w = Row.w/3;
	for(int i = 0; i < 3; i++)
	{
		int Num = 0;
		for(int m = 0; m < p->m_NumMaps; m++)
			Num += AeFilterMap(p, &p->m_aMaps[m], Mode, MAP_FILTER_ORIGIN) && (!i || p->m_aMaps[m].m_Custom == (i == 2));
		str_format(aBuf, sizeof(aBuf), "%s (%d)", s_aapFilterNames[MAP_FILTER_ORIGIN][i], Num);
		Row.VSplitLeft(w, &Button, &Row);
		if(AeButton(&s_aOrigin[i], aBuf, &Button, p->m_aMapFilter[MAP_FILTER_ORIGIN] == i ? AE_COLOR_ACCENT : AE_COLOR_BUTTON, 13.0f, i == 0 ? CUI::CORNER_L : i == 2 ? CUI::CORNER_R : 0))
			p->m_aMapFilter[MAP_FILTER_ORIGIN] = i;
	}

	// a click goes on to the next one which has a map
	pView->HSplitTop(21.0f, &Row, pView);
	pView->HSplitTop(4.0f, 0, pView);
	const int Num = Flags ? 2 : 3;
	const float Width = (Row.w-4.0f*(Num-1))/Num;
	for(int f = 1; f <= Num; f++)
	{
		Row.VSplitLeft(Width, &Button, &Row);
		Row.VSplitLeft(4.0f, 0, &Row);
		int *pValue = &p->m_aMapFilter[f];
		if(!AeButton(&s_aOthers[f], s_aapFilterNames[f][*pValue], &Button, *pValue ? AE_COLOR_ACCENT : AE_COLOR_BUTTON, 12.0f))
			continue;
		bool Found = false;
		while(!Found)
		{
			*pValue = *pValue < NUM_MAP_THEMES && s_aapFilterNames[f][*pValue+1] ? *pValue+1 : 0;
			Found = *pValue == 0;
			for(int m = 0; m < p->m_NumMaps && !Found; m++)
				Found = AeFilterMap(p, &p->m_aMaps[m], Mode);
		}
	}
}

// List: 0 = running server, 1 = free game with the maps that follow, 2 = tournament
void CMenus::AeMapList(CUIRect View, int List, int Mode, char *pSelected)
{
	CAeServerWindow *p = m_pAeServer;
	const bool Setup = List == 1;
	const int Columns = 3;
	AeMapFilters(&View, Mode);
	const float Space = 6.0f;

	static CScrollRegion s_aRegions[3];
	CScrollRegion *pRegion = &s_aRegions[List];
	vec2 Offset(0, 0);
	CScrollRegionParams Params;
	Params.m_ScrollbarWidth = 14.0f;
	Params.m_ScrollSpeed = 10.0f;
	pRegion->Begin(&View, &Offset, &Params);
	View.y += Offset.y;
	View.Margin(Space, &View);
	const float w = (View.w-Space*(Columns-1))/Columns;
	const float h = w*0.62f+22.0f;

	int Num = 0;
	for(int k = 0; k < 2*p->m_NumMaps; k++)
	{
		CAeServerMap *pMap = &p->m_aMaps[k%p->m_NumMaps];
		// first the maps which are made for the mode
		if(!AeFilterMap(p, pMap, Mode) || AeMadeForMode(Mode, pMap) != (k < p->m_NumMaps))
			continue;
		CUIRect Card = {View.x+(Num%Columns)*(w+Space), View.y+(Num/Columns)*(h+Space), w, h};
		Num++;
		CUIRect Area = {Card.x, Card.y, Card.w, Card.h+Space};
		pRegion->AddRect(Area);
		if(pRegion->IsRectClipped(Card))
			continue;

		const bool Selected = str_comp(pSelected, pMap->m_aName) == 0;
		const bool Hot = UI()->HotItem() == &pMap->m_CardID || UI()->HotItem() == &pMap->m_RotationID;
		RenderTools()->DrawUIRect(&Card, Selected ? AE_COLOR_ACCENT : Hot ? vec4(1.0f, 1.0f, 1.0f, 0.55f) : vec4(0.0f, 0.0f, 0.0f, 0.40f), CUI::CORNER_ALL, 6.0f);

		CUIRect Picture, Label, Check;
		Card.Margin(3.0f, &Picture);
		Picture.HSplitBottom(20.0f, &Picture, &Label);
		AeMapPicture(&Picture, pMap->m_Texture, pMap->m_Aspect);
		if(pMap->m_Custom)
		{
			CUIRect Tag = {Picture.x+Picture.w-49.0f, Picture.y+3.0f, 46.0f, 13.0f};
			RenderTools()->DrawUIRect(&Tag, AE_COLOR_ACCENT, CUI::CORNER_ALL, 4.0f);
			TextRender()->TextColor(0.05f, 0.05f, 0.05f, 1.0f);
			TextRender()->TextOutlineColor(1.0f, 1.0f, 1.0f, 0.25f);
			AeLabel(&Tag, "CUSTOM", 9.0f, CUI::ALIGN_CENTER);
			TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
			TextRender()->TextOutlineColor(0.0f, 0.0f, 0.0f, 0.3f);
		}
		if(UI()->DoButtonLogic(&pMap->m_CardID, &Card))
			str_copy(pSelected, pMap->m_aName, sizeof(p->m_aWantedMap));

		Label.VSplitLeft(5.0f, 0, &Label);
		if(Setup)
		{
			// play it again later?
			Label.VSplitRight(22.0f, &Label, &Check);
			const bool In = InRotation(p->m_aaRotation[Mode], pMap->m_aName);
			Graphics()->TextureSet(g_pData->m_aImages[IMAGE_MENUICONS].m_Id);
			Graphics()->QuadsBegin();
			Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
			IGraphics::CQuadItem Box(Check.x+2.0f, Check.y+1.0f, 18.0f, 18.0f);
			if(UI()->HotItem() == &pMap->m_RotationID)
			{
				RenderTools()->SelectSprite(SPRITE_MENU_CHECKBOX_HOVER);
				Graphics()->QuadsDrawTL(&Box, 1);
			}
			RenderTools()->SelectSprite(In ? SPRITE_MENU_CHECKBOX_ACTIVE : SPRITE_MENU_CHECKBOX_INACTIVE);
			Graphics()->QuadsDrawTL(&Box, 1);
			Graphics()->QuadsEnd();
			if(UI()->DoButtonLogic(&pMap->m_RotationID, &Check))
				AeToggleRotation(p, pMap->m_aName);
		}
		if(Selected)
		{
			TextRender()->TextColor(0.05f, 0.05f, 0.05f, 1.0f);
			TextRender()->TextOutlineColor(1.0f, 1.0f, 1.0f, 0.25f);
		}
		AeLabel(&Label, CAeMapName(pMap->m_aName, false), 12.0f, CUI::ALIGN_LEFT);
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
		TextRender()->TextOutlineColor(0.0f, 0.0f, 0.0f, 0.3f);
	}
	pRegion->End();
	if(!Num)
	{
		static CButtonContainer s_ClearButton;
		CUIRect Text = {View.x, View.y+30.0f, View.w, 22.0f}, Button = {View.x+View.w/2-90.0f, View.y+60.0f, 180.0f, 28.0f};
		AeLabel(&Text, "Aucune carte avec ces filtres.", 14.0f, CUI::ALIGN_CENTER);
		if(AeButton(&s_ClearButton, "Enlever les filtres", &Button, AE_COLOR_BUTTON, 14.0f))
			mem_zero(p->m_aMapFilter, sizeof(p->m_aMapFilter));
	}
}

void CMenus::AePort(const CUIRect *pRect)
{
	CAeServerWindow *p = m_pAeServer;
	static char s_aPort[6] = {0};
	static bool s_PortActive = false;
	static float s_Offset = 0.0f;
	const bool PortActive = UI()->LastActiveItem() == &p->m_Port;
	if(!PortActive)
	{
		// leaving the box: take the number or go back to the last good one
		const int Port = str_toint(s_aPort);
		if(s_PortActive && Port >= 1024 && Port <= 65535)
			p->m_Port = Port;
		str_format(s_aPort, sizeof(s_aPort), "%d", p->m_Port);
	}
	s_PortActive = PortActive;
	DoEditBoxOption(&p->m_Port, s_aPort, sizeof(s_aPort), pRect, "Port", 60.0f, &s_Offset);
	// also good when somebody clicks on the start button right away
	const int Typed = str_toint(s_aPort);
	if(Typed >= 1024 && Typed <= 65535)
		p->m_Port = Typed;
}

void CMenus::AeSetupPage(CUIRect View)
{
	CAeServerWindow *p = m_pAeServer;
	CUIRect Row, Button, Left, Right, Bottom;
	const vec4 Yellow = AE_COLOR_ACCENT;

	// game mode
	View.HSplitTop(46.0f, &Row, &View);
	static CButtonContainer s_aModeButtons[NUM_MODES];
	const float ModeWidth = (Row.w-(NUM_MODES-1)*6.0f)/NUM_MODES;
	for(int k = 0; k < NUM_MODES; k++)
	{
		const int i = s_aModeOrder[k];
		CUIRect Icon, Name, Description;
		Row.VSplitLeft(ModeWidth, &Button, &Row);
		Row.VSplitLeft(6.0f, 0, &Row);
		const bool Active = p->m_Mode == i;
		if(Active)
			RenderTools()->DrawUIRect(&Button, Yellow, CUI::CORNER_ALL, 7.0f);
		else
		{
			const float Fade = ButtonFade(&s_aModeButtons[i], 0.2f)/0.2f;
			RenderTools()->DrawUIRect(&Button, mix(AePanelColor(Config()->m_ClMenuAlpha), vec4(0.24f, 0.38f, 0.58f, 0.95f), Fade), CUI::CORNER_ALL, 7.0f);
		}
		if(UI()->DoButtonLogic(s_aModeButtons[i].GetID(), &Button))
			p->m_Mode = i;
		Button.VSplitLeft(5.0f, 0, &Button);
		Button.VSplitLeft(36.0f, &Icon, &Button);
		Icon.HMargin(5.0f, &Icon);
		DoGameIcon(gs_aAeServerModes[i].m_pIcon, &Icon);
		Button.VMargin(4.0f, &Button);
		Button.HMargin(4.0f, &Button);
		Button.HSplitMid(&Name, &Description);
		if(Active)
		{
			TextRender()->TextColor(0.05f, 0.05f, 0.05f, 1.0f);
			TextRender()->TextOutlineColor(1.0f, 1.0f, 1.0f, 0.25f);
		}
		AeLabel(&Name, gs_aAeServerModes[i].m_pIcon, 16.0f, CUI::ALIGN_LEFT);
		AeLabel(&Description, gs_aAeServerModes[i].m_pName, 11.0f, CUI::ALIGN_LEFT);
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
		TextRender()->TextOutlineColor(0.0f, 0.0f, 0.0f, 0.3f);
	}

	View.HSplitTop(8.0f, 0, &View);
	View.HSplitBottom(40.0f, &View, &Bottom);
	View.HSplitBottom(8.0f, &View, 0);
	View.VSplitMid(&Left, &Right, 10.0f);

	// maps
	AePanel(&Left);
	Left.Margin(8.0f, &Left);
	{
		const char *pFile = p->m_aaMap[p->m_Mode];
		char aBuf[256];
		str_format(aBuf, sizeof(aBuf), AeMapIsCustom(pFile) ? "Première carte : %s. Coche les suivantes" : "Première carte : %s (%s). Coche les suivantes", CAeMapName(pFile).Get(), pFile);
		AeTitle(&Left, aBuf);
	}
	AeMapList(Left, 1, p->m_Mode, p->m_aaMap[p->m_Mode]);

	// settings
	AePanel(&Right);
	Right.Margin(8.0f, &Right);
	const float H = 22.0f, S = 3.0f;
	CUIRect A, B;
	#define ROW() Right.HSplitTop(H, &Row, &Right); Right.HSplitTop(S, 0, &Right); Row.VSplitMid(&A, &B, S)

	AeTitle(&Right, "La partie");
	static float s_aOffsets[4];
	ROW();
	DoEditBoxOption(p->m_aName, p->m_aName, sizeof(p->m_aName), &Row, "Nom du serveur", 130.0f, &s_aOffsets[0]);
	ROW();
	DoEditBoxOption(p->m_aPassword, p->m_aPassword, sizeof(p->m_aPassword), &Row, "Mot de passe", 130.0f, &s_aOffsets[1]);
	static CButtonContainer s_aaNumbers[4][2];
	ROW();
	AeNumber(s_aaNumbers[0], &A, "Joueurs max", &p->m_MaxPlayers, 2, MAX_PLAYERS, 1, "", false);
	AeNumber(s_aaNumbers[1], &B, "Score", &p->m_aScore[p->m_Mode], 0, 1000, gs_aAeServerModes[p->m_Mode].m_ScoreStep, "", true);
	ROW();
	AeNumber(s_aaNumbers[2], &A, "Durée", &p->m_TimeLimit, 0, 120, 5, " min", true);
	AeNumber(s_aaNumbers[3], &B, "Échauffement", &p->m_Warmup, 0, 120, 10, " s", false);
	ROW();
	if(DoButton_CheckBox(&p->m_Votes, "Votes des joueurs", p->m_Votes, &A))
		p->m_Votes ^= 1;
	const bool Classes = p->m_Classes && gs_aAeServerModes[p->m_Mode].m_Classes;
	if(DoButton_CheckBox(&p->m_Powerups, Classes ? "Caisses de munitions" : "Bonus ninja", p->m_Powerups, &B))
		p->m_Powerups ^= 1;
	if(gs_aAeServerModes[p->m_Mode].m_Teams)
	{
		ROW();
		if(DoButton_CheckBox(&p->m_TeamDamage, "Tir allié", p->m_TeamDamage, &A))
			p->m_TeamDamage ^= 1;
		if(DoButton_CheckBox(&p->m_TeamBalance, "Équilibrer les équipes", p->m_TeamBalance, &B))
			p->m_TeamBalance ^= 1;
	}

	if(str_comp(gs_aAeServerModes[p->m_Mode].m_pType, "zone") == 0)
	{
		static CButtonContainer s_aZoneButtons[2];
		ROW();
		AeNumber(s_aZoneButtons, &Row, "La zone change de place après", &p->m_ZoneTime, 0, 300, 15, " s", true);
	}

	Right.HSplitTop(4.0f, 0, &Right);
	AeTitle(&Right, "Les bots");
	ROW();
	AeBots(&Row, &p->m_Bots, &p->m_BotLevel, p->m_MaxPlayers);

	Right.HSplitTop(4.0f, 0, &Right);
	AeTitle(&Right, "Les classes");
	if(gs_aAeServerModes[p->m_Mode].m_Classes)
	{
		static CButtonContainer s_aaChoices[2][2];
		ROW();
		AeChoice(s_aaChoices[0], &Row, "Style de jeu", "Jeu de base", "Avec classes", &p->m_Classes);
		if(Classes)
		{
			ROW();
			AeChoice(s_aaChoices[1], &Row, "Changer de classe", "À la mort", "Immédiat", &p->m_InstantClass);
			ROW();
			if(DoButton_CheckBox(&p->m_Selfheal, "Le médecin se soigne seul", p->m_Selfheal, &A))
				p->m_Selfheal ^= 1;
			if(DoButton_CheckBox(&p->m_Destructible, "Tourelles destructibles", p->m_Destructible, &B))
				p->m_Destructible ^= 1;
			if(gs_aAeServerModes[p->m_Mode].m_Teams)
			{
				static CButtonContainer s_aLimit[2];
				ROW();
				AeNumber(s_aLimit, &Row, "Même classe dans une équipe", &p->m_ClassLimit, 0, 8, 1, " au plus", true);
			}
		}
	}
	else
	{
		Right.HSplitTop(H, &Row, &Right);
		AeLabel(&Row, "Ce mode se joue avec les armes de base, sans classes.", 12.0f, CUI::ALIGN_LEFT);
	}

	Right.HSplitTop(4.0f, 0, &Right);
	AeTitle(&Right, "Le réseau");
	ROW();
	AePort(&A);
	DoEditBoxOption(p->m_aAdminPassword, p->m_aAdminPassword, sizeof(p->m_aAdminPassword), &B, "Code admin", 95.0f, &s_aOffsets[3]);
	#undef ROW

	// start
	static CButtonContainer s_StartButton, s_QuitButton;
	Bottom.VSplitLeft(120.0f, &Button, &Bottom);
	Button.HMargin(4.0f, &Button);
	if(AeButton(&s_QuitButton, "Quitter", &Button, AE_COLOR_BUTTON, 16.0f))
		p->m_CloseNow = true;
	Bottom.VSplitRight(250.0f, &Bottom, &Button);
	const bool Forbidden = m_AeHost.Forbidden();
	if(AeButton(&s_StartButton, Forbidden ? "Réservé au PC serveur" : "Lancer le serveur", &Button, Forbidden ? AE_COLOR_BUTTON : AE_COLOR_GREEN, Forbidden ? 16.0f : 20.0f))
	{
		UI()->ClearLastActiveItem();
		if(Forbidden)
			str_copy(p->m_aMessage, CAeHostPolicy::ForbiddenText(), sizeof(p->m_aMessage));
		else
			AeStart(p, Storage(), false);
	}
	if(Forbidden && !p->m_aMessage[0])
		str_copy(p->m_aMessage, CAeHostPolicy::ForbiddenText(), sizeof(p->m_aMessage));
	Bottom.VMargin(10.0f, &Bottom);
	if(p->m_aMessage[0])
	{
		Bottom.HMargin(4.0f, &Bottom);
		RenderTools()->DrawUIRect(&Bottom, AePanelColor(Config()->m_ClMenuAlpha), CUI::CORNER_ALL, 7.0f);
		Bottom.VMargin(8.0f, &Bottom);
		AeLabel(&Bottom, p->m_aMessage, 13.0f, CUI::ALIGN_CENTER);
	}
}

// state on the left, address on the right
void CMenus::AeRunningHead(CUIRect Head, const char *pIcon, const char *pState, vec4 Color, const char *pText)
{
	CAeServerWindow *p = m_pAeServer;
	CUIRect Left, Right, Label;
	char aBuf[256];
	AePanel(&Head);
	Head.Margin(8.0f, &Head);
	CUIRect Icon;
	Head.VSplitLeft(50.0f, &Icon, &Head);
	DoGameIcon(pIcon, &Icon);
	Head.VSplitLeft(8.0f, 0, &Head);
	Head.VSplitMid(&Left, &Right, 10.0f);
	Left.HSplitTop(26.0f, &Label, &Left);
	TextRender()->TextColor(Color.r, Color.g, Color.b, 1.0f);
	AeLabel(&Label, pState, 19.0f, CUI::ALIGN_LEFT);
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
	AeLabel(&Left, pText, 13.0f, CUI::ALIGN_LEFT);
	Right.HSplitTop(26.0f, &Label, &Right);
	// a cable can be plugged in later
	if(!p->m_AddressTime || time_get() > p->m_AddressTime+3*time_freq())
	{
		p->m_NumAddresses = AeLocalAddresses(p->m_aaAddresses, 4);
		p->m_AddressTime = time_get();
	}
	if(p->m_NumAddresses)
	{
		str_format(aBuf, sizeof(aBuf), "Adresse : %s:%d", p->m_aaAddresses[0], p->m_StartedPort);
		AeLabel(&Label, aBuf, 19.0f, CUI::ALIGN_LEFT);
	}
	else
		AeLabel(&Label, "Branche le câble réseau de la LAN.", 16.0f, CUI::ALIGN_LEFT);
	str_copy(aBuf, p->m_HasPassword ? "Sur les autres PC : teeworlds.exe, puis Jouer. Mot de passe demandé." : "Sur les autres PC : teeworlds.exe, puis Jouer.", sizeof(aBuf));
	if(p->m_NumAddresses > 1)
	{
		str_copy(aBuf, "Autre réseau de ce PC : ", sizeof(aBuf));
		for(int i = 1; i < p->m_NumAddresses; i++)
		{
			str_append(aBuf, p->m_aaAddresses[i], sizeof(aBuf));
			if(i+1 < p->m_NumAddresses)
				str_append(aBuf, ", ", sizeof(aBuf));
		}
	}
	AeLabel(&Right, aBuf, 13.0f, CUI::ALIGN_LEFT);
}

void CMenus::AeRunningBottom(CUIRect Bottom)
{
	CAeServerWindow *p = m_pAeServer;
	static CButtonContainer s_StopButton, s_PlayButton;
	CUIRect Button;
	char aBuf[256];
	const bool Ready = p->m_Online && !p->m_Stopping;
	Bottom.VSplitLeft(200.0f, &Button, &Bottom);
	Button.HMargin(4.0f, &Button);
	if(AeButton(&s_StopButton, "Arrêter le serveur", &Button, AE_COLOR_RED, 16.0f))
	{
		if(AeNumHumans(p) && !p->m_Stopping)
			p->m_Confirm = CONFIRM_STOP;
		else
			AeStop(p);
	}
	// the big buttons of a tournament are on the page
	Bottom.VSplitRight(p->m_StartedTour ? 200.0f : 250.0f, &Bottom, &Button);
	if(p->m_StartedTour)
		Button.HMargin(4.0f, &Button);
	const vec4 Color = p->m_StartedTour ? AE_COLOR_BUTTON : AE_COLOR_GREEN;
	// a double click on "Lancer le serveur" must not start the game, and never start it twice
	static int64 s_LastPlay = 0;
	const int64 Now = time_get();
	const bool CanPlay = Ready && Now > p->m_StartTime+time_freq()*3/2 && (!s_LastPlay || Now > s_LastPlay+3*time_freq());
	if(AeButton(&s_PlayButton, "Jouer sur ce PC", &Button, vec4(Color.r, Color.g, Color.b, CanPlay ? 0.95f : 0.35f), p->m_StartedTour ? 16.0f : 20.0f) && CanPlay)
	{
		s_LastPlay = Now;
		str_format(aBuf, sizeof(aBuf), "connect 127.0.0.1:%d", p->m_StartedPort);
		const char *pArg = aBuf;
		CAeProcess::Launch("teeworlds", &pArg, 1);
	}
	Bottom.VMargin(10.0f, &Bottom);
	Bottom.HMargin(4.0f, &Bottom);
	RenderTools()->DrawUIRect(&Bottom, AePanelColor(Config()->m_ClMenuAlpha), CUI::CORNER_ALL, 7.0f);
	Bottom.VMargin(8.0f, &Bottom);
	AeLabel(&Bottom, p->m_StartedTour && p->m_Tour.m_Phase != CAeTournament::PHASE_LOBBY && p->m_Tour.m_Phase != CAeTournament::PHASE_DONE ? "Le tournoi est enregistré : après un arrêt, il reprend au même match." : p->m_StartedTour && p->m_Tour.m_Phase == CAeTournament::PHASE_DONE && p->m_Tour.m_aMatches[0].m_Done ? "Résultats gardés dans le dossier \"utilisateur\\resultats\" du jeu." : "Tu peux réduire cette fenêtre. La fermer arrête le serveur.", 13.0f, CUI::ALIGN_CENTER);
}

void CMenus::AeRunningPage(CUIRect View)
{
	CAeServerWindow *p = m_pAeServer;
	CUIRect Head, Left, Right, Bottom, Row, Button, Label, Icon;
	char aBuf[256];

	// state and address
	View.HSplitTop(66.0f, &Head, &View);
	const char *pState = p->m_Stopping ? "Arrêt du serveur..." : p->m_Online ? "Serveur en ligne" : "Démarrage du serveur...";
	str_format(aBuf, sizeof(aBuf), "%s - %s%s - carte %s", gs_aAeServerModes[p->m_StartedMode].m_pIcon, gs_aAeServerModes[p->m_StartedMode].m_pName,
		p->m_StartedClasses ? ", avec classes" : "", CAeMapName(p->m_aCurrentMap).Get());
	AeRunningHead(Head, gs_aAeServerModes[p->m_StartedMode].m_pIcon, pState, p->m_Online && !p->m_Stopping ? vec4(0.45f, 1.0f, 0.45f, 1.0f) : vec4(1.0f, 1.0f, 1.0f, 1.0f), aBuf);

	View.HSplitTop(8.0f, 0, &View);
	View.HSplitBottom(40.0f, &View, &Bottom);
	View.HSplitBottom(8.0f, &View, 0);
	View.VSplitMid(&Left, &Right, 10.0f);
	const bool Ready = p->m_Online && !p->m_Stopping;

	// maps
	AePanel(&Left);
	Left.Margin(8.0f, &Left);
	AeTitle(&Left, "Changer de carte");
	Left.HSplitBottom(30.0f, &Left, &Row);
	Left.HSplitBottom(6.0f, &Left, 0);
	AeMapList(Left, 0, p->m_StartedMode, p->m_aWantedMap);
	static CButtonContainer s_MapButton, s_RestartButton;
	CUIRect RestartButton;
	Row.VSplitMid(&Button, &RestartButton, 6.0f);
	if(AeButton(&s_MapButton, "Jouer cette carte", &Button, AE_COLOR_BUTTON, 14.0f) && Ready && ValidMapName(p->m_aWantedMap))
	{
		// the same map starts again
		str_format(aBuf, sizeof(aBuf), str_comp(p->m_aWantedMap, p->m_aCurrentMap) == 0 ? "reload" : "sv_map \"%s\"", p->m_aWantedMap);
		p->m_Process.WriteLine(aBuf);
	}
	if(AeButton(&s_RestartButton, "Recommencer la partie", &RestartButton, AE_COLOR_BUTTON, 14.0f) && Ready)
		p->m_Process.WriteLine("restart");

	// players
	AePanel(&Right);
	Right.Margin(8.0f, &Right);
	const int Humans = AeNumHumans(p);
	if(p->m_NumPlayers > Humans)
		str_format(aBuf, sizeof(aBuf), p->m_NumPlayers == Humans+1 ? "Joueurs connectés : %d / %d, et %d bot" : "Joueurs connectés : %d / %d, et %d bots", Humans, p->m_MaxPlayers, p->m_NumPlayers-Humans);
	else
		str_format(aBuf, sizeof(aBuf), "Joueurs connectés : %d / %d", Humans, p->m_MaxPlayers);
	AeTitle(&Right, aBuf);
	Right.HSplitBottom(24.0f, &Right, &Row);
	Right.HSplitBottom(6.0f, &Right, 0);
	if(AeBots(&Row, &p->m_StartedBots, &p->m_StartedBotLevel, p->m_MaxPlayers) && Ready)
	{
		str_format(aBuf, sizeof(aBuf), "sv_ae_bots %d", p->m_StartedBots);
		p->m_Process.WriteLine(aBuf);
		str_format(aBuf, sizeof(aBuf), "sv_ae_bot_level %d", p->m_StartedBotLevel);
		p->m_Process.WriteLine(aBuf);
		// the same with the next start
		p->m_BotsTime = time_get();
		p->m_Bots = p->m_StartedBots;
		p->m_BotLevel = p->m_StartedBotLevel;
	}
	if(!p->m_NumPlayers)
	{
		Right.HSplitTop(30.0f, &Row, 0);
		AeLabel(&Row, p->m_StartedBots ? "Personne pour l'instant. Les bots arrivent avec le premier joueur." : "Personne pour l'instant.", 13.0f, CUI::ALIGN_LEFT);
	}
	static CButtonContainer s_aKickButtons[MAX_CLIENTS];
	const float RowHeight = min(24.0f, Right.h/max(1, p->m_NumPlayers)-2.0f);
	for(int i = 0; i < p->m_NumPlayers; i++)
	{
		const CAeServerPlayer *pPlayer = &p->m_aPlayers[i];
		Right.HSplitTop(RowHeight, &Row, &Right);
		Right.HSplitTop(2.0f, 0, &Right);
		vec4 Color(0.0f, 0.0f, 0.0f, 0.25f);
		if(gs_aAeServerModes[p->m_StartedMode].m_Teams && pPlayer->m_Team == TEAM_RED)
			Color = vec4(0.8f, 0.15f, 0.15f, 0.45f);
		else if(gs_aAeServerModes[p->m_StartedMode].m_Teams && pPlayer->m_Team == TEAM_BLUE)
			Color = vec4(0.15f, 0.3f, 0.9f, 0.45f);
		RenderTools()->DrawUIRect(&Row, Color, CUI::CORNER_ALL, 5.0f);
		Row.VSplitRight(70.0f, &Row, &Button);
		if(AeIsBot(pPlayer))
		{
			TextRender()->TextColor(1.0f, 1.0f, 1.0f, 0.55f);
			AeLabel(&Button, "bot", 12.0f, CUI::ALIGN_CENTER);
			TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
		}
		else if(AeButton(&s_aKickButtons[pPlayer->m_ID], "Exclure", &Button, AE_COLOR_BUTTON, 12.0f, CUI::CORNER_R) && Ready)
		{
			str_format(aBuf, sizeof(aBuf), "kick %d", pPlayer->m_ID);
			p->m_Process.WriteLine(aBuf);
		}
		Row.VSplitLeft(RowHeight+4.0f, &Icon, &Row);
		if(pPlayer->m_Class >= 0)
		{
			Graphics()->TextureSet(g_pData->m_aImages[IMAGE_ANNOEULAN].m_Id);
			Graphics()->QuadsBegin();
			Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
			RenderTools()->SelectSprite(SPRITE_AE_BADGE_SNIPER+pPlayer->m_Class);
			IGraphics::CQuadItem Badge(Icon.x+2.0f, Icon.y+2.0f, RowHeight-4.0f, RowHeight-4.0f);
			Graphics()->QuadsDrawTL(&Badge, 1);
			Graphics()->QuadsEnd();
		}
		Row.VSplitRight(110.0f, &Row, &Label);
		Label.VSplitRight(10.0f, &Label, 0);
		AeLabel(&Row, pPlayer->m_Ingame ? pPlayer->m_aName : "(connexion...)", 13.0f, CUI::ALIGN_LEFT);
		if(pPlayer->m_Ingame && pPlayer->m_Team == TEAM_SPECTATORS)
			str_copy(aBuf, "spectateur", sizeof(aBuf));
		else if(pPlayer->m_Ingame)
			str_format(aBuf, sizeof(aBuf), "%d", pPlayer->m_Score);
		else
			aBuf[0] = 0;
		AeLabel(&Label, aBuf, 13.0f, CUI::ALIGN_RIGHT);
	}

	AeRunningBottom(Bottom);
}

// a question in the middle, the first button (or Escape) changes nothing; -1 = no answer yet
int CMenus::AeConfirm(CUIRect View, const char *pTitle, const char *pText, const char **ppButtons, int NumButtons)
{
	CUIRect Box, Row, Button;
	View.VMargin(max(0.0f, View.w/2-230.0f), &Box);
	Box.HMargin(max(0.0f, Box.h/2-75.0f), &Box);
	AePanel(&Box, 10.0f);
	Box.Margin(16.0f, &Box);
	Box.HSplitTop(30.0f, &Row, &Box);
	AeLabel(&Row, pTitle, 20.0f, CUI::ALIGN_CENTER);
	Box.HSplitTop(30.0f, &Row, &Box);
	AeLabel(&Row, pText, 14.0f, CUI::ALIGN_CENTER);
	Box.HSplitBottom(32.0f, 0, &Row);
	static CButtonContainer s_aButtons[3];
	const float w = (Row.w-(NumButtons-1)*10.0f)/NumButtons;
	int Answer = m_EscapePressed ? 0 : -1;
	for(int i = 0; i < NumButtons; i++)
	{
		Row.VSplitLeft(w, &Button, &Row);
		Row.VSplitLeft(10.0f, 0, &Row);
		if(AeButton(&s_aButtons[i], ppButtons[i], &Button, i ? AE_COLOR_RED : AE_COLOR_BUTTON, 14.0f))
			Answer = i;
	}
	return Answer;
}

void CMenus::RenderAeServer(CUIRect Screen)
{
	CAeServerWindow *p = m_pAeServer;
	AeHostUpdate();
	AeUpdate(p, Storage());

	// logo
	CUIRect Head, View, Label;
	Screen.Margin(12.0f, &View);
	View.HSplitTop(58.0f, &Head, &View);
	View.HSplitTop(6.0f, 0, &View);
	Graphics()->TextureSet(g_pData->m_aImages[IMAGE_BANNER].m_Id);
	Graphics()->QuadsBegin();
	Graphics()->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	IGraphics::CQuadItem Logo(Head.x, Head.y-8.0f, 148.0f, 74.0f);
	Graphics()->QuadsDrawTL(&Logo, 1);
	Graphics()->QuadsEnd();
	Head.VSplitLeft(160.0f, 0, &Label);
	if(p->m_Page == PAGE_SETUP && p->m_Confirm == CONFIRM_NONE)
	{
		static CButtonContainer s_aTabs[2];
		CUIRect Tabs, Tab;
		Label.VSplitRight(290.0f, &Label, &Tabs);
		Tabs.HMargin(13.0f, &Tabs);
		RenderTools()->DrawUIRect(&Tabs, AePanelColor(Config()->m_ClMenuAlpha), CUI::CORNER_ALL, 7.0f);
		Tabs.VSplitMid(&Tab, &Tabs);
		if(AeButton(&s_aTabs[0], "Partie libre", &Tab, p->m_Tab ? AE_COLOR_BUTTON : AE_COLOR_ACCENT, 15.0f, CUI::CORNER_L))
			p->m_Tab = 0;
		if(AeButton(&s_aTabs[1], "Tournoi", &Tabs, p->m_Tab ? AE_COLOR_ACCENT : AE_COLOR_BUTTON, 15.0f, CUI::CORNER_R))
			p->m_Tab = 1;
	}
	AeLabel(&Label, p->m_Page == PAGE_RUNNING ? p->m_aName : p->m_Tab && p->m_ShowResults ? "Les anciens tournois" : p->m_Tab ? "Prépare ton tournoi" : "Prépare ton serveur", 26.0f, CUI::ALIGN_LEFT);

	// the pictures of the maps are made one after the other
	if(p->m_NextLoad < p->m_NumMaps)
	{
		const int64 End = time_get()+time_freq()/50;
		while(p->m_NextLoad < p->m_NumMaps && time_get() < End)
			AeLoadMap(&p->m_aMaps[p->m_NextLoad++], Storage(), Graphics());
		if(p->m_NextLoad == p->m_NumMaps)
		{
			AeCheckMaps(p);
			AeTourCheckMaps(p);
		}
		AeLabel(&View, "Chargement des cartes...", 20.0f, CUI::ALIGN_CENTER);
		return;
	}

	if(p->m_Confirm == CONFIRM_STOP || p->m_Confirm == CONFIRM_CLOSE)
	{
		char aBuf[128];
		const int Humans = AeNumHumans(p);
		str_format(aBuf, sizeof(aBuf), Humans == 1 ? "%d joueur sera déconnecté." : "%d joueurs seront déconnectés.", Humans);
		if(p->m_StartedTour && p->m_Tour.m_Phase != CAeTournament::PHASE_LOBBY && p->m_Tour.m_Phase != CAeTournament::PHASE_DONE)
			str_append(aBuf, " Le tournoi pourra reprendre.", sizeof(aBuf));
		const char *apButtons[] = {"Continuer la partie", "Arrêter"};
		const int Answer = AeConfirm(View, "Arrêter le serveur ?", aBuf, apButtons, 2);
		if(Answer == 1)
		{
			if(p->m_Confirm == CONFIRM_CLOSE)
				p->m_CloseNow = true;
			AeStop(p);
		}
		if(Answer >= 0)
			p->m_Confirm = CONFIRM_NONE;
	}
	else if(p->m_Confirm != CONFIRM_NONE)
		AeTourConfirm(View);
	else if(p->m_Page == PAGE_SETUP && p->m_Tab && p->m_ShowResults)
		AeTourResultsPage(View);
	else if(p->m_Page == PAGE_SETUP && p->m_Tab)
		AeTourSetupPage(View);
	else if(p->m_Page == PAGE_RUNNING && p->m_StartedTour)
		AeTourRunningPage(View);
	else if(p->m_Page == PAGE_SETUP)
		AeSetupPage(View);
	else
		AeRunningPage(View);

	if(p->m_CloseNow)
		Client()->Quit();
}
