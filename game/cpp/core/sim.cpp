#include "sim.h"

const char *shot_name(Shot s) {
	static const char *N[] = { "TOPSPIN", "FLAT", "SLICE", "LOB", "DROP SHOT" };
	return N[(int)s];
}

// ------------------------------------------------------------------ player

void Player::reset_stroke() {
	stroke = Stroke::IDLE;
	prep_time = swing_t = follow_t = 0;
	safe = overhead = false;
	plan = Plan();
	ideal_t = release_at = -1;
}

void Player::release() {
	if (stroke == Stroke::PREP || stroke == Stroke::TOSS) {
		stroke = Stroke::SWING;
		swing_t = LEAD;
	}
}

void Player::move(double dt, double grip) {
	double vmax = top_speed(), push = accel;
	Vec3 want = wish.limit(1.0) * vmax;
	if (has_target) {
		if (pace < vmax) vmax = pace, push = 4.5;
		Vec3 d = target - pos;
		d.y = 0;
		double dist = d.len();
		// brake in time to arrive instead of overshooting
		want = dist > 0.03 ? d / dist * std::min(vmax, std::sqrt(2.0 * push * 0.7 * grip * dist)) : Vec3();
	}
	switch (stroke) {
		case Stroke::PREP: want = want.limit(vmax * PREP_SPEED); break;
		case Stroke::SWING: want *= 0.40; break;
		case Stroke::FOLLOW: want *= 0.45; break;
		case Stroke::TOSS: want = Vec3(); break;
		default: break;
	}
	bool braking = want.dot(vel) < vel.len2() * 0.5;
	double a = push * grip * (braking ? 1.25 : 1.0) * (0.85 + 0.15 * energy);
	vel += (want - vel).limit(a * dt);
	pos += vel * dt;
	distance += vel.len() * dt;
	pos.x = clampd(pos.x, -court::FENCE_X + 0.6, court::FENCE_X - 0.6);
	pos.z = clampd(pos.z * side, 0.9, court::FENCE_Z - 0.7) * side;
	// sprinting burns energy, easy movement slowly restores it
	double effort = vel.len() / speed;
	energy += (0.035 * (1.0 - effort) - 0.085 * std::max(effort - 0.45, 0.0) / stamina) * dt;
	energy = clampd(energy, 0, energy_cap);
}

// ------------------------------------------------------------------ tuning tables

struct ShotSpec { double v, top, clear, el, az; };  // m/s, rpm, net clearance m, elevation / azimuth error (deg)
static const ShotSpec SHOTS[] = {
	{ 35.5, 2900, 0.42, 1.12, 1.55 }, // topspin
	{ 42.0, 1000, 0.18, 1.12, 1.60 }, // flat
	{ 23.5, -1900, 0.24, 1.00, 1.30 }, // slice
	{ 0, 1100, 2.50, 1.60, 1.60 },     // lob
	{ 0, -2300, 0.25, 1.60, 1.60 },    // drop shot
};
struct ServeSpec { double v, top, side, clear, el, az; };
static const ServeSpec SERVES[] = {
	{ 45.5, 3300, 1300, 0.40, 0.85, 1.00 }, // kick
	{ 57.0, 900, 700, 0.08, 0.92, 1.00 },   // flat
	{ 50.5, 1500, 2600, 0.16, 0.88, 1.05 }, // slice
};
constexpr double TOSS_V = 5.45, SERVE_CONTACT_Y = 2.82;

// ------------------------------------------------------------------ match flow

Sim::Sim() {
	for (int i = 0; i < 2; i++) {
		players[i].id = i;
		players[i].side = i == 0 ? 1 : -1;
	}
}

double Rng::gauss(double sd) {
	double r = std::sqrt(-2 * std::log(1 - uni())); // Box-Muller
	double a = 2 * PI_ * uni();
	return clampd(r * std::cos(a), -2.8, 2.8) * sd;
}

