// Menus, pause, results and in-match HUD, driven by the DualShock 4.
#pragma once
#include <string>
#include <vector>
#include "game.h"
#include "mathx.h"
#include "profile.h"

enum Screen
{
	SCR_TITLE, SCR_HOME, SCR_SETUP, SCR_STORY, SCR_RETOS, SCR_SHOP, SCR_PROFILE, SCR_SETTINGS, SCR_CONTROLS,
	SCR_PAUSE, SCR_RESULTS, SCR_DAILY, SCR_CONFIRM_QUIT
};

enum MenuAction { ACT_NONE, ACT_START, ACT_RESUME, ACT_RESTART, ACT_QUIT_MATCH, ACT_SETTINGS_CHANGED };

struct Tournament
{
	bool on = false;
	int round = 0;              // 0..2
	int sports[3] = {};
	int pts[2] = { 0, 0 };
	int gd[2] = { 0, 0 };
	std::vector<std::string> log;
};

struct Menu
{
	Screen screen = SCR_TITLE;
	MatchConfig next;          // match to start when ACT_START is returned
	int storyLevel = -1;       // story level being played, or -1
	Tournament tour;
	int sportChoice = SPORT_FOOTBALL;   // -1 = random
	int teamChoice = TEAM_RED;

	void Init();
	MenuAction Update( const PadInput &in, float dt, bool inMatch );
	void Draw( float time, bool inMatch );
	void OpenPause() { screen = SCR_PAUSE; sel = 0; }
	void ShowResults( const Game &g, const MatchReward &r, int storyReward );
	bool InMenus() const { return screen != SCR_PAUSE && screen != SCR_RESULTS && screen != SCR_CONFIRM_QUIT; }
	void BackToHome() { screen = SCR_HOME; sel = 0; }

	// in-match HUD
	void DrawHud( const Game &g, const Mat4 &viewProj, const char *const *playerNames, float time );

private:
	int sel = 0, scroll = 0, tab = 0;
	float repeatT = 0, flashT = 0;
	char flash[128] = "";
	Screen returnTo = SCR_HOME;
	bool setupTour = false;
	// results
	struct Results
	{
		int score[2] = { 0, 0 }, myTeam = 0, winner = -1, sport = 0;
		bool golden = false;
		MatchReward reward;
		int storyReward = 0;
		MatchStats me;
		bool tourFinished = false, tourWon = false;
	} res;

	void Go( Screen s ) { returnTo = screen; screen = s; sel = 0; scroll = 0; }
	void Flash( const char *msg );
	MatchConfig BuildConfig( int sport );
	void StartQuick( bool tour );
	void DrawHome( float time );
	void DrawSetup();
	void DrawStory();
	void DrawRetos();
	void DrawShop();
	void DrawProfile();
	void DrawSettings();
	void DrawControls();
	void DrawPause();
	void DrawResults();
	void DrawDaily();
	void DrawConfirm();
	void Prompts( const char *text );
};

extern Menu g_menu;
