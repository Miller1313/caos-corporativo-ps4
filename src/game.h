// Game rules and physics for 3 vs 3 sports on office chairs (football and hockey for now).
// Independent from the console: input comes in as plain numbers, so this file also builds on a PC.
#pragma once
#include <vector>
#include "mathx.h"
#include "profile.h"

enum { TEAM_RED = 0, TEAM_BLUE = 1, PLAYERS_PER_TEAM = 3, PLAYER_COUNT = 6 };

// field: length along X (goals at x = +-FIELD_HALF_X), width along Z
static const float FIELD_HALF_X = 14.0f;
static const float FIELD_HALF_Z = 8.0f;
static const float GOAL_HALF_W = 2.2f;
static const float GOAL_H = 2.0f;
static const float GOAL_DEPTH = 1.2f;
static const float CHAIR_R = 0.60f;
static const float MAX_STAB = 100.0f;
// basketball hoops and volleyball net
static const float HOOP_X = 12.4f, RIM_Y = 2.75f, RIM_R = 0.42f, BOARD_X = 12.95f;
static const float NET_H = 2.1f;

enum Skill { SK_TURBO, SK_MAGNET, SK_CHAOS, SK_COUNT };
// Bandera en la playa: trampas que se sacan de los cofres, se acumulan y se usan con triángulo
enum TrapType { TR_MINA, TR_FLECHA, TR_BANANA, TR_PEGAMENTO, TR_RED, TR_RESORTE, TR_BARRICADA, TR_CANGREJO, TR_COUNT };
enum { TRAP_MAX_EACH = 3, TRAP_MAX_TOTAL = 8, TRAP_OBJS = 40, ARENA_PLAYA_ID = 8, ARENA_CIRCUITO_ID = 9 };
extern const char *TRAP_NAMES[TR_COUNT];
extern const char *TRAP_HINTS[TR_COUNT];
enum Phase { PH_COUNTDOWN, PH_PLAYING, PH_GOAL, PH_END };
enum OfficeEvent { EV_NONE, EV_BLACKOUT, EV_COFFEE, EV_WIND, EV_CAFFEINE, EV_MONDAY, EV_COUNT };

struct MatchConfig
{
	int sport = SPORT_FOOTBALL, rules = RULES_CLASSIC, difficulty = DIFF_NORMAL, minutes = 3;
	bool events = true;
	int humanTeam = TEAM_RED;
	int human2Team = -1;      // second controller: its team, -1 = nobody
	bool noBots = false;      // multijugador 1 vs 1: only the two real players
	int char2 = -1, chair2 = -1;   // character and chair of player 2 (indices, -1 = automatic)
	bool demo = false;          // all bots, never ends (menu background)
	int arena = 0;
	// online: up to 6 real players on the server; their character and chair by player index (-1 = bot)
	bool online = false;
	int netChar[PLAYER_COUNT] = { -1, -1, -1, -1, -1, -1 };
	int netChair[PLAYER_COUNT] = { -1, -1, -1, -1, -1, -1 };
};

struct PadInput
{
	float lx = 0, ly = 0, rx = 0, ry = 0;   // sticks, -1..1 (ly up = -1 like the pad)
	bool kickHeld = false, lob = false, pass = false, boost = false, switchPlayer = false;
	bool skill[SK_COUNT] = {};
	// menu navigation (edges)
	bool up = false, down = false, left = false, right = false, accept = false, back = false, options = false, l1 = false, r1 = false;
};

struct Player
{
	Vec3 pos, vel;
	float heading = 0;
	int team = 0;
	bool human = false, active = true;
	bool fallen = false;
	float fallTimer = 0, fallSpin = 0;
	float stab = MAX_STAB, sinceHit = 5, hitCd = 0;
	float kickCooldown = 0;
	float boostT = 0, boostCd = 0, turboT = 0, magnetT = 0;
	float cd[SK_COUNT] = {};
	Vec3 home;
	MatchStats st;
	int lastHitBy = -1, lives = 2;
	bool benched = false;      // left in the tiebreak (does not come back)
	int checkpoint = 0, laps = 0, trackIdx = 0;  // race
	// Bandera en la playa: trampas guardadas y lo que le hicieron
	int traps[TR_COUNT] = {};
	int trapSel = 0;
	float frozenT = 0, spinT = 0, slowT = 0, netT = 0, airT = 0, blastT = 0;
	Vec3 airFrom, airTo;
	float wigX = 0, wigY = 0;
	Vec3 wp, wpGoal;            // bots: next point of their path
	float wpT = 0, trapThink = 0;
	int route = -1, gap = 0, routeStage = 0;   // bots attacking on the beach: which route and which way into the base
	int TrapTotal() const { int n = 0; for ( int k = 0; k < TR_COUNT; k++ ) n += traps[k]; return n; }
	bool Stunned() const { return frozenT > 0 || netT > 0 || airT > 0 || blastT > 0; }
};

