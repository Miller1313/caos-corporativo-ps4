// Menus, pause, results and in-match HUD, driven by the DualShock 4.
#pragma once
extern bool g_pad2Connected;
#include <string>
#include <vector>
#include <GLES2/gl2.h>
#include "game.h"
#include "mathx.h"
#include "profile.h"

enum Screen
{
	SCR_TITLE, SCR_HOME, SCR_SETUP, SCR_STORY, SCR_RETOS, SCR_SHOP, SCR_PROFILE, SCR_SETTINGS, SCR_CONTROLS,
	SCR_PAUSE, SCR_RESULTS, SCR_DAILY, SCR_CONFIRM_QUIT
};

enum MenuAction { ACT_NONE, ACT_START, ACT_RESUME, ACT_RESTART, ACT_QUIT_MATCH, ACT_SETTINGS_CHANGED, ACT_ONLINE };

// what the 3D preview window should show
enum PreviewKind { PV_NONE, PV_CHARACTER, PV_CHAIR, PV_GOALFX, PV_TRAIL };

struct Tournament
{
	bool on = false;
	int round = 0;
	int sports[3] = {};
	int pts[2] = { 0, 0 };
	int gd[2] = { 0, 0 };
	std::vector<std::string> log;
};

struct Menu
{
	int players = 0;   // 0 = solo, 1 = two players as rivals, 2 = two players on the same team
	Screen screen = SCR_TITLE;
	MatchConfig next;
	int storyLevel = -1;
	Tournament tour;
	int sportChoice = SPORT_FOOTBALL;   // -1 = random
	int teamChoice = TEAM_RED;
	GLuint previewTex = 0;              // filled by main.cpp every frame
	GLuint arenaTex = 0;                // picture of the chosen scenario (main.cpp renders it)
	GLuint logoTex = 0;                 // the game logo (modelos/texturas/logo.png)
	PadInput in2;                       // second controller, so player 2 picks their own character and chair
	int setupMode = 0;                  // 0 partida rápida, 1 torneo, 2 multijugador local
	int mpMode = 0;                     // multijugador: 0 = 1 vs 1 sin bots, 1 = rivales con bots, 2 = mismo equipo contra bots
	int char2 = -1, chair2 = -1;        // what player 2 picked (-1 = automatic)
	bool modalOnline = false;

	void Init();
	MenuAction Update( const PadInput &in, float dt, bool inMatch );
	void Draw( float time, bool inMatch );
	void OpenPause() { screen = SCR_PAUSE; sel = 0; }
	void ShowResults( const Game &g, const MatchReward &r, int storyReward, const char *const *names );
	void BackToHome() { screen = SCR_HOME; sel = 0; }
	PreviewKind Preview( int &index ) const;
	int PreviewArena( int &sport ) const;   // scenario to show in the setup screen (-1 = none)
	void DrawHud( const Game &g, const Mat4 &viewProj, const char *const *playerNames, float time, const Mat4 *viewProj2 = nullptr );
	void SetPauseInfo( const Game *g ) { pauseGame = g; }

private:
	int sel = 0, scroll = 0, tab = 0;
	float repeatT = 0, flashT = 0, anim = 0;
	char flash[128] = "";
	Screen returnTo = SCR_HOME;
	bool setupTour = false;
	const Game *pauseGame = nullptr;
	struct Results
	{
		int score[2] = { 0, 0 }, myTeam = 0, winner = -1, sport = 0;
		bool golden = false;
		MatchReward reward;
		int storyReward = 0;
		MatchStats me;
		bool tourFinished = false, tourWon = false;
		char mvp[64] = "";
		int mvpGoals = 0;
		bool mvpIsMe = false;
	} res;

	enum { R_MPMODE, R_RULES, R_LENGTH, R_DIFF, R_EVENTS, R_TEAM, R_CHAR, R_CHAIR, R_CHAR2, R_CHAIR2 };
	int SetupRows( int *rows ) const;
	void Go( Screen s ) { returnTo = screen; screen = s; sel = 0; scroll = 0; anim = 0; }
	void Flash( const char *msg );
	MatchConfig BuildConfig( int sport );
	void StartQuick( bool tour );
	void DrawTitle( float time );
	void DrawHome( float time );
	void DrawSetup( float time );
	void DrawStory();
	void DrawRetos();
	void DrawShop( float time );
	void DrawProfile();
	void DrawSettings( bool inMatch );
	void DrawControls();
	void DrawPause();
	void DrawResults();
	void DrawDaily();
	void DrawConfirm();
};

extern Menu g_menu;
