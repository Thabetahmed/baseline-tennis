#pragma once
#include "human.h"
#include <cstring>
#include <deque>

uint32_t net_checksum(const uint8_t *d, size_t n, uint64_t token);

/// One match shared by two computers.
///
/// Both run the whole match all the time. Your own keys act at once, so your timing is exact whatever the connection does.
/// The other player's keys are guessed (whatever they did last) until the real ones arrive a moment later; if the guess was
/// wrong the match rewinds to that tick and replays up to now, which takes a fraction of a millisecond. A swing takes 0.1 s
/// from the release to the ball, so with a normal connection the news arrives before the ball is struck.
class NetMatch {
public:
	static constexpr int KEEP = 512, AHEAD = 96, SNAP_EVERY = 60; // ticks of 1/120 s

	int me = 0;      // 0 = the host, near end in the host's coordinates; 1 = the guest
	Sim sim;         // the newest state, in the host's coordinates
	int tick = 0;    // steps taken
	int remote_n = 0; // how many of the other side's inputs have arrived, without gaps
	int remote_ack = 0; // how many of ours have arrived there
	bool stalled = false;
	double acc = 0;  // time not yet simulated
	double rate = 1; // runs slightly fast or slow to stay level with the other computer
	int rewinds = 0, resyncs = 0, deepest = 0;

	void start(int who, uint32_t seed, int format, int surface, const std::string &host, const std::string &guest);
	/// Moves on by dt seconds. `in` is what the local player holds down.
	void advance(double dt, const Keys &in);
	/// The match as the local player sees it: own player nearest to the camera, corrections blended in smoothly.
	SimState view() const;
	/// Events in the local player's view. Calls are only made once both computers agree.
	std::vector<Event> take_events();
	int confirmed() const { return std::min(tick, remote_n); }

	void write(std::vector<uint8_t> &out);
	bool read(const uint8_t *d, size_t n);

private:
	struct Slot {
		SimState before;
		Keys in[2];
		std::vector<Event> ev;
	};
	struct Seen { Ev kind; int player, at; };
	std::vector<Slot> slot;
	std::vector<Keys> theirs;
	Keys last_known;
	std::deque<Seen> seen;
	std::vector<Event> out;
	std::vector<uint8_t> snap; // host: the last agreed state, packed
	int snap_tick = -1, snap_sends = 0, next_snap = SNAP_EVERY, sure = 0;
	Vec3 off_player, off_ball;

	void run(int t);
	void rewind(int from);
	void report(int t);
	void settle();
};

/// Finds the other computer, keeps the line open and starts the matches. Knows nothing about sockets: whoever owns
/// this passes packets in and out, which also makes it easy to test with a bad connection.
class Peer {
public:
	static constexpr int VERSION = 1;
	enum State { WAITING, JOINED, PLAYING, LEFT, LOST, MISMATCH };
	struct Setup { uint32_t seed = 1; int surface = 0, time = 0, format = 1; };

	bool host = false;
	uint64_t token = 0; // both sides know it from the invitation; strangers are ignored
	std::string name = "Player", their_name = "Player";
	int look = 0, their_look = 0;
	Setup setup;
	State state = WAITING;
	NetMatch match;
	int match_no = 0; // counts rematches
	bool rematch = false, their_rematch = false, fresh = false; // fresh: a new match has just begun
	double rtt = 0, now = 0, heard = 0;

	void begin(bool as_host, uint64_t shared_token);
	void update(double clock, double dt, const Keys &in);
	std::vector<uint8_t> packet();       // send this about 60 times a second
	std::vector<uint8_t> goodbye() const;
	bool receive(const uint8_t *d, size_t n); // false: not from our friend
	double silence() const { return now - heard; }

private:
	uint32_t their_clock = 0;
	double their_clock_at = 0, ahead = 0;
	int their_tick = 0;
	void header(std::vector<uint8_t> &o, int kind) const;
	void start_match(int no);
};