struct TrapObj
{
	bool active = false;
	int type = 0, owner = -1, team = 0, target = -1;
	Vec3 pos, vel, wp;
	float heading = 0, t = 0, life = 0, wpT = 0;
};

struct Chest { Vec3 pos; bool ready = true; float respawn = 0; };

enum TrapEventKind { TE_EXPLODE, TE_FREEZE, TE_SHATTER, TE_PICK, TE_SPRING, TE_NET, TE_BANANA, TE_GLUE, TE_CRAB, TE_BARRICADE, TE_SHOOT, TE_PLACE, TE_LAND };
struct TrapEvent { int kind; Vec3 at; int who, type; };

struct Ball
{
	Vec3 pos, vel;
	float rotAngle = 0;
	Vec3 rotAxis = Vec3( 0, 0, 1 );
	int lastTouch = -1;
	float lastTouchTime = -10;
	float ownerSince = -10;   // when lastTouch became the owner
};

struct GameEvents
{
	bool kicked = false, goal = false, bounced = false, whistle = false, ended = false, special = false;
	int kicker = -1, goalTeam = -1, scorer = -1;
	bool ownGoal = false;
	int knocked = -1, knockedBy = -1;
	int skillUser = -1, skill = -1;
	int eventStarted = EV_NONE;
	int points = 1;
	bool basket = false, triple = false, volleyPoint = false, fault = false, steal = false;
	int stealer = -1;
	bool cartHit = false;
	// party modes: the game writes its own banner, main only celebrates at 'at'
	bool modePoint = false;
	Vec3 at;
	int eliminated = -1, eliminatedBy = -1;
	bool roundEnd = false;
	TrapEvent te[12];
	int teN = 0;
	void Trap( int kind, Vec3 at, int who, int type = -1 ) { if ( teN < 12 ) { te[teN].kind = kind; te[teN].at = at; te[teN].who = who; te[teN].type = type; teN++; } }
};

struct Pin { Vec3 pos, fallDir; bool down = false; float fall = 0; };
enum { PINS = 6, CHECKPOINTS = 8 };
static const float ZONE_START = 13.0f;

struct Cart { bool active = false; Vec3 pos, vel; float spawn = 10; };

extern const char *EVENT_NAMES[EV_COUNT];
extern const char *EVENT_SUBS[EV_COUNT];

struct Game
{
	MatchConfig cfg;
	Player p[PLAYER_COUNT];
	Ball ball;
	int score[2] = { 0, 0 };
	float clock = 180;
	Phase phase = PH_COUNTDOWN;
	float phaseTimer = 0;
	int stage = 0;             // 0 normal, 1 tiebreak 2 vs 2, 2 golden goal
	int target = 5;            // points needed in "a puntos"
	float charge = 0;          // shot charge of the human player
	int human = 0;             // index of the player you control (-1 in demo)
	int human2 = -1;           // player of the second controller (-1 = none)
	float charge2 = 0;
	float time = 0;
	int winner = -1;
	float ballR = 0.33f;
	int event = EV_NONE;
	float eventT = 0, nextEvent = 30;
	Vec3 wind;
	int specialFrom = -1;
	float specialAt = -10;
	int passFrom = -1;
	float passAt = -10;
	// ball in the hand (basketball, handball) and volleyball state
	int holder = -1;
	float holdT = 0, stealCd = 0;
	int touches[2] = { 0, 0 };
	int lastHitter = -1, serveTeam = 0;
	bool serving = false;
	float serveT = 0;
	int shooter = -1;
	Vec3 shotFrom;
	float prevBallY = 0;
	Cart cart;
	// party modes
	Vec3 flagPos[2];
	int flagCarrier[2] = { -1, -1 };
	bool flagHome[2] = { true, true };
	float flagDropT[2] = { 0, 0 };
	Pin pins[2][PINS];
	float zoneR = ZONE_START;
	bool dodgeLive = false;
	int dodgeThrower = -1;
	TrapObj traps[TRAP_OBJS];
	Chest chests[6];
	float camYaw2 = 1e9f;      // camera of the second controller (split screen); 1e9 = same as the first
	char banner[96] = "";
	float bannerT = 0;
	int bannerTeam = -1;
	// online: which player each connection controls (-1 = left, a bot plays) and its shot charge
	int netHuman[PLAYER_COUNT] = { -1, -1, -1, -1, -1, -1 };
	float netCharge[PLAYER_COUNT] = {};

