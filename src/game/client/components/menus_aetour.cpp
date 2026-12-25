/* AnnoeuLan Edition - the tournament in the server window: choices, registration, matches and
   podium. The server runs the tournament (server/ae_tourhost.cpp), this window sends the
   commands of the organizer and shows what the server says. */
#include <base/math.h>
#include <base/system.h>

#include <engine/graphics.h>
#include <engine/storage.h>
#include <engine/textrender.h>
#include <engine/shared/config.h>
#include <engine/shared/linereader.h>

#include <generated/client_data.h>
#include <generated/protocol.h>

#include <game/client/ae_theme.h>
#include <game/client/render.h>
#include <game/client/ui.h>

#include "menus.h"
#include <game/ae_maps.h>
#include "menus_aeserver.h"

typedef CAeTournament T;

enum
{
	LIVE_PAUSE=0, // 1 = by the organizer, 2 = lost connection
	LIVE_SECONDS,
	LIVE_CANSTART,
	LIVE_MISSING,
	LIVE_PAUSESECONDS,
	LIVE_SUDDENDEATH,
};

static const struct { const char *m_pIcon; const char *m_pName; const char *m_pText; } s_aFormulas[T::NUM_FORMULAS] = {
	{"DM", "Chacun pour soi", "Tous ensemble, des points selon la place"},
	{"TDM", "Équipes fixes", "Toutes se rencontrent, puis une finale"},
	{"LTS", "Équipes mélangées", "Deux nouvelles équipes à chaque carte"},
};

static int ModeOf(const T::CMatch *pMatch) { return max(0, AeModeIndex(T::ModeType(pMatch->m_Mode))); }

static void FormatTime(char *pBuf, int Size, int Seconds) { str_format(pBuf, Size, "%d:%02d", Seconds/60, Seconds%60); }

static void FormatDuration(char *pBuf, int Size, int Minutes)
{
	// nobody needs it to the minute
	Minutes = (Minutes+4)/5*5;
	if(Minutes < 60)
		str_format(pBuf, Size, "environ %d min", Minutes);
	else if(Minutes%60 == 0)
		str_format(pBuf, Size, "environ %d h", Minutes/60);
	else
		str_format(pBuf, Size, "environ %d h %02d", Minutes/60, Minutes%60);
}

//////////////////////////////////////////////////
// data
//////////////////////////////////////////////////
static const CAeServerMap *FindMap(const CAeServerWindow *p, const char *pName)
{
	for(int i = 0; i < p->m_NumMaps; i++)
		if(str_comp(p->m_aMaps[i].m_aName, pName) == 0)
			return &p->m_aMaps[i];
	return 0;
}

// every match needs a map which exists and fits
void AeTourCheckMaps(CAeServerWindow *p)
{
	for(int m = 0; m < T::MAX_MATCHES; m++)
	{
		T::CMatch *pMatch = &p->m_TourSetup.m_aMatches[m];
		const int Mode = ModeOf(pMatch);
		const CAeServerMap *pMap = FindMap(p, pMatch->m_aMap);
		if(pMap && pMap->m_Valid && AeFitsMode(Mode, pMap->m_Flags))
			continue;
		const CAeServerMap *pDefault = FindMap(p, gs_aAeServerModes[Mode].m_pMap);
		if(!pDefault || !pDefault->m_Valid)
			for(int i = 0; i < p->m_NumMaps && !(pDefault && pDefault->m_Valid); i++)
				if(p->m_aMaps[i].m_Valid && AeFitsMode(Mode, p->m_aMaps[i].m_Flags))
					pDefault = &p->m_aMaps[i];
		str_copy(pMatch->m_aMap, pDefault ? pDefault->m_aName : "dm1", sizeof(pMatch->m_aMap));
	}
}

void AeTourLoad(CAeServerWindow *p, IStorage *pStorage)
{
	AeTourListResults(p, pStorage);
	p->m_CanResume = p->m_TourSaved.Load(pStorage) && p->m_TourSaved.m_Phase != T::PHASE_LOBBY && p->m_TourSaved.m_Phase != T::PHASE_DONE;
}

static int ResultScan(const char *pName, int IsDir, int DirType, void *pUser)
{
	CAeServerWindow *p = (CAeServerWindow *)pUser;
	const char *pDate = str_startswith(pName, "tournoi_");
	const char *pEnd = str_endswith(pName, ".txt");
	char aDate[T::DATE_SIZE];
	if(IsDir || !pDate || !pEnd || pEnd <= pDate || pEnd-pDate >= (int)sizeof(aDate))
		return 0;
	str_truncate(aDate, sizeof(aDate), pDate, pEnd-pDate);
	if(!T::ValidDate(aDate))
		return 0;
	int Pos = 0;
	while(Pos < p->m_NumResults && str_comp(aDate, p->m_aaResults[Pos]) < 0)
		Pos++;
	if(Pos >= CAeServerWindow::MAX_RESULTS)
		return 0;
	p->m_NumResults = min(p->m_NumResults+1, (int)CAeServerWindow::MAX_RESULTS);
	for(int i = p->m_NumResults-1; i > Pos; i--)
		str_copy(p->m_aaResults[i], p->m_aaResults[i-1], sizeof(p->m_aaResults[i]));
	str_copy(p->m_aaResults[Pos], aDate, sizeof(p->m_aaResults[Pos]));
	return 0;
}

void AeTourListResults(CAeServerWindow *p, IStorage *pStorage)
{
	p->m_NumResults = 0;
	p->m_Result = -1;
	pStorage->ListDirectory(IStorage::TYPE_SAVE, T::ResultFolder(), ResultScan, p);
}

static void LoadResult(CAeServerWindow *p, IStorage *pStorage, int Result)
{
	p->m_Result = Result;
	p->m_NumResultLines = 0;
	char aName[128];
	T::ResultFile(aName, sizeof(aName), p->m_aaResults[Result]);
	IOHANDLE File = pStorage->OpenFile(aName, IOFLAG_READ, IStorage::TYPE_SAVE);
	if(!File)
		return;
	CLineReader Reader;
	Reader.Init(File);
	while(const char *pLine = Reader.Get())
	{
		// the file can be changed by hand
		if(p->m_NumResultLines >= CAeServerWindow::MAX_RESULT_LINES || !str_utf8_check(pLine))
			break;
		char *pDst = p->m_aaResultLines[p->m_NumResultLines++];
		str_copy(pDst, pLine, sizeof(p->m_aaResultLines[0]));
		while(pDst[0] && !str_utf8_check(pDst))
			pDst[str_length(pDst)-1] = 0;
	}
	io_close(File);
}

void AeTourParseLine(CAeServerWindow *p, const char *pLine)
{
	if(const char *pPos = str_startswith(pLine, "live "))
	{
		// the first line
		for(int i = 0; i < 6; i++)
		{
			p->m_aNewLive[i] = str_toint(pPos);
			while(*pPos && *pPos != ' ')
				pPos++;
			while(*pPos == ' ')
				pPos++;
		}
		p->m_NewTour.Reset();
		p->m_NewTourOnline = true;
		for(int i = 0; i < T::MAX_PEOPLE; i++)
			p->m_aNewTourClient[i] = -1;
	}
	else if(const char *pPos = str_startswith(pLine, "clients"))
	{
		for(int i = 0; i < T::MAX_PEOPLE && *pPos == ' '; i++)
		{
			pPos++;
			p->m_aNewTourClient[i] = str_toint(pPos);
			while(*pPos && *pPos != ' ')
				pPos++;
		}
	}
	else
		p->m_NewTour.ReadLine(pLine);
}

void CMenus::AeTourCommand(const char *pFormat, int a, int b, int c)
{
	char aBuf[128];
	str_format(aBuf, sizeof(aBuf), pFormat, a, b, c);
	if(m_pAeServer->m_Online && !m_pAeServer->m_Stopping)
		m_pAeServer->m_Process.WriteLine(aBuf);
}

