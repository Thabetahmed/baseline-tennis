#include "net.h"

// ------------------------------------------------------------------ packing

/// Damaged packets are thrown away. The shared token is mixed in, so packets from strangers fail too.
uint32_t net_checksum(const uint8_t *d, size_t n, uint64_t token) {
	uint64_t h = 0xcbf29ce484222325ULL ^ token;
	for (size_t i = 0; i < n; i++) h = (h ^ d[i]) * 0x100000001b3ULL;
	return (uint32_t)(h ^ (h >> 32));
}

namespace {
struct Writer {
	std::vector<uint8_t> &o;
	template <class T> void raw(const T &v) {
		size_t n = o.size();
		o.resize(n + sizeof(T));
		std::memcpy(&o[n], &v, sizeof(T));
	}
	void f(double &v) { raw(v); }
	template <class T> void i(T &v) { raw((int16_t)v); }
	void u64(uint64_t &v) { raw(v); }
};
struct Reader {
	const uint8_t *d;
	size_t n, at = 0;
	bool ok = true;
	template <class T> T raw() {
		T v{};
		if (at + sizeof(T) > n) { ok = false; return v; }
		std::memcpy(&v, d + at, sizeof(T));
		at += sizeof(T);
		return v;
	}
	void f(double &v) {
		double x = raw<double>();
		if (std::isfinite(x)) v = x;
		else ok = false;
	}
	template <class T> void i(T &v) { v = (T)raw<int16_t>(); }
	void u64(uint64_t &v) { v = raw<uint64_t>(); }
};
/// Compares a state with another one that was visited first.
struct Differ {
	std::vector<double> a;
	size_t at = 0;
	bool second = false, same = true;
	void put(double v, double tolerance) {
		if (!second) a.push_back(v);
		else {
			if (at >= a.size() || std::fabs(a[at] - v) > tolerance) same = false;
			at++;
		}
	}
	void f(double &v) { put(v, 1e-7); }
	template <class T> void i(T &v) { put((double)(int)v, 0); }
	void u64(uint64_t &v) { put((double)(v >> 32), 0), put((double)(v & 0xFFFFFFFFu), 0); }
};

template <class A> void visit(A &a, Vec3 &v) { a.f(v.x), a.f(v.y), a.f(v.z); }
template <class A> void visit(A &a, Ball &b) { visit(a, b.pos), visit(a, b.vel), visit(a, b.spin); }

/// Every value that changes during a match, in a fixed order. The predicted path is rebuilt instead of sent.
template <class A> void visit(A &a, SimState &s) {
	a.u64(s.rng.s);
	visit(a, s.ball);
	a.i(s.ball_live), a.i(s.ball_in_hand);
	a.f(s.time), a.f(s.phase_t), a.f(s.dead_time);
	a.i(s.phase);
	for (int k = 0; k < 2; k++) {
		Player &p = s.players[k];
		visit(a, p.pos), visit(a, p.vel), visit(a, p.wish), visit(a, p.target);
		a.i(p.has_target), a.i(p.stroke), a.i(p.shot), a.i(p.safe), a.i(p.overhead);
		a.f(p.pace), a.f(p.prep_time), a.f(p.swing_t), a.f(p.follow_t), a.f(p.aim.x), a.f(p.aim.y);
		Plan &l = p.plan;
		a.i(l.valid), a.i(l.volley), a.f(l.t), a.f(l.wing), a.f(l.slack), a.f(l.cost);
		visit(a, l.ball), visit(a, l.stand);
		a.f(p.ideal_t), a.f(p.release_at), a.f(p.wing), a.f(p.energy), a.f(p.energy_cap), a.f(p.distance);
		Hand &h = s.hands[k];
		a.i(h.held), a.i(h.press_kind), a.f(h.press_time), a.f(h.replan), a.i(h.release_req), a.i(h.skip), a.i(h.buttons);
		a.f(h.stick.x), a.f(h.stick.y);
		Stats &t = s.stats[k];
		for (int *v : { &t.aces, &t.df, &t.winners, &t.ue, &t.fe, &t.points, &t.breaks, &t.first, &t.second, &t.first_won, &t.second_won }) a.i(*v);
		a.f(t.top_serve);
	}
	Score &c = s.score;
	for (int k = 0; k < 2; k++) a.i(c.points[k]), a.i(c.games[k]), a.i(c.sets[k]);
	int sets = (int)c.history.size();
	a.i(sets);
	c.history.resize((size_t)std::min(std::max(sets, 0), 5));
	for (auto &h : c.history) a.i(h.games[0]), a.i(h.games[1]), a.i(h.tb[0]), a.i(h.tb[1]), a.i(h.tiebreak);
	a.i(c.server), a.i(c.winner), a.i(c.in_tiebreak), a.i(c.tb_first);
	a.i(s.last_hitter), a.i(s.bounces), a.i(s.rally), a.i(s.is_serve), a.i(s.second_serve), a.i(s.serve_from_deuce), a.i(s.net_touched), a.i(s.last_forced);
	a.i(s.since_replay), a.f(s.first_margin);
	int has_path = !s.path.empty();
	a.i(has_path);
	if (!has_path) s.path.clear();
	else if (s.path.empty()) s.path.push_back(Vec3());
	a.f(s.path_t0), visit(a, s.path_ball), a.i(s.path_seen);
}

/// Values that index arrays must never come out of a packet unchecked.
bool sane(const SimState &s) {
	auto in = [](int v, int lo, int hi) { return v >= lo && v <= hi; };
	bool ok = in((int)s.phase, 0, 4) && in(s.last_hitter, -1, 1) && in(s.score.server, 0, 1) && in(s.score.winner, -1, 1) && in(s.score.tb_first, 0, 1) && s.bounces >= 0;
	for (const Player &p : s.players) ok = ok && in((int)p.stroke, 0, 4) && in((int)p.shot, 0, 4) && std::fabs(p.pos.x) < 50 && std::fabs(p.pos.z) < 50;
	for (const Hand &h : s.hands) ok = ok && in(h.held, -1, 4) && in(h.press_kind, -1, 4);
	for (int k = 0; k < 2; k++) ok = ok && in(s.score.points[k], 0, 9999) && in(s.score.games[k], 0, 99);
	return ok;
}
void seal(std::vector<uint8_t> &o, uint64_t token) {
	uint32_t c = net_checksum(o.data(), o.size(), token);
	Writer{ o }.raw(c);
}
bool is_call(Ev k) { return k == Ev::SETUP || k == Ev::CATCH || k == Ev::LET || k == Ev::FAULT || k == Ev::POINT || k == Ev::OVER; }
} // namespace