	void Start( const MatchConfig &c );
	GameEvents Update( const PadInput &in, float dt, float camYawForInput, const PadInput *in2 = nullptr );
	// server: one input and camera angle per connection (slot)
	GameEvents UpdateNet( const PadInput *ins, const float *yaws, float dt );
	void NetLeave( int slot );
	void HumanControl( const PadInput &in, float dt, float camYawForInput, GameEvents &ev );
	float CdMax( int skill ) const;
	bool IsGolden() const { return stage == 2; }
	const char *StageLabel() const;
	float SpeedMul() const;
	void SetBanner( const char *text, float t, int team = -1 );
	bool HeldSport() const { return cfg.sport == SPORT_BASKETBALL || cfg.sport == SPORT_HANDBALL; }
	bool Volley() const { return cfg.sport == SPORT_VOLLEYBALL; }
	bool GoalSport() const { return cfg.sport == SPORT_FOOTBALL || cfg.sport == SPORT_HOCKEY || cfg.sport == SPORT_HANDBALL; }
	int Target() const;
	bool Dodge() const { return cfg.sport == SPORT_DODGEBALL; }
	bool NoBall() const { return cfg.sport == SPORT_RACE || cfg.sport == SPORT_FLAG || cfg.sport == SPORT_ROYALE; }
	bool RoundSport() const { return cfg.sport == SPORT_DODGEBALL || cfg.sport == SPORT_ROYALE; }
	static Vec3 Checkpoint( int i );
	// race circuit (same centre line as tools/pista.py and the floor image)
	static const std::vector<Vec3> &Track();
	static int TrackNearest( Vec3 p, int around, int window, float &dist );
	static Vec3 TrackPad( int k );
	static constexpr float TRACK_HALF_W = 2.9f;   // circuito urbano grande
	static Vec3 BaseOf( int team ) { return Vec3( team == TEAM_RED ? -22.0f : 22.0f, 0, 0 ); }   // Bandera: bases de la playa
	bool BigMap() const { return cfg.sport == SPORT_FLAG; }
	bool RaceMap() const { return cfg.sport == SPORT_RACE; }
	bool UseTrap( int idx, Vec3 dir, GameEvents &ev );
	void CycleTrap( int idx, int d );
	static Vec3 PinSpot( int team, int k );
	int Alive( int team ) const;

private:
	int m_pendingKickoff = -1;
	const PadInput *m_netIn = nullptr;
	const float *m_netYaw = nullptr;
	void Kickoff( int receivingTeam );
	void MovePlayer( Player &pl, Vec3 wish, bool turbo, float dt );
	void UpdateBot( int idx, float dt, GameEvents &ev );
	bool TryKick( Player &pl, float power, float lift, Vec3 dir, GameEvents &ev );
	bool TryPass( Player &pl, Vec3 dir, GameEvents &ev );
	void UseSkill( int idx, int skill, GameEvents &ev );
	void Boost( Player &pl );
	void Hit( int idx, float dmg, Vec3 dir, float force, int by, GameEvents &ev );
	void Touch( int idx );
	void Physics( float dt, GameEvents &ev );
	void Magnet( float dt );
	void ContainBall();
	void Clock( float dt, GameEvents &ev );
	void Events( float dt, GameEvents &ev );
	void EndMatch( GameEvents &ev );
	// sports with the ball in the hand / volleyball (game_sports.cpp)
	void Score( int team, int pts, int scorer, GameEvents &ev, bool own );
	bool ShootHeld( int idx, float charge, Vec3 dir, GameEvents &ev );
	bool PassHeld( int idx, Vec3 dir, bool high, GameEvents &ev );
	bool Slap( int idx, GameEvents &ev );
	bool VolleyHit( int idx, bool attack, GameEvents &ev, float reach = 1.9f );
	void UpdateHeldBot( int idx, float dt, GameEvents &ev );
	void UpdateVolleyBot( int idx, float dt, GameEvents &ev );
	void HeldPhysics( float dt, GameEvents &ev );
	void VolleyPhysics( float dt, GameEvents &ev );
	void BasketPhysics( float dt, GameEvents &ev );
	void CartPhysics( float dt, GameEvents &ev );
	void PlaceVolley( int serving );
	Vec3 PredictLanding() const;
	// party modes (game_modes.cpp)
	void ModeKickoff( int receivingTeam );
	void ModeHuman( bool release, float charge, bool pass, bool lob, Vec3 wish, GameEvents &ev );
	void ModeBot( int idx, float dt, GameEvents &ev );
	void ModePhysics( float dt, GameEvents &ev );
	void PinPhysics( float dt, GameEvents &ev );
	void Dash( int idx );
	bool DodgeThrow( int idx, float charge, Vec3 dir, GameEvents &ev );
	void Eliminate( int idx, int by, GameEvents &ev );
	void AddPoints( int team, int pts, int scorer, GameEvents &ev );
	void RoundWin( int team, GameEvents &ev );
	// trampas de la playa (game_traps.cpp)
	void TrapsReset();
	void TrapsUpdate( float dt, GameEvents &ev );
	void TrapBot( int idx, GameEvents &ev );
	void DropFlag( int idx );
	TrapObj *NewTrap( int type, int owner );
	Vec3 Nav( int idx, Vec3 goal );
};