static Vec3 turn(const Vec3 &v) { return { -v.x, v.y, -v.z }; }
static void turn(Ball &b) { b.pos = turn(b.pos), b.vel = turn(b.vel), b.spin = turn(b.spin); }

SimState SimState::flipped() const {
	SimState s = *this;
	std::swap(s.players[0], s.players[1]);
	std::swap(s.hands[0], s.hands[1]);
	std::swap(s.stats[0], s.stats[1]);
	turn(s.ball), turn(s.path_ball);
	for (Vec3 &v : s.path) v = turn(v);
	for (int i = 0; i < 2; i++) {
		Player &p = s.players[i];
		p.id = i;
		p.side = -p.side;
		for (Vec3 *v : { &p.pos, &p.vel, &p.wish, &p.target, &p.plan.ball, &p.plan.stand }) *v = turn(*v);
		p.aim.x = -p.aim.x;
	}
	if (last_hitter >= 0) s.last_hitter = 1 - last_hitter;
	s.score.swap_sides();
	return s;
}

Event flipped(Event e) {
	if (e.player >= 0) e.player = 1 - e.player;
	e.pos = turn(e.pos);
	return e;
}

Event &Sim::emit(Ev k, int player, Vec3 pos) {
	Event e;
	e.kind = k;
	e.player = player;
	e.pos = pos;
	events.push_back(e);
	return events.back();
}

void Sim::start(int format, int surface, int first_server) {
	surface_id = surface;
	score = Score(format, first_server);
	setup_point();
	for (Player &p : players) p.pos = p.target;
	if (online) phase_t = -3.4; // both screens show the arena first
}

void Sim::setup_point() {
	phase = Phase::PRE_SERVE;
	phase_t = 0;
	ball_live = false;
	ball_in_hand = true;
	last_hitter = -1;
	bounces = rally = 0;
	is_serve = net_touched = false;
	first_margin = 9;
	path.clear();
	serve_from_deuce = score.deuce_side();
	Player &s = players[score.server], &r = players[1 - score.server];
	for (Player &p : players) {
		p.reset_stroke();
		p.aim = Vec2();
		p.wish = Vec3();
		hands[p.id].skip = false;
	}
	for (Player *p : { &s, &r }) {
		p->go_to(start_spot(*p));
		p->pace = clampd((p->target - p->pos).len() / 1.7, 1.5, 4.2);
	}
	emit(Ev::SETUP, score.server);
}

/// Where a player stands at the start of the coming point.
Vec3 Sim::start_spot(const Player &p) const {
	double sx = p.side * (score.deuce_side() ? 1 : -1);
	return p.id == score.server ? Vec3(sx * 0.75, 0, p.side * (court::HALF_L + 0.25)) : Vec3(sx * 3.35, 0, p.side * (court::HALF_L + 1.3));
}

/// The path of the tossing hand, from the waist up to where it lets go.
Vec3 Sim::toss_hand(const Player &p, double u) const {
	double e = u * u * (3 - 2 * u) * 0.35 + u * u * 0.65; // speeds up towards the release
	return p.pos + Vec3(p.hand_x() * lerpd(-0.25, 0.22, e), lerpd(1.0, 1.75, e) - 0.16 * std::sin(u * 3.14159265) * (1 - u), -p.side * lerpd(0.35, 0.42, u));
}

double Sim::serve_box_sign() const { return -players[score.server].side * (serve_from_deuce ? 1 : -1); }

bool Sim::ready_to_serve() const {
	if (phase != Phase::PRE_SERVE || phase_t < 0.7) return false;
	for (const Player &p : players)
		if (p.has_target && (p.pos - p.target).len() > 0.35) return false;
	return true;
}