// ------------------------------------------------------------------ the shared match

void NetMatch::start(int who, uint32_t seed, int format, int surface, const std::string &host, const std::string &guest) {
	me = who;
	sim.state() = SimState();
	Sim fresh;
	for (int i = 0; i < 2; i++) {
		sim.players[i] = fresh.players[i];
		sim.controllers[i].reset(new HumanController(sim, sim.players[i]));
		set_human_attributes(sim.players[i]);
		sim.players[i].name = i ? guest : host;
	}
	sim.rng.seed(seed);
	sim.online = true;
	sim.events.clear();
	sim.start(format, surface, seed & 1);
	tick = remote_n = remote_ack = sure = 0;
	rewinds = resyncs = deepest = 0;
	acc = 0, rate = 1, stalled = false;
	slot.assign(KEEP, Slot());
	theirs.assign(KEEP, Keys());
	last_known = Keys();
	seen.clear();
	out.clear();
	snap.clear();
	snap_tick = -1, snap_sends = 0, next_snap = SNAP_EVERY;
	off_player = off_ball = Vec3();
}

/// Plays tick t from the current state.
void NetMatch::run(int t) {
	Slot &s = slot[t % KEEP];
	s.before = sim.state();
	s.in[1 - me] = t < remote_n ? theirs[t % KEEP] : last_known;
	for (int i = 0; i < 2; i++) static_cast<HumanController *>(sim.controllers[i].get())->feed(s.in[i]);
	sim.step();
	s.ev.swap(sim.events);
	sim.events.clear();
}

