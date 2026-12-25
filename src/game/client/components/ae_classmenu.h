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

	virtual void OnReset();
	virtual void OnConsoleInit();
	virtual void OnStateChange(int NewState, int OldState);
	virtual void OnRender();
	virtual void OnRelease();
	virtual bool OnMouseMove(float x, float y);
	virtual bool OnInput(IInput::CEvent Event);
};

#endif
