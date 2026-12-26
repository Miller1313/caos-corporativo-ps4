#include "profile.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <algorithm>

Profile g_profile;

const char *SPORT_NAMES[SPORT_COUNT] = { "Fútbol", "Hockey", "Baloncesto", "Voleibol", "Balonmano", "Quemado", "Carrera", "Bandera", "Bolos", "Silla Royale" };
const char *SPORT_DESC[SPORT_COUNT] = {
	"Patea el balón a la portería rival", "Disco sobre hielo de oficina", "Roba, dribla y encesta (2 puntos)",
	"3 toques, sin doble toque", "Lleva el balón en la mano y lánzalo a la portería", "Quema a los rivales; gana el último en pie",
	"Pista gigante con turbos y obstáculos", "Roba la bandera rival y llévala a tu base", "Tumba las papeleras del rival",
	"Sin balón: tumba a todos los rivales" };
const bool SPORT_READY[SPORT_COUNT] = { true, true, true, true, true, true, true, true, true, true };
const char *RULES_NAMES[RULES_COUNT] = { "Clásico", "A puntos", "Caos" };
const char *RULES_DESC[RULES_COUNT] = { "Por tiempo, con desempate y muerte súbita", "Gana el primero en llegar a la meta",
										"Habilidades más rápidas, bots con poderes y eventos" };
const char *DIFF_NAMES[DIFF_COUNT] = { "Fácil", "Normal", "Difícil" };

const CharacterInfo CHARACTERS[] = {
	{ "el_pasante", "El Pasante", 0 }, { "el_de_sistemas", "El de Sistemas", 2500 },
	{ "el_capitan", "El Capitán", 3500 }, { "la_jefa", "La Jefa", 4000 }, { "trabajador", "El Trabajador", 3000 },
	{ "hombre_10", "El Mensajero", 2000 }, { "hombre_11", "El Contador", 2500 }, { "chica_10", "La Diseñadora", 3500 },
	{ "hombre_12", "El Gerente", 4500 }, { "hombre_13", "El Vendedor Estrella", 4500 }, { "hombre_14", "El de Recursos Humanos", 4000 },
	{ "soldado", "El Guardia de Seguridad", 5500 }, { "esqueleto", "El del Archivo Muerto", 7000 } };
const int CHARACTER_COUNT = sizeof( CHARACTERS ) / sizeof( CHARACTERS[0] );

const ChairInfo CHAIRS[] = {
	{ "clasica", "Silla Clásica", 0, 0x161b22, 0x4a5560, 0.5f, false, "La de siempre, fiel y gastada" },
	{ "cuero", "Ejecutiva de Cuero", 1500, 0x5b3a22, 0xc9a227, 0.6f, false, "Para el gerente que llevas dentro" },
	{ "madera", "Madera Vintage", 1800, 0x8c5a32, 0x3a2a1a, 0.3f, false, "Rechina, pero con estilo" },
	{ "rosa", "Rosa Chicle", 2200, 0xff7eb6, 0xffffff, 0.5f, false, "Imposible no verte" },
	{ "neon", "Gamer Neón", 3200, 0x0a0a12, 0x00e5ff, 0.6f, true, "Con luces que no sirven para nada" },
	{ "cromo", "Cromo Total", 4500, 0xd6dde3, 0xffffff, 0.95f, false, "Brilla más que el piso de la oficina" },
	{ "dorada", "Trono Dorado", 8000, 0xd4a017, 0xffe28a, 0.9f, false, "Solo para leyendas del caos corporativo" },
	{ "silla_11", "Ejecutiva Pro", 2800, 0x20242b, 0x9aa3ad, 0.6f, false, "Respaldo alto y ruedas silenciosas" },
	{ "silla_10", "Silla de Ruedas Turbo", 6000, 0x2a2f36, 0xc0c6cc, 0.9f, false, "Rápida, cromada y con estilo" } };
const int CHAIR_COUNT = sizeof( CHAIRS ) / sizeof( CHAIRS[0] );

