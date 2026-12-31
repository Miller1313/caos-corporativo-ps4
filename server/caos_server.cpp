// Caos Corporativo: online server (Linux).
// Runs the real matches (the same game code as the PS4), so everybody sees the same and nobody can cheat.
// Public queue: up to 6 players per match; if nobody else comes in 20 seconds, bots fill the empty places.
//
// Build:  g++ -O2 -std=c++17 -I../src caos_server.cpp ../src/game.cpp ../src/game_modes.cpp
//             ../src/game_sports.cpp ../src/game_traps.cpp ../src/playa.cpp ../src/circuito.cpp -o caos_server
// Run:    ./caos_server [port]      (default 7777, UDP)
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include <csignal>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>
#include <memory>
#include <type_traits>
#include <vector>
#include "net_proto.h"

static_assert( std::is_trivially_copyable<Game>::value, "Game is sent as raw bytes" );

static double Now()
{
	timeval tv;
	gettimeofday( &tv, nullptr );
	return tv.tv_sec + tv.tv_usec * 1e-6;
}

static void Log( const char *fmt, ... ) __attribute__( ( format( printf, 1, 2 ) ) );
static void Log( const char *fmt, ... )
{
	time_t t = time( nullptr );
	char ts[32];
	strftime( ts, sizeof( ts ), "%Y-%m-%d %H:%M:%S", localtime( &t ) );
	printf( "[%s] ", ts );
	va_list a;
	va_start( a, fmt );
	vprintf( fmt, a );
	va_end( a );
	printf( "\n" );
	fflush( stdout );
}

struct Client
{
	uint32_t session = 0;
	sockaddr_in addr {};
	double lastSeen = 0;
	int8_t character = -1, chair = -1;
	char name[NET_NAME] = "";
	int match = -1, slot = -1;     // match id index into s_matches, or -1
	bool queued = false;
	bool started = false;          // it already sent input for its match (START arrived)
	NetInputPk in {};
	uint8_t lastEdges[EDGE_COUNT] = {};
	uint32_t ack = 0;
	double nextLobby = 0, nextStart = 0;
};

struct Match
{
	uint32_t id = 0;
	Game g;
	uint32_t client[PLAYER_COUNT] = {};   // session of each connection, 0 = empty / left
	NetStart start {};
	std::vector<uint8_t> ring[NET_RING];
	uint32_t ringSeq[NET_RING] = {};
	uint32_t seq = 0;
	struct Ev { uint32_t seq; GameEvents ev; };
	Ev evs[4];
	int evN = 0;
	uint32_t evSeq = 0;
	double endAt = 0;
	int tick = 0;
};

static int s_sock = -1;
static std::map<uint32_t, Client> s_clients;
static std::map<uint32_t, std::unique_ptr<Match>> s_matches;
static std::vector<uint32_t> s_queue;
static double s_queueSince = 0;
static uint32_t s_nextMatch = 1;
static volatile bool s_run = true;
static double s_fill = NET_FILL_SECONDS;   // seconds of waiting before the bots fill the match

static double s_bytesOut = 0;
static void Send( const sockaddr_in &to, const void *d, size_t n )
{
	s_bytesOut += n + 28;
	sendto( s_sock, d, n, 0, (const sockaddr *)&to, sizeof( to ) );
}

static void SendEnd( const Client &c )
{
	uint8_t t = PK_END;
	Send( c.addr, &t, 1 );
}

static bool Interesting( const GameEvents &e )
{
	return e.kicked || e.goal || e.whistle || e.ended || e.special || e.knocked >= 0 || e.skillUser >= 0 || e.eventStarted != EV_NONE ||
		   e.modePoint || e.eliminated >= 0 || e.roundEnd || e.teN > 0 || e.steal || e.cartHit || e.kicker >= 0;
}

static void LeaveMatch( Client &c )
{
	auto it = s_matches.find( (uint32_t)c.match );
	if ( it != s_matches.end() && c.slot >= 0 )
	{
		Match &m = *it->second;
		if ( m.client[c.slot] == c.session )
		{
			m.client[c.slot] = 0;
			m.g.NetLeave( c.slot );
			Log( "partida %u: %s salió (lo reemplaza un bot)", m.id, c.name );
		}
	}
	c.match = -1;
	c.slot = -1;
	c.started = false;
}

