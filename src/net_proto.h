// Online: what the PS4 and the server send each other over UDP.
// The same file builds on the PS4 and on the Linux server (server/caos_server.cpp).
//
// How it works:
//  - The PS4 sends JOIN about once a second while it waits in the public queue.
//  - The server fills a match with up to 6 players (bots take the empty places after 20 s) and sends START.
//  - In the match the PS4 sends its controller 60 times a second (INPUT) and the server answers
//    20 times a second with the whole match (SNAP), compressed as the difference to a state the PS4
//    already has, so it is small.
#pragma once
#include <cstdint>
#include <cstring>
#include <vector>
#include "game.h"

enum
{
	NET_VERSION = 1,          // raise it when the protocol or the game rules change (old copies get "actualiza")
	NET_PORT = 7777,
	NET_CHUNK = 1000,         // most bytes of match state in one packet (bigger states go in several parts)
	NET_RING = 64,            // states kept to compress against
	NET_NAME = 16,
	NET_FILL_SECONDS = 20,    // waiting this long, the match starts with bots in the empty places
};

enum PacketType : uint8_t
{
	PK_JOIN = 1,    // PS4 -> server: I want to play (also "still here" while waiting)
	PK_LEAVE,       // PS4 -> server: I leave the queue or the match
	PK_INPUT,       // PS4 -> server: controller
	PK_LOBBY = 10,  // server -> PS4: people in the queue and seconds to start
	PK_START,       // server -> PS4: the match begins
	PK_SNAP,        // server -> PS4: match state
	PK_BADVER,      // server -> PS4: your copy of the game is older or newer than the server
	PK_END,         // server -> PS4: the match is over or you were removed
};

#pragma pack( push, 1 )
struct NetJoin
{
	uint8_t type;
	uint16_t version;
	uint32_t gameSize;        // sizeof(Game): both sides must have the same game
	uint32_t session;         // random number of this PS4, to recognize it if its port changes
	int8_t character, chair;
	char name[NET_NAME];
};

struct NetLobby
{
	uint8_t type;
	uint8_t queued, secondsLeft;
	uint16_t online;          // players connected to the server
	uint16_t matches;
};

struct NetStart
{
	uint8_t type;
	uint32_t matchId;
	uint8_t slot;             // which connection you are (you start as player 'slot')
	MatchConfig cfg;
	char names[PLAYER_COUNT][NET_NAME];
};

struct NetInputPk
{
	uint8_t type;
	uint32_t session, matchId;
	uint32_t ack;             // last match state received whole
	int8_t lx, ly;
	uint8_t held;             // bit 0: shot button held
	uint8_t edges[9];         // press counters: lob, pass, boost, switch, skill 0..2, left, right
	int16_t camYaw;           // radians * 10000
};

struct NetSnapHead
{
	uint8_t type;
	uint32_t matchId, seq, base;   // base 0 = not compressed against anything
	uint8_t part, parts;
	uint16_t total;           // bytes of the whole state message
};
#pragma pack( pop )

enum { EDGE_LOB, EDGE_PASS, EDGE_BOOST, EDGE_SWITCH, EDGE_SKILL0, EDGE_SKILL1, EDGE_SKILL2, EDGE_LEFT, EDGE_RIGHT, EDGE_COUNT };

namespace Net
{
// Zero runs compress to one byte: control < 128 = (c + 1) bytes follow as they are; >= 128 = (c - 127) zeros.
inline void Rle( const uint8_t *src, size_t n, std::vector<uint8_t> &out )
{
	size_t i = 0;
	while ( i < n )
	{
		if ( src[i] == 0 )
		{
			size_t z = 0;
			while ( i + z < n && src[i + z] == 0 && z < 128 ) z++;
			out.push_back( (uint8_t)( 127 + z ) );
			i += z;
		}
		else
		{
			size_t l = 0;
			while ( i + l < n && l < 128 && !( src[i + l] == 0 && i + l + 1 < n && src[i + l + 1] == 0 ) ) l++;
			out.push_back( (uint8_t)( l - 1 ) );
			out.insert( out.end(), src + i, src + i + l );
			i += l;
		}
	}
}

// returns the bytes read from src, or 0 if the data is broken
inline size_t Unrle( const uint8_t *src, size_t srcN, uint8_t *dst, size_t n )
{
	size_t i = 0, o = 0;
	while ( o < n )
	{
		if ( i >= srcN ) return 0;
		uint8_t c = src[i++];
		if ( c >= 128 )
		{
			size_t z = c - 127;
			if ( o + z > n ) return 0;
			memset( dst + o, 0, z );
			o += z;
		}
		else
		{
			size_t l = (size_t)c + 1;
			if ( o + l > n || i + l > srcN ) return 0;
			memcpy( dst + o, src + i, l );
			o += l;
			i += l;
		}
	}
	return i;
}

inline void Xor( uint8_t *dst, const uint8_t *a, const uint8_t *b, size_t n )
{
	for ( size_t i = 0; i < n; i++ ) dst[i] = a[i] ^ b[i];
}

// Snapshot message (before cutting in parts):
//   u8 eventCount, then per event: u32 eventSeq + RLE(GameEvents)
//   then RLE(Game xor base)
// The last 4 events go in every snapshot, so a lost packet does not lose a goal.
}