//////////////////////////////////////////////////
// choices
//////////////////////////////////////////////////
void CMenus::AeTourSetupPage(CUIRect View)
{
	CAeServerWindow *p = m_pAeServer;
	T &Tour = p->m_TourSetup;
	CUIRect Row, Button, Left, Right, Bottom, A, B, Label;
	char aBuf[256], aTitle[64];

	// formula
	View.HSplitTop(46.0f, &Row, &View);
	static CButtonContainer s_aFormulas_[T::NUM_FORMULAS];
	const float Width = (Row.w-(T::NUM_FORMULAS-1)*6.0f)/T::NUM_FORMULAS;
	for(int i = 0; i < T::NUM_FORMULAS; i++)
	{
		CUIRect Icon, Name, Text;
		Row.VSplitLeft(Width, &Button, &Row);
		Row.VSplitLeft(6.0f, 0, &Row);
		const bool Active = Tour.m_Formula == i;
		const float Fade = ButtonFade(&s_aFormulas_[i], 0.2f)/0.2f;
		RenderTools()->DrawUIRect(&Button, Active ? AE_COLOR_ACCENT : mix(AePanelColor(Config()->m_ClMenuAlpha), vec4(0.24f, 0.38f, 0.58f, 0.95f), Fade), CUI::CORNER_ALL, 7.0f);
		if(UI()->DoButtonLogic(s_aFormulas_[i].GetID(), &Button) && !Active)
		{
			const bool Default = Tour.m_Minutes == T::DefaultMinutes(Tour.m_Formula, Tour.m_NumTeams);
			Tour.SetFormula(i, Tour.m_NumTeams, Tour.TeamFormula() ? 5 : Tour.m_NumMatches);
			if(Default)
				Tour.m_Minutes = T::DefaultMinutes(i, Tour.m_NumTeams);
			AeTourCheckMaps(p);
			p->m_TourMatch = min(p->m_TourMatch, Tour.m_NumMatches-1);
		}
		Button.VSplitLeft(5.0f, 0, &Button);
		Button.VSplitLeft(36.0f, &Icon, &Button);
		Icon.HMargin(5.0f, &Icon);
		DoGameIcon(s_aFormulas[i].m_pIcon, &Icon);
		Button.Margin(4.0f, &Button);
		Button.HSplitMid(&Name, &Text);
		if(Active)
		{
			TextRender()->TextColor(0.05f, 0.05f, 0.05f, 1.0f);
			TextRender()->TextOutlineColor(1.0f, 1.0f, 1.0f, 0.25f);
		}
		AeLabel(&Name, s_aFormulas[i].m_pName, 16.0f, CUI::ALIGN_LEFT);
		AeLabel(&Text, s_aFormulas[i].m_pText, 11.0f, CUI::ALIGN_LEFT);
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
		TextRender()->TextOutlineColor(0.0f, 0.0f, 0.0f, 0.3f);
	}

	View.HSplitTop(8.0f, 0, &View);
	View.HSplitBottom(40.0f, &View, &Bottom);
	View.HSplitBottom(8.0f, &View, 0);
	View.VSplitMid(&Left, &Right, 10.0f);

	// settings and programme
	AePanel(&Right);
	Right.Margin(8.0f, &Right);
	char aDuration[64];
	FormatDuration(aDuration, sizeof(aDuration), Tour.TotalMinutes());
	str_format(aBuf, sizeof(aBuf), "Le programme : %s", aDuration);
	AeTitle(&Right, aBuf);
	static CButtonContainer s_aaModes[T::MAX_MATCHES][T::NUM_MODES];
	static int s_aRowIDs[T::MAX_MATCHES];
	const bool Solo = Tour.m_Formula == T::FORMULA_SOLO;
	for(int m = 0; m < Tour.m_NumMatches; m++)
	{
		T::CMatch *pMatch = &Tour.m_aMatches[m];
		Right.HSplitTop(23.0f, &Row, &Right);
		Right.HSplitTop(3.0f, 0, &Right);
		const bool Selected = p->m_TourMatch == m;
		const bool Hot = UI()->HotItem() == &s_aRowIDs[m];
		RenderTools()->DrawUIRect(&Row, Selected ? AE_COLOR_ACCENT : Hot ? vec4(0.24f, 0.38f, 0.58f, 0.95f) : AE_COLOR_FIELD, CUI::CORNER_ALL, 5.0f);
		CUIRect Click = Row;
		Row.VSplitLeft(8.0f, 0, &Row);
		Row.VSplitLeft(126.0f, &Label, &Row);
		if(!Solo)
		{
			// the buttons are above the row
			CUIRect Modes;
			Row.VSplitRight(150.0f, &Row, &Modes);
			Click.w = Modes.x-Click.x;
			for(int i = T::MODE_TDM; i < T::NUM_MODES; i++)
			{
				Modes.VSplitLeft(50.0f, &Button, &Modes);
				Button.Margin(2.0f, &Button);
				const bool Active = pMatch->m_Mode == i;
				if(AeButton(&s_aaModes[m][i], gs_aAeServerModes[AeModeIndex(T::ModeType(i))].m_pIcon, &Button, Active ? (Selected ? AE_COLOR_DARKTEXT : AE_COLOR_ACCENT) : AE_COLOR_BUTTON, 11.0f))
				{
					pMatch->m_Mode = i;
					p->m_TourMatch = m;
					AeTourCheckMaps(p);
				}
			}
		}
		if(UI()->DoButtonLogic(&s_aRowIDs[m], &Click))
			p->m_TourMatch = m;
		if(Selected)
		{
			TextRender()->TextColor(0.05f, 0.05f, 0.05f, 1.0f);
			TextRender()->TextOutlineColor(1.0f, 1.0f, 1.0f, 0.25f);
		}
		if(Tour.IsFinal(m))
			str_copy(aBuf, "Finale", sizeof(aBuf));
		else
			str_format(aBuf, sizeof(aBuf), "Match %d", m+1);
		AeLabel(&Label, aBuf, 13.0f, CUI::ALIGN_LEFT);
		AeLabel(&Row, CAeMapName(pMatch->m_aMap), 13.0f, CUI::ALIGN_LEFT);
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
		TextRender()->TextOutlineColor(0.0f, 0.0f, 0.0f, 0.3f);
	}

	const float H = 22.0f, S = 3.0f;
	#define ROW() Right.HSplitTop(H, &Row, &Right); Right.HSplitTop(S, 0, &Right); Row.VSplitMid(&A, &B, S)
	Right.HSplitTop(3.0f, 0, &Right);
	AeTitle(&Right, "Les réglages");
	static CButtonContainer s_aaNumbers[2][2], s_aClasses[2];
	static float s_aOffsets[2];
	ROW();
	int Number = Tour.TeamFormula() ? Tour.m_NumTeams : Tour.m_NumMatches;
	const int Before = Number;
	if(Tour.TeamFormula())
		AeNumber(s_aaNumbers[0], &A, "Équipes", &Number, 2, T::MAX_TEAMS, 1, "", false);
	else
		AeNumber(s_aaNumbers[0], &A, "Matchs", &Number, 1, T::MAX_MATCHES, 1, "", false);
	if(Number != Before)
	{
		const bool Default = Tour.m_Minutes == T::DefaultMinutes(Tour.m_Formula, Tour.m_NumTeams);
		Tour.SetFormula(Tour.m_Formula, Tour.TeamFormula() ? Number : Tour.m_NumTeams, Number);
		if(Default)
			Tour.m_Minutes = T::DefaultMinutes(Tour.m_Formula, Tour.m_NumTeams);
		p->m_TourMatch = min(p->m_TourMatch, Tour.m_NumMatches-1);
	}
	AeNumber(s_aaNumbers[1], &B, "Durée d'un match", &Tour.m_Minutes, 1, 30, 1, " min", false);
	ROW();
	AeChoice(s_aClasses, &Row, "Style de jeu", "Jeu de base", "Avec classes", &Tour.m_Classes);
	if(Tour.m_Classes && !Solo)
	{
		static CButtonContainer s_aLimit[2];
		ROW();
		AeNumber(s_aLimit, &Row, "Même classe dans une équipe", &Tour.m_ClassLimit, 0, 8, 1, " au plus", true);
	}
	ROW();
	if(DoButton_CheckBox(&Tour.m_AutoPause, "Pause d'une minute si un joueur est déconnecté", Tour.m_AutoPause, &Row))
		Tour.m_AutoPause ^= 1;
	ROW();
	DoEditBoxOption(p->m_aName, p->m_aName, sizeof(p->m_aName), &Row, "Nom du serveur", 130.0f, &s_aOffsets[0]);
	ROW();
	DoEditBoxOption(p->m_aPassword, p->m_aPassword, sizeof(p->m_aPassword), &A, "Mot de passe", 100.0f, &s_aOffsets[1]);
	AePort(&B);
	#undef ROW

	// map of the selected match
	T::CMatch *pMatch = &Tour.m_aMatches[p->m_TourMatch];
	AePanel(&Left);
	Left.Margin(8.0f, &Left);
	if(Tour.IsFinal(p->m_TourMatch))
		str_copy(aTitle, "Choisis la carte de la finale", sizeof(aTitle));
	else
		str_format(aTitle, sizeof(aTitle), "Choisis la carte du match %d", p->m_TourMatch+1);
	AeTitle(&Left, aTitle);
	AeMapList(Left, 2, ModeOf(pMatch), pMatch->m_aMap);

	// start
	static CButtonContainer s_StartButton, s_QuitButton, s_ResumeButton;
	Bottom.VSplitLeft(120.0f, &Button, &Bottom);
	Button.HMargin(4.0f, &Button);
	if(AeButton(&s_QuitButton, "Quitter", &Button, AE_COLOR_BUTTON, 16.0f))
		p->m_CloseNow = true;
	if(p->m_NumResults)
	{
		static CButtonContainer s_ResultsButton;
		Bottom.VSplitLeft(8.0f, 0, &Bottom);
		Bottom.VSplitLeft(120.0f, &Button, &Bottom);
		Button.HMargin(4.0f, &Button);
		if(AeButton(&s_ResultsButton, "Résultats", &Button, AE_COLOR_BUTTON, 16.0f))
		{
			p->m_ShowResults = true;
			p->m_Result = -1;
		}
	}
	Bottom.VSplitRight(250.0f, &Bottom, &Button);
	if(AeButton(&s_StartButton, p->m_CanResume ? "Nouveau tournoi" : "Ouvrir les inscriptions", &Button, AE_COLOR_GREEN, 20.0f))
	{
		UI()->ClearLastActiveItem();
		if(p->m_CanResume)
			p->m_Confirm = CONFIRM_OVERWRITE;
		else
		{
			p->m_TourSaved = Tour;
			AeStart(p, Storage(), true);
		}
	}
	Bottom.VMargin(10.0f, &Bottom);
	Bottom.HMargin(4.0f, &Bottom);
	if(p->m_CanResume)
	{
		p->m_TourSaved.MatchTitle(p->m_TourSaved.m_Current, aTitle, sizeof(aTitle));
		str_format(aBuf, sizeof(aBuf), "Reprendre le tournoi (%s)", aTitle);
		Bottom.VSplitRight(280.0f, &Bottom, &Button);
		Bottom.VSplitRight(10.0f, &Bottom, 0);
		if(AeButton(&s_ResumeButton, aBuf, &Button, AE_COLOR_ACCENT, 16.0f))
		{
			UI()->ClearLastActiveItem();
			AeStart(p, Storage(), true);
			return;
		}
	}
	if(p->m_aMessage[0])
	{
		RenderTools()->DrawUIRect(&Bottom, AePanelColor(Config()->m_ClMenuAlpha), CUI::CORNER_ALL, 7.0f);
		Bottom.VMargin(8.0f, &Bottom);
		AeLabel(&Bottom, p->m_aMessage, 13.0f, CUI::ALIGN_CENTER);
	}
}

