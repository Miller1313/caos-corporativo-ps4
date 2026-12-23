#include "menus.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui.h"

Menu g_menu;

static const char *TEAM_NAMES[2] = { "ROJO", "AZUL" };
static const Col TEAM_COL[2] = { Col( 0.95f, 0.25f, 0.2f ), Col( 0.25f, 0.5f, 1.0f ) };
static const char *SKILL_NAMES[SK_COUNT] = { "TURBO", "IMÁN", "CAOS" };

static Col Hex( uint32_t h, float a = 1 ) { return Col( ( ( h >> 16 ) & 255 ) / 255.0f, ( ( h >> 8 ) & 255 ) / 255.0f, ( h & 255 ) / 255.0f, a ); }

static void Money( char *buf, size_t n, int v )
{
	char raw[32];
	snprintf( raw, sizeof( raw ), "%d", v < 0 ? -v : v );
	int len = (int)strlen( raw ), o = 0;
	char out[48];
	if ( v < 0 ) out[o++] = '-';
	for ( int i = 0; i < len; i++ )
	{
		out[o++] = raw[i];
		if ( ( len - 1 - i ) % 3 == 0 && i != len - 1 ) out[o++] = '.';
	}
	out[o] = 0;
	snprintf( buf, n, "%s", out );
}

// ---------------------------------------------------------------- shared pieces
static void Header( const char *title )
{
	UI &u = g_ui;
	u.Rect( 0, 0, 1920, 120, Col( 0.03f, 0.04f, 0.07f, 0.88f ) );
	u.Rect( 0, 118, 1920, 4, C::Accent );
	u.Text( 80, 82, 46, C::White, title );
	char m[32];
	Money( m, sizeof( m ), g_profile.coins );
	u.Textf( 1840, 66, 34, C::Accent, RIGHT, "$ %s", m );
	u.Textf( 1840, 102, 20, C::Grey, RIGHT, "Liga %s · %d LP", LEAGUES[g_profile.LeagueIndex()].name, g_profile.lp );
}

void Menu::Prompts( const char *text )
{
	UI &u = g_ui;
	u.Rect( 0, 1010, 1920, 70, Col( 0.03f, 0.04f, 0.07f, 0.85f ) );
	u.Text( 960, 1056, 26, C::Grey, text, CENTER );
}

static void Row( float x, float y, float w, float h, bool selected, bool enabled = true )
{
	UI &u = g_ui;
	u.Rect( x, y, w, h, selected ? Col( 0.2f, 0.24f, 0.34f, 0.95f ) : C::Panel );
	if ( selected ) { u.Rect( x, y, 8, h, C::Accent ); u.Frame( x, y, w, h, 2, C::Accent.Alpha( 0.6f ) ); }
	if ( !enabled ) u.Rect( x, y, w, h, Col( 0, 0, 0, 0.35f ) );
}