static void RemoveFromQueue( uint32_t session )
{
	for ( size_t k = 0; k < s_queue.size(); k++ )
		if ( s_queue[k] == session ) { s_queue.erase( s_queue.begin() + k ); break; }
	auto it = s_clients.find( session );
	if ( it != s_clients.end() ) it->second.queued = false;
}

static void StartMatch()
{
	int n = (int)s_queue.size() < PLAYER_COUNT ? (int)s_queue.size() : PLAYER_COUNT;
	std::unique_ptr<Match> mp( new Match );
	Match &m = *mp;
	m.id = s_nextMatch++;
	MatchConfig c;
	c.online = true;
	c.sport = rand() % SPORT_COUNT;
	if ( getenv( "CAOS_SPORT" ) ) c.sport = atoi( getenv( "CAOS_SPORT" ) ) % SPORT_COUNT;   // to test one sport
	c.arena = rand() % 9;          // the 9 scenarios you can pick (Game::Start moves Bandera to the beach and the race to the circuit)
	c.minutes = 3;
	c.rules = RULES_CLASSIC;
	c.difficulty = DIFF_NORMAL;
	c.events = true;
	c.humanTeam = TEAM_RED;
	memset( &m.start, 0, sizeof( m.start ) );
	m.start.type = PK_START;
	m.start.matchId = m.id;
	for ( int i = 0; i < PLAYER_COUNT; i++ ) snprintf( m.start.names[i], NET_NAME, "Bot" );
	// connection = player index; the people who join alternate red and blue
	static const int ORDER[PLAYER_COUNT] = { 0, 3, 1, 4, 2, 5 };
	for ( int k = 0; k < n; k++ )
	{
		uint32_t ses = s_queue[k];
		Client &cl = s_clients[ses];
		int idx = ORDER[k];
		m.client[idx] = ses;
		c.netChar[idx] = cl.character >= 0 ? cl.character : 0;
		c.netChair[idx] = cl.chair >= 0 ? cl.chair : 0;
		memcpy( m.start.names[idx], cl.name, NET_NAME );
		m.start.names[idx][NET_NAME - 1] = 0;
		cl.queued = false;
		cl.match = (int)m.id;
		cl.slot = idx;
		cl.started = false;
		cl.ack = 0;
		cl.nextStart = 0;
		memset( cl.lastEdges, 0, sizeof( cl.lastEdges ) );
		memset( &cl.in, 0, sizeof( cl.in ) );
	}
	s_queue.erase( s_queue.begin(), s_queue.begin() + n );
	s_queueSince = s_queue.empty() ? 0 : Now();
	m.start.cfg = c;
	m.g.Start( c );
	Log( "partida %u empieza: deporte %d, escenario %d, %d jugadores reales", m.id, c.sport, m.g.cfg.arena, n );
	s_matches[m.id] = std::move( mp );
}

