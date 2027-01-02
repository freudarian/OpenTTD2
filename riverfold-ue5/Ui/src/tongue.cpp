// Riverfold: goes through every text of a window.
#include "rvui/tongue.h"

namespace rvui {

static void Inside(Act &act, const EachText &each) { if (!act.done.empty()) each(act.done, ""); }
static void Inside(Cell &c, const EachText &each)
{
	if (!c.text.empty() && !c.exact) each(c.text, "");
	if (!c.tip.empty()) each(c.tip, "");
	if (c.act) Inside(*c.act, each);
}
static void Inside(Button &b, const EachText &each)
{
	if (!b.text.empty()) each(b.text, "button");
	for (std::string *s : {&b.tip, &b.why, &b.input.question}) if (!s->empty()) each(*s, "");
	for (Option &o : b.input.options) { if (!o.text.empty()) each(o.text, "button"); if (!o.why.empty()) each(o.why, ""); }
	Inside(b.act, each);
	if (b.then) b.then = [old = std::move(b.then), each](const Given &g) { Act a = old(g); Inside(a, each); return a; };
}
static void Inside(Row &r, const EachText &each)
{
	for (Cell &c : r.cells) Inside(c, each);
	for (Button &b : r.buttons) Inside(b, each);
	if (r.act) Inside(*r.act, each);
}

void Texts(Act &act, const EachText &each) { Inside(act, each); }
void Texts(Button &button, const EachText &each) { Inside(button, each); }
void Texts(Sheet &sheet, const EachText &each)
{
	auto say = [&](std::string &s, const char *place) { if (!s.empty()) each(s, place); };
	say(sheet.title, "title");
	for (Part &p : sheet.parts) {
		say(p.title, "title"); say(p.empty, "");
		for (Column &c : p.columns) { say(c.title, "column"); say(c.tip, ""); say(c.widest, "width"); }
		for (Row &r : p.rows) Inside(r, each);
		for (Button &b : p.buttons) Inside(b, each);
		for (Line &l : p.lines) say(l.name, "");
		for (std::string &a : p.along) say(a, "");
	}
}
void Texts(Preview &p, const EachText &each)
{
	for (std::string *s : {&p.what, &p.problem, &p.sure}) if (!s->empty()) each(*s, "");
	for (Row &r : p.facts) Inside(r, each);
	for (Mark &m : p.marks) if (!m.text.empty()) each(m.text, "");
	if (p.ask) Inside(*p.ask, each);
	if (p.act) Inside(*p.act, each);
}

static EachText In(const std::shared_ptr<const rv::Language> &language) { return [language](std::string &s, const char *place) { s = language->Say(s, place); }; }
static const EachText PRETEND = [](std::string &s, const char *) { s = rv::Pretend(s); };

void Translate(const std::shared_ptr<const rv::Language> &l, Sheet &sheet) { if (l) Texts(sheet, In(l)); }
void Translate(const std::shared_ptr<const rv::Language> &l, Preview &preview) { if (l) Texts(preview, In(l)); }
void Translate(const std::shared_ptr<const rv::Language> &l, Act &act) { if (l) Texts(act, In(l)); }
void Pretend(Sheet &sheet) { Texts(sheet, PRETEND); }
void Pretend(Preview &preview) { Texts(preview, PRETEND); }

} // namespace rvui