bool Sim::start_toss(Shot kind) {
	if (!ready_to_serve()) return false;
	Player &s = players[score.server];
	s.has_target = false;
	s.wish = s.vel = Vec3();
	Vec2 aim = s.aim;
	s.reset_stroke();
	s.aim = aim;
	s.shot = kind;
	s.stroke = Stroke::TOSS;
	s.wing = 1;
	s.overhead = true;
	s.pace = players[1 - score.server].pace = 99;
	ball.pos = toss_hand(s, 0);
	ball.vel = ball.spin = Vec3();
	phase = Phase::TOSS;
	phase_t = 0;
	double apex = 1.75 + TOSS_V * TOSS_V / (2 * Ball::G);
	s.ideal_t = time + LIFT + TOSS_V / Ball::G + std::sqrt(2 * (apex - SERVE_CONTACT_Y) / Ball::G);
	emit(Ev::TOSS, s.id, ball.pos);
	return true;
}

void Sim::step() {
	time += DT;
	phase_t += DT;
	for (auto &c : controllers) if (c) c->tick(DT);
	for (Player &p : players) {
		p.move(DT, surface().grip);
		tick_stroke(p);
	}
	Player &s = players[score.server];
	switch (phase) {
		case Phase::PRE_SERVE:
			ball.pos = toss_hand(s, 0);
			ball.vel = Vec3();
			break;
		case Phase::TOSS:
			if (ball_in_hand) {
				ball.pos = toss_hand(s, std::min(phase_t / LIFT, 1.0));
				if (phase_t < LIFT) break;
				ball_in_hand = false;
				ball.vel = Vec3(0, TOSS_V, -s.side * 0.12);
				break;
			}
			ball.step(DT);
			if (s.stroke == Stroke::TOSS && ball.pos.y < 1.5 && ball.vel.y < 0) {
				emit(Ev::CATCH, s.id); // caught the toss: start again, no penalty
				setup_point();
			}
			break;
		case Phase::RALLY:
		case Phase::DEAD:
			if (ball_live) step_ball();
			if (phase == Phase::DEAD && phase_t > 0.9 && score.winner < 0)
				for (Player &p : players) { // stroll back for the next point
					p.has_target = p.wish.len2() < 0.01;
					p.target = start_spot(p), p.pace = 1.45;
				}
			if (phase == Phase::DEAD && (phase_t > dead_time || (online && hands[0].skip && hands[1].skip))) next_point();
			break;
		case Phase::OVER: break;
	}
}

void Sim::next_point() {
	if (score.winner < 0) {
		setup_point();
	} else if (phase != Phase::OVER) {
		phase = Phase::OVER;
		emit(Ev::OVER, score.winner);
	}
}

void Sim::tick_stroke(Player &p) {
	switch (p.stroke) {
		case Stroke::PREP:
			update_ideal(p);
			[[fallthrough]];
		case Stroke::TOSS:
			p.prep_time += DT;
			if (p.release_at >= 0 && time >= p.release_at) p.release();
			break;
		case Stroke::SWING:
			p.swing_t -= DT;
			if (p.swing_t <= 0) {
				p.stroke = Stroke::FOLLOW;
				p.follow_t = 0.30;
				if (phase == Phase::TOSS && p.id == score.server) hit_serve(p);
				else hit(p);
			}
			break;
		case Stroke::FOLLOW:
			p.follow_t -= DT;
			if (p.follow_t <= 0) p.reset_stroke();
			break;
		case Stroke::IDLE: break;
	}
}

// ------------------------------------------------------------------ ball and rules

