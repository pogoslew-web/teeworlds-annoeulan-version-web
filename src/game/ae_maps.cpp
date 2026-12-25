/* AnnoeuLan Edition - names of the maps, the files keep the ones of the original game */
#include <base/system.h>

#include "ae_maps.h"

static const struct { const char *m_pFile; const char *m_pName; } s_aMapNames[] = {
	{"ctf1", "Herbeval"}, // small meadow with two hills
	{"ctf2", "Glacefort"}, // two castles in the snow
	{"ctf3", "Sablenuit"}, // desert at night
	{"ctf4", "Ravinelle"}, // jungle on both sides of a ravine
	{"ctf5", "Nuagîles"}, // islands in the sky
	{"ctf6", "Piranhia"}, // jungle with deadly pits
	{"ctf7", "Prairivale"}, // small meadow
	{"ctf8", "Lunaliane"}, // long jungle in the moonlight
	{"dm1", "Verdurette"}, // small meadow
	{"dm2", "Taupinia"}, // tunnels everywhere
	{"dm3", "Frimabourg"}, // small, snow
	{"dm6", "Sablopuits"}, // desert with a deadly well
	{"dm7", "Luciolia"}, // big, grass at night
	{"dm8", "Crevaglace"}, // ice with a crevasse
	{"dm9", "Mygalia"}, // smallest jungle
	{"lms1", "Survival"}, // two halves for the last ones
};

static const char *OriginalName(const char *pFile)
{
	for(unsigned i = 0; i < sizeof(s_aMapNames)/sizeof(s_aMapNames[0]); i++)
		if(str_comp(pFile, s_aMapNames[i].m_pFile) == 0)
			return s_aMapNames[i].m_pName;
	return 0;
}

bool AeMapIsCustom(const char *pFile)
{
	return !OriginalName(pFile);
}

void AeMapName(char *pBuf, int Size, const char *pFile, bool Mark)
{
	const char *pName = OriginalName(pFile);
	if(pName)
	{
		str_copy(pBuf, pName, Size);
		return;
	}
	str_copy(pBuf, pFile, Size);
	for(char *p = pBuf; *p; p++)
		if(*p == '_')
			*p = ' ';
	if(Mark && pFile[0])
		str_append(pBuf, " (custom)", Size);
}
