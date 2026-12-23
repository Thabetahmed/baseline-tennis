#include "ai.h"
#include "human_bot.h"
#include <cstdio>
#include <random>

static int fails = 0;
template <typename... A>
static void check(bool ok, const char *fmt, A... a) {
	printf("%s", ok ? "  ok    " : "  FAIL  ");
	if constexpr (sizeof...(a) == 0) printf("%s", fmt);
	else printf(fmt, a...);
	printf("\n");
	fails += !ok;
}
static double fall(Ball &b) {
	double t = 0;
	while (b.pos.y > Ball::R || b.vel.y > 0) { b.step(1 / 240.0); t += 1 / 240.0; }
	return t;
}

int main() {
	printf("physics\n");
	Ball b{ { 0, 2.54, 0 }, {}, {} };
	fall(b);
	b.bounce(court::SURFACES[court::HARD]);
	double top = b.pos.y + b.vel.y * b.vel.y / 19.62;
	check(top > 1.33 && top < 1.50, "a 2.54 m drop rebounds %.2f m (official balls: 1.35-1.47)", top);
	double d[3], rpms[3] = { 2800, 0, -2000 }, c;
	for (int i = 0; i < 3; i++)
		d[i] = 11.9 - solver::fly({ 0, 1, 11.9 }, Vec3(0, std::sin(0.07), -std::cos(0.07)) * 31, solver::spin_for({ 0, 0, -1 }, rpms[i] * Ball::RPM, 0), &c).z;
	check(d[0] < d[1] && d[1] < d[2], "same swing: topspin lands at %.1f m, flat %.1f m, slice %.1f m", d[0], d[1], d[2]);
	b = Ball{ { 0, 2.8, 11.9 }, Vec3(0, -0.085, -1).norm() * 55, {} };
	double t = fall(b), theory = std::exp(-Ball::K * Ball::CD * 18.3);
	check(std::fabs(b.vel.len() / 55 - theory) < 0.05, "198 km/h serve keeps %.0f%% speed to the bounce (drag theory %.0f%%), %.2f s", b.vel.len() / 0.55, theory * 100, t);
	double keep[3], up[3];
	for (int s = 0; s < 3; s++) {
		b = Ball{ {}, { 0, -6, -30 }, {} };
		b.bounce(court::SURFACES[s]);
		keep[s] = std::hypot(b.vel.x, b.vel.z) / 30;
		up[s] = b.vel.y * b.vel.y / 19.62;
	}
	check(keep[1] < keep[0] && keep[0] < keep[2], "pace kept off a flat ball: clay %.2f, hard %.2f, grass %.2f", keep[1], keep[0], keep[2]);
	check(up[1] > up[0] && up[0] > up[2], "bounce height: clay %.2f, hard %.2f, grass %.2f m", up[1], up[0], up[2]);

	printf("shot solver\n");
	std::mt19937 g(5);
	auto u = [&](double a, double z) { return a + (z - a) * std::uniform_real_distribution<double>(0, 1)(g); };
	double worst = 0;
	int bad = 0;
	for (int i = 0; i < 2000; i++) {
		Vec3 p0(u(-4, 4), u(0.4, 1.7), u(8, 14)), tg(u(-3.8, 3.8), Ball::R, -u(6.5, 11));
		Launch l = solver::drive(p0, tg, u(24, 40), u(-1900, 3000) * Ball::RPM, 0, 0.25);
		b = Ball{ p0, l.vel, l.spin };
		while (b.pos.y > Ball::R) b.step(Sim::DT);
		double e = std::hypot(b.pos.x - tg.x, b.pos.z - tg.z);
		worst = std::max(worst, e);
		bad += e > 0.35 || l.clear < 0.2;
	}
	check(bad == 0, "2000 random shots: %d missed the target or clipped the net, worst miss %.2f m", bad, worst);

	printf("scoring\n");
	Score s(Score::FULL_SET);
	for (int i = 0; i < 6; i++) s.award(i % 2);
	check(s.point_text(0) == "40" && s.situation() == "DEUCE", "deuce");
	s.award(0);
	check(s.point_text(0) == "AD" && !s.deuce_side(), "advantage, played from the ad side");
	s.award(1);
	s.award(1);
	check(s.situation() == "BREAK POINT" && s.award(1) == Score::GAME && s.games[1] == 1 && s.server == 1, "break point, game, serve changes");
	s = Score(Score::FULL_SET);
	for (int k = 0; k < 12; k++) for (int i = 0; i < 4; i++) s.award(k % 2);
	check(s.in_tiebreak && s.games[0] == 6 && s.games[1] == 6 && s.server == 0, "6-6 goes to a tiebreak");
	std::string order;
	for (int i = 0; i < 7; i++) { order += char('0' + s.server); s.award(i % 2); }
	check(order == "0110011", "tiebreak serve order %s", order.c_str());
	while (s.winner < 0) s.award(0);
	check(s.history[0].games[0] == 7 && s.history[0].tiebreak, "set recorded as 7-6");
	s = Score(Score::BEST_OF_3);
	for (int i = 0; i < 24; i++) s.award(1);
	check(s.sets[1] == 1 && s.games[1] == 0 && s.winner < 0, "best of 3 carries on after one set");
	for (int i = 0; i < 23; i++) s.award(1);
	check(s.situation() == "MATCH POINT" && s.award(1) == Score::MATCH && s.winner == 1, "match point, match");
	s = Score(Score::SHORT_SET);
	for (int k = 0; k < 8; k++) for (int i = 0; i < 4; i++) s.award(k % 2);
	check(s.in_tiebreak, "short set: 4-4 goes to a tiebreak");

	printf("whole matches\n");
	int finished = 0, broken = 0;
	for (int m = 0; m < 24; m++) {
		Sim sim;
		sim.rng.seed(m);
		add_ai(sim, 1, m % 4, m % 3);
		if (m % 2) add_ai(sim, 0, (m + 1) % 4, m % 3);
		else sim.controllers[0].reset(new HumanBot(sim, sim.players[0]));
		sim.start(m % 4, m % 3, m % 2);
		for (long i = 0; sim.phase != Phase::OVER && i < 120L * 3600 * 4; i++) {
			sim.step();
			sim.events.clear();
			broken += !std::isfinite(sim.ball.pos.x + sim.ball.vel.z + sim.players[0].pos.x + sim.players[1].pos.z);
		}
		finished += sim.phase == Phase::OVER;
	}
	check(finished == 24 && !broken, "%d of 24 matches finish across all formats, surfaces and levels, %d bad states", finished, broken);
	if (fails) printf("RESULT: %d FAILED\n", fails);
	else printf("RESULT: ALL PASS\n");
	return fails != 0;
}