void Sim::step_ball() {
	Vec3 prev = ball.pos;
	ball.step(DT);
	Ball &b = ball;
	if (prev.z * b.pos.z <= 0 && prev.z != 0 && std::fabs(b.pos.x) < court::POST_X + 0.05) {
		Vec3 c = prev.lerp(b.pos, prev.z / (prev.z - b.pos.z));
		double h = court::net_height(c.x);
		if (c.y < h + Ball::R) {
			net_touched = true;
			if (c.y > h - 0.045) { // clips the tape and may crawl over
				double bite = (h + Ball::R - c.y) / 0.0785;
				b.vel.z *= lerpd(0.80, 0.18, bite);
				b.vel.x *= 0.7;
				b.vel.y = std::fabs(b.vel.y) * 0.25 + uni(0.6, 2.4);
				b.spin *= 0.4;
				b.pos = Vec3(c.x, h + Ball::R + 0.01, sgn(b.vel.z) * 0.02);
				emit(Ev::CORD, -1, b.pos);
			} else {
				Event &e = emit(Ev::NET, -1, c);
				e.speed = std::fabs(b.vel.z);
				b.vel = Vec3(b.vel.x * 0.15, b.vel.y * 0.2, -b.vel.z * 0.07);
				b.spin *= 0.2;
				b.pos = Vec3(c.x, c.y, sgn(prev.z) * 0.06);
			}
			predict();
		}
	}
	bool back = std::fabs(b.pos.z) > court::FENCE_Z && b.pos.z * b.vel.z > 0 && b.pos.y < 4.0;
	bool wall = std::fabs(b.pos.x) > court::FENCE_X && b.pos.x * b.vel.x > 0 && b.pos.y < 2.0;
	if (back) {
		b.vel.z *= -0.35;
		b.vel.x *= 0.6;
		b.pos.z = sgn(b.pos.z) * court::FENCE_Z;
	}
	if (wall) {
		b.vel.x *= -0.35;
		b.pos.x = sgn(b.pos.x) * court::FENCE_X;
	}
	if (back || wall) {
		emit(Ev::FENCE, -1, b.pos).speed = b.vel.len();
		ball_hit_fence();
	}
	if (b.pos.y <= Ball::R && b.vel.y < 0) {
		b.pos = prev.lerp(b.pos, clampd((prev.y - Ball::R) / std::max(prev.y - b.pos.y, 1e-9), 0, 1));
		double impact = -b.vel.y;
		b.bounce(surface());
		if (impact < 0.35) {
			b.vel.y = 0;
			b.vel *= 0.985;
		} else {
			emit(Ev::BOUNCE, -1, b.pos).speed = impact;
		}
		if (phase == Phase::RALLY) {
			bounces++;
			judge_bounce(b.pos);
		}
	}
}

void Sim::ball_hit_fence() {
	if (phase != Phase::RALLY) return;
	if (bounces == 0) end_point(1 - last_hitter, How::OUT, ball.pos, -5);
	else end_point(last_hitter, returning_serve() ? How::ACE : How::WINNER, ball.pos, 0);
}

void Sim::judge_bounce(const Vec3 &p) {
	const Player &hitter = players[last_hitter];
	if (bounces == 1) first_margin = is_serve ? court::service_margin(p, serve_box_sign(), -hitter.side) : court::singles_margin(p);
	if (bounces >= 2) {
		end_point(last_hitter, returning_serve() ? How::ACE : How::WINNER, p, 0);
		return;
	}
	bool crossed = p.z * hitter.side < 0;
	if (is_serve) {
		double m = court::service_margin(p, serve_box_sign(), -hitter.side);
		if (!crossed || m < 0) fault(p, crossed ? m : -9);
		else if (net_touched) {
			emit(Ev::LET);
			kill_point(1.3);
		}
	} else if (!crossed) {
		end_point(1 - last_hitter, How::NET, p, -9);
	} else if (double m = court::singles_margin(p); m < 0) {
		end_point(1 - last_hitter, How::OUT, p, m);
	}
}

void Sim::fault(const Vec3 &p, double margin) {
	if (second_serve) {
		stats[last_hitter].df++;
		end_point(1 - last_hitter, How::DOUBLE_FAULT, p, margin);
	} else {
		emit(Ev::FAULT, last_hitter, p).margin = margin;
		second_serve = true;
		kill_point(1.1);
	}
}

void Sim::kill_point(double delay) {
	phase = Phase::DEAD;
	phase_t = 0;
	dead_time = delay;
}

