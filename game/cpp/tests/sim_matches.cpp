// Plays many full sets at high speed and prints the statistics a broadcast would show.
// usage: sim_matches ai|human|tap opponent level surface sets seed [timing_sd | opponent2]
#include "ai.h"
#include "human_bot.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>

int main(int argc, char **argv) {
	if (argc < 7) return 1;
	std::string mode = argv[1];
	int opp = atoi(argv[2]), lvl = atoi(argv[3]), surf = atoi(argv[4]), n = atoi(argv[5]), seed = atoi(argv[6]);
	auto t0 = std::chrono::steady_clock::now();
	Stats st[2];
	int pts = 0, won = 0, sets = 0, setw = 0, rally = 0, r4 = 0, r9 = 0, tops = 0, cord = 0, whiff[3] = {}, serves1 = 0;
	double kmh = 0, rpm = 0, secs = 0, serve1 = 0;
	std::map<std::string, int> how;
	for (int m = 0; m < n; m++) {
		Sim sim;
		sim.rng.seed(seed * 1000 + m);
		add_ai(sim, 1, opp, lvl);
		if (mode == "ai") add_ai(sim, 0, argc > 7 ? atoi(argv[7]) : opp, lvl);
		else {
			auto *h = new HumanBot(sim, sim.players[0]);
			h->brain.taps = mode == "tap";
			if (argc > 7) h->brain.sd = atof(argv[7]);
			set_human_attributes(sim.players[0]);
			sim.controllers[0].reset(h);
		}
		sim.start(Score::FULL_SET, surf, m % 2);
		for (long g = 0; sim.phase != Phase::OVER && g < 120L * 3600 * 3; g++) {
			sim.step();
			for (const Event &e : sim.events) {
				if (e.kind == Ev::HIT && e.serve && !sim.second_serve) { serve1 += e.kmh; serves1++; }
				if (e.kind == Ev::HIT && !e.serve && e.shot == Shot::TOPSPIN && !e.volley && !e.smash && !e.safe) { kmh += e.kmh; rpm += e.rpm; tops++; }
				if (e.kind == Ev::CORD) cord++;
				if (e.kind == Ev::WHIFF) whiff[e.reason]++;
				if (e.kind == Ev::POINT) {
					pts++; rally += e.rally; r4 += e.rally <= 4; r9 += e.rally >= 9; won += e.player == 0;
					static const char *H[] = { "winner", "ace", "out", "net", "double fault" };
					how[std::string(e.forced ? "forced " : "") + H[(int)e.how]]++;
				}
			}
			sim.events.clear();
		}
		secs += sim.time;
		if (sim.phase == Phase::OVER) { sets++; setw += sim.score.winner == 0; }
		for (int i = 0; i < 2; i++) {
			Stats &a = st[i]; const Stats &b = sim.stats[i];
			a.aces += b.aces; a.df += b.df; a.winners += b.winners; a.ue += b.ue; a.fe += b.fe; a.first += b.first; a.second += b.second;
			a.first_won += b.first_won; a.second_won += b.second_won; a.top_serve = std::max(a.top_serve, b.top_serve);
		}
	}
	double p = std::max(pts, 1), wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
	printf("%s vs %s/%s on %s | sets won %d/%d | %d pts, won %.0f%% | rally %.1f (<=4 %.0f%%, 9+ %.0f%%) | topspin %.0f km/h %.0f rpm | 1st serve %.0f km/h | whiff %d/%d cord %d | %.0f s/pt | %.0fx real time\n",
			mode.c_str(), OPPONENTS[opp].name, LEVEL_NAMES[lvl], court::SURFACES[surf].name, setw, sets, pts, 100 * won / p, rally / p, 100 * r4 / p, 100 * r9 / p,
			kmh / std::max(tops, 1), rpm / std::max(tops, 1), serve1 / std::max(serves1, 1), whiff[1], whiff[2], cord, secs / p, secs / wall);
	for (int i = 0; i < 2; i++) {
		double f = std::max(st[i].first, 1), s2 = std::max(st[i].second, 1), in1 = std::max(f - st[i].second, 1.0);
		printf("   P%d 1st in %.0f%%  aces %.0f%%  DF %.1f%%  won 1st %.0f%% 2nd %.0f%% all %.0f%% | winners %d UE %d FE %d | top serve %.0f\n", i, 100 * in1 / f, 100 * st[i].aces / f,
				100 * st[i].df / f, 100 * st[i].first_won / in1, 100 * st[i].second_won / s2, 100 * (st[i].first_won + st[i].second_won) / f, st[i].winners, st[i].ue, st[i].fe, st[i].top_serve);
	}
	printf("  ");
	for (auto &h : how) printf(" %s %.0f%%", h.first.c_str(), 100 * h.second / p);
	printf("\n");
}