const ShopItem GOALFX[] = {
	{ "confeti", "Confeti", 0, 0xffffff, "Confeti con los colores del equipo" },
	{ "dorado", "Confeti Dorado", 2000, 0xffd34d, "Lluvia de oro para tus goles" },
	{ "corazones", "Corazones", 2500, 0xff4d7a, "Anota con amor" },
	{ "billetes", "Lluvia de Billetes", 3500, 0x4fbf5a, "Como el día de quincena" },
	{ "fuegos", "Fuegos Artificiales", 5000, 0xff9a3c, "Explosiones de colores en el cielo" } };
const int GOALFX_COUNT = sizeof( GOALFX ) / sizeof( GOALFX[0] );

const ShopItem TRAILS[] = {
	{ "ninguna", "Sin estela", 0, 0x000000, "Discreto" },
	{ "chispas", "Chispas", 1500, 0xffd166, "Chispas doradas al correr" },
	{ "humo", "Humo", 2000, 0xb8c4ce, "Ruedas echando humo" },
	{ "fuego", "Fuego", 3000, 0xff7a1a, "Silla a toda máquina" },
	{ "electrica", "Eléctrica", 3500, 0x00e5ff, "Cortocircuito con estilo" },
	{ "arcoiris", "Arcoíris", 4500, 0xffffffff, "Todos los colores a la vez" } };
const int TRAIL_COUNT = sizeof( TRAILS ) / sizeof( TRAILS[0] );

const LeagueInfo LEAGUES[] = { { "Pasante", 0 }, { "Asistente", 100 }, { "Analista", 250 }, { "Coordinador", 450 },
							   { "Gerente", 700 }, { "Director", 1000 }, { "CEO", 1400 } };
const int LEAGUE_COUNT = sizeof( LEAGUES ) / sizeof( LEAGUES[0] );

const StoryLevel STORY[] = {
	{ "s1", "Contabilidad", SPORT_FOOTBALL, RULES_CLASSIC, DIFF_EASY, 2, 200, "Los contadores juegan con calculadora en mano", 0 },
	{ "s2", "Recursos Humanos", SPORT_BASKETBALL, RULES_CLASSIC, DIFF_EASY, 2, 250, "Te entrevistan en la cancha", 3 },
	{ "s3", "Sistemas", SPORT_HOCKEY, RULES_CLASSIC, DIFF_NORMAL, 2, 300, "Ellos conocen cada cable del cuarto de servidores", 2 },
	{ "s4", "Mercadeo", SPORT_VOLLEYBALL, RULES_CLASSIC, DIFF_NORMAL, 3, 350, "Saben vender cada remate", 1 },
	{ "s5", "Logística", SPORT_HANDBALL, RULES_CLASSIC, DIFF_NORMAL, 2, 400, "Entregan el balón a domicilio", 1 },
	{ "s6", "Ventas", SPORT_DODGEBALL, RULES_POINTS, DIFF_NORMAL, 3, 450, "Te lanzan ofertas… y balonazos", 3 },
	{ "s7", "Mensajería", SPORT_RACE, RULES_POINTS, DIFF_NORMAL, 3, 500, "Nadie corre más rápido en silla", 4 },
	{ "s8", "Seguridad", SPORT_FLAG, RULES_CLASSIC, DIFF_HARD, 3, 550, "Cuidan su bandera con la vida", 2 },
	{ "s9", "Mantenimiento", SPORT_BOWLING, RULES_CLASSIC, DIFF_HARD, 2, 600, "Expertos en tumbar papeleras", 4 },
	{ "s10", "Finanzas", SPORT_BASKETBALL, RULES_CHAOS, DIFF_HARD, 3, 700, "Invierten todo en triples", 1 },
	{ "s11", "Junta Directiva", SPORT_ROYALE, RULES_POINTS, DIFF_HARD, 3, 800, "Solo uno se queda con la silla", 5 },
	{ "s12", "El CEO", SPORT_FOOTBALL, RULES_CHAOS, DIFF_HARD, 3, 1500, "La final: ganarle al jefe de jefes", 2 } };
const int STORY_COUNT = sizeof( STORY ) / sizeof( STORY[0] );

