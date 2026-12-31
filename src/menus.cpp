#include "menus.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui.h"
#include "playa.h"

Menu g_menu;

static void Money( char *buf, size_t n, int v )
{
	char raw[32];
	snprintf( raw, sizeof( raw ), "%d", v < 0 ? -v : v );
	int len = (int)strlen( raw ), o = 0;
	char out[48];
	if ( v < 0 ) out[o++] = '-';
	for ( int i = 0; i < len; i++ ) { out[o++] = raw[i]; if ( ( len - 1 - i ) % 3 == 0 && i != len - 1 ) out[o++] = '.'; }
	out[o] = 0;
	snprintf( buf, n, "%s", out );
}

void Menu::Flash( const char *msg ) { snprintf( flash, sizeof( flash ), "%s", msg ); flashT = 2.2f; }

void Menu::Init()
{
	g_profile.RefreshChallenges();
	sportChoice = g_profile.settings.sport;
}

// ---------------------------------------------------------------- match setup
MatchConfig Menu::BuildConfig( int sport )
{
	MatchConfig c;
	const Settings &s = g_profile.settings;
	if ( sport < 0 )
	{
		int ready[SPORT_COUNT], n = 0;
		for ( int i = 0; i < SPORT_COUNT; i++ ) if ( SPORT_READY[i] ) ready[n++] = i;
		sport = ready[rand() % n];
	}
	c.sport = sport;
	c.rules = s.rules;
	c.difficulty = s.difficulty;
	c.minutes = s.minutes;
	c.events = s.events || s.rules == RULES_CHAOS;
	c.humanTeam = teamChoice;
	players = setupMode == 2 ? ( mpMode == 2 ? 2 : 1 ) : 0;
	c.human2Team = players > 0 && g_pad2Connected ? ( players == 1 ? 1 - teamChoice : teamChoice ) : -1;
	c.noBots = setupMode == 2 && mpMode == 0;
	c.char2 = setupMode == 2 ? char2 : -1;
	c.chair2 = setupMode == 2 ? chair2 : -1;
	c.arena = s.arena < 0 ? rand() % ARENA_TOTAL : s.arena;
	return c;
}

void Menu::StartQuick( bool tourMode )
{
	storyLevel = -1;
	tour = Tournament();
	if ( tourMode )
	{
		tour.on = true;
		for ( int r = 0; r < 3; r++ )
		{
			MatchConfig c = BuildConfig( sportChoice );
			tour.sports[r] = c.sport;
		}
		next = BuildConfig( tour.sports[0] );
	}
	else next = BuildConfig( sportChoice );
	g_profile.settings.sport = sportChoice < 0 ? g_profile.settings.sport : sportChoice;
	g_profile.Save();
}

// ---------------------------------------------------------------- input
MenuAction Menu::Update( const PadInput &in, float dt, bool inMatch )
{
	if ( flashT > 0 ) flashT -= dt;
	// left stick repeats like the d-pad
	bool up = in.up, down = in.down, left = in.left, right = in.right;
	repeatT -= dt;
	if ( repeatT <= 0 )
	{
		if ( in.ly < -0.6f ) { up = true; repeatT = 0.18f; }
		else if ( in.ly > 0.6f ) { down = true; repeatT = 0.18f; }
		else if ( in.lx < -0.6f ) { left = true; repeatT = 0.2f; }
		else if ( in.lx > 0.6f ) { right = true; repeatT = 0.2f; }
	}
	if ( fabsf( in.ly ) < 0.3f && fabsf( in.lx ) < 0.3f ) repeatT = 0;
	Settings &st = g_profile.settings;

	switch ( screen )
	{
	case SCR_TITLE:
		if ( in.accept || in.options )
		{
			screen = SCR_HOME;
			sel = 0;
			if ( !g_profile.DailyClaimed() ) screen = SCR_DAILY;
		}
		break;

	case SCR_DAILY:
		if ( in.accept || in.back )
		{
			int got = g_profile.ClaimDaily();
			char m[64];
			snprintf( m, sizeof( m ), "+%d billetes de recompensa diaria", got );
			Flash( m );
			screen = SCR_HOME;
		}
		break;

	case SCR_HOME:
	{
		if ( modalOnline ) { if ( in.accept || in.back ) modalOnline = false; break; }
		const int N = 9;
		if ( up ) sel = ( sel + N - 1 ) % N;
		if ( down ) sel = ( sel + 1 ) % N;
		if ( in.accept )
		{
			switch ( sel )
			{
			case 0: setupMode = 0; setupTour = false; Go( SCR_SETUP ); sel = 0; break;
			case 1: setupMode = 2; setupTour = false; Go( SCR_SETUP ); sel = 0; break;
			case 2: return ACT_ONLINE;   // partidas públicas en el servidor
			case 3: setupMode = 1; setupTour = true; Go( SCR_SETUP ); sel = 0; break;
			case 4: Go( SCR_STORY ); break;
			case 5: g_profile.RefreshChallenges(); Go( SCR_RETOS ); break;
			case 6: tab = 0; Go( SCR_SHOP ); break;
			case 7: Go( SCR_PROFILE ); break;
			case 8: Go( SCR_SETTINGS ); break;
			}
		}
		break;
	}

	case SCR_SETUP:
	{
		int rows[16];
		int R = SetupRows( rows );
		const int N = R + 3;   // sports, map, rows..., start
		if ( up ) sel = ( sel + N - 1 ) % N;
		if ( down ) sel = ( sel + 1 ) % N;
		int d = left ? -1 : right ? 1 : 0;
		bool mapLocked = sportChoice == SPORT_FLAG || sportChoice == SPORT_RACE;
		if ( d && sel == 0 )
		{
			int options[SPORT_COUNT + 1], n = 0;
			for ( int i = 0; i < SPORT_COUNT; i++ ) if ( SPORT_READY[i] ) options[n++] = i;
			options[n++] = -1;
			int k = 0;
			for ( int i = 0; i < n; i++ ) if ( options[i] == sportChoice ) k = i;
			sportChoice = options[( k + d + n ) % n];
		}
		if ( d && sel == 1 && !mapLocked ) st.arena = st.arena + d < -1 ? ARENA_TOTAL - 1 : st.arena + d >= ARENA_TOTAL ? -1 : st.arena + d;
		if ( d && sel >= 2 && sel < 2 + R )
		{
			auto cycleChar = [&]( int k, int dir ) {
				for ( int t = 0; t < CHARACTER_COUNT; t++ ) { k = ( k + dir + CHARACTER_COUNT ) % CHARACTER_COUNT; if ( g_profile.OwnsChar( CHARACTERS[k].id ) ) break; }
				return k;
			};
			auto cycleChair = [&]( int k, int dir ) {
				for ( int t = 0; t < CHAIR_COUNT; t++ ) { k = ( k + dir + CHAIR_COUNT ) % CHAIR_COUNT; if ( g_profile.Owns( g_profile.ownedChairs, CHAIRS[k].id, CHAIRS[k].price ) ) break; }
				return k;
			};
			switch ( rows[sel - 2] )
			{
			case R_MPMODE: mpMode = ( mpMode + d + 3 ) % 3; break;
			case R_RULES: st.rules = ( st.rules + d + RULES_COUNT ) % RULES_COUNT; break;
			case R_DIFF: st.difficulty = ( st.difficulty + d + DIFF_COUNT ) % DIFF_COUNT; break;
			case R_LENGTH: st.minutes = st.minutes + d < 1 ? 5 : st.minutes + d > 5 ? 1 : st.minutes + d; break;
			case R_EVENTS: st.events = !st.events; break;
			case R_TEAM: teamChoice = 1 - teamChoice; break;
			case R_CHAR: g_profile.character = CHARACTERS[cycleChar( CharacterIndex( g_profile.character ), d )].id; break;
			case R_CHAIR: g_profile.chair = CHAIRS[cycleChair( ChairIndex( g_profile.chair ), d )].id; break;
			case R_CHAR2: char2 = cycleChar( char2 < 0 ? CharacterIndex( g_profile.character ) : char2, d ); break;
			case R_CHAIR2: chair2 = cycleChair( chair2 < 0 ? 0 : chair2, d ); break;
			}
		}
		// player 2 chooses with their own controller: left/right character, up/down chair
		if ( setupMode == 2 )
		{
			int d2 = in2.left ? -1 : in2.right ? 1 : 0;
			if ( d2 )
				for ( int t = 0, k = char2 < 0 ? 0 : char2; t < CHARACTER_COUNT; t++ ) { k = ( k + d2 + CHARACTER_COUNT ) % CHARACTER_COUNT; if ( g_profile.OwnsChar( CHARACTERS[k].id ) ) { char2 = k; break; } }
			int c2 = in2.up ? -1 : in2.down ? 1 : 0;
			if ( c2 )
				for ( int t = 0, k = chair2 < 0 ? 0 : chair2; t < CHAIR_COUNT; t++ ) { k = ( k + c2 + CHAIR_COUNT ) % CHAIR_COUNT; if ( g_profile.Owns( g_profile.ownedChairs, CHAIRS[k].id, CHAIRS[k].price ) ) { chair2 = k; break; } }
		}
		if ( in.accept || in.options )
		{
			if ( setupMode == 2 && !g_pad2Connected ) { Flash( "Conecta el segundo control: pulsa PS en él y elige un usuario o Invitado" ); break; }
			StartQuick( setupMode == 1 );
			g_profile.Save();
			return ACT_START;
		}
		if ( in.back ) { g_profile.Save(); screen = SCR_HOME; sel = setupMode == 0 ? 0 : setupMode == 2 ? 1 : 3; }
		break;
	}

	case SCR_STORY:
	{
		if ( up ) sel = ( sel + STORY_COUNT - 1 ) % STORY_COUNT;
		if ( down ) sel = ( sel + 1 ) % STORY_COUNT;
		if ( in.accept )
		{
			const StoryLevel &L = STORY[sel];
			bool unlocked = sel == 0 || g_profile.StoryDone( STORY[sel - 1].id );
			if ( !unlocked ) Flash( "Completa el nivel anterior primero" );
			else if ( !SPORT_READY[L.sport] ) Flash( "Este deporte llega en una próxima versión" );
			else
			{
				storyLevel = sel;
				tour = Tournament();
				next = MatchConfig();
				next.sport = L.sport; next.rules = L.rules; next.difficulty = L.diff; next.minutes = L.minutes;
				next.events = st.events || L.rules == RULES_CHAOS;
				next.humanTeam = TEAM_RED;
				next.arena = L.arena;
				return ACT_START;
			}
		}
		if ( in.back ) { screen = SCR_HOME; sel = 2; }
		break;
	}

	case SCR_RETOS:
		if ( in.back || in.accept ) { screen = SCR_HOME; sel = 3; }
		break;

	case SCR_SHOP:
	{
		int counts[4] = { CHARACTER_COUNT, CHAIR_COUNT, GOALFX_COUNT, TRAIL_COUNT };
		if ( in.l1 ) { tab = ( tab + 3 ) % 4; sel = 0; }
		if ( in.r1 ) { tab = ( tab + 1 ) % 4; sel = 0; }
		int n = counts[tab];
		if ( up ) sel = ( sel + n - 1 ) % n;
		if ( down ) sel = ( sel + 1 ) % n;
		if ( in.accept )
		{
			const char *id = "";
			const char *name = "";
			int price = 0;
			std::vector<std::string> *owned = nullptr;
			std::string *equipped = nullptr;
			if ( tab == 0 ) { id = CHARACTERS[sel].id; name = CHARACTERS[sel].name; price = CHARACTERS[sel].price; owned = &g_profile.ownedChars; equipped = &g_profile.character; }
			if ( tab == 1 ) { id = CHAIRS[sel].id; name = CHAIRS[sel].name; price = CHAIRS[sel].price; owned = &g_profile.ownedChairs; equipped = &g_profile.chair; }
			if ( tab == 2 ) { id = GOALFX[sel].id; name = GOALFX[sel].name; price = GOALFX[sel].price; owned = &g_profile.ownedFx; equipped = &g_profile.fx; }
			if ( tab == 3 ) { id = TRAILS[sel].id; name = TRAILS[sel].name; price = TRAILS[sel].price; owned = &g_profile.ownedTrails; equipped = &g_profile.trail; }
			char m[128];
			if ( g_profile.Owns( *owned, id, price ) )
			{
				*equipped = id;
				g_profile.Save();
				snprintf( m, sizeof( m ), "Equipado: %s", name );
				Flash( m );
			}
			else if ( g_profile.Buy( *owned, id, price ) )
			{
				*equipped = id;
				g_profile.Save();
				std::vector<std::string> ach = g_profile.CheckShopAchievements();
				if ( !ach.empty() ) snprintf( m, sizeof( m ), "¡Comprado! Logro: %s", ach[0].c_str() );
				else snprintf( m, sizeof( m ), "¡Comprado y equipado: %s!", name );
				Flash( m );
			}
			else
			{
				char need[32];
				Money( need, sizeof( need ), price - g_profile.coins );
				snprintf( m, sizeof( m ), "Te faltan %s billetes", need );
				Flash( m );
			}
		}
		if ( in.back ) { screen = SCR_HOME; sel = 4; }
		break;
	}

	case SCR_PROFILE:
		if ( up && scroll > 0 ) scroll--;
		if ( down && scroll < ACHIEVEMENT_COUNT - 8 ) scroll++;
		if ( in.back || in.accept ) { screen = SCR_HOME; sel = 5; }
		break;

	case SCR_SETTINGS:
	{
		const int N = 6;
		if ( up ) sel = ( sel + N - 1 ) % N;
		if ( down ) sel = ( sel + 1 ) % N;
		int d = left ? -1 : right ? 1 : in.accept ? 1 : 0;
		if ( d )
		{
			switch ( sel )
			{
			case 0: st.vibration = !st.vibration; break;
			case 1: st.invertX = !st.invertX; break;
			case 2: st.invertY = !st.invertY; break;
			case 3: st.camSpeed = st.camSpeed + d < 1 ? 1 : st.camSpeed + d > 5 ? 5 : st.camSpeed + d; break;
			case 4: st.events = !st.events; break;
			case 5: st.names = !st.names; break;
			}
		}
		if ( in.back || in.options )
		{
			g_profile.Save();
			if ( inMatch ) { screen = SCR_PAUSE; sel = 2; }
			else { screen = SCR_HOME; sel = 6; }
			return ACT_SETTINGS_CHANGED;
		}
		break;
	}

	case SCR_CONTROLS:
		if ( in.back || in.accept || in.options ) { screen = SCR_PAUSE; sel = 3; }
		break;

	case SCR_PAUSE:
	{
		const int N = 5;
		if ( up ) sel = ( sel + N - 1 ) % N;
		if ( down ) sel = ( sel + 1 ) % N;
		if ( in.options || in.back ) return ACT_RESUME;
		if ( in.accept )
		{
			switch ( sel )
			{
			case 0: return ACT_RESUME;
			case 1: return ACT_RESTART;
			case 2: screen = SCR_SETTINGS; sel = 0; break;
			case 3: screen = SCR_CONTROLS; break;
			case 4: screen = SCR_CONFIRM_QUIT; sel = 1; break;
			}
		}
		break;
	}

	case SCR_CONFIRM_QUIT:
		if ( left || right || up || down ) sel = 1 - sel;
		if ( in.back ) { screen = SCR_PAUSE; sel = 4; }
		if ( in.accept )
		{
			if ( sel == 0 ) { tour = Tournament(); storyLevel = -1; screen = SCR_HOME; sel = 0; return ACT_QUIT_MATCH; }
			screen = SCR_PAUSE; sel = 4;
		}
		break;

	case SCR_RESULTS:
		if ( in.accept )
		{
			if ( tour.on && !res.tourFinished )
			{
				tour.round++;
				next = BuildConfig( tour.sports[tour.round] );
				return ACT_START;
			}
			if ( tour.on ) { tour = Tournament(); screen = SCR_HOME; sel = 1; return ACT_QUIT_MATCH; }
			if ( storyLevel >= 0 && res.winner == res.myTeam && storyLevel + 1 < STORY_COUNT && SPORT_READY[STORY[storyLevel + 1].sport] )
			{
				storyLevel++;
				const StoryLevel &L = STORY[storyLevel];
				next.sport = L.sport; next.rules = L.rules; next.difficulty = L.diff; next.minutes = L.minutes;
				next.events = st.events || L.rules == RULES_CHAOS;
				next.arena = L.arena;
			}
			return ACT_START;   // rematch with the same settings
		}
		if ( in.back )
		{
			Screen to = storyLevel >= 0 ? SCR_STORY : SCR_HOME;
			int s = storyLevel >= 0 ? storyLevel : 0;
			tour = Tournament();
			storyLevel = -1;
			screen = to;
			sel = s;
			return ACT_QUIT_MATCH;
		}
		break;
	}
	return ACT_NONE;
}

