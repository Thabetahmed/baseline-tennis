#pragma once
#include <string>
#include <vector>

/// Complete tennis scoring: deuce/advantage, tiebreaks, sets, serve rotation.
class Score {
public:
	enum Format { TIEBREAK, SHORT_SET, FULL_SET, BEST_OF_3, FORMAT_COUNT };
	enum Result { POINT, GAME, SET, MATCH };
	struct SetScore { int games[2]; int tb[2]; bool tiebreak; };

	int points[2] = { 0, 0 }, games[2] = { 0, 0 }, sets[2] = { 0, 0 };
	std::vector<SetScore> history;
	int server = 0, winner = -1;
	bool in_tiebreak = false;
	Format format = SHORT_SET;

	Score(int fmt = SHORT_SET, int first_server = 0);
	static const char *format_name(int f);
	bool deuce_side() const { return (points[0] + points[1]) % 2 == 0; }
	Result award(int p);
	std::string point_text(int p) const;
	/// "BREAK POINT", "SET POINT", "MATCH POINT", "DEUCE" or "".
	std::string situation() const;
	/// Whether p winning the next point would give at least this result.
	bool would(int p, Result r) const;
	void swap_sides();
	int tb_first = 0; // who served first in the tiebreak

private:
	int games_needed() const { return format == SHORT_SET ? 4 : 6; }
	Result win_game(int p);
	Result win_set(int p);
};
