// Game rules and physics for 3 vs 3 football on office chairs.
// Independent from the console: input comes in as plain numbers, so this file also builds on a PC.
#pragma once
#include "mathx.h"

enum { TEAM_RED = 0, TEAM_BLUE = 1, PLAYERS_PER_TEAM = 3, PLAYER_COUNT = 6 };

// field: length along X (goals at x = +-FIELD_HALF_X), width along Z
static const float FIELD_HALF_X = 14.0f;
static const float FIELD_HALF_Z = 8.0f;
static const float GOAL_HALF_W = 2.2f;
static const float GOAL_H = 2.0f;
static const float GOAL_DEPTH = 1.2f;
static const float BALL_R = 0.33f;
static const float CHAIR_R = 0.60f;
static const float MATCH_SECONDS = 180.0f;

struct PadInput
{
	float lx = 0, ly = 0, rx = 0, ry = 0;   // sticks, -1..1 (ly up = -1 like the pad)
	bool kick = false, lob = false, turbo = false, switchPlayer = false, restart = false;
	bool kickHeld = false;                  // to charge the shot
};

struct Player
{
	Vec3 pos, vel;
	float heading = 0;         // radians, 0 = facing +X
	float spin = 0;            // visual seat spin
	int team = 0;
	bool human = false;
	float kickCooldown = 0;
	Vec3 home;                 // formation spot
};

struct Ball
{
	Vec3 pos, vel;
	float rotAngle = 0;
	Vec3 rotAxis = Vec3( 0, 0, 1 );
};

struct GameEvents
{
	bool kicked = false, goal = false, bounced = false, whistle = false;
	int goalTeam = -1;
	int kicker = -1;
};

struct Game
{
	Player p[PLAYER_COUNT];
	Ball ball;
	int score[2] = { 0, 0 };
	float clock = MATCH_SECONDS;
	float pauseTimer = 0;      // after a goal
	float charge = 0;          // shot charge of the human player
	int human = 0;             // index of the player you control
	bool over = false;
	float camYaw = 0, camPitch = 0.55f;

	void Reset();
	void Kickoff( int receivingTeam );
	GameEvents Update( const PadInput &in, float dt, float camYawForInput );
private:
	void MovePlayer( Player &pl, Vec3 wish, bool turbo, float dt );
	void UpdateBot( int idx, float dt, GameEvents &ev );
	void TryKick( Player &pl, float power, float lift, Vec3 dir, GameEvents &ev );
	void Physics( float dt, GameEvents &ev );
};
