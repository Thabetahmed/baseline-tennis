#include "score.h"
#include <utility>

Score::Score(int fmt, int first) : server(first), format((Format)fmt), tb_first(first) { in_tiebreak = format == TIEBREAK; }

const char *Score::format_name(int f) {
	static const char *N[] = { "Tiebreak to 7", "Short set (4 games)", "Full set (6 games)", "Best of 3 sets" };
	return N[f];
}

Score::Result Score::award(int p) {
	if (winner >= 0) return MATCH;
	int o = 1 - p;
	points[p]++;
	if (in_tiebreak) {
		if (points[p] >= 7 && points[p] - points[o] >= 2) {
			games[p]++;
			int next = 1 - tb_first;
			Result r = win_set(p);
			server = next;
			return r;
		}
		if ((points[0] + points[1]) % 2 == 1) server = 1 - server;
		return POINT;
	}
	return points[p] >= 4 && points[p] - points[o] >= 2 ? win_game(p) : POINT;
}

Score::Result Score::win_game(int p) {
	points[0] = points[1] = 0;
	games[p]++;
	server = 1 - server;
	int need = games_needed();
	if (games[p] >= need && games[p] - games[1 - p] >= 2) return win_set(p);
	if (games[0] == need && games[1] == need) {
		in_tiebreak = true;
		tb_first = server;
	}
	return GAME;
}

Score::Result Score::win_set(int p) {
	history.push_back({ { games[0], games[1] }, { points[0], points[1] }, in_tiebreak });
	sets[p]++;
	if (sets[p] >= (format == BEST_OF_3 ? 2 : 1)) {
		winner = p;
		return MATCH;
	}
	games[0] = games[1] = points[0] = points[1] = 0;
	in_tiebreak = false;
	return SET;
}

std::string Score::point_text(int p) const {
	if (in_tiebreak) return std::to_string(points[p]);
	int o = 1 - p;
	if (points[p] >= 3 && points[o] >= 3) return points[p] > points[o] ? "AD" : "40";
	static const char *T[] = { "0", "15", "30", "40" };
	return T[points[p] > 3 ? 3 : points[p]];
}

bool Score::would(int p, Result r) const {
	Score s = *this;
	return s.award(p) >= r;
}

std::string Score::situation() const {
	if (winner >= 0) return "";
	for (int p = 0; p < 2; p++) if (would(p, MATCH)) return "MATCH POINT";
	for (int p = 0; p < 2; p++) if (would(p, SET)) return "SET POINT";
	if (!in_tiebreak && would(1 - server, GAME)) return "BREAK POINT";
	if (!in_tiebreak && points[0] >= 3 && points[0] == points[1]) return "DEUCE";
	return "";
}

void Score::swap_sides() {
	std::swap(points[0], points[1]), std::swap(games[0], games[1]), std::swap(sets[0], sets[1]);
	for (SetScore &h : history) std::swap(h.games[0], h.games[1]), std::swap(h.tb[0], h.tb[1]);
	server = 1 - server, tb_first = 1 - tb_first;
	if (winner >= 0) winner = 1 - winner;
}
