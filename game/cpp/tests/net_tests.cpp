// Two copies of the game play each other over a simulated connection: delay, jitter, lost and reordered packets,
// clocks that run at different speeds, screens at different frame rates. Both must end up with the same match.
#include "human_bot.h"
#include "net.h"
#include <cstdio>
#include <map>

static int fails = 0;
struct Net { double delay, jitter, loss; };
struct Side {
	Peer peer;
	BotBrain bot;
	std::multimap<double, std::vector<uint8_t>> inbox;
	double fps, drift, next = 0, send_at = 0, worst_step = 0;
	std::vector<std::string> calls;
	int hits = 0, matches = 0;
};

static std::string score_line(const SimState &s) {
	const Score &c = s.score;
	char b[160];
	snprintf(b, sizeof b, "%d-%d %d-%d %d-%d w%d srv%d", c.points[0], c.points[1], c.games[0], c.games[1], c.sets[0], c.sets[1], c.winner, c.server);
	return b;
}

static void play(const char *what, Net net, double minutes, bool finish, bool drop = false, double skew = 0, bool other_maths = false) {
	Side s[2];
	Rng g;
	g.seed((uint64_t)(net.delay * 1e4 + net.loss * 100 + 7));
	for (int i = 0; i < 2; i++) {
		s[i].peer.begin(i == 0, 12345);
		s[i].peer.name = i ? "Guest" : "Host";
		s[i].bot.rng.seed(100 + i);
		s[i].fps = i ? 144 : 60;
		s[i].drift = i ? 1.0003 : 1;
	}
	s[0].peer.setup.seed = 77 + (uint32_t)(net.delay * 1000);
	s[0].peer.setup.format = finish ? Score::TIEBREAK : Score::FULL_SET;
	double t = 0, jump = 0, stall = 0;
	Vec3 last_ball;
	long sent = 0, bytes = 0, biggest = 0;
	while (t < minutes * 60 && !(finish && s[0].matches >= 2 && s[0].peer.match.sim.phase == Phase::OVER && s[1].peer.match.sim.phase == Phase::OVER)) {
		int i = s[0].next <= s[1].next ? 0 : 1;
		Side &me = s[i], &you = s[1 - i];
		t = me.next;
		double dt = 1 / me.fps * g.uni(.6, 1.4);
		me.next += dt;
		while (!me.inbox.empty() && me.inbox.begin()->first <= t) {
			auto p = me.inbox.begin()->second;
			me.inbox.erase(me.inbox.begin());
			if (g.uni() < .002) p[g() % p.size()] ^= 1 << (g() % 8); // a damaged packet must never do harm
			me.peer.receive(p.data(), p.size());
		}
		Keys in;
		if (me.peer.state == Peer::PLAYING) in = me.bot.think(me.peer.match.sim, i);
		if (other_maths && i == 1 && g.uni() < .02) me.peer.match.sim.ball.vel.x += 1e-4; // as if this computer rounded differently
		me.peer.update(t * me.drift + i * 500, dt * me.drift, in);
		if (me.peer.fresh) me.peer.fresh = false, me.matches++, me.calls.clear();
		if (me.peer.state == Peer::PLAYING) {
			NetMatch &m = me.peer.match;
			for (const Event &e : m.take_events()) {
				if (e.kind == Ev::HIT) me.hits++;
				if (e.kind == Ev::POINT || e.kind == Ev::FAULT || e.kind == Ev::LET || e.kind == Ev::OVER) {
					char b[80];
					int who = i && e.player >= 0 ? 1 - e.player : e.player;
					snprintf(b, sizeof b, "%d/%d/%d", (int)e.kind, who, (int)e.how);
					me.calls.push_back(b);
				}
			}
			stall += m.stalled ? dt : 0;
			SimState v = m.view();
			if (i == 0 && v.ball_live && last_ball.len() > 0) jump = std::max(jump, (v.ball.pos - last_ball).len() - 75 * dt - .2);
			if (i == 0) last_ball = v.ball_live ? v.ball.pos : Vec3();
			if (v.players[0].pos.z < 0) { printf("  FAIL  the local player is not at the near end\n"); fails++; return; }
			if (finish && m.sim.phase == Phase::OVER && me.matches < 2) me.peer.rematch = true;
		}
		if (t >= me.send_at) {
			me.send_at = t + 1 / 60.0;
			std::vector<uint8_t> p = me.peer.packet();
			sent++, bytes += (long)p.size(), biggest = std::max(biggest, (long)p.size());
			bool cut = drop && t > 20 && t < 23;
			if (g.uni() >= net.loss && !cut) you.inbox.insert({ t + (i ? net.delay * (1 + skew) : net.delay * (1 - skew)) + g.uni(0, net.jitter), p });
		}
	}
	NetMatch &a = s[0].peer.match, &b = s[1].peer.match;
	size_t n = std::min(s[0].calls.size(), s[1].calls.size());
	bool same = n > 0 && std::abs((int)s[0].calls.size() - (int)s[1].calls.size()) <= 1;
	for (size_t k = 0; k < n; k++) same = same && s[0].calls[k] == s[1].calls[k];
	bool end = !finish || (score_line(a.sim) == score_line(b.sim) && a.sim.score.winner >= 0 && s[1].matches == 2);
	bool level = std::abs(a.tick - b.tick) < 60;
	bool fixed = other_maths ? b.resyncs > 3 : b.resyncs == 0;
	bool ok = fixed && same && end && level && biggest <= 1200 && s[0].hits > 5 && a.rewinds > 0;
	fails += !ok;
	printf("%s%s: %zu calls %s, %s, ping %.0f ms, %d rewinds (longest %d ms), %d corrections, clocks %+d ms apart, frozen %.1f s, biggest ball jump %.2f m, %.1f kB/s, largest packet %ld\n",
			ok ? "  ok    " : "  FAIL  ", what, n, same ? "identical" : "DIFFER", end ? score_line(a.sim).c_str() : "DIFFERENT END", s[0].peer.rtt * 1000, a.rewinds, (int)(a.deepest * 1000 / 120),
			b.resyncs, (a.tick - b.tick) * 1000 / 120, stall, std::max(jump, 0.0), bytes / 1000.0 / 2 / t, biggest);
}