//////////////////////////////////////////////////
// questions
//////////////////////////////////////////////////
void CMenus::AeTourConfirm(CUIRect View)
{
	CAeServerWindow *p = m_pAeServer;
	const T &Tour = p->m_Tour;
	char aText[256], aaSides[2][T::NAME_SIZE];
	int Answer;
	if(p->m_Confirm == CONFIRM_OVERWRITE)
	{
		const char *apButtons[] = {"Annuler", "Nouveau tournoi"};
		str_format(aText, sizeof(aText), "Le tournoi en cours (%d matchs joués) sera effacé.", p->m_TourSaved.m_Current);
		Answer = AeConfirm(View, "Recommencer à zéro ?", aText, apButtons, 2);
		if(Answer == 1)
		{
			p->m_TourSaved = p->m_TourSetup;
			p->m_Confirm = CONFIRM_NONE;
			AeStart(p, Storage(), true);
		}
	}
	else if(p->m_Confirm == CONFIRM_FORFEIT)
	{
		Tour.SideName(Tour.m_Current, 0, aaSides[0], sizeof(aaSides[0]));
		Tour.SideName(Tour.m_Current, 1, aaSides[1], sizeof(aaSides[1]));
		const char *apButtons[] = {"Annuler", aaSides[0], aaSides[1]};
		Answer = AeConfirm(View, "Quelle équipe abandonne ?", "L'autre équipe gagne le match, le tournoi continue.", apButtons, 3);
		if(Answer > 0)
			AeTourCommand("tour_forfeit %d", Answer-1);
	}
	else if(p->m_Confirm == CONFIRM_REPLAY)
	{
		const char *apButtons[] = {"Annuler", "Rejouer"};
		const bool Previous = Tour.m_Phase == T::PHASE_WAIT;
		Answer = AeConfirm(View, Previous ? "Rejouer le match d'avant ?" : "Rejouer ce match ?", Previous || Tour.m_Phase != T::PHASE_RUNNING ? "Son résultat est effacé." : "Il recommence depuis le début.", apButtons, 2);
		if(Answer == 1)
			AeTourCommand("tour_replay");
	}
	else
	{
		const char *apButtons[] = {"Continuer", "Terminer"};
		Answer = AeConfirm(View, "Terminer le tournoi maintenant ?", "Le podium est fait avec les matchs déjà joués.", apButtons, 2);
		if(Answer == 1)
			AeTourCommand("tour_end");
	}
	if(Answer >= 0)
		p->m_Confirm = CONFIRM_NONE;
}

//////////////////////////////////////////////////
// lists
//////////////////////////////////////////////////
// one small coloured button for each team
bool CMenus::AeTourTeamButtons(int Person, CUIRect *pRow)
{
	CAeServerWindow *p = m_pAeServer;
	T &Tour = p->m_Tour;
	static CButtonContainer s_aaButtons[T::MAX_PEOPLE][T::MAX_TEAMS];
	const bool Locked = Tour.m_Phase == T::PHASE_RUNNING;
	CUIRect Buttons, Button;
	pRow->VSplitRight(Tour.m_NumTeams*24.0f, pRow, &Buttons);
	bool Changed = false;
	for(int t = 0; t < Tour.m_NumTeams; t++)
	{
		Buttons.VSplitLeft(24.0f, &Button, &Buttons);
		Button.Margin(3.0f, &Button);
		const bool Active = Tour.m_aPeople[Person].m_Team == t;
		const float Fade = Locked ? 0.0f : ButtonFade(&s_aaButtons[Person][t], 0.2f)/0.2f;
		if(Active)
		{
			RenderTools()->DrawUIRect(&Button, vec4(1.0f, 1.0f, 1.0f, 0.95f), CUI::CORNER_ALL, 5.0f);
			Button.Margin(2.0f, &Button);
		}
		RenderTools()->DrawUIRect(&Button, AeTeamColor(t, Active ? 1.0f : 0.30f+0.4f*Fade), CUI::CORNER_ALL, 4.0f);
		if(UI()->DoButtonLogic(s_aaButtons[Person][t].GetID(), &Button) && !Locked && !Active)
		{
			AeTourCommand("tour_team %d %d", Person, t);
			Tour.m_aPeople[Person].m_Team = t;
			Changed = true;
		}
	}
	return Changed;
}

void CMenus::AeTourPeople(CUIRect View)
{
	CAeServerWindow *p = m_pAeServer;
	T &Tour = p->m_Tour;
	CUIRect Row, Button, Label;
	if(!Tour.m_NumPeople)
	{
		View.HSplitTop(30.0f, &Row, 0);
		AeLabel(&Row, "Les joueurs arrivent ici tout seuls : teeworlds.exe, puis Jouer.", 13.0f, CUI::ALIGN_LEFT);
		return;
	}

	static CScrollRegion s_Region;
	vec2 Offset(0, 0);
	CScrollRegionParams Params;
	Params.m_ScrollbarWidth = 14.0f;
	Params.m_ScrollSpeed = 10.0f;
	const float ViewHeight = View.h;
	s_Region.Begin(&View, &Offset, &Params);
	View.y += Offset.y;
	static CButtonContainer s_aPlayButtons[T::MAX_PEOPLE], s_aKickButtons[T::MAX_PEOPLE];
	int Remove = -1;
	const float Height = clamp(ViewHeight/Tour.m_NumPeople-1.5f, 19.0f, 22.0f);
	for(int i = 0; i < Tour.m_NumPeople; i++)
	{
		T::CPerson *pPerson = &Tour.m_aPeople[i];
		View.HSplitTop(Height, &Row, &View);
		View.HSplitTop(1.5f, 0, &View);
		s_Region.AddRect(Row);
		if(s_Region.IsRectClipped(Row))
			continue;
		vec4 Color = AE_COLOR_FIELD;
		if(!pPerson->m_Out && Tour.TeamFormula() && pPerson->m_Team >= 0)
			Color = AeTeamColor(pPerson->m_Team, 0.38f);
		RenderTools()->DrawUIRect(&Row, Color, CUI::CORNER_ALL, 5.0f);

		// put out of the server, or out of the list when somebody left before the start
		Row.VSplitRight(60.0f, &Row, &Button);
		const int Client = p->m_aTourClient[i];
		if(pPerson->m_Present && Client >= 0)
		{
			if(AeButton(&s_aKickButtons[i], "Exclure", &Button, AE_COLOR_BUTTON, 11.0f, CUI::CORNER_R))
				AeTourCommand("kick %d", Client);
		}
		else if(!pPerson->m_Present && Tour.m_Phase == T::PHASE_LOBBY)
		{
			if(AeButton(&s_aKickButtons[i], "Retirer", &Button, AE_COLOR_BUTTON, 11.0f, CUI::CORNER_R))
				Remove = i;
		}
		Row.VSplitRight(2.0f, &Row, 0);
		Row.VSplitRight(66.0f, &Row, &Button);
		if(AeButton(&s_aPlayButtons[i], pPerson->m_Out ? "Regarde" : "Joue", &Button, pPerson->m_Out ? AE_COLOR_BUTTON : AE_COLOR_GREEN, 11.0f, 0))
		{
			AeTourCommand("tour_out %d %d", i, !pPerson->m_Out);
			pPerson->m_Out = !pPerson->m_Out;
		}
		Row.VSplitRight(4.0f, &Row, 0);
		if(Tour.TeamFormula() && !pPerson->m_Out)
			AeTourTeamButtons(i, &Row);
		if(!pPerson->m_Present)
		{
			Row.VSplitRight(54.0f, &Row, &Label);
			TextRender()->TextColor(1.0f, 0.75f, 0.35f, 1.0f);
			AeLabel(&Label, "absent", 11.0f, CUI::ALIGN_CENTER);
		}
		Row.VSplitLeft(8.0f, 0, &Row);
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, pPerson->m_Present && !pPerson->m_Out ? 1.0f : 0.55f);
		AeLabel(&Row, pPerson->m_aName, 13.0f, CUI::ALIGN_LEFT);
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
	}
	s_Region.End();
	if(Remove >= 0)
	{
		AeTourCommand("tour_remove %d", Remove);
		Tour.RemovePerson(Remove);
	}
}