void Sim::end_point(int who, How how, const Vec3 &p, double margin) {
	int loser = 1 - who, srv = score.server;
	bool forced = (how == How::OUT || how == How::NET) && last_forced;
	stats[who].points++;
	if (how == How::WINNER) stats[who].winners++;
	else if (how == How::ACE) stats[who].aces++;
	else if (how != How::DOUBLE_FAULT) (forced ? stats[loser].fe : stats[loser].ue)++;
	if (who == srv) (second_serve ? stats[srv].second_won : stats[srv].first_won)++;
	bool was_tb = score.in_tiebreak;
	Score::Result res = score.award(who);
	if (res != Score::POINT && !was_tb && who != srv) stats[who].breaks++;
	second_serve = false;
	for (Player &pl : players) { // catch your breath, but long rallies leave a mark
		pl.energy_cap = std::max(pl.energy_cap - 0.0012 * rally / pl.stamina, 0.7);
		pl.energy = std::min(pl.energy + 0.32, pl.energy_cap);
	}
	Event &e = emit(Ev::POINT, who, p);
	e.how = how;
	e.forced = forced;
	e.margin = margin;
	e.result = res;
	e.rally = rally;
	double wait = res == Score::POINT ? 2.3 : 3.4;
	if (online) { // the match clock never stops for television here, so the pause is planned in advance
		e.show = plan_show(e);
		wait += e.show == Show::REPLAY ? 5.4 : (e.show == Show::MARK ? 1.1 : (e.show == Show::CLOSEUP ? .9 : 0));
	}
	kill_point(wait);
}

Show Sim::plan_show(const Event &e) {
	bool good = e.how == How::WINNER || e.how == How::ACE;
	since_replay++;
	if ((e.how == How::OUT && e.margin > -.10) || (good && first_margin >= 0 && first_margin < .07)) return Show::MARK;
	if (e.result == Score::MATCH) return Show::NONE;
	if (good && (e.rally >= 3 || e.how == How::ACE) && since_replay >= 3) {
		since_replay = 0;
		return Show::REPLAY;
	}
	return e.result == Score::POINT ? Show::NONE : Show::CLOSEUP;
}

// ------------------------------------------------------------------ hitting

void Sim::hit_serve(Player &p) {
	double err = time - p.ideal_t;
	double x = clampd(std::fabs(err) / 0.16, 0, 1);
	const ServeSpec &sp = SERVES[std::min((int)p.shot, 2)];
	double bs = serve_box_sign(), half = court::HALF_W * 0.5;
	bool kick = p.shot == Shot::TOPSPIN;
	Vec3 target(bs * half + p.aim.x * (half - 0.28), Ball::R, -p.side * (court::SERVICE - (kick ? 1.15 : 0.85)));
	double v = sp.v * (0.55 + 0.45 * p.serve_power) * (1.02 - 0.26 * x) * (0.94 + 0.06 * p.energy);
	Launch l = solver::drive(ball.pos, target, v, sp.top * Ball::RPM, sp.side * p.hand * Ball::RPM, sp.clear);
	bool human = controllers[p.id] && controllers[p.id]->human();
	// the second serve is hit within oneself
	double k = ((human ? 0.62 : 0.92) + 2.0 * x * x + 0.25 * (1 - p.energy)) / p.serve_control * (second_serve && kick ? 0.72 : 1.0);
	double el = gauss(sp.el * k) + (err > 0 ? -2.0 : 1.6) * x * x; // late drags it down, early sails long
	double az = gauss(sp.az * k), vk = 1 + gauss(0.012); // one at a time: compilers may evaluate arguments in any order
	launch(p, l, el, az, vk);
	is_serve = true;
	(second_serve ? stats[p.id].second : stats[p.id].first)++;
	last_forced = false;
	phase = Phase::RALLY;
	phase_t = 0;
	Event &e = emit(Ev::HIT, p.id, ball.pos);
	e.shot = p.shot;
	e.serve = true;
	e.kmh = ball.vel.len() * 3.6;
	e.rpm = ball.rpm();
	e.err = err;
	e.quality = 1 - x;
	stats[p.id].top_serve = std::max(stats[p.id].top_serve, e.kmh);
	notify(p.id);
}