// ---------------------------------------------------------------- results
void Menu::ShowResults( const Game &g, const MatchReward &r, int storyReward, const char *const *names )
{
	res = Results();
	res.score[0] = g.score[0]; res.score[1] = g.score[1];
	res.myTeam = g.cfg.humanTeam; res.winner = g.winner; res.sport = g.cfg.sport;
	res.golden = g.IsGolden();
	res.reward = r;
	res.storyReward = storyReward;
	if ( g.human >= 0 ) res.me = g.p[g.human].st;
	// MVP: most goals, then knocks, then passes
	int best = -1, bestScore = -1;
	for ( int i = 0; i < PLAYER_COUNT; i++ )
	{
		const MatchStats &s = g.p[i].st;
		int sc = s.goals * 100 + s.knocks * 10 + s.passes * 3 + s.steals * 2;
		if ( sc > bestScore ) { bestScore = sc; best = i; }
	}
	if ( best >= 0 )
	{
		snprintf( res.mvp, sizeof( res.mvp ), "%s", best == g.human ? g_profile.userName.c_str() : names[best] );
		res.mvpGoals = g.p[best].st.goals;
		res.mvpIsMe = best == g.human;
	}
	if ( tour.on )
	{
		int me = g.cfg.humanTeam, other = 1 - me;
		int sm = g.score[me], so = g.score[other];
		tour.pts[0] += sm > so ? 3 : sm == so ? 1 : 0;
		tour.pts[1] += so > sm ? 3 : sm == so ? 1 : 0;
		tour.gd[0] += sm - so;
		tour.gd[1] += so - sm;
		char l[64];
		snprintf( l, sizeof( l ), "%s   %d - %d", SPORT_NAMES[g.cfg.sport], sm, so );
		tour.log.push_back( l );
		if ( tour.round >= 2 )
		{
			res.tourFinished = true;
			res.tourWon = tour.pts[0] > tour.pts[1] || ( tour.pts[0] == tour.pts[1] && tour.gd[0] > 0 );
		}
	}
	screen = SCR_RESULTS;
	sel = 0;
	anim = 0;
}

PreviewKind Menu::Preview( int &index ) const
{
	if ( screen == SCR_HOME || screen == SCR_DAILY ) { index = CharacterIndex( g_profile.character ); return PV_CHARACTER; }
	if ( screen == SCR_SETUP ) return PV_NONE;
	if ( screen != SCR_SHOP ) return PV_NONE;
	index = sel;
	return tab == 0 ? PV_CHARACTER : tab == 1 ? PV_CHAIR : tab == 2 ? PV_GOALFX : PV_TRAIL;
}

int Menu::PreviewArena( int &sport ) const
{
	if ( screen != SCR_SETUP ) return -1;
	sport = sportChoice < 0 ? SPORT_FOOTBALL : sportChoice;
	if ( sportChoice == SPORT_FLAG ) return ARENA_PLAYA_ID;
	if ( sportChoice == SPORT_RACE ) return ARENA_CIRCUITO_ID;
	if ( g_profile.settings.arena < 0 ) return (int)( anim / 3.0f ) % ARENA_TOTAL;   // random: show them all, one after another
	return g_profile.settings.arena;
}

int Menu::SetupRows( int *r ) const
{
	int n = 0;
	if ( setupMode == 2 ) r[n++] = R_MPMODE;
	r[n++] = R_RULES;
	r[n++] = R_LENGTH;
	if ( !( setupMode == 2 && mpMode == 0 ) ) r[n++] = R_DIFF;
	r[n++] = R_EVENTS;
	r[n++] = R_TEAM;
	r[n++] = R_CHAR;
	r[n++] = R_CHAIR;
	if ( setupMode == 2 ) { r[n++] = R_CHAR2; r[n++] = R_CHAIR2; }
	return n;
}

// ---------------------------------------------------------------- drawing helpers

static void Panel( float x, float y, float w, float h, float r = 18 )
{
	UI &u = g_ui;
	u.Shadow( x, y, w, h, 26, 0.55f );
	u.RoundV( x, y, w, h, r, Col( 0.09f, 0.105f, 0.16f, 0.94f ), Col( 0.035f, 0.045f, 0.075f, 0.94f ) );
	u.Rect( x + r, y + 1, w - 2 * r, 2, Col( 1, 1, 1, 0.08f ) );
}

static void CoinIcon( float cx, float cy, float r )
{
	g_ui.Circle( cx, cy, r, C::Accent2 );
	g_ui.Circle( cx, cy - r * 0.08f, r * 0.84f, C::Accent );
	g_ui.Text( cx, cy + r * 0.42f, r * 0.95f, Col( 0.45f, 0.25f, 0.02f ), "$", CENTER, DISPLAY, false );
}

static void TopBar( const char *section )
{
	UI &u = g_ui;
	u.RectV( 0, 0, 1920, 150, Col( 0.02f, 0.025f, 0.05f, 0.92f ), Col( 0.02f, 0.025f, 0.05f, 0.0f ) );
	float w = u.Width( 34, "CAOS ", DISPLAY );
	if ( section ) { u.Text( 80, 76, 34, C::White, "CAOS", LEFT, DISPLAY ); u.Text( 80 + w, 76, 34, C::Accent, "CORPORATIVO", LEFT, DISPLAY ); }
	if ( section && section[0] )
	{
		float x = 80 + w + u.Width( 34, "CORPORATIVO", DISPLAY ) + 34;
		u.Rect( x, 42, 3, 40, Col( 1, 1, 1, 0.3f ) );
		u.Text( x + 28, 76, 30, C::Grey, section, LEFT, DISPLAY );
	}
	// coins and league chips
	char m[32];
	int v = g_profile.coins, len;
	char raw[24];
	snprintf( raw, sizeof( raw ), "%d", v );
	len = (int)strlen( raw );
	int o = 0;
	for ( int i = 0; i < len; i++ ) { m[o++] = raw[i]; if ( ( len - 1 - i ) % 3 == 0 && i != len - 1 ) m[o++] = '.'; }
	m[o] = 0;
	float cw = u.Width( 30, m, DISPLAY ) + 96;
	u.Round( 1840 - cw, 36, cw, 56, 28, Col( 0, 0, 0, 0.45f ) );
	CoinIcon( 1840 - cw + 30, 64, 19 );
	u.Text( 1840 - 26, 77, 30, C::White, m, RIGHT, DISPLAY );
	const char *lg = LEAGUES[g_profile.LeagueIndex()].name;
	float lw = u.Width( 20, lg ) + 70;
	float lx = 1840 - cw - 20 - lw;
	u.Round( lx, 36, lw, 56, 28, Col( 0, 0, 0, 0.45f ) );
	u.Circle( lx + 28, 64, 14, C::Cyan );
	u.Text( lx + 28, 71, 16, Col( 0.02f, 0.1f, 0.15f ), "★", CENTER, BODY, false );
	u.Text( lx + 50, 71, 20, C::White, lg );
}

static void Footer( const PadButton *b, const char *const *labels, int n )
{
	g_ui.RectV( 0, 960, 1920, 120, Col( 0.02f, 0.025f, 0.05f, 0.0f ), Col( 0.02f, 0.025f, 0.05f, 0.9f ) );
	g_ui.Prompts( 1840, 1032, b, labels, n, 26 );
}

static void Chevron( float x, float y, float s, const Col &c, bool right )
{
	float d = right ? 1 : -1;
	g_ui.Poly( x, y - s, x + d * s * 0.35f, y - s, x + d * ( s * 0.35f + s * 0.7f ), y, x + d * s * 0.7f, y, c );
	g_ui.Poly( x + d * s * 0.7f, y, x + d * ( s * 0.35f + s * 0.7f ), y, x + d * s * 0.35f, y + s, x, y + s, c );
}

// slanted list item used by every vertical menu
static void Tile( float x, float y, float w, float h, bool selected, const char *label, const char *right = nullptr, bool enabled = true, float size = 34 )
{
	UI &u = g_ui;
	float sl = h * 0.28f;
	if ( selected )
	{
		u.Slant( x - 6, y - 4, w + 12, h + 8, sl, Col( 1, 0.8f, 0.3f, 0.25f ) );
		u.SlantH( x, y, w, h, sl, C::Accent, C::Accent2 );
		u.Text( x + 34, y + h * 0.5f + size * 0.5f, size, Col( 0.06f, 0.04f, 0.02f ), label, LEFT, DISPLAY, false );
		if ( right ) u.Text( x + w - 30, y + h * 0.5f + size * 0.36f, size * 0.62f, Col( 0.1f, 0.06f, 0.02f ), right, RIGHT, BODY, false );
		Chevron( x + w - ( right ? 14 : 44 ), y + h * 0.5f, h * 0.18f, Col( 0.1f, 0.06f, 0.02f, right ? 0 : 1 ), true );
	}
	else
	{
		u.Slant( x, y, w, h, sl, Col( 0.04f, 0.05f, 0.08f, enabled ? 0.78f : 0.5f ) );
		u.Slant( x, y, 5, h, sl * 5 / w, enabled ? Col( 1, 1, 1, 0.25f ) : Col( 1, 1, 1, 0.08f ) );
		u.Text( x + 34, y + h * 0.5f + size * 0.5f, size, enabled ? Col( 1, 1, 1, 0.86f ) : C::Dim, label, LEFT, DISPLAY );
		if ( right ) u.Text( x + w - 30, y + h * 0.5f + size * 0.36f, size * 0.62f, C::Grey, right, RIGHT );
	}
}

static void ProgressBar( float x, float y, float w, float h, float t, const Col &a, const Col &b )
{
	g_ui.Round( x, y, w, h, h / 2, Col( 0, 0, 0, 0.5f ) );
	t = Clampf( t, 0, 1 );
	if ( t > 0.01f ) g_ui.RoundV( x, y, w * t < h ? h : w * t, h, h / 2, a, b );
}

static void Chip( float x, float y, const char *text, const Col &bg, const Col &fg, Align a = LEFT, float size = 18 )
{
	float w = g_ui.Width( size, text ) + size * 1.6f, h = size * 2.0f;
	if ( a == RIGHT ) x -= w;
	if ( a == CENTER ) x -= w / 2;
	g_ui.Round( x, y, w, h, h / 2, bg );
	g_ui.Text( x + w / 2, y + h / 2 + size * 0.5f, size, fg, text, CENTER, BODY, false );
}

static void Preview3D( GLuint tex, float x, float y, float w, float h )
{
	if ( !tex ) return;
	UI &u = g_ui;
	float s = w < h ? w : h;
	u.Image( tex, x + ( w - s ) / 2, y + ( h - s ) / 2, s, s );
}

// ---------------------------------------------------------------- screens
void Menu::Draw( float time, bool inMatch )
{
	UI &u = g_ui;
	anim += 1.0f / 60.0f;
	switch ( screen )
	{
	case SCR_TITLE: DrawTitle( time ); break;
	case SCR_DAILY: DrawHome( time ); DrawDaily(); break;
	case SCR_HOME: DrawHome( time ); break;
	case SCR_SETUP: DrawSetup( time ); break;
	case SCR_STORY: DrawStory(); break;
	case SCR_RETOS: DrawRetos(); break;
	case SCR_SHOP: DrawShop( time ); break;
	case SCR_PROFILE: DrawProfile(); break;
	case SCR_SETTINGS: DrawSettings( inMatch ); break;
	case SCR_CONTROLS: DrawControls(); break;
	case SCR_PAUSE: DrawPause(); break;
	case SCR_CONFIRM_QUIT: DrawPause(); DrawConfirm(); break;
	case SCR_RESULTS: DrawResults(); break;
	}
	if ( flashT > 0 && flash[0] )
	{
		float a = Clampf( flashT / 0.4f, 0, 1 );
		float w = u.Width( 26, flash ) + 110;
		u.Shadow( 960 - w / 2, 880, w, 70, 20, 0.5f * a );
		u.Round( 960 - w / 2, 880, w, 70, 35, Col( 0.08f, 0.09f, 0.14f, 0.96f * a ) );
		u.Circle( 960 - w / 2 + 36, 915, 14, C::Accent.Alpha( a ) );
		u.Text( 960 - w / 2 + 36, 922, 18, Col( 0.2f, 0.1f, 0, a ), "!", CENTER, DISPLAY, false );
		u.Text( 960 + 18, 924, 26, C::White.Alpha( a ), flash, CENTER );
	}
}

void Menu::DrawTitle( float time )
{
	UI &u = g_ui;
	u.RectV( 0, 0, 1920, 1080, Col( 0.01f, 0.015f, 0.03f, 0.35f ), Col( 0.01f, 0.015f, 0.03f, 0.85f ) );
	float t = Clampf( time / 1.2f, 0, 1 );
	float e = 1 - ( 1 - t ) * ( 1 - t );
	if ( logoTex )
	{
		float sz = 560 + 40 * e;
		u.Circle( 960, 400, 380, Col( 1.0f, 0.5f, 0.12f, 0.07f * e ) );
		u.Picture( logoTex, 960 - sz / 2, 400 - sz / 2, sz, sz, Col( 1, 1, 1, e ) );
		u.Text( 960, 740, 26, C::Grey.Alpha( e ), "DEPORTES 3 VS 3 EN SILLAS DE OFICINA", CENTER );
	}
	else
	{
		u.Slant( 560 - 400 * ( 1 - e ), 470, 800, 16, 30, C::Accent.Alpha( e ) );
		u.Text( 960, 440, 210, C::White.Alpha( e ), "CAOS", CENTER, DISPLAY );
		u.Text( 960, 590, 86, C::Accent.Alpha( e ), "CORPORATIVO", CENTER, DISPLAY );
		u.Text( 960, 650, 26, C::Grey.Alpha( e ), "DEPORTES 3 VS 3 EN SILLAS DE OFICINA", CENTER );
	}
	float a = 0.45f + 0.55f * ( 0.5f + 0.5f * sinf( time * 3.2f ) );
	float bw = u.Width( 30, "PRESIONA      PARA EMPEZAR", DISPLAY );
	float bx = 960 - bw / 2;
	float pw = u.Text( bx, 858, 30, C::White.Alpha( a ), "PRESIONA", LEFT, DISPLAY );
	u.Button( BTN_CROSS, bx + pw + 40, 845, 36 );
	u.Text( bx + pw + 80, 858, 30, C::White.Alpha( a ), "PARA EMPEZAR", LEFT, DISPLAY );
	u.Text( 960, 1040, 18, C::Dim, "Versión PS4 · GoldHEN", CENTER );
}

void Menu::DrawDaily()
{
	UI &u = g_ui;
	u.Rect( 0, 0, 1920, 1080, Col( 0, 0, 0, 0.62f ) );
	float x = 460, y = 290, w = 1000, h = 480;
	Panel( x, y, w, h, 26 );
	u.RectH( x, y + 40, w, 6, C::Accent.Alpha( 0 ), C::Accent );
	u.Text( x + w / 2, y + 120, 64, C::White, "RECOMPENSA DIARIA", CENTER, DISPLAY );
	int day = g_profile.DailyStreakNext();
	u.Textf( x + w / 2, y + 165, 22, C::Grey, CENTER, BODY, "Día %d de 7 · entra cada día para subir tu racha", day );
	for ( int i = 0; i < 7; i++ )
	{
		float cx = x + 110 + i * 130, cy = y + 290;
		bool cur = i + 1 == day, done = i + 1 < day;
		if ( cur ) { u.Circle( cx, cy, 62, C::Accent.Alpha( 0.25f + 0.15f * sinf( anim * 5 ) ) ); u.Circle( cx, cy, 54, C::Accent ); }
		else u.Circle( cx, cy, 54, done ? Col( 0.15f, 0.35f, 0.2f, 0.95f ) : Col( 0.1f, 0.11f, 0.16f, 0.95f ) );
		Col tc = cur ? Col( 0.2f, 0.1f, 0 ) : done ? C::Green : C::White;
		u.Textf( cx, cy + 4, 30, tc, CENTER, DISPLAY, "%d", DAILY_REWARDS[i] );
		u.Textf( cx, cy + 28, 13, cur ? Col( 0.3f, 0.15f, 0 ) : C::Grey, CENTER, BODY, "DÍA %d", i + 1 );
		if ( done ) u.Text( cx + 38, cy - 34, 22, C::Green, "✓", CENTER );
	}
	float bw = 300;
	u.RoundV( x + w / 2 - bw / 2, y + 390, bw, 64, 32, C::Accent, C::Accent2 );
	u.Button( BTN_CROSS, x + w / 2 - 78, y + 422, 34 );
	u.Text( x + w / 2 + 20, y + 434, 30, Col( 0.1f, 0.05f, 0 ), "RECLAMAR", CENTER, DISPLAY, false );
}