static void SendSnapshot( Match &m )
{
	m.seq++;
	int r = m.seq % NET_RING;
	m.ring[r].resize( sizeof( Game ) );
	memcpy( m.ring[r].data(), (const void *)&m.g, sizeof( Game ) );
	m.ringSeq[r] = m.seq;
	std::vector<uint8_t> diff( sizeof( Game ) ), msg;
	msg.reserve( 4096 );
	for ( int s = 0; s < PLAYER_COUNT; s++ )
	{
		if ( !m.client[s] ) continue;
		auto it = s_clients.find( m.client[s] );
		if ( it == s_clients.end() ) continue;
		Client &c = it->second;
		uint32_t base = 0;
		if ( c.ack && c.ack < m.seq && m.seq - c.ack < NET_RING - 2 && m.ringSeq[c.ack % NET_RING] == c.ack ) base = c.ack;
		msg.clear();
		msg.push_back( (uint8_t)m.evN );
		for ( int k = 0; k < m.evN; k++ )
		{
			const uint8_t *sb = (const uint8_t *)&m.evs[k].seq;
			msg.insert( msg.end(), sb, sb + 4 );
			Net::Rle( (const uint8_t *)&m.evs[k].ev, sizeof( GameEvents ), msg );
		}
		if ( base ) Net::Xor( diff.data(), m.ring[r].data(), m.ring[base % NET_RING].data(), diff.size() );
		else memcpy( diff.data(), m.ring[r].data(), diff.size() );
		Net::Rle( diff.data(), diff.size(), msg );
		if ( msg.size() > 32 * NET_CHUNK || msg.size() > 65535 ) continue;
		int parts = (int)( ( msg.size() + NET_CHUNK - 1 ) / NET_CHUNK );
		uint8_t pk[sizeof( NetSnapHead ) + NET_CHUNK];
		for ( int p = 0; p < parts; p++ )
		{
			NetSnapHead h;
			h.type = PK_SNAP;
			h.matchId = m.id;
			h.seq = m.seq;
			h.base = base;
			h.part = (uint8_t)p;
			h.parts = (uint8_t)parts;
			h.total = (uint16_t)msg.size();
			size_t off = (size_t)p * NET_CHUNK, len = msg.size() - off < NET_CHUNK ? msg.size() - off : NET_CHUNK;
			memcpy( pk, &h, sizeof( h ) );
			memcpy( pk + sizeof( h ), msg.data() + off, len );
			Send( c.addr, pk, sizeof( h ) + len );
		}
	}
}

static void OnPacket( const uint8_t *buf, int n, const sockaddr_in &from )
{
	double now = Now();
	if ( buf[0] == PK_JOIN && n >= (int)sizeof( NetJoin ) )
	{
		NetJoin j;
		memcpy( &j, buf, sizeof( j ) );
		if ( j.version != NET_VERSION || j.gameSize != sizeof( Game ) )
		{
			uint8_t t = PK_BADVER;
			Send( from, &t, 1 );
			return;
		}
		if ( !j.session ) return;
		bool isNew = s_clients.find( j.session ) == s_clients.end();
		if ( isNew && s_clients.size() > 2000 ) return;   // protection against floods
		Client &c = s_clients[j.session];
		c.session = j.session;
		c.addr = from;
		c.lastSeen = now;
		c.character = j.character;
		c.chair = j.chair;
		memcpy( c.name, j.name, NET_NAME );
		c.name[NET_NAME - 1] = 0;
		for ( char *p = c.name; *p; p++ ) if ( (unsigned char)*p < 32 ) *p = ' ';
		if ( c.match >= 0 )
		{
			// still in a match: it did not get START, send it again
			auto it = s_matches.find( (uint32_t)c.match );
			if ( it != s_matches.end() && !c.started ) { NetStart st = it->second->start; st.slot = (uint8_t)c.slot; Send( c.addr, &st, sizeof( st ) ); }
			else if ( it == s_matches.end() || c.started ) { LeaveMatch( c ); }   // it came back to search again
		}
		if ( c.match < 0 && !c.queued )
		{
			c.queued = true;
			s_queue.push_back( c.session );
			if ( s_queue.size() == 1 ) s_queueSince = now;
			if ( isNew ) Log( "%s busca partida (%d en cola)", c.name, (int)s_queue.size() );
		}
		return;
	}
	if ( buf[0] == PK_LEAVE && n >= 5 )
	{
		uint32_t ses;
		memcpy( &ses, buf + 1, 4 );
		auto it = s_clients.find( ses );
		if ( it == s_clients.end() || it->second.addr.sin_addr.s_addr != from.sin_addr.s_addr ) return;
		RemoveFromQueue( ses );
		LeaveMatch( it->second );
		s_clients.erase( it );
		return;
	}
	if ( buf[0] == PK_INPUT && n >= (int)sizeof( NetInputPk ) )
	{
		NetInputPk p;
		memcpy( &p, buf, sizeof( p ) );
		auto it = s_clients.find( p.session );
		if ( it == s_clients.end() ) return;
		Client &c = it->second;
		if ( c.match < 0 || p.matchId != (uint32_t)c.match ) { SendEnd( c ); return; }
		c.addr = from;
		c.lastSeen = now;
		c.started = true;
		c.in = p;
		if ( p.ack > c.ack ) c.ack = p.ack;
	}
}