/// Sounds and effects happen as soon as we see them, but only once if the same thing comes up again after a rewind.
void NetMatch::report(int t) {
	for (const Event &e : slot[t % KEEP].ev) {
		if (is_call(e.kind)) continue;
		bool old = false;
		for (const Seen &x : seen) old = old || (x.kind == e.kind && x.player == e.player && std::abs(x.at - t) < 40);
		if (old && e.kind != Ev::HIT && e.kind != Ev::BOUNCE) continue;
		if (old) { // hits and bounces come close together in a fast exchange, so be stricter
			bool twin = false;
			for (const Seen &x : seen) twin = twin || (x.kind == e.kind && x.player == e.player && std::abs(x.at - t) < 14);
			if (twin) continue;
		}
		seen.push_back({ e.kind, e.player, t });
		while (seen.size() > 24) seen.pop_front();
		out.push_back(e);
	}
}

void NetMatch::rewind(int from) {
	from = std::max(from, tick - KEEP + 8);
	Vec3 p = sim.players[1 - me].pos, b = sim.ball.pos;
	bool live = sim.ball_live;
	sim.state() = slot[from % KEEP].before;
	for (int t = from; t < tick; t++) run(t), report(t);
	off_player += p - sim.players[1 - me].pos;
	if (off_player.len() > 2.5) off_player = Vec3();
	if (live && sim.ball_live) off_ball += b - sim.ball.pos;
	if (!sim.ball_live || off_ball.len() > 6) off_ball = Vec3();
	rewinds++;
	deepest = std::max(deepest, tick - from);
}

void NetMatch::advance(double dt, const Keys &in) {
	acc += dt * rate;
	stalled = false;
	double k = std::exp(-dt / .07);
	off_player *= k, off_ball *= k;
	while (acc >= Sim::DT) {
		if (tick - remote_n >= AHEAD) { // nothing heard for a while: hold everything rather than invent a match
			stalled = true;
			acc = 0;
			break;
		}
		acc -= Sim::DT;
		slot[tick % KEEP].in[me] = in;
		run(tick);
		report(tick);
		tick++;
	}
	settle();
}

/// Once both sides' keys for a tick are known, what happened in it is final.
void NetMatch::settle() {
	for (; sure < confirmed(); sure++)
		for (const Event &e : slot[sure % KEEP].ev) if (is_call(e.kind)) out.push_back(e);
	if (me == 0 && confirmed() >= next_snap && tick > next_snap) {
		snap.clear();
		Writer w{ snap };
		SimState s = slot[next_snap % KEEP].before;
		visit(w, s);
		snap_tick = next_snap;
		snap_sends = 2;
		next_snap += SNAP_EVERY;
		while (next_snap <= confirmed() - SNAP_EVERY) next_snap += SNAP_EVERY;
	}
}

SimState NetMatch::view() const {
	SimState s = me ? sim.state().flipped() : sim.state();
	double f = me ? -1 : 1;
	s.players[1].pos += Vec3(off_player.x * f, 0, off_player.z * f);
	if (s.ball_live) s.ball.pos += Vec3(off_ball.x * f, off_ball.y, off_ball.z * f);
	return s;
}

std::vector<Event> NetMatch::take_events() {
	std::vector<Event> e;
	e.swap(out);
	if (me) for (Event &x : e) x = flipped(x);
	return e;
}

void NetMatch::write(std::vector<uint8_t> &o) {
	Writer w{ o };
	int first = std::max(remote_ack, tick - 180), n = std::max(0, tick - first);
	w.raw((int32_t)tick), w.raw((int32_t)remote_n), w.raw((int32_t)first), w.raw((uint8_t)n);
	for (int t = first; t < first + n; t++) {
		const Keys &in = slot[t % KEEP].in[me];
		w.raw(in.x), w.raw(in.y), w.raw(in.buttons);
	}
	bool with = snap_sends > 0 && o.size() + snap.size() < 1180;
	w.raw((int32_t)(with ? snap_tick : -1));
	if (with) {
		o.insert(o.end(), snap.begin(), snap.end());
		snap_sends--;
	}
}