// ---------------------------------------------------------------- sport icons (drawn, no images needed)
static void SportIcon( int sport, float x, float y, float r )
{
	UI &u = g_ui;
	switch ( sport )
	{
	case SPORT_FOOTBALL:
		u.Circle( x, y, r, Col( 0.96f, 0.96f, 0.96f ) );
		u.Circle( x, y, r * 0.3f, Col( 0.1f, 0.1f, 0.12f ) );
		for ( int k = 0; k < 5; k++ ) { float a = k * 1.2566f - 1.5708f; u.Circle( x + cosf( a ) * r * 0.72f, y + sinf( a ) * r * 0.72f, r * 0.2f, Col( 0.1f, 0.1f, 0.12f ) ); }
		break;
	case SPORT_HOCKEY:
		u.Round( x - r, y - r * 0.2f, r * 2, r * 0.75f, r * 0.35f, Col( 0.06f, 0.06f, 0.07f ) );
		u.Round( x - r, y - r * 0.45f, r * 2, r * 0.6f, r * 0.3f, Col( 0.2f, 0.2f, 0.23f ) );
		u.Circle( x - r * 0.9f, y + r * 0.55f, r * 0.12f, Col( 0.7f, 0.9f, 1.0f, 0.7f ) );
		u.Circle( x + r * 0.8f, y - r * 0.7f, r * 0.1f, Col( 0.7f, 0.9f, 1.0f, 0.7f ) );
		break;
	case SPORT_BASKETBALL:
		u.Circle( x, y, r, Col( 0.95f, 0.45f, 0.12f ) );
		u.Rect( x - r, y - 2, r * 2, 4, Col( 0.15f, 0.07f, 0.02f ) );
		u.Rect( x - 2, y - r, 4, r * 2, Col( 0.15f, 0.07f, 0.02f ) );
		u.Ring( x - r * 1.05f, y, r * 0.85f, 4, 0.83f, 1.17f, Col( 0.15f, 0.07f, 0.02f ) );
		u.Ring( x + r * 1.05f, y, r * 0.85f, 4, 0.33f, 0.67f, Col( 0.15f, 0.07f, 0.02f ) );
		break;
	case SPORT_VOLLEYBALL:
		u.Circle( x, y, r, Col( 0.97f, 0.97f, 0.95f ) );
		u.Ring( x, y + r * 0.9f, r * 1.1f, r * 0.28f, 0.6f, 0.9f, Col( 0.2f, 0.45f, 0.95f ) );
		u.Ring( x - r * 0.9f, y - r * 0.4f, r * 1.1f, r * 0.28f, 0.93f, 1.22f, Col( 0.98f, 0.8f, 0.15f ) );
		break;
	case SPORT_HANDBALL:
		u.Circle( x, y, r, Col( 0.9f, 0.15f, 0.2f ) );
		u.Ring( x, y, r * 0.98f, r * 0.18f, 0.0f, 1.0f, Col( 0.98f, 0.95f, 0.9f ) );
		u.Rect( x - r, y - r * 0.09f, r * 2, r * 0.18f, Col( 0.98f, 0.95f, 0.9f ) );
		break;
	case SPORT_DODGEBALL:
		u.Circle( x, y, r, Col( 0.85f, 0.12f, 0.1f ) );
		u.Circle( x - r * 0.3f, y - r * 0.35f, r * 0.3f, Col( 1, 0.6f, 0.55f, 0.6f ) );
		u.Rect( x + r * 1.1f, y - r * 0.5f, r * 0.5f, 5, Col( 1, 1, 1, 0.7f ) );
		u.Rect( x + r * 1.1f, y, r * 0.7f, 5, Col( 1, 1, 1, 0.7f ) );
		break;
	case SPORT_RACE:
		for ( int i = 0; i < 4; i++ )
			for ( int j = 0; j < 4; j++ )
				u.Rect( x - r + i * r * 0.5f, y - r * 0.8f + j * r * 0.4f, r * 0.5f, r * 0.4f, ( i + j ) % 2 ? Col( 0.06f, 0.06f, 0.06f ) : Col( 0.96f, 0.96f, 0.96f ) );
		u.Rect( x - r - 6, y - r * 0.8f, 6, r * 1.9f, Col( 0.7f, 0.7f, 0.75f ) );
		break;
	case SPORT_FLAG:
		u.Rect( x - r * 0.7f, y - r, 6, r * 2, Col( 0.85f, 0.85f, 0.9f ) );
		u.Poly( x - r * 0.7f + 6, y - r, x + r, y - r * 0.6f, x + r * 0.9f, y - r * 0.1f, x - r * 0.7f + 6, y + r * 0.05f, Col( 0.9f, 0.15f, 0.12f ) );
		break;
	case SPORT_BOWLING:
		u.Circle( x, y + r * 0.45f, r * 0.42f, Col( 0.96f, 0.96f, 0.96f ) );
		u.Circle( x, y - r * 0.45f, r * 0.26f, Col( 0.96f, 0.96f, 0.96f ) );
		u.Rect( x - r * 0.16f, y - r * 0.35f, r * 0.32f, r * 0.5f, Col( 0.96f, 0.96f, 0.96f ) );
		u.Rect( x - r * 0.2f, y - r * 0.18f, r * 0.4f, r * 0.08f, Col( 0.85f, 0.1f, 0.1f ) );
		u.Circle( x + r * 0.75f, y + r * 0.55f, r * 0.42f, Col( 0.15f, 0.2f, 0.5f ) );
		break;
	case SPORT_ROYALE:
		u.Poly( x - r, y + r * 0.6f, x + r, y + r * 0.6f, x + r, y - r * 0.5f, x - r, y - r * 0.5f, Col( 0.98f, 0.78f, 0.2f ) );
		for ( int k = 0; k < 3; k++ ) u.Poly( x - r + k * r, y - r * 0.5f, x - r * 0.5f + k * r, y - r * 1.1f, x + k * r, y - r * 0.5f, x + k * r, y - r * 0.5f, Col( 0.98f, 0.78f, 0.2f ) );
		u.Circle( x, y, r * 0.18f, Col( 0.9f, 0.15f, 0.2f ) );
		break;
	default:
		u.Round( x - r * 0.8f, y - r * 0.8f, r * 1.6f, r * 1.6f, r * 0.3f, Col( 0.96f, 0.96f, 0.96f ) );
		u.Text( x, y + r * 0.42f, r * 1.1f, Col( 0.1f, 0.1f, 0.15f ), "?", CENTER, DISPLAY, false );
		break;
	}
}

static void SectionTab( float x, float y, const char *label )
{
	UI &u = g_ui;
	float w = u.Width( 22, label, DISPLAY ) + 56;
	u.Slant( x, y, w, 40, 10, Col( 0.03f, 0.035f, 0.06f, 0.95f ) );
	u.Rect( x + 6, y + 6, 5, 28, C::Accent );
	u.Text( x + 26, y + 30, 22, C::White, label, LEFT, DISPLAY );
}

static void GoldFrame( float x, float y, float w, float h, float r, float t )
{
	UI &u = g_ui;
	u.RoundFrame( x - 6, y - 6, w + 12, h + 12, r + 6, 6, C::Accent.Alpha( 0.18f + 0.1f * sinf( t * 4 ) ) );
	u.RoundFrame( x - 2, y - 2, w + 4, h + 4, r + 2, 4, C::Accent );
}

static void HomeIconBtn( float x, float y, bool home )
{
	UI &u = g_ui;
	u.RoundV( x, y, 74, 64, 12, Col( 0.12f, 0.14f, 0.2f, 0.95f ), Col( 0.05f, 0.06f, 0.1f, 0.95f ) );
	if ( home )
	{
		u.Poly( x + 37, y + 14, x + 58, y + 32, x + 16, y + 32, x + 16, y + 32, C::Accent );
		u.Rect( x + 22, y + 32, 30, 18, C::Accent );
		u.Rect( x + 33, y + 38, 8, 12, Col( 0.08f, 0.08f, 0.1f ) );
	}
	else Chevron( x + 44, y + 32, 14, C::White, false );
}

void Menu::DrawHome( float time )
{
	UI &u = g_ui;
	u.RectH( 0, 0, 1150, 1080, Col( 0.015f, 0.02f, 0.04f, 0.94f ), Col( 0.015f, 0.02f, 0.04f, 0.0f ) );
	u.RectH( 1250, 0, 670, 1080, Col( 0.015f, 0.02f, 0.04f, 0.0f ), Col( 0.015f, 0.02f, 0.04f, 0.75f ) );
	TopBar( nullptr );
	if ( logoTex ) u.Picture( logoTex, 120, 4, 330, 330 );
	else
	{
		u.Text( 100, 200, 110, C::White, "CAOS", LEFT, DISPLAY );
		u.Text( 104, 290, 46, C::Accent, "CORPORATIVO", LEFT, DISPLAY );
	}
	static const char *items[9] = { "PARTIDA RÁPIDA", "MULTIJUGADOR LOCAL", "ONLINE", "TORNEO", "MODO HISTORIA", "RETOS", "TIENDA", "PERFIL", "AJUSTES" };
	static const char *subs[9] = { "3 vs 3 contra bots: elige deporte, escenario y reglas", "Con dos controles: contra tu hermano o juntos contra los bots",
								   "Partidas públicas por internet: hasta 6 jugadores, los bots llenan los puestos", "Tres partidos seguidos: gana quien sume más puntos",
								   "Doce departamentos hasta enfrentar al CEO", "Retos diarios y semanales con premios",
								   "Personajes, sillas, efectos de gol y estelas", "Tus estadísticas, tu liga y tus logros", "Cámara, vibración, eventos y más" };
	for ( int i = 0; i < 9; i++ )
	{
		float y = 340 + i * 68;
		float slide = Clampf( anim * 4 - i * 0.1f, 0, 1 );
		Tile( 96 - ( 1 - slide ) * 60, y, 540, 58, sel == i, items[i], nullptr, true, 29 );
		if ( i == 2 )
		{
			float bx = 96 - ( 1 - slide ) * 60 + 540 - 200;
			u.Round( bx, y + 14, 170, 30, 15, sel == i ? Col( 0.1f, 0.06f, 0.02f, 0.85f ) : Col( 0.25f, 0.5f, 1.0f, 0.25f ) );
			u.Text( bx + 85, y + 35, 15, sel == i ? C::Accent : C::Cyan, "NUEVO · PÚBLICO", CENTER, DISPLAY, false );
		}
		if ( i == 1 )
		{
			float bx = 96 - ( 1 - slide ) * 60 + 540 - 64;
			u.Circle( bx + 14, y + 29, 9, g_pad2Connected ? C::Green : Col( 1, 1, 1, 0.2f ) );
		}
	}
	u.Text( 104, 980, 22, C::Grey, subs[sel] );

	// player card with 3D character
	float px = 1330, py = 170, pw = 500, ph = 720;
	Panel( px, py, pw, ph, 22 );
	u.RoundV( px + 12, py + 12, pw - 24, 470, 16, Col( 0.2f, 0.24f, 0.36f, 0.6f ), Col( 0.05f, 0.06f, 0.1f, 0.2f ) );
	Preview3D( previewTex, px + 12, py + 2, pw - 24, 490 );
	int ci = CharacterIndex( g_profile.character );
	u.Text( px + 34, py + 540, 40, C::White, g_profile.userName.c_str(), LEFT, DISPLAY );
	u.Text( px + 34, py + 575, 20, C::Grey, CHARACTERS[ci].name );
	int li = g_profile.LeagueIndex();
	u.Textf( px + 34, py + 625, 22, C::Cyan, LEFT, BODY, "LIGA %s", LEAGUES[li].name );
	float lt = li + 1 < LEAGUE_COUNT ? (float)( g_profile.lp - LEAGUES[li].min ) / ( LEAGUES[li + 1].min - LEAGUES[li].min ) : 1.0f;
	ProgressBar( px + 34, py + 640, pw - 68, 12, lt, C::Cyan, Col( 0.2f, 0.5f, 1.0f ) );
	const Stats &s = g_profile.stats;
	char b1[32], b2[32], b3[32];
	snprintf( b1, 32, "%d", s.wins ); snprintf( b2, 32, "%d", s.goals ); snprintf( b3, 32, "%d", s.matches );
	const char *vals[3] = { b1, b2, b3 }, *labs[3] = { "VICTORIAS", "GOLES", "PARTIDOS" };
	for ( int k = 0; k < 3; k++ )
	{
		float cx = px + 34 + k * ( pw - 68 ) / 3;
		u.Text( cx, py + 700, 30, C::White, vals[k], LEFT, DISPLAY );
		u.Text( cx, py + 718, 13, C::Dim, labs[k] );
	}
	if ( !g_profile.daily.empty() )
	{
		const Challenge &c = g_profile.daily[0];
		Panel( 1330, 908, 500, 52, 16 );
		u.Text( 1350, 941, 16, C::Accent, "RETO DIARIO" );
		u.Text( 1365 + u.Width( 16, "RETO DIARIO" ), 941, 16, C::White, c.text.c_str() );
		u.Textf( 1810, 941, 16, C::Grey, RIGHT, BODY, "%d/%d", c.prog, c.n );
	}
	(void)time;
	static const PadButton pb[2] = { BTN_CROSS, BTN_DPAD };
	static const char *pl[2] = { "Seleccionar", "Moverse" };
	Footer( pb, pl, 2 );
	if ( modalOnline )
	{
		// "coming soon" window for the online mode
		u.Rect( 0, 0, 1920, 1080, Col( 0, 0, 0, 0.66f ) );
		float x = 560, y = 330, w = 800, h = 380;
		Panel( x, y, w, h, 26 );
		u.RectH( x, y + 36, w, 5, C::Cyan.Alpha( 0 ), C::Cyan );
		u.Circle( x + w / 2, y + 120, 46, C::Cyan.Alpha( 0.18f ) );
		u.Ring( x + w / 2, y + 120, 30, 6, 0, 1, C::Cyan );
		u.Rect( x + w / 2 - 34, y + 117, 68, 6, C::Cyan );
		u.Ring( x + w / 2, y + 120, 30, 6, 0.0f, 0.5f, C::Cyan );
		u.Text( x + w / 2, y + 220, 54, C::White, "ONLINE", CENTER, DISPLAY );
		u.Text( x + w / 2, y + 264, 26, C::Accent, "Habilitado próximamente", CENTER );
		u.Text( x + w / 2, y + 300, 18, C::Grey, "Mientras tanto, juega en Multijugador local con un segundo control", CENTER );
		u.Button( BTN_CROSS, x + w / 2 - 50, y + 342, 30 );
		u.Text( x + w / 2 - 22, y + 352, 22, C::White, "ENTENDIDO" );
	}
}