void CMenus::AeTourRanking(CUIRect View)
{
	CAeServerWindow *p = m_pAeServer;
	const T &Tour = p->m_Tour;
	CUIRect Row, Label, Less, More, Buttons;
	T::CRank aRanks[T::MAX_PEOPLE];
	const int Num = Tour.Ranking(aRanks);
	const bool Started = Tour.m_aMatches[0].m_Done;
	static CButtonContainer s_aaButtons[T::MAX_PEOPLE][2];
	char aBuf[64];

	static CScrollRegion s_Region;
	vec2 Offset(0, 0);
	CScrollRegionParams Params;
	Params.m_ScrollbarWidth = 14.0f;
	Params.m_ScrollSpeed = 10.0f;
	s_Region.Begin(&View, &Offset, &Params);
	View.y += Offset.y;
	const float Height = Tour.TeamFormula() ? 34.0f : 22.0f;
	for(int i = 0; i < Num; i++)
	{
		const T::CRank *r = &aRanks[i];
		View.HSplitTop(Height, &Row, &View);
		View.HSplitTop(Tour.TeamFormula() ? 4.0f : 1.5f, 0, &View);
		s_Region.AddRect(Row);
		if(s_Region.IsRectClipped(Row))
			continue;
		const bool First = r->m_Rank == 1 && r->m_Played;
		RenderTools()->DrawUIRect(&Row, Tour.TeamFormula() ? AeTeamColor(r->m_ID, 0.38f) : First ? vec4(AE_COLOR_ACCENT.r, AE_COLOR_ACCENT.g, AE_COLOR_ACCENT.b, 0.30f) : AE_COLOR_FIELD, CUI::CORNER_ALL, 5.0f);
		Row.VSplitLeft(34.0f, &Label, &Row);
		// everybody is equal before the first result
		if(Started)
			str_format(aBuf, sizeof(aBuf), "%d.", r->m_Rank);
		else
			str_copy(aBuf, "-", sizeof(aBuf));
		AeLabel(&Label, aBuf, Tour.TeamFormula() ? 17.0f : 13.0f, CUI::ALIGN_CENTER);
		// a bonus or a penalty
		Row.VSplitRight(48.0f, &Row, &Buttons);
		Buttons.VSplitMid(&Less, &More);
		if(DoButton_Menu(&s_aaButtons[r->m_ID][0], "-", 0, &Less, 0, 0))
			AeTourCommand("tour_adjust %d -1", r->m_ID);
		if(DoButton_Menu(&s_aaButtons[r->m_ID][1], "+", 0, &More, 0, CUI::CORNER_R))
			AeTourCommand("tour_adjust %d 1", r->m_ID);
		Row.VSplitRight(62.0f, &Row, &Label);
		Label.VSplitRight(8.0f, &Label, 0);
		str_format(aBuf, sizeof(aBuf), "%d pts", r->m_Points);
		AeLabel(&Label, aBuf, Tour.TeamFormula() ? 17.0f : 13.0f, CUI::ALIGN_RIGHT);
		Row.VSplitRight(Tour.TeamFormula() ? 110.0f : 40.0f, &Row, &Label);
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, 0.65f);
		if(Tour.TeamFormula())
			str_format(aBuf, sizeof(aBuf), r->m_Won == 1 ? "%d victoire (%+d)" : "%d victoires (%+d)", r->m_Won, r->m_Diff);
		else if(r->m_Gain)
			str_format(aBuf, sizeof(aBuf), "+%d", r->m_Gain);
		else
			aBuf[0] = 0;
		AeLabel(&Label, aBuf, 11.0f, CUI::ALIGN_RIGHT);
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
		AeLabel(&Row, Tour.TeamFormula() ? Tour.m_aaTeamNames[r->m_ID] : Tour.m_aPeople[r->m_ID].m_aName, Tour.TeamFormula() ? 16.0f : 13.0f, CUI::ALIGN_LEFT);
	}
	s_Region.End();
}

// the scores of everybody in a match without teams
void CMenus::AeTourEditPoints(CUIRect View)
{
	CAeServerWindow *p = m_pAeServer;
	const T &Tour = p->m_Tour;
	const int Match = p->m_EditMatch;
	const T::CMatch *pMatch = &Tour.m_aMatches[Match];
	CUIRect Row, Button, Label;
	char aBuf[256];
	str_format(aBuf, sizeof(aBuf), "Match %d, %s : corrige les scores du jeu", Match+1, CAeMapName(pMatch->m_aMap).Get());
	AeTitle(&View, aBuf);
	View.HSplitBottom(28.0f, &View, &Row);
	View.HSplitBottom(6.0f, &View, 0);
	static CButtonContainer s_OkButton, s_CancelButton;
	Row.VSplitMid(&Button, &Row, 6.0f);
	bool Close = AeButton(&s_CancelButton, "Annuler", &Button, AE_COLOR_BUTTON, 14.0f) || m_EscapePressed;
	if((AeButton(&s_OkButton, "Enregistrer", &Row, AE_COLOR_GREEN, 14.0f) || m_EnterPressed) && !Close)
	{
		// only what is new
		int Num = 0;
		str_format(aBuf, sizeof(aBuf), "tour_points %d", Match);
		for(int i = 0; i < Tour.m_NumPeople; i++)
		{
			const int Points = clamp(str_toint(p->m_aaEditPoints[i]), -999, 9999);
			if(pMatch->m_aSide[i] == T::SIDE_NONE || !p->m_aaEditPoints[i][0] || Points == clamp(pMatch->m_aPoints[i], -999, 9999))
				continue;
			char aPart[32];
			str_format(aPart, sizeof(aPart), " %d %d", i, Points);
			str_append(aBuf, aPart, sizeof(aBuf));
			Num++;
		}
		if(Num && p->m_Online && !p->m_Stopping)
			p->m_Process.WriteLine(aBuf);
		Close = true;
	}
	if(Close)
	{
		p->m_EditMatch = -1;
		UI()->ClearLastActiveItem();
		return;
	}

	// best score first, as it was before
	int aList[T::MAX_PEOPLE], Num = 0;
	for(int i = 0; i < Tour.m_NumPeople; i++)
	{
		if(pMatch->m_aSide[i] == T::SIDE_NONE)
			continue;
		int k = Num++;
		for(; k > 0 && pMatch->m_aPoints[aList[k-1]] < pMatch->m_aPoints[i]; k--)
			aList[k] = aList[k-1];
		aList[k] = i;
	}
	static CScrollRegion s_Region;
	static float s_aOffsets[T::MAX_PEOPLE];
	vec2 Offset(0, 0);
	CScrollRegionParams Params;
	Params.m_ScrollbarWidth = 14.0f;
	Params.m_ScrollSpeed = 10.0f;
	const float Height = clamp(View.h/max(1, Num)-1.5f, 19.0f, 22.0f);
	s_Region.Begin(&View, &Offset, &Params);
	View.y += Offset.y;
	for(int k = 0; k < Num; k++)
	{
		const int i = aList[k];
		View.HSplitTop(Height, &Row, &View);
		View.HSplitTop(1.5f, 0, &View);
		s_Region.AddRect(Row);
		if(s_Region.IsRectClipped(Row))
			continue;
		RenderTools()->DrawUIRect(&Row, AE_COLOR_FIELD, CUI::CORNER_ALL, 5.0f);
		Row.VSplitRight(70.0f, &Label, &Button);
		Label.VSplitLeft(8.0f, 0, &Label);
		AeLabel(&Label, Tour.m_aPeople[i].m_aName, 13.0f, CUI::ALIGN_LEFT);
		Button.Margin(1.0f, &Button);
		RenderTools()->DrawUIRect(&Button, vec4(1.0f, 1.0f, 1.0f, 0.22f), CUI::CORNER_ALL, 5.0f);
		DoEditBox(&p->m_aaEditPoints[i], &Button, p->m_aaEditPoints[i], 6, 12.0f, &s_aOffsets[i]);
	}
	s_Region.End();
}