bool NetMatch::read(const uint8_t *d, size_t len) {
	Reader r{ d, len };
	r.raw<int32_t>();
	int ack = r.raw<int32_t>(), first = r.raw<int32_t>(), n = r.raw<uint8_t>();
	if (!r.ok || ack < 0 || ack > tick || first < 0) return false;
	int from = tick;
	for (int t = first; t < first + n; t++) {
		Keys in;
		in.x = r.raw<int8_t>(), in.y = r.raw<int8_t>(), in.buttons = r.raw<uint8_t>() & 31;
		if (!r.ok) return false;
		in.x = std::max<int8_t>(-100, std::min<int8_t>(100, in.x)), in.y = std::max<int8_t>(-100, std::min<int8_t>(100, in.y));
		if (t != remote_n) continue; // seen before, or a gap that a later packet will fill
		if (t >= tick + KEEP / 2) break;
		theirs[t % KEEP] = in;
		last_known = in;
		remote_n++;
		if (t < tick && !(slot[t % KEEP].in[1 - me] == in)) from = std::min(from, t);
	}
	remote_ack = std::max(remote_ack, ack);
	// ticks still in the future were guessed from an older input, so replay from the first one that would now differ
	for (int t = std::max(remote_n, 0); t < tick && t < from; t++)
		if (!(slot[t % KEEP].in[1 - me] == last_known)) from = t;
	if (from < tick) rewind(from);
	int at = r.raw<int32_t>();
	if (r.ok && me == 1 && at > 0 && at < tick && at <= remote_n && at > tick - KEEP + 60) { // the host's word on how things stood
		SimState truth = slot[at % KEEP].before;
		visit(r, truth);
		if (r.ok && r.at == r.n && sane(truth)) {
			Differ diff;
			visit(diff, truth);
			diff.second = true;
			visit(diff, slot[at % KEEP].before);
			if (!diff.same) {
				Sim s;
				s.state() = truth;
				if (!truth.path.empty()) s.trace_path();
				slot[at % KEEP].before = s.state();
				rewind(at);
				resyncs++;
			}
		}
	}
	settle();
	return true;
}

// ------------------------------------------------------------------ the line between the two computers

enum { HELLO = 1, GAME = 2, BYE = 3 };

void Peer::begin(bool as_host, uint64_t t) {
	host = as_host;
	token = t;
	state = WAITING;
	match_no = 0;
	rematch = their_rematch = fresh = false;
	rtt = ahead = 0;
	their_clock = 0;
	heard = now;
}

void Peer::header(std::vector<uint8_t> &o, int kind) const {
	Writer w{ o };
	w.raw((uint8_t)'B'), w.raw((uint8_t)'T'), w.raw((uint8_t)VERSION), w.raw((uint8_t)kind), w.raw(token);
	w.raw((uint8_t)match_no);
	w.raw((uint32_t)(now * 1000));
	w.raw(their_clock ? their_clock + (uint32_t)((now - their_clock_at) * 1000) : 0u);
}

void Peer::start_match(int no) {
	match_no = no;
	rematch = their_rematch = false;
	match.start(host ? 0 : 1, setup.seed, setup.format, setup.surface, host ? name : their_name, host ? their_name : name);
	state = PLAYING;
	fresh = true;
	ahead = 0;
	their_tick = 0;
}