void Menu::DrawSetup( float time )
{
	UI &u = g_ui;
	// background: dark at the top and bottom, the demo match shows through
	u.RectV( 0, 0, 1920, 1080, Col( 0.015f, 0.02f, 0.045f, 0.9f ), Col( 0.015f, 0.02f, 0.045f, 0.75f ) );
	static const char *TITLES[3] = { "PARTIDA RÁPIDA", "TORNEO", "MULTIJUGADOR LOCAL" };
	static const char *SUBS[3] = { "Configura tu partida y prepárate para la acción", "Tres partidos seguidos: elige el deporte y las reglas",
								   "Dos controles en la misma consola: contra tu hermano o en el mismo equipo" };
	HomeIconBtn( 60, 34, true );
	HomeIconBtn( 142, 34, false );
	u.Text( 252, 76, 46, C::White, TITLES[setupMode], LEFT, DISPLAY );
	u.Text( 254, 108, 20, C::Grey, SUBS[setupMode] );
	{	// coins
		char m[32];
		Money( m, sizeof( m ), g_profile.coins );
		float cw = u.Width( 30, m, DISPLAY ) + 110;
		u.RoundV( 1860 - cw, 34, cw, 64, 14, Col( 0.12f, 0.14f, 0.2f, 0.95f ), Col( 0.05f, 0.06f, 0.1f, 0.95f ) );
		CoinIcon( 1860 - cw + 36, 66, 20 );
		u.Text( 1860 - 30, 78, 30, C::White, m, RIGHT, DISPLAY );
		if ( setupMode == 2 )
		{
			const char *t = g_pad2Connected ? "CONTROL 2 CONECTADO" : "CONECTA EL CONTROL 2";
			float tw = u.Width( 18, t, DISPLAY ) + 70;
			float tx = 1860 - cw - 20 - tw;
			u.RoundV( tx, 34, tw, 64, 14, Col( 0.12f, 0.14f, 0.2f, 0.95f ), Col( 0.05f, 0.06f, 0.1f, 0.95f ) );
			u.Circle( tx + 30, 66, 10, g_pad2Connected ? C::Green : C::Circle );
			u.Text( tx + 50, 73, 18, g_pad2Connected ? C::White : C::Circle, t, LEFT, DISPLAY );
		}
	}

	// ---- sports row
	SectionTab( 250, 150, "DEPORTES" );
	int options[SPORT_COUNT + 1], n = 0;
	for ( int i = 0; i < SPORT_COUNT; i++ ) if ( SPORT_READY[i] ) options[n++] = i;
	options[n++] = -1;
	float cw = 150, ch = 148, gap = 10, total = n * cw + ( n - 1 ) * gap, x0 = 960 - total / 2, y0 = 198;
	for ( int k = 0; k < n; k++ )
	{
		int sp = options[k];
		bool on = sp == sportChoice;
		float x = x0 + k * ( cw + gap ), y = y0 - ( on ? 6 : 0 );
		u.Shadow( x, y, cw, ch, 12, 0.5f );
		u.RoundV( x, y, cw, ch, 14, on ? Col( 0.28f, 0.33f, 0.45f, 0.97f ) : Col( 0.15f, 0.17f, 0.24f, 0.95f ), on ? Col( 0.08f, 0.1f, 0.16f, 0.97f ) : Col( 0.05f, 0.06f, 0.1f, 0.95f ) );
		u.Circle( x + cw / 2, y + 62, 46, Col( 1, 1, 1, on ? 0.08f : 0.04f ) );
		SportIcon( sp, x + cw / 2, y + 60, on ? 36 : 32 );
		const char *nm = sp < 0 ? "ALEATORIO" : SPORT_NAMES[sp];
		float sz = u.Width( 17, nm, DISPLAY ) > cw - 14 ? 14.0f : 17.0f;
		u.Text( x + cw / 2, y + ch - 20, sz, on ? C::White : Col( 1, 1, 1, 0.8f ), nm, CENTER, DISPLAY );
		if ( on && sel == 0 ) GoldFrame( x, y, cw, ch, 14, time );
		else if ( on ) u.RoundFrame( x, y, cw, ch, 14, 3, C::Accent.Alpha( 0.7f ) );
	}

	// ---- map panel
	float mx = 60, my = 390, mw = 880, mh = 590;
	Panel( mx, my, mw, mh, 22 );
	SectionTab( mx + 40, my - 22, "MAPA" );
	bool locked = sportChoice == SPORT_FLAG || sportChoice == SPORT_RACE;
	int sp = 0;
	int ar = PreviewArena( sp );
	float ix = mx + 24, iy = my + 36, iw = mw - 48, ih = 400;
	u.Round( ix, iy, iw, ih, 16, Col( 0.02f, 0.03f, 0.05f, 1 ) );
	if ( arenaTex ) u.Image( arenaTex, ix, iy, iw, ih );
	u.RectV( ix, iy + ih - 130, iw, 130, Col( 0, 0, 0, 0 ), Col( 0, 0, 0, 0.75f ) );
	const char *aname = ar >= 0 ? ARENA_NAMES[ar] : "";
	u.Text( ix + 30, iy + ih - 50, 40, C::White, g_profile.settings.arena < 0 && !locked ? "ALEATORIO" : aname, LEFT, DISPLAY );
	u.Text( ix + 32, iy + ih - 20, 19, C::Grey, g_profile.settings.arena < 0 && !locked ? "Un escenario distinto cada partido" : ar >= 0 ? ARENA_DESC[ar] : "" );
	if ( locked )
	{
		const char *why = sportChoice == SPORT_FLAG ? "BANDERA SE JUEGA EN LA PLAYA" : "LA CARRERA TIENE SU PROPIO CIRCUITO";
		float ww = u.Width( 16, why, DISPLAY ) + 40;
		u.Round( ix + iw - ww - 20, iy + 20, ww, 36, 18, Col( 0, 0, 0, 0.7f ) );
		u.Text( ix + iw - ww / 2 - 20, iy + 44, 16, C::Accent, why, CENTER, DISPLAY );
	}
	else
	{
		u.Circle( ix + 36, iy + ih / 2, 28, Col( 0, 0, 0, 0.5f ) );
		Chevron( ix + 40, iy + ih / 2, 14, C::White, false );
		u.Circle( ix + iw - 36, iy + ih / 2, 28, Col( 0, 0, 0, 0.5f ) );
		Chevron( ix + iw - 44, iy + ih / 2, 14, C::White, true );
	}
	if ( sel == 1 ) GoldFrame( ix, iy, iw, ih, 16, time );
	// thumbnails of every scenario
	float tw = ( iw - 8 * 8 ) / 9.0f, ty = iy + ih + 22, th = 96;
	for ( int k = 0; k < ARENA_TOTAL; k++ )
	{
		float tx = ix + k * ( tw + 8 );
		bool cur = !locked && g_profile.settings.arena == k;
		static const Col AC[10] = { Col( 0.35f, 0.45f, 0.6f ), Col( 0.95f, 0.55f, 0.3f ), Col( 0.1f, 0.3f, 0.7f ), Col( 0.6f, 0.4f, 0.25f ), Col( 0.35f, 0.38f, 0.42f ),
									Col( 0.85f, 0.7f, 0.4f ), Col( 0.25f, 0.55f, 0.3f ), Col( 0.6f, 0.2f, 0.7f ), Col( 0.2f, 0.75f, 0.8f ), Col( 0.4f, 0.4f, 0.45f ) };
		u.RoundV( tx, ty, tw, th, 10, AC[k].Scale( 0.9f ), AC[k].Scale( 0.35f ) );
		u.RectV( tx, ty + th - 40, tw, 40, Col( 0, 0, 0, 0 ), Col( 0, 0, 0, 0.6f ) );
		u.Textf( tx + 10, ty + 30, 26, Col( 1, 1, 1, 0.9f ), LEFT, DISPLAY, "%d", k + 1 );
		static const char *SHORT[10] = { "Oficina", "Azotea", "Servidores", "Cafetería", "Parking", "Mérida", "Parque", "Bolera", "Playa", "Circuito" };
		u.Text( tx + tw / 2, ty + th - 12, 14, C::White, SHORT[k], CENTER, DISPLAY );
		if ( cur ) u.RoundFrame( tx - 2, ty - 2, tw + 4, th + 4, 12, 4, C::Accent );
		if ( locked ) u.Round( tx, ty, tw, th, 10, Col( 0, 0, 0, 0.55f ) );
	}

	// ---- game settings
	float gx = 980, gy = 390, gw = 880, gh = 420;
	int rows[16];
	int R = SetupRows( rows );
	float rh = R > 8 ? 34.0f : 44.0f;
	gh = 64 + R * ( rh + 6 ) + 10;
	Panel( gx, gy, gw, gh, 22 );
	u.Circle( gx + 46, gy + 36, 16, C::Accent );
	u.Circle( gx + 46, gy + 36, 7, Col( 0.06f, 0.07f, 0.1f ) );
	u.Text( gx + 76, gy + 46, 24, C::White, "CONFIGURACIÓN DEL JUEGO", LEFT, DISPLAY );
	const Settings &st = g_profile.settings;
	static const int TARGETS[SPORT_COUNT] = { 5, 5, 15, 11, 7, 5, 12, 3, 15, 5 };
	static const char *MP[3] = { "1 vs 1 · sin bots", "Rivales · 3 vs 3 con bots", "Mismo equipo · contra bots" };
	for ( int i = 0; i < R; i++ )
	{
		float y = gy + 70 + i * ( rh + 6 );
		bool on = sel == 2 + i;
		char val[96] = "";
		const char *lab = "";
		switch ( rows[i] )
		{
		case R_MPMODE: lab = "Modo de juego"; snprintf( val, sizeof( val ), "%s", MP[mpMode] ); break;
		case R_RULES: lab = "Reglas"; snprintf( val, sizeof( val ), "%s", RULES_NAMES[st.rules] ); break;
		case R_LENGTH:
			lab = st.rules == RULES_POINTS ? "Puntos para ganar" : "Tiempo del partido";
			if ( st.rules == RULES_POINTS ) snprintf( val, sizeof( val ), "Hasta %d", TARGETS[sportChoice < 0 ? 0 : sportChoice] ); else snprintf( val, sizeof( val ), "%d min", st.minutes );
			break;
		case R_DIFF: lab = "Dificultad (bots)"; snprintf( val, sizeof( val ), "%s", DIFF_NAMES[st.difficulty] ); break;
		case R_EVENTS: lab = "Eventos de oficina"; snprintf( val, sizeof( val ), "%s", st.events ? "Activados" : "Desactivados" ); break;
		case R_TEAM: lab = setupMode == 2 ? "Equipo del J1" : "Tu equipo"; snprintf( val, sizeof( val ), "%s", teamChoice == 0 ? "Rojo" : "Azul" ); break;
		case R_CHAR: lab = setupMode == 2 ? "Personaje J1" : "Tu personaje"; snprintf( val, sizeof( val ), "%s", CHARACTERS[CharacterIndex( g_profile.character )].name ); break;
		case R_CHAIR: lab = setupMode == 2 ? "Silla J1" : "Tu silla"; snprintf( val, sizeof( val ), "%s", CHAIRS[ChairIndex( g_profile.chair )].name ); break;
		case R_CHAR2: lab = "Personaje J2"; snprintf( val, sizeof( val ), "%s", char2 < 0 ? "Automático" : CHARACTERS[char2].name ); break;
		case R_CHAIR2: lab = "Silla J2"; snprintf( val, sizeof( val ), "%s", chair2 < 0 ? "Clásica" : CHAIRS[chair2].name ); break;
		}
		bool p2 = rows[i] == R_CHAR2 || rows[i] == R_CHAIR2;
		if ( on ) u.Round( gx + 20, y, gw - 40, rh, 10, Col( 1, 0.76f, 0.16f, 0.14f ) );
		u.Text( gx + 44, y + rh * 0.5f + 8, 21, p2 ? C::Cyan : on ? C::Accent : Col( 1, 1, 1, 0.88f ), lab, LEFT, BODY );
		float vx = gx + gw - 380, vw = 340;
		u.RoundV( vx, y + 3, vw, rh - 6, ( rh - 6 ) / 2, Col( 0.03f, 0.035f, 0.06f, 0.95f ), Col( 0.02f, 0.025f, 0.04f, 0.95f ) );
		u.Text( vx + vw / 2, y + rh * 0.5f + 8, 20, C::White, val, CENTER, DISPLAY );
		if ( on ) { Chevron( vx + 22, y + rh / 2, 8, C::Accent, false ); Chevron( vx + vw - 22, y + rh / 2, 8, C::Accent, true ); }
	}
	if ( setupMode == 2 )
		u.Text( gx + gw - 20, gy - 14, 16, C::Cyan, "J2 elige con su control: izq./der. personaje, arriba/abajo silla", RIGHT );

	// ---- start button
	bool onStart = sel == 2 + R;
	float bx = 1240, by = 880, bw = 620, bh = 100;
	u.Shadow( bx, by, bw, bh, 20, 0.6f );
	u.Slant( bx - 8, by - 8, bw + 16, bh + 16, 24, C::Accent.Alpha( onStart ? 0.3f + 0.15f * sinf( time * 5 ) : 0.12f ) );
	u.SlantH( bx, by, bw, bh, 24, Col( 1.0f, 0.84f, 0.2f ), Col( 1.0f, 0.62f, 0.1f ) );
	u.Poly( bx + 120, by + 28, bx + 156, by + 50, bx + 120, by + 72, bx + 120, by + 72, Col( 0.08f, 0.05f, 0.02f ) );
	u.Text( bx + bw / 2 + 40, by + 66, 46, Col( 0.08f, 0.05f, 0.02f ), "INICIAR PARTIDA", CENTER, DISPLAY, false );
	if ( onStart ) u.Slant( bx, by + bh - 6, bw, 6, 2, Col( 1, 1, 1, 0.6f ) );

	// ---- hint bar
	const char *hint = "Selecciona un deporte, un mapa y ajusta las opciones antes de comenzar";
	if ( sel == 0 ) hint = sportChoice < 0 ? "Aleatorio: un deporte distinto cada partido" : SPORT_DESC[sportChoice];
	else if ( sel == 1 ) hint = locked ? "Este deporte usa su propio mapa grande" : "Izquierda y derecha cambian el escenario";
	else if ( sel >= 2 && sel < 2 + R && rows[sel - 2] == R_RULES ) hint = RULES_DESC[st.rules];
	else if ( sel >= 2 && sel < 2 + R && rows[sel - 2] == R_MPMODE ) hint = mpMode == 0 ? "Solo tú y tu hermano, sin bots: 1 contra 1" : mpMode == 1 ? "Cada uno con su equipo de bots: 3 contra 3" : "Los dos en el mismo equipo contra 3 bots";
	float hw = u.Width( 19, hint ) + 90;
	u.Round( 60, 1004, hw, 50, 25, Col( 0.03f, 0.035f, 0.06f, 0.85f ) );
	u.Circle( 90, 1029, 13, C::White );
	u.Text( 90, 1036, 18, Col( 0.03f, 0.035f, 0.06f ), "i", CENTER, DISPLAY, false );
	u.Text( 116, 1036, 19, C::White, hint );
	static const PadButton pb[3] = { BTN_DPAD, BTN_CROSS, BTN_CIRCLE };
	static const char *pl[3] = { "Elegir", "Iniciar", "Volver" };
	u.Prompts( 1860, 1046, pb, pl, 3, 22 );
}

void Menu::DrawStory()
{
	UI &u = g_ui;
	u.RectH( 0, 0, 1920, 1080, Col( 0.015f, 0.02f, 0.04f, 0.94f ), Col( 0.015f, 0.02f, 0.04f, 0.6f ) );
	TopBar( "MODO HISTORIA" );
	int first = sel - 4 < 0 ? 0 : sel - 4;
	if ( first > STORY_COUNT - 9 ) first = STORY_COUNT - 9;
	for ( int k = 0; k < 9; k++ )
	{
		int i = first + k;
		const StoryLevel &L = STORY[i];
		bool done = g_profile.StoryDone( L.id ), unlocked = i == 0 || g_profile.StoryDone( STORY[i - 1].id ), ready = SPORT_READY[L.sport];
		float y = 180 + k * 84;
		char lab[64];
		snprintf( lab, sizeof( lab ), "%02d  %s", i + 1, L.dept );
		Tile( 96, y, 760, 70, sel == i, lab, done ? "✓" : !unlocked ? "BLOQUEADO" : nullptr, unlocked && ready, 28 );
	}
	const StoryLevel &L = STORY[sel];
	bool done = g_profile.StoryDone( L.id ), unlocked = sel == 0 || g_profile.StoryDone( STORY[sel - 1].id ), ready = SPORT_READY[L.sport];
	float px = 960, py = 180, pw = 880, ph = 770;
	Panel( px, py, pw, ph, 22 );
	u.Textf( px + 50, py + 70, 22, C::Accent, LEFT, BODY, "DEPARTAMENTO %d DE %d", sel + 1, STORY_COUNT );
	u.Text( px + 50, py + 175, 92, C::White, L.dept, LEFT, DISPLAY );
	u.Text( px + 54, py + 225, 24, C::Grey, L.desc );
	float cx = px + 50;
	const char *chips[4] = { SPORT_NAMES[L.sport], RULES_NAMES[L.rules], DIFF_NAMES[L.diff], ARENA_NAMES[L.arena] };
	for ( int k = 0; k < 4; k++ )
	{
		Chip( cx, py + 260, chips[k], Col( 1, 1, 1, 0.1f ), C::White );
		cx += u.Width( 18, chips[k] ) + 50;
	}
	u.Textf( px + 54, py + 360, 20, C::Grey, LEFT, BODY, "Duración: %d minutos", L.minutes );
	CoinIcon( px + 76, py + 450, 26 );
	u.Textf( px + 118, py + 470, 56, C::Accent, LEFT, DISPLAY, "+%d", L.reward );
	u.Text( px + 54, py + 510, 18, C::Grey, "Premio al ganar por primera vez" );
	const char *state = done ? "COMPLETADO" : !unlocked ? "BLOQUEADO · gana el nivel anterior" : !ready ? "PRÓXIMAMENTE" : "LISTO PARA JUGAR";
	Col sc = done ? C::Green : !unlocked ? C::Circle : !ready ? C::Dim : C::Cyan;
	u.Round( px + 50, py + 600, pw - 100, 80, 20, sc.Alpha( 0.15f ) );
	u.Text( px + pw / 2, py + 653, 34, sc, state, CENTER, DISPLAY );
	static const PadButton pb[2] = { BTN_CROSS, BTN_CIRCLE };
	static const char *pl[2] = { "Jugar", "Volver" };
	Footer( pb, pl, 2 );
}

