// Online on the PS4: public queue, sending the controller and receiving the match from the server.
#pragma once
#include <vector>
#include "game.h"

namespace Online
{
enum State { OFF, SEARCHING, PLAYING, FAILED };

struct Status
{
	State state = OFF;
	int queued = 0, secondsLeft = 0, online = 0, matches = 0;
	float sinceServer = 0;     // seconds since the server last answered
	char error[128] = "";
	char server[64] = "";
};

// reads the server address (assets/online.txt, or /data/caos/online.txt if it exists) and starts looking for a match
bool Begin( int character, int chair, const char *name );
void Leave();
void Pump( float dt );                       // call once per frame
const Status &Get();
// when the server put us in a match: its rules, which connection we are and the players' names
bool TakeStart( MatchConfig &cfg, int &slot, char names[PLAYER_COUNT][16] );
void SendInput( const PadInput &in, float camYaw );
// copies the newest match state into g (keeping our own view of it); events since the last call go to evs
bool Apply( Game &g, int slot, std::vector<GameEvents> &evs );
}