static void Bar( float x, float y, float w, float h, float t, const Col &c )
{
	g_ui.Rect( x, y, w, h, Col( 0, 0, 0, 0.5f ) );
	g_ui.Rect( x, y, w * Clampf( t, 0, 1 ), h, c );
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

void Menu::ShowResults( const Game &g, const MatchReward &r, int storyReward )
{
	res = Results();
	res.score[0] = g.score[0]; res.score[1] = g.score[1];
	res.myTeam = g.cfg.humanTeam; res.winner = g.winner; res.sport = g.cfg.sport;
	res.golden = g.IsGolden();
	res.reward = r;
	res.storyReward = storyReward;
	if ( g.human >= 0 ) res.me = g.p[g.human].st;
	if ( tour.on )
	{
		int me = g.cfg.humanTeam, other = 1 - me;
		int sm = g.score[me], so = g.score[other];
		tour.pts[0] += sm > so ? 3 : sm == so ? 1 : 0;
		tour.pts[1] += so > sm ? 3 : sm == so ? 1 : 0;
		tour.gd[0] += sm - so;
		tour.gd[1] += so - sm;
		char l[64];
		snprintf( l, sizeof( l ), "%s %d - %d", SPORT_NAMES[g.cfg.sport], sm, so );
		tour.log.push_back( l );
		if ( tour.round >= 2 )
		{
			res.tourFinished = true;
			res.tourWon = tour.pts[0] > tour.pts[1] || ( tour.pts[0] == tour.pts[1] && tour.gd[0] > 0 );
		}
	}
	screen = SCR_RESULTS;
	sel = 0;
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
		const int N = 7;
		if ( up ) sel = ( sel + N - 1 ) % N;
		if ( down ) sel = ( sel + 1 ) % N;
		if ( in.accept )
		{
			switch ( sel )
			{
			case 0: setupTour = false; Go( SCR_SETUP ); break;
			case 1: setupTour = true; Go( SCR_SETUP ); break;
			case 2: Go( SCR_STORY ); break;
			case 3: g_profile.RefreshChallenges(); Go( SCR_RETOS ); break;
			case 4: tab = 0; Go( SCR_SHOP ); break;
			case 5: Go( SCR_PROFILE ); break;
			case 6: Go( SCR_SETTINGS ); break;
			}
		}
		break;
	}

	case SCR_SETUP:
	{
		const int N = 9;
		if ( up ) sel = ( sel + N - 1 ) % N;
		if ( down ) sel = ( sel + 1 ) % N;
		int d = left ? -1 : right ? 1 : 0;
		if ( d )
		{
			switch ( sel )
			{
			case 0:
			{
				// sports that are ready, plus "random" (-1)
				int options[SPORT_COUNT + 1], n = 0;
				options[n++] = -1;
				for ( int i = 0; i < SPORT_COUNT; i++ ) if ( SPORT_READY[i] ) options[n++] = i;
				int k = 0;
				for ( int i = 0; i < n; i++ ) if ( options[i] == sportChoice ) k = i;
				sportChoice = options[( k + d + n ) % n];
				break;
			}
			case 1: st.arena = st.arena + d < -1 ? ARENA_TOTAL - 1 : st.arena + d >= ARENA_TOTAL ? -1 : st.arena + d; break;
			case 2: st.rules = ( st.rules + d + RULES_COUNT ) % RULES_COUNT; break;
			case 3: st.difficulty = ( st.difficulty + d + DIFF_COUNT ) % DIFF_COUNT; break;
			case 4: st.minutes = st.minutes + d < 1 ? 5 : st.minutes + d > 5 ? 1 : st.minutes + d; break;
			case 5: teamChoice = 1 - teamChoice; break;
			case 6:
			{
				int k = CharacterIndex( g_profile.character );
				for ( int t = 0; t < CHARACTER_COUNT; t++ )
				{
					k = ( k + d + CHARACTER_COUNT ) % CHARACTER_COUNT;
					if ( g_profile.OwnsChar( CHARACTERS[k].id ) ) break;
				}
				g_profile.character = CHARACTERS[k].id;
				break;
			}
			case 7: st.events = !st.events; break;
			}
		}
		if ( in.accept ) { StartQuick( setupTour ); g_profile.Save(); return ACT_START; }
		if ( in.back ) { g_profile.Save(); screen = SCR_HOME; sel = setupTour ? 1 : 0; }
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

// ---------------------------------------------------------------- drawing
void Menu::Draw( float time, bool inMatch )
{
	UI &u = g_ui;
	switch ( screen )
	{
	case SCR_TITLE:
	{
		u.Rect( 0, 0, 1920, 1080, Col( 0, 0, 0, 0.35f ) );
		u.Text( 960, 430, 150, C::White, "CAOS", CENTER );
		u.Text( 960, 540, 76, C::Accent, "CORPORATIVO", CENTER );
		u.Text( 960, 610, 30, C::Grey, "Deportes 3 vs 3 en sillas de oficina", CENTER );
		float a = 0.5f + 0.5f * sinf( time * 3.5f );
		u.Text( 960, 820, 40, C::White.Alpha( 0.4f + 0.6f * a ), "Presiona ✕ para empezar", CENTER );
		u.Text( 960, 1040, 20, C::Dim, "Versión PS4 · GoldHEN", CENTER );
		break;
	}
	case SCR_DAILY: DrawHome( time ); DrawDaily(); break;
	case SCR_HOME: DrawHome( time ); break;
	case SCR_SETUP: DrawSetup(); break;
	case SCR_STORY: DrawStory(); break;
	case SCR_RETOS: DrawRetos(); break;
	case SCR_SHOP: DrawShop(); break;
	case SCR_PROFILE: DrawProfile(); break;
	case SCR_SETTINGS: if ( inMatch ) u.Rect( 0, 0, 1920, 1080, Col( 0, 0, 0, 0.55f ) ); DrawSettings(); break;
	case SCR_CONTROLS: u.Rect( 0, 0, 1920, 1080, Col( 0, 0, 0, 0.55f ) ); DrawControls(); break;
	case SCR_PAUSE: DrawPause(); break;
	case SCR_CONFIRM_QUIT: DrawPause(); DrawConfirm(); break;
	case SCR_RESULTS: DrawResults(); break;
	}
	if ( flashT > 0 && flash[0] )
	{
		float a = Clampf( flashT / 0.4f, 0, 1 );
		float w = u.Width( 30, flash ) + 80;
		u.Rect( 960 - w / 2, 930, w, 62, Col( 0.1f, 0.12f, 0.18f, 0.95f * a ) );
		u.Rect( 960 - w / 2, 930, w, 4, C::Accent.Alpha( a ) );
		u.Text( 960, 973, 30, C::White.Alpha( a ), flash, CENTER );
	}
}

void Menu::DrawHome( float time )
{
	UI &u = g_ui;
	u.Rect( 0, 0, 760, 1080, Col( 0.02f, 0.03f, 0.06f, 0.78f ) );
	u.Text( 90, 150, 84, C::White, "CAOS" );
	u.Text( 92, 215, 42, C::Accent, "CORPORATIVO" );
	static const char *items[7] = { "JUGAR", "TORNEO", "MODO HISTORIA", "RETOS", "TIENDA", "PERFIL", "AJUSTES" };
	static const char *subs[7] = { "Partido rápido contra bots", "3 partidos seguidos, gana el que sume más puntos",
								   "12 departamentos hasta llegar al CEO", "Retos diarios y semanales",
								   "Personajes, sillas, efectos de gol y estelas", "Estadísticas, liga y logros",
								   "Cámara, vibración y más" };
	for ( int i = 0; i < 7; i++ )
	{
		float y = 290 + i * 96;
		Row( 70, y, 620, 84, sel == i );
		u.Text( 105, y + ( sel == i ? 42 : 54 ), 32, sel == i ? C::White : C::Grey, items[i] );
		if ( sel == i ) u.Text( 105, y + 72, 17, C::Accent, subs[i] );
	}
	char m[32];
	Money( m, sizeof( m ), g_profile.coins );
	u.Rect( 1360, 40, 500, 150, C::Panel );
	u.Textf( 1830, 100, 44, C::Accent, RIGHT, "$ %s", m );
	u.Text( 1830, 135, 20, C::Grey, "billetes", RIGHT );
	int li = g_profile.LeagueIndex();
	u.Textf( 1830, 172, 24, C::White, RIGHT, "Liga %s", LEAGUES[li].name );
	u.Textf( 1830, 1000, 22, C::Dim, RIGHT, "%s · %s", g_profile.userName.c_str(), CHARACTERS[CharacterIndex( g_profile.character )].name );
	(void)time;
	Prompts( "✕ Seleccionar     ↑↓ Moverse" );
}

void Menu::DrawDaily()
{
	UI &u = g_ui;
	u.Rect( 0, 0, 1920, 1080, Col( 0, 0, 0, 0.6f ) );
	u.Rect( 560, 300, 800, 440, C::PanelLight );
	u.Rect( 560, 300, 800, 6, C::Accent );
	int day = g_profile.DailyStreakNext();
	u.Text( 960, 390, 48, C::White, "RECOMPENSA DIARIA", CENTER );
	u.Textf( 960, 450, 26, C::Grey, CENTER, "Día %d de 7 · entra cada día para subir la racha", day );
	for ( int i = 0; i < 7; i++ )
	{
		float x = 610 + i * 100;
		bool cur = i + 1 == day, done = i + 1 < day;
		u.Rect( x, 490, 88, 120, cur ? Col( 0.35f, 0.28f, 0.08f, 0.95f ) : C::Panel );
		if ( cur ) u.Frame( x, 490, 88, 120, 3, C::Accent );
		u.Textf( x + 44, 530, 20, C::Grey, CENTER, "Día %d", i + 1 );
		u.Textf( x + 44, 580, 26, done ? C::Dim : C::Accent, CENTER, "%d", DAILY_REWARDS[i] );
	}
	u.Text( 960, 690, 30, C::White, "✕ Reclamar", CENTER );
}

void Menu::DrawSetup()
{
	UI &u = g_ui;
	Header( setupTour ? "TORNEO · 3 PARTIDOS" : "PARTIDO RÁPIDO" );
	const Settings &st = g_profile.settings;
	char v[9][96];
	snprintf( v[0], 96, "%s", sportChoice < 0 ? "Aleatorio" : SPORT_NAMES[sportChoice] );
	snprintf( v[1], 96, "%s", st.arena < 0 ? "Aleatorio" : ARENA_NAMES[st.arena] );
	snprintf( v[2], 96, "%s", RULES_NAMES[st.rules] );
	snprintf( v[3], 96, "%s", DIFF_NAMES[st.difficulty] );
	static const int TARGETS[SPORT_COUNT] = { 5, 5, 15, 11, 7, 5, 3, 3, 15, 5 };
	if ( st.rules == RULES_POINTS ) snprintf( v[4], 96, "Hasta %d puntos", TARGETS[sportChoice < 0 ? 0 : sportChoice] ); else snprintf( v[4], 96, "%d min", st.minutes );
	snprintf( v[5], 96, "%s", TEAM_NAMES[teamChoice] );
	snprintf( v[6], 96, "%s", CHARACTERS[CharacterIndex( g_profile.character )].name );
	snprintf( v[7], 96, "%s", st.events ? "Sí" : "No" );
	v[8][0] = 0;
	static const char *labels[9] = { "Deporte", "Escenario", "Reglas", "Dificultad", "Duración", "Tu equipo", "Tu personaje", "Eventos de oficina", "" };
	const char *desc[9] = { sportChoice < 0 ? "Que decida la suerte" : SPORT_DESC[sportChoice], st.arena < 0 ? "Cualquier escenario" : ARENA_DESC[st.arena],
							RULES_DESC[st.rules], st.difficulty == DIFF_HARD ? "+30% de billetes" : st.difficulty == DIFF_EASY ? "-30% de billetes" : "Billetes normales",
							"", "Los equipos se distinguen por el color de la silla", "Compra más en la tienda", "Apagones, café derramado, viento...", "" };
	for ( int i = 0; i < 9; i++ )
	{
		float y = 145 + i * 86;
		if ( i == 8 )
		{
			Row( 560, y + 10, 800, 80, sel == 8 );
			u.Text( 960, y + 64, 40, sel == 8 ? C::Accent : C::White, "✕  INICIAR", CENTER );
			continue;
		}
		Row( 260, y, 1400, 76, sel == i );
		u.Text( 300, y + 48, 30, C::Grey, labels[i] );
		Col vc = i == 5 ? TEAM_COL[teamChoice] : C::White;
		u.Textf( 1280, y + 48, 32, vc, CENTER, "‹  %s  ›", v[i] );
	}
	if ( sel < 8 && desc[sel][0] ) u.Text( 960, 985, 24, C::Accent, desc[sel], CENTER );
	Prompts( "←→ Cambiar     ✕ Iniciar     ○ Volver" );
}

void Menu::DrawStory()
{
	UI &u = g_ui;
	Header( "MODO HISTORIA" );
	int first = sel - 4 < 0 ? 0 : sel - 4;
	if ( first > STORY_COUNT - 8 ) first = STORY_COUNT - 8;
	for ( int k = 0; k < 8; k++ )
	{
		int i = first + k;
		const StoryLevel &L = STORY[i];
		bool done = g_profile.StoryDone( L.id ), unlocked = i == 0 || g_profile.StoryDone( STORY[i - 1].id ), ready = SPORT_READY[L.sport];
		float y = 160 + k * 104;
		Row( 160, y, 1600, 92, sel == i, unlocked && ready );
		u.Textf( 200, y + 42, 30, unlocked ? C::White : C::Dim, LEFT, "%d. %s", i + 1, L.dept );
		u.Textf( 200, y + 76, 20, C::Grey, LEFT, "%s · %s · %s · %d min", SPORT_NAMES[L.sport], RULES_NAMES[L.rules], DIFF_NAMES[L.diff], L.minutes );
		u.Text( 760, y + 58, 18, C::Grey, L.desc );
		const char *state = done ? "✓ COMPLETADO" : !unlocked ? "BLOQUEADO" : !ready ? "PRÓXIMAMENTE" : "";
		u.Textf( 1720, y + 42, 26, C::Accent, RIGHT, "+%d", L.reward );
		u.Text( 1720, y + 76, 20, done ? C::Green : C::Dim, state, RIGHT );
	}
	Prompts( "✕ Jugar     ○ Volver" );
}

void Menu::DrawRetos()
{
	UI &u = g_ui;
	Header( "RETOS" );
	auto list = [&]( const std::vector<Challenge> &v, float x, const char *title )
	{
		u.Text( x, 200, 34, C::Accent, title );
		for ( size_t i = 0; i < v.size(); i++ )
		{
			const Challenge &c = v[i];
			float y = 230 + i * 150;
			u.Rect( x, y, 760, 130, C::Panel );
			u.Text( x + 30, y + 48, 26, c.done ? C::Green : C::White, c.text.c_str() );
			Bar( x + 30, y + 80, 400, 18, (float)c.prog / ( c.n > 0 ? c.n : 1 ), c.done ? C::Green : C::Accent );
			u.Textf( x + 450, y + 97, 22, C::Grey, LEFT, "%d / %d", c.prog, c.n );
			u.Textf( x + 730, y + 97, 26, C::Accent, RIGHT, "+%d", c.reward );
		}
	};
	list( g_profile.daily, 160, "Retos diarios" );
	list( g_profile.weekly, 1000, "Retos semanales" );
	u.Textf( 960, 800, 24, C::Grey, CENTER, "Racha de recompensa diaria: %d de 7 días", g_profile.loginStreak );
	Prompts( "Los retos se renuevan solos cada día y cada semana     ○ Volver" );
}

void Menu::DrawShop()
{
	UI &u = g_ui;
	Header( "TIENDA" );
	static const char *tabs[4] = { "PERSONAJES", "SILLAS", "EFECTOS DE GOL", "ESTELAS" };
	for ( int t = 0; t < 4; t++ )
	{
		float x = 160 + t * 410;
		u.Rect( x, 150, 390, 64, t == tab ? Col( 0.3f, 0.25f, 0.08f, 0.95f ) : C::Panel );
		if ( t == tab ) u.Rect( x, 210, 390, 4, C::Accent );
		u.Text( x + 195, 193, 26, t == tab ? C::White : C::Grey, tabs[t], CENTER );
	}
	u.Text( 130, 193, 24, C::Dim, "L1", RIGHT );
	u.Text( 1810, 193, 24, C::Dim, "R1" );
	int n = tab == 0 ? CHARACTER_COUNT : tab == 1 ? CHAIR_COUNT : tab == 2 ? GOALFX_COUNT : TRAIL_COUNT;
	for ( int i = 0; i < n; i++ )
	{
		const char *id, *name, *desc = "";
		int price;
		Col sw( 1, 1, 1 );
		bool owned, equipped;
		if ( tab == 0 ) { id = CHARACTERS[i].id; name = CHARACTERS[i].name; price = CHARACTERS[i].price; owned = g_profile.OwnsChar( id ); equipped = g_profile.character == id; desc = "Personaje con animaciones"; }
		else if ( tab == 1 ) { id = CHAIRS[i].id; name = CHAIRS[i].name; price = CHAIRS[i].price; owned = g_profile.Owns( g_profile.ownedChairs, id, price ); equipped = g_profile.chair == id; desc = CHAIRS[i].desc; sw = Hex( CHAIRS[i].frame ); }
		else if ( tab == 2 ) { id = GOALFX[i].id; name = GOALFX[i].name; price = GOALFX[i].price; owned = g_profile.Owns( g_profile.ownedFx, id, price ); equipped = g_profile.fx == id; desc = GOALFX[i].desc; sw = Hex( GOALFX[i].color ); }
		else { id = TRAILS[i].id; name = TRAILS[i].name; price = TRAILS[i].price; owned = g_profile.Owns( g_profile.ownedTrails, id, price ); equipped = g_profile.trail == id; desc = TRAILS[i].desc; sw = Hex( TRAILS[i].color ); }
		float y = 250 + i * 104;
		Row( 160, y, 1600, 92, sel == i );
		u.Rect( 190, y + 18, 56, 56, sw );
		u.Text( 280, y + 46, 32, C::White, name );
		u.Text( 280, y + 78, 20, C::Grey, desc );
		char m[32];
		Money( m, sizeof( m ), price );
		if ( equipped ) u.Text( 1720, y + 58, 28, C::Green, "✓ EQUIPADO", RIGHT );
		else if ( owned ) u.Text( 1720, y + 58, 28, C::White, "TUYO · ✕ equipar", RIGHT );
		else u.Textf( 1720, y + 58, 30, g_profile.coins >= price ? C::Accent : C::Circle, RIGHT, "$ %s", m );
	}
	Prompts( "L1 / R1 Categoría     ✕ Comprar / Equipar     ○ Volver" );
}

void Menu::DrawProfile()
{
	UI &u = g_ui;
	Header( "PERFIL" );
	const Stats &s = g_profile.stats;
	u.Rect( 120, 160, 800, 820, C::Panel );
	u.Text( 160, 220, 40, C::White, g_profile.userName.c_str() );
	int li = g_profile.LeagueIndex();
	u.Textf( 160, 270, 28, C::Accent, LEFT, "Liga %s · %d LP", LEAGUES[li].name, g_profile.lp );
	if ( li + 1 < LEAGUE_COUNT )
	{
		float t = (float)( g_profile.lp - LEAGUES[li].min ) / ( LEAGUES[li + 1].min - LEAGUES[li].min );
		Bar( 160, 290, 720, 16, t, C::Accent );
		u.Textf( 880, 330, 18, C::Grey, RIGHT, "Siguiente: %s (%d LP)", LEAGUES[li + 1].name, LEAGUES[li + 1].min );
	}
	const char *names[] = { "Partidos", "Victorias", "Empates", "Derrotas", "Goles o puntos", "Pases", "Robos", "Rivales tumbados", "Tiros especiales", "Torneos ganados" };
	int vals[] = { s.matches, s.wins, s.ties, s.losses, s.goals, s.passes, s.steals, s.knocks, s.specials, s.tours };
	for ( int i = 0; i < 10; i++ )
	{
		float y = 390 + i * 46;
		u.Text( 160, y, 26, C::Grey, names[i] );
		u.Textf( 880, y, 26, C::White, RIGHT, "%d", vals[i] );
	}
	u.Text( 160, 880, 22, C::Grey, "Victorias por deporte:" );
	char line[256] = "";
	for ( int i = 0; i < SPORT_COUNT; i++ )
		if ( SPORT_READY[i] ) { char b[48]; snprintf( b, sizeof( b ), "%s %d   ", SPORT_NAMES[i], s.sportWins[i] ); strncat( line, b, sizeof( line ) - strlen( line ) - 1 ); }
	u.Text( 160, 920, 24, C::White, line );

	u.Rect( 980, 160, 820, 820, C::Panel );
	u.Textf( 1020, 220, 34, C::White, LEFT, "Logros (%d/%d)", (int)g_profile.achieved.size(), ACHIEVEMENT_COUNT );
	for ( int k = 0; k < 8 && scroll + k < ACHIEVEMENT_COUNT; k++ )
	{
		const Achievement &a = ACHIEVEMENTS[scroll + k];
		bool got = false;
		for ( auto &x : g_profile.achieved ) if ( x == a.id ) got = true;
		float y = 250 + k * 88;
		u.Rect( 1010, y, 760, 78, got ? Col( 0.1f, 0.25f, 0.14f, 0.9f ) : Col( 0, 0, 0, 0.3f ) );
		u.Textf( 1035, y + 36, 26, got ? C::Green : C::Grey, LEFT, "%s %s", got ? "★" : "☆", a.name );
		u.Text( 1035, y + 66, 18, C::Grey, a.desc );
		u.Textf( 1750, y + 50, 22, C::Accent, RIGHT, "+%d", a.reward );
	}
	Prompts( "↑↓ Ver logros     ○ Volver" );
}

void Menu::DrawSettings()
{
	UI &u = g_ui;
	Header( "AJUSTES" );
	const Settings &st = g_profile.settings;
	const char *labels[6] = { "Vibración del control", "Invertir cámara (horizontal)", "Invertir cámara (vertical)", "Velocidad de cámara", "Eventos de oficina", "Nombres sobre los jugadores" };
	char vals[6][32];
	snprintf( vals[0], 32, "%s", st.vibration ? "Sí" : "No" );
	snprintf( vals[1], 32, "%s", st.invertX ? "Sí" : "No" );
	snprintf( vals[2], 32, "%s", st.invertY ? "Sí" : "No" );
	snprintf( vals[3], 32, "%d", st.camSpeed );
	snprintf( vals[4], 32, "%s", st.events ? "Sí" : "No" );
	snprintf( vals[5], 32, "%s", st.names ? "Sí" : "No" );
	for ( int i = 0; i < 6; i++ )
	{
		float y = 200 + i * 100;
		Row( 360, y, 1200, 84, sel == i );
		u.Text( 400, y + 54, 32, C::White, labels[i] );
		if ( i == 3 )
		{
			for ( int k = 0; k < 5; k++ ) u.Rect( 1260 + k * 52, y + 28, 40, 28, k < st.camSpeed ? C::Accent : Col( 0, 0, 0, 0.5f ) );
		}
		else u.Textf( 1380, y + 54, 32, C::Accent, CENTER, "‹  %s  ›", vals[i] );
	}
	Prompts( "←→ Cambiar     ○ Guardar y volver" );
}

void Menu::DrawControls()
{
	UI &u = g_ui;
	Header( "CONTROLES" );
	struct { const char *b; Col c; const char *a; } rows[] = {
		{ "Joystick izq.", C::White, "Mover tu silla" }, { "Joystick der.", C::White, "Cámara" },
		{ "□", C::Square, "Tirar / lanzar / rematar (mantén: tiro especial)" }, { "✕", C::Cross, "Pasar / colocar" },
		{ "△", C::Triangle, "Globo / pase alto" }, { "R2", C::White, "Impulso (5 s)" },
		{ "L2", C::White, "Turbo" }, { "R1", C::White, "Imán (el balón se pega)" }, { "L1", C::White, "Caos (tumba a los rivales cercanos)" },
		{ "○", C::Circle, "Cambiar al compañero más cerca del balón" }, { "OPTIONS", C::White, "Pausa y ajustes" } };
	for ( int i = 0; i < 11; i++ )
	{
		float y = 200 + i * 72;
		u.Rect( 300, y, 1320, 62, C::Panel );
		u.Text( 640, y + 42, 28, rows[i].c, rows[i].b, RIGHT );
		u.Text( 690, y + 42, 28, C::White, rows[i].a );
	}
	Prompts( "○ Volver" );
}

void Menu::DrawPause()
{
	UI &u = g_ui;
	u.Rect( 0, 0, 1920, 1080, Col( 0, 0, 0, 0.55f ) );
	u.Rect( 660, 240, 600, 600, C::PanelLight );
	u.Rect( 660, 240, 600, 6, C::Accent );
	u.Text( 960, 320, 52, C::White, "PAUSA", CENTER );
	static const char *items[5] = { "CONTINUAR", "REINICIAR PARTIDO", "AJUSTES", "CONTROLES", "SALIR AL MENÚ" };
	for ( int i = 0; i < 5; i++ )
	{
		float y = 370 + i * 88;
		Row( 690, y, 540, 74, sel == i );
		u.Text( 960, y + 48, 28, sel == i ? C::White : C::Grey, items[i], CENTER );
	}
	Prompts( "✕ Seleccionar     OPTIONS / ○ Continuar" );
}

void Menu::DrawConfirm()
{
	UI &u = g_ui;
	u.Rect( 0, 0, 1920, 1080, Col( 0, 0, 0, 0.5f ) );
	u.Rect( 610, 400, 700, 280, C::PanelLight );
	u.Text( 960, 480, 36, C::White, "¿Salir del partido?", CENTER );
	u.Text( 960, 525, 22, C::Grey, "No se guardan billetes de este partido", CENTER );
	Row( 680, 570, 260, 70, sel == 0 );
	Row( 980, 570, 260, 70, sel == 1 );
	u.Text( 810, 616, 30, C::White, "SALIR", CENTER );
	u.Text( 1110, 616, 30, C::White, "SEGUIR", CENTER );
}

void Menu::DrawResults()
{
	UI &u = g_ui;
	u.Rect( 0, 0, 1920, 1080, Col( 0, 0, 0, 0.6f ) );
	bool win = res.winner == res.myTeam, tie = res.winner < 0;
	const char *title = win ? "¡GANASTE!" : tie ? "EMPATE" : "PERDISTE";
	Col tc = win ? C::Accent : tie ? C::Grey : C::Circle;
	u.Text( 960, 170, 96, tc, title, CENTER );
	u.Textf( 960, 250, 34, C::White, CENTER, "%s  %d  -  %d  %s%s", TEAM_NAMES[0], res.score[0], res.score[1], TEAM_NAMES[1], res.golden ? "  (gol de oro)" : "" );
	u.Textf( 960, 295, 24, C::Grey, CENTER, "%s · Tu equipo: %s", SPORT_NAMES[res.sport], TEAM_NAMES[res.myTeam] );

	u.Rect( 260, 340, 680, 560, C::Panel );
	u.Text( 300, 395, 32, C::White, "Tu partido" );
	const char *names[] = { "Goles", "Pases", "Robos", "Rivales tumbados", "Tiros especiales" };
	int vals[] = { res.me.goals, res.me.passes, res.me.steals, res.me.knocks, res.me.specials };
	for ( int i = 0; i < 5; i++ )
	{
		u.Text( 300, 450 + i * 48, 26, C::Grey, names[i] );
		u.Textf( 900, 450 + i * 48, 26, C::White, RIGHT, "%d", vals[i] );
	}
	if ( tour.on )
	{
		u.Textf( 300, 730, 26, C::Accent, LEFT, "Torneo · partido %d de 3", tour.round + 1 );
		u.Textf( 300, 770, 24, C::White, LEFT, "Puntos: tú %d · rival %d", tour.pts[0], tour.pts[1] );
		for ( size_t i = 0; i < tour.log.size(); i++ ) u.Text( 300, 810 + i * 32, 22, C::Grey, tour.log[i].c_str() );
	}

	u.Rect( 980, 340, 680, 560, C::Panel );
	char m[32];
	Money( m, sizeof( m ), res.reward.coins + res.storyReward );
	u.Textf( 1020, 410, 52, C::Accent, LEFT, "+%s billetes", m );
	float y = 470;
	u.Textf( 1020, y, 24, C::Grey, LEFT, "Resultado: +%d · Juego: +%d", res.reward.base, res.reward.bonus );
	y += 40;
	if ( res.storyReward ) { u.Textf( 1020, y, 24, C::Green, LEFT, "Nivel de historia superado: +%d", res.storyReward ); y += 36; }
	if ( res.reward.promoted >= 0 ) { u.Textf( 1020, y, 26, C::Accent, LEFT, "¡Ascendiste a %s! (+%d)", LEAGUES[res.reward.promoted].name, 300 * res.reward.promoted ); y += 38; }
	if ( res.reward.demoted >= 0 ) { u.Textf( 1020, y, 24, C::Circle, LEFT, "Bajaste a %s", LEAGUES[res.reward.demoted].name ); y += 36; }
	u.Textf( 1020, y, 22, C::Grey, LEFT, "Liga %s · %d LP", LEAGUES[res.reward.league].name, res.reward.lp );
	y += 44;
	for ( auto &a : res.reward.unlocked ) { u.Textf( 1020, y, 24, C::Green, LEFT, "★ Logro: %s", a.c_str() ); y += 34; }
	for ( auto &c : res.reward.challenges ) { u.Textf( 1020, y, 22, C::Triangle, LEFT, "✓ Reto: %s", c.c_str() ); y += 32; }
	if ( res.tourFinished )
	{
		u.Text( 960, 960, 40, res.tourWon ? C::Accent : C::Grey, res.tourWon ? "¡CAMPEÓN DE LA OFICINA! +400" : "Torneo terminado", CENTER );
		Prompts( "✕ Menú" );
	}
	else if ( tour.on ) Prompts( "✕ Siguiente partido     ○ Salir del torneo" );
	else if ( storyLevel >= 0 && win ) Prompts( "✕ Siguiente nivel / repetir     ○ Volver a la historia" );
	else Prompts( "✕ Revancha     ○ Menú" );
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

void Menu::DrawHud( const Game &g, const Mat4 &vp, const char *const *names, float time )
{
	UI &u = g_ui;
	// name tags
	if ( g_profile.settings.names )
		for ( int i = 0; i < PLAYER_COUNT; i++ )
		{
			const Player &pl = g.p[i];
			if ( !pl.active ) continue;
			float sx, sy;
			if ( !Project( vp, pl.pos + Vec3( 0, 1.95f, 0 ), sx, sy ) ) continue;
			bool me = i == g.human;
			const char *n = me ? "TÚ" : names[i];
			float w = u.Width( 18, n ) + 20;
			u.Rect( sx - w / 2, sy - 24, w, 30, Col( 0, 0, 0, 0.5f ) );
			u.Rect( sx - w / 2, sy + 4, w, 3, TEAM_COL[pl.team] );
			u.Text( sx, sy - 2, 18, me ? C::Accent : C::White, n, CENTER );
			if ( pl.stab < MAX_STAB - 1 ) Bar( sx - w / 2, sy + 9, w, 5, pl.stab / MAX_STAB, Col( 1.0f, 0.6f, 0.2f ) );
		}

	// scoreboard
	u.Rect( 660, 18, 600, 92, Col( 0.03f, 0.04f, 0.07f, 0.85f ) );
	u.Rect( 660, 18, 180, 92, TEAM_COL[0].Alpha( 0.85f ) );
	u.Rect( 1080, 18, 180, 92, TEAM_COL[1].Alpha( 0.85f ) );
	u.Text( 750, 60, 22, C::White, TEAM_NAMES[0], CENTER );
	u.Text( 1170, 60, 22, C::White, TEAM_NAMES[1], CENTER );
	u.Textf( 750, 100, 34, C::White, CENTER, "%d", g.score[0] );
	u.Textf( 1170, 100, 34, C::White, CENTER, "%d", g.score[1] );
	if ( g.cfg.rules == RULES_POINTS ) u.Textf( 960, 82, 40, C::White, CENTER, "A %d", g.target );
	else if ( g.stage == 2 ) u.Text( 960, 80, 30, C::Accent, "ORO", CENTER );
	else
	{
		int s = (int)ceilf( g.clock );
		u.Textf( 960, 82, 44, g.clock < 10.5f ? C::Circle : C::White, CENTER, "%d:%02d", s / 60, s % 60 );
	}
	if ( g.stage > 0 ) u.Text( 960, 145, 24, C::Accent, g.StageLabel(), CENTER );
	if ( g.event != EV_NONE ) u.Textf( 960, 180, 22, C::Triangle, CENTER, "%s · %s", EVENT_NAMES[g.event], EVENT_SUBS[g.event] );

	// countdown / banners
	if ( g.phase == PH_COUNTDOWN && g.phaseTimer > 0 && g.cfg.minutes > 0 )
	{
		int n = (int)ceilf( g.phaseTimer );
		if ( g.phaseTimer > 1.0f && n <= 3 ) u.Textf( 960, 520, 160, C::White, CENTER, "%d", n );
		else if ( g.phaseTimer <= 1.0f && g.phaseTimer > 0.1f && g.time < 4 ) u.Text( 960, 520, 140, C::Accent, "¡YA!", CENTER );
	}
	if ( g.bannerT > 0 && g.banner[0] )
	{
		float a = Clampf( g.bannerT / 0.4f, 0, 1 );
		Col c = g.bannerTeam >= 0 ? TEAM_COL[g.bannerTeam] : C::Accent;
		float w = u.Width( 56, g.banner ) + 120;
		u.Rect( 960 - w / 2, 360, w, 110, Col( 0.03f, 0.04f, 0.07f, 0.8f * a ) );
		u.Rect( 960 - w / 2, 360, w, 6, c.Alpha( a ) );
		u.Text( 960, 438, 56, C::White.Alpha( a ), g.banner, CENTER );
	}

	if ( g.human < 0 ) return;
	const Player &me = g.p[g.human];
	// skills, bottom right
	struct { const char *btn; const char *name; float t, max; bool active; } sk[4] = {
		{ "R2", "IMPULSO", me.boostCd, 10.0f * ( g.cfg.rules == RULES_CHAOS ? 0.5f : 1.0f ), me.boostT > 0 },
		{ "L2", SKILL_NAMES[SK_TURBO], me.cd[SK_TURBO], g.CdMax( SK_TURBO ), me.turboT > 0 },
		{ "R1", SKILL_NAMES[SK_MAGNET], me.cd[SK_MAGNET], g.CdMax( SK_MAGNET ), me.magnetT > 0 },
		{ "L1", SKILL_NAMES[SK_CHAOS], me.cd[SK_CHAOS], g.CdMax( SK_CHAOS ), false } };
	for ( int i = 0; i < 4; i++ )
	{
		float x = 1180 + i * 175, y = 940;
		bool ready = sk[i].t <= 0;
		u.Rect( x, y, 160, 100, sk[i].active ? Col( 0.35f, 0.28f, 0.05f, 0.9f ) : C::Panel );
		if ( !ready ) u.Rect( x, y + 100 * ( 1 - sk[i].t / sk[i].max ), 160, 100 * ( sk[i].t / sk[i].max ), Col( 0, 0, 0, 0.55f ) );
		u.Frame( x, y, 160, 100, 2, ready ? C::Accent : C::Dim );
		u.Text( x + 80, y + 42, 28, C::White, sk[i].btn, CENTER );
		u.Text( x + 80, y + 82, 20, ready ? C::White : C::Grey, sk[i].name, CENTER );
	}
	// what □ and ✕ do right now
	{
		const char *a1 = "PATEAR", *a2 = "PASAR";
		if ( g.cfg.sport == SPORT_HOCKEY ) a1 = "DISPARAR";
		if ( g.HeldSport() ) { a1 = g.holder == g.human ? "LANZAR" : "ROBAR"; a2 = g.holder == g.human ? "PASAR" : "ROBAR"; }
		if ( g.Volley() ) { a1 = g.serving && g.holder == g.human ? "SACAR" : "REMATAR"; a2 = "COLOCAR"; }
		char hint[96];
		snprintf( hint, sizeof( hint ), "□ %s     ✕ %s", a1, a2 );
		u.Text( 1520, 925, 22, C::Grey, hint, CENTER );
	}
	if ( g.Volley() )
	{
		int t = g.lastHitter >= 0 ? g.p[g.lastHitter].team : -1;
		if ( g.serving ) u.Textf( 960, 220, 26, C::Accent, CENTER, "Saca el equipo %s", TEAM_NAMES[g.serveTeam] );
		else if ( t >= 0 ) u.Textf( 960, 220, 24, TEAM_COL[t], CENTER, "Toques %s: %d de 3", TEAM_NAMES[t], g.touches[t] );
		if ( g.serving && g.holder == g.human ) u.Text( 960, 860, 40, C::Square, "□ SACAR", CENTER );
	}
	// shot charge
	if ( g.charge > 0 )
	{
		bool full = g.charge >= 0.98f;
		Bar( 760, 960, 400, 24, g.charge, full ? Col( 1.0f, 0.35f, 0.05f ) : C::Accent );
		u.Text( 960, 945, 24, full ? Col( 1.0f, 0.5f, 0.1f ) : C::White, full ? "¡TIRO ESPECIAL!" : "CARGANDO", CENTER );
	}
	// player
	u.Rect( 40, 950, 420, 90, C::Panel );
	u.Rect( 40, 950, 8, 90, TEAM_COL[me.team] );
	u.Text( 70, 990, 26, C::White, names[g.human] );
	Bar( 70, 1008, 360, 12, me.stab / MAX_STAB, me.fallen ? C::Circle : C::Green );
	if ( me.fallen ) u.Text( 960, 640, 44, C::Circle, "¡TE TUMBARON!", CENTER );
	(void)time;
}