static void Tick( double now, float dt )
{
	// clients that stopped answering
	for ( auto it = s_clients.begin(); it != s_clients.end(); )
	{
		Client &c = it->second;
		double quiet = now - c.lastSeen;
		if ( ( c.queued && quiet > 4 ) || ( c.match >= 0 && quiet > 6 ) || ( !c.queued && c.match < 0 && quiet > 10 ) )
		{
			if ( c.queued ) RemoveFromQueue( c.session );
			if ( c.match >= 0 ) LeaveMatch( c );
			it = s_clients.erase( it );
		}
		else ++it;
	}

	// public queue
	if ( !s_queue.empty() )
	{
		if ( s_queueSince <= 0 ) s_queueSince = now;
		if ( (int)s_queue.size() >= PLAYER_COUNT || now - s_queueSince >= s_fill ) StartMatch();
	}
	for ( uint32_t ses : s_queue )
	{
		Client &c = s_clients[ses];
		if ( now < c.nextLobby ) continue;
		c.nextLobby = now + 0.5;
		NetLobby l;
		l.type = PK_LOBBY;
		l.queued = (uint8_t)( s_queue.size() > 255 ? 255 : s_queue.size() );
		int left = (int)( s_fill - ( now - s_queueSince ) + 0.99 );
		l.secondsLeft = (uint8_t)( left < 0 ? 0 : left );
		l.online = (uint16_t)( s_clients.size() > 65535 ? 65535 : s_clients.size() );
		l.matches = (uint16_t)s_matches.size();
		Send( c.addr, &l, sizeof( l ) );
	}

	// matches
	for ( auto it = s_matches.begin(); it != s_matches.end(); )
	{
		Match &m = *it->second;
		PadInput ins[PLAYER_COUNT];
		float yaws[PLAYER_COUNT] = {};
		int humans = 0;
		for ( int s = 0; s < PLAYER_COUNT; s++ )
		{
			if ( !m.client[s] ) continue;
			auto ci = s_clients.find( m.client[s] );
			if ( ci == s_clients.end() ) { m.client[s] = 0; m.g.NetLeave( s ); continue; }
			Client &c = ci->second;
			humans++;
			if ( !c.started && now >= c.nextStart )
			{
				NetStart st = m.start;
				st.slot = (uint8_t)s;
				Send( c.addr, &st, sizeof( st ) );
				c.nextStart = now + 0.25;
			}
			const NetInputPk &p = c.in;
			PadInput &in = ins[s];
			in.lx = p.lx / 127.0f;
			in.ly = p.ly / 127.0f;
			in.kickHeld = p.held & 1;
			bool e[EDGE_COUNT];
			for ( int k = 0; k < EDGE_COUNT; k++ ) { e[k] = p.edges[k] != c.lastEdges[k]; c.lastEdges[k] = p.edges[k]; }
			in.lob = e[EDGE_LOB]; in.pass = e[EDGE_PASS]; in.boost = e[EDGE_BOOST]; in.switchPlayer = e[EDGE_SWITCH];
			in.skill[0] = e[EDGE_SKILL0]; in.skill[1] = e[EDGE_SKILL1]; in.skill[2] = e[EDGE_SKILL2];
			in.left = e[EDGE_LEFT]; in.right = e[EDGE_RIGHT];
			yaws[s] = p.camYaw / 10000.0f;
		}
		GameEvents ev = m.g.UpdateNet( ins, yaws, dt );
		if ( Interesting( ev ) )
		{
			if ( m.evN == 4 ) { for ( int k = 0; k < 3; k++ ) m.evs[k] = m.evs[k + 1]; m.evN = 3; }
			m.evs[m.evN].seq = ++m.evSeq;
			m.evs[m.evN].ev = ev;
			m.evN++;
		}
		if ( ev.ended && m.endAt <= 0 ) { m.endAt = now + 8; Log( "partida %u terminó %d-%d", m.id, m.g.score[0], m.g.score[1] ); }
		if ( ++m.tick % 3 == 0 ) SendSnapshot( m );   // 20 times a second; the PS4 moves things in between
		bool over = ( m.endAt > 0 && now >= m.endAt ) || humans == 0;
		if ( over )
		{
			for ( int s = 0; s < PLAYER_COUNT; s++ )
			{
				auto ci = s_clients.find( m.client[s] );
				if ( m.client[s] && ci != s_clients.end() ) { SendEnd( ci->second ); ci->second.match = -1; ci->second.slot = -1; }
			}
			if ( humans == 0 && m.endAt <= 0 ) Log( "partida %u cerrada: no quedan jugadores", m.id );
			it = s_matches.erase( it );
		}
		else ++it;
	}
}

