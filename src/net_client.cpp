// Online client: UDP with the PS4 network library (or plain sockets when it builds on a PC to test).
#include "net_client.h"
#include "net_proto.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <type_traits>

static_assert( std::is_trivially_copyable<Game>::value, "Game is sent as raw bytes" );

#ifdef CAOS_PS4
#include <orbis/Net.h>
#include <orbis/libkernel.h>
namespace
{
struct Addr { uint8_t len, family; uint16_t port; uint32_t ip; uint8_t zero[8]; };
int s_sock = -1;
Addr s_addr;
bool s_netInit = false;
uint64_t NowUs() { return sceKernelGetProcessTime(); }
bool SockOpen( const char *ip, int port )
{
	if ( !s_netInit ) { sceNetInit(); sceNetPoolCreate( "caosnet", 64 * 1024, 0 ); s_netInit = true; }
	memset( &s_addr, 0, sizeof( s_addr ) );
	s_addr.len = sizeof( s_addr );
	s_addr.family = ORBIS_NET_AF_INET;
	s_addr.port = sceNetHtons( (uint16_t)port );
	if ( sceNetInetPton( ORBIS_NET_AF_INET, ip, &s_addr.ip ) != 1 ) return false;
	s_sock = sceNetSocket( "caos_online", ORBIS_NET_AF_INET, ORBIS_NET_SOCK_DGRAM, 0 );
	if ( s_sock < 0 ) return false;
	int one = 1;
	sceNetSetsockopt( s_sock, 0xffff, 0x1200, &one, sizeof( one ) );   // SOL_SOCKET, SO_NBIO: never wait
	return true;
}
void SockClose() { if ( s_sock >= 0 ) sceNetSocketClose( s_sock ); s_sock = -1; }
void SockSend( const void *d, size_t n ) { if ( s_sock >= 0 ) sceNetSendto( s_sock, d, n, 0, (const OrbisNetSockaddr *)&s_addr, sizeof( s_addr ) ); }
int SockRecv( void *d, size_t n )
{
	if ( s_sock < 0 ) return -1;
	Addr from;
	OrbisNetSocklen_t fl = sizeof( from );
	int r = sceNetRecvfrom( s_sock, d, n, 0x80 /* MSG_DONTWAIT */, (OrbisNetSockaddr *)&from, &fl );
	if ( r <= 0 ) return -1;
	if ( from.ip != s_addr.ip ) return -1;   // only the server
	return r;
}
FILE *OpenConfig()
{
	FILE *f = fopen( "/data/caos/online.txt", "r" );
	if ( !f ) f = fopen( "/app0/assets/online.txt", "r" );
	return f;
}
}
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
namespace
{
int s_sock = -1;
sockaddr_in s_addr;
uint64_t NowUs() { timeval tv; gettimeofday( &tv, nullptr ); return (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec; }
bool SockOpen( const char *ip, int port )
{
	memset( &s_addr, 0, sizeof( s_addr ) );
	s_addr.sin_family = AF_INET;
	s_addr.sin_port = htons( (uint16_t)port );
	if ( inet_pton( AF_INET, ip, &s_addr.sin_addr ) != 1 ) return false;
	s_sock = socket( AF_INET, SOCK_DGRAM, 0 );
	if ( s_sock < 0 ) return false;
	fcntl( s_sock, F_SETFL, O_NONBLOCK );
	return true;
}
void SockClose() { if ( s_sock >= 0 ) close( s_sock ); s_sock = -1; }
void SockSend( const void *d, size_t n ) { if ( s_sock >= 0 ) sendto( s_sock, d, n, 0, (const sockaddr *)&s_addr, sizeof( s_addr ) ); }
int SockRecv( void *d, size_t n )
{
	if ( s_sock < 0 ) return -1;
	int r = (int)recv( s_sock, d, n, 0 );
	return r > 0 ? r : -1;
}
FILE *OpenConfig()
{
	const char *e = getenv( "CAOS_ONLINE" );
	FILE *f = e ? fopen( e, "r" ) : nullptr;
	if ( !f ) f = fopen( "assets/online.txt", "r" );
	return f;
}
}
#endif

namespace
{
using namespace Online;
Status s_st;
uint32_t s_session = 0;
NetJoin s_join;
float s_joinT = 0;
// match
bool s_haveStart = false, s_startTaken = false;
NetStart s_start;
uint32_t s_matchId = 0;
uint8_t s_edges[EDGE_COUNT] = {};
// received states
std::vector<uint8_t> s_ring[NET_RING];
uint32_t s_ringSeq[NET_RING] = {};
uint32_t s_ack = 0, s_applied = 0;
std::vector<uint8_t> s_newest;     // state not yet copied into the game
bool s_newPending = false;
// a state that comes in several parts
uint32_t s_asmSeq = 0, s_asmBase = 0;
uint32_t s_asmMask = 0;
int s_asmParts = 0, s_asmTotal = 0;
std::vector<uint8_t> s_asm;
// events
uint32_t s_evDone = 0;
std::vector<GameEvents> s_evs;

void Fail( const char *msg )
{
	s_st.state = FAILED;
	snprintf( s_st.error, sizeof( s_st.error ), "%s", msg );
	SockClose();
}

bool ReadServer( char *ip, int &port )
{
	FILE *f = OpenConfig();
	if ( !f ) return false;
	char line[128];
	bool ok = false;
	while ( fgets( line, sizeof( line ), f ) )
	{
		char *p = line;
		while ( *p == ' ' || *p == '\t' ) p++;
		if ( *p == '#' || *p == '\r' || *p == '\n' || !*p ) continue;
		char host[64] = "";
		int pt = NET_PORT;
		if ( sscanf( p, "%63[0-9.]:%d", host, &pt ) >= 1 && host[0] )
		{
			snprintf( ip, 64, "%s", host );
			port = pt;
			ok = true;
		}
		break;
	}
	fclose( f );
	return ok;
}

void Decode( const NetSnapHead &h )
{
	const uint8_t *d = s_asm.data();
	size_t n = (size_t)s_asmTotal, i = 0;
	if ( n < 1 ) return;
	int evN = d[i++];
	std::vector<std::pair<uint32_t, GameEvents>> evs;
	for ( int k = 0; k < evN; k++ )
	{
		if ( i + 4 > n ) return;
		uint32_t es;
		memcpy( &es, d + i, 4 );
		i += 4;
		GameEvents ev;
		size_t used = Net::Unrle( d + i, n - i, (uint8_t *)&ev, sizeof( ev ) );
		if ( !used ) return;
		i += used;
		evs.push_back( { es, ev } );
	}
	// the state: difference to a state we already have
	const uint8_t *base = nullptr;
	if ( h.base )
	{
		int b = h.base % NET_RING;
		if ( s_ringSeq[b] != h.base || s_ring[b].size() != sizeof( Game ) ) return;   // we do not have it: wait for the next one
		base = s_ring[b].data();
	}
	std::vector<uint8_t> st( sizeof( Game ) );
	if ( !Net::Unrle( d + i, n - i, st.data(), st.size() ) ) return;
	if ( base ) for ( size_t k = 0; k < st.size(); k++ ) st[k] ^= base[k];
	int r = h.seq % NET_RING;
	s_ring[r] = st;
	s_ringSeq[r] = h.seq;
	if ( h.seq > s_ack ) s_ack = h.seq;
	if ( h.seq > s_applied ) { s_newest = st; s_newPending = true; s_applied = h.seq; }
	for ( auto &e : evs )
		if ( e.first > s_evDone ) { s_evs.push_back( e.second ); }
	for ( auto &e : evs ) if ( e.first > s_evDone ) s_evDone = e.first;
}

void OnSnap( const uint8_t *buf, int n )
{
	if ( n < (int)sizeof( NetSnapHead ) ) return;
	NetSnapHead h;
	memcpy( &h, buf, sizeof( h ) );
	if ( h.matchId != s_matchId || h.parts == 0 || h.parts > 32 || h.part >= h.parts ) return;
	if ( h.seq <= s_applied && h.seq <= s_ack ) return;   // old
	if ( h.seq != s_asmSeq )
	{
		if ( h.seq < s_asmSeq ) return;
		s_asmSeq = h.seq; s_asmBase = h.base; s_asmMask = 0; s_asmParts = h.parts; s_asmTotal = h.total;
		s_asm.assign( h.total, 0 );
	}
	size_t off = (size_t)h.part * NET_CHUNK, len = (size_t)n - sizeof( h );
	if ( off + len > s_asm.size() ) return;
	memcpy( s_asm.data() + off, buf + sizeof( h ), len );
	s_asmMask |= 1u << h.part;
	if ( s_asmMask == ( s_asmParts >= 32 ? 0xffffffffu : ( 1u << s_asmParts ) - 1 ) ) { Decode( h ); s_asmMask = 0; s_asmSeq = h.seq; }
}
}

namespace Online
{
bool Begin( int character, int chair, const char *name )
{
	Leave();
	s_st = Status();
	char ip[64] = "";
	int port = NET_PORT;
	if ( !ReadServer( ip, port ) ) { Fail( "Falta la dirección del servidor (assets/online.txt)" ); return false; }
	snprintf( s_st.server, sizeof( s_st.server ), "%s:%d", ip, port );
	if ( !SockOpen( ip, port ) ) { Fail( "No se pudo abrir la conexión de red. ¿La PS4 tiene internet?" ); return false; }
	if ( !s_session ) s_session = (uint32_t)( NowUs() * 2654435761u ) ^ (uint32_t)rand() | 1u;
	memset( &s_join, 0, sizeof( s_join ) );
	s_join.type = PK_JOIN;
	s_join.version = NET_VERSION;
	s_join.gameSize = sizeof( Game );
	s_join.session = s_session;
	s_join.character = (int8_t)character;
	s_join.chair = (int8_t)chair;
	snprintf( s_join.name, sizeof( s_join.name ), "%s", name && name[0] ? name : "Jugador" );
	s_joinT = 0;
	s_haveStart = s_startTaken = false;
	s_matchId = 0;
	memset( s_edges, 0, sizeof( s_edges ) );
	for ( int k = 0; k < NET_RING; k++ ) { s_ring[k].clear(); s_ringSeq[k] = 0; }
	s_ack = s_applied = 0;
	s_newPending = false;
	s_asmSeq = 0; s_asmMask = 0;
	s_evDone = 0;
	s_evs.clear();
	s_st.state = SEARCHING;
	return true;
}

void Leave()
{
	if ( s_sock >= 0 )
	{
		uint8_t pk[5] = { PK_LEAVE };
		memcpy( pk + 1, &s_session, 4 );
		for ( int k = 0; k < 3; k++ ) SockSend( pk, sizeof( pk ) );
	}
	SockClose();
	s_st.state = OFF;
}

void Pump( float dt )
{
	if ( s_st.state != SEARCHING && s_st.state != PLAYING ) return;
	s_st.sinceServer += dt;
	if ( s_st.state == SEARCHING )
	{
		s_joinT -= dt;
		if ( s_joinT <= 0 ) { SockSend( &s_join, sizeof( s_join ) ); s_joinT = 0.8f; }
		if ( s_st.sinceServer > 8 ) { Fail( "El servidor no responde. Puede estar apagado o sin internet." ); return; }
	}
	else if ( s_st.sinceServer > 6 ) { Fail( "Se perdió la conexión con el servidor" ); return; }

	static uint8_t buf[2048];
	for ( int guard = 0; guard < 256; guard++ )
	{
		int n = SockRecv( buf, sizeof( buf ) );
		if ( n <= 0 ) break;
		s_st.sinceServer = 0;
		switch ( buf[0] )
		{
		case PK_LOBBY:
			if ( n >= (int)sizeof( NetLobby ) && s_st.state == SEARCHING )
			{
				NetLobby l;
				memcpy( &l, buf, sizeof( l ) );
				s_st.queued = l.queued; s_st.secondsLeft = l.secondsLeft; s_st.online = l.online; s_st.matches = l.matches;
			}
			break;
		case PK_START:
			if ( n >= (int)sizeof( NetStart ) && !s_haveStart )
			{
				memcpy( &s_start, buf, sizeof( s_start ) );
				s_start.cfg.online = true;
				s_matchId = s_start.matchId;
				s_haveStart = true;
				s_st.state = PLAYING;
			}
			break;
		case PK_SNAP:
			if ( s_st.state == PLAYING ) OnSnap( buf, n );
			break;
		case PK_BADVER:
			Fail( "Tu versión del juego no es la misma del servidor. Descarga e instala la última versión." );
			return;
		case PK_END:
			if ( s_st.state == PLAYING ) { Fail( "El servidor cerró la partida" ); return; }
			break;
		}
	}
}

const Status &Get() { return s_st; }

bool TakeStart( MatchConfig &cfg, int &slot, char names[PLAYER_COUNT][16] )
{
	if ( !s_haveStart || s_startTaken ) return false;
	s_startTaken = true;
	cfg = s_start.cfg;
	slot = s_start.slot;
	for ( int i = 0; i < PLAYER_COUNT; i++ )
	{
		memcpy( names[i], s_start.names[i], 16 );
		names[i][15] = 0;
	}
	return true;
}

void SendInput( const PadInput &in, float camYaw )
{
	if ( s_st.state != PLAYING ) return;
	bool e[EDGE_COUNT] = { in.lob, in.pass, in.boost, in.switchPlayer, in.skill[0], in.skill[1], in.skill[2], in.left, in.right };
	for ( int k = 0; k < EDGE_COUNT; k++ ) if ( e[k] ) s_edges[k]++;
	NetInputPk p;
	memset( &p, 0, sizeof( p ) );
	p.type = PK_INPUT;
	p.session = s_session;
	p.matchId = s_matchId;
	p.ack = s_ack;
	auto q = []( float v ) { v = v < -1 ? -1 : v > 1 ? 1 : v; return (int8_t)( v * 127 ); };
	p.lx = q( in.lx );
	p.ly = q( in.ly );
	p.held = in.kickHeld ? 1 : 0;
	memcpy( p.edges, s_edges, EDGE_COUNT );
	while ( camYaw > 3.14159265f ) camYaw -= 6.2831853f;
	while ( camYaw < -3.14159265f ) camYaw += 6.2831853f;
	p.camYaw = (int16_t)( camYaw * 10000 );
	SockSend( &p, sizeof( p ) );
}

bool Apply( Game &g, int slot, std::vector<GameEvents> &evs )
{
	evs.swap( s_evs );
	s_evs.clear();
	if ( !s_newPending ) return false;
	s_newPending = false;
	// our own view: the banner we wrote ourselves (goals), the camera of player 2 and who we are
	char banner[96];
	memcpy( banner, g.banner, sizeof( banner ) );
	float bannerT = g.bannerT;
	int bannerTeam = g.bannerTeam;
	MatchConfig cfg = g.cfg;
	memcpy( (void *)&g, s_newest.data(), sizeof( Game ) );
	if ( g.bannerT <= 0 && bannerT > 0 )
	{
		memcpy( g.banner, banner, sizeof( banner ) );
		g.bannerT = bannerT;
		g.bannerTeam = bannerTeam;
	}
	int me = slot >= 0 && slot < PLAYER_COUNT ? g.netHuman[slot] : -1;
	g.human = me;
	g.human2 = -1;
	g.charge = me >= 0 ? g.netCharge[slot] : 0;
	g.cfg = cfg;
	g.cfg.humanTeam = me >= 0 ? g.p[me].team : cfg.humanTeam;
	g.camYaw2 = 1e9f;
	return true;
}
}