// ranking or players
void CMenus::AeTourLists(CUIRect View)
{
	CAeServerWindow *p = m_pAeServer;
	CUIRect Tabs, Tab;
	AePanel(&View);
	View.Margin(8.0f, &View);
	if(p->m_EditMatch >= 0 && p->m_Tour.m_Formula == T::FORMULA_SOLO)
	{
		if(p->m_Tour.m_aMatches[p->m_EditMatch].m_Done)
		{
			AeTourEditPoints(View);
			return;
		}
		p->m_EditMatch = -1; // it is played again
	}
	View.HSplitTop(24.0f, &Tabs, &View);
	View.HSplitTop(6.0f, 0, &View);
	Tabs.VSplitMid(&Tab, &Tabs);
	static CButtonContainer s_aTabs[2];
	char aBuf[64];
	int Present = 0;
	for(int i = 0; i < p->m_Tour.m_NumPeople; i++)
		Present += p->m_Tour.m_aPeople[i].m_Present;
	str_format(aBuf, sizeof(aBuf), "Joueurs (%d)", Present);
	if(AeButton(&s_aTabs[0], "Classement", &Tab, p->m_TourList ? AE_COLOR_BUTTON : AE_COLOR_ACCENT, 13.0f, CUI::CORNER_L))
		p->m_TourList = 0;
	if(AeButton(&s_aTabs[1], aBuf, &Tabs, p->m_TourList ? AE_COLOR_ACCENT : AE_COLOR_BUTTON, 13.0f, CUI::CORNER_R))
		p->m_TourList = 1;
	if(p->m_TourList)
		AeTourPeople(View);
	else
		AeTourRanking(View);
}

// all matches with their results
void CMenus::AeTourProgram(CUIRect View)
{
	CAeServerWindow *p = m_pAeServer;
	const T &Tour = p->m_Tour;
	CUIRect Row, Label, Icon, Button;
	char aBuf[256], aaSides[2][T::NAME_SIZE];
	static CButtonContainer s_aEditButtons[T::MAX_MATCHES], s_OkButton, s_CancelButton;
	static float s_aOffsets[2];
	const bool Playing = Tour.m_Phase != T::PHASE_LOBBY && Tour.m_Phase != T::PHASE_DONE;
	for(int m = 0; m < Tour.m_NumMatches; m++)
	{
		const T::CMatch *pMatch = &Tour.m_aMatches[m];
		View.HSplitTop(23.0f, &Row, &View);
		View.HSplitTop(3.0f, 0, &View);
		const bool Now = Playing && m == Tour.m_Current;
		RenderTools()->DrawUIRect(&Row, Now ? vec4(AE_COLOR_ACCENT.r, AE_COLOR_ACCENT.g, AE_COLOR_ACCENT.b, 0.30f) : AE_COLOR_FIELD, CUI::CORNER_ALL, 5.0f);
		Row.VSplitLeft(6.0f, 0, &Row);
		Row.VSplitLeft(40.0f, &Label, &Row);
		if(Tour.IsFinal(m))
			str_copy(aBuf, "Finale", sizeof(aBuf));
		else
			str_format(aBuf, sizeof(aBuf), "%d", m+1);
		AeLabel(&Label, aBuf, 12.0f, CUI::ALIGN_LEFT);
		Row.VSplitLeft(23.0f, &Icon, &Row);
		Icon.Margin(1.0f, &Icon);
		DoGameIcon(gs_aAeServerModes[ModeOf(pMatch)].m_pIcon, &Icon);
		Row.VSplitLeft(5.0f, 0, &Row);
		Row.VSplitLeft(126.0f, &Label, &Row);
		AeLabel(&Label, CAeMapName(pMatch->m_aMap), 12.0f, CUI::ALIGN_LEFT);
		Row.VSplitLeft(6.0f, 0, &Row);

		const bool Editable = pMatch->m_Done;
		Tour.SideName(m, 0, aaSides[0], sizeof(aaSides[0]));
		Tour.SideName(m, 1, aaSides[1], sizeof(aaSides[1]));
		if(Editable && p->m_EditMatch == m && Tour.m_Formula != T::FORMULA_SOLO)
		{
			CUIRect A, B;
			Row.VSplitRight(26.0f, &Row, &Button);
			if(AeButton(&s_CancelButton, "X", &Button, AE_COLOR_BUTTON, 12.0f, CUI::CORNER_R))
				p->m_EditMatch = -1;
			Row.VSplitRight(36.0f, &Row, &Button);
			const bool Final = Tour.IsFinal(m) && str_toint(p->m_aaEditScore[0]) == str_toint(p->m_aaEditScore[1]);
			if((AeButton(&s_OkButton, "OK", &Button, Final ? AE_COLOR_BUTTON : AE_COLOR_GREEN, 12.0f, 0) || m_EnterPressed) && !Final)
			{
				AeTourCommand("tour_score %d %d %d", m, clamp(str_toint(p->m_aaEditScore[0]), 0, 9999), clamp(str_toint(p->m_aaEditScore[1]), 0, 9999));
				p->m_EditMatch = -1;
				UI()->ClearLastActiveItem();
			}
			Row.VSplitRight(4.0f, &Row, 0);
			Row.VSplitMid(&A, &B, 4.0f);
			A.VSplitRight(44.0f, &Label, &A);
			B.VSplitLeft(44.0f, &B, &Button);
			AeLabel(&Label, aaSides[0], 12.0f, CUI::ALIGN_LEFT);
			Button.VSplitLeft(4.0f, 0, &Button);
			AeLabel(&Button, aaSides[1], 12.0f, CUI::ALIGN_LEFT);
			A.HMargin(1.0f, &A);
			B.HMargin(1.0f, &B);
			RenderTools()->DrawUIRect(&A, vec4(1.0f, 1.0f, 1.0f, 0.22f), CUI::CORNER_ALL, 5.0f);
			RenderTools()->DrawUIRect(&B, vec4(1.0f, 1.0f, 1.0f, 0.22f), CUI::CORNER_ALL, 5.0f);
			DoEditBox(&p->m_aaEditScore[0], &A, p->m_aaEditScore[0], 6, 12.0f, &s_aOffsets[0]);
			DoEditBox(&p->m_aaEditScore[1], &B, p->m_aaEditScore[1], 6, 12.0f, &s_aOffsets[1]);
			continue;
		}
		if(Editable)
		{
			Row.VSplitRight(62.0f, &Row, &Button);
			Row.VSplitRight(4.0f, &Row, 0);
			if(AeButton(&s_aEditButtons[m], "Corriger", &Button, AE_COLOR_BUTTON, 11.0f, CUI::CORNER_R))
			{
				p->m_EditMatch = m;
				for(int s = 0; s < 2; s++)
					str_format(p->m_aaEditScore[s], sizeof(p->m_aaEditScore[s]), "%d", clamp(pMatch->m_aScore[s], 0, 9999));
				for(int i = 0; i < Tour.m_NumPeople; i++)
					str_format(p->m_aaEditPoints[i], sizeof(p->m_aaEditPoints[i]), "%d", clamp(pMatch->m_aPoints[i], -999, 9999));
			}
		}
		else
			Row.VSplitRight(8.0f, &Row, 0);

		if(pMatch->m_Done && Tour.m_Formula == T::FORMULA_SOLO)
		{
			int Best = -1;
			for(int i = 0; i < Tour.m_NumPeople; i++)
				if(pMatch->m_aSide[i] != T::SIDE_NONE && (Best < 0 || pMatch->m_aPoints[i] > pMatch->m_aPoints[Best]))
					Best = i;
			str_format(aBuf, sizeof(aBuf), "1er : %s", Best >= 0 ? Tour.m_aPeople[Best].m_aName : "-");
		}
		else if(pMatch->m_Done && pMatch->m_Forfeit >= 0)
			str_format(aBuf, sizeof(aBuf), "%s gagne par forfait", aaSides[pMatch->m_Forfeit^1]);
		else if(pMatch->m_Done)
			str_format(aBuf, sizeof(aBuf), "%s %d - %d %s", aaSides[0], pMatch->m_aScore[0], pMatch->m_aScore[1], aaSides[1]);
		else if(Tour.TeamFormula() && (pMatch->m_aTeams[0] >= 0 || Tour.IsFinal(m)))
			str_format(aBuf, sizeof(aBuf), "%s - %s", aaSides[0], aaSides[1]);
		else if(Now)
			str_copy(aBuf, "en cours", sizeof(aBuf));
		else
			aBuf[0] = 0;
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, pMatch->m_Done || Now ? 1.0f : 0.6f);
		AeLabel(&Row, aBuf, 12.0f, CUI::ALIGN_RIGHT);
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
	}
}