const Achievement ACHIEVEMENTS[] = {
	{ "first", "Primer día de trabajo", "Juega tu primer partido", 100 },
	{ "win1", "Empleado del mes", "Gana un partido", 150 },
	{ "win10", "Ascenso", "Gana 10 partidos", 500 },
	{ "win50", "Gerente general", "Gana 50 partidos", 2000 },
	{ "goals10", "Goleador de pasillo", "Anota 10 goles o puntos", 200 },
	{ "goals100", "Máquina de goles", "Anota 100 goles o puntos", 1500 },
	{ "hat", "Hat-trick", "Anota 3 en un solo partido", 300 },
	{ "pass25", "Trabajo en equipo", "Da 25 pases", 300 },
	{ "steal20", "Recursos inhumanos", "Roba el balón 20 veces", 300 },
	{ "knock25", "Demoledor", "Tumba a 25 rivales de su silla", 400 },
	{ "special", "¡Tiro especial!", "Anota con un tiro especial", 250 },
	{ "allsports", "Todoterreno", "Gana en 5 deportes distintos", 800 },
	{ "rout", "Paliza", "Gana por 5 o más de diferencia", 300 },
	{ "golden", "Sangre fría", "Gana en muerte súbita", 400 },
	{ "tour", "Campeón de la oficina", "Gana un torneo", 1000 },
	{ "shop3", "Comprador compulsivo", "Compra 3 cosas en la tienda", 500 } };
const int ACHIEVEMENT_COUNT = sizeof( ACHIEVEMENTS ) / sizeof( ACHIEVEMENTS[0] );

const int DAILY_REWARDS[7] = { 60, 90, 120, 160, 220, 300, 600 };
const char *ARENA_NAMES[] = { "Oficina Central", "Azotea al Atardecer", "Sala de Servidores", "Cafetería", "Estacionamiento", "Plaza de Mérida", "Parque del Bosque", "Bolera Retro", "Playa Caribe", "Circuito Urbano" };
const char *ARENA_DESC[] = { "Cubículos, papeles y caos corporativo", "Sobre la ciudad, con el sol cayendo", "Noche de neón entre racks parpadeantes",
							  "Mesas, café recién hecho y olor a pan", "Columnas, carros estacionados y luces frías", "Casas coloniales y la Sierra Nevada de fondo",
							  "Pinos, senderos de tierra y un lago con nenúfares",
							  "Neón, arcades y bolos de los años 80",
							  "Arena blanca, mar turquesa y palmeras",
							  "Pista grande con gradas, conos, carros y motos" };
const int ARENA_TOTAL = 9;   // elegibles; el Circuito Urbano (9) es solo para la Carrera

static const char *SAVE_DIR = "/data/caos";
static const char *SAVE_FILE = "/data/caos/perfil.txt";

int CharacterIndex( const std::string &id )
{
	for ( int i = 0; i < CHARACTER_COUNT; i++ ) if ( id == CHARACTERS[i].id ) return i;
	return 0;
}
int ChairIndex( const std::string &id )
{
	for ( int i = 0; i < CHAIR_COUNT; i++ ) if ( id == CHAIRS[i].id ) return i;
	return 0;
}
int ItemIndex( const ShopItem *list, int count, const std::string &id )
{
	for ( int i = 0; i < count; i++ ) if ( id == list[i].id ) return i;
	return 0;
}

// ---------------------------------------------------------------- dates
static std::string DayKey( time_t t )
{
	struct tm tmv;
	localtime_r( &t, &tmv );
	char b[32];
	snprintf( b, sizeof( b ), "%d-%d-%d", tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday );
	return b;
}
static std::string WeekKey( time_t t )
{
	struct tm tmv;
	localtime_r( &t, &tmv );
	int back = ( tmv.tm_wday + 6 ) % 7;
	return "w" + DayKey( t - back * 86400 );
}