void Peer::update(double clock, double dt, const Keys &in) {
	now = clock;
	if (state == JOINED || state == PLAYING) {
		if (silence() > 15) state = LOST;
	}
	if (state != PLAYING) return;
	// stay level with the other computer's clock
	double theirs = their_tick + (silence() + rtt / 2) / Sim::DT;
	ahead = lerpd(ahead, clampd(match.tick - theirs, -120, 120), std::min(1.0, dt * 4));
	match.rate = match.remote_n > 0 ? 1 - clampd(ahead * .004, -.05, .05) : 1;
	match.advance(dt, in);
	if (host && rematch && their_rematch) {
		setup.seed = setup.seed * 1664525u + 1013904223u;
		start_match(match_no % 250 + 1);
	}
}

std::vector<uint8_t> Peer::packet() {
	std::vector<uint8_t> o;
	Writer w{ o };
	bool greet = state != PLAYING || (host && match.remote_n == 0);
	header(o, greet ? HELLO : GAME);
	if (greet) {
		std::string n = name.substr(0, 16);
		w.raw((uint8_t)look), w.raw((uint8_t)n.size());
		o.insert(o.end(), n.begin(), n.end());
		w.raw((uint32_t)setup.seed), w.raw((uint8_t)setup.surface), w.raw((uint8_t)setup.time), w.raw((uint8_t)setup.format);
	} else {
		w.raw((uint8_t)(rematch ? 1 : 0));
		match.write(o);
	}
	seal(o, token);
	return o;
}

std::vector<uint8_t> Peer::goodbye() const {
	std::vector<uint8_t> o;
	header(o, BYE);
	seal(o, token);
	return o;
}

bool Peer::receive(const uint8_t *d, size_t n) {
	if (n < 4) return false;
	n -= 4;
	uint32_t sum;
	std::memcpy(&sum, d + n, 4);
	Reader r{ d, n };
	if (r.raw<uint8_t>() != 'B' || r.raw<uint8_t>() != 'T') return false;
	int version = r.raw<uint8_t>(), kind = r.raw<uint8_t>();
	uint64_t t = r.raw<uint64_t>();
	// somebody who typed the address instead of the invitation does not know the token yet
	if (!r.ok || (t != token && !(t == 0 && host && state == WAITING && kind == HELLO) && !(token == 0 && !host))) return false;
	if (sum != net_checksum(d, n, t)) return false;
	if (version != VERSION) { state = MISMATCH; return true; }
	int no = r.raw<uint8_t>();
	uint32_t clock = r.raw<uint32_t>(), echo = r.raw<uint32_t>();
	if (!r.ok) return false;
	if (t != token) (host ? token = 0 : token = t);
	if (state == LEFT || state == LOST) return true;
	heard = now;
	their_clock = clock ? clock : 1, their_clock_at = now;
	if (echo) {
		double x = clampd(now - echo * .001, 0, 2);
		rtt = rtt > 0 ? lerpd(rtt, x, .1) : x;
	}
	if (kind == BYE) { state = LEFT; return true; }
	if (kind == HELLO) {
		int lk = r.raw<uint8_t>(), len = r.raw<uint8_t>();
		if (!r.ok || len > 16 || r.at + len > n) return true;
		std::string who((const char *)d + r.at, (size_t)len);
		r.at += len;
		for (char &c : who) if ((unsigned char)c < 32) c = ' ';
		Setup s;
		s.seed = r.raw<uint32_t>(), s.surface = r.raw<uint8_t>() % court::SURFACE_COUNT, s.time = r.raw<uint8_t>() % 3, s.format = r.raw<uint8_t>() % Score::FORMAT_COUNT;
		if (!r.ok) return true;
		their_name = who.empty() ? "Friend" : who, their_look = lk;
		if (state == WAITING) state = JOINED;
		if (host && match_no == 0) start_match(1);
		if (!host && no > 0 && no != match_no) setup = s, start_match(no);
		return true;
	}
	if (kind == GAME && state == PLAYING && no == match_no) {
		their_rematch = r.raw<uint8_t>() & 1;
		if (n - r.at < 13) return true;
		int32_t tick;
		std::memcpy(&tick, d + r.at, 4);
		their_tick = std::max(their_tick, (int)tick);
		match.read(d + r.at, n - r.at);
	}
	return true;
}