//////////////////////////////////////////////////
// registration
//////////////////////////////////////////////////
void CMenus::AeTourLobby(CUIRect View)
{
	CAeServerWindow *p = m_pAeServer;
	T &Tour = p->m_Tour;
	CUIRect Left, Right, Row, Button, Label;
	char aBuf[256];
	View.VSplitMid(&Left, &Right, 10.0f);
	static CButtonContainer s_StartButton, s_DrawButton;

	AePanel(&Left);
	Left.Margin(8.0f, &Left);
	str_format(aBuf, sizeof(aBuf), "Joueurs inscrits : %d / %d", Tour.NumActive(), (int)T::MAX_PLAYING);
	AeTitle(&Left, aBuf);
	AeTourPeople(Left);

	AePanel(&Right);
	Right.Margin(8.0f, &Right);
	Right.HSplitBottom(40.0f, &Right, &Button);
	Right.HSplitBottom(4.0f, &Right, 0);
	Right.HSplitBottom(18.0f, &Right, &Label);
	const char *pReason = Tour.CannotStart();
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, 0.75f);
	AeLabel(&Label, pReason ? pReason : Tour.TeamFormula() ? "Un joueur sans équipe reçoit une place au lancement." : "Qui arrive plus tard entre au match suivant.", 12.0f, CUI::ALIGN_CENTER);
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
	const bool Ready = !pReason && p->m_TourOnline && !p->m_Stopping;
	if(AeButton(&s_StartButton, "Lancer le tournoi", &Button, vec4(AE_COLOR_GREEN.r, AE_COLOR_GREEN.g, AE_COLOR_GREEN.b, Ready ? 0.95f : 0.35f), 20.0f) && Ready)
	{
		UI()->ClearLastActiveItem();
		AeTourCommand("tour_start");
	}

	if(!Tour.TeamFormula())
	{
		char aDuration[64];
		FormatDuration(aDuration, sizeof(aDuration), Tour.TotalMinutes());
		str_format(aBuf, sizeof(aBuf), "Le programme : %s", aDuration);
		AeTitle(&Right, aBuf);
		AeTourProgram(Right);
		Right.HSplitTop(Tour.m_NumMatches*26.0f+6.0f, 0, &Right);
		AeTitle(&Right, "Les points");
		Right.HSplitTop(18.0f, &Row, &Right);
		AeLabel(&Row, Tour.m_Formula == T::FORMULA_SOLO ? "Selon la place : 15, 12, 10, 8, 7, 6, 5, 4, 3, 2 et 1." : "Victoire : 3 pour chacun. Égalité : 1. Meilleur de chaque équipe : +2.", 12.0f, CUI::ALIGN_LEFT);
		return;
	}

	// the teams with their names
	AeTitle(&Right, "Les équipes");
	Right.HSplitBottom(28.0f, &Right, &Button);
	Right.HSplitBottom(8.0f, &Right, 0);
	if(AeButton(&s_DrawButton, "Tirer les équipes au sort", &Button, AE_COLOR_BUTTON, 14.0f) && Tour.NumActive())
		AeTourCommand("tour_draw");
	static float s_aOffsets[T::MAX_TEAMS];
	static bool s_aActive[T::MAX_TEAMS] = {false};
	const int Rows = (Tour.m_NumTeams+1)/2;
	const float w = (Right.w-6.0f)/2, h = (Right.h-(Rows-1)*6.0f)/Rows;
	for(int t = 0; t < Tour.m_NumTeams; t++)
	{
		CUIRect Box = {Right.x+(t%2)*(w+6.0f), Right.y+(t/2)*(h+6.0f), w, h}, Head;
		RenderTools()->DrawUIRect(&Box, AE_COLOR_FIELD, CUI::CORNER_ALL, 6.0f);
		Box.HSplitTop(26.0f, &Head, &Box);
		RenderTools()->DrawUIRect(&Head, AeTeamColor(t, 0.95f), CUI::CORNER_T, 6.0f);
		Head.VSplitRight(26.0f, &Head, &Label);
		TextRender()->TextColor(AE_COLOR_DARKTEXT.r, AE_COLOR_DARKTEXT.g, AE_COLOR_DARKTEXT.b, 1.0f);
		TextRender()->TextOutlineColor(1.0f, 1.0f, 1.0f, 0.2f);
		str_format(aBuf, sizeof(aBuf), "%d", Tour.TeamSize(t));
		AeLabel(&Label, aBuf, 14.0f, CUI::ALIGN_CENTER);
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
		TextRender()->TextOutlineColor(0.0f, 0.0f, 0.0f, 0.3f);

		// the name can be changed, the server gets it when the box is left
		char *pName = p->m_aaEditTeams[t];
		const bool Active = UI()->LastActiveItem() == pName;
		if(!Active)
		{
			if(s_aActive[t] && pName[0] && str_comp(pName, Tour.m_aaTeamNames[t]) != 0)
			{
				char aName[64];
				str_format(aBuf, sizeof(aBuf), "tour_name %d \"%s\"", t, AeQuoted(aName, sizeof(aName), pName));
				if(p->m_Online && !p->m_Stopping)
					p->m_Process.WriteLine(aBuf);
				str_copy(Tour.m_aaTeamNames[t], pName, sizeof(Tour.m_aaTeamNames[t]));
			}
			str_copy(pName, Tour.m_aaTeamNames[t], T::NAME_SIZE);
		}
		s_aActive[t] = Active;
		Head.Margin(3.0f, &Head);
		DoEditBox(pName, &Head, pName, 20, 13.0f, &s_aOffsets[t]);

		Box.VMargin(8.0f, &Box);
		Box.HSplitTop(3.0f, 0, &Box);
		const float RowHeight = min(17.0f, (Box.h-3.0f)/max(1, Tour.TeamSize(t)));
		for(int i = 0; i < Tour.m_NumPeople; i++)
		{
			if(Tour.m_aPeople[i].m_Out || Tour.m_aPeople[i].m_Team != t)
				continue;
			Box.HSplitTop(RowHeight, &Row, &Box);
			TextRender()->TextColor(1.0f, 1.0f, 1.0f, Tour.m_aPeople[i].m_Present ? 1.0f : 0.5f);
			AeLabel(&Row, Tour.m_aPeople[i].m_aName, min(12.0f, RowHeight*0.75f), CUI::ALIGN_LEFT);
		}
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
	}
}

