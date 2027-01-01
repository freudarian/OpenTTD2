// Riverfold: headlines, pages and advice.
#include "rv/paper.h"

namespace rv {

/* How much a player can read. */
constexpr double PAGE_SECONDS = 14, PAGE_REST = 6;   ///< A page stays open, and then there is a rest.
constexpr double QUIET_SECONDS = 480;                ///< After so long without a page, a smaller story fills one.
constexpr int32_t LIGHT_DAYS = 60;                   ///< Older than this it is no story any more.
constexpr double LINE_SECONDS = 7, ADVICE_REST = 45; ///< One small line, and time to act on advice.
constexpr size_t PAGES_WAIT = 2, LINES_WAIT = 5;     ///< More than this is never waiting.
constexpr int32_t ADVICE_AGAIN = 365;                ///< Days.

const char *NameOf(NewsGroup group)
{
	static const char *names[] = {"First arrivals", "Industries", "Companies", "Money and subsidies", "New vehicles", "Accidents and disasters", "Towns", "What stations take", "Advice", ""};
	return names[int(group)];
}

NewsGroup GroupOf(NewsKind kind)
{
	switch (kind) {
		case NewsKind::IndustryPlanned: case NewsKind::IndustryOpens: case NewsKind::IndustryGrows: case NewsKind::IndustryShrinks: case NewsKind::IndustryWarning: case NewsKind::IndustryCloses: return NewsGroup::Industries;
		case NewsKind::CompanyNew: case NewsKind::CompanyShares: case NewsKind::CompanyWarning: case NewsKind::CompanyForSale: case NewsKind::CompanyBought: case NewsKind::CompanyClosed: case NewsKind::GameOver: case NewsKind::Final: case NewsKind::GoalDone: case NewsKind::GoalFailed: case NewsKind::StoryWon: case NewsKind::StoryLost: case NewsKind::RightsGiven: case NewsKind::Milestone: return NewsGroup::Companies;
		case NewsKind::FirstArrival: return NewsGroup::Arrivals;
		case NewsKind::StationAccepts: case NewsKind::StationGone: return NewsGroup::Stations;
		case NewsKind::VehicleNew: case NewsKind::VehicleOffer: case NewsKind::TrainLost: case NewsKind::TrainLoss: case NewsKind::TrainOld: case NewsKind::TrainWaits: case NewsKind::TrainOrders: case NewsKind::TrainJam: case NewsKind::TrainReplace: return NewsGroup::Vehicles;
		case NewsKind::Accident: case NewsKind::Disaster: return NewsGroup::Accidents;
		case NewsKind::TownNew: case NewsKind::TownGrows: case NewsKind::TownBuilding: case NewsKind::TownWorks: case NewsKind::TownBribe: case NewsKind::GreatWished: case NewsKind::GreatOpens: case NewsKind::ScenicLine: case NewsKind::ShopsFull: case NewsKind::GreatEnds: return NewsGroup::Towns;
		default: return NewsGroup::Money;
	}
}

PaperEra EraOf(int32_t year) { return year < 1930 ? PaperEra::Engraved : year < 1986 ? PaperEra::BlackAndWhite : PaperEra::Colour; }

/** Headlines. @ is the name. A kind without a name in the news only uses the ones without @. */
static const std::vector<const char *> &HeadlinesOf(NewsKind kind)
{
	static const std::map<NewsKind, std::vector<const char *>> all{
		{NewsKind::IndustryPlanned, {"Builders arrive: @", "Fences go up for @", "Something is being built out there"}},
		{NewsKind::IndustryOpens, {"@ opens its gates", "Ribbon cut, cake eaten: @ is open", "First whistle blows at @", "New work for early risers"}},
		{NewsKind::IndustryGrows, {"Busy days at @", "@ cannot keep up", "More of everything from @", "Extra shifts, extra sandwiches"}},
		{NewsKind::IndustryShrinks, {"Quiet days at @", "@ slows down", "Fewer boots in the mud at @"}},
		{NewsKind::IndustryWarning, {"Worries at @", "Who will save @?", "Long faces in the canteen"}},
		{NewsKind::IndustryCloses, {"@ closes for good", "Last shift at @", "The lights go out at @"}},
		{NewsKind::CompanyNew, {"@ enters the transport trade", "A new face at the station: @", "@ buys a very large map"}},
		{NewsKind::CompanyWarning, {"@ in trouble", "The bank telephones @ again", "Empty tills at @"}},
		{NewsKind::CompanyForSale, {"For sale: @", "@ looks for a buyer", "One railway company, slightly used"}},
		{NewsKind::CompanyBought, {"@ gets a new owner", "Goodbye, @", "@ is sold"}},
		{NewsKind::CompanyClosed, {"@ is no more", "Curtains for @", "The last train of @"}},
		{NewsKind::GameOver, {"The end of the line", "Thank you for travelling with @"}},
		{NewsKind::YearEnds, {"The books of @ are closed", "Another year, another ledger"}},
		{NewsKind::Final, {"The grand final reckoning", "And now, the results"}},
		{NewsKind::SubsidyOffered, {"New subsidy on offer", "Subsidy for a new connection"}},
		{NewsKind::SubsidyWon, {"@ wins the subsidy", "Subsidy awarded to @", "A cheque, a handshake, and @"}},
		{NewsKind::SubsidyOver, {"The subsidy has ended", "Back to the normal rate"}},
		{NewsKind::RecessionStarts, {"Hard times ahead", "Belts are tightened", "Shops half empty, pubs half full"}},
		{NewsKind::RecessionEnds, {"The good times are back", "Smoke from the chimneys again", "Purses open once more"}},
		{NewsKind::PricesStop, {"Bread costs the same as last year", "Prices stand still"}},
		{NewsKind::FirstArrival, {"Flags and brass band in @", "Whole town turns out at @", "@ welcomes its first arrival", "Mayor loses hat in the crowd at @"}},
		{NewsKind::StationAccepts, {"Changes at @"}},
		{NewsKind::VehicleNew, {"Here comes the @", "First look at the @", "Engineers proud of the @", "Faster, shinier: the @"}},
		{NewsKind::VehicleOffer, {"First pick of the @", "A salesman at the door, with the @"}},
		{NewsKind::Accident, {"Terrible accident at @", "The country mourns after accident at @", "Disaster on the line"}},
		{NewsKind::TownNew, {"@ is on the map", "First houses in @", "A town is born: @"}},
		{NewsKind::Disaster, {"Disaster strikes @", "@ will not forget this day", "What happened last night?"}},
		{NewsKind::RightsGiven, {"@ has the town to itself", "Town hall chooses @"}},
		{NewsKind::TownGrows, {"@ keeps growing", "Full houses in @", "@ needs a larger map"}},
		{NewsKind::GreatWished, {"@ looks for a sponsor", "A great project in @"}},
		{NewsKind::GreatOpens, {"All of @ celebrates", "The ribbon is cut in @"}},
		{NewsKind::ScenicLine, {"The most beautiful ride of the land", "Window seats sold out"}},
		{NewsKind::CompanyShares, {"A word from @", "@ calls on you"}},
		{NewsKind::GreatEnds, {"@ gives up its great project", "Only a fence is left in @"}},
		{NewsKind::ShopsFull, {"Full shelves in @", "Sale of the year in @"}},
		{NewsKind::TownBuilding, {"Something to be proud of in @", "Scaffolding down in @", "@ builds"}},
		{NewsKind::TownWorks, {"Mind the hole in @", "Shovels out in @", "Detours in @"}},
		{NewsKind::TownBribe, {"An envelope too many in @", "Red faces at the town hall of @", "Council of @ counts its change"}},
		{NewsKind::TrainLost, {"Where is @?", "@ takes the scenic way"}},
		{NewsKind::TrainLoss, {"@ costs more than it earns", "Empty seats, full bills: @"}},
		{NewsKind::TrainOld, {"Many happy returns, @", "@ creaks at the joints"}},
		{NewsKind::TrainWaits, {"@ waits in its shed"}},
		{NewsKind::TrainOrders, {"Where to, asks @", "@ reads its orders twice"}},
		{NewsKind::TrainJam, {"After you! No, after you!", "Nothing moves around @"}},
		{NewsKind::TrainReplace, {"@ will have to do a little longer"}},
		{NewsKind::Message, {"News of @", "A letter from the reader of @", "@: the story goes on"}},
		{NewsKind::GoalDone, {"@ does it", "One more thing done", "A tick on the list of @"}},
		{NewsKind::GoalFailed, {"Too late for @", "The clock was faster", "So close, @"}},
		{NewsKind::StoryWon, {"@ has done it all", "Three cheers for @", "Speeches, cake, and @"}},
		{NewsKind::StoryLost, {"It was not to be for @", "Another time, @"}},
		{NewsKind::Milestone, {"A great day for @", "@ has something to celebrate", "One for the history book of @"}},
		{NewsKind::StationGone, {"@ disappears from the timetable", "No more trains at @"}},
	};
	static const std::vector<const char *> none{"News"};
	auto found = all.find(kind);
	return found == all.end() ? none : found->second;
}

/** A second sentence for a page, in the tone of an old local paper. @ is the name, as in the headlines. None: the news is enough. */
static const std::vector<const char *> &StoriesOf(NewsKind kind)
{
	static const std::map<NewsKind, std::vector<const char *>> all{
		{NewsKind::IndustryPlanned, {"Neighbours come to look over the fence every evening.", "The foreman promises to be ready in time, and nobody believes it."}},
		{NewsKind::IndustryOpens, {"The first workers stood at the gate before the gatekeeper did.", "Work shoes are sold out in all shops nearby.", "Whoever has something to carry can ask at the gate."}},
		{NewsKind::IndustryGrows, {"Somebody has ordered a second kettle for the canteen.", "The night shift asks for better lamps, and gets them."}},
		{NewsKind::IndustryCloses, {"The oldest worker took the sign from the gate home.", "On the last day the soup in the canteen was free.", "Where the loads stood, grass will grow."}},
		{NewsKind::CompanyNew, {"New faces are welcome, as long as they are on time.", "The office has one desk, one lamp and great plans."}},
		{NewsKind::CompanyWarning, {"At the bank they speak softly about it.", "Suppliers like to be paid in advance now."}},
		{NewsKind::CompanyForSale, {"The desks and the biscuits are part of the price.", "Serious offers only, writes the bank."}},
		{NewsKind::CompanyBought, {"The new sign is painted, and the old one goes to the museum.", "Nobody on the platform noticed a difference."}},
		{NewsKind::CompanyClosed, {"Whoever left last switched off the lights.", "Travellers keep their tickets to remember it."}},
		{NewsKind::SubsidyOffered, {"The offer hangs on every notice board.", "At the town hall they wait beside the telephone."}},
		{NewsKind::SubsidyWon, {"Many hands were shaken today.", "The cheque was wider than the door of the town hall."}},
		{NewsKind::RecessionStarts, {"The cakes in the shop windows get smaller.", "Grandmothers say that they have seen worse."}},
		{NewsKind::RecessionEnds, {"The baker lights the second oven again.", "People look at shop windows again, and even go in."}},
		{NewsKind::FirstArrival, {"The schools gave all children the day off.", "The band knew three songs, and played each of them twice.", "The speech of the mayor was lost in the applause.", "The oldest inhabitant was the first to wave."}},
		{NewsKind::VehicleNew, {"Children know all its numbers by heart already.", "Crews stood in line to sit in it once.", "Our reporter was allowed to touch it, but not to drive it."}},
		{NewsKind::Accident, {"An inquiry must show how this could happen.", "The flags hang at half mast today."}},
		{NewsKind::Disaster, {"Helpers came from all sides.", "Nobody talks about anything else today."}},
		{NewsKind::TownNew, {"The first baker has come, so people will stay.", "There is a street, a pump, and a plan for much more."}},
		{NewsKind::RightsGiven, {"Others call it unfair, and ask how it was done."}},
		{NewsKind::TownBribe, {"The envelope lies in the safe of the council now.", "The council will talk about it for a long time."}},
		{NewsKind::TownGrows, {"The school in @ needs more chairs.", "The postman has asked for a second bag.", "In the evening every table in the inn is taken."}},
		{NewsKind::TownBuilding, {"The pigeons have found the roof already.", "Everybody in @ had a better plan, and nobody had drawn it."}},
		{NewsKind::GreatWished, {"The drawings hang in the town hall, and everybody has an opinion.", "Only the money is missing."}},
		{NewsKind::GreatOpens, {"The fireworks were seen from far away.", "The doors stay open until the last visitor has seen it."}},
		{NewsKind::ScenicLine, {"Some stay on board and ride back at once.", "The seats at the window are always taken first."}},
		{NewsKind::Milestone, {"The bookkeeper wrote it down twice, to be sure.", "There was cake for everybody in the office."}},
		{NewsKind::GoalDone, {"In the office somebody opened a bottle.", "The next plan hangs on the wall already."}},
	};
	static const std::vector<const char *> none;
	auto found = all.find(kind);
	return found == all.end() ? none : found->second;
}

/** Small news that makes a good page on a quiet day. */
static bool IsLight(NewsKind kind)
{
	switch (kind) {
		case NewsKind::IndustryPlanned: case NewsKind::CompanyNew: case NewsKind::SubsidyOffered: case NewsKind::TownGrows: case NewsKind::TownBuilding: case NewsKind::GreatWished: case NewsKind::ScenicLine: case NewsKind::GoalDone: case NewsKind::Milestone: return true;
		default: return false;
	}
}

static PageLook LookOf(const News &n)
{
	if (n.kind == NewsKind::VehicleNew || n.kind == NewsKind::VehicleOffer) return PageLook::Vehicle;
	NewsGroup g = GroupOf(n.kind);
	if (g == NewsGroup::Companies && (n.actor || n.about.type == Party::Type::Head)) return PageLook::Company;
	return n.x || n.y ? PageLook::Place : PageLook::Text;
}

/** Many of the same become one sentence. */
std::string OneFor(NewsKind kind, int count)
{
	const std::string n = std::to_string(count);
	switch (kind) {
		case NewsKind::IndustryPlanned: return n + " industries are being built.";
		case NewsKind::IndustryOpens: return n + " industries open.";
		case NewsKind::IndustryGrows: return n + " industries produce more.";
		case NewsKind::IndustryShrinks: return n + " industries produce less.";
		case NewsKind::IndustryWarning: return n + " industries may close.";
		case NewsKind::IndustryCloses: return n + " industries close.";
		case NewsKind::SubsidyOffered: return n + " new subsidies are offered.";
		case NewsKind::SubsidyOver: return n + " subsidies are over.";
		case NewsKind::StationAccepts: return n + " stations take other cargo than before.";
		case NewsKind::FirstArrival: return n + " stations celebrate a first arrival.";
		case NewsKind::VehicleNew: return n + " new vehicles can be bought.";
		case NewsKind::TrainOld: return n + " vehicles are getting old.";
		case NewsKind::TrainLost: return n + " vehicles find no way to their goal.";
		case NewsKind::TrainWaits: return n + " vehicles wait in a depot.";
		case NewsKind::TrainOrders: return n + " vehicles have orders that need a look.";
		case NewsKind::TrainJam: return n + " jams held up vehicles.";
		case NewsKind::TrainReplace: return n + " messages about replacing vehicles.";
		default: return "";
	}
}

NewsDesk::NewsDesk(uint8_t company, const std::string &town, uint32_t seed) : company(company), seed(seed)
{
	static const char *names[] = {"The @ Lantern", "The @ Whistle", "@ Morning Post", "The @ Courier", "@ Evening Echo", "The @ Signal", "The @ Kettle", "@ Weekly Observer"};
	this->paper = names[Hash(1, 2, seed) % 8];
	this->paper.replace(this->paper.find('@'), 1, town.empty() ? "Riverfold" : town);
	/* Quiet where it could become too much. The player can change all of it. */
	auto set = [&](NewsGroup g, Show mine, Show others) { this->choice[size_t(g)] = {mine, others}; };
	set(NewsGroup::Industries, Show::Page, Show::Page);
	set(NewsGroup::Arrivals, Show::Page, Show::Small);
	set(NewsGroup::Money, Show::Page, Show::Page);
	set(NewsGroup::Stations, Show::Small, Show::Off);
	set(NewsGroup::Advice, Show::Page, Show::Off);
}

Page NewsDesk::MakePage(const News &n)
{
	Page p;
	Date date = DateOf(n.day);
	p.news = n.id; p.look = LookOf(n); p.era = EraOf(date.year);
	p.paper = this->paper; p.date = TextOf(date); p.text = n.text;
	p.about = n.about; p.x = n.x; p.y = n.y; p.has_place = n.x || n.y;
	p.company = n.actor ? n.actor : n.about.type == Party::Type::Head ? uint8_t(n.about.id) : 0;
	p.number = n.number;
	p.seconds = PAGE_SECONDS;
	/* The next version that fits. Each game begins with another one. */
	const std::vector<const char *> &list = HeadlinesOf(n.kind);
	for (size_t tries = 0; tries < list.size(); tries++) {
		p.headline = list[(Hash(int32_t(n.kind), 5, this->seed) + uint32_t(this->versions[size_t(n.kind)]++)) % list.size()];
		if (!n.who.empty() || p.headline.find('@') == std::string::npos) break;
		p.headline = "News from the region";
	}
	if (size_t at = p.headline.find('@'); at != std::string::npos) p.headline.replace(at, 1, n.who);
	if (n.kind == NewsKind::Accident && n.number > 0) p.text += n.number == 1 ? " One person died." : " " + std::to_string(n.number) + " people died.";
	if (const std::vector<const char *> &stories = StoriesOf(n.kind); !stories.empty()) {
		std::string story = stories[(Hash(int32_t(n.kind), 6, this->seed) + uint32_t(this->versions[size_t(n.kind)])) % stories.size()];
		const size_t at = story.find('@');
		if (at != std::string::npos) story.replace(at, 1, n.who);
		if (at == std::string::npos || !n.who.empty()) p.text += " " + story;
	}
	return p;
}

void NewsDesk::AddLine(Line line)
{
	for (Line &l : this->lines) {
		if (l.kind != line.kind || l.mine != line.mine) continue;
		if (l.text == line.text) return;
		std::string text = OneFor(line.kind, l.count + 1);
		if (text.empty()) continue;
		l.count++; l.text = text; l.day = line.day; l.has_place = false;
		return;
	}
	this->lines.push_back(std::move(line));
	if (this->lines.size() > LINES_WAIT) this->lines.pop_front(); // It is still in the list of the past.
}

void NewsDesk::Read(const Economy &economy)
{
	for (const News &n : economy.news) {
		if (n.id <= this->last) continue;
		this->last = n.id;
		if (n.company && n.company != this->company) continue;
		Line line;
		line.group = GroupOf(n.kind); line.kind = n.kind; line.text = n.text; line.day = n.day; line.x = n.x; line.y = n.y; line.has_place = n.x || n.y;
		line.mine = n.company == this->company || n.actor == this->company;
		this->past.push_back(line);
		if (this->past.size() > 1000) this->past.pop_front();
		if (!this->started) continue;
		const NewsChoice &c = this->choice[size_t(line.group)];
		Show show = line.mine ? c.mine : c.others;
		if (show == Show::Off || n.weight == 0) continue;
		if (show == Show::Page && n.weight == 1 && IsLight(n.kind)) this->light = n;
		if (show == Show::Small || n.weight == 1) { this->AddLine(std::move(line)); continue; }
		/* Too many pages: the oldest one becomes a small line. News about the player goes before other news. */
		this->pages.push_back(this->MakePage(n));
		if (this->pages.size() > PAGES_WAIT) {
			auto drop = this->pages.begin();
			for (auto p = this->pages.begin(); p != this->pages.end(); ++p) if (p->company != this->company) { drop = p; break; }
			for (const Line &l : this->past) if (drop->text.starts_with(l.text)) { Line copy = l; this->AddLine(std::move(copy)); break; }
			this->pages.erase(drop);
		}
	}
	if (this->light && economy.clock.calendar - this->light->day > LIGHT_DAYS) this->light.reset();
	this->started = true;
}

std::optional<Page> NewsDesk::NextPage(double now)
{
	if (!this->page_last) this->page_last = now; // A game does not begin with a small story.
	if (this->pages.empty() && this->light && now - *this->page_last > QUIET_SECONDS) this->pages.push_back(this->MakePage(*this->light));
	if (this->pages.empty() || now < this->page_until) return {};
	this->light.reset();
	this->page_last = now;
	Page p = std::move(this->pages.front());
	this->pages.pop_front();
	this->page_until = now + p.seconds + PAGE_REST;
	return p;
}
void NewsDesk::ClosePage(double now) { this->page_until = std::min(this->page_until, now + PAGE_REST); }

std::optional<Line> NewsDesk::NextLine(double now)
{
	if (this->lines.empty() || now < this->line_until) return {};
	Line l = std::move(this->lines.front());
	this->lines.pop_front();
	this->line_until = now + LINE_SECONDS;
	return l;
}

/* ---------------------------------------------------------------- Advice */

static std::string Vehicles(const Advice &a)
{
	const bool one = a.vehicles.size() == 1;
	if (one) return a.names[0];
	static const char *many[] = {"trains", "buses", "ships", "aircraft"};
	return std::to_string(a.vehicles.size()) + " " + (a.fleet == Fleet::Road && a.truck ? "trucks" : many[int(a.fleet)]);
}

void PutIntoWords(Advice &a)
{
	const bool one = a.vehicles.size() == 1;
	auto say = [&](const char *is, const char *are, const char *remedy) { a.text = Vehicles(a) + " " + (one ? is : are); a.remedy = remedy; };
	switch (a.kind) {
		case AdviceKind::Lost: say("cannot find its way.", "cannot find their way.", "Look for a gap in the track, a signal that points the wrong way, or a stop that no longer exists."); break;
		case AdviceKind::Loss: say("lost money last year.", "lost money last year.", "Try a longer trip, wait for a full load, or sell what is too much for this line."); break;
		case AdviceKind::Old: say("is getting old.", "are getting old.", "Old vehicles break down more often. Replace them, or switch on automatic renewal."); break;
		case AdviceKind::Orders: say("has orders that don't fit together.", "have orders that don't fit together.", "Check for a stop that comes twice, or one that this kind of vehicle cannot use."); break;
		case AdviceKind::NoOrders: say("has nothing to do.", "have nothing to do.", "Give at least two stops, and then let it go."); break;
		case AdviceKind::ShortPlatform: say("is longer than its platform.", "are longer than their platforms.", "Make the platform longer, or the train shorter. Until then loading takes several times as long."); break;
		case AdviceKind::ShortRunway: say("needs a longer runway.", "need a longer runway.", "Choose a larger airport or a smaller aircraft. Landing here is dangerous."); break;
		case AdviceKind::FarDepot: say("finds no depot near its line.", "find no depot near their lines.", "So nothing is repaired or renewed. Put a depot where they come past, or give them an order for one."); break;
		case AdviceKind::HoldsUp: say("holds up others while it waits.", "hold up others while they wait.", "Build a loop where it waits, before the branch, so that trains to other places can pass. Where many trains cross, a bridge for one of the tracks is better."); break;
		default: break;
	}
}

void NewsDesk::Advise(AdviceKind kind, uint32_t vehicle, const std::string &name, Fleet fleet, bool truck, int32_t day)
{
	if (this->choice[size_t(NewsGroup::Advice)].mine == Show::Off) return;
	auto [when, fresh] = this->told.try_emplace({kind, vehicle}, day);
	if (!fresh && day - when->second < ADVICE_AGAIN) return;
	when->second = day;
	for (Advice &a : this->advice) if (a.kind == kind && a.fleet == fleet && a.truck == truck) { a.vehicles.push_back(vehicle); a.names.push_back(name); return; }
	Advice a;
	a.kind = kind; a.fleet = fleet; a.truck = truck; a.vehicles = {vehicle}; a.names = {name};
	this->advice.push_back(std::move(a));
}

void NewsDesk::Solved(AdviceKind kind, uint32_t vehicle)
{
	this->told.erase({kind, vehicle});
	for (Advice &a : this->advice) if (a.kind == kind) for (size_t i = 0; i < a.vehicles.size(); i++) if (a.vehicles[i] == vehicle) { a.vehicles.erase(a.vehicles.begin() + i); a.names.erase(a.names.begin() + i); break; }
	std::erase_if(this->advice, [](const Advice &a) { return a.vehicles.empty(); });
}

std::optional<Advice> NewsDesk::NextAdvice(double now)
{
	if (this->advice.empty() || now < this->advice_until) return {};
	/* The most urgent kind first. */
	auto best = this->advice.begin();
	for (auto a = this->advice.begin(); a != this->advice.end(); ++a) {
		static const int order[] = {0, 5, 6, 1, 2, 4, 3};
		if (order[int(a->kind)] < order[int(best->kind)]) best = a;
	}
	Advice a = std::move(*best);
	this->advice.erase(best);
	PutIntoWords(a);
	this->advice_until = now + ADVICE_REST;
	return a;
}

std::vector<const Line *> NewsDesk::Find(const std::string &words, NewsGroup group) const
{
	auto low = [](std::string s) { for (char &c : s) if (c >= 'A' && c <= 'Z') c = char(c + 32); return s; };
	const std::string wanted = low(words);
	std::vector<const Line *> out;
	for (auto l = this->past.rbegin(); l != this->past.rend(); ++l) if ((group == NewsGroup::COUNT || l->group == group) && low(l->text).find(wanted) != std::string::npos) out.push_back(&*l);
	return out;
}

} // namespace rv