// ---------------------------------------------------------------- challenges (same recipe as the phone)
struct ChTemplate { const char *key, *text; int d0, d1, w0, w1; };
static const ChTemplate CH_POOL[] = {
	{ "wins", "Gana %d partido(s)", 1, 2, 6, 10 }, { "matches", "Juega %d partidos", 2, 3, 12, 18 },
	{ "goals", "Anota %d goles o puntos", 3, 6, 20, 35 }, { "passes", "Da %d pases", 4, 8, 25, 40 },
	{ "knocks", "Tumba a %d rivales de su silla", 2, 4, 12, 20 }, { "specials", "Haz %d tiros especiales", 1, 3, 6, 10 },
	{ "steals", "Roba el balón %d veces", 2, 4, 10, 18 }, { "sportWin", "Gana %d partido(s) de %s", 1, 1, 3, 5 } };

struct Seeded
{
	uint32_t h = 2166136261u;
	explicit Seeded( const std::string &s ) { for ( unsigned char c : s ) { h ^= c; h *= 16777619u; } }
	float Next() { h ^= h << 13; h ^= h >> 17; h ^= h << 5; return ( h % 10000 ) / 10000.0f; }
};

static std::vector<Challenge> MakeChallenges( const std::string &key, bool weekly )
{
	Seeded r( key );
	std::vector<int> pool;
	for ( int i = 0; i < (int)( sizeof( CH_POOL ) / sizeof( CH_POOL[0] ) ); i++ ) pool.push_back( i );
	std::vector<int> ready;
	for ( int s = 0; s < SPORT_COUNT; s++ ) if ( SPORT_READY[s] ) ready.push_back( s );
	std::vector<Challenge> out;
	while ( out.size() < 3 && !pool.empty() )
	{
		int k = (int)( r.Next() * pool.size() );
		const ChTemplate &t = CH_POOL[pool[k]];
		pool.erase( pool.begin() + k );
		int a = weekly ? t.w0 : t.d0, b = weekly ? t.w1 : t.d1;
		Challenge c;
		c.key = t.key;
		c.n = a + (int)( r.Next() * ( b - a + 1 ) );
		c.sport = ready[(int)( r.Next() * ready.size() ) % ready.size()];
		char txt[128];
		if ( c.key == "sportWin" ) snprintf( txt, sizeof( txt ), t.text, c.n, SPORT_NAMES[c.sport] );
		else snprintf( txt, sizeof( txt ), t.text, c.n );
		c.text = txt;
		c.reward = ( weekly ? 500 : 100 ) + c.n * ( weekly ? 25 : 30 );
		out.push_back( c );
	}
	return out;
}

void Profile::RefreshChallenges()
{
	time_t now = time( nullptr );
	std::string dk = DayKey( now ), wk = WeekKey( now );
	bool changed = false;
	if ( chDay != dk || daily.empty() ) { chDay = dk; daily = MakeChallenges( dk, false ); changed = true; }
	if ( chWeek != wk || weekly.empty() ) { chWeek = wk; weekly = MakeChallenges( wk, true ); changed = true; }
	if ( changed ) Save();
}

// ---------------------------------------------------------------- daily reward
bool Profile::DailyClaimed() const { return loginLast == DayKey( time( nullptr ) ); }
int Profile::DailyStreakNext() const
{
	time_t now = time( nullptr );
	if ( loginLast == DayKey( now ) ) return loginStreak;
	return loginLast == DayKey( now - 86400 ) ? ( loginStreak % 7 ) + 1 : 1;
}
int Profile::ClaimDaily()
{
	if ( DailyClaimed() ) return 0;
	int s = DailyStreakNext();
	loginLast = DayKey( time( nullptr ) );
	loginStreak = s;
	coins += DAILY_REWARDS[s - 1];
	Save();
	return DAILY_REWARDS[s - 1];
}

// ---------------------------------------------------------------- shop
bool Profile::Owns( const std::vector<std::string> &list, const char *id, int price ) const
{
	return price == 0 || std::find( list.begin(), list.end(), std::string( id ) ) != list.end();
}
bool Profile::OwnsChar( const char *id ) const { return Owns( ownedChars, id, CHARACTERS[CharacterIndex( id )].price ); }
bool Profile::Buy( std::vector<std::string> &list, const char *id, int price )
{
	if ( coins < price ) return false;
	coins -= price;
	bought++;
	list.push_back( id );
	Save();
	return true;
}

int Profile::LeagueIndex() const
{
	int k = 0;
	for ( int i = 0; i < LEAGUE_COUNT; i++ ) if ( lp >= LEAGUES[i].min ) k = i;
	return k;
}