void Menu::DrawRetos()
{
	UI &u = g_ui;
	u.Rect( 0, 0, 1920, 1080, Col( 0.015f, 0.02f, 0.04f, 0.88f ) );
	TopBar( "RETOS" );
	auto column = [&]( const std::vector<Challenge> &v, float x, const char *title, const char *sub )
	{
		u.Text( x, 220, 48, C::White, title, LEFT, DISPLAY );
		u.Text( x, 252, 18, C::Grey, sub );
		for ( size_t i = 0; i < v.size(); i++ )
		{
			const Challenge &c = v[i];
			float y = 290 + i * 170;
			Panel( x, y, 800, 145, 18 );
			if ( c.done ) u.Round( x, y, 800, 145, 18, Col( 0.1f, 0.45f, 0.2f, 0.25f ) );
			u.Circle( x + 60, y + 72, 34, c.done ? C::Green : Col( 1, 1, 1, 0.08f ) );
			u.Text( x + 60, y + 84, 30, c.done ? Col( 0.02f, 0.2f, 0.05f ) : C::Grey, c.done ? "✓" : "★", CENTER, BODY, false );
			u.Text( x + 120, y + 62, 26, C::White, c.text.c_str() );
			ProgressBar( x + 120, y + 90, 420, 16, (float)c.prog / ( c.n > 0 ? c.n : 1 ), c.done ? C::Green : C::Accent, c.done ? Col( 0.1f, 0.6f, 0.3f ) : C::Accent2 );
			u.Textf( x + 560, y + 105, 20, C::Grey, LEFT, BODY, "%d / %d", c.prog, c.n );
			float rw = u.Width( 30, "0000", DISPLAY );
			CoinIcon( x + 760 - rw - 24, y + 96, 16 );
			u.Textf( x + 765, y + 108, 30, C::Accent, RIGHT, DISPLAY, "%d", c.reward );
		}
	};
	column( g_profile.daily, 120, "DIARIOS", "Se renuevan cada día" );
	column( g_profile.weekly, 1000, "SEMANALES", "Se renuevan cada lunes" );
	u.Text( 120, 860, 22, C::Grey, "Racha de recompensa diaria" );
	for ( int i = 0; i < 7; i++ ) u.Circle( 160 + u.Width( 22, "Racha de recompensa diaria" ) + i * 40, 852, 14, i < g_profile.loginStreak ? C::Accent : Col( 1, 1, 1, 0.12f ) );
	static const PadButton pb[1] = { BTN_CIRCLE };
	static const char *pl[1] = { "Volver" };
	Footer( pb, pl, 1 );
}

void Menu::DrawShop( float time )
{
	UI &u = g_ui;
	u.RectH( 0, 0, 1920, 1080, Col( 0.015f, 0.02f, 0.04f, 0.95f ), Col( 0.02f, 0.03f, 0.06f, 0.85f ) );
	TopBar( "TIENDA" );
	static const char *tabs[4] = { "PERSONAJES", "SILLAS", "EFECTOS DE GOL", "ESTELAS" };
	float tx = 150;
	u.Button( BTN_L1, 110, 186, 30 );
	for ( int t = 0; t < 4; t++ )
	{
		float w = u.Width( 26, tabs[t], DISPLAY ) + 60;
		if ( t == tab ) u.RoundV( tx, 160, w, 54, 27, C::Accent, C::Accent2 );
		else u.Round( tx, 160, w, 54, 27, Col( 1, 1, 1, 0.07f ) );
		u.Text( tx + w / 2, 199, 26, t == tab ? Col( 0.1f, 0.05f, 0 ) : C::Grey, tabs[t], CENTER, DISPLAY, false );
		tx += w + 14;
	}
	u.Button( BTN_R1, tx + 30, 186, 30 );

	int n = tab == 0 ? CHARACTER_COUNT : tab == 1 ? CHAIR_COUNT : tab == 2 ? GOALFX_COUNT : TRAIL_COUNT;
	const char *selName = "", *selDesc = "";
	int selPrice = 0;
	bool selOwned = false, selEquipped = false;
	for ( int i = 0; i < n; i++ )
	{
		const char *id, *name, *desc = "";
		int price;
		bool owned, equipped;
		if ( tab == 0 ) { id = CHARACTERS[i].id; name = CHARACTERS[i].name; price = CHARACTERS[i].price; owned = g_profile.OwnsChar( id ); equipped = g_profile.character == id; desc = "Personaje con animaciones de celebración"; }
		else if ( tab == 1 ) { id = CHAIRS[i].id; name = CHAIRS[i].name; price = CHAIRS[i].price; owned = g_profile.Owns( g_profile.ownedChairs, id, price ); equipped = g_profile.chair == id; desc = CHAIRS[i].desc; }
		else if ( tab == 2 ) { id = GOALFX[i].id; name = GOALFX[i].name; price = GOALFX[i].price; owned = g_profile.Owns( g_profile.ownedFx, id, price ); equipped = g_profile.fx == id; desc = GOALFX[i].desc; }
		else { id = TRAILS[i].id; name = TRAILS[i].name; price = TRAILS[i].price; owned = g_profile.Owns( g_profile.ownedTrails, id, price ); equipped = g_profile.trail == id; desc = TRAILS[i].desc; }
		char right[48];
		if ( equipped ) snprintf( right, sizeof( right ), "EQUIPADO" );
		else if ( owned ) snprintf( right, sizeof( right ), "TUYO" );
		else { char m[24]; Money( m, sizeof( m ), price ); snprintf( right, sizeof( right ), "$ %s", m ); }
		float y = 250 + i * 92;
		Tile( 96, y, 700, 78, sel == i, name, right, true, 30 );
		if ( sel == i ) { selName = name; selDesc = desc; selPrice = price; selOwned = owned; selEquipped = equipped; }
	}
	// preview stage
	float px = 860, py = 240, pw = 980, ph = 700;
	Panel( px, py, pw, ph, 24 );
	u.RoundV( px + 14, py + 14, pw - 28, 500, 18, Col( 0.22f, 0.27f, 0.4f, 0.55f ), Col( 0.04f, 0.05f, 0.09f, 0.1f ) );
	Preview3D( previewTex, px + 14, py + 4, pw - 28, 520 );
	u.Text( px + 50, py + 590, 54, C::White, selName, LEFT, DISPLAY );
	u.Text( px + 52, py + 630, 22, C::Grey, selDesc );
	char m[24];
	Money( m, sizeof( m ), selPrice );
	if ( selEquipped ) Chip( px + pw - 50, py + 548, "✓ EQUIPADO", C::Green.Alpha( 0.2f ), C::Green, RIGHT, 22 );
	else if ( selOwned ) Chip( px + pw - 50, py + 548, "LO TIENES", Col( 1, 1, 1, 0.1f ), C::White, RIGHT, 22 );
	else
	{
		bool can = g_profile.coins >= selPrice;
		float w = u.Width( 40, m, DISPLAY ) + 100;
		u.Round( px + pw - 50 - w, py + 545, w, 70, 35, can ? Col( 1, 0.75f, 0.1f, 0.15f ) : Col( 1, 0.3f, 0.3f, 0.15f ) );
		CoinIcon( px + pw - 50 - w + 38, py + 580, 20 );
		u.Text( px + pw - 74, py + 596, 40, can ? C::Accent : C::Circle, m, RIGHT, DISPLAY );
	}
	(void)time;
	static const PadButton pb[3] = { BTN_L1, BTN_CROSS, BTN_CIRCLE };
	const char *pl[3] = { "Categoría", selOwned ? "Equipar" : "Comprar", "Volver" };
	Footer( pb, pl, 3 );
}

void Menu::DrawProfile()
{
	UI &u = g_ui;
	u.Rect( 0, 0, 1920, 1080, Col( 0.015f, 0.02f, 0.04f, 0.9f ) );
	TopBar( "PERFIL" );
	const Stats &s = g_profile.stats;
	Panel( 96, 170, 820, 780, 22 );
	u.Text( 140, 270, 76, C::White, g_profile.userName.c_str(), LEFT, DISPLAY );
	int li = g_profile.LeagueIndex();
	u.Circle( 182, 360, 44, C::Cyan.Alpha( 0.2f ) );
	u.Circle( 182, 360, 34, C::Cyan );
	u.Text( 182, 374, 34, Col( 0.02f, 0.1f, 0.15f ), "★", CENTER, BODY, false );
	u.Textf( 250, 352, 34, C::White, LEFT, DISPLAY, "LIGA %s", LEAGUES[li].name );
	if ( li + 1 < LEAGUE_COUNT )
	{
		float t = (float)( g_profile.lp - LEAGUES[li].min ) / ( LEAGUES[li + 1].min - LEAGUES[li].min );
		ProgressBar( 250, 370, 620, 14, t, C::Cyan, Col( 0.2f, 0.5f, 1.0f ) );
		u.Textf( 870, 408, 16, C::Grey, RIGHT, BODY, "%d LP · siguiente: %s (%d)", g_profile.lp, LEAGUES[li + 1].name, LEAGUES[li + 1].min );
	}
	const char *names[] = { "PARTIDOS", "VICTORIAS", "EMPATES", "DERROTAS", "GOLES", "PASES", "ROBOS", "TUMBADOS", "TIROS ESP.", "TORNEOS" };
	int vals[] = { s.matches, s.wins, s.ties, s.losses, s.goals, s.passes, s.steals, s.knocks, s.specials, s.tours };
	for ( int i = 0; i < 10; i++ )
	{
		float x = 140 + ( i % 5 ) * 150, y = 460 + ( i / 5 ) * 150;
		u.Round( x, y, 136, 130, 14, Col( 1, 1, 1, 0.05f ) );
		u.Textf( x + 68, y + 72, 46, C::White, CENTER, DISPLAY, "%d", vals[i] );
		u.Text( x + 68, y + 108, 13, C::Grey, names[i], CENTER );
	}
	u.Text( 140, 800, 18, C::Accent, "VICTORIAS POR DEPORTE" );
	float cx = 140;
	for ( int i = 0; i < SPORT_COUNT; i++ )
	{
		if ( !SPORT_READY[i] ) continue;
		char b[48];
		snprintf( b, sizeof( b ), "%s  %d", SPORT_NAMES[i], s.sportWins[i] );
		float w = u.Width( 16, b ) + 30;
		if ( cx + w > 880 ) break;
		Chip( cx, 820 + ( cx > 2000 ? 40 : 0 ), b, Col( 1, 1, 1, 0.08f ), C::White, LEFT, 16 );
		cx += w + 10;
	}

	Panel( 960, 170, 860, 780, 22 );
	u.Textf( 1000, 240, 42, C::White, LEFT, DISPLAY, "LOGROS  %d/%d", (int)g_profile.achieved.size(), ACHIEVEMENT_COUNT );
	for ( int k = 0; k < 8 && scroll + k < ACHIEVEMENT_COUNT; k++ )
	{
		const Achievement &a = ACHIEVEMENTS[scroll + k];
		bool got = false;
		for ( auto &x : g_profile.achieved ) if ( x == a.id ) got = true;
		float y = 270 + k * 82;
		u.Round( 1000, y, 780, 72, 14, got ? Col( 1, 0.75f, 0.1f, 0.12f ) : Col( 1, 1, 1, 0.04f ) );
		u.Circle( 1040, y + 36, 22, got ? C::Accent : Col( 1, 1, 1, 0.1f ) );
		u.Text( 1040, y + 46, 22, got ? Col( 0.3f, 0.15f, 0 ) : C::Dim, "★", CENTER, BODY, false );
		u.Text( 1080, y + 34, 22, got ? C::White : C::Grey, a.name );
		u.Text( 1080, y + 60, 15, C::Dim, a.desc );
		u.Textf( 1760, y + 46, 24, got ? C::Accent : C::Dim, RIGHT, DISPLAY, "+%d", a.reward );
	}
	static const PadButton pb[2] = { BTN_DPAD, BTN_CIRCLE };
	static const char *pl[2] = { "Ver logros", "Volver" };
	Footer( pb, pl, 2 );
}

static void Toggle( float x, float y, bool on )
{
	g_ui.Round( x, y, 88, 44, 22, on ? C::Green.Alpha( 0.85f ) : Col( 1, 1, 1, 0.15f ) );
	g_ui.Circle( on ? x + 66 : x + 22, y + 22, 18, C::White );
}

void Menu::DrawSettings( bool inMatch )
{
	UI &u = g_ui;
	u.Rect( 0, 0, 1920, 1080, Col( 0.015f, 0.02f, 0.04f, inMatch ? 0.8f : 0.88f ) );
	TopBar( "AJUSTES" );
	const Settings &st = g_profile.settings;
	const char *labels[6] = { "VIBRACIÓN DEL CONTROL", "INVERTIR CÁMARA HORIZONTAL", "INVERTIR CÁMARA VERTICAL", "VELOCIDAD DE CÁMARA", "EVENTOS DE OFICINA", "NOMBRES SOBRE LOS JUGADORES" };
	const char *descs[6] = { "El control vibra con los goles, tiros y choques", "Mover el joystick derecho al revés (izquierda/derecha)",
							 "Mover el joystick derecho al revés (arriba/abajo)", "Qué tan rápido gira la cámara", "Apagones, café derramado, viento y más durante el partido",
							 "Muestra el nombre de cada jugador encima de su silla" };
	bool vals[6] = { st.vibration, st.invertX, st.invertY, false, st.events, st.names };
	for ( int i = 0; i < 6; i++ )
	{
		float y = 200 + i * 104;
		bool s = sel == i;
		u.Round( 300, y, 1320, 90, 18, s ? Col( 1, 0.75f, 0.15f, 0.14f ) : Col( 0.04f, 0.05f, 0.08f, 0.8f ) );
		if ( s ) u.RoundFrame( 300, y, 1320, 90, 18, 2, C::Accent.Alpha( 0.8f ) );
		u.Text( 340, y + 46, 30, C::White, labels[i], LEFT, DISPLAY );
		u.Text( 340, y + 74, 16, C::Grey, descs[i] );
		if ( i == 3 )
			for ( int k = 0; k < 5; k++ ) u.Round( 1370 + k * 44, y + 30, 36, 30, 8, k < st.camSpeed ? C::Accent : Col( 1, 1, 1, 0.12f ) );
		else Toggle( 1490, y + 23, vals[i] );
	}
	static const PadButton pb[2] = { BTN_DPAD, BTN_CIRCLE };
	static const char *pl[2] = { "Cambiar", "Guardar y volver" };
	Footer( pb, pl, 2 );
}

static void ControlsList( float x, float y, float rowH, float size )
{
	UI &u = g_ui;
	struct { PadButton b; const char *a; } rows[] = {
		{ BTN_LSTICK, "Mover tu silla" }, { BTN_RSTICK, "Cámara" },
		{ BTN_SQUARE, "Tirar · lanzar · empujón (mantén: tiro especial)" }, { BTN_CROSS, "Pasar · colocar" },
		{ BTN_TRIANGLE, "Globo · pase alto" }, { BTN_R2, "Impulso" }, { BTN_L2, "Turbo" }, { BTN_R1, "Imán" },
		{ BTN_L1, "Caos" }, { BTN_CIRCLE, "Cambiar de jugador" }, { BTN_OPTIONS, "Pausa" },
		{ BTN_DPAD, "Bandera: elegir trampa  ·  triángulo: usarla" } };
	for ( int i = 0; i < 12; i++ )
	{
		float yy = y + i * rowH;
		u.Button( rows[i].b, x + 60, yy, size );
		u.Text( x + 60 + u.ButtonWidth( BTN_OPTIONS, size ) / 2 + 24, yy + size * 0.32f, size * 0.78f, C::White, rows[i].a );
	}
}

void Menu::DrawControls()
{
	UI &u = g_ui;
	u.Rect( 0, 0, 1920, 1080, Col( 0.015f, 0.02f, 0.04f, 0.88f ) );
	TopBar( "CONTROLES" );
	Panel( 460, 170, 1000, 780, 22 );
	ControlsList( 520, 240, 58, 34 );
	static const PadButton pb[1] = { BTN_CIRCLE };
	static const char *pl[1] = { "Volver" };
	Footer( pb, pl, 1 );
}