bool Sim::can_hit(const Player &p) const {
	return phase == Phase::RALLY && ball_live && last_hitter != p.id && bounces < 2 &&
			!(returning_serve() && bounces == 0) && ball.pos.z * p.side > 0;
}

void Sim::hit(Player &p) {
	Vec3 rel = ball.pos - p.pos;
	double lat = rel.x * p.hand_x();
	double reach = (ball.pos - (p.pos + Vec3(0, 1.35, 0))).len();
	if (!can_hit(p) || reach > Player::REACH) {
		emit(Ev::WHIFF, p.id, ball.pos).reason = !can_hit(p) ? 1 : 2;
		return;
	}
	double err = p.ideal_t > 0 ? time - p.ideal_t : 0;
	double tx = clampd(std::fabs(err) / 0.14, 0, 1.3);
	double bad = clampd((tx - 0.22) / 0.78, 0, 1.2); // a small sweet spot, then it degrades
	bool human = controllers[p.id] && controllers[p.id]->human();
	bool volley = bounces == 0;
	bool smash = ball.pos.y > 2.05 && (p.shot == Shot::TOPSPIN || p.shot == Shot::FLAT);
	double stretch = clampd((std::fabs(lat) - 1.10) / 0.65, 0, 1);
	double jam = smash ? 0 : clampd((0.38 - std::fabs(lat)) / 0.38, 0, 1);
	double run = clampd(p.vel.len() / p.speed, 0, 1);
	double vin = ball.vel.len();
	double pace = clampd((vin - 17) / 18, 0, 1.2);
	double prep = clampd(p.prep_time / 0.55, 0, 1);
	double low = clampd((0.55 - ball.pos.y) / 0.5, 0, 1);
	double high = smash || volley ? 0 : clampd((ball.pos.y - 1.45) / 0.6, 0, 1);
	double bh = lat < 0 ? 1 : 0;
	p.wing = lat < 0 ? -1 : 1;
	p.overhead = smash;

	const ShotSpec &sp = SHOTS[(int)p.shot];
	double top = sp.top, clear = sp.clear, el_sd = sp.el, az_sd = sp.az;

	// where
	double depth = p.aim.y >= 0 ? lerpd(9.0, 10.6, p.aim.y) : lerpd(9.0, 5.6, -p.aim.y);
	double ax = p.aim.x;
	if (p.safe) {
		ax *= 0.55;
		depth = clampd(depth, 7.0, 8.8);
	}
	bool ret = returning_serve();
	double rush = ret ? clampd((vin - 17) / 9, 0, 1.4) : 0; // a big serve takes your time away
	depth -= 1.6 * rush;
	Vec3 target(ax * 3.78 * (1 - 0.25 * rush), Ball::R, -p.side * depth);

	// how hard
	double pw = p.power * (0.74 + 0.26 * prep) * (1 - 0.30 * stretch) * (1 - 0.28 * jam) * (1 - 0.22 * bad) *
			(1 - 0.08 * bh) * (0.90 + 0.10 * p.energy) * (1 - 0.10 * high) * (1 - 0.16 * rush);
	if (p.safe) {
		pw *= 0.80;
		clear += 0.45;
	}
	double w = top * (0.75 + 0.25 * prep) * (1 - 0.35 * stretch) * (1 - 0.3 * bad) * Ball::RPM;
	Launch l;
	if (smash) {
		l = solver::drive(ball.pos, target, 44 * pw, 500 * Ball::RPM, 0, 0.25);
		el_sd = 1.1;
	} else if (p.shot == Shot::LOB) {
		target.z = -p.side * (p.aim.y <= 0.2 ? 10.3 : 10.9);
		l = solver::by_angle(ball.pos, target, rad(lerpd(50, 40, clampd(p.aim.y, 0, 1))), w, 0);
	} else if (p.shot == Shot::DROP) {
		target.z = -p.side * 2.5;
		target.x = clampd(target.x, -3.5, 3.5);
		l = solver::by_angle(ball.pos, target, rad(volley ? 14 : 24), w, 0);
		if (l.clear < 0.22) l = solver::by_angle(ball.pos, target, rad(36), w, 0);
	} else if (volley) {
		double v = lerpd(19, 27, clampd(ball.pos.y - 0.6, 0, 1));
		l = solver::drive(ball.pos, target, v * lerpd(pw, 1, 0.4), -700 * Ball::RPM, 0, 0.25);
		el_sd = 1.1;
	} else {
		double v = sp.v * pw + 3.0 * pace * (1 - bad); // borrow some of the incoming pace
		l = solver::drive(ball.pos, target, v, w, 0, clear);
	}

	// how clean
	double diff = 1 + 0.03 * clampd(rally - 5, 0, 20) + 1.2 * stretch + 0.8 * jam + 1.0 * run + 0.75 * pace + 0.45 * low + 0.4 * high + 0.12 * bh +
			0.5 * (1 - p.energy) + 1.15 * rush + 0.45 * (1 - prep) * (p.safe || volley ? 0.3 : 1.0);
	double k = diff * (1 + 1.7 * bad * bad) / p.control;
	if (p.safe) k *= 0.68;
	if (human) k *= tx < 0.22 ? 0.50 : 0.78; // a human's timing errors are real, so rely less on dice
	// early = face closed and pulled across the body, late = open and pushed wide
	double sg = sgn(err);
	double el = gauss(el_sd * k) + (sg > 0 ? 1.8 : -2.6) * bad * bad;
	if (uni(0, 1) < 0.045 * (diff - 0.6) * (human ? (bad + stretch) : 1.0 / p.control)) el -= std::fabs(gauss(4.5)); // caught it off the frame, usually into the net
	double az = gauss(az_sd * k) - bad * 5.2 * sg * p.wing * p.hand;
	launch(p, l, el, az, 1 + gauss(0.018 * k));
	is_serve = false;
	last_forced = stretch > 0.25 || run > 0.42 || rush > 0.45 || pace > 0.7 || jam > 0.5;
	p.energy = std::max(p.energy - 0.012 * pw / p.stamina, 0.0);
	Event &e = emit(Ev::HIT, p.id, ball.pos);
	e.shot = p.shot;
	e.safe = p.safe;
	e.smash = smash;
	e.volley = volley;
	e.kmh = ball.vel.len() * 3.6;
	e.rpm = ball.rpm();
	e.err = err;
	e.stretch = stretch;
	e.vin = vin;
	e.quality = clampd((1 - bad) * (1 - 0.5 * stretch) * (1 - 0.4 * jam), 0, 1);
	notify(p.id);
}