//////////////////////////////////////////////////
// matches
//////////////////////////////////////////////////
void CMenus::AeTourMatch(CUIRect View)
{
	CAeServerWindow *p = m_pAeServer;
	const T &Tour = p->m_Tour;
	const T::CMatch *pMatch = &Tour.m_aMatches[Tour.m_Current];
	const int *pLive = p->m_aLive;
	CUIRect Left, Right, Row, Button, Label, Score, Sides[2];
	char aBuf[256], aTime[32], aaSides[2][T::NAME_SIZE];
	View.VSplitMid(&Left, &Right, 10.0f);
	AeTourLists(Right);

	AePanel(&Left);
	Left.Margin(8.0f, &Left);
	Tour.MatchTitle(Tour.m_Current, aBuf, sizeof(aBuf));
	str_append(aBuf, " : ", sizeof(aBuf));
	str_append(aBuf, gs_aAeServerModes[ModeOf(pMatch)].m_pName, sizeof(aBuf));
	str_append(aBuf, ", ", sizeof(aBuf));
	str_append(aBuf, CAeMapName(pMatch->m_aMap), sizeof(aBuf));
	AeTitle(&Left, aBuf);

	// score and time
	Left.HSplitTop(62.0f, &Score, &Left);
	RenderTools()->DrawUIRect(&Score, AE_COLOR_FIELD, CUI::CORNER_ALL, 6.0f);
	FormatTime(aTime, sizeof(aTime), max(0, pLive[LIVE_SECONDS]));
	const char *pSmall;
	if(pLive[LIVE_PAUSE] == 1)
		pSmall = "en pause";
	else if(pLive[LIVE_PAUSE] == 2)
	{
		str_format(aBuf, sizeof(aBuf), "déconnexion : %d s", pLive[LIVE_PAUSESECONDS]);
		pSmall = aBuf;
	}
	else if(Tour.m_Phase == T::PHASE_LOADING)
		pSmall = "changement de carte";
	else if(Tour.m_Phase == T::PHASE_WAIT)
		pSmall = pLive[LIVE_SECONDS] > 0 ? "avant le départ" : pLive[LIVE_MISSING] ? "attend des joueurs" : pLive[LIVE_CANSTART] ? "bientôt" : "pas assez de joueurs";
	else if(Tour.m_Phase == T::PHASE_RESULT)
		pSmall = "avant la suite";
	else
		pSmall = pLive[LIVE_SUDDENDEATH] ? "mort subite" : "temps restant";
	CUIRect Middle, Big, Small;
	Score.VSplitLeft(Score.w/2-70.0f, &Sides[0], &Middle);
	Middle.VSplitLeft(140.0f, &Middle, &Sides[1]);
	Middle.HMargin(5.0f, &Middle);
	Middle.HSplitTop(34.0f, &Big, &Small);
	if(pLive[LIVE_PAUSE])
		TextRender()->TextColor(1.0f, 0.75f, 0.35f, 1.0f);
	const bool Clock = Tour.m_Phase != T::PHASE_LOADING && !(Tour.m_Phase == T::PHASE_WAIT && !pLive[LIVE_SECONDS]) && !pLive[LIVE_SUDDENDEATH];
	AeLabel(&Big, Clock ? aTime : "- : -", 30.0f, CUI::ALIGN_CENTER);
	AeLabel(&Small, pSmall, 12.0f, CUI::ALIGN_CENTER);
	TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
	if(Tour.m_Formula != T::FORMULA_SOLO)
	{
		for(int s = 0; s < 2; s++)
		{
			const int Team = pMatch->m_aTeams[s];
			Tour.SideName(Tour.m_Current, s, aaSides[s], sizeof(aaSides[s]));
			RenderTools()->DrawUIRect(&Sides[s], s ? vec4(0.15f, 0.30f, 0.90f, 0.45f) : vec4(0.80f, 0.15f, 0.15f, 0.45f), s ? CUI::CORNER_R : CUI::CORNER_L, 6.0f);
			if(Tour.TeamFormula() && Team >= 0)
			{
				CUIRect Bar;
				Sides[s].HSplitBottom(4.0f, 0, &Bar);
				RenderTools()->DrawUIRect(&Bar, AeTeamColor(Team), s ? CUI::CORNER_BR : CUI::CORNER_BL, 4.0f);
			}
			Sides[s].Margin(5.0f, &Sides[s]);
			Sides[s].HSplitTop(20.0f, &Label, &Big);
			AeLabel(&Label, aaSides[s], 14.0f, CUI::ALIGN_CENTER);
			// the warmup doesn't count
			str_format(aBuf, sizeof(aBuf), "%d", Tour.m_Phase < T::PHASE_RUNNING ? 0 : pMatch->m_aScore[s]);
			AeLabel(&Big, aBuf, 26.0f, CUI::ALIGN_CENTER);
		}
	}
	else
	{
		// the first two
		int aBest[2] = {-1, -1};
		for(int i = 0; i < Tour.m_NumPeople; i++)
		{
			if(pMatch->m_aSide[i] == T::SIDE_NONE)
				continue;
			if(aBest[0] < 0 || pMatch->m_aPoints[i] > pMatch->m_aPoints[aBest[0]])
			{
				aBest[1] = aBest[0];
				aBest[0] = i;
			}
			else if(aBest[1] < 0 || pMatch->m_aPoints[i] > pMatch->m_aPoints[aBest[1]])
				aBest[1] = i;
		}
		for(int s = 0; s < 2; s++)
		{
			if(aBest[s] < 0 || Tour.m_Phase < T::PHASE_RUNNING)
				continue;
			Sides[s].Margin(5.0f, &Sides[s]);
			Sides[s].HSplitTop(20.0f, &Label, &Big);
			str_format(aBuf, sizeof(aBuf), "%s %s", s ? "2e" : "1er", Tour.m_aPeople[aBest[s]].m_aName);
			AeLabel(&Label, aBuf, 13.0f, CUI::ALIGN_CENTER);
			str_format(aBuf, sizeof(aBuf), "%d", pMatch->m_aPoints[aBest[s]]);
			AeLabel(&Big, aBuf, 24.0f, CUI::ALIGN_CENTER);
		}
	}

	// buttons
	static CButtonContainer s_PauseButton, s_NextButton, s_ReplayButton, s_ForfeitButton, s_EndButton;
	Left.HSplitTop(6.0f, 0, &Left);
	Left.HSplitTop(28.0f, &Row, &Left);
	Left.HSplitTop(8.0f, 0, &Left);
	const bool Between = Tour.m_Phase == T::PHASE_WAIT || Tour.m_Phase == T::PHASE_RESULT;
	const int NumButtons = 3+Between+Tour.TeamFormula();
	const float w = (Row.w-(NumButtons-1)*5.0f)/NumButtons;
	#define BUTTON() Row.VSplitLeft(w, &Button, &Row); Row.VSplitLeft(5.0f, 0, &Row)
	BUTTON();
	if(AeButton(&s_PauseButton, pLive[LIVE_PAUSE] ? "Reprendre" : "Pause", &Button, pLive[LIVE_PAUSE] ? AE_COLOR_GREEN : AE_COLOR_BUTTON, 14.0f))
		AeTourCommand("tour_pause %d", !pLive[LIVE_PAUSE]);
	if(Between)
	{
		const bool Can = Tour.m_Phase == T::PHASE_RESULT || pLive[LIVE_CANSTART];
		BUTTON();
		if(AeButton(&s_NextButton, Tour.m_Phase == T::PHASE_WAIT ? "Jouer" : Tour.m_Current == Tour.m_NumMatches-1 ? "Podium" : "Suivant", &Button, vec4(AE_COLOR_GREEN.r, AE_COLOR_GREEN.g, AE_COLOR_GREEN.b, Can ? 0.95f : 0.35f), 14.0f) && Can)
			AeTourCommand("tour_next");
	}
	BUTTON();
	const bool CanReplay = Tour.m_Phase == T::PHASE_RUNNING || Tour.m_Phase == T::PHASE_RESULT || (Tour.m_Phase == T::PHASE_WAIT && Tour.m_Current > 0);
	if(AeButton(&s_ReplayButton, "Rejouer", &Button, vec4(AE_COLOR_BUTTON.r, AE_COLOR_BUTTON.g, AE_COLOR_BUTTON.b, CanReplay ? 0.92f : 0.40f), 14.0f) && CanReplay)
		p->m_Confirm = CONFIRM_REPLAY;
	if(Tour.TeamFormula())
	{
		const bool CanForfeit = Tour.m_Phase == T::PHASE_RUNNING || Tour.m_Phase == T::PHASE_WAIT;
		BUTTON();
		if(AeButton(&s_ForfeitButton, "Forfait", &Button, vec4(AE_COLOR_BUTTON.r, AE_COLOR_BUTTON.g, AE_COLOR_BUTTON.b, CanForfeit ? 0.92f : 0.40f), 14.0f) && CanForfeit)
			p->m_Confirm = CONFIRM_FORFEIT;
	}
	BUTTON();
	if(AeButton(&s_EndButton, "Terminer", &Button, AE_COLOR_BUTTON, 14.0f) && Tour.m_Phase != T::PHASE_LOADING)
		p->m_Confirm = CONFIRM_END;
	#undef BUTTON

	AeTitle(&Left, "Le programme");
	AeTourProgram(Left);
}