void Menu::DrawPause()
{
	UI &u = g_ui;
	u.Rect( 0, 0, 1920, 1080, Col( 0.01f, 0.012f, 0.025f, 0.6f ) );
	u.RectH( 0, 0, 760, 1080, Col( 0.02f, 0.025f, 0.05f, 0.95f ), Col( 0.02f, 0.025f, 0.05f, 0.75f ) );
	u.Rect( 760, 0, 3, 1080, C::Accent.Alpha( 0.6f ) );
	u.Text( 100, 190, 110, C::White, "PAUSA", LEFT, DISPLAY );
	if ( pauseGame )
	{
		const Game &g = *pauseGame;
		u.Round( 100, 230, 560, 70, 16, Col( 1, 1, 1, 0.06f ) );
		u.Round( 100, 230, 150, 70, 16, Col( 0.85f, 0.15f, 0.12f, 0.9f ) );
		u.Round( 510, 230, 150, 70, 16, Col( 0.15f, 0.35f, 0.95f, 0.9f ) );
		u.Textf( 175, 283, 40, C::White, CENTER, DISPLAY, "%d", g.score[0] );
		u.Textf( 585, 283, 40, C::White, CENTER, DISPLAY, "%d", g.score[1] );
		int s = (int)ceilf( g.clock );
		if ( g.cfg.rules == RULES_POINTS ) u.Textf( 380, 280, 30, C::White, CENTER, DISPLAY, "A %d", g.Target() );
		else u.Textf( 380, 280, 36, C::White, CENTER, DISPLAY, "%d:%02d", s / 60, s % 60 );
		u.Textf( 100, 335, 18, C::Grey, LEFT, BODY, "%s · %s · %s", SPORT_NAMES[g.cfg.sport], RULES_NAMES[g.cfg.rules], ARENA_NAMES[g.cfg.arena < 0 ? 0 : g.cfg.arena] );
	}
	static const char *items[5] = { "CONTINUAR", "REINICIAR PARTIDO", "AJUSTES", "CONTROLES", "SALIR AL MENÚ" };
	for ( int i = 0; i < 5; i++ ) Tile( 100, 400 + i * 86, 560, 70, sel == i, items[i], nullptr, true, 32 );
	Panel( 900, 170, 900, 760, 22 );
	u.Text( 950, 240, 40, C::White, "CONTROLES", LEFT, DISPLAY );
	ControlsList( 960, 300, 56, 30 );
	static const PadButton pb[2] = { BTN_CROSS, BTN_OPTIONS };
	static const char *pl[2] = { "Seleccionar", "Continuar" };
	Footer( pb, pl, 2 );
}

void Menu::DrawConfirm()
{
	UI &u = g_ui;
	u.Rect( 0, 0, 1920, 1080, Col( 0, 0, 0, 0.5f ) );
	Panel( 560, 380, 800, 320, 24 );
	u.Text( 960, 480, 48, C::White, "¿SALIR DEL PARTIDO?", CENTER, DISPLAY );
	u.Text( 960, 520, 20, C::Grey, "No se guardan billetes ni estadísticas de este partido", CENTER );
	const char *opts[2] = { "SALIR", "SEGUIR JUGANDO" };
	for ( int k = 0; k < 2; k++ )
	{
		float x = 620 + k * 350, y = 580, w = 330, h = 74;
		if ( sel == k ) u.RoundV( x, y, w, h, 37, C::Accent, C::Accent2 ); else u.Round( x, y, w, h, 37, Col( 1, 1, 1, 0.08f ) );
		u.Text( x + w / 2, y + 50, 30, sel == k ? Col( 0.1f, 0.05f, 0 ) : C::White, opts[k], CENTER, DISPLAY, false );
	}
}

void Menu::DrawResults()
{
	UI &u = g_ui;
	u.Rect( 0, 0, 1920, 1080, Col( 0.01f, 0.012f, 0.025f, 0.72f ) );
	bool win = res.winner == res.myTeam, tie = res.winner < 0;
	const char *title = win ? "VICTORIA" : tie ? "EMPATE" : "DERROTA";
	Col tc = win ? C::Accent : tie ? C::Grey : C::Circle;
	float e = Clampf( anim / 0.5f, 0, 1 );
	u.RectH( 960 - 900 * e, 100, 900 * e, 160, tc.Alpha( 0.0f ), tc.Alpha( 0.22f ) );
	u.RectH( 960, 100, 900 * e, 160, tc.Alpha( 0.22f ), tc.Alpha( 0.0f ) );
	u.Rect( 960 - 700 * e, 258, 1400 * e, 4, tc.Alpha( 0.8f ) );
	u.Text( 960, 230, 170, C::White, title, CENTER, DISPLAY );
	// score line
	float sy = 290;
	u.Round( 610, sy, 700, 96, 20, Col( 0, 0, 0, 0.5f ) );
	u.Round( 610, sy, 240, 96, 20, Col( 0.85f, 0.15f, 0.12f, 0.95f ) );
	u.Round( 1070, sy, 240, 96, 20, Col( 0.15f, 0.35f, 0.95f, 0.95f ) );
	u.Text( 730, sy + 62, 30, C::White, "ROJO", CENTER, DISPLAY );
	u.Text( 1190, sy + 62, 30, C::White, "AZUL", CENTER, DISPLAY );
	u.Textf( 960, sy + 74, 64, C::White, CENTER, DISPLAY, "%d - %d", res.score[0], res.score[1] );
	u.Textf( 960, sy + 130, 20, C::Grey, CENTER, BODY, "%s%s · Jugaste en el equipo %s", SPORT_NAMES[res.sport], res.golden ? " · gol de oro" : "", res.myTeam == 0 ? "rojo" : "azul" );

	// your match
	Panel( 120, 470, 540, 450, 22 );
	u.Text( 160, 535, 36, C::White, "TU PARTIDO", LEFT, DISPLAY );
	const char *names[] = { "Goles", "Pases", "Robos", "Rivales tumbados", "Tiros especiales" };
	int vals[] = { res.me.goals, res.me.passes, res.me.steals, res.me.knocks, res.me.specials };
	for ( int i = 0; i < 5; i++ )
	{
		float y = 590 + i * 60;
		u.Text( 160, y, 22, C::Grey, names[i] );
		u.Textf( 620, y + 2, 30, C::White, RIGHT, DISPLAY, "%d", vals[i] );
		ProgressBar( 160, y + 14, 460, 6, vals[i] / 5.0f, C::Cyan, Col( 0.2f, 0.5f, 1.0f ) );
	}
	// MVP
	Panel( 700, 470, 520, 450, 22 );
	u.Text( 960, 535, 36, C::Accent, "JUGADOR DEL PARTIDO", CENTER, DISPLAY );
	u.Circle( 960, 660, 80, C::Accent.Alpha( 0.15f ) );
	u.Circle( 960, 660, 62, C::Accent );
	u.Text( 960, 686, 64, Col( 0.35f, 0.2f, 0 ), "★", CENTER, BODY, false );
	u.Text( 960, 800, 46, C::White, res.mvp, CENTER, DISPLAY );
	u.Textf( 960, 840, 20, C::Grey, CENTER, BODY, res.mvpIsMe ? "¡Eres tú! · %d goles" : "%d goles", res.mvpGoals );
	if ( tour.on )
	{
		u.Textf( 960, 880, 18, C::Cyan, CENTER, BODY, "Torneo · partido %d de 3 · puntos: tú %d · rival %d", tour.round + 1, tour.pts[0], tour.pts[1] );
	}
	// rewards
	Panel( 1260, 470, 540, 450, 22 );
	u.Text( 1300, 535, 36, C::White, "RECOMPENSAS", LEFT, DISPLAY );
	char m[32];
	Money( m, sizeof( m ), res.reward.coins + res.storyReward );
	CoinIcon( 1326, 600, 26 );
	u.Textf( 1366, 622, 60, C::Accent, LEFT, DISPLAY, "+%s", m );
	float y = 680;
	u.Textf( 1300, y, 18, C::Grey, LEFT, BODY, "Resultado +%d · Juego +%d", res.reward.base, res.reward.bonus );
	y += 34;
	if ( res.storyReward ) { u.Textf( 1300, y, 18, C::Green, LEFT, BODY, "Nivel de historia superado +%d", res.storyReward ); y += 30; }
	if ( res.reward.promoted >= 0 ) { u.Textf( 1300, y, 20, C::Cyan, LEFT, BODY, "¡Ascendiste a %s!", LEAGUES[res.reward.promoted].name ); y += 32; }
	if ( res.reward.demoted >= 0 ) { u.Textf( 1300, y, 18, C::Circle, LEFT, BODY, "Bajaste a %s", LEAGUES[res.reward.demoted].name ); y += 30; }
	for ( auto &a : res.reward.unlocked ) { if ( y > 880 ) break; u.Textf( 1300, y, 18, C::Accent, LEFT, BODY, "★ Logro: %s", a.c_str() ); y += 28; }
	for ( auto &c : res.reward.challenges ) { if ( y > 880 ) break; u.Textf( 1300, y, 18, C::Triangle, LEFT, BODY, "✓ Reto: %s", c.c_str() ); y += 28; }
	u.Textf( 1760, 900, 16, C::Dim, RIGHT, BODY, "Liga %s · %d LP", LEAGUES[res.reward.league].name, res.reward.lp );

	if ( res.tourFinished )
	{
		u.Text( 960, 990, 44, res.tourWon ? C::Accent : C::Grey, res.tourWon ? "¡CAMPEÓN DE LA OFICINA!" : "TORNEO TERMINADO", CENTER, DISPLAY );
		static const PadButton pb[1] = { BTN_CROSS };
		static const char *pl[1] = { "Menú" };
		Footer( pb, pl, 1 );
	}
	else
	{
		static const PadButton pb[2] = { BTN_CROSS, BTN_CIRCLE };
		const char *pl[2] = { tour.on ? "Siguiente partido" : ( storyLevel >= 0 && win ? "Siguiente nivel" : "Revancha" ), tour.on ? "Salir del torneo" : "Menú" };
		Footer( pb, pl, 2 );
	}
}

// ---------------------------------------------------------------- HUD
static bool Project( const Mat4 &vp, const Vec3 &p, float &sx, float &sy )
{
	const float *m = vp.m;
	float x = m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12];
	float y = m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13];
	float w = m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15];
	if ( w < 0.1f ) return false;
	sx = ( x / w * 0.5f + 0.5f ) * 1920;
	sy = ( 0.5f - y / w * 0.5f ) * 1080;
	return true;
}

// ---------------------------------------------------------------- Bandera en la playa: HUD for one or two players
// little drawings of each trap, centred at (x, y), about 2*r wide
static void TrapIcon( int type, float x, float y, float r, float a )
{
	UI &u = g_ui;
	Col dark( 0.12f, 0.12f, 0.12f, a );
	switch ( type )
	{
	case TR_MINA:
		u.Circle( x, y + r * 0.15f, r * 0.75f, Col( 0.3f, 0.33f, 0.26f, a ) );
		u.Rect( x - r * 0.75f, y + r * 0.1f, r * 1.5f, r * 0.12f, dark );
		u.Circle( x, y - r * 0.35f, r * 0.2f, Col( 1, 0.15f, 0.1f, a ) );
		break;
	case TR_FLECHA:
		u.Poly( x - r * 0.85f, y + r * 0.55f, x - r * 0.75f, y + r * 0.65f, x + r * 0.45f, y - r * 0.4f, x + r * 0.35f, y - r * 0.5f, Col( 0.75f, 0.55f, 0.3f, a ) );
		u.Poly( x + r * 0.85f, y - r * 0.85f, x + r * 0.55f, y - r * 0.05f, x + r * 0.15f, y - r * 0.35f, x + r * 0.15f, y - r * 0.35f, Col( 0.5f, 0.9f, 1.0f, a ) );
		u.Poly( x - r * 0.85f, y + r * 0.55f, x - r * 0.95f, y + r * 0.25f, x - r * 0.65f, y + r * 0.35f, x - r * 0.65f, y + r * 0.35f, Col( 0.9f, 0.9f, 0.9f, a ) );
		break;
	case TR_BANANA:
		u.Circle( x, y, r * 0.22f, Col( 0.98f, 0.82f, 0.2f, a ) );
		for ( int k = 0; k < 4; k++ )
		{
			float an = k * 1.5708f + 0.4f, c = cosf( an ), s = sinf( an );
			u.Poly( x + c * r * 0.15f - s * r * 0.15f, y + s * r * 0.15f + c * r * 0.15f, x + c * r * 0.85f, y + s * r * 0.85f,
					x + c * r * 0.15f + s * r * 0.15f, y + s * r * 0.15f - c * r * 0.15f, x, y, Col( 0.98f, 0.82f, 0.2f, a ) );
		}
		break;
	case TR_PEGAMENTO:
		u.Circle( x - r * 0.25f, y + r * 0.1f, r * 0.5f, Col( 0.85f, 0.6f, 0.08f, a ) );
		u.Circle( x + r * 0.35f, y + r * 0.2f, r * 0.4f, Col( 0.85f, 0.6f, 0.08f, a ) );
		u.Circle( x + r * 0.1f, y - r * 0.3f, r * 0.35f, Col( 0.85f, 0.6f, 0.08f, a ) );
		u.Circle( x - r * 0.3f, y - r * 0.05f, r * 0.14f, Col( 1, 0.95f, 0.7f, a ) );
		break;
	case TR_RED:
		for ( int k = -2; k <= 2; k++ )
		{
			u.Rect( x + k * r * 0.35f - 1.5f, y - r * 0.8f, 3, r * 1.6f, Col( 0.85f, 0.78f, 0.6f, a ) );
			u.Rect( x - r * 0.8f, y + k * r * 0.35f - 1.5f, r * 1.6f, 3, Col( 0.85f, 0.78f, 0.6f, a ) );
		}
		break;
	case TR_RESORTE:
		for ( int k = 0; k < 4; k++ )
		{
			float y0 = y + r * 0.7f - k * r * 0.4f, y1 = y0 - r * 0.2f, y2 = y0 - r * 0.4f;
			u.Poly( x - r * 0.6f, y0, x + r * 0.6f, y1 - 2, x + r * 0.6f, y1 + 3, x - r * 0.6f, y0 + 5, Col( 0.8f, 0.82f, 0.88f, a ) );
			u.Poly( x + r * 0.6f, y1, x - r * 0.6f, y2 - 2, x - r * 0.6f, y2 + 3, x + r * 0.6f, y1 + 5, Col( 0.65f, 0.68f, 0.75f, a ) );
		}
		break;
	case TR_BARRICADA:
		for ( int k = 0; k < 3; k++ ) u.Round( x - r * 0.85f + k * r * 0.58f, y + r * 0.15f, r * 0.55f, r * 0.45f, r * 0.15f, Col( 0.82f, 0.7f, 0.48f, a ) );
		for ( int k = 0; k < 2; k++ ) u.Round( x - r * 0.56f + k * r * 0.58f, y - r * 0.35f, r * 0.55f, r * 0.45f, r * 0.15f, Col( 0.75f, 0.63f, 0.42f, a ) );
		break;
	case TR_CANGREJO:
		u.Circle( x, y + r * 0.15f, r * 0.5f, Col( 0.92f, 0.3f, 0.12f, a ) );
		u.Circle( x - r * 0.65f, y - r * 0.35f, r * 0.24f, Col( 0.92f, 0.3f, 0.12f, a ) );
		u.Circle( x + r * 0.65f, y - r * 0.35f, r * 0.24f, Col( 0.92f, 0.3f, 0.12f, a ) );
		u.Circle( x - r * 0.18f, y - r * 0.2f, r * 0.09f, Col( 0, 0, 0, a ) );
		u.Circle( x + r * 0.18f, y - r * 0.2f, r * 0.09f, Col( 0, 0, 0, a ) );
		break;
	}
}