static void WriteStatus()
{
	// for the update script: it only restarts the server when no match is being played
	FILE *f = fopen( "/tmp/caos_status", "w" );
	if ( !f ) return;
	fprintf( f, "%d %d %d\n", (int)s_matches.size(), (int)s_queue.size(), (int)s_clients.size() );
	fclose( f );
}

int main( int argc, char **argv )
{
	int port = argc > 1 ? atoi( argv[1] ) : NET_PORT;
	signal( SIGINT, []( int ) { s_run = false; } );
	signal( SIGTERM, []( int ) { s_run = false; } );
	srand( (unsigned)time( nullptr ) );
	if ( getenv( "CAOS_FILL" ) ) s_fill = atof( getenv( "CAOS_FILL" ) );
	s_sock = socket( AF_INET, SOCK_DGRAM, 0 );
	if ( s_sock < 0 ) { perror( "socket" ); return 1; }
	int big = 4 << 20;
	setsockopt( s_sock, SOL_SOCKET, SO_SNDBUF, &big, sizeof( big ) );
	setsockopt( s_sock, SOL_SOCKET, SO_RCVBUF, &big, sizeof( big ) );
	sockaddr_in a {};
	a.sin_family = AF_INET;
	a.sin_port = htons( (uint16_t)port );
	a.sin_addr.s_addr = INADDR_ANY;
	if ( bind( s_sock, (sockaddr *)&a, sizeof( a ) ) < 0 ) { perror( "bind" ); return 1; }
	fcntl( s_sock, F_SETFL, O_NONBLOCK );
	Log( "Servidor de Caos Corporativo listo en el puerto UDP %d (versión de red %d, estado %d bytes)", port, NET_VERSION, (int)sizeof( Game ) );

	const double step = 1.0 / 60.0;
	double next = Now(), nextStatus = 0, nextReport = Now() + 60, reportFrom = Now();
	uint8_t buf[2048];
	while ( s_run )
	{
		for ( int guard = 0; guard < 4096; guard++ )
		{
			sockaddr_in from;
			socklen_t fl = sizeof( from );
			int n = (int)recvfrom( s_sock, buf, sizeof( buf ), 0, (sockaddr *)&from, &fl );
			if ( n <= 0 ) break;
			OnPacket( buf, n, from );
		}
		double now = Now();
		if ( now >= next )
		{
			int steps = 0;
			while ( now >= next && steps < 4 ) { Tick( now, (float)step ); next += step; steps++; }
			if ( now - next > 0.5 ) next = now;   // the machine was busy: do not try to catch up forever
		}
		if ( now >= nextStatus ) { WriteStatus(); nextStatus = now + 5; }
		if ( now >= nextReport )
		{
			if ( !s_matches.empty() || !s_queue.empty() )
				Log( "%d partidas, %d en cola, %d conectados, salida %.1f KB/s", (int)s_matches.size(), (int)s_queue.size(), (int)s_clients.size(), s_bytesOut / 1024.0 / ( now - reportFrom ) );
			s_bytesOut = 0; reportFrom = now; nextReport = now + 60;
		}
		double wait = next - Now();
		if ( wait > 0.002 ) usleep( (useconds_t)( ( wait > 0.004 ? 0.004 : wait ) * 1e6 ) );
	}
	for ( auto &kv : s_clients ) SendEnd( kv.second );
	Log( "Servidor detenido" );
	return 0;
}