bool Profile::StoryDone( const char *id ) const { return std::find( story.begin(), story.end(), std::string( id ) ) != story.end(); }
int Profile::CompleteStory( const StoryLevel &s )
{
	if ( StoryDone( s.id ) ) return 0;
	story.push_back( s.id );
	coins += s.reward;
	Save();
	return s.reward;
}

static bool TestAchievement( const char *id, const Profile &p, const MatchResult *m, bool win )
{
	const Stats &s = p.stats;
	std::string k = id;
	if ( k == "first" ) return s.matches >= 1;
	if ( k == "win1" ) return s.wins >= 1;
	if ( k == "win10" ) return s.wins >= 10;
	if ( k == "win50" ) return s.wins >= 50;
	if ( k == "goals10" ) return s.goals >= 10;
	if ( k == "goals100" ) return s.goals >= 100;
	if ( k == "hat" ) return m && m->me.goals >= 3;
	if ( k == "pass25" ) return s.passes >= 25;
	if ( k == "steal20" ) return s.steals >= 20;
	if ( k == "knock25" ) return s.knocks >= 25;
	if ( k == "special" ) return s.specialGoals >= 1;
	if ( k == "allsports" ) { int n = 0; for ( int i = 0; i < SPORT_COUNT; i++ ) n += s.sportWins[i] > 0; return n >= 5; }
	if ( k == "rout" ) return m && win && abs( m->score[0] - m->score[1] ) >= 5;
	if ( k == "golden" ) return m && win && m->golden;
	if ( k == "tour" ) return s.tours >= 1;
	if ( k == "shop3" ) return p.bought >= 3;
	return false;
}

std::vector<std::string> Profile::CheckShopAchievements()
{
	std::vector<std::string> out;
	for ( int i = 0; i < ACHIEVEMENT_COUNT; i++ )
	{
		const Achievement &a = ACHIEVEMENTS[i];
		if ( std::find( achieved.begin(), achieved.end(), std::string( a.id ) ) != achieved.end() ) continue;
		if ( TestAchievement( a.id, *this, nullptr, false ) ) { achieved.push_back( a.id ); out.push_back( a.name ); coins += a.reward; }
	}
	if ( !out.empty() ) Save();
	return out;
}

MatchReward Profile::FinishMatch( const MatchResult &r )
{
	MatchReward out;
	Stats &s = stats;
	bool win = r.winner == r.myTeam, tie = r.winner < 0;
	out.win = win; out.tie = tie;
	s.matches++;
	if ( win ) s.wins++; else if ( tie ) s.ties++; else s.losses++;
	s.goals += r.me.goals; s.passes += r.me.passes; s.steals += r.me.steals; s.knocks += r.me.knocks;
	s.specials += r.me.specials; s.specialGoals += r.me.specialGoals;
	if ( win ) s.sportWins[r.sport]++;
	if ( r.tourWon ) s.tours++;

	int c = win ? 120 : tie ? 50 : 25;
	out.base = c;
	c += std::min( 10, r.me.goals ) * 15 + std::min( 5, r.me.knocks ) * 10 + std::min( 10, r.me.passes ) * 5 + r.me.specialGoals * 40;
	float mult = r.difficulty == DIFF_HARD ? 1.3f : r.difficulty == DIFF_EASY ? 0.7f : 1.0f;
	c = (int)( c * mult + 0.5f ) + ( r.tourWon ? 400 : 0 );
	out.bonus = c - out.base;

	int before = LeagueIndex();
	lp = std::max( 0, lp + ( win ? 25 : tie ? 8 : -12 ) );
	int after = LeagueIndex();
	if ( after > before ) { out.promoted = after; c += 300 * after; }
	else if ( after < before ) out.demoted = after;
	out.league = after;
	out.lp = lp;

	RefreshChallenges();
	auto progress = [&]( std::vector<Challenge> &list )
	{
		for ( Challenge &ch : list )
		{
			if ( ch.done ) continue;
			int d = 0;
			if ( ch.key == "wins" ) d = win;
			else if ( ch.key == "matches" ) d = 1;
			else if ( ch.key == "goals" ) d = r.me.goals;
			else if ( ch.key == "passes" ) d = r.me.passes;
			else if ( ch.key == "knocks" ) d = r.me.knocks;
			else if ( ch.key == "specials" ) d = r.me.specials;
			else if ( ch.key == "steals" ) d = r.me.steals;
			else if ( ch.key == "sportWin" ) d = win && r.sport == ch.sport;
			ch.prog += d;
			if ( ch.prog >= ch.n ) { ch.prog = ch.n; ch.done = true; c += ch.reward; out.challenges.push_back( ch.text ); }
		}
	};
	progress( daily );
	progress( weekly );

	for ( int i = 0; i < ACHIEVEMENT_COUNT; i++ )
	{
		const Achievement &a = ACHIEVEMENTS[i];
		if ( std::find( achieved.begin(), achieved.end(), std::string( a.id ) ) != achieved.end() ) continue;
		if ( TestAchievement( a.id, *this, &r, win ) ) { achieved.push_back( a.id ); out.unlocked.push_back( a.name ); c += a.reward; }
	}
	coins += c;
	out.coins = c;
	Save();
	return out;
}