// the beach seen from above: walls, lagoon, bases, chests, flags and chairs
static void MiniMap( const Game &g, float x0, float y0, float w )
{
	UI &u = g_ui;
	const float k = w / 60.0f, h = 40.0f * k;
	auto P = [&]( float wx, float wz, float &sx, float &sy ) { sx = x0 + ( wx + 30 ) * k; sy = y0 + ( wz + 20 ) * k; };
	u.Shadow( x0, y0, w, h, 12, 0.5f );
	u.Round( x0 - 4, y0 - 4, w + 8, h + 8, 10, Col( 0.03f, 0.04f, 0.07f, 0.85f ) );
	u.Rect( x0, y0, w, h, Col( 0.86f, 0.77f, 0.58f, 0.92f ) );
	u.Rect( x0, y0, w, ( 20 + Playa::SHORE_Z ) * k, Col( 0.2f, 0.7f, 0.78f, 0.95f ) );
	float sx, sy;
	P( Playa::LAG_X, Playa::LAG_Z, sx, sy );
	for ( int i = -3; i <= 3; i++ ) u.Circle( sx + i * Playa::LAG_A * k * 0.26f, sy, Playa::LAG_B * k * ( 1.0f - fabsf( (float)i ) * 0.12f ), Col( 0.25f, 0.72f, 0.82f, 0.95f ) );
	for ( int t = 0; t < 2; t++ )
	{
		Vec3 b = Game::BaseOf( t );
		P( b.x, b.z, sx, sy );
		u.Circle( sx, sy, Playa::BASE_R * k, ( t ? Col( 0.2f, 0.4f, 1.0f ) : Col( 0.95f, 0.2f, 0.15f ) ).Alpha( 0.35f ) );
	}
	for ( const PlayaPiece &pc : Playa::Pieces() )
	{
		Col c = pc.kind == PK_PALM ? Col( 0.15f, 0.5f, 0.2f ) : pc.kind == PK_ROCK || pc.kind == PK_ROCK_S ? Col( 0.45f, 0.45f, 0.48f ) : pc.kind == PK_SANDBAG ? Col( 0.6f, 0.5f, 0.32f ) : Col( 0.35f, 0.22f, 0.12f );
		if ( pc.wid <= 0 ) { P( pc.x, pc.z, sx, sy ); u.Circle( sx, sy, fmaxf( pc.len * 0.5f * k, 1.5f ), c ); continue; }
		float ca = cosf( pc.ang ), sa = sinf( pc.ang ), hx = pc.len * 0.5f, hz = fmaxf( pc.wid * 0.5f, 0.25f );
		float px[4], py[4];
		static const float SX[4] = { -1, 1, 1, -1 }, SZ[4] = { -1, -1, 1, 1 };
		for ( int q = 0; q < 4; q++ ) P( pc.x + SX[q] * hx * ca - SZ[q] * hz * sa, pc.z + SX[q] * hx * sa + SZ[q] * hz * ca, px[q], py[q] );
		u.Poly( px[0], py[0], px[1], py[1], px[2], py[2], px[3], py[3], c );
	}
	for ( int i = 0; i < Playa::CHESTS; i++ )
		if ( g.chests[i].ready ) { P( g.chests[i].pos.x, g.chests[i].pos.z, sx, sy ); u.Circle( sx, sy, 4.5f, Col( 1.0f, 0.82f, 0.2f ) ); }
	for ( int t = 0; t < 2; t++ )
	{
		Vec3 f = g.flagCarrier[t] >= 0 ? g.p[g.flagCarrier[t]].pos : g.flagPos[t];
		P( f.x, f.z, sx, sy );
		Col tc = t ? Col( 0.25f, 0.5f, 1.0f ) : Col( 1.0f, 0.25f, 0.2f );
		u.Rect( sx - 1, sy - 13, 2.5f, 14, C::White );
		u.Poly( sx + 1, sy - 13, sx + 11, sy - 9, sx + 1, sy - 5, sx + 1, sy - 5, tc );
	}
	for ( int i = 0; i < PLAYER_COUNT; i++ )
	{
		const Player &pl = g.p[i];
		if ( !pl.active ) continue;
		P( pl.pos.x, pl.pos.z, sx, sy );
		bool me = i == g.human, me2 = i == g.human2;
		if ( me || me2 ) u.Circle( sx, sy, 8, me ? C::Accent : C::Cyan );
		u.Circle( sx, sy, 5, pl.team ? Col( 0.25f, 0.5f, 1.0f ) : Col( 1.0f, 0.25f, 0.2f ) );
	}
}

// one player's corner: trap bar, what happens to them, what to do now
static void FlagPlayerPanel( const Game &g, int who, int team, float x0, float w, bool compact, const char *tag, const Col &tagCol, float time )
{
	UI &u = g_ui;
	static const Col TC[2] = { Col( 0.9f, 0.16f, 0.13f ), Col( 0.16f, 0.4f, 1.0f ) };
	const Player &me = g.p[who];
	float cx = x0 + w / 2;
	// trap bar
	float slot = compact ? 78.0f : 96.0f, gap = compact ? 6.0f : 10.0f;
	float barW = TR_COUNT * slot + ( TR_COUNT - 1 ) * gap;
	// split screen: J1's bar hugs the left edge, J2's the right one (the map sits in the middle)
	float bx = compact ? ( x0 < 1 ? 30.0f : 1920.0f - 30.0f - barW ) : cx - barW / 2, by = 1080 - slot - ( compact ? 34 : 40 );
	u.Shadow( bx - 14, by - 58, barW + 28, slot + 72, 14, 0.45f );
	u.Round( bx - 14, by - 58, barW + 28, slot + 72, 18, Col( 0.03f, 0.04f, 0.07f, 0.78f ) );
	u.Text( bx, by - 22, compact ? 22 : 26, tagCol, tag, LEFT, DISPLAY );
	float tw = u.Width( compact ? 22 : 26, tag, DISPLAY );
	int sel = me.trapSel;
	float promptsW = u.Width( 16, "USAR" ) + u.Width( 16, "ELEGIR" ) + 130;
	float room = bx + barW - promptsW - ( bx + tw + 18 );
	if ( me.traps[sel] > 0 )
	{
		float nameW = u.Text( bx + tw + 18, by - 22, compact ? 20 : 24, C::White, TRAP_NAMES[sel], LEFT, DISPLAY );
		if ( !compact && u.Width( 16, TRAP_HINTS[sel] ) < room - nameW - 20 ) u.Text( bx + tw + 30 + nameW, by - 22, 16, C::Grey, TRAP_HINTS[sel] );
	}
	else
	{
		const char *msg = compact ? "Busca un cofre dorado" : "Pasa por un cofre dorado para conseguir trampas";
		u.Text( bx + tw + 18, by - 22, compact ? 16 : 18, C::Grey, msg );
	}
	float px = bx + barW;
	px -= u.Button( BTN_TRIANGLE, px - 14, by - 30, 24 ) * 0.5f + 14;
	u.Text( px - 14, by - 22, 16, C::White, "USAR", RIGHT );
	px -= u.Width( 16, "USAR" ) + 30;
	u.Button( BTN_DPAD, px - 14, by - 30, 24 );
	u.Text( px - 34, by - 22, 16, C::White, "ELEGIR", RIGHT );
	for ( int k = 0; k < TR_COUNT; k++ )
	{
		float x = bx + k * ( slot + gap );
		bool has = me.traps[k] > 0, on = k == sel && has;
		u.Round( x, by, slot, slot, 14, on ? Col( 0.25f, 0.2f, 0.06f, 0.95f ) : Col( 0.1f, 0.11f, 0.16f, 0.9f ) );
		if ( on ) u.RoundFrame( x, by, slot, slot, 14, 4, C::Accent.Alpha( 0.75f + 0.25f * sinf( time * 6 ) ) );
		TrapIcon( k, x + slot / 2, by + slot / 2 - 4, slot * 0.3f, has ? 1.0f : 0.22f );
		if ( has )
		{
			u.Circle( x + slot - 14, by + slot - 14, 13, on ? C::Accent : Col( 0.9f, 0.9f, 0.95f ) );
			u.Textf( x + slot - 14, by + slot - 8, 16, Col( 0.05f, 0.05f, 0.08f ), CENTER, DISPLAY, "%d", me.traps[k] );
		}
	}
	// stability and the four skills, just above the bar
	float sy = by - 86;
	ProgressBar( bx, sy, compact ? 240 : 320, 12, me.stab / MAX_STAB, me.fallen ? C::Circle : C::Green, me.fallen ? Col( 0.6f, 0.1f, 0.1f ) : Col( 0.1f, 0.6f, 0.3f ) );
	const float cds[4] = { me.boostCd, me.cd[SK_TURBO], me.cd[SK_MAGNET], me.cd[SK_CHAOS] };
	const PadButton bs[4] = { BTN_R2, BTN_L2, BTN_R1, BTN_L1 };
	for ( int k = 0; k < 4; k++ )
	{
		float x = bx + ( compact ? 280 : 370 ) + k * 58, y = sy + 6;
		bool ready = cds[k] <= 0;
		u.Circle( x, y, 22, ready ? C::Accent.Alpha( 0.9f ) : Col( 0.1f, 0.11f, 0.16f, 0.9f ) );
		if ( ready ) u.Button( bs[k], x, y, 22 ); else u.Textf( x, y + 7, 18, C::White, CENTER, DISPLAY, "%d", (int)ceilf( cds[k] ) );
	}
	// what the traps are doing to me
	char st[96] = "";
	Col sc = C::Cyan;
	if ( me.blastT > 0 ) { snprintf( st, sizeof( st ), "¡BOOM! DE VUELTA A LA BASE" ); sc = Col( 1, 0.5f, 0.15f ); }
	else if ( me.frozenT > 0 ) snprintf( st, sizeof( st ), "¡CONGELADO!  %.1f", me.frozenT );
	else if ( me.netT > 0 ) { snprintf( st, sizeof( st ), "¡ATRAPADO EN LA RED! SACUDE EL STICK" ); sc = Col( 0.95f, 0.85f, 0.6f ); }
	else if ( me.airT > 0 ) { snprintf( st, sizeof( st ), "¡VOLANDO!" ); sc = C::Accent; }
	else if ( me.spinT > 0 ) { snprintf( st, sizeof( st ), "¡RESBALASTE!" ); sc = Col( 1, 0.9f, 0.3f ); }
	else if ( me.fallen ) { snprintf( st, sizeof( st ), "¡TE TUMBARON!" ); sc = C::Circle; }
	else if ( me.slowT > 0 ) { snprintf( st, sizeof( st ), "PEGADO: MITAD DE VELOCIDAD" ); sc = Col( 1, 0.7f, 0.2f ); }
	if ( st[0] ) u.Text( cx, 700, compact ? 40 : 52, sc, st, CENTER, DISPLAY );
	// what to do now
	char ob[96] = "";
	Col oc = C::White;
	if ( g.flagCarrier[1 - team] == who ) { snprintf( ob, sizeof( ob ), "¡LLEVA LA BANDERA A TU BASE!" ); oc = C::Accent; }
	else if ( g.flagCarrier[team] >= 0 ) { snprintf( ob, sizeof( ob ), "¡TE ROBARON LA BANDERA! DERRIBA AL LADRÓN" ); oc = C::Circle; }
	else if ( !g.flagHome[team] ) snprintf( ob, sizeof( ob ), "TU BANDERA ESTÁ EN EL SUELO: TÓCALA" );
	else snprintf( ob, sizeof( ob ), "ROBA LA BANDERA %s", team ? "ROJA" : "AZUL" );
	Chip( cx, compact ? 112 : 136, ob, Col( 0.03f, 0.04f, 0.07f, 0.8f ), oc, CENTER, compact ? 15 : 17 );
	(void)TC;
}

static void DrawFlagHud( const Game &g, const Mat4 &vp1, const Mat4 *vp2, const char *const *names, float time )
{
	UI &u = g_ui;
	static const Col TC[2] = { Col( 0.9f, 0.16f, 0.13f ), Col( 0.16f, 0.4f, 1.0f ) };
	static const Col TC2[2] = { Col( 0.6f, 0.06f, 0.06f ), Col( 0.06f, 0.18f, 0.6f ) };
	bool split = vp2 != nullptr && g.human >= 0 && g.human2 >= 0;
	int nv = split ? 2 : 1;
	// name tags in each view
	if ( g_profile.settings.names )
		for ( int v = 0; v < nv; v++ )
		{
			const Mat4 &vp = v == 0 ? vp1 : *vp2;
			float vx = split ? v * 960.0f : 0, vw = split ? 960.0f : 1920.0f;
			for ( int i = 0; i < PLAYER_COUNT; i++ )
			{
				const Player &pl = g.p[i];
				if ( !pl.active ) continue;
				float sx, sy;
				if ( !Project( vp, pl.pos + Vec3( 0, 1.95f, 0 ), sx, sy ) ) continue;
				sx = vx + sx * ( vw / 1920.0f );
				if ( sx < vx + 30 || sx > vx + vw - 30 || sy < 0 || sy > 1080 ) continue;
				bool me = i == g.human, me2 = i == g.human2;
				if ( split && ( ( v == 0 && me ) || ( v == 1 && me2 ) ) ) continue;   // your own chair: the ring under it is enough
				const char *n = me ? ( g.human2 >= 0 ? "J1" : "TÚ" ) : me2 ? "J2" : names[i];
				float w = u.Width( 15, n ) + 26;
				u.Round( sx - w / 2, sy - 26, w, 30, 15, Col( 0.03f, 0.04f, 0.07f, 0.75f ) );
				u.Round( sx - w / 2, sy - 26, 8, 30, 4, TC[pl.team] );
				u.Text( sx + 3, sy - 5, 15, me ? C::Accent : me2 ? C::Cyan : C::White, n, CENTER, BODY, false );
				if ( g.flagCarrier[1 - pl.team] == i ) u.Poly( sx + w / 2 + 4, sy - 26, sx + w / 2 + 24, sy - 18, sx + w / 2 + 4, sy - 10, sx + w / 2 + 4, sy - 10, TC[1 - pl.team] );
			}
		}
	if ( split )
	{
		u.Rect( 956, 0, 8, 1080, Col( 0.02f, 0.025f, 0.04f, 1 ) );
		u.Rect( 959, 0, 2, 1080, Col( 1, 1, 1, 0.12f ) );
	}

	// scoreboard
	float cx = 960, top = 18, sw = split ? 250.0f : 330.0f;
	u.Shadow( cx - sw, top, sw * 2, 66, 16, 0.5f );
	u.SlantH( cx - sw - 10, top, sw - 100, 66, -18, TC2[0], TC[0] );
	u.SlantH( cx + 110, top, sw - 100, 66, 18, TC[1], TC2[1] );
	u.Rect( cx - 110, top, 220, 66, Col( 0.03f, 0.035f, 0.06f, 0.95f ) );
	if ( !split )
	{
		u.Text( cx - 290, top + 46, 28, C::White, "ROJO", LEFT, DISPLAY );
		u.Text( cx + 290, top + 46, 28, C::White, "AZUL", RIGHT, DISPLAY );
	}
	u.Textf( cx - 140, top + 52, 46, C::White, CENTER, DISPLAY, "%d", g.score[0] );
	u.Textf( cx + 140, top + 52, 46, C::White, CENTER, DISPLAY, "%d", g.score[1] );
	if ( g.cfg.rules == RULES_POINTS ) u.Textf( cx, top + 48, 32, C::White, CENTER, DISPLAY, "A %d", g.Target() );
	else if ( g.stage == 2 ) u.Text( cx, top + 48, 28, C::Accent, "ORO", CENTER, DISPLAY );
	else
	{
		int s = (int)ceilf( g.clock );
		u.Textf( cx, top + 50, 38, g.clock < 10.5f ? C::Circle : C::White, CENTER, DISPLAY, "%d:%02d", s / 60, s % 60 );
	}
	if ( g.stage > 0 ) Chip( cx, top + 74, g.StageLabel(), C::Accent, Col( 0.1f, 0.05f, 0 ), CENTER, 15 );

	// countdown and banners
	if ( g.phase == PH_COUNTDOWN && g.phaseTimer > 0 )
	{
		int n = (int)ceilf( g.phaseTimer );
		float f = g.phaseTimer - floorf( g.phaseTimer );
		for ( int v = 0; v < nv; v++ )
		{
			float x = split ? 480 + v * 960 : 960;
			if ( g.phaseTimer > 1.0f && n <= 3 ) u.Textf( x, 600, ( 180 + f * 60 ) * ( split ? 0.75f : 1 ), C::White.Alpha( 0.4f + f * 0.6f ), CENTER, DISPLAY, "%d", n );
			else if ( g.phaseTimer <= 1.0f && g.phaseTimer > 0.1f && g.time < 4 ) u.Text( x, 600, split ? 120 : 170, C::Accent, "¡YA!", CENTER, DISPLAY );
		}
	}
	if ( g.bannerT > 0 && g.banner[0] )
	{
		float a = Clampf( g.bannerT / 0.4f, 0, 1 );
		float k = Clampf( ( 2.6f - g.bannerT ) * 5, 0, 1 );
		Col c = g.bannerTeam >= 0 ? TC[g.bannerTeam] : C::Accent;
		float size = split ? 52.0f : 70.0f;
		float w = ( u.Width( size, g.banner, DISPLAY ) + 200 ) * k;
		u.SlantH( 960 - w / 2, 390, w / 2, size + 60, 30, c.Alpha( 0.0f ), c.Alpha( 0.95f * a ) );
		u.SlantH( 960, 390, w / 2, size + 60, 30, c.Alpha( 0.95f * a ), c.Alpha( 0.0f ) );
		u.Text( 960, 390 + size + 14, size, C::White.Alpha( a ), g.banner, CENTER, DISPLAY );
	}

	// map and each player's corner
	if ( split ) MiniMap( g, 960 - 135, 1080 - 210, 270 );
	else MiniMap( g, 1920 - 330, 24, 300 );
	if ( g.human < 0 ) return;
	if ( split )
	{
		FlagPlayerPanel( g, g.human, g.cfg.humanTeam, 0, 960, true, "J1", C::Accent, time );
		FlagPlayerPanel( g, g.human2, g.cfg.human2Team, 960, 960, true, "J2", C::Cyan, time );
	}
	else FlagPlayerPanel( g, g.human, g.cfg.humanTeam, 0, 1920, false, names[g.human], C::White, time );
}

