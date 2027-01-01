// Riverfold: small news that runs by. See Docs/ticker.md.
#include "rvui/ticker.h"
#include "rvui/style.h"
#include <algorithm>
#include <cmath>

namespace rvui {

using namespace rv;

static constexpr double SEEN = 1.2;  // Seconds that "Saving" stays at least: a small game is on the disk within one picture.
static constexpr double FADE = 0.4;  // Seconds, when nothing may run.

void Ticker::Add(const rv::Line &line, const Taste &taste, const Language *language)
{
	News n;
	n.text = language ? language->Say(line.text) : Written(taste.style, line.text); // A language writes money and dates itself: Finish().
	n.icon = IconOf(line.group);
	n.tone = line.group == NewsGroup::Accidents ? Tone::Bad : line.mine ? Tone::Normal : Tone::Dim;
	n.has_place = line.has_place;
	n.p = {line.x / 1000.0, line.y / 1000.0};
	if (n.text.empty()) return;
	/* Too many: those that nobody has seen yet go first, and never one that is on the line. */
	if (this->all.size() >= MOST) for (auto i = this->all.begin(); i != this->all.end(); ++i) if (i->wide < 0) { this->all.erase(i); break; }
	this->all.push_back(std::move(n));
}

void Ticker::Signs(bool now, bool stands, bool menu, const Language *language, double seconds)
{
	auto say = [&](const char *text) { return language ? language->Say(text) : std::string(text); };
	this->save_left = now ? std::max(this->save_left, SEEN) : std::max(0.0, this->save_left - seconds);
	this->saving = now;
	this->paused = stands && !menu;
	this->save_text = say("Saving");
	this->pause_text = say("Paused");
}

const std::vector<Ticker::Piece> &Ticker::Step(double seconds, double wide, double high, double mouse, const Measure &measure)
{
	seconds = std::clamp(seconds, 0.0, 0.25); // After a long picture nothing jumps.
	this->drawn.clear(); this->which.clear();
	double x = high / 4;
	auto sign = [&](const char *icon, const std::string &text, Tone tone) {
		Piece p;
		p.x = x; p.icon = icon; p.text = text; p.tone = tone; p.sign = true;
		p.wide = high * 1.2 + measure(text);
		x += p.wide + high / 2;
		this->drawn.push_back(std::move(p));
		this->which.push_back(size_t(-1));
	};
	if (this->paused) sign("Pause", this->pause_text, Tone::Warning);
	if (this->save_left > 0) sign("Save", this->save_text, Tone::Dim);
	const double from = x;
	const bool still = mouse >= from && mouse <= wide;

	/* Another size of the screen: what is on the line keeps its distance from the left. Texts are measured again. */
	if (this->last_wide != wide) { for (News &n : this->all) if (n.wide >= 0) n.wide = high * 1.2 + measure(n.text); this->last_wide = wide; }

	size_t waiting = 0;
	for (const News &n : this->all) waiting += n.wide < 0;
	if (this->runs) {
		const double go = still ? 0 : SPEED * std::min(2.0, 1 + double(waiting) / 8) * seconds;
		double end = -1e9; // Of the last one on the line.
		for (News &n : this->all) if (n.wide >= 0) { n.x = std::max(n.x - go, end + (end > -1e8 ? GAP : 0)); end = n.x + n.wide; }
		for (News &n : this->all) if (n.wide < 0) {
			if (end + GAP > wide) break;
			n.wide = high * 1.2 + measure(n.text);
			n.x = wide;
			break; // One in each picture: the next one follows as soon as there is room.
		}
		while (!this->all.empty() && this->all.front().wide >= 0 && this->all.front().x + this->all.front().wide < from) this->all.pop_front();
	} else if (!this->all.empty()) {
		/* One after the other, each at the same place. A long one stays longer. */
		News &n = this->all.front();
		if (n.wide < 0) { n.wide = high * 1.2 + measure(n.text); n.stood = 0; }
		n.x = from;
		const double stays = std::max(STANDS, n.wide / SPEED);
		if (!still || n.stood < FADE) n.stood += seconds;
		else n.stood = std::min(n.stood + seconds, std::max(FADE, stays - FADE)); // It doesn't fade under the mouse.
		if (n.stood >= stays) this->all.pop_front();
	}
	for (size_t i = 0; i < this->all.size(); i++) {
		const News &n = this->all[i];
		if (n.wide < 0 || n.x > wide || n.x + n.wide < from) continue;
		if (!this->runs && i > 0) break;
		Piece p;
		p.x = n.x; p.wide = n.wide; p.icon = n.icon; p.text = n.text; p.tone = n.tone;
		p.over = still && mouse >= n.x && mouse <= n.x + n.wide;
		if (!this->runs) { const double stays = std::max(STANDS, n.wide / SPEED); p.shown = std::clamp(std::min(n.stood, stays - n.stood) / FADE, 0.0, 1.0); }
		this->drawn.push_back(std::move(p));
		this->which.push_back(i);
	}
	return this->drawn;
}

std::optional<Act> Ticker::Click(double x, const Ask &ask) const
{
	double from = 0;
	for (const Piece &p : this->drawn) if (p.sign) from = std::max(from, p.x + p.wide);
	for (size_t k = 0; k < this->drawn.size(); k++) {
		const Piece &p = this->drawn[k];
		if (p.sign || x < std::max(p.x, from) || x > p.x + p.wide || this->which[k] >= this->all.size()) continue;
		const News &n = this->all[this->which[k]];
		Act a;
		if (n.has_place) { a.look = Look{}; a.look->p = n.p; return a; }
		a.go = Ask{};
		a.go->window = Window::News; a.go->company = ask.company; a.go->player = ask.player; a.go->taste = ask.taste;
		return a;
	}
	return {};
}

} // namespace rvui