// ---------------------------------------------------------------- save / load (key=value text)
static std::string Join( const std::vector<std::string> &v )
{
	std::string s;
	for ( size_t i = 0; i < v.size(); i++ ) { if ( i ) s += ","; s += v[i]; }
	return s;
}
static std::vector<std::string> Split( const std::string &s, char sep = ',' )
{
	std::vector<std::string> out;
	std::string cur;
	for ( char c : s ) { if ( c == sep ) { if ( !cur.empty() ) out.push_back( cur ); cur.clear(); } else cur += c; }
	if ( !cur.empty() ) out.push_back( cur );
	return out;
}
static std::string ChToStr( const std::vector<Challenge> &v )
{
	std::string s;
	for ( const Challenge &c : v )
	{
		char b[256];
		snprintf( b, sizeof( b ), "%s|%d|%d|%d|%d|%d|%s;", c.key.c_str(), c.n, c.sport, c.prog, c.reward, c.done ? 1 : 0, c.text.c_str() );
		s += b;
	}
	return s;
}
static std::vector<Challenge> StrToCh( const std::string &s )
{
	std::vector<Challenge> out;
	for ( const std::string &item : Split( s, ';' ) )
	{
		std::vector<std::string> f = Split( item, '|' );
		if ( f.size() < 7 ) continue;
		Challenge c;
		c.key = f[0]; c.n = atoi( f[1].c_str() ); c.sport = atoi( f[2].c_str() ); c.prog = atoi( f[3].c_str() );
		c.reward = atoi( f[4].c_str() ); c.done = f[5] == "1"; c.text = f[6];
		if ( c.sport < 0 || c.sport >= SPORT_COUNT ) c.sport = 0;
		out.push_back( c );
	}
	return out;
}

void Profile::Save()
{
	mkdir( SAVE_DIR, 0777 );
	std::string tmp = std::string( SAVE_FILE ) + ".tmp";
	FILE *f = fopen( tmp.c_str(), "w" );
	if ( !f ) return;
	fprintf( f, "coins=%d\nbought=%d\nlp=%d\n", coins, bought, lp );
	fprintf( f, "ownedChars=%s\nownedChairs=%s\nownedFx=%s\nownedTrails=%s\n", Join( ownedChars ).c_str(), Join( ownedChairs ).c_str(),
			 Join( ownedFx ).c_str(), Join( ownedTrails ).c_str() );
	fprintf( f, "character=%s\nchair=%s\nfx=%s\ntrail=%s\n", character.c_str(), chair.c_str(), fx.c_str(), trail.c_str() );
	fprintf( f, "achieved=%s\nstory=%s\nloginLast=%s\nloginStreak=%d\n", Join( achieved ).c_str(), Join( story ).c_str(), loginLast.c_str(), loginStreak );
	fprintf( f, "chDay=%s\nchWeek=%s\ndaily=%s\nweekly=%s\n", chDay.c_str(), chWeek.c_str(), ChToStr( daily ).c_str(), ChToStr( weekly ).c_str() );
	const Stats &s = stats;
	fprintf( f, "stats=%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n", s.matches, s.wins, s.losses, s.ties, s.goals, s.passes, s.steals, s.knocks, s.specials, s.specialGoals, s.tours );
	fprintf( f, "sportWins=" );
	for ( int i = 0; i < SPORT_COUNT; i++ ) fprintf( f, "%s%d", i ? "," : "", s.sportWins[i] );
	const Settings &g = settings;
	fprintf( f, "\nsettings=%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n", g.vibration, g.invertX, g.invertY, g.events, g.names, g.camSpeed,
			 g.minutes, g.rules, g.difficulty, g.sport, g.arena );
	fclose( f );
	rename( tmp.c_str(), SAVE_FILE );
}