void Sim::launch(Player &p, const Launch &l, double el_deg, double az_deg, double vk) {
	const Vec3 &v = l.vel;
	double el = std::atan2(v.y, std::hypot(v.x, v.z)) + rad(el_deg);
	double az = std::atan2(v.x, v.z) + rad(az_deg);
	ball.vel = solver::dir3(az, el) * (v.len() * vk);
	ball.spin = l.spin.rot_y(rad(az_deg));
	ball_live = true;
	last_hitter = p.id;
	bounces = 0;
	first_margin = 9;
	rally++;
	net_touched = false;
	predict();
}

void Sim::notify(int hitter) {
	for (auto &c : controllers) if (c) c->on_hit(hitter);
}

// ------------------------------------------------------------------ prediction

void Sim::predict() {
	path_ball = ball;
	path_seen = bounces;
	path_t0 = time;
	trace_path();
}

void Sim::trace_path() {
	Ball b = path_ball;
	path.assign(1, b.pos);
	path_b1 = path_b2 = -1;
	int seen = path_seen;
	for (int i = 1; i < 420; i++) {
		b.step(PATH_DT * 0.5);
		b.step(PATH_DT * 0.5);
		if (b.pos.y <= Ball::R && b.vel.y < 0) {
			b.bounce(surface());
			seen++;
			if (path_b1 < 0) path_b1 = i;
			if (seen >= 2) {
				path_b2 = i;
				path.push_back(b.pos);
				break;
			}
		}
		path.push_back(b.pos);
	}
}

