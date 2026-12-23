// Player profile: bills (coins), purchases, stats, achievements, leagues, challenges, daily reward
// and settings. Saved on the console in /data/caos/perfil.txt. Same economy as the phone game.
#pragma once
#include <stdint.h>
#include <string>
#include <vector>

// ---------------------------------------------------------------- catalogues
struct CharacterInfo { const char *id, *name; int price; };
struct ChairInfo { const char *id, *name; int price; uint32_t frame, metal; float metalness; bool glow; const char *desc; };
struct ShopItem { const char *id, *name; int price; uint32_t color; const char *desc; };
struct LeagueInfo { const char *name; int min; };
struct StoryLevel { const char *id, *dept; int sport; int rules; int diff; int minutes; int reward; const char *desc; int arena; };
struct Achievement { const char *id, *name, *desc; int reward; };

enum Sport { SPORT_FOOTBALL, SPORT_HOCKEY, SPORT_BASKETBALL, SPORT_VOLLEYBALL, SPORT_HANDBALL, SPORT_DODGEBALL,
			 SPORT_RACE, SPORT_FLAG, SPORT_BOWLING, SPORT_ROYALE, SPORT_COUNT };
enum Rules { RULES_CLASSIC, RULES_POINTS, RULES_CHAOS, RULES_COUNT };
enum Difficulty { DIFF_EASY, DIFF_NORMAL, DIFF_HARD, DIFF_COUNT };

extern const char *SPORT_NAMES[SPORT_COUNT];
extern const char *SPORT_DESC[SPORT_COUNT];
extern const bool SPORT_READY[SPORT_COUNT];      // sports already playable on PS4
extern const char *RULES_NAMES[RULES_COUNT];
extern const char *RULES_DESC[RULES_COUNT];
extern const char *DIFF_NAMES[DIFF_COUNT];

extern const CharacterInfo CHARACTERS[];
extern const int CHARACTER_COUNT;
extern const ChairInfo CHAIRS[];
extern const int CHAIR_COUNT;
extern const ShopItem GOALFX[];
extern const int GOALFX_COUNT;
extern const ShopItem TRAILS[];
extern const int TRAIL_COUNT;
extern const LeagueInfo LEAGUES[];
extern const int LEAGUE_COUNT;
extern const StoryLevel STORY[];
extern const int STORY_COUNT;
extern const Achievement ACHIEVEMENTS[];
extern const int ACHIEVEMENT_COUNT;
extern const int DAILY_REWARDS[7];
extern const char *ARENA_NAMES[];
extern const char *ARENA_DESC[];
extern const int ARENA_TOTAL;

struct Challenge
{
	std::string key, text;
	int n = 0, sport = 0, prog = 0, reward = 0;
	bool done = false;
};

struct Stats
{
	int matches = 0, wins = 0, losses = 0, ties = 0, goals = 0, passes = 0, steals = 0, knocks = 0, specials = 0, specialGoals = 0, tours = 0;
	int sportWins[SPORT_COUNT] = {};
};

// what one player did in one match
struct MatchStats { int goals = 0, passes = 0, steals = 0, knocks = 0, specials = 0, specialGoals = 0; };

struct MatchResult
{
	int sport = 0, myTeam = 0, winner = -1, score[2] = { 0, 0 };
	bool golden = false;
	int difficulty = DIFF_NORMAL;
	MatchStats me;
	bool tourWon = false;
};

struct MatchReward
{
	int coins = 0, base = 0, bonus = 0;
	bool win = false, tie = false;
	std::vector<std::string> unlocked;     // achievement names
	std::vector<std::string> challenges;   // completed challenge texts
	int promoted = -1, demoted = -1, league = 0, lp = 0;
};

struct Settings
{
	bool vibration = true, invertX = false, invertY = false, events = true, names = true;
	int camSpeed = 3;        // 1..5
	int minutes = 3, rules = RULES_CLASSIC, difficulty = DIFF_NORMAL, sport = SPORT_FOOTBALL;
	int arena = 0;           // -1 = random
};

struct Profile
{
	int coins = 300, bought = 0, lp = 0;
	std::vector<std::string> ownedChars, ownedChairs = { "clasica" }, ownedFx = { "confeti" }, ownedTrails = { "ninguna" };
	std::string character = "el_pasante", chair = "clasica", fx = "confeti", trail = "ninguna";
	std::vector<std::string> achieved, story;
	std::string loginLast;
	int loginStreak = 0;
	std::string chDay, chWeek;
	std::vector<Challenge> daily, weekly;
	Stats stats;
	Settings settings;
	std::string userName = "Jugador";

	void Load();
	void Save();

	bool Owns( const std::vector<std::string> &list, const char *id, int price ) const;
	bool OwnsChar( const char *id ) const;
	bool Buy( std::vector<std::string> &list, const char *id, int price );   // false if not enough bills

	int LeagueIndex() const;
	void RefreshChallenges();
	bool DailyClaimed() const;
	int DailyStreakNext() const;                                             // day 1..7 that would be claimed
	int ClaimDaily();
	bool StoryDone( const char *id ) const;
	int CompleteStory( const StoryLevel &s );
	MatchReward FinishMatch( const MatchResult &r );
	std::vector<std::string> CheckShopAchievements();
};

extern Profile g_profile;

int CharacterIndex( const std::string &id );
int ChairIndex( const std::string &id );
int ItemIndex( const ShopItem *list, int count, const std::string &id );
