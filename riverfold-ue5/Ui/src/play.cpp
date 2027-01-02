// Riverfold: the windows for playing together.
#include "rvui/together.h"
#include "rvui/finds.h"
#include "rv/tuning.h"
#include "rv/safe.h"
#include <algorithm>

namespace rvui {

using namespace rv;
namespace on = rv::online;

static Ask To(const Ask &ask, Window window) { Ask a; a.window = window; a.company = ask.company; a.player = ask.player; a.count = ask.count; a.eye = ask.eye; a.host = ask.host; a.taste = ask.taste; return a; }
static Act Run(rv::SafeFunction<std::string()> what, std::string done = {}) { Act a; a.run = std::move(what); a.done = std::move(done); return a; }
/** A field to write in. */
static Button Field(int32_t id, const char *icon, const std::string &shown, const std::string &tip, const std::string &question, const std::string &now, rv::SafeFunction<std::string(const std::string &)> set)
{
	Input in;
	in.need = Need::Text; in.question = question; in.text = now;
	Button b = Press(id, icon, shown, tip, in, [set](const Given &g) { return Run([set, text = g.text] { return set(text); }); });
	b.shape = Shape::Field;
	return b;
}
static Button Amount(int32_t id, const char *icon, const std::string &shown, const std::string &tip, int64_t now, int64_t least, int64_t most, rv::SafeFunction<std::string(int64_t)> set)
{
	Input in;
	in.need = Need::Number; in.question = tip; in.number = std::clamp(now, least, most); in.least = least; in.most = most;
	return Press(id, icon, shown, tip, in, [set](const Given &g) { return Run([set, n = g.number] { return set(n); }); });
}
static Button Switch(int32_t id, const char *icon, const std::string &text, const std::string &tip, bool on, rv::SafeFunction<std::string()> flip) { Button b = Press(id, icon, text, tip, Run(std::move(flip))); b.pressed = on; return b; }
static bool GoodName(const std::string &t) { return !t.empty() && t.size() <= 60 && t.find_first_not_of(' ') != std::string::npos && IsText(t); }
static const char *const DOORS[] = {"Open for everybody", "With a password", "Only who is invited"};

/** Of several addresses of one game. */
static std::string First(const std::string &all) { const std::string one = rv::Cut(all, 0, all.find(',')); return on::RelayOf(one).empty() ? one : "Epic's relay"; }

static Part Tabs(const Ask &ask, bool world)
{
	Part tabs;
	tabs.kind = Part::Kind::Buttons;
	const struct { Window window; const char *icon, *text, *tip; } all[] = {{Window::Play, "Host", "Play together", "Open your game to others, or join one"}, {Window::Players, "Players", "Players", "Who is here, and who may join which company"}, {Window::Chat, "Chat", "Chat", "Talk with the others"}, {Window::HouseRules, "Settings", "Rules", "How this game is played together"}};
	for (const auto &t : all) {
		Button b = Press(int32_t(t.window), t.icon, t.text, t.tip, Go(To(ask, t.window)));
		b.shape = Shape::Tab; b.pressed = t.window == ask.window;
		tabs.buttons.push_back(t.window == Window::Play || world ? b : Grey(b, "There is no game yet."));
	}
	return tabs;
}

static std::string Megabytes(uint64_t bytes) { const uint64_t tenths = std::max<uint64_t>(1, (bytes * 10 + 524288) / 1048576); return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " MB"; }

/** Pictures and sounds of add-ons that are not on this computer. For the windows Play and AddOns. */
void Together::PartOfAddOns(Sheet &s, const Ask &ask)
{
	if (this->lacking.empty()) return;
	Part p;
	p.kind = Part::Kind::Facts; p.title = "Not on this computer";
	for (const LackingAddOn &l : this->lacking) {
		Cell c = Say(std::to_string(l.paths.size()) + (l.paths.size() == 1 ? " file" : " files"), Tone::Warning);
		c.tip = l.Text();
		p.rows.push_back(Fact(l.name + ", version " + std::to_string(l.version), c));
	}
	const double done = this->inside ? this->guest->Fetched() : -1;
	uint64_t size = 0;
	const size_t many = this->Missing(size).size();
	if (done >= 0) { Cell c = Say("Comes from the host"); c.share = done; p.rows.push_back(Fact("Files", c)); }
	else if (many) {
		Input sure;
		sure.need = Need::Sure; sure.question = "Get " + std::to_string(many) + (many == 1 ? " file" : " files") + " (" + Megabytes(size) + ") from this host? Only do this with a host that you trust.";
		p.buttons.push_back(Press(60, "Load", "Get them, " + Megabytes(size), "Get the pictures and sounds from the host, while you play. The game works without them too", sure, [this](const Given &) { return Run([this] { return this->Take(); }); }));
	} else p.rows.push_back(Sentence(this->inside ? "The host does not have them either, or does not give them." : "The game works without them. Put the folder of the add-on with the others to see and hear everything.", Tone::Dim));
	if (finds_on_web) p.buttons.push_back(FindMore(ask, 61, FindKind::AddOn));
	s.parts.push_back(std::move(p));
}

/** Nothing goes to Epic before this yes. */
Button Together::AskRelay(int32_t id, const std::string &text, const std::string &tip, bool again)
{
	Input sure;
	sure.need = Need::Sure; sure.question = "Use Epic's relay when a router lets nobody in? The game then goes through computers of Epic Games. Nobody needs an account, and what you do and write stays encrypted, but Epic sees your internet address and with whom you play. You can switch it off here later.";
	return Press(id, "Shared", text, tip, sure, [this, again](const Given &) { return Run([this, again] { this->UseRelay(true); return again ? this->Join(this->called) : std::string(); }); });
}

/** The own game, when everybody may join. */
Part Together::PartOfPublic() const
{
	Part p;
	p.title = "This game is open to everybody";
	const std::string no = !this->bridge->Problem().empty() ? this->bridge->Problem() : this->listed ? this->board->Fault() : "";
	if (!no.empty()) p.rows.push_back(Sentence(no, Tone::Bad));
	else if (!this->listed) p.rows.push_back(Sentence("Your game is not on the public list now. Who is here stays, and who has an invitation can come in.", Tone::Dim));
	else if (!this->board->Shown()) p.rows.push_back(Sentence("The game is asking Epic for a place on the public list. This takes a few seconds.", Tone::Dim));
	else p.rows.push_back(Sentence("Your game is on the public list. Everybody can see its name, map, year and number of players, and join.", Tone::Good));
	p.rows.push_back(Sentence("The other players do not see your internet address. Under \"Players\" you can remove somebody, or ban them from this game.", Tone::Dim));
	return p;
}

/** Games that everybody may join. */
Part Together::PartOfList(const Ask &ask)
{
	Part p;
	p.title = "Public games";
	if (!this->browsing || !this->Relays()) {
		p.kind = Part::Kind::Buttons;
		auto look = [this] { this->wishes.relay = this->browsing = true; this->browse = 0; this->BeginRelay(); return std::string(); };
		const std::string tip = "Shows games all over the world that everybody can join";
		Input sure;
		sure.need = Need::Sure; sure.question = "Show the public list, and use Epic's relay to join? Both come from Epic Games. Nobody needs an account, but Epic sees your internet address and with whom you play.";
		p.buttons.push_back(this->wishes.relay ? Press(43, "Search", "Show public games", tip, Run(look)) : Press(43, "Search", "Show public games", tip, sure, [look](const Given &) { return Run(look); }));
		return p;
	}
	const std::string no = !this->bridge->Problem().empty() ? this->bridge->Problem() : this->board->Fault();
	p.kind = Part::Kind::Table;
	p.empty = !no.empty() ? no : !this->board->Looked() ? "The game is asking Epic for the list. This takes a few seconds." : "There is no public game now. You can open one yourself.";
	p.columns = {Title(ask, 0, "Game", "Riverfold on a rainy day", false, true), Title(ask, 0, "World", "32 km, 1960"), Title(ask, 0, "Players", "10 of 16", true)};
	// shortcut: the 100 best of the 200 that Epic gives at most. With more games than that, the window needs a field to search in.
	for (const on::Notice &n : this->Publics()) {
		if (p.rows.size() >= 100) break;
		Row r;
		r.key = p.rows.size() + 1;
		Cell name = Say(n.name);
		name.icon = n.password ? "Locked" : ""; name.tip = n.password ? "This game asks for a password" : "";
		r.cells = {name, Say(n.map), Say(std::to_string(n.players) + " of " + std::to_string(n.most))};
		Button join = Press(1, "Next", n.version != this->version ? "Another version" : n.players >= n.most ? "No room" : "Join", "Play in this game. The others see your name and what you write, but not your internet address", Run([this, a = n.address] { return this->Meet(a); }));
		r.buttons.push_back(Grey(join, n.version != this->version ? "It has version " + n.version + ", and you have " + this->version + "." : n.players >= n.most ? "This game is full." : ""));
		p.rows.push_back(r);
	}
	p.total = int32_t(p.rows.size());
	return p;
}

/** Can friends outside this home come in? For the window Play of an open game. */
Part Together::PartOfRouter() const
{
	using State = on::Router::State;
	const on::Router::Answer way = this->router.Now();
	const std::string port = std::to_string(this->wire.Port());
	Part p;
	p.title = "Can friends outside your home come in?";
	if (this->came) p.rows.push_back(Sentence("Yes. Somebody from outside your home has reached this computer.", Tone::Good));
	else if (on::OwnAddress().empty()) p.rows.push_back(Sentence("No. This computer has no network.", Tone::Bad));
	else if (way.state == State::Asking) p.rows.push_back(Sentence("The game is asking your router to let them in. This takes a few seconds.", Tone::Dim));
	else if (way.state == State::Open) p.rows.push_back(this->echoed ? Sentence("Yes. Your router lets them in. The game has called its own address on the internet, and that worked.", Tone::Good) : Sentence("Your router lets them in. Send the invitation: only a friend can try whether it really works.", Tone::Good));
	else if (!way.Reached() && this->Relays() && !this->bridge->Own().empty()) p.rows.push_back(Sentence("Yes, through Epic's relay. Your router does not let them in, so the game goes through computers of Epic. That can be a little slower.", Tone::Good));
	else if (!way.Reached() && this->Relays() && this->bridge->Problem().empty()) p.rows.push_back(Sentence("Your router does not let them in. The game is asking Epic's relay. This takes a few seconds.", Tone::Dim));
	else if (way.six_open) p.rows.push_back(Sentence("Only some of them. Your router lets in friends who have the new kind of internet address (IPv6), and not every home has one. If it fails, let your friend open a game, and join there.", Tone::Warning));
	else if (way.state == State::Shared) p.rows.push_back(Sentence("Probably not. Your router shares its internet address with others, because another router or your provider stands in between. Let your friend open a game, and join there.", Tone::Bad));
	else {
		p.rows.push_back(Sentence("Not yet. Your router did not let them in by itself. The easiest way is that your friend opens a game, and you join there.", Tone::Bad));
		p.rows.push_back(Sentence("Or look in the settings of your router: switch on UPnP and try again here, or let TCP port " + port + " through to this computer, which is " + on::OwnAddress() + ".", Tone::Dim));
	}
	if (!this->came) p.rows.push_back(Sentence("Does a friend still not come in? The firewall of Windows can be in the way. Open \"Windows Security\", \"Firewall & network protection\", \"Allow an app through firewall\", and tick Riverfold for private and public networks.", Tone::Dim));
	return p;
}

/* ---------------------------------------------------------------- Hosting and joining */

Sheet Together::MakePlay(const Ask &ask)
{
	const Role role = this->Is();
	Sheet s;
	s.title = "Play together"; s.icon = "Host"; s.company = this->Company();
	s.parts.push_back(Tabs(ask, this->Now() != nullptr));

	if (!this->problem.empty()) {
		Part why;
		why.rows.push_back(Sentence(this->problem, Tone::Bad));
		s.parts.push_back(why);
		if (this->bridge && !this->wishes.relay && !this->guest && this->address.find("relay:") != std::string::npos) {
			Part other;
			other.kind = Part::Kind::Buttons;
			other.buttons.push_back(this->AskRelay(42, "Try Epic's relay", "Your friend's game can also be reached through computers of Epic Games", true));
			s.parts.push_back(other);
		}
	}

	if (role == Role::Joining || role == Role::Guest) {
		Part now;
		now.kind = Part::Kind::Facts;
		const on::Guest &g = *this->guest;
		const bool away = this->away > 0, ended = away || g.Stands() == on::Guest::State::Ended, in = role == Role::Guest && !ended;
		Cell state = Say(away ? this->Status() : ended ? "You are no longer in this game" : in && g.Text().empty() ? "You are in this game" : this->ByRelay() ? this->Status() : g.Text(), ended ? Tone::Bad : in ? Tone::Good : Tone::Normal);
		if (this->Progress() >= 0) state.share = this->Progress();
		now.rows = {Fact("Game", Say(g.Room().rules.name)), Fact("Address", Say(First(this->address))), Fact("State", state)};
		s.parts.push_back(now);
		Part what;
		what.kind = Part::Kind::Buttons;
		if (g.Stands() == on::Guest::State::NeedsPassword) {
			Button b = Field(20, "Locked", "Password", "Give the password of this game", "The password of this game", "", [this](const std::string &t) -> std::string { if (t.empty()) return "Write the password."; if (this->guest) this->guest->Password(t); return ""; });
			what.buttons.push_back(b);
		}
		if (ended && !away) {
			Button back = Press(21, "Back", "Come back", "Knock again. You are the same player as before", Run([this] { return this->ComeBack(); }));
			back.shape = this->lost ? Shape::Main : Shape::Normal;
			what.buttons.push_back(back);
		}
		if (ended && role == Role::Guest) {
			std::string names;
			const bool others = std::any_of(g.People().begin(), g.People().end(), [&](const on::Person &p) { return p.id != g.Me() && !p.host; });
			if (!this->strange) for (const on::Heir &h : g.Others()) if (h.player != g.Me() && !h.address.empty()) names += (names.empty() ? "" : ", ") + h.name;
			const std::string able = this->Able(g.Others(), g.Me());
			if (!this->following) {
				Input sure;
				sure.need = Need::Sure; sure.question = "Join the computer of whoever goes on? It sees your internet address. You are asked once for this game.";
				what.buttons.push_back(Grey(Press(24, "Players", "Follow the others", "When the host has stopped, one of you goes on. This finds who it is, and joins there", sure, [this](const Given &) { return Run([this] { return this->Follow(); }); }), this->strange ? "This was a public game. Following somebody would show them your internet address." : names.empty() ? others ? "None of the others can be found." : "Nobody else was here." : ""));
			}
			what.buttons.push_back(Grey(Press(25, "Host", "Go on as the host", "Play on with this world, and let the others in again. Everybody keeps the own company", Run([this] { return this->GoOn(); }, "The others can join now.")), this->strange ? "This was a public game. Go on alone, and then open it yourself." : ""));
			Part who;
			if (this->following && this->away > 30) who.rows.push_back(Sentence("Nobody answers yet. If somebody does go on, a router is in the way there: it has to let the port of the game through. Otherwise go on as the host yourself, and the others find you.", Tone::Bad));
			else if (!names.empty()) who.rows.push_back(Sentence((able.empty() ? "One of you can go on as the host, and the others follow. Best agree who." : "One of you can go on as the host, and the others follow. The last host could reach: " + able + ". So that is the best choice.") + " Also here: " + names + ".", Tone::Dim));
			else if (others) who.rows.push_back(Sentence("Nobody can be followed, because none of the others has agreed to be found, or the server gives out no addresses. Whoever goes on can send you an invitation.", Tone::Dim));
			if (!who.rows.empty()) s.parts.push_back(who);
			what.buttons.push_back(Press(22, "Game", "Go on alone", "Play on with this world as your own game. You can still open it to the others later", Run([this] { return this->Alone(); })));
		}
		if (in) {
			Input sure;
			sure.need = Need::Sure; sure.question = "Give your internet address to everybody who plays in this game? They need it to join you when the host has stopped and you go on. From now on your computer listens for them, and the host calls it once to try. Windows may ask about its firewall at that moment. You can end this later, but who has seen the address knows it.";
			Button found = this->Found() ? Press(26, "Players", "The others can find you", "Everybody in this game gets your internet address, to join you when the host stops and you go on. Press to end this", Run([this] { return this->BeFound(false); }))
				: Press(26, "Players", "Let the others find you", "When the host stops and you go on, the others join you by themselves. For that they get your internet address", sure, [this](const Given &) { return Run([this] { return this->BeFound(true); }); });
			found.pressed = this->Found();
			what.buttons.push_back(Grey(found, this->relayed ? "Not possible through Epic's relay: your address is not known there." : ""));
			for (const on::Heir &h : g.Others()) if (h.player == g.Me() && !h.address.empty() && h.way != on::Heir::Way::Untried) {
				Part way;
				way.rows.push_back(h.way == on::Heir::Way::Open ? Sentence("The host has tried it: this computer can be reached, so you can go on as the host.", Tone::Good)
					: Sentence("The host has tried it, and could not reach this computer. Its router has to let port " + std::to_string(this->wishes.port) + " through before the others can join you here.", Tone::Warning));
				s.parts.push_back(way);
			}
		}
		what.buttons.push_back(Press(23, "Close", role == Role::Joining ? "Stop" : "Leave", role == Role::Joining ? "Don't join" : "Leave this game. Your company waits for you", Run([this] { this->Leave(); return std::string(); })));
		s.parts.push_back(what);
		if (in) this->PartOfAddOns(s, ask);
		return s;
	}

	Part me;
	me.kind = Part::Kind::Buttons; me.title = "Your name";
	Button name = Field(10, "Person", this->wishes.name, "How others see you", "Your name", this->wishes.name, [this](const std::string &t) -> std::string { if (!GoodName(t) || t.size() > 32) return "Choose a name of at most 32 letters."; this->wishes.name = t; return ""; });
	me.buttons.push_back(Grey(name, this->host ? "Your name can change before a game starts or when you join one." : ""));
	s.parts.push_back(me);
	Part copy;
	copy.rows.push_back(Sentence("Your companies in the games of others belong to this computer. To keep them when it breaks, copy the file player.dat to a safe place, and give it to nobody.", Tone::Dim));
	s.parts.push_back(copy);
	Part folder;
	folder.kind = Part::Kind::Buttons;
	folder.buttons.push_back(Press(13, "Load", "Open the folder", "Shows the folder with player.dat on your computer", Run([this] { if (this->show_file) this->show_file(); return std::string(); })));
	s.parts.push_back(folder);

	Part own;
	own.kind = Part::Kind::Buttons; own.title = this->open ? "Your game is open" : "Open your game to others";
	const std::string no = this->host ? "" : "Start or load a game first.", busy = this->open ? "Close the game for others first." : no;
	own.buttons.push_back(Grey(*std::make_unique<Button>(Field(30, "Sign", this->wishes.game, "The name of the game, for who looks for it", "Name of the game", this->wishes.game, [this](const std::string &t) -> std::string { if (!GoodName(t)) return "This name is not possible."; this->wishes.game = t; return ""; })), busy));
	own.buttons.push_back(Grey(*std::make_unique<Button>(Field(31, this->password.empty() ? "Unlocked" : "Locked", this->password.empty() ? "No password" : "With a password", "Only who knows the password can come in. Empty: none", "Password", this->password, [this](const std::string &t) -> std::string { if (t.size() > 100) return "This password is too long."; this->password = t; return ""; })), busy));
	own.buttons.push_back(Grey(*std::make_unique<Button>(Amount(32, "Players", "At most " + std::to_string(this->wishes.most) + " players", "How many players may be here, with you", this->wishes.most, 2, 250, [this](int64_t n) { this->wishes.most = int32_t(n); return std::string(); })), busy));
	own.buttons.push_back(Grey(*std::make_unique<Button>(Switch(33, "Companies", "Companies are open", "New companies let everybody play with them. Otherwise only who is invited", this->wishes.open_companies, [this] { this->wishes.open_companies = !this->wishes.open_companies; return std::string(); })), busy));
	own.buttons.push_back(Grey(*std::make_unique<Button>(Amount(34, "Gear", "Port " + std::to_string(this->wishes.port), "Only to change when another program uses this number", this->wishes.port, 1024, 65535, [this](int64_t n) { this->wishes.port = int32_t(n); return std::string(); })), this->open ? busy : ""));
	own.buttons.back().icon = "Settings";
	if (this->open) {
		Button shut = Press(35, "Close", "Close for others", "The guests leave, and you play on alone", Run([this] { this->Shut(); return std::string(); }));
		shut.shape = Shape::Danger;
		own.buttons.push_back(shut);
	} else {
		own.buttons.push_back(Grey(*std::make_unique<Button>(Press(35, "Host", "Open at home", "Others in your home can join now. You go on playing", Run([this] { return this->Open(); }, "Others in your home can join now."))), no));
		Button b = Press(38, "Map", "Open over the internet", "Friends in other homes can join too. The game asks your router to let them in", Run([this] { return this->Open(true); }, "Now send the invitation to your friend."));
		b.shape = Shape::Main;
		own.buttons.push_back(Grey(b, no));
		if (this->board) {
			Input sure;
			sure.need = Need::Sure; sure.question = this->password.empty() ? "Open your game to everybody? It comes on a public list, where all players of Riverfold see its name, map, year and number of players. Strangers can join, and talk with you. Who joins sees the names of everybody who has ever played in this world. Players come through Epic's relay, so they do not see your internet address. Epic does see it, and with whom you play. Nobody needs an account."
				: "Open your game to everybody who knows the password? It comes on a public list, where all players of Riverfold see its name, map, year and number of players. Who joins sees the names of everybody who has ever played in this world. Players come through Epic's relay, so they do not see your internet address. Epic does see it, and with whom you play. Nobody needs an account.";
			own.buttons.push_back(Grey(Press(44, "Players", "Open to everybody", "Your game comes on the public list, and players whom you do not know can join too", sure, [this](const Given &) { return Run([this] { return this->OpenToAll(); }); }), no));
		}
	}
	if (this->public_game) own.buttons.push_back(Switch(45, "Players", "On the public list", this->listed ? "Players whom you do not know can find your game. Press to take it off the list. Who is here stays" : "Put your game on the list again, so that everybody can find it", this->listed, [this] { return this->List(!this->listed); }));
	else if (this->bridge && (this->host || this->wishes.relay) && (!this->open || this->far)) {
		const std::string tip = "When your router lets nobody in, friends come through computers of Epic Games. Press to end this";
		Input sure;
		sure.need = Need::Sure; sure.question = "Switch off Epic's relay? Players who came in through it have to leave now.";
		if (this->wishes.relay && this->open) {
			Button b = Press(41, "Shared", "Epic's relay when needed", tip, sure, [this](const Given &) { return Run([this] { return this->UseRelay(false); }); });
			b.pressed = true;
			own.buttons.push_back(b);
		} else if (this->wishes.relay) own.buttons.push_back(Switch(41, "Shared", "Epic's relay when needed", tip, true, [this] { return this->UseRelay(false); }));
		else own.buttons.push_back(this->AskRelay(41, "Epic's relay when needed", "When your router lets nobody in, friends can come through computers of Epic Games", false));
	}
	s.parts.push_back(own);
	if (!this->open && this->host) {
		this->MakeLock();
		Part ask_first;
		ask_first.rows.push_back(Sentence("Windows may ask about its firewall when you open. Allow Riverfold there, for public networks too: it asks only once.", Tone::Dim));
		s.parts.push_back(ask_first);
	}
	if (this->open) {
		Part how;
		how.kind = Part::Kind::Facts;
		const std::string at = on::OwnAddress();
		const std::string able = this->Able(this->host->Leaves().list, 0);
		how.rows = {Fact("Players", Say(std::to_string(this->host->People().size()) + " of " + std::to_string(this->host->Room().rules.most_players))), Fact("At home others find it by itself, or with", Say(at.empty() ? "no network" : at + ":" + std::to_string(this->wire.Port())))};
		if (this->guarded) how.rows.push_back(Fact("Password for who comes without the invitation", Say(this->wishes.word)));
		if (!able.empty()) how.rows.push_back(Fact("Can go on as the host when you stop", Say(able)));
		s.parts.push_back(how);
		if (this->public_game) s.parts.push_back(this->PartOfPublic());
		else if (this->far) s.parts.push_back(this->PartOfRouter());
		std::string missing;
		bool came = false;
		for (const std::string &n : this->expected) { bool here = false; for (const on::Person &p : this->host->People()) here |= p.name == n; came |= here; if (!here) missing += (missing.empty() ? "" : ", ") + n; }
		if (!missing.empty()) {
			Part wait;
			wait.rows.push_back(this->hidden ? Sentence("The others did not get your address, so they cannot come by themselves. Send them the invitation. Not here yet: " + missing + ".", Tone::Dim) : !came && this->opened > 60 ? Sentence("Nobody has reached this computer. Its router probably does not let port " + std::to_string(this->wire.Port()) + " through. Ask one of the others to go on as the host, and to send you an invitation. Not here: " + missing + ".", Tone::Bad)
				: Sentence("Not here yet: " + missing + ".", Tone::Dim));
			s.parts.push_back(wait);
		}
		const std::string word = this->Invitation();
		Part friends;
		friends.kind = Part::Kind::Buttons; friends.title = "Invite a friend";
		Act copy;
		copy.copy = "Join my game in Riverfold: choose \"Play together\", then \"Invitation or address\", and paste this: " + word; copy.done = "Copied. Send it to your friend, who can paste it under \"Play together\".";
		Button invite = Press(36, "Copy", "Copy the invitation", "A message for your friend, with one word that says where your game is and how to know it. " + word, copy);
		invite.shape = Shape::Main;
		friends.buttons.push_back(Grey(invite, !word.empty() ? "" : this->public_game ? "Wait for Epic's relay." : !this->far ? "This computer has no network." : this->router.Now().state == on::Router::State::Asking ? "Wait for the router." : "Your address on the internet is not known. Fill it in first."));
		if (const on::Router::Answer way = this->router.Now(); this->far && !this->public_game && !this->came && !way.Reached() && way.state != on::Router::State::Asking) friends.buttons.push_back(Press(39, "Renew", "Ask the router again", "After you have changed something in the settings of your router", Run([this] { this->echo = 0; this->router.Ask(this->wire.Port(), this->pretended); return std::string(); })));
		if (!this->public_game) friends.buttons.push_back(Field(37, "Sign", !this->wishes.outside.empty() ? this->wishes.outside : this->far ? "Address on the internet" : "Address at home", "The address in the invitation. Only to fill in when the game cannot find it: the one that your router has on the internet, or the one of a VPN. Empty: the game finds it", "The address that your friend can reach", this->wishes.outside, [this](const std::string &t) -> std::string {
			std::string host;
			uint16_t port = 0;
			if (!t.empty() && !on::ReadAddress(t, host, port)) return "This is not an address. It looks like 192.168.1.20 or name.example:28470.";
			this->wishes.outside = t;
			return "";
		}));
		s.parts.push_back(friends);
		Part warn;
		warn.rows.push_back(Sentence(this->guarded ? "Everything between the players is encrypted. Who has the invitation can come in, so give it only to friends." : "Everything between the players is encrypted. A password keeps strangers out.", Tone::Dim));
		s.parts.push_back(warn);
		return s;                          // Who is a host does not look for other games.
	}

	this->looking = 3;
	Part games;
	games.kind = Part::Kind::Table; games.title = "Games at home"; games.empty = "No open game found at home. It appears here by itself.";
	games.columns = {Title(ask, 0, "Game", "Riverfold on a rainy day", false, true), Title(ask, 0, "World", "32 km, 1960"), Title(ask, 0, "Players", "10 of 16", true)};
	uint64_t key = 0;
	for (const on::Notice &n : this->finder.Found()) {
		if (games.rows.size() >= 50) break;
		Row r;
		r.key = ++key;
		Cell name = Say(n.name);
		name.icon = n.password ? "Locked" : ""; name.tip = n.address;
		r.cells = {name, Say(n.map), Say(std::to_string(n.players) + " of " + std::to_string(n.most))};
		Button join = Press(1, "Next", "Join", "Play in this game", Run([this, a = n.address] { return this->Join(a); }));
		r.buttons.push_back(Grey(join, n.version != this->version ? "It has version " + n.version + ", and you have " + this->version + "." : n.players >= n.most ? "This game is full." : ""));
		games.rows.push_back(r);
	}
	games.total = int32_t(games.rows.size());
	s.parts.push_back(games);
	Part other;
	other.kind = Part::Kind::Buttons; other.title = "With an invitation or an address";
	Button to = Field(40, "Search", this->wishes.address.empty() ? "Invitation or address" : First(this->wishes.address), "Join a game with an invitation, or with its address, such as 192.168.1.20", "The invitation, or the address of the game", this->wishes.address, [this](const std::string &t) { return this->Join(t); });
	other.buttons.push_back(to);
	s.parts.push_back(other);
	if (!this->wishes.known.empty()) {
		Part before;
		before.kind = Part::Kind::Table; before.title = "Where you have been"; before.empty = "Nowhere yet.";
		before.columns = {Title(ask, 0, "Game", "Riverfold on a rainy day", false, true), Title(ask, 0, "Address", "192.168.100.100:28470")};
		key = 0;
		for (const Known &k : this->wishes.known) {
			Row r;
			r.key = ++key;
			r.cells = {Say(k.name.empty() ? "Riverfold" : k.name), Say(First(k.address))};
			r.buttons.push_back(Press(1, "Next", "Come back", "Join it again as the same player", Run([this, a = k.address] { return this->Join(a); })));
			r.buttons.push_back(Press(2, "Bin", "", "Take it off this list. You keep your company there", Run([this, a = k.address] { std::erase_if(this->wishes.known, [&](const Known &o) { return o.address == a; }); return std::string(); })));
			before.rows.push_back(r);
		}
		before.total = int32_t(before.rows.size());
		s.parts.push_back(before);
	}
	if (this->board) s.parts.push_back(this->PartOfList(ask)); // The last, because it can be long.
	return s;
}

/* ---------------------------------------------------------------- Who is here */

Sheet Together::MakePlayers(const Ask &ask)
{
	Sheet s;
	const World *w = this->Now();
	const on::Party *p = this->Who();
	if (!w || !w->Money() || !p) { s.gone = true; return s; }
	const auto &companies = w->Money()->companies;
	const on::Person *me = p->Find(p->Me());
	const bool rules = this->Rules(), guest = this->inside;
	const uint8_t mine = p->Company();
	s.title = "Players"; s.icon = "Players"; s.company = mine;
	s.parts.push_back(Tabs(ask, true));

	auto nameof = [&](uint8_t id) { auto c = companies.find(id); return c == companies.end() ? std::string("Watches") : c->second.name; };
	Part list;
	list.kind = Part::Kind::Table; list.empty = "Nobody is here.";
	list.columns = {Title(ask, 0, "Name", "Somebody with a long name", false, true), Title(ask, 0, "Company", "Iversen Transport & Sons"), Title(ask, 0, "Connection", "is loading", true)};
	for (const on::Person &o : p->People()) {
		Row r;
		r.key = o.id;
		Cell name = Say(o.name + (o.id == p->Me() ? " (you)" : ""), o.id == p->Me() ? Tone::Title : Tone::Normal);
		name.icon = o.host ? "Host" : o.manager ? "Settings" : "Person";
		name.tip = o.host ? "This game runs on their computer" : o.manager ? "Looks after this game too" : "";
		Cell company = Say(nameof(o.company), companies.contains(o.company) ? Tone::Company : Tone::Dim);
		if (auto c = companies.find(o.company); c != companies.end()) { company.company = c->first; company.colour = c->second.colours[0]; }
		Cell line = o.host ? Say("") : !o.here ? Say("is loading", Tone::Dim) : Say(o.behind > 40 ? "is behind" : std::to_string(o.delay) + " ms", o.behind > 40 || o.delay > 400 ? Tone::Warning : Tone::Normal);
		r.cells = {name, company, line};
		if (o.id != p->Me()) {
			const bool quiet = this->silent.contains(o.id);
			Ask talk = To(ask, Window::Chat);
			talk.filter = {2 + o.id};
			r.buttons.push_back(Press(1, "Chat", "", "Write only to " + o.name, Go(talk)));
			Button mute = Press(2, quiet ? "Hidden" : "Seen", "", quiet ? "Show what " + o.name + " writes" : "Don't show what " + o.name + " writes", Run([this, id = o.id, quiet] {
				if (quiet) this->silent.erase(id); else this->silent.insert(id);
				if (this->guest) this->guest->Mute(id, !quiet); else if (this->host) this->host->Mute(id, !quiet);
				return std::string();
			}));
			mute.pressed = quiet;
			r.buttons.push_back(mute);
			if (mine && o.company != mine) r.buttons.push_back(Press(3, "Companies", "Invite", o.name + " may play for your company", Run([this, id = o.id] { if (this->inside) this->guest->Invite(id, true); else this->host->Invite(id, true); return std::string(); }, o.name + " may join your company now.")));
			if (rules && !o.host) {
				r.buttons.push_back(Press(4, "Look", "", o.name + " may only watch", Run([this, id = o.id] { return this->Look({on::Manage::What::OnlyWatch, id, 0, "", {}}); })));
				for (bool ban : {false, true}) {
					Input why;
					why.need = Need::Text; why.question = (ban ? "Why may " : "Why must ") + o.name + (ban ? " never come back? They read this." : " leave? They read this.");
					Button b = Press(ban ? 6 : 5, ban ? "Closed" : "Bin", "", ban ? "Remove " + o.name + ", and never let this address in again" : "Remove " + o.name + ". Coming back is possible", why, [this, id = o.id, ban](const Given &g) { return Run([this, id, ban, text = g.text] { return this->Look({ban ? on::Manage::What::Ban : on::Manage::What::Remove, id, 0, text, {}}); }); });
					b.shape = Shape::Danger;
					r.buttons.push_back(b);
				}
			}
		}
		list.rows.push_back(std::move(r));
	}
	list.total = int32_t(list.rows.size());
	s.parts.push_back(list);

	Part table;
	table.kind = Part::Kind::Table; table.title = "Companies"; table.empty = "There are no companies yet.";
	table.columns = {Title(ask, 0, "Company", "Iversen Transport & Sons", false, true), Title(ask, 0, "Players", "10", true), Title(ask, 0, "Who may join", "Only who is invited")};
	for (auto &[id, c] : companies) {
		if (c.computer) continue;
		on::Entry entry = on::Entry::Invited;
		for (const on::Door &d : p->Room().doors) if (d.company == id) entry = d.entry;
		Row r;
		r.key = id;
		Cell name = Say(c.name, id == mine ? Tone::Title : Tone::Company);
		name.company = id; name.colour = c.colours[0];
		r.cells = {name, Number(double(std::count_if(p->People().begin(), p->People().end(), [&](const on::Person &o) { return o.company == id; })), Measure::Count), Say(DOORS[int(entry)])};
		r.cells[2].icon = entry == on::Entry::Open ? "Unlocked" : "Locked";
		if (id != mine) {
			/* The host opens every door of the own game. */
			if (entry == on::Entry::Password && guest) {
				Input in;
				in.need = Need::Text; in.question = "The password of " + c.name + ". Leave it empty when you were in it before";
				r.buttons.push_back(Press(1, "Next", "Join", "Play for this company", in, [this, id = id](const Given &g) { return Run([this, id, text = g.text] { if (this->guest) this->guest->Join(id, text); return std::string(); }); }));
			} else r.buttons.push_back(Press(1, "Next", "Join", entry == on::Entry::Invited && guest ? "Play for this company, when somebody of it has invited you" : "Play for this company", Run([this, id = id] { if (this->inside) this->guest->Join(id); else if (this->host) this->host->Join(id); return std::string(); })));
		}
		table.rows.push_back(std::move(r));
	}
	table.total = int32_t(table.rows.size());
	s.parts.push_back(table);

	Part below;
	below.kind = Part::Kind::Buttons;
	size_t people = 0;
	for (auto &[id, c] : companies) people += !c.computer;
	Button fresh = Press(20, "Companies", "New company", "Start a company of your own", Send(ask, {By(ask, EconomyCommand{StartCompany{}})}, "Your company has started."));
	fresh.badge = "Plus";
	below.buttons.push_back(Grey(fresh, mine ? "You have a company already. Choose to watch first." : int(people) >= p->Room().rules.most_companies ? "This game has no room for another company." : ""));
	below.buttons.push_back(Grey(*std::make_unique<Button>(Press(21, "Look", "Only watch", "Leave your company and only watch. You can come back", Run([this] { if (this->inside) this->guest->Join(0); else if (this->host) this->host->Join(0); return std::string(); }))), mine ? "" : "You only watch already."));
	s.parts.push_back(below);

	if (mine) {
		Part door;
		door.kind = Part::Kind::Buttons; door.title = "Who may join your company";
		on::Entry entry = on::Entry::Invited;
		for (const on::Door &d : p->Room().doors) if (d.company == mine) entry = d.entry;
		for (int k = 0; k < 3; k++) {
			auto set = [this, k](const std::string &text) { if (this->inside) this->guest->SetDoor(on::Entry(k), text); else if (this->host) this->host->SetDoor(on::Entry(k), text); return std::string(); };
			static const char *const TIPS[] = {"Everybody in this game can play for your company", "Who knows the password can join", "Only players whom you invite in the list above"};
			Button b;
			if (k == 1) b = Field(30 + k, "Locked", DOORS[k], TIPS[k], "Password for your company", "", [set](const std::string &t) -> std::string { if (t.empty()) return "Choose a password."; return set(t); });
			else b = Press(30 + k, k ? "Players" : "Unlocked", DOORS[k], TIPS[k], Run([set] { return set(""); }));
			b.shape = Shape::Normal; b.pressed = int(entry) == k;
			door.buttons.push_back(b);
		}
		s.parts.push_back(door);

		/* Who removed the bridge? Many of the same behind each other are one line. */
		struct Did { const on::Deed *last; int many; int64_t cost; };
		std::vector<Did> did;
		const auto &all = p->History();
		for (auto d = all.rbegin(); d != all.rend(); ++d) {
			if (d->company != mine) continue;
			if (!did.empty() && did.back().last->player == d->player && did.back().last->what == d->what) { did.back().many++; did.back().cost += d->cost; continue; }
			if (did.size() == 200) break;
			did.push_back({&*d, 1, d->cost});
		}
		Part past;
		past.kind = Part::Kind::Table; past.title = "Who did what in your company"; past.empty = "Nothing has been done yet.";
		past.columns = {Title(ask, 0, "Name", "Somebody with a long name"), Title(ask, 0, "What", "", false, true), Title(ask, 0, "Ago", "100:00", true, false, "Hours and minutes that were played since then"), Title(ask, 0, "Price", "- $ 1,000,000", true)};
		past.total = int32_t(did.size());
		const int32_t count = std::clamp(ask.count, 1, 500);
		past.from = s.from = std::clamp(ask.from, 0, std::max(0, past.total - count));
		for (int32_t i = past.from; i < std::min(past.total, past.from + count); i++) {
			const Did &x = did[size_t(i)];
			Row r;
			r.key = uint64_t(did.size() - size_t(i));
			const int64_t minutes = int64_t(w->tick - std::min(w->tick, x.last->tick)) / (20 * 60);
			r.cells = {Say(x.last->name), Say(x.last->what + (x.many > 1 ? ", " + Count(x.many) + " times" : "")), Say(Count(minutes / 60) + (minutes % 60 < 10 ? ":0" : ":") + Count(minutes % 60)), Number(double(-x.cost), Measure::Money)};
			if (x.last->x || x.last->y) { Act look; look.look = rvui::Look{{x.last->x / 1000.0, x.last->y / 1000.0}, 300}; r.act = look; r.cells[1].tip = "Click to see where it happened"; }
			past.rows.push_back(std::move(r));
		}
		s.parts.push_back(std::move(past));
	}
	if (guest && me && !me->manager) {
		Part more;
		more.kind = Part::Kind::Buttons;
		more.buttons.push_back(Field(40, "Settings", "Look after this game", "With the password of the manager you can pause, remove players and change the rules", "The password of the manager", "", [this](const std::string &t) -> std::string { if (t.empty()) return "Write the password."; if (this->guest) this->guest->Manager(t); return ""; }));
		more.buttons.back().shape = Shape::Normal;
		s.parts.push_back(more);
	}
	return s;
}

/* ---------------------------------------------------------------- Talking */

Sheet Together::MakeChat(const Ask &ask)
{
	Sheet s;
	const on::Party *p = this->Who();
	const World *w = this->Now();
	if (!p || !w || !w->Money()) { s.gone = true; return s; }
	this->unread = 0;
	s.title = "Chat"; s.icon = "Chat"; s.company = p->Company();
	s.parts.push_back(Tabs(ask, true));

	/* Filter 0: 0 everybody, 1 one's own company, 2 + a player. */
	const int32_t to = ask.Filter(0);
	const on::Person *one = to >= 2 ? p->Find(uint8_t(to - 2)) : nullptr;
	Part list;
	list.kind = Part::Kind::Table; list.empty = "Nobody has said anything yet.";
	list.columns = {Title(ask, 0, "Who", "Somebody with a long name"), Title(ask, 0, "What", "", false, true)};
	const int32_t count = std::clamp(ask.count, 1, 500), total = int32_t(this->chat.size());
	/* The newest at the bottom. Turning the wheel up shows older ones: `from` counts from the newest. */
	list.total = total;
	const int32_t back = std::clamp(ask.from, 0, std::max(0, total - count));
	s.from = back;
	list.from = std::max(0, total - count - back);
	for (int32_t i = list.from; i < std::min(total, list.from + count); i++) {
		const on::Chat &c = this->chat[size_t(i)];
		Row r;
		r.key = uint64_t(i) + 1;
		const bool notice = c.to == on::Chat::To::Notice;
		Cell who = Say(notice ? "" : c.name, Tone::Dim);
		if (const on::Person *from = p->Find(c.from); from && !notice) if (auto k = w->Money()->companies.find(from->company); k != w->Money()->companies.end()) { who.tone = Tone::Company; who.company = k->first; who.colour = k->second.colours[0]; }
		Cell what = Say(c.text, notice ? Tone::Dim : Tone::Normal);
		if (c.to == on::Chat::To::Company) { what.icon = "Companies"; what.tip = "Only for the company"; }
		if (c.to == on::Chat::To::Player) { what.icon = "Person"; what.tip = "Only for one player"; }
		if (c.pointing) { what.icon = "Place"; what.tip = "Click to see the place"; Act a; a.look = rvui::Look{{c.x / 1000.0, c.y / 1000.0}, 400}; r.act = a; }
		r.cells = {who, what};
		list.rows.push_back(std::move(r));
	}
	s.parts.push_back(std::move(list));

	Part say;
	say.kind = Part::Kind::Buttons;
	std::vector<Option> whom{{0, "Players", "Everybody"}};
	if (p->Company()) whom.push_back({1, "Companies", "My company"});
	for (const on::Person &o : p->People()) if (o.id != p->Me()) whom.push_back({2 + o.id, "Person", o.name});
	const bool known = to == 0 || (to == 1 && p->Company()) || one;
	Ask right = ask;
	if (!known) right = ask.With(0, 0);
	Button choose = Choice(10, right, 0, "Players", "Everybody", "Who reads it", whom);
	say.buttons.push_back(choose);
	const int32_t target = known ? to : 0;
	auto send = [this, target](on::Chat c) {
		c.to = target == 0 ? on::Chat::To::Everybody : target == 1 ? on::Chat::To::Company : on::Chat::To::Player;
		if (target >= 2) c.target = uint8_t(target - 2);
		if (this->inside) this->guest->Say(c); else if (this->host) this->host->Say(c);
		return std::string();
	};
	Button text = Field(11, "Chat", "Say something", "Write to the others", "", "", [send](const std::string &t) -> std::string { if (t.empty()) return ""; if (t.size() > on::LONGEST_LIST) return "This is too long. Say it in two parts."; on::Chat c; c.text = t; return send(c); });
	say.buttons.push_back(text);
	Input in;
	in.need = Need::Place; in.question = "Click on the place that the others should see";
	say.buttons.push_back(Press(12, "Place", "Point", "Show the others a place on the map", in, [send](const Given &g) { return Run([send, at = g.place] { on::Chat c; c.text = "Look here."; c.pointing = true; c.x = int32_t(at.x * 1000); c.y = int32_t(at.y * 1000); return send(c); }); }));
	s.parts.push_back(say);
	return s;
}

/* ---------------------------------------------------------------- Looking after the game */

Sheet Together::MakeRules(const Ask &ask)
{
	Sheet s;
	const on::Party *p = this->Who();
	if (!p) { s.gone = true; return s; }
	const on::HouseRules now = p->Room().rules;
	const std::string no = this->Rules() ? "" : "Only the host and who looks after the game can change this.";
	const std::string own = this->inside ? "Only at the computer of the host." : "";
	s.title = "Rules"; s.icon = "Settings"; s.company = p->Company();
	s.parts.push_back(Tabs(ask, true));
	auto change = [this, now](rv::SafeFunction<void(on::HouseRules &)> set) { on::HouseRules r = now; set(r); return this->Look({on::Manage::What::Rules, 0, 0, "", r}); };

	Part game;
	game.kind = Part::Kind::Buttons; game.title = "The game now";
	auto add = [&](Part &part, Button b, const std::string &why) { part.buttons.push_back(Grey(b, why)); };
	const bool paused = p->Room().paused;
	Button pause = Press(10, paused ? "Play" : "Pause", paused ? "Go on" : "Pause", paused ? "Time runs again for everybody" : "Time stands still for everybody", Run([this, paused] { return this->Look({on::Manage::What::Pause, 0, paused ? 0 : 1, "", {}}); }));
	pause.pressed = paused;
	add(game, pause, no);
	Input speeds;
	speeds.need = Need::Pick; speeds.question = "How fast time runs for everybody";
	bool found = false;
	for (int v : {25, 50, 100, 200, 400, 1000}) { Option o{v, "", std::to_string(v) + "%"}; o.now = v == p->Room().speed; found |= o.now; speeds.options.push_back(o); }
	if (!found) { Option o{p->Room().speed, "", std::to_string(p->Room().speed) + "%"}; o.now = true; speeds.options.push_back(o); }
	Button speed = Press(11, "Fast", std::to_string(p->Room().speed) + "%", speeds.question, speeds, [this](const Given &g) { return Run([this, v = int32_t(g.number)] { return this->Look({on::Manage::What::Speed, 0, v, "", {}}); }); });
	speed.shape = Shape::Arrows;
	add(game, speed, no);
	add(game, Press(12, "Save", "Save", "Save the game at the computer of the host", Run([this] { return this->Look({on::Manage::What::Save, 0, 0, "", {}}); }, "The game is saved.")), no);
	s.parts.push_back(game);

	Part people;
	people.kind = Part::Kind::Buttons; people.title = "Players and companies";
	add(people, Field(20, "Sign", now.name, "The name of the game", "Name of the game", now.name, [change](const std::string &t) -> std::string { if (!GoodName(t)) return "This name is not possible."; return change([&](on::HouseRules &r) { r.name = t; }); }), no);
	add(people, Amount(21, "Players", "At most " + std::to_string(now.most_players) + " players", "How many players may be here", now.most_players, 1, 250, [change](int64_t n) { return change([&](on::HouseRules &r) { r.most_players = int32_t(n); }); }), no);
	add(people, Amount(22, "Companies", "At most " + std::to_string(now.most_companies) + (now.most_companies == 1 ? " company" : " companies"), "How many companies players may have", now.most_companies, 1, 15, [change](int64_t n) { return change([&](on::HouseRules &r) { r.most_companies = int32_t(n); }); }), no);
	add(people, Switch(23, "Unlocked", "New companies are open", "A new company lets everybody in, until its players choose something else", now.open_companies, [change] { return change([](on::HouseRules &r) { r.open_companies = !r.open_companies; }); }), no);
	add(people, Switch(24, "Bin", "Close empty companies", "A company without players and vehicles closes after a year", now.close_empty, [change] { return change([](on::HouseRules &r) { r.close_empty = !r.close_empty; }); }), no);
	add(people, Amount(25, "Calendar", now.close_unused ? "Close after " + std::to_string(now.close_unused) + (now.close_unused == 1 ? " month" : " months") : "Never close unused ones", "After so many months without a player a company closes. 0: never", now.close_unused, 0, 1200, [change](int64_t n) { return change([&](on::HouseRules &r) { r.close_unused = int32_t(n); }); }), no);
	s.parts.push_back(people);

	Part time;
	time.kind = Part::Kind::Buttons; time.title = "Time";
	add(time, Switch(30, "Street", "Build while paused", "Building is possible while time stands still", now.build_paused, [change] { return change([](on::HouseRules &r) { r.build_paused = !r.build_paused; }); }), no);
	add(time, Switch(31, "Wait", "Wait for who joins", "Time stands still while somebody loads the world", now.pause_joining, [change] { return change([](on::HouseRules &r) { r.pause_joining = !r.pause_joining; }); }), no);
	add(time, Amount(32, "Pause", now.pause_below ? "Pause below " + std::to_string(now.pause_below) + (now.pause_below == 1 ? " player" : " players") : "Never pause by itself", "Time stands still while fewer people than this play. 0: never", now.pause_below, 0, 250, [change](int64_t n) { return change([&](on::HouseRules &r) { r.pause_below = int32_t(n); }); }), no);
	add(time, Amount(33, "Save", now.keep_every ? "Save every " + std::to_string(now.keep_every) + (now.keep_every == 1 ? " minute" : " minutes") : "Don't save by itself", "Minutes between saving. 0: never", now.keep_every, 0, 1440, [change](int64_t n) { return change([&](on::HouseRules &r) { r.keep_every = int32_t(n); }); }), no);
	add(time, Amount(34, "Calendar", now.again_in ? "Begin again in " + std::to_string(now.again_in) : "Never begin again", "In this year the game begins anew with another world. 0: never", now.again_in, 0, 5000, [change](int64_t n) { return change([&](on::HouseRules &r) { r.again_in = int32_t(n); }); }), !no.empty() ? no : !this->inside && !this->host->make_again ? "Not possible in this game." : "");
	s.parts.push_back(time);

	Part keys;
	keys.kind = Part::Kind::Buttons; keys.title = "Passwords";
	add(keys, Field(40, "Locked", this->password.empty() || this->inside ? "Of the game" : "Of the game: is set", "Who joins must know it. Empty: none. Who is here already stays", "New password of the game", "", [this](const std::string &t) -> std::string { if (t.size() > 100) return "This password is too long."; this->password = t; if (this->host) this->host->Password(t); return ""; }), own);
	add(keys, Field(41, "Settings", "Of the manager", "Who knows it can look after the game from another computer. Empty: nobody", "New password of the manager", "", [this](const std::string &t) -> std::string { if (t.size() > 100) return "This password is too long."; if (this->host) this->host->ManagerPassword(t); return ""; }), own);
	s.parts.push_back(keys);

	if (this->host && !this->inside) if (const auto banned = this->host->Banned(); !banned.empty()) {
		Part list;
		list.kind = Part::Kind::Table; list.title = "Who may not come in"; list.empty = "None.";
		list.columns = {Title(ask, 0, "Player", "192.168.100.100", false, true)};
		for (const std::string &a : banned) {
			if (list.rows.size() >= 200) break;
			Row r;
			r.key = list.rows.size() + 1;
			const auto known = this->barred.find(a);
			r.cells = {Say(known != this->barred.end() ? known->second : a)};
			r.cells[0].tip = a;
			r.buttons.push_back(Press(1, "Unlocked", "Let in", "This player may come in again", Run([this, a] { return this->Look({on::Manage::What::LiftBan, 0, 0, a, {}}); })));
			list.rows.push_back(r);
		}
		list.total = int32_t(list.rows.size());
		s.parts.push_back(list);
	}
	return s;
}

} // namespace rvui