Vec3 Sim::path_at(double t) const {
	if (path.empty()) return ball.pos;
	double f = clampd((t - path_t0) / PATH_DT, 0, path.size() - 1.0);
	size_t i = (size_t)f;
	return path[i].lerp(path[std::min(i + 1, path.size() - 1)], f - i);
}

/// Best place and moment for p to meet the ball. bias_z / wz: preferred distance from the net and its weight.
Plan Sim::plan_contact(const Player &p, double vmax, bool volley_ok, double wz, double bias_z) const {
	Plan best;
	double best_cost = 1e9;
	bool ret = returning_serve();
	for (int i = std::max((int)((time - path_t0) / PATH_DT) + 3, 0); i < (int)path.size(); i++) {
		const Vec3 &b = path[i];
		bool bounced = bounces > 0 || (path_b1 >= 0 && i >= path_b1);
		if (b.z * p.side < 0.25 || b.y > 2.75 || b.y < 0.22 || (!bounced && (!volley_ok || ret))) continue;
		double t = path_t0 + i * PATH_DT;
		for (double w : { 1.0, -1.0 }) {
			double off = (b.y > 2.05 ? 0.25 : Player::ARM) * w * p.hand_x();
			Vec3 stand(b.x - off, 0, b.z + p.side * Player::FRONT);
			double sz = stand.z * p.side;
			if (sz < 1.0 || sz > court::FENCE_Z - 0.8) continue;
			double d = std::hypot(stand.x - p.pos.x, stand.z - p.pos.z);
			double slack = (t - time) - (d / vmax + 0.12);
			double cost = std::max(-slack, 0.0) * 14 + std::fabs(b.y - 1.0) * 0.75 + d * 0.10 + (w < 0 ? 0.22 : 0) + wz * std::fabs(sz - bias_z);
			if (!bounced) cost += sz < 7.5 ? 0.25 : 1.1;
			if (cost < best_cost) {
				best_cost = cost;
				best.valid = true;
				best.volley = !bounced;
				best.t = t;
				best.ball = b;
				best.stand = stand;
				best.wing = w;
				best.slack = slack;
				best.cost = cost;
			}
		}
	}
	return best;
}

void Sim::start_prep(Player &p, Shot kind) {
	p.stroke = Stroke::PREP;
	p.shot = kind;
	p.prep_time = 0;
	p.safe = false;
	p.release_at = -1;
	p.ideal_t = p.plan.valid ? p.plan.t : -1;
}

/// The perfect contact moment is when the ball reaches the hitting plane in front of the body.
void Sim::update_ideal(Player &p) {
	if (!p.plan.valid) return;
	p.wing = p.plan.wing;
	double t = p.plan.t;
	double end_z = p.pos.z + clampd(p.plan.stand.z - p.pos.z, -1, 1) * clampd((t - time) * 4, 0, 1);
	double plane = end_z * p.side - Player::FRONT;
	p.ideal_t = t;
	for (int i = std::max((int)((time - 0.25 - path_t0) / PATH_DT), 0); i + 1 < (int)path.size(); i++) {
		double a = path[i].z * p.side, b = path[i + 1].z * p.side;
		if (a < plane && b >= plane) {
			double c = path_t0 + (i + (plane - a) / std::max(b - a, 1e-6)) * PATH_DT;
			// drop shots and lobs may never reach the plane, so only trust crossings near the planned moment
			if (std::fabs(c - t) < 0.45) p.ideal_t = c;
			return;
		}
	}
}