void Profile::Load()
{
	FILE *f = fopen( SAVE_FILE, "r" );
	if ( !f ) return;
	char line[4096];
	while ( fgets( line, sizeof( line ), f ) )
	{
		char *eq = strchr( line, '=' );
		if ( !eq ) continue;
		*eq = 0;
		std::string k = line, v = eq + 1;
		while ( !v.empty() && ( v.back() == '\n' || v.back() == '\r' ) ) v.pop_back();
		std::vector<int> n;
		for ( const std::string &x : Split( v ) ) n.push_back( atoi( x.c_str() ) );
		if ( k == "coins" ) coins = atoi( v.c_str() );
		else if ( k == "bought" ) bought = atoi( v.c_str() );
		else if ( k == "lp" ) lp = atoi( v.c_str() );
		else if ( k == "ownedChars" ) ownedChars = Split( v );
		else if ( k == "ownedChairs" ) ownedChairs = Split( v );
		else if ( k == "ownedFx" ) ownedFx = Split( v );
		else if ( k == "ownedTrails" ) ownedTrails = Split( v );
		else if ( k == "character" ) character = v;
		else if ( k == "chair" ) chair = v;
		else if ( k == "fx" ) fx = v;
		else if ( k == "trail" ) trail = v;
		else if ( k == "achieved" ) achieved = Split( v );
		else if ( k == "story" ) story = Split( v );
		else if ( k == "loginLast" ) loginLast = v;
		else if ( k == "loginStreak" ) loginStreak = atoi( v.c_str() );
		else if ( k == "chDay" ) chDay = v;
		else if ( k == "chWeek" ) chWeek = v;
		else if ( k == "daily" ) daily = StrToCh( v );
		else if ( k == "weekly" ) weekly = StrToCh( v );
		else if ( k == "stats" && n.size() >= 11 )
		{
			Stats &s = stats;
			s.matches = n[0]; s.wins = n[1]; s.losses = n[2]; s.ties = n[3]; s.goals = n[4]; s.passes = n[5];
			s.steals = n[6]; s.knocks = n[7]; s.specials = n[8]; s.specialGoals = n[9]; s.tours = n[10];
		}
		else if ( k == "sportWins" ) for ( size_t i = 0; i < n.size() && i < SPORT_COUNT; i++ ) stats.sportWins[i] = n[i];
		else if ( k == "settings" && n.size() >= 10 )
		{
			Settings &g = settings;
			g.vibration = n[0]; g.invertX = n[1]; g.invertY = n[2]; g.events = n[3]; g.names = n[4];
			g.camSpeed = n[5] < 1 || n[5] > 5 ? 3 : n[5];
			g.minutes = n[6] < 1 || n[6] > 10 ? 3 : n[6];
			g.rules = n[7] < 0 || n[7] >= RULES_COUNT ? 0 : n[7];
			g.difficulty = n[8] < 0 || n[8] >= DIFF_COUNT ? 1 : n[8];
			g.sport = n[9] < 0 || n[9] >= SPORT_COUNT || !SPORT_READY[n[9]] ? 0 : n[9];
			if ( n.size() >= 11 ) g.arena = n[10] < -1 || n[10] >= ARENA_TOTAL ? 0 : n[10];
		}
	}
	fclose( f );
	if ( !OwnsChar( character.c_str() ) ) character = "el_pasante";
}
