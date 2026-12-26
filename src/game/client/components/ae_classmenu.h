/* AnnoeuLan Edition - class selection */
#ifndef GAME_CLIENT_COMPONENTS_AE_CLASSMENU_H
#define GAME_CLIENT_COMPONENTS_AE_CLASSMENU_H
#include <base/vmath.h>
#include <game/client/component.h>

class CAeClassMenu : public CComponent
{
	bool m_Active;
	bool m_AutoOpened;
	bool m_KeepClass;
	int m_Selected;
	vec2 m_Mouse;
	float m_OpenTime;
	float m_aHover[6];

	// key of this menu, it can be changed here
	char m_aKey[64];
	char m_aKeyShown[64];
	float m_KeyTime; // last look at the binds
	bool m_KeyHover;
	bool m_KeyWait; // the next key which is pressed becomes the key
	char m_aKeyNote[128];

	void UpdateKey();
	bool SetKey(int Key);

	static void ConClassMenu(IConsole::IResult *pResult, void *pUserData);
	static void ConClass(IConsole::IResult *pResult, void *pUserData);

	bool Available() const;
	bool Full(int Class) const;
	void Select(int Class);
	void RenderWeapon(int Class, vec2 Center, float Scale, float Time, float Lift);

public:
	CAeClassMenu();

	void Open();
	bool IsActive() const { return m_Active; }
	const char *Key() const { return m_aKeyShown; } // empty without a key

	virtual void OnReset();
	virtual void OnConsoleInit();
	virtual void OnStateChange(int NewState, int OldState);
	virtual void OnRender();
	virtual void OnRelease();
	virtual bool OnMouseMove(float x, float y);
	virtual bool OnInput(IInput::CEvent Event);
};

#endif