void Menu::DrawHud( const Game &g, const Mat4 &vp, const char *const *names, float time, const Mat4 *vp2 )
{
	if ( g.BigMap() ) { DrawFlagHud( g, vp, vp2, names, time ); return; }
	UI &u = g_ui;
	static const Col TC[2] = { Col( 0.9f, 0.16f, 0.13f ), Col( 0.16f, 0.4f, 1.0f ) };
	static const Col TC2[2] = { Col( 0.6f, 0.06f, 0.06f ), Col( 0.06f, 0.18f, 0.6f ) };
	// name tags
	if ( g_profile.settings.names )
		for ( int i = 0; i < PLAYER_COUNT; i++ )
		{
			const Player &pl = g.p[i];
			if ( !pl.active ) continue;
			float sx, sy;
			if ( !Project( vp, pl.pos + Vec3( 0, 1.95f, 0 ), sx, sy ) ) continue;
			bool me = i == g.human, me2 = i == g.human2;
			const char *n = me ? ( g.human2 >= 0 ? "J1" : "TÚ" ) : me2 ? "J2" : names[i];
			float w = u.Width( 15, n ) + 26;
			u.Round( sx - w / 2, sy - 26, w, 30, 15, Col( 0.03f, 0.04f, 0.07f, 0.75f ) );
			u.Round( sx - w / 2, sy - 26, 8, 30, 4, TC[pl.team] );
			u.Text( sx + 3, sy - 5, 15, me ? C::Accent : me2 ? C::Cyan : C::White, n, CENTER, BODY, false );
			if ( pl.stab < MAX_STAB - 1 ) ProgressBar( sx - w / 2 + 6, sy + 8, w - 12, 5, pl.stab / MAX_STAB, Col( 1, 0.7f, 0.2f ), Col( 1, 0.35f, 0.1f ) );
			if ( me || me2 ) { u.Poly( sx - 9, sy + 8, sx + 9, sy + 8, sx, sy + 20, sx, sy + 20, me ? C::Accent : C::Cyan ); }
		}

	// broadcast scoreboard
	float cx = 960, top = 24;
	u.Shadow( cx - 330, top, 660, 74, 16, 0.5f );
	u.SlantH( cx - 340, top, 230, 74, -18, TC2[0], TC[0] );
	u.SlantH( cx + 110, top, 230, 74, 18, TC[1], TC2[1] );
	u.Rect( cx - 110, top, 220, 74, Col( 0.03f, 0.035f, 0.06f, 0.95f ) );
	u.Text( cx - 290, top + 50, 30, C::White, "ROJO", LEFT, DISPLAY );
	u.Text( cx + 290, top + 50, 30, C::White, "AZUL", RIGHT, DISPLAY );
	u.Textf( cx - 140, top + 58, 50, C::White, CENTER, DISPLAY, "%d", g.score[0] );
	u.Textf( cx + 140, top + 58, 50, C::White, CENTER, DISPLAY, "%d", g.score[1] );
	if ( g.cfg.rules == RULES_POINTS ) u.Textf( cx, top + 52, 34, C::White, CENTER, DISPLAY, "A %d", g.Target() );
	else if ( g.stage == 2 ) u.Text( cx, top + 52, 30, C::Accent, "ORO", CENTER, DISPLAY );
	else
	{
		int s = (int)ceilf( g.clock );
		u.Textf( cx, top + 54, 40, g.clock < 10.5f ? C::Circle : C::White, CENTER, DISPLAY, "%d:%02d", s / 60, s % 60 );
	}
	u.Round( cx - 110, top + 80, 220, 30, 15, Col( 0.03f, 0.035f, 0.06f, 0.85f ) );
	u.Text( cx, top + 101, 14, C::Grey, SPORT_NAMES[g.cfg.sport], CENTER );
	float infoY = top + 130;
	if ( g.stage > 0 ) { Chip( cx, infoY, g.StageLabel(), C::Accent, Col( 0.1f, 0.05f, 0 ), CENTER, 16 ); infoY += 42; }
	if ( g.event != EV_NONE ) { char b[128]; snprintf( b, sizeof( b ), "%s · %s", EVENT_NAMES[g.event], EVENT_SUBS[g.event] ); Chip( cx, infoY, b, Col( 0.1f, 0.45f, 0.4f, 0.9f ), C::White, CENTER, 16 ); infoY += 42; }
	{
		char b[96] = "";
		Col bc = C::White;
		if ( g.cfg.sport == SPORT_ROYALE && g.human >= 0 )
		{
			snprintf( b, sizeof( b ), "ZONA %.0f m  ·  TUS VIDAS: %d", g.zoneR, g.p[g.human].lives + 1 );
			bc = Len2D( g.p[g.human].pos ) > g.zoneR - 1.0f ? C::Circle : C::White;
		}
		if ( g.cfg.sport == SPORT_RACE && g.human >= 0 ) snprintf( b, sizeof( b ), "TUS VUELTAS: %d  ·  NO TE SALGAS DE LA PISTA", g.p[g.human].laps );
		if ( g.cfg.sport == SPORT_FLAG && g.human >= 0 )
		{
			int me = g.cfg.humanTeam;
			if ( g.flagCarrier[1 - me] == g.human ) { snprintf( b, sizeof( b ), "¡LLEVA LA BANDERA A TU BASE!" ); bc = C::Accent; }
			else if ( g.flagCarrier[me] >= 0 ) { snprintf( b, sizeof( b ), "¡TE ROBARON LA BANDERA! DERRIBA AL LADRÓN" ); bc = C::Circle; }
			else if ( !g.flagHome[me] ) snprintf( b, sizeof( b ), "TU BANDERA ESTÁ EN EL SUELO: TÓCALA PARA DEVOLVERLA" );
		}
		if ( g.Dodge() ) snprintf( b, sizeof( b ), "EN PIE  ROJO %d  ·  AZUL %d", g.Alive( 0 ), g.Alive( 1 ) );
		if ( b[0] ) { Chip( cx, infoY, b, Col( 0.03f, 0.04f, 0.07f, 0.8f ), bc, CENTER, 16 ); infoY += 42; }
	}
	if ( g.Volley() )
	{
		int t = g.lastHitter >= 0 ? g.p[g.lastHitter].team : -1;
		char b[64];
		if ( g.serving ) snprintf( b, sizeof( b ), "SACA EL EQUIPO %s", g.serveTeam == 0 ? "ROJO" : "AZUL" );
		else if ( t >= 0 ) snprintf( b, sizeof( b ), "TOQUES %s: %d DE 3", t == 0 ? "ROJO" : "AZUL", g.touches[t] );
		else b[0] = 0;
		if ( b[0] ) Chip( cx, infoY, b, Col( 0.03f, 0.04f, 0.07f, 0.8f ), t >= 0 && !g.serving ? TC[t] : C::White, CENTER, 16 );
	}

	// countdown and banners
	if ( g.phase == PH_COUNTDOWN && g.phaseTimer > 0 )
	{
		int n = (int)ceilf( g.phaseTimer );
		float f = g.phaseTimer - floorf( g.phaseTimer );
		if ( g.phaseTimer > 1.0f && n <= 3 ) u.Textf( 960, 600, 180 + f * 60, C::White.Alpha( 0.4f + f * 0.6f ), CENTER, DISPLAY, "%d", n );
		else if ( g.phaseTimer <= 1.0f && g.phaseTimer > 0.1f && g.time < 4 ) u.Text( 960, 600, 170, C::Accent, "¡YA!", CENTER, DISPLAY );
	}
	if ( g.bannerT > 0 && g.banner[0] )
	{
		float a = Clampf( g.bannerT / 0.4f, 0, 1 );
		float k = Clampf( ( 2.6f - g.bannerT ) * 5, 0, 1 );
		Col c = g.bannerTeam >= 0 ? TC[g.bannerTeam] : C::Accent;
		float w = ( u.Width( 70, g.banner, DISPLAY ) + 200 ) * k;
		u.SlantH( 960 - w / 2, 380, w, 130, 30, c.Alpha( 0.0f ), c.Alpha( 0.95f * a ) );
		u.SlantH( 960, 380, w / 2, 130, 30, c.Alpha( 0.95f * a ), c.Alpha( 0.0f ) );
		u.Rect( 960 - w / 2, 506, w, 4, C::White.Alpha( 0.6f * a ) );
		u.Text( 960, 474, 70, C::White.Alpha( a ), g.banner, CENTER, DISPLAY );
	}

	if ( g.human < 0 ) return;
	const Player &me = g.p[g.human];
	// player card, bottom left
	u.Shadow( 40, 960, 420, 84, 14, 0.5f );
	u.RoundV( 40, 960, 420, 84, 16, Col( 0.09f, 0.1f, 0.16f, 0.92f ), Col( 0.03f, 0.04f, 0.07f, 0.92f ) );
	u.Round( 40, 960, 10, 84, 5, TC[me.team] );
	u.Text( 72, 1000, 28, C::White, names[g.human], LEFT, DISPLAY );
	u.Text( 440, 997, 15, C::Grey, me.fallen ? "¡TUMBADO!" : "ESTABILIDAD", RIGHT );
	ProgressBar( 72, 1014, 368, 12, me.stab / MAX_STAB, me.fallen ? C::Circle : C::Green, me.fallen ? Col( 0.6f, 0.1f, 0.1f ) : Col( 0.1f, 0.6f, 0.3f ) );
	if ( me.fallen ) u.Text( 960, 700, 50, C::Circle, g.human2 >= 0 ? "¡TUMBARON A J1!" : "¡TE TUMBARON!", CENTER, DISPLAY );
	if ( g.human2 >= 0 )
	{
		// compact card of the second player: stability and which skills are ready
		const Player &p2 = g.p[g.human2];
		u.Shadow( 40, 872, 420, 76, 14, 0.5f );
		u.RoundV( 40, 872, 420, 76, 16, Col( 0.09f, 0.1f, 0.16f, 0.92f ), Col( 0.03f, 0.04f, 0.07f, 0.92f ) );
		u.Round( 40, 872, 10, 76, 5, TC[p2.team] );
		u.Text( 72, 906, 24, C::Cyan, "JUGADOR 2", LEFT, DISPLAY );
		ProgressBar( 72, 920, 240, 10, p2.stab / MAX_STAB, p2.fallen ? C::Circle : C::Green, p2.fallen ? Col( 0.6f, 0.1f, 0.1f ) : Col( 0.1f, 0.6f, 0.3f ) );
		const float cds[4] = { p2.boostCd, p2.cd[SK_TURBO], p2.cd[SK_MAGNET], p2.cd[SK_CHAOS] };
		const PadButton bs[4] = { BTN_R2, BTN_L2, BTN_R1, BTN_L1 };
		for ( int k = 0; k < 4; k++ )
		{
			float x = 340 + k * 32;
			u.Circle( x, 910, 13, cds[k] <= 0 ? C::Accent : Col( 1, 1, 1, 0.12f ) );
		}
		(void)bs;
		if ( g.charge2 > 0 ) ProgressBar( 72, 934, 240, 6, g.charge2, C::Accent, C::Accent2 );
		if ( p2.fallen ) u.Text( 960, 760, 44, C::Cyan, "¡TUMBARON A J2!", CENTER, DISPLAY );
	}

	// skills: circles with cooldown rings, bottom right
	struct { PadButton btn; const char *name; float t, max; bool active; } sk[4] = {
		{ BTN_R2, "IMPULSO", me.boostCd, 10.0f * ( g.cfg.rules == RULES_CHAOS ? 0.5f : 1.0f ), me.boostT > 0 },
		{ BTN_L2, "TURBO", me.cd[SK_TURBO], g.CdMax( SK_TURBO ), me.turboT > 0 },
		{ BTN_R1, "IMÁN", me.cd[SK_MAGNET], g.CdMax( SK_MAGNET ), me.magnetT > 0 },
		{ BTN_L1, "CAOS", me.cd[SK_CHAOS], g.CdMax( SK_CHAOS ), false } };
	for ( int i = 0; i < 4; i++ )
	{
		float x = 1260 + i * 150, y = 990;
		bool ready = sk[i].t <= 0;
		float frac = ready ? 1.0f : 1.0f - sk[i].t / sk[i].max;
		u.Circle( x, y, 52, Col( 0.03f, 0.04f, 0.07f, 0.85f ) );
		u.Ring( x, y, 52, 7, 0, 1, Col( 1, 1, 1, 0.1f ) );
		u.Ring( x, y, 52, 7, 0.75f, 0.75f + frac, sk[i].active ? C::Cyan : ready ? C::Accent : C::Grey );
		if ( ready && !sk[i].active ) u.Circle( x, y, 40 + 3 * sinf( time * 5 ), C::Accent.Alpha( 0.12f ) );
		if ( !ready ) u.Textf( x, y + 13, 34, C::White, CENTER, DISPLAY, "%d", (int)ceilf( sk[i].t ) );
		else u.Text( x, y + 9, 17, sk[i].active ? C::Cyan : C::White, sk[i].name, CENTER, DISPLAY );
		u.Button( sk[i].btn, x, y - 58, 26 );
	}
	// what □ and ✕ do now
	{
		const char *a1 = "PATEAR", *a2 = "PASAR";
		if ( g.cfg.sport == SPORT_HOCKEY ) a1 = "DISPARAR";
		if ( g.HeldSport() ) { a1 = g.holder == g.human ? "LANZAR" : "ROBAR"; a2 = g.holder == g.human ? "PASAR" : "ROBAR"; }
		if ( g.Volley() ) { a1 = g.serving && g.holder == g.human ? "SACAR" : "REMATAR"; a2 = "COLOCAR"; }
		if ( g.Dodge() ) { a1 = g.holder == g.human ? "LANZAR" : "ESQUIVAR"; a2 = g.holder == g.human ? "PASAR" : "—"; }
		if ( g.NoBall() ) { a1 = "EMPUJÓN"; a2 = "EMPUJÓN"; }
		u.Button( BTN_SQUARE, 1250, 900, 28 );
		u.Text( 1278, 909, 22, C::White, a1, LEFT, DISPLAY );
		u.Button( BTN_CROSS, 1440, 900, 28 );
		u.Text( 1468, 909, 22, C::White, a2, LEFT, DISPLAY );
		u.Button( BTN_CIRCLE, 1630, 900, 28 );
		u.Text( 1658, 909, 22, C::White, "CAMBIAR", LEFT, DISPLAY );
	}
	if ( g.Volley() && g.serving && g.holder == g.human )
	{
		u.Button( BTN_SQUARE, 900, 820, 50 );
		u.Text( 940, 838, 50, C::White, "SACAR", LEFT, DISPLAY );
	}
	// shot charge
	if ( g.charge > 0 )
	{
		bool full = g.charge >= 0.98f;
		u.Round( 740, 880, 440, 56, 28, Col( 0.03f, 0.04f, 0.07f, 0.85f ) );
		ProgressBar( 760, 912, 400, 14, g.charge, full ? Col( 1, 0.55f, 0.1f ) : C::Accent, full ? Col( 1, 0.2f, 0.05f ) : C::Accent2 );
		u.Text( 960, 903, 20, full ? Col( 1, 0.6f, 0.2f ) : C::White, full ? "¡TIRO ESPECIAL!" : "CARGANDO TIRO", CENTER, DISPLAY );
	}
}