//////////////////////////////////////////////////
// podium
//////////////////////////////////////////////////
void CMenus::AeTourPodium(CUIRect View)
{
	CAeServerWindow *p = m_pAeServer;
	const T &Tour = p->m_Tour;
	CUIRect Left, Right, Row, Button, Label;
	char aBuf[256];
	View.VSplitMid(&Left, &Right, 10.0f);
	AeTourLists(Right);

	AePanel(&Left);
	Left.Margin(8.0f, &Left);
	AeTitle(&Left, "Le podium");
	static CButtonContainer s_ReplayButton, s_NewButton;
	Left.HSplitBottom(32.0f, &Left, &Row);
	Left.HSplitBottom(8.0f, &Left, 0);
	Row.VSplitMid(&Button, &Row, 6.0f);
	if(AeButton(&s_ReplayButton, "Rejouer le dernier match", &Button, AE_COLOR_BUTTON, 14.0f))
		p->m_Confirm = CONFIRM_REPLAY;
	if(AeButton(&s_NewButton, "Nouveau tournoi", &Row, AE_COLOR_GREEN, 16.0f))
		AeTourCommand("tour_new");
	int Titles;
	const int Best = Tour.BestPlayer(&Titles);
	Left.HSplitBottom(24.0f, &Left, &Row);
	RenderTools()->DrawUIRect(&Row, AE_COLOR_FIELD, CUI::CORNER_ALL, 5.0f);
	if(Best >= 0)
	{
		str_format(aBuf, sizeof(aBuf), Titles == 1 ? "Meilleur joueur : %s, premier dans %d match" : "Meilleur joueur : %s, premier dans %d matchs", Tour.m_aPeople[Best].m_aName, Titles);
		AeLabel(&Row, aBuf, 13.0f, CUI::ALIGN_CENTER);
	}
	Left.HSplitBottom(8.0f, &Left, 0);

	T::CRank aRanks[T::MAX_PEOPLE];
	const int Num = min(3, Tour.Ranking(aRanks));
	static const vec4 s_aColors[3] = {vec4(1.0f, 0.78f, 0.13f, 1.0f), vec4(0.78f, 0.82f, 0.88f, 1.0f), vec4(0.80f, 0.52f, 0.28f, 1.0f)};
	static const float s_aHeights[3] = {0.62f, 0.44f, 0.30f};
	static const int s_aPlaces[3] = {1, 0, 2}; // the winner in the middle
	const float w = (Left.w-20.0f)/3;
	for(int i = 0; i < Num; i++)
	{
		CUIRect Column = {Left.x+s_aPlaces[i]*(w+10.0f), Left.y, w, Left.h}, Block, Name;
		const int Place = clamp(aRanks[i].m_Rank-1, 0, 2);
		Column.HSplitBottom(Left.h*s_aHeights[Place], &Column, &Block);
		RenderTools()->DrawUIRect(&Block, s_aColors[Place], CUI::CORNER_T, 8.0f);
		CUIRect Shade = {Block.x, Block.y+6.0f, Block.w, 2.0f};
		RenderTools()->DrawUIRect(&Shade, vec4(1.0f, 1.0f, 1.0f, 0.35f), 0, 0.0f);
		Block.HSplitTop(10.0f, 0, &Block);
		Block.HSplitTop(46.0f, &Label, &Block);
		TextRender()->TextColor(AE_COLOR_DARKTEXT.r, AE_COLOR_DARKTEXT.g, AE_COLOR_DARKTEXT.b, 1.0f);
		TextRender()->TextOutlineColor(1.0f, 1.0f, 1.0f, 0.2f);
		str_format(aBuf, sizeof(aBuf), "%d", aRanks[i].m_Rank);
		AeLabel(&Label, aBuf, 38.0f, CUI::ALIGN_CENTER);
		Block.HSplitTop(18.0f, &Label, &Block);
		str_format(aBuf, sizeof(aBuf), absolute(aRanks[i].m_Points) < 2 ? "%d point" : "%d points", aRanks[i].m_Points);
		AeLabel(&Label, aBuf, 13.0f, CUI::ALIGN_CENTER);
		TextRender()->TextColor(1.0f, 1.0f, 1.0f, 1.0f);
		TextRender()->TextOutlineColor(0.0f, 0.0f, 0.0f, 0.3f);
		Column.HSplitBottom(6.0f, &Column, 0);
		Column.HSplitBottom(26.0f, &Column, &Name);
		if(Tour.TeamFormula())
			RenderTools()->DrawUIRect(&Name, AeTeamColor(aRanks[i].m_ID, 0.45f), CUI::CORNER_ALL, 6.0f);
		Name.VMargin(6.0f, &Name);
		AeLabel(&Name, Tour.TeamFormula() ? Tour.m_aaTeamNames[aRanks[i].m_ID] : Tour.m_aPeople[aRanks[i].m_ID].m_aName, 16.0f, CUI::ALIGN_CENTER);
	}
}

void CMenus::AeTourRunningPage(CUIRect View)
{
	CAeServerWindow *p = m_pAeServer;
	const T &Tour = p->m_Tour;
	CUIRect Head, Bottom;
	char aState[128], aText[256];
	View.HSplitTop(66.0f, &Head, &View);
	vec4 Color(0.45f, 1.0f, 0.45f, 1.0f);
	const bool Match = Tour.m_Phase != T::PHASE_LOBBY && Tour.m_Phase != T::PHASE_DONE;
	if(p->m_Stopping || !p->m_TourOnline)
	{
		str_copy(aState, p->m_Stopping ? "Arrêt du serveur..." : "Démarrage du serveur...", sizeof(aState));
		Color = vec4(1.0f, 1.0f, 1.0f, 1.0f);
	}
	else if(!Match)
		str_copy(aState, Tour.m_Phase == T::PHASE_LOBBY ? "Inscriptions ouvertes" : "Tournoi terminé", sizeof(aState));
	else
	{
		Tour.MatchTitle(Tour.m_Current, aState, sizeof(aState));
		if(p->m_aLive[LIVE_PAUSE])
		{
			str_append(aState, ", en pause", sizeof(aState));
			Color = vec4(1.0f, 0.75f, 0.35f, 1.0f);
		}
	}
	str_format(aText, sizeof(aText), "Tournoi - %s - %d min%s", s_aFormulas[Tour.m_Formula].m_pName, Tour.m_Minutes, Tour.m_Classes ? ", avec classes" : ", jeu de base");
	AeRunningHead(Head, s_aFormulas[Tour.m_Formula].m_pIcon, aState, Color, aText);

	View.HSplitTop(8.0f, 0, &View);
	View.HSplitBottom(40.0f, &View, &Bottom);
	View.HSplitBottom(8.0f, &View, 0);
	if(Tour.m_Phase == T::PHASE_LOBBY)
		AeTourLobby(View);
	else if(Tour.m_Phase == T::PHASE_DONE)
		AeTourPodium(View);
	else
		AeTourMatch(View);
	AeRunningBottom(Bottom);
}

//////////////////////////////////////////////////
// finished tournaments
//////////////////////////////////////////////////
void CMenus::AeTourResultsPage(CUIRect View)
{
	CAeServerWindow *p = m_pAeServer;
	CUIRect Left, Right, Bottom, Row, Button;
	char aBuf[128];
	static CButtonContainer s_BackButton, s_aButtons[CAeServerWindow::MAX_RESULTS];
	View.HSplitBottom(40.0f, &View, &Bottom);
	View.HSplitBottom(8.0f, &View, 0);
	if(p->m_Result < 0 && p->m_NumResults)
		LoadResult(p, Storage(), 0);

	View.VSplitLeft(260.0f, &Left, &Right);
	Right.VSplitLeft(10.0f, 0, &Right);
	AePanel(&Left);
	Left.Margin(8.0f, &Left);
	AeTitle(&Left, "Date");
	CScrollRegionParams Params;
	Params.m_ScrollbarWidth = 14.0f;
	Params.m_ScrollSpeed = 10.0f;
	{
		static CScrollRegion s_Region;
		vec2 Offset(0, 0);
		s_Region.Begin(&Left, &Offset, &Params);
		Left.y += Offset.y;
		for(int i = 0; i < p->m_NumResults; i++)
		{
			Left.HSplitTop(28.0f, &Row, &Left);
			Left.HSplitTop(3.0f, 0, &Left);
			s_Region.AddRect(Row);
			if(s_Region.IsRectClipped(Row))
				continue;
			T::FormatDate(aBuf, sizeof(aBuf), p->m_aaResults[i]);
			if(AeButton(&s_aButtons[i], aBuf, &Row, p->m_Result == i ? AE_COLOR_ACCENT : AE_COLOR_BUTTON, 14.0f))
				LoadResult(p, Storage(), i);
		}
		s_Region.End();
	}

	AePanel(&Right);
	Right.Margin(10.0f, &Right);
	{
		static CScrollRegion s_Region;
		static int s_Last = -1;
		vec2 Offset(0, 0);
		s_Region.Begin(&Right, &Offset, &Params);
		Right.y += Offset.y;
		for(int i = 0; i < p->m_NumResultLines; i++)
		{
			const char *pLine = p->m_aaResultLines[i];
			// a title comes after an empty line
			const bool Title = i == 0 || (p->m_aaResultLines[i-1][0] == 0 || str_comp(p->m_aaResultLines[i-1], " ") == 0);
			Right.HSplitTop(Title ? 24.0f : 18.0f, &Row, &Right);
			s_Region.AddRect(Row);
			if(i == 0 && s_Last != p->m_Result)
			{
				s_Region.ScrollHere(CScrollRegion::SCROLLHERE_TOP);
				s_Last = p->m_Result;
			}
			if(s_Region.IsRectClipped(Row))
				continue;
			if(Title)
				AeTitle(&Row, pLine);
			else
			{
				if(pLine[0] == ' ')
				{
					Row.VSplitLeft(16.0f, 0, &Row);
					pLine = str_skip_whitespaces_const(pLine);
				}
				AeLabel(&Row, pLine, 13.0f, CUI::ALIGN_LEFT);
			}
		}
		s_Region.End();
	}

	Bottom.VSplitLeft(120.0f, &Button, &Bottom);
	Button.HMargin(4.0f, &Button);
	if(AeButton(&s_BackButton, "Retour", &Button, AE_COLOR_BUTTON, 16.0f) || m_EscapePressed)
		p->m_ShowResults = false;
	Bottom.VMargin(10.0f, &Bottom);
	Bottom.HMargin(4.0f, &Bottom);
	RenderTools()->DrawUIRect(&Bottom, AePanelColor(Config()->m_ClMenuAlpha), CUI::CORNER_ALL, 7.0f);
	Bottom.VMargin(8.0f, &Bottom);
	AeLabel(&Bottom, "Un fichier texte par tournoi, dans le dossier \"utilisateur\\resultats\" du jeu.", 13.0f, CUI::ALIGN_CENTER);
}
