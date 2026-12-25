/* AnnoeuLan Edition - names of the maps, the files keep the ones of the original game */
#ifndef GAME_AE_MAPS_H
#define GAME_AE_MAPS_H

enum
{
	AE_MAP_NAME_SIZE=80,
};

bool AeMapIsCustom(const char *pFile); // not a part of the original game
// "dm1" = "Verdurette", every map which isn't a part of the original game gets a mark behind its name
void AeMapName(char *pBuf, int Size, const char *pFile, bool Mark = true);

class CAeMapName
{
	char m_aName[AE_MAP_NAME_SIZE];
public:
	CAeMapName(const char *pFile, bool Mark = true) { AeMapName(m_aName, sizeof(m_aName), pFile, Mark); }
	operator const char *() const { return m_aName; }
	const char *Get() const { return m_aName; }
};

#endif