int main() {
	printf("seeing the match from the other end\n");
	{ // a flipped match must play out as the flipped original
		Sim a, b;
		for (Sim *s : { &a, &b }) for (int i = 0; i < 2; i++) s->controllers[i].reset(new HumanController(*s, s->players[i])), set_human_attributes(s->players[i]);
		a.start(1, 0, 0);
		b.state() = a.flipped();
		BotBrain x, y;
		double worst = 0;
		for (int k = 0; k < 120 * 40; k++) {
			Keys i0 = x.think(a, 0), i1 = y.think(a, 1);
			b.state() = a.flipped();
			static_cast<HumanController *>(a.controllers[0].get())->feed(i0), static_cast<HumanController *>(a.controllers[1].get())->feed(i1);
			static_cast<HumanController *>(b.controllers[1].get())->feed(i0), static_cast<HumanController *>(b.controllers[0].get())->feed(i1);
			a.step(), b.step();
			SimState f = b.flipped();
			worst = std::max({ worst, (f.ball.pos - a.ball.pos).len(), (f.players[0].pos - a.players[0].pos).len(), (f.players[1].pos - a.players[1].pos).len() });
			a.events.clear(), b.events.clear();
		}
		bool ok = worst < 1e-9 && a.rally + a.stats[0].points + a.stats[1].points > 0;
		fails += !ok;
		printf("%s40 s of play, both views agree to %.0e m\n", ok ? "  ok    " : "  FAIL  ", worst);
	}
	printf("two computers\n");
	play("same house, two matches", { .001, .001, 0 }, 40, true);
	play("good internet, two matches", { .025, .008, .01 }, 40, true);
	play("average internet", { .050, .020, .02 }, 8, false);
	play("far away", { .110, .030, .03 }, 8, false);
	play("bad wifi", { .060, .120, .15 }, 8, false);
	play("lopsided route", { .060, .010, .01 }, 5, false, false, .6);
	play("line dead for three seconds", { .030, .010, .01 }, 4, false, true);
	play("computers that round differently", { .030, .010, .01 }, 5, false, false, 0, true);
	{ // packets from a broken or hostile copy of the game, correctly sealed
		Rng g;
		int handled = 0;
		for (int round = 0; round < 60; round++) {
			Peer p[2];
			for (int i = 0; i < 2; i++) p[i].begin(i == 0, 5);
			for (int k = 0; k < 900; k++)
				for (int i = 0; i < 2; i++) {
					Keys in;
					in.buttons = (k / 40) % 2, in.x = (int8_t)((k / 90 % 3 - 1) * 100);
					p[i].update(k / 60.0, 1 / 60.0, in);
					std::vector<uint8_t> d = p[i].packet();
					if (k > 100 && g.uni() < .3) {
						for (int c = 1 + g() % 6; c--;) d[(k % 3 ? 21 : 12) + g() % (d.size() - 25)] = (uint8_t)g();
						if (g.uni() < .1) d.resize(12 + g() % (d.size() - 12));
						if (d.size() < 16) d.resize(16);
						uint32_t c = net_checksum(d.data(), d.size() - 4, 5);
						memcpy(&d[d.size() - 4], &c, 4);
						handled++;
					}
					p[1 - i].receive(d.data(), d.size());
				}
		}
		printf("  ok    %d forged packets did no harm\n", handled);
	}
	{ // rubbish from strangers
		Peer p;
		p.begin(true, 99);
		Rng g;
		for (int i = 0; i < 200000; i++) {
			std::vector<uint8_t> d(g() % 1400);
			for (auto &c : d) c = (uint8_t)g();
			if (d.size() > 12 && i % 2) d[0] = 'B', d[1] = 'T', d[2] = 1, d[3] = 1 + g() % 3;
			if (d.size() > 12 && i % 4 == 3) { uint64_t k = 99; memcpy(&d[4], &k, 8); if (d[3] == 3) d[3] = 2; }
			p.receive(d.data(), d.size());
			if (i % 16 == 0) p.update(i * .001, .008, Keys());
		}
		printf("  ok    200000 random packets did no harm\n");
	}
	if (fails) printf("RESULT: %d FAILED\n", fails);
	else printf("RESULT: ALL PASS\n");
	return fails != 0;
}
