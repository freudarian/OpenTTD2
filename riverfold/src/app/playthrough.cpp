/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */


/**
 * @file playthrough.cpp Plays the milestones through the normal controls.
 * The mouse and keyboard are replaced, and nothing else: every change to the world goes through the same
 * clicks, keys and panels that a player uses. Only the camera is put in place directly.
 */

#include "game.h"

#include <chrono>
#include <deque>
#include <numeric>
#include <fstream>
#include <psapi.h>

namespace rf {

namespace {

class Playthrough {
public:
	Playthrough(Game &game, wi::Application &application, const std::string &part, const std::filesystem::path &folder, bool &failed) :
		game(game), application(application), folder(folder), failed(failed)
	{
		std::filesystem::create_directories(folder);
		this->log.open(folder / ("report-" + part + ".txt"), std::ios::trunc);
		if (part == "earn") {
			this->Earn();
		} else if (part == "limits") {
			this->Limits();
		} else if (part == "slope") {
			this->Slope();
		} else if (part == "rails") {
			this->Rails();
		} else if (part == "towns") {
			this->Towns();
		} else if (part == "houses") {
			this->Houses();
		} else if (part == "options") {
			this->Options();
		} else if (part == "look") {
			this->LookAround();
		} else if (part == "buses") {
			this->Buses();
		} else if (part == "host" || part == "guest") {
			this->Together(part == "host");
		} else if (part == "crossing") {
			this->Crossing();
		} else if (part == "windows") {
			this->Windows();
		} else if (part == "saves") {
			this->Saves();
		} else if (part == "size") {
			this->Size();
		} else if (part == "speed") {
			this->Speed();
		} else {
			this->Draw();
		}
	}

	bool Step(Input &in, float dt)
	{
		this->time += dt;
		this->total += dt;
		if (this->total > 170) {
			this->Check("finishes in time", false, "stopped at step " + std::to_string(this->done));
			return false;
		}
		if (this->steps.empty()) {
			this->log << (this->failures == 0 ? "All checks passed.\n" : std::to_string(this->failures) + " checks failed.\n");
			this->log.flush();
			this->failed = this->failures != 0;
			return false;
		}
		/* A step may add steps after itself, so take it out of the list while it runs. */
		Action action = std::move(this->steps.front());
		this->steps.pop_front();
		if (action(in)) {
			this->time = 0;
			this->done++;
		} else {
			this->steps.push_front(std::move(action));
		}
		return true;
	}

private:
	using Action = std::function<bool(Input &)>;

	Game &game;
	wi::Application &application;
	std::filesystem::path folder;
	bool &failed;
	std::ofstream log;
	std::deque<Action> steps;
	double time = 0; ///< Seconds in the current step.
	double total = 0;
	int done = 0;
	int failures = 0;
	uint64_t arrivals_before = 0; ///< Something to compare with later.

	/* Notes between steps. */
	uint64_t hash = 0;
	Money balance = 0;
	double height = 0;
	uint64_t last_tick = 0;
	double last_position = 0;
	Money income = 0;
	uint64_t paid_at = 0;
	double worst_wheel = 0, worst_jump = 0, travelled = 0;
	double top_speed = 0;
	int frames = 0;
	double longest = 0, total_before = 0; ///< Seconds.
	std::chrono::steady_clock::time_point started;

	void Check(const std::string &name, bool good, const std::string &detail = {})
	{
		if (!good) this->failures++;
		this->log << (good ? "ok    " : "FAIL  ") << name << (detail.empty() ? "" : "  (" + detail + ")") << "\n";
		this->log.flush();
	}

	static std::string Number(double value, const char *format = "%.2f")
	{
		char buffer[64];
		std::snprintf(buffer, sizeof(buffer), format, value);
		return buffer;
	}

	/* ---- Building blocks. ---- */

	void Do(std::function<void()> f) { this->steps.push_back([f = std::move(f)](Input &) { f(); return true; }); }
	void Wait(double seconds) { this->steps.push_back([this, seconds](Input &) { return this->time >= seconds; }); }
	void WaitUntil(std::function<bool()> f, double limit) { this->steps.push_back([this, f = std::move(f), limit](Input &) { return f() || this->time > limit; }); }

	void Key(int key, std::initializer_list<int> with = {})
	{
		const std::vector<int> modifiers = with;
		this->steps.push_back([key, modifiers](Input &in) {
			in.held.insert(modifiers.begin(), modifiers.end());
			in.held.insert(key);
			in.pressed.insert(key);
			return true;
		});
		this->steps.push_back([](Input &in) { in.held.clear(); return true; });
	}

	void Look(std::function<Vec3()> at, double yaw, double pitch, double distance)
	{
		this->steps.push_back([this, at, yaw, pitch, distance](Input &) {
			Camera &c = this->game.GetCamera();
			c.target = at();
			c.yaw = yaw;
			c.pitch = pitch;
			c.distance = distance;
			return this->time > 0.5 && (this->game.GetScenery().IsSettled() || this->time > 5);
		});
	}

	/** Click on a place in the world, wherever it is on the screen. */
	void ClickWorld(std::function<Vec3()> at)
	{
		this->steps.push_back([this, at](Input &in) {
			const auto s = this->game.ToScreen(at());
			if (s.has_value()) {
				in.x = s->x;
				in.y = s->z;
			}
			return this->time > 0.05;
		});
		this->steps.push_back([](Input &in) { in.left = true; return true; });
		this->steps.push_back([](Input &in) { in.left = false; return true; });
	}

	/** Point at a place without clicking. */
	void PointAt(std::function<Vec3()> at)
	{
		this->steps.push_back([this, at](Input &in) {
			const auto s = this->game.ToScreen(at());
			if (s.has_value()) {
				in.x = s->x;
				in.y = s->z;
			}
			return this->time > 0.05;
		});
	}

	Vec3 Ground(Vec2 p) const { return {p.x, std::max(this->game.GetWorld().Ground().HeightAt(p), World::WATER_LEVEL), p.z}; }

	void ClickGround(Vec2 p)
	{
		this->Look([this, p] { return this->Ground(p); }, 0, 1.2, 260);
		this->ClickWorld([this, p] { return this->Ground(p); });
	}

	void ClickHandle(size_t i)
	{
		auto at = [this, i] {
			const auto &points = this->game.GetDraft().points;
			if (i >= points.size()) return Vec3{};
			return Vec3{points[i].pos.x, points[i].height, points[i].pos.z};
		};
		this->Look(at, 0, 1.2, 260);
		this->ClickWorld(at);
	}

	void ClickButton(const std::string &label)
	{
		this->steps.push_back([this, label](Input &in) {
			const auto s = this->game.FindButton(label);
			if (!s.has_value()) {
				if (this->time > 1) this->Check("button " + label + " is on the screen", false);
				return this->time > 1;
			}
			in.x = s->x;
			in.y = s->z;
			return true;
		});
		this->steps.push_back([](Input &in) { in.left = true; return true; });
		this->steps.push_back([](Input &in) { in.left = false; return true; });
	}

	void PointAtButton(const std::string &label)
	{
		this->steps.push_back([this, label](Input &in) {
			const auto s = this->game.FindButton(label);
			this->Check("button " + label + " is on the screen", s.has_value());
			if (s.has_value()) {
				in.x = s->x;
				in.y = s->z;
			}
			return true;
		});
	}

	void Type(const std::string &label, std::function<double()> value)
	{
		this->ClickButton(label);
		this->steps.push_back([this, value](Input &) {
			const std::string text = Number(value(), "%.1f");
			std::deque<Action> keys;
			for (char c : text) {
				const int key = c == '.' ? static_cast<int>(wi::input::KEYBOARD_BUTTON_DECIMAL) : c;
				keys.push_back([key](Input &in) { in.pressed.insert(key); return true; });
			}
			keys.push_back([](Input &in) { in.pressed.insert(wi::input::KEYBOARD_BUTTON_ENTER); return true; });
			this->steps.insert(this->steps.begin(), keys.begin(), keys.end());
			return true;
		});
	}
	void Type(const std::string &label, double value) { this->Type(label, [value] { return value; }); }

	void Shot(const std::string &name)
	{
		this->WaitUntil([this] { return this->game.GetScenery().IsSettled(); }, 5);
		this->Wait(0.05);
		this->steps.push_back([this, name](Input &) {
			const auto picture = wi::graphics::GetDevice()->GetBackBuffer(&this->application.swapChain);
			const bool saved = wi::helper::saveTextureToFile(picture, (this->folder / (name + ".png")).string());
			if (!saved) this->Check("picture " + name, false);
			return true;
		});
	}

	void DescribePlan(const char *name)
	{
		this->Do([this, name] {
			const TrackPlan &p = this->game.GetPlan();
			this->log << "      " << name << ": " << Number(p.alignment.Length(), "%.0f") << " m, radius " << Number(p.alignment.TightestRadius(), "%.0f")
				<< " m, grade " << Number(p.alignment.SteepestGrade() * 100) << "%, cost " << p.total;
			for (const StructureSpan &s : p.spans) this->log << ", " << (s.type == StructureType::Bridge ? "bridge " : s.type == StructureType::Tunnel ? "tunnel " : "earth ") << Number(s.from, "%.0f") << "-" << Number(s.to, "%.0f");
			this->log << "\n";
			for (const Issue &i : p.issues) this->log << "      issue: " << i.message << " " << i.fix << "\n";
		});
	}

	bool HasIssue(IssueType type) const
	{
		const auto &issues = this->game.GetPlan().issues;
		return std::any_of(issues.begin(), issues.end(), [type](const Issue &i) { return i.type == type; });
	}

	const Train *Followed() const { return this->game.GetWorld().GetTrain(this->game.GetFollowed()); }

	/** Look at the train in every frame until it has covered a distance. */
	void WatchTrain(const std::string &name, double distance, double limit)
	{
		this->Do([this] {
			this->worst_wheel = this->worst_jump = this->travelled = this->top_speed = 0;
			this->frames = 0;
			this->last_tick = this->game.GetWorld().TickCount();
			if (const Train *t = this->Followed()) this->last_position = t->position;
		});
		this->WaitUntil([this, distance] {
			const Train *train = this->Followed();
			if (train == nullptr) return false;
			const uint64_t ticks = this->game.GetWorld().TickCount() - this->last_tick;
			const double moved = std::abs(train->position - this->last_position);
			this->top_speed = std::max(this->top_speed, train->speed);
			this->worst_jump = std::max(this->worst_jump, moved - static_cast<double>(ticks) / TICKS_PER_SECOND * (this->top_speed + 0.1));
			this->travelled += moved;
			this->last_tick += ticks;
			this->last_position = train->position;
			this->worst_wheel = std::max(this->worst_wheel, this->game.WheelOffset());
			this->frames++;
			return this->travelled >= distance;
		}, limit);
		this->Do([this, name, distance] {
			this->Check(name + ": the train covers the distance", this->travelled >= distance, Number(this->travelled, "%.0f") + " m in " + std::to_string(this->frames) + " frames, top speed " + Number(this->top_speed * 3.6, "%.0f") + " km/h");
			this->Check(name + ": every drawn wheel stays on the rails", this->worst_wheel < 0.01, "largest offset " + Number(this->worst_wheel * 1000, "%.1f") + " mm");
			this->Check(name + ": the train never jumps", this->worst_jump < 0.01);
		});
	}

	void Draw();
	void Earn();
	void Slope();
	void Rails();
	void Towns();
	void Buses();
	void Houses();
	void LookAround();
	void Options();
	void Saves();
	void Windows();
	void Crossing();
	void Together(bool host);
	void Size();
	void StartCreative()
	{
		this->ClickButton("New game");
		this->Wait(0.1);
		this->ClickButton("Start creative");
		this->Wait(0.5);
	}
	void Limits();
	void Speed();

	/* Places for the first track. It leaves at 17 degrees and bends over the river and back. */
	static constexpr double APPROACH = 17 * PI / 180;
	static Vec2 River(double x, double off) { return {x, Land::HomeRiverCentre(x) + off}; }
	static Vec2 Second() { return River(760, -110); }
};

/** Two copies of the game on one computer. Start one as host and one as guest, in folders beside each other. */
void Playthrough::Together(bool host)
{
	auto w = [this]() -> const World & { return this->game.GetWorld(); };
	auto fill = [this](const std::string &field, const std::string &text) {
		this->ClickButton(field);
		for (int i = 0; i < 24; i++) this->Key(wi::input::KEYBOARD_BUTTON_BACKSPACE);
		this->steps.push_back([text](Input &in) { in.typed = text; return true; });
		this->Key(wi::input::KEYBOARD_BUTTON_ENTER);
	};
	auto say = [this](const std::string &text) {
		this->Key(wi::input::KEYBOARD_BUTTON_ESCAPE);
		this->Key(wi::input::KEYBOARD_BUTTON_ENTER);
		this->steps.push_back([text](Input &in) { in.typed = text; return true; });
		this->Key(wi::input::KEYBOARD_BUTTON_ENTER);
	};
	/* A road depot at the first good place in the largest town, with a bus or truck. */
	auto build = [this, w](double from) {
		this->Do([this, w, from] {
			std::deque<Action> later;
			std::swap(later, this->steps);
			const Town *best = nullptr;
			for (const auto &[id, t] : w().Towns()) if (best == nullptr || t.population > best->population) best = &t;
			bool found = false;
			for (const auto &[id, road] : w().Roads().Roads()) {
				if (Distance(road.At(road.Length() / 2).pos.Flat(), best->centre) < from) continue;
				for (double at = 8; at < road.Length() - 8 && !found; at += 6) {
					FacilityDraft d{FacilityKind::RoadDepot, INVALID_ID, at, 1, id};
					if (!PlanFacility(w(), d, this->game.Me()).error.empty()) continue;
					found = true;
					const Vec2 pos = road.At(at).pos.Flat() - LeftOf(FromHeading(road.At(at).heading)) * 5.0;
					this->Key('C');
					this->ClickGround(pos);
				}
				if (found) break;
			}
			this->WaitUntil([this, w] { return std::any_of(w().Facilities().begin(), w().Facilities().end(), [this](const auto &f) { return f.second.owner == this->game.Me(); }); }, 10);
			this->Wait(0.5);
			this->ClickButton("Buy vehicle");
			this->WaitUntil([this] { return this->game.GetSelectedVehicle() != INVALID_ID; }, 10);
			this->Do([this, w] {
				const Carrier *v = w().GetCarrier(this->game.GetSelectedVehicle());
				this->Check("a depot is built and a vehicle bought, for our own company", v != nullptr && v->owner == this->game.Me(), this->game.GetMessage());
			});
			this->steps.insert(this->steps.end(), later.begin(), later.end());
		});
	};
	this->Wait(1);
	if (!host) this->Wait(4); // The server must be there first.
	this->Key('U');
	fill("Name of the player", host ? "Anna" : "Ben");
	fill("Password of the game", "green hills");
	if (host) {
		this->Shot("130-start-together");
		this->ClickButton("Start");
		this->WaitUntil([this] { return this->game.IsWithOthers(); }, 5);
		this->Do([this] { this->Check("the game is open for others", this->game.IsWithOthers(), this->game.GetMessage()); });
		this->Key(wi::input::KEYBOARD_BUTTON_SPACE);
		this->WaitUntil([this] { return this->game.CountPlayers() == 2; }, 60);
		this->Do([this] { this->Check("somebody joins", this->game.CountPlayers() == 2); });
		build(100);
		this->WaitUntil([w] { return w().Companies().size() == 2 && w().RoadVehicles().size() == 2; }, 60);
		this->Do([this, w] { this->Check("the other company and its vehicle are here too", w().Companies().size() == 2 && w().RoadVehicles().size() == 2); });
	} else {
		fill("Address of the server", "localhost");
		this->ClickButton("Join");
		this->WaitUntil([this] { return this->game.IsWithOthers(); }, 60);
		this->Do([this] { this->Check("the world of the server arrives, and we watch first", this->game.IsWithOthers() && this->game.IsWatching(), this->game.GetMessage()); });
		this->Shot("131-watching");
		this->ClickButton("Start a new company");
		this->WaitUntil([this] { return !this->game.IsWatching(); }, 10);
		this->Do([this] { this->Check("we have a company of our own", !this->game.IsWatching() && this->game.Me() == 2); });
		build(250);
	}
	say(host ? "Good morning from the host" : "Hello from the guest");
	this->WaitUntil([this, host] { return this->game.HasChat(host ? "Hello from the guest" : "Good morning"); }, 60);
	this->Do([this, host] { this->Check("the chat arrives", this->game.HasChat(host ? "Hello from the guest" : "Good morning")); });
	this->Key('U');
	this->Key('U');
	this->Shot("132-together");
	this->Wait(6);
	/* The host stops time, so that both can compare their worlds. */
	if (host) this->Key(wi::input::KEYBOARD_BUTTON_SPACE);
	this->Wait(host ? 3 : 8);
	this->Do([this, w] { this->log << "world " << w().TickCount() << " " << w().Hash() << "\n"; });
	this->Wait(host ? 12 : 1);
	if (!host) {
		this->ClickButton("Leave");
		this->Wait(1);
		this->Do([this] { this->Check("after leaving, we keep a copy and go on alone", !this->game.IsWithOthers() && this->game.Me() == 2, this->game.GetMessage()); });
	} else {
		this->Do([this] { this->Check("the guest has left", this->game.CountPlayers() == 1); });
		this->ClickButton("Close");
		this->Wait(0.5);
		this->Do([this, w] { this->Check("the host closes a company that nobody plays for", w().Companies().at(1).gone, this->game.GetMessage()); });
	}
}

/** A train passes a level crossing, and the barriers close for it. */
void Playthrough::Crossing()
{
	auto w = [this]() -> const World & { return this->game.GetWorld(); };
	struct Place { std::array<Vec2, 3> points; Vec2 pos; double heading = 0; bool found = false; };
	auto place = std::make_shared<Place>();
	this->StartCreative();
	this->WaitUntil([w] { return w().Mode() == GameMode::Creative; }, 60);
	this->Wait(1);
	this->Do([this, w, place] {
		for (const auto &[id, road] : w().Roads().Roads()) {
			if (road.Length() < 40 || road.StructureAt(road.Length() / 2) != StructureType::Earth) continue;
			const TrackPose at = road.At(road.Length() / 2);
			const Vec2 across = LeftOf(FromHeading(at.heading));
			TrackDraft draft;
			for (double d : {-170.0, 0.0, 170.0}) {
				const Vec2 q = at.pos.Flat() + across * d;
				if (!w().Ground().Contains(q)) break;
				draft.points.push_back({q, d == 0 ? at.pos.y + 0.05 : w().Ground().HeightAt(q) + 0.5});
			}
			if (draft.points.size() != 3) continue;
			const TrackPlan plan = PlanTrack(w(), draft);
			if (!plan.CanBuild() || plan.crossings.empty()) continue;
			*place = {{draft.points[0].pos, draft.points[1].pos, draft.points[2].pos}, at.pos.Flat(), at.heading, true};
			const CommandResult result = const_cast<World &>(w()).Execute(BuildTrack{draft});
			this->Check("a track crosses a road", result.Succeeded() && !w().Roads().Crossings().empty(), result.error);
			return;
		}
		this->Check("there is a place for a level crossing", false);
	});
	this->Key('T');
	this->Look([this, place] { return this->Ground(place->pos); }, 0.5, 0.22, 48);
	this->Shot("120-crossing-open");
	this->Key(wi::input::KEYBOARD_BUTTON_SPACE);
	auto state = [w] { return w().CrossingStates().empty() ? CrossingState::Open : w().CrossingStates()[0]; };
	this->WaitUntil([state] { return state() != CrossingState::Open; }, 60);
	this->Do([this, state] { this->Check("the lights go on for a train", state() != CrossingState::Open); });
	this->Wait(2.5);
	this->Key(wi::input::KEYBOARD_BUTTON_SPACE);
	this->Shot("121-crossing-closed");
	this->Key(wi::input::KEYBOARD_BUTTON_SPACE);
	this->WaitUntil([state] { return state() == CrossingState::Open; }, 90);
	this->Wait(2.5);
	this->Do([this, state] { this->Check("the crossing opens again", state() == CrossingState::Open); });
}

/** Every window once, and the tools for the land. */
void Playthrough::Windows()
{
	auto w = [this]() -> const World & { return this->game.GetWorld(); };
	const Town *best = nullptr;
	for (const auto &[id, t] : w().Towns()) if (best == nullptr || t.population > best->population) best = &t;
	const Vec2 centre = best->centre;
	/* Even and empty land near the town. */
	auto free = [w, centre](double half, Vec2 not_here = {-1e6, 0}) {
		for (double r = 200; r < 1500; r += 25) {
			for (int k = 0; k < 24; k++) {
				const Vec2 p = centre + FromHeading(k * PI / 12) * r;
				bool good = p.x > 200 && p.z > 200 && p.x < w().Ground().SizeX() - 200 && p.z < w().Ground().SizeZ() - 200 && Distance(p, not_here) > 160;
				for (double x = -half; x <= half && good; x += 8) {
					for (double z = -half; z <= half && good; z += 8) {
						const Vec2 q = p + Vec2{x, z};
						good = !w().IsRiver(q) && w().GetLand().CoverAt(q) != GroundCover::Water && std::abs(w().Ground().HeightAt(q) - w().Ground().HeightAt(p)) < half / 14 && w().Roads().Closest(q, 30).road == INVALID_ID && w().HousesNear(q - Vec2{20, 20}, q + Vec2{20, 20}).empty();
					}
				}
				if (good) return p;
			}
		}
		return centre;
	};
	const Vec2 place = free(60), office = free(40, place);
	auto window = [this](const std::string &button, const std::string &name) {
		this->ClickButton(button);
		this->Wait(0.2);
		this->Shot(name);
	};
	auto write = [this](const std::string &text) {
		this->steps.push_back([text](Input &in) { in.typed = text; return true; });
		this->Key(wi::input::KEYBOARD_BUTTON_ENTER);
	};
	auto drag = [this](Vec2 from, Vec2 to) {
		this->Look([this, from, to] { return this->Ground((from + to) * 0.5); }, 0.2, 0.7, 190);
		this->PointAt([this, from] { return this->Ground(from); });
		this->steps.push_back([](Input &in) { in.left = true; return true; });
		this->PointAt([this, to] { return this->Ground(to); });
		this->steps.push_back([](Input &in) { in.left = false; return true; });
		this->Wait(0.1);
	};
	this->Wait(1);
	window("Settings", "100-settings-money");
	window("Vehicles", "101-vehicles");
	this->ClickButton("Settings");
	this->ClickButton("World");
	this->ClickButton("Disasters");
	this->Do([this, w] { this->Check("a click changes a setting", w().Settings().disasters); });
	this->Shot("102-settings-world");
	window("Company", "103-company-money");
	window("Graphs", "104-graphs");
	window("Score", "105-score");
	window("Subsidies", "106-subsidies");
	this->ClickButton("Owner");
	this->ClickButton("Name of the company");
	for (int i = 0; i < 40; i++) this->Key(wi::input::KEYBOARD_BUTTON_BACKSPACE);
	write("Blue Valley Lines");
	this->Do([this, w] { this->Check("the company gets a new name", w().GetCompany(FIRST_COMPANY).name == "Blue Valley Lines", w().GetCompany(FIRST_COMPANY).name); });
	this->ClickButton("First colour 5");
	this->Shot("107-company");
	this->ClickButton("Build a headquarters");
	this->ClickGround(office);
	this->Do([this, w] { this->Check("the headquarters stands", w().GetCompany(FIRST_COMPANY).headquarters != INVALID_ID, this->game.GetMessage()); });
	this->Look([this, office] { return this->Ground(office); }, 0.6, 0.35, 110);
	this->Shot("108-headquarters");

	window("Land and buildings", "109-land");
	this->ClickButton("Plant trees");
	const size_t before = w().PlantedTrees().size();
	drag(place + Vec2{-50, 10}, place + Vec2{0, 50});
	this->Do([this, w, before] { this->Check("trees are planted", w().PlantedTrees().size() > before, std::to_string(w().PlantedTrees().size() - before) + " trees"); });
	this->ClickButton("Buy land");
	drag(place + Vec2{-40, -50}, place + Vec2{40, -10});
	this->Do([this, w] { this->Check("land is bought", w().Plots().size() > 4, std::to_string(w().Plots().size()) + " plots, " + this->game.GetMessage()); });
	this->ClickButton("Place a sign");
	this->ClickGround(place + Vec2{30, 30});
	this->Wait(0.2);
	write("Future harbour");
	this->Do([this, w] { this->Check("the sign has its text", !w().Signs().empty() && w().Signs().begin()->second.text == "Future harbour", w().Signs().empty() ? "no sign" : w().Signs().begin()->second.text); });
	this->Look([this, place] { return this->Ground(place); }, 0.4, 0.45, 150);
	this->Shot("110-land-tools");
	window("Build an industry", "111-industry");
	this->Key(wi::input::KEYBOARD_BUTTON_ESCAPE);
	window("New game", "112-new-game");
	window("Towns and industries", "113-new-game-towns");
	window("Help", "114-help");
	this->ClickButton("Help");

	/* Strange visitors, all at once. They only come by themselves after some years. */
	this->Do([w, place, this] {
		auto &visitors = const_cast<std::map<uint32_t, Visitor> &>(w().Visitors());
		const double ground = w().Ground().HeightAt(place);
		for (uint8_t k = 0; k < static_cast<uint8_t>(VisitorKind::End); k++) {
			Visitor v;
			v.kind = static_cast<VisitorKind>(k);
			v.pos = place + Vec2{-75.0 + (k % 4) * 50, k < 4 ? 40.0 : -20.0};
			v.height = ground + 18;
			v.heading = 0.4;
			visitors[900000u + k] = v;
		}
	});
	this->Look([this, place] { Vec3 p = this->Ground(place); p.y += 15; return p; }, 0.2, 0.25, 170);
	this->Shot("115-visitors");
	this->Do([w] { const_cast<std::map<uint32_t, Visitor> &>(w().Visitors()).clear(); });
}

/** A new map with growing towns: look around, build a road from a street, and open the windows. */
void Playthrough::Towns()
{
	auto w = [this]() -> const World & { return this->game.GetWorld(); };
	auto largest = [w] {
		const Town *best = nullptr;
		for (const auto &[id, t] : w().Towns()) if (best == nullptr || t.population > best->population) best = &t;
		return *best;
	};
	this->Do([this, w] {
		this->Check("the new map has towns with houses and streets", !w().Towns().empty() && w().Houses().size() > 50 && w().Roads().Roads().size() > 20,
			std::to_string(w().Towns().size()) + " towns, " + std::to_string(w().Houses().size()) + " houses, " + std::to_string(w().Roads().Roads().size()) + " roads, " + std::to_string(w().Industries().size()) + " industries");
	});
	this->Wait(1);
	this->Do([this] { this->Check("no window is open at the start", !this->game.HasSelection()); });
	this->Shot("61-town");
	this->Look([this, largest] { return this->Ground(largest().centre); }, 0.6, 0.28, 210);
	this->Shot("62-streets");
	this->Look([this, largest] { return this->Ground(largest().centre); }, 2.4, 0.12, 60);
	this->Shot("63-street-level");
	this->Look([this, w] { return this->Ground({w().Ground().SizeX() / 2, w().Ground().SizeZ() / 2}); }, 0.4, 0.7, 3400);
	this->Shot("64-map");
	/* One of each kind of industry, a lake, a river and the coast. */
	std::set<IndustryKind> seen;
	for (const Industry &i : w().Industries()) {
		if (i.closed || !seen.insert(i.kind).second) continue;
		this->Look([this, pos = i.pos] { return this->Ground(pos); }, 0.7, 0.35, 190);
		this->Shot(std::string("65-") + GetIndustrySpec(i.kind).name);
	}
	const MapPlan &plan = *w().GetLand().Plan();
	if (!plan.Lakes().empty()) {
		const Lake lake = *std::max_element(plan.Lakes().begin(), plan.Lakes().end(), [](const Lake &a, const Lake &b) { return a.high.x - a.low.x < b.high.x - b.low.x; });
		this->Look([this, lake] { return this->Ground((lake.low + lake.high) * 0.5); }, 0.3, 0.3, 700);
		this->Shot("66-lake");
	}
	if (!plan.Rivers().empty()) {
		const auto &river = *std::max_element(plan.Rivers().begin(), plan.Rivers().end(), [](const auto &a, const auto &b) { return a.points.size() < b.points.size(); });
		this->Look([this, p = river.points[river.points.size() / 2].pos] { return this->Ground(p); }, 1.0, 0.3, 350);
		this->Shot("67-river");
	}
	if (!plan.Fields().empty()) {
		this->Look([this, p = plan.Fields().front().corners[0]] { return this->Ground(p); }, 0.2, 0.3, 300);
		this->Shot("68-fields");
	}

	/* A road from the end of a street into the country. */
	auto spot = std::make_shared<std::pair<Vec2, Vec2>>();
	this->Do([this, w, spot] {
		for (const auto &[id, node] : w().Roads().Nodes()) {
			if (node.roads.size() != 1) continue;
			const double back = w().Roads().Get(node.roads[0])->HeadingFrom(id);
			const Vec2 to = node.pos - FromHeading(back) * 90;
			RoadDraft d;
			d.points = {{node.pos, node.height}, {to, w().Ground().HeightAt(to) + rules::ROAD_DEPTH}};
			d.start.node = id;
			if (!PlanRoad(w(), d).CanBuild()) continue;
			*spot = {node.pos, to};
			this->balance = static_cast<Money>(w().Roads().Roads().size());
			return;
		}
		this->Check("there is a street that can go on", false);
	});
	this->Key('R');
	this->Look([this, spot] { return this->Ground((spot->first + spot->second) * 0.5); }, 0.2, 0.9, 260);
	this->ClickWorld([this, spot] { return this->Ground(spot->first); });
	this->ClickWorld([this, spot] { return this->Ground(spot->second); });
	this->Wait(0.2);
	this->Shot("69-road-plan");
	this->ClickWorld([this, spot] { return this->Ground(spot->second); });
	this->Wait(0.3);
	this->Do([this, w] { this->Check("the mouse builds a road from a street", static_cast<Money>(w().Roads().Roads().size()) == this->balance + 1, this->game.GetMessage()); });
	this->Key(wi::input::KEYBOARD_BUTTON_ESCAPE);
	this->Key(wi::input::KEYBOARD_BUTTON_ESCAPE);
	this->Shot("70-road");

	/* The window of a town, by a click on a house. */
	auto house = std::make_shared<Vec2>();
	this->Do([w, largest, house] {
		double nearest = INFINITY;
		for (const auto &[id, h] : w().Houses()) {
			if (const double d = Distance(h.pos, largest().centre); d < nearest) {
				nearest = d;
				*house = h.pos;
			}
		}
	});
	this->Look([this, house] { return this->Ground(*house); }, 0.2, 1.45, 260);
	this->ClickWorld([this, house] { return this->Ground(*house); });
	this->Wait(0.2);
	this->Do([this, w] { this->Check("a click on a house opens the window of its town", w().Towns().contains(this->game.GetSelectedTown())); });
	this->ClickButton("Towns");
	this->Shot("71-town-windows");
	/* Houses appear while time runs. */
	this->Do([this, w] { this->balance = static_cast<Money>(w().Houses().size()); });
	this->ClickButton("8x");
	this->Wait(20);
	this->Do([this, w] { this->Check("the towns grow", static_cast<Money>(w().Houses().size()) > this->balance, std::to_string(this->balance) + " houses became " + std::to_string(w().Houses().size())); });
	this->Shot("72-later");
	this->ClickButton("Pause");
	this->ClickButton("New game");
	this->Wait(0.2);
	this->Shot("73-new-game");
	this->ClickButton("Start company");
	this->Wait(1);
	this->WaitUntil([w] { return w().TickCount() == 0; }, 30);
	this->Do([this, w] { this->Check("the window starts another map", w().TickCount() == 0 && !w().Towns().empty()); });
	this->Shot("74-another-map");
}

/** A bus and a mail truck in the largest town, and the other climates. */
void Playthrough::Buses()
{
	auto w = [this]() -> const World & { return this->game.GetWorld(); };
	const Town *best = nullptr;
	for (const auto &[id, t] : w().Towns()) if (best == nullptr || t.population > best->population) best = &t;
	const Vec2 centre = best->centre;

	/* The streets that belong together. */
	std::set<RoadID> joined;
	{
		std::vector<RoadID> next{w().Roads().Closest(centre, 300).road};
		while (!next.empty()) {
			const RoadID id = next.back();
			next.pop_back();
			if (!joined.insert(id).second) continue;
			for (RoadNodeID node : {w().Roads().Get(id)->start, w().Roads().Get(id)->end}) {
				for (RoadID other : w().Roads().GetNode(node)->roads) next.push_back(other);
			}
		}
	}
	/* Good places, as a player would see them: many houses around, and not too close together. */
	struct Spot { Vec2 pos; double score; };
	auto find = [w, centre, joined](FacilityKind kind, std::vector<Vec2> others) {
		Spot found{{}, -1};
		for (const auto &[id, road] : w().Roads().Roads()) {
			if (!joined.contains(id)) continue;
			for (double at = 10; at < road.Length() - 5; at += 12) {
				const Vec2 pos = road.At(at).pos.Flat();
				double far_away = INFINITY;
				for (Vec2 o : others) far_away = std::min(far_away, Distance(o, pos));
				if (Distance(pos, centre) > 700 || far_away < (kind == FacilityKind::RoadDepot ? 70 : 60)) continue;
				for (int8_t side : {int8_t{1}, int8_t{-1}}) {
					FacilityDraft d{kind, INVALID_ID, at, side, id};
					const double score = kind == FacilityKind::RoadDepot ? 1000 - Distance(pos, centre) : AcceptanceAround(w(), pos, 48, CargoType::Passengers) + std::min(far_away, 400.0) * 0.12;
					if (score <= found.score || !PlanFacility(w(), d).error.empty()) continue;
					const Vec2 left = LeftOf(FromHeading(road.At(at).heading));
					found = {pos + left * (side > 0 ? -5.0 : 5.0), score};
				}
			}
		}
		return found.pos;
	};
	/* Houses on steep ground, seen from below. */
	struct Hill { double drop; Vec3 pos, down; };
	std::vector<Hill> hills;
	for (const auto &[id, h] : w().Houses()) {
		Hill hill{0, {h.pos.x, h.height, h.pos.z}, {}};
		for (int i = 0; i < 8; i++) {
			const Vec2 p = h.pos + FromHeading(i * PI / 4) * 9;
			const double drop = h.height - w().Ground().HeightAt(p);
			if (drop > hill.drop) hill.drop = drop, hill.down = {p.x - h.pos.x, 0, p.z - h.pos.z};
		}
		hills.push_back(hill);
	}
	std::sort(hills.begin(), hills.end(), [](const Hill &x, const Hill &y) { return x.drop > y.drop; });
	for (size_t i = 0; i < 4 && i * 4 < hills.size(); i++) {
		const Hill hill = hills[i * 4];
		this->Look([hill] { return hill.pos; }, std::atan2(-hill.down.x, -hill.down.z) + 0.3, 0.12, 27);
		this->Shot("79-hill-" + std::to_string(i));
	}
	const Vec2 a = find(FacilityKind::BusStop, {}), b = find(FacilityKind::BusStop, {a}), c = find(FacilityKind::TruckStop, {a, b}), d = find(FacilityKind::TruckStop, {a, b, c}), depot = find(FacilityKind::RoadDepot, {a, b, c, d});
	auto place = [this](int key, Vec2 pos, const char *picture) {
		this->Key(key);
		this->Look([this, pos] { return this->Ground(pos); }, 0, 1.2, 130);
		this->PointAt([this, pos] { return this->Ground(pos); });
		if (picture != nullptr) this->Shot(picture);
		this->ClickWorld([this, pos] { return this->Ground(pos); });
		this->Wait(0.2);
		this->Do([this] { this->log << "      " << this->game.GetMessage() << "\n"; });
	};
	this->Wait(1);
	place('B', a, "80-bus-stop-plan");
	place('B', b, nullptr);
	place('V', c, nullptr);
	place('V', d, nullptr);
	place('C', depot, "81-depot-plan");
	this->Do([this, w] {
		size_t stops = 0, depots = 0;
		for (const auto &[id, f] : w().Facilities()) (f.TakesCargo() ? stops : depots)++;
		this->Check("the mouse builds two bus stops, two truck stops and a depot", stops == 4 && depots == 1, this->game.GetMessage());
	});
	auto buy = [this, w, place](const char *orders, FacilityKind kind, const char *picture) {
		this->ClickButton("Buy vehicle");
		this->Wait(0.2);
		this->Do([this, w, kind] {
			std::deque<Action> all;
			std::swap(all, this->steps);
			for (const auto &[id, f] : w().Facilities()) if (f.kind == kind) this->ClickButton("+ " + f.name);
			this->steps.insert(this->steps.end(), all.begin(), all.end());
		});
		this->Wait(0.2);
		this->ClickButton("Order 1");
		this->Shot(picture);
		this->Do([this, w, orders] {
			const Carrier *v = w().GetCarrier(this->game.GetSelectedVehicle());
			this->Check(orders, v != nullptr && v->orders.size() == 2, this->game.GetMessage());
		});
		this->ClickButton("Go");
	};
	buy("a bus gets two orders", FacilityKind::BusStop, "82-bus-window");
	this->Do([this] { this->last_tick = this->game.GetSelectedVehicle(); });
	this->Look([this, depot] { return this->Ground(depot); }, 0.5, 0.9, 70);
	this->Key(wi::input::KEYBOARD_BUTTON_ESCAPE);
	this->Shot("83-depot");
	auto garage = [this, w, depot] {
		for (const auto &[id, f] : w().Facilities()) if (f.kind == FacilityKind::RoadDepot) return this->Ground(f.pos);
		return this->Ground(depot);
	};
	this->Look(garage, 0, 1.45, 130);
	this->ClickWorld(garage);
	/* Models follow the order of their numbers, so mail trucks are a few steps further. */
	this->Wait(0.2);
	this->Do([this, w] {
		std::vector<VehicleKind> all;
		for (size_t k = 0; k < VEHICLE_KINDS; k++) if (IsRoadVehicle(static_cast<VehicleKind>(k)) && w().CanBuyModel(static_cast<VehicleKind>(k), FIRST_COMPANY)) all.push_back(static_cast<VehicleKind>(k));
		std::deque<Action> later;
		std::swap(later, this->steps);
		for (VehicleKind k : all) {
			if (GetVehicleSpec(k).cargo == CargoType::Mail) break;
			this->ClickButton("Next vehicle");
		}
		this->steps.insert(this->steps.end(), later.begin(), later.end());
	});
	this->Shot("84-depot-window");
	buy("a truck gets two orders", FacilityKind::TruckStop, "85-truck-window");
	this->ClickButton("4x");
	/* See the bus drive, from its back and from the pavement. */
	auto bus = [w]() -> const RoadVehicle * {
		for (const auto &[id, v] : w().RoadVehicles()) if (v.IsBus()) return &v;
		return nullptr;
	};
	auto chase = [this, w](bool passengers, double yaw, double pitch, double distance, const char *picture) {
		this->steps.push_back([this, passengers, w, yaw, pitch, distance](Input &) {
			const RoadVehicle *v = nullptr;
			for (const auto &[id, r] : w().RoadVehicles()) if (r.IsBus() == passengers) v = &r;
			if (v == nullptr) return true;
			const RoadVehiclePose pose = PoseOf(w(), *v);
			const Vec3 at = pose.front, way = pose.front - pose.rear;
			Camera &cam = this->game.GetCamera();
			cam = {};
			cam.target = at;
			cam.yaw = std::atan2(way.x, way.z) + yaw; // From behind, or from the front.
			cam.pitch = pitch;
			cam.distance = distance;
			return this->time > 1.2;
		});
		this->Shot(picture);
	};
	this->WaitUntil([bus] { return bus() != nullptr && bus()->OnRoad() && bus()->speed > 5; }, 20);
	this->Do([this, bus] { this->Check("the bus drives", bus() != nullptr && bus()->OnRoad() && bus()->speed > 5); });
	this->ClickButton("1x");
	chase(true, 0.35, 0.3, 34, "86-bus");
	this->ClickButton("4x");
	this->WaitUntil([bus] { return bus()->status == TrainStatus::Loading || bus()->status == TrainStatus::Unloading; }, 40);
	chase(true, PI + 0.3, 0.22, 26, "87-bus-at-stop");
	this->ClickButton("8x");
	this->WaitUntil([w] { return std::all_of(w().RoadVehicles().begin(), w().RoadVehicles().end(), [](const auto &v) { return v.second.income > 0; }); }, 60);
	this->Do([this, w] {
		for (const auto &[id, v] : w().RoadVehicles()) this->Check(v.name + " earns money", v.income > 0, std::to_string(v.income) + " in " + std::to_string(v.trips) + " trips; " + DescribeRoadVehicle(w(), v));
	});
	this->ClickButton("1x");
	chase(false, PI - 0.35, 0.28, 28, "88-truck");
	this->Key('F');
	this->Wait(1);
	this->Key('F');
	this->Wait(1.5);
	this->Shot("89-from-the-pavement");
	this->ClickButton("Pause");
	/* The other pages of the window, the list, a group, and a road. */
	this->ClickButton("Timetable");
	this->ClickButton("Measure a round");
	this->Wait(0.1);
	this->Shot("91-timetable");
	this->ClickButton("Details");
	this->ClickButton("New group for this vehicle");
	this->Wait(0.1);
	this->Shot("92-details");
	this->Do([this, w] { this->Check("a vehicle joins a new group", w().Groups().size() == 1 && w().GetCarrier(this->game.GetSelectedVehicle())->group == w().Groups().begin()->first); });
	this->ClickButton("Vehicles");
	this->ClickButton("Group next");
	this->Wait(0.1);
	this->Shot("93-vehicle-list");
	this->Key('M');
	this->Wait(0.1);
	this->Shot("94-company-money");
	this->ClickButton("Graphs");
	this->Wait(0.1);
	this->Shot("95-graphs");
	this->Key('M');
	this->Key('F'); // Back to the free camera.
	this->Key(wi::input::KEYBOARD_BUTTON_ESCAPE);
	/* Tram tracks through the largest town, and a tram on them. */
	this->Do([this, w] {
		std::deque<Action> later;
		std::swap(later, this->steps);
		const Facility *garage = nullptr;
		FacilityID garage_id = INVALID_ID;
		for (const auto &[id, f] : w().Facilities()) if (f.kind == FacilityKind::RoadDepot) {
			garage = &f;
			garage_id = id;
		}
		std::set<RoadID> done, now{garage->road};
		this->Key('R');
		this->ClickButton("Tracks in a street");
		for (int round = 0; round < 40 && done.size() < 400; round++) {
			std::set<RoadID> next;
			for (RoadID id : now) {
				if (!done.insert(id).second) continue;
				for (RoadNodeID n : {w().Roads().Get(id)->start, w().Roads().Get(id)->end}) for (RoadID other : w().Roads().GetNode(n)->roads) next.insert(other);
			}
			now = next;
		}
		/* The first with the mouse, and the others the short way. */
		const Vec2 middle = w().Roads().Get(garage->road)->At(w().Roads().Get(garage->road)->Length() / 2).pos.Flat();
		this->ClickGround(middle);
		this->Do([this, w, road = garage->road] { this->Check("a click lays tram tracks", w().Roads().Get(road)->tram, this->game.GetMessage()); });
		this->Do([w, done] { for (RoadID id : done) (void)const_cast<World &>(w()).Execute(SetTramTracks{id}); });
		this->Do([this, w] {
			for (const auto &[id, f] : w().Facilities()) if (f.kind == FacilityKind::BusStop) this->log << "      " << f.name << (w().Roads().Get(f.road)->tram ? " has tracks\n" : " has no tracks\n");
		});
		this->Look([this, middle] { return this->Ground(middle); }, 0.6, 0.6, 90);
		this->Key(wi::input::KEYBOARD_BUTTON_ESCAPE);
		this->Shot("97-tram-tracks");
		this->Do([this, w, garage_id] {
			for (VehicleKind kind : {VehicleKind::WagtailTram, VehicleKind::KingfisherTram, VehicleKind::AvocetTram}) {
				World &world = const_cast<World &>(w());
				Command buy = BuyRoadVehicle{garage_id, kind};
				CommandResult result = world.Execute(buy);
				if (!result.Succeeded()) {
					this->log << "      " << GetVehicleSpec(kind).name << ": " << result.error << "\n";
					continue;
				}
				for (const auto &[id, f] : w().Facilities()) if (f.kind == FacilityKind::BusStop) {
					if (const CommandResult order = world.Execute(InsertOrder{result.id, INVALID_ORDER, Order{id}}); !order.Succeeded()) this->log << "      " << f.name << ": " << order.error << "\n";
				}
				(void)world.Execute(SetTrainRunning{result.id, true});
			}
		});
		this->steps.insert(this->steps.end(), later.begin(), later.end());
	});
	auto tram = [w]() -> const RoadVehicle * {
		for (const auto &[id, v] : w().RoadVehicles()) if (v.IsTram()) return &v;
		return nullptr;
	};
	this->ClickButton("2x");
	this->WaitUntil([tram] { return tram() != nullptr && tram()->OnRoad() && tram()->speed > 5; }, 20);
	this->ClickButton("Pause");
	this->Do([this, w, tram] { this->Check("a tram drives on the tracks", tram() != nullptr && tram()->OnRoad() && w().Roads().Get(tram()->lane.road)->tram, tram() == nullptr ? "" : DescribeRoadVehicle(w(), *tram())); });
	this->Look([this, tram] { return this->Ground(tram() == nullptr ? Vec2{} : PoseOf(this->game.GetWorld(), *tram()).front.Flat()); }, 0.5, 0.3, 30);
	this->Shot("98-tram");
	auto lonely = [this, w] {
		/* The middle of the longest road. */
		const Road *best = nullptr;
		for (const auto &[id, r] : w().Roads().Roads()) if (best == nullptr || r.Length() > best->Length()) best = &r;
		return this->Ground(best->At(best->Length() / 2).pos.Flat());
	};
	this->Do([this, w] {
		/* Road works, one way and a changing field, to see how they look. */
		RoadID longest = INVALID_ID;
		for (const auto &[id, r] : w().Roads().Roads()) if (longest == INVALID_ID || r.Length() > w().Roads().Get(longest)->Length()) longest = id;
		const_cast<Road *>(w().Roads().Get(longest))->one_way = 1;
	});
	this->Look(lonely, 0.3, 0.9, 90);
	this->ClickWorld(lonely);
	this->Wait(0.3);
	this->Shot("96-road");
	for (const char *name : {"Arctic", "Tropic"}) {
		this->ClickButton("New game");
		this->ClickButton("Climate next");
		this->Wait(0.1);
		this->ClickButton("Start company");
		this->Wait(0.5);
		this->WaitUntil([this, w, cold = std::string(name) == "Arctic"] { return w().GetLand().GetClimate() == (cold ? Climate::Arctic : Climate::Tropic); }, 30);
		this->Wait(1);
		this->Shot(std::string("90-") + name + "-town");
		this->Do([this, w, cold = std::string(name) == "Arctic"] {
			/* The place with the most snow or sand near a town. */
			Vec2 found = w().Towns().begin()->second.centre;
			for (const auto &[id, t] : w().Towns()) {
				const bool good = cold ? w().GetLand().SnowAt(t.centre, w().Ground().HeightAt(t.centre)) > 0.7 : w().GetLand().DesertAt(t.centre) > 0.7;
				if (good) found = t.centre;
			}
			Camera &cam = this->game.GetCamera();
			cam = {};
			cam.target = this->Ground(found);
			cam.pitch = 0.3;
			cam.distance = 330;
		});
		this->Wait(1);
		this->Shot(std::string("91-") + name + "-land");
		this->Do([this, w] {
			this->game.GetCamera().pitch = 0.7;
			this->game.GetCamera().distance = 3600;
		});
		this->Wait(1);
		this->Shot(std::string("92-") + name + "-map");
	}
}

/** The models of houses at all distances, how long a frame takes, trams, and a town in toyland. */
/** Other ways to make a new map: flat land, land as in the original, and towns from a file. */
void Playthrough::Options()
{
	auto w = [this]() -> const World & { return this->game.GetWorld(); };
	auto start = [this, w] {
		this->Do([this, w] { this->arrivals_before = w().GetLand().Checksum(); });
		this->ClickButton("Start creative");
		this->WaitUntil([this, w] { return w().GetLand().Checksum() != this->arrivals_before; }, 15);
		this->Wait(1);
	};
	auto heights = [w] {
		double low = 1e9, high = -1e9;
		for (double x = 700; x < w().Ground().SizeX() - 700; x += 60) {
			for (double z = 700; z < w().Ground().SizeZ() - 700; z += 60) {
				low = std::min(low, w().Ground().HeightAt({x, z}));
				high = std::max(high, w().Ground().HeightAt({x, z}));
			}
		}
		return high - low;
	};
	auto see = [this, w](const char *name) {
		this->Look([this, w] { return this->Ground({w().Ground().SizeX() / 2, w().Ground().SizeZ() / 2}); }, 0.6, 0.6, 3300);
		this->Wait(1);
		this->Shot(name);
	};
	this->Wait(1);
	this->ClickButton("New game");
	this->Wait(0.2);
	this->ClickButton("Land next");
	this->Shot("150-original-choice");
	start();
	this->Do([this, heights] { this->Check("land as in the original has hills", heights() > 20, Number(heights()) + " m"); });
	see("151-original");
	this->ClickButton("New game");
	this->Wait(0.2);
	this->ClickButton("Land next");
	this->Do([this] {
		std::ofstream(this->folder / "towns.json") << R"([{"name": "Northwood", "population": 2400, "city": true, "x": 0.5, "y": 0.4}, {"name": "Eastham", "population": 700, "city": false, "x": 0.75, "y": 0.6}, {"name": "Westley", "population": 300, "city": false, "x": 0.3, "y": 0.7}])";
		this->game.ReadTowns(this->folder / "towns.json");
	});
	this->ClickButton("Towns and industries");
	this->Wait(0.2);
	this->Shot("152-towns-choice");
	start();
	this->Do([this, w, heights] {
		this->Check("flat land is flat", heights() < 12, Number(heights()) + " m");
		std::string names;
		for (const auto &[id, t] : w().Towns()) names += t.name + " " + std::to_string(t.population) + ", ";
		this->Check("the three towns of the file are there", w().Towns().size() == 3 && names.find("Northwood") != std::string::npos && names.find("Westley") != std::string::npos, names);
	});
	see("153-flat");
}

/** Pictures of the land itself, to judge its light and colours. */
void Playthrough::LookAround()
{
	auto w = [this]() -> const World & { return this->game.GetWorld(); };
	auto town = [this, w] {
		const Town *best = nullptr;
		for (const auto &[id, t] : w().Towns()) if (best == nullptr || t.population > best->population) best = &t;
		return this->Ground(best->centre);
	};
	/* The place with the most trees, and the industry with the most buildings close together. */
	auto forest = [this, w] {
		Vec2 best;
		size_t most = 0;
		for (int z = 1; z < w().Ground().ChunksZ() - 1; z++) {
			for (int x = 1; x < w().Ground().ChunksX() - 1; x++) {
				if (const size_t n = w().ViewGround(x, z, x + 1, z + 1).TreesIn(x, z).size(); n > most) {
					most = n;
					best = Vec2{x + 0.5, z + 0.5} * TileKey{0}.Size();
				}
			}
		}
		return this->Ground(best);
	};
	auto works = [this, w](IndustryKind kind) {
		const Industry *best = nullptr;
		for (const Industry &i : w().Industries()) if (i.kind == kind || best == nullptr) best = &i;
		return this->Ground(best->pos);
	};
	auto farm = [this, w] {
		const Vec2 middle{w().Ground().SizeX() / 2, w().Ground().SizeZ() / 2};
		Vec2 best = middle;
		double nearest = 1e9;
		for (const FarmField &f : w().Fields()) {
			if (const double d = Distance(f.Middle(), middle); !f.gone && d < nearest) {
				nearest = d;
				best = f.Middle();
			}
		}
		return this->Ground(best);
	};
	this->Wait(1);
	this->StartCreative();
	for (const auto &[name, far_off, at_farm, turn, pitch] : std::initializer_list<std::tuple<const char *, double, bool, double, double>>{{"wide", 1500, false, 0.6, 0.22}, {"above", 900, false, 2.6, 0.8}, {"street", 60, false, 2.2, 0.2}, {"farm", 330, true, 0.6, 0.35}, {"meadow", 45, true, 3.4, 0.15}, {"horizon", 700, true, 4.2, 0.12}}) {
		if (at_farm) {
			this->Look(farm, turn, pitch, far_off);
		} else {
			this->Look(town, turn, pitch, far_off);
		}
		this->Wait(1.5);
		this->Shot(std::string("140-") + name);
	}
	auto measure = [this](const std::string &name) {
		this->Wait(1);
		this->Do([this] { this->frames = 0; });
		this->steps.push_back([this, name](Input &) {
			this->frames++;
			if (this->time < 1.5) return false;
			const double ms = this->time * 1000 / this->frames;
			this->Check(name + " runs at 30 frames per second or more", ms < 33.4, Number(ms) + " ms for each frame");
			return true;
		});
		this->Shot("141-" + name);
	};
	for (const auto &[name, distance, pitch] : std::initializer_list<std::tuple<const char *, double, double>>{{"forest-close", 40, 0.2}, {"forest", 150, 0.4}, {"forest-far", 600, 0.4}}) {
		this->Look(forest, 0.6, pitch, distance);
		measure(name);
	}
	for (const auto &[name, kind] : std::initializer_list<std::pair<const char *, IndustryKind>>{{"refinery", IndustryKind::OilRefinery}, {"steel-mill", IndustryKind::SteelMill}, {"power-station", IndustryKind::PowerStation}, {"farm-yard", IndustryKind::Farm}, {"coal-mine", IndustryKind::CoalMine}, {"sawmill", IndustryKind::Sawmill}}) {
		this->Look([works, kind] { return works(kind); }, 0.6, 0.4, 130);
		measure(name);
	}
	this->Look([works] { return works(IndustryKind::SteelMill); }, 0.6, 0.35, 420);
	measure("industry-middle");
}

void Playthrough::Houses()
{
	auto w = [this]() -> const World & { return this->game.GetWorld(); };
	auto centre = [this, w] {
		const Town *best = nullptr;
		for (const auto &[id, t] : w().Towns()) if (best == nullptr || t.population > best->population) best = &t;
		return this->Ground(best->centre);
	};
	this->Wait(1);
	this->StartCreative();
	this->Do([this, w] {
		const Town *best = nullptr;
		for (const auto &[id, t] : w().Towns()) if (best == nullptr || t.population > best->population) best = &t;
		size_t houses = 0;
		for (const auto &[id, h] : w().Houses()) houses += Distance(h.pos, best->centre) < 600;
		this->log << "      " << best->name << ": " << best->population << " people, " << houses << " houses within 600 m\n";
		this->game.GetWorldView().worst_town_ms = 0;
	});
	for (const auto &[name, distance, pitch] : std::initializer_list<std::tuple<const char *, double, double>>{{"map", 3000, 0.7}, {"far", 1000, 0.45}, {"town", 450, 0.45}, {"streets", 170, 0.35}, {"houses", 75, 0.3}, {"pavement", 32, 0.12}}) {
		this->Look(centre, 0.6, pitch, distance);
		this->Wait(1.2);
		this->Do([this] { this->frames = 0; });
		this->steps.push_back([this, name = std::string(name)](Input &) {
			this->frames++;
			if (this->time < 1.5) return false;
			const double ms = this->time * 1000 / this->frames;
			this->Check(name + " runs at 30 frames per second or more", ms < 33.4, Number(ms) + " ms for each frame, towns at most " + Number(this->game.GetWorldView().worst_town_ms) + " ms");
			this->game.GetWorldView().worst_town_ms = 0;
			return true;
		});
		this->Shot(std::string("120-") + name);
	}

	/* A garage, two stops and tracks around the centre, and one tram of each kind. */
	this->Do([this, w, centre] {
		World &world = const_cast<World &>(w());
		const Vec2 middle = centre().Flat();
		std::vector<std::pair<double, RoadID>> roads;
		for (const auto &[id, r] : w().Roads().Roads()) roads.push_back({Distance(r.At(r.Length() / 2).pos.Flat(), middle), id});
		std::sort(roads.begin(), roads.end());
		if (roads.size() > 150) roads.resize(150);
		for (const auto &[d, id] : roads) (void)world.Execute(SetTramTracks{id});
		auto build = [&](FacilityKind kind, double beyond) {
			for (const auto &[d, id] : roads) {
				if (d < beyond || !w().Roads().Get(id)->tram) continue;
				for (int side : {1, -1}) {
					FacilityDraft draft{kind};
					draft.road = id;
					draft.middle = w().Roads().Get(id)->Length() / 2;
					draft.side = side;
					if (const CommandResult r = world.Execute(BuildFacility{draft}); r.Succeeded()) return r.id;
				}
			}
			return INVALID_ID;
		};
		const FacilityID first = build(FacilityKind::BusStop, 0), second = build(FacilityKind::BusStop, 160), garage = build(FacilityKind::RoadDepot, 0);
		size_t trams = 0;
		for (VehicleKind kind : {VehicleKind::AvocetTram, VehicleKind::KingfisherTram, VehicleKind::WagtailTram}) {
			const_cast<VehicleModel &>(w().Model(kind)).stage = ModelStage::ForSale;
			const CommandResult tram = world.Execute(BuyRoadVehicle{garage, kind});
			if (!tram.Succeeded()) {
				this->log << "      " << tram.error << "\n";
				continue;
			}
			for (FacilityID stop : {first, second}) (void)world.Execute(InsertOrder{tram.id, INVALID_ORDER, Order{stop}});
			trams += world.Execute(SetTrainRunning{tram.id, true}).Succeeded();
		}
		this->Check("three kinds of trams start", trams == 3);
	});
	this->ClickButton("2x");
	auto tram = [w](VehicleKind kind) -> const RoadVehicle * {
		for (const auto &[id, v] : w().RoadVehicles()) if (v.vehicles[0].kind == kind && v.OnRoad() && v.speed > 4) {
			const Vec2 at = PoseOf(w(), v).front.Flat();
			bool clear = true;
			for (const auto &[f_id, f] : w().Facilities()) clear &= f.kind != FacilityKind::RoadDepot || Distance(f.pos, at) > 55;
			if (clear) return &v;
		}
		return nullptr;
	};
	for (VehicleKind kind : {VehicleKind::AvocetTram, VehicleKind::KingfisherTram, VehicleKind::WagtailTram}) {
		this->WaitUntil([tram, kind] { return tram(kind) != nullptr; }, 25);
		this->Do([this, w, tram, kind] {
			const RoadVehicle *v = tram(kind);
			this->Check(std::string(GetVehicleSpec(kind).name) + " drives", v != nullptr);
			if (v == nullptr) return;
			const RoadVehiclePose p = PoseOf(w(), *v);
			const Vec2 along = p.front.Flat() - p.rear.Flat();
			Camera &cam = this->game.GetCamera();
			cam.target = p.rear + Vec3{0, 1.5, 0};
			cam.yaw = std::atan2(along.z, along.x) + 0.9;
			cam.pitch = 0.3;
			cam.distance = 30;
		});
		this->ClickButton("Pause");
		this->Wait(1);
		this->Shot(std::string("121-") + GetVehicleSpec(kind).name);
		this->ClickButton("Let time run");
	}

	this->ClickButton("New game");
	for (int i = 0; i < 3; i++) this->ClickButton("Climate next");
	this->ClickButton("Start creative");
	this->WaitUntil([w] { return w().GetLand().GetClimate() == Climate::Toyland; }, 30);
	this->Do([this, w] { this->Check("toyland can be chosen", w().GetLand().GetClimate() == Climate::Toyland); });
	this->Look(centre, 0.6, 0.35, 170);
	this->Wait(1.5);
	this->Shot("122-toyland");
	this->Look(centre, 0.6, 0.6, 1200);
	this->Wait(1.5);
	this->Shot("123-toyland-map");
}

/** Open older saved games from screenshots/oldsaves, let them run, and look at them. */
void Playthrough::Saves()
{
	this->Wait(0.5);
	for (const auto &entry : std::filesystem::directory_iterator(this->folder.parent_path() / "oldsaves")) {
		const std::string name = entry.path().stem().string();
		this->Do([this, entry] {
			std::filesystem::create_directories(this->game.GetSavePath().parent_path());
			std::filesystem::copy_file(entry.path(), this->game.GetSavePath(), std::filesystem::copy_options::overwrite_existing);
		});
		this->Key(wi::input::KEYBOARD_BUTTON_F9);
		this->Wait(0.5);
		this->Do([this, name] {
			this->Check(name + " opens", this->game.GetMessage() == "Game loaded.", this->game.GetMessage());
			this->last_tick = this->game.GetWorld().TickCount();
		});
		this->ClickButton("8x");
		this->Wait(6);
		this->Do([this, name] {
			const World &w = this->game.GetWorld();
			this->Check(name + " goes on", w.TickCount() > this->last_tick + 200, std::to_string(w.Trains().size()) + " trains, " + std::to_string(w.Facilities().size()) + " stations and depots, balance " + std::to_string(w.Balance()));
		});
		this->Shot("95-" + name);
		this->ClickButton("Pause");
	}
}

/** A line with a passing loop and signals, for two trains. */
void Playthrough::Rails()
{
	auto w = [this]() -> const World & { return this->game.GetWorld(); };
	constexpr int ENTER = wi::input::KEYBOARD_BUTTON_ENTER;
	constexpr int SPACE = wi::input::KEYBOARD_BUTTON_SPACE;
	auto at = [](double along, double left) { const Vec2 d = FromHeading(PI / 4); return Vec2{200, 440} + d * along + LeftOf(d) * left; };

	this->Wait(1);
	this->StartCreative();
	this->Key('2');
	for (double d : {0.0, 760.0}) this->ClickGround(at(d, 0));
	this->Key(ENTER);
	this->Key(ENTER);
	this->Wait(0.2);
	this->Do([this, w] { this->Check("a straight line is built", w().Sections().size() == 1, this->game.GetMessage()); });

	this->Key('2');
	this->ClickGround(at(230, 0));
	this->ClickGround(at(320, 10));
	this->ClickGround(at(520, 10));
	this->ClickGround(at(610, 0));
	this->Wait(0.2);
	this->DescribePlan("passing loop");
	this->Look([this, at] { return this->Ground(at(420, 0)); }, 0.1, 0.6, 330);
	this->Wait(0.4);
	this->Shot("70-loop-plan");
	this->Key(ENTER);
	this->Wait(0.2);
	this->Do([this, w] { this->Check("four clicks make a passing loop with two switches", w().Sections().size() == 4, this->game.GetMessage()); });

	auto click = [this](int key, Vec2 pos) {
		auto place = [this, pos] { return this->Ground(pos); };
		this->Key(key);
		this->Look(place, 0.3, 1.1, 120);
		this->PointAt(place);
		this->Wait(0.2);
		this->ClickWorld(place);
		this->Wait(0.2);
	};
	click('G', at(530, -3));
	this->Do([this] { this->log << "      first signal: " << this->game.GetMessage() << "\n"; });
	click('G', at(312, 13));
	this->Do([this, w] {
		std::string faces;
		for (const auto &[id, s] : w().Signals()) faces += std::to_string(s.faces) + " ";
		this->Check("two one-way signals stand at the ends of the loop", faces == "1 2 ", faces + this->game.GetMessage());
	});
	this->Look([this, at] { return this->Ground(at(545, 0)); }, PI / 4 + 0.4, 0.3, 45);
	this->Wait(0.3);
	this->Shot("71-signal");
	this->Key('G');
	this->ClickButton("Arms");
	click('G', at(420, -3));
	this->Look([this, at] { return this->Ground(at(420, 0)); }, PI / 4 + 0.4, 0.3, 40);
	this->Wait(0.3);
	this->Shot("71-arms");
	this->Key('3');
	this->ClickButton("Waypoint");
	{
		auto place = [this, at] { return this->Ground(at(330, -3)); };
		this->Look(place, PI / 4 + 0.6, 0.4, 60);
		this->PointAt(place);
		this->Wait(0.2);
		this->ClickWorld(place);
		this->Wait(0.3);
	}
	this->Shot("71-waypoint");
	this->Do([this, w] {
		this->Check("a waypoint stands beside the track", w().Facilities().size() == 1, this->game.GetMessage());
		World &world = const_cast<World &>(w());
		if (!w().Facilities().empty()) (void)world.Execute(DemolishFacility{w().Facilities().begin()->first});
		for (const auto &[id, s] : w().Signals()) if (s.semaphore) {
			(void)world.Execute(RemoveSignal{id});
			break;
		}
	});
	click('3', at(60, -6));
	click('3', at(700, -6));
	click('4', at(150, 4));
	this->Do([this, w] { this->Check("two stations and a depot", w().Facilities().size() == 3, this->game.GetMessage()); });
	for (int train = 0; train < 2; train++) {
		if (train > 0) click('1', at(150, 0));
		this->ClickButton("Buy train");
		this->Wait(0.2);
		for (int stop = 0; stop < 2; stop++) {
			this->steps.push_back([this, w, stop, train](Input &in) {
				int n = 0;
				for (const auto &[id, f] : w().Facilities()) {
					if (f.kind != FacilityKind::Station || n++ != (stop + train) % 2) continue;
					const auto s = this->game.FindButton("+ " + f.name);
					this->Check("order button for " + f.name, s.has_value());
					if (s.has_value()) {
						in.x = s->x;
						in.y = s->z;
					}
				}
				return true;
			});
			this->steps.push_back([](Input &in) { in.left = true; return true; });
			this->steps.push_back([](Input &in) { in.left = false; return true; });
			this->Wait(0.1);
		}
		this->ClickButton("Go");
	}
	this->Do([this, w] { this->Check("one depot holds two trains", w().Trains().size() == 2, this->game.GetMessage()); });
	this->Look([this, at] { return this->Ground(at(420, 0)); }, 0.35, 0.4, 210);
	this->Key(SPACE);
	this->ClickButton("4x");
	auto space = [this, w] {
		double least = 1000;
		if (w().Trains().size() < 2) return least;
		const Train &a = w().Trains().begin()->second, &b = w().Trains().rbegin()->second;
		if (a.depot != INVALID_ID || b.depot != INVALID_ID) return least;
		for (double i = 0; i <= a.Length(); i += 4) {
			for (double j = 0; j <= b.Length(); j += 4) least = std::min(least, Distance(RoutePose(w(), a, a.position - i).pos, RoutePose(w(), b, b.position - j).pos));
		}
		return least;
	};
	this->Do([this] { this->worst_jump = 1000; });
	auto watch = [this, space] { const double s = space(); this->worst_jump = std::min(this->worst_jump, s); return s; };
	/* Both somewhere between the switches, side by side. */
	auto in_loop = [this, w, at] {
		if (w().Trains().size() < 2) return false;
		for (const auto &[id, t] : w().Trains()) {
			const double along = Dot(RoutePose(w(), t, t.position - t.Length() / 2).pos.Flat() - at(0, 0), FromHeading(PI / 4));
			if (t.depot != INVALID_ID || along < 270 || along > 570) return false;
		}
		return true;
	};
	this->WaitUntil([watch, in_loop] { return watch() < 13 && in_loop(); }, 45);
	this->Do([this, in_loop, space] { this->Check("the trains meet in the loop", in_loop() && space() > 5, Number(space(), "%.1f") + " m between them"); });
	this->Key(SPACE);
	this->Key('1');
	this->Wait(0.3);
	this->Shot("72-passing");
	this->Key('G');
	this->Look([this] { const Train &t = *this->Followed(); return RoutePose(this->game.GetWorld(), t, t.position - t.Length() / 2).pos; }, 0.9, 0.3, 120);
	this->Wait(0.4);
	this->Shot("73-reserved-track");
	this->Look([this, at] { return this->Ground(at(255, 3)); }, PI / 4, 0.4, 60);
	this->Wait(0.4);
	this->Shot("74-switch");
	this->Key(SPACE);
	this->WaitUntil([watch, w] {
		(void)watch();
		uint32_t least = 1000;
		for (const auto &[id, f] : w().Facilities()) {
			if (f.kind == FacilityKind::Station) least = std::min(least, f.arrivals);
		}
		return least >= 5;
	}, 90);
	this->Do([this, w] {
		uint32_t least = 1000;
		for (const auto &[id, f] : w().Facilities()) {
			if (f.kind == FacilityKind::Station) least = std::min(least, f.arrivals);
		}
		this->Check("both trains keep going back and forth", least >= 5, std::to_string(least) + " arrivals at each station");
		this->Check("they never touch", this->worst_jump > 5, Number(this->worst_jump, "%.1f") + " m between them");
		this->Check("wheels stay on the rails", this->game.WheelOffset() < 0.01);
	});
	this->Key(SPACE);
	click('0', at(530, 0));
	this->Do([this, w] { this->Check("a signal is removed with a click", w().Signals().size() == 1 && w().Sections().size() == 4, this->game.GetMessage()); });
	/* Where to stop at a platform, an order with a condition, and service when a train gets less reliable. */
	auto vehicle = [this, w]() -> const Train & { return *this->Followed(); };
	this->Key('1');
	this->Wait(0.2);
	this->ClickButton("Order 1");
	this->Wait(0.1);
	this->ClickButton("In the middle");
	this->Wait(0.2);
	this->Do([this, vehicle] { this->Check("a train can stop at the end of a platform", vehicle().orders.at(0).stop != StopPlace::Middle, this->game.GetMessage()); });
	this->ClickButton("Condition");
	this->Wait(0.2);
	this->ClickButton("Condition of the order");
	this->Wait(0.2);
	this->ClickButton("at least");
	this->Wait(0.2);
	this->Shot("75-condition");
	this->Do([this, vehicle] {
		const Order &o = vehicle().orders.back();
		this->Check("an order gets a condition", vehicle().orders.size() == 3 && o.kind == OrderKind::Conditional && o.condition == OrderCondition::Reliability && o.comparator != OrderComparator::MoreOrEqual, this->game.GetMessage());
	});
	this->ClickButton("Details");
	this->Wait(0.2);
	this->ClickButton("By its reliability");
	this->Wait(0.2);
	this->Shot("76-service");
	this->Do([this, vehicle] {
		this->Check("a train gets its service by reliability", vehicle().life.service_percent != 0, this->game.GetMessage());
		this->arrivals_before = 0;
		for (const auto &[id, f] : this->game.GetWorld().Facilities()) this->arrivals_before += f.arrivals;
	});
	this->Key(SPACE);
	this->WaitUntil([this, w] {
		uint64_t arrivals = 0;
		for (const auto &[id, f] : w().Facilities()) arrivals += f.arrivals;
		return arrivals >= this->arrivals_before + 2;
	}, 40);
	this->Do([this, w] {
		uint64_t arrivals = 0;
		for (const auto &[id, f] : w().Facilities()) arrivals += f.arrivals;
		this->Check("the trains go on with these orders", arrivals >= this->arrivals_before + 2);
	});
}

void Playthrough::Draw()
{
	auto w = [this]() -> const World & { return this->game.GetWorld(); };
	constexpr int CTRL = wi::input::KEYBOARD_BUTTON_LCONTROL;
	constexpr int ENTER = wi::input::KEYBOARD_BUTTON_ENTER;

	const Vec2 second = Second();
	const double approach = APPROACH;
	const Vec2 handles[] = {second - FromHeading(approach) * 200, second, River(960, 130), River(1290, 200)};

	this->Wait(2);
	this->Look([] { return Vec3{950, 12, 960}; }, 0.35, 0.5, 900);
	this->Wait(1);
	this->Shot("01-river-bend");

	/* Turn the view with the right mouse button. */
	this->Do([this] { this->height = this->game.GetCamera().yaw; });
	this->steps.push_back([](Input &in) { in.x = 1200; in.y = 600; in.right = true; return true; });
	this->steps.push_back([this](Input &in) { in.x += 4; return this->time > 0.3; });
	this->steps.push_back([](Input &in) { in.right = false; return true; });
	this->Do([this] { this->Check("the right mouse button turns the view", std::abs(this->game.GetCamera().yaw - this->height) > 0.05); });

	/* Sculpt an embankment, over the border of a terrain chunk at x = 640. */
	const Vec2 from{610, 560}, to{680, 575};
	this->Look([this, from] { return this->Ground(from); }, 0.3, 0.8, 200);
	this->Do([this, w] { this->hash = w().Hash(); this->height = w().Ground().HeightAt({640, 566}); this->balance = w().Balance(); });
	this->ClickButton("Raise");
	this->steps.push_back([this, from](Input &in) {
		const auto s = this->game.ToScreen(this->Ground(from));
		if (s) { in.x = s->x; in.y = s->z; }
		return this->time > 0.1;
	});
	this->steps.push_back([this, from, to](Input &in) {
		in.left = true;
		const auto s = this->game.ToScreen(this->Ground(from + (to - from) * std::min(1.0, this->time / 1.2)));
		if (s) { in.x = s->x; in.y = s->z; }
		return this->time > 1.3;
	});
	this->Shot("02-embankment");
	this->steps.push_back([](Input &in) { in.left = false; return true; });
	this->Do([this, w] {
		const double now = w().Ground().HeightAt({640, 566});
		this->Check("the raise brush makes an embankment", now > this->height + 1, Number(now - this->height) + " m higher at the chunk border");
		this->Check("moving earth costs money", w().Balance() < this->balance);
		const double left = w().Ground().HeightAt({639.99, 566}), right = w().Ground().HeightAt({640.01, 566});
		this->Check("no step at the chunk border", std::abs(left - right) < 0.05);
	});
	this->Key('Z', {CTRL});
	this->Wait(0.1);
	this->Do([this, w] { this->Check("one undo removes the whole stroke", w().Hash() == this->hash); });

	/* Draw an S-curve over the river. */
	this->Key('2');
	for (Vec2 p : handles) this->ClickGround(p);
	this->Key(ENTER);
	this->Wait(0.1);
	this->Do([this, approach] {
		this->Check("four clicks place four handles", this->game.GetDraft().points.size() == 4, std::to_string(this->game.GetDraft().points.size()));
		const auto &a = this->game.GetPlan().alignment;
		if (a.IsValid()) this->Check("the track sets off at 17 degrees", std::abs(a.AtStation(1).heading - approach) < 0.02, Number(a.AtStation(1).heading * 180 / PI) + " degrees");
	});
	this->DescribePlan("first drawing");

	/* Too high in the middle. */
	this->ClickHandle(1);
	this->Type("Height", 17);
	this->ClickHandle(2);
	this->Type("Height", 32);
	this->Wait(0.1);
	this->Do([this, w] { this->balance = w().Balance(); this->hash = w().Hash(); });
	this->DescribePlan("too high");
	this->Do([this] { this->Check("the steep stretch is found", this->HasIssue(IssueType::Grade)); });
	this->Look([this, second] { return this->Ground(second); }, 0.5, 0.6, 480);
	this->Wait(0.5);
	this->Shot("03-too-steep");
	this->ClickButton("Build");
	this->Wait(0.1);
	this->Do([this, w] { this->Check("the rejected track costs nothing and changes nothing", w().Balance() == this->balance && w().Hash() == this->hash, this->game.GetMessage()); });

	/* Correct it, and lift the middle into a bridge. */
	this->ClickHandle(2);
	this->Type("Height", 17);
	this->ClickHandle(0);
	this->Type("Height", 15);
	this->ClickHandle(3);
	this->Type("Height", 16);
	this->Wait(0.1);
	this->DescribePlan("corrected");
	this->Do([this] {
		const TrackPlan &p = this->game.GetPlan();
		this->Check("the corrected track can be built", p.CanBuild());
		this->Check("it crosses the river on a bridge", std::any_of(p.spans.begin(), p.spans.end(), [](const StructureSpan &s) { return s.type == StructureType::Bridge; }));
		this->Check("it is an S-curve", p.alignment.Corners().size() == 4 && p.alignment.Corners()[1].deflection * p.alignment.Corners()[2].deflection < 0);
	});
	this->Look([this] { return this->Ground({900, Land::HomeRiverCentre(900)}); }, 0.3, 0.6, 620);
	this->Wait(0.5);
	this->Shot("04-plan");
	this->Do([this, w] { this->balance = w().Balance(); this->height = static_cast<double>(this->game.GetPlan().total); });
	this->Key(ENTER);
	this->Wait(0.2);
	this->Do([this, w] {
		this->Check("the track is built", w().Sections().size() == 1, this->game.GetMessage());
		this->Check("the bill is the price of the plan", this->balance - w().Balance() == static_cast<Money>(this->height));
	});

	/* Undo and redo while planning. */
	this->Do([this, w] { this->hash = w().Hash(); });
	this->Key('Z', {CTRL});
	this->Wait(0.1);
	this->Do([this, w] { this->Check("undo removes the track", w().Sections().empty() && w().Balance() == this->balance); });
	this->Key('Y', {CTRL});
	this->Wait(0.1);
	this->Do([this, w] { this->Check("redo builds the same track", w().Hash() == this->hash); });

	/* The free test train belongs to Creative mode, so start such a game and draw the same track. */
	this->StartCreative();
	this->Do([this, w] { this->Check("a creative game starts with an empty map", w().Mode() == GameMode::Creative && w().Sections().empty()); });
	this->Key('2');
	for (Vec2 p : handles) this->ClickGround(p);
	this->Key(ENTER);
	const double heights[] = {15, 17, 17, 16};
	for (size_t i = 0; i < 4; i++) {
		this->ClickHandle(i);
		this->Type("Height", heights[i]);
	}
	this->Wait(0.1);
	this->Key(ENTER);
	this->Wait(0.2);
	this->Do([this, w] { this->Check("the track is built, and it is free", w().Sections().size() == 1 && w().Balance() == World::START_MONEY, this->game.GetMessage()); });

	/* Run the test train. */
	this->Key('1');
	this->Key('T');
	this->Wait(0.1);
	this->Do([this, w] { this->Check("a locomotive and three wagons are on the track", this->Followed() != nullptr && this->Followed()->vehicles.size() == 4, this->game.GetMessage()); });
	this->Key('F');
	this->Do([this] { this->Check("F follows the train", this->game.GetFollowMode() == FollowMode::Ride); });
	this->Key(wi::input::KEYBOARD_BUTTON_SPACE);
	this->WatchTrain("first metres", 60, 30);
	this->Shot("05-follow");
	this->ClickButton("4x");
	this->WatchTrain("to the bridge", 300, 30);
	this->ClickButton("1x");
	this->Key('F');
	this->Key(wi::input::KEYBOARD_BUTTON_F2);
	this->WatchTrain("on the bridge", 55, 20);
	this->Shot("06-trackside");
	this->Key('F');
	this->Look([this, w] { const Train &t = *this->Followed(); return RoutePose(w(), t, t.position - t.Length() / 2).pos; }, 0.45, 0.42, 330);
	this->Wait(0.5);
	this->Shot("07-overview");
	this->Key(wi::input::KEYBOARD_BUTTON_F2);
	this->ClickButton("8x");
	this->WatchTrain("there and back", 1500, 45);

	/* The place where two stretches of the drawn track meet. */
	this->Look([w] { return w().Sections().begin()->second.alignment.AtStation(200).pos; }, 1.2, 0.6, 45);
	this->Shot("07-track-detail");

	/* Pause, save, change, and load. */
	this->Key(wi::input::KEYBOARD_BUTTON_SPACE);
	this->Wait(0.1);
	this->Do([this, w] { this->last_tick = w().TickCount(); });
	this->Wait(0.5);
	this->Do([this, w] { this->Check("pause stops time", this->game.IsPaused() && w().TickCount() == this->last_tick); });
	this->Key(wi::input::KEYBOARD_BUTTON_F5);
	this->Do([this, w] { this->hash = w().Hash(); });
	this->Key(wi::input::KEYBOARD_BUTTON_SPACE);
	this->Wait(1);
	this->Do([this, w] { this->Check("the game goes on after saving", w().Hash() != this->hash); });
	this->Key(wi::input::KEYBOARD_BUTTON_F9);
	this->Wait(0.3);
	this->Do([this, w] { this->Check("loading brings back the same game", w().Hash() == this->hash, this->game.GetMessage()); });

}

/** The second milestone: from an empty map to the first payment, and again from a save on the bridge. */
void Playthrough::Earn()
{
	auto w = [this]() -> const World & { return this->game.GetWorld(); };
	constexpr int ENTER = wi::input::KEYBOARD_BUTTON_ENTER;
	constexpr int SPACE = wi::input::KEYBOARD_BUTTON_SPACE;
	struct Handle { Vec2 pos; double height, radius; };
	static const Handle handles[] = {{{370, 1440}, 27, 0}, {{640, 1440}, 25, 160}, {{790, 1320}, 20, 0}, {{870, 1010}, 16, 160}, {{1240, 1125}, 15, 0}};

	this->Wait(2);
	this->Do([this, w] { this->balance = w().Balance(); });
	this->Key('2');
	for (const Handle &h : handles) this->ClickGround(h.pos);
	this->Key(ENTER);
	for (size_t i = 0; i < std::size(handles); i++) {
		this->ClickHandle(i);
		this->Type("Height", handles[i].height);
		if (handles[i].radius > 0) this->Type("Radius", handles[i].radius);
	}
	this->Wait(0.1);
	this->DescribePlan("farm to mill");
	this->Look([this] { return this->Ground({800, 1250}); }, 0.4, 0.6, 850);
	this->Wait(0.3);
	this->Shot("20-line-plan");
	this->Key(ENTER);
	this->Wait(0.3);
	this->Do([this, w] { this->Check("the line is built", w().Sections().size() == 1, this->game.GetMessage()); });

	/* A place beside the track, some way along it. */
	auto beside = [this, w](double distance, bool from_end, double off) {
		if (w().Sections().empty()) return Vec3{};
		const Alignment &a = w().Sections().begin()->second.alignment;
		const TrackPose p = a.AtDistance(from_end ? a.Length() - distance : distance);
		return this->Ground(p.pos.Flat() + LeftOf(FromHeading(p.heading)) * off);
	};
	auto place = [this, beside](int tool, double distance, bool from_end, double off, const char *shot) {
		this->Key(tool);
		auto at = [=] { return beside(distance, from_end, off); };
		this->Look(at, 0.3, 1.0, 230);
		this->PointAt(at);
		this->Wait(0.2);
		if (shot != nullptr) this->Shot(shot);
		this->ClickWorld(at);
		this->Wait(0.2);
	};
	place('3', 130, false, -8, "21-station-plan");
	place('3', 105, true, 8, nullptr);
	place('4', 45, false, 3, nullptr);
	this->Do([this, w] {
		this->Check("two stations and a depot are built", w().Facilities().size() == 3, this->game.GetMessage());
		std::string names;
		for (const auto &[id, f] : w().Facilities()) names += (names.empty() ? "" : ", ") + f.name;
		this->Check("they are named after their place", names == "Hill Farm, Old Mill, Hill Farm Depot", names);
		this->Check("the depot is selected", w().Facilities().contains(this->game.GetSelectedFacility()) && w().Facilities().at(this->game.GetSelectedFacility()).kind == FacilityKind::Depot);
		this->balance = w().Balance();
	});
	this->Shot("22-depot");
	this->ClickButton("Buy train");
	this->Wait(0.2);
	this->Do([this, w] { this->Check("a train is bought for the price that was shown", w().Trains().size() == 1 && this->balance - w().Balance() == TrainPrice(3), this->game.GetMessage()); });
	this->ClickButton("+ Hill Farm");
	this->Wait(0.1);
	this->ClickButton("+ Old Mill");
	this->Wait(0.1);
	this->Do([this, w] {
		const std::vector<Order> &o = w().Trains().begin()->second.orders;
		this->Check("the train waits for a full load at the farm, and unloads at the mill", o.size() == 2 && o[0].load == OrderLoad::Full && o[1].load == OrderLoad::None);
	});
	this->ClickButton("Go");
	this->Key(SPACE);
	this->ClickButton("4x");
	this->Look([beside] { return beside(130, false, 0); }, 0.8, 0.30, 95);
	this->WaitUntil([this] { return this->Followed() != nullptr && this->Followed()->Amount() >= 70; }, 40);
	this->Do([this] { this->Check("grain is loaded at the farm", this->Followed()->Amount() >= 70, DescribeTrain(this->game.GetWorld(), *this->Followed())); });
	this->Shot("23-loading");

	auto on_bridge = [this, w] {
		const Train *t = this->Followed();
		if (t == nullptr || t->Amount() < 120) return false;
		const TrackSection &s = w().Sections().begin()->second;
		return StructureAt(s.spans, s.alignment.StationFromDistance(t->position - t->Length() / 2)) == StructureType::Bridge;
	};
	this->WaitUntil(on_bridge, 40);
	this->Key(SPACE);
	this->Key(wi::input::KEYBOARD_BUTTON_F5);
	this->Wait(0.2);
	this->Do([this, w, on_bridge] {
		this->Check("the game is saved with the loaded train on the bridge", on_bridge() && w().GetCompany(1).delivered.Total() == 0, this->game.GetMessage());
		this->hash = w().Hash();
	});
	this->Look([this] { const Train &t = *this->Followed(); return RoutePose(this->game.GetWorld(), t, t.position - t.Length() / 2).pos; }, 0.5, 0.25, 130);
	this->Wait(0.6);
	this->Shot("24-bridge");

	auto until_paid = [this, w] {
		this->Key(SPACE);
		this->ClickButton("4x");
		this->WaitUntil([w] { return !w().GetCompany(1).deliveries.empty(); }, 40);
		this->Key(SPACE);
		this->Wait(0.1);
	};
	until_paid();
	this->Do([this, w] {
		const Company &c = w().GetCompany(1);
		this->Check("the first delivery is paid", c.deliveries.size() == 1 && c.deliveries[0].amount == 120 && c.deliveries[0].income > 0, this->game.GetMessage());
		if (c.deliveries.empty()) return;
		this->income = c.Total(LedgerKind::CargoIncome);
		this->paid_at = c.deliveries[0].tick;
		this->balance = c.money;
		this->Check("the ledger adds up to the balance", c.loan + std::accumulate(c.totals.begin(), c.totals.end(), Money{0}) == c.money);
	});
	this->Look([beside] { return beside(105, true, 0); }, 0.55, 0.35, 150);
	this->Wait(0.6);
	this->Shot("25-first-payment");
	this->ClickButton("Ledger");
	this->Wait(0.2);
	this->Shot("26-ledger");
	this->ClickButton("News");
	this->Wait(0.2);
	this->Shot("27-news");
	this->ClickButton("News");

	this->Key(wi::input::KEYBOARD_BUTTON_F9);
	this->Wait(0.5);
	this->Do([this, w] { this->Check("loading brings the train back on the bridge", w().Hash() == this->hash && w().GetCompany(1).deliveries.empty()); });
	until_paid();
	this->Do([this, w] {
		const Company &c = w().GetCompany(1);
		this->Check("after loading, the same delivery earns the same at the same moment", c.deliveries.size() == 1 && c.Total(LedgerKind::CargoIncome) == this->income && c.deliveries[0].tick == this->paid_at && c.money == this->balance);
	});

	/* A second trip, with the camera beside the track. */
	this->Key(SPACE);
	this->ClickButton("8x");
	this->WaitUntil([w] { return w().GetCompany(1).deliveries.size() >= 2; }, 60);
	this->Do([this, w] { this->Check("the train goes back for the next load by itself", w().GetCompany(1).deliveries.size() >= 2); });
	this->Look([beside] { return beside(45, false, 0); }, 2.4, 0.3, 110);
	this->Wait(0.6);
	this->Shot("28-depot-close");
}

/** Stations on a track that climbs 3%. */
void Playthrough::Slope()
{
	auto w = [this]() -> const World & { return this->game.GetWorld(); };
	constexpr int ENTER = wi::input::KEYBOARD_BUTTON_ENTER;
	const double heights[] = {13.9, 25.8};

	this->Wait(2);
	this->Key('H');
	this->PointAtButton("Station");
	this->Wait(0.2);
	this->Shot("39-icons");
	this->Key('H');
	this->Key('2');
	this->ClickGround({280, 940});
	this->ClickGround({280, 1340});
	this->Key(ENTER);
	for (size_t i = 0; i < 2; i++) {
		this->ClickHandle(i);
		this->Type("Height", heights[i]);
	}
	this->Key(ENTER);
	this->Wait(0.3);
	this->Do([this, w] {
		this->Check("the climbing track is built", w().Sections().size() == 1, this->game.GetMessage());
		this->balance = w().Balance();
	});
	auto beside = [this](double distance) { return this->Ground({272, 940 + distance}); };
	auto place = [this, beside](int tool, double distance, const char *shot) {
		this->Key(tool);
		auto at = [=] { return beside(distance); };
		this->Look(at, 0.3, 0.55, 260);
		this->PointAt(at);
		this->Wait(0.2);
		if (shot != nullptr) this->Shot(shot);
		if (shot != nullptr) {
			this->Do([this] {
				const FacilityPlan &p = this->game.GetFacilityPlan();
				this->Check("the station can be built on a slope of 3%", p.error.empty() && p.level.has_value() && p.level->before > 0.025, p.error);
			});
		}
		this->ClickWorld(at);
		this->Wait(0.3);
	};
	place('3', 200, "40-slope-plan");
	this->Do([this, w] {
		this->Check("the station is built", w().Facilities().size() == 1 && w().Balance() < this->balance, this->game.GetMessage());
		if (w().Facilities().empty()) return;
		const Facility &f = w().Facilities().begin()->second;
		double steepest = 0;
		for (double d = f.from; d <= f.to; d += 1) steepest = std::max(steepest, std::abs(w().GetSection(f.section)->alignment.AtDistance(d).grade));
		this->Check("its platform is almost level", steepest < 0.0101, std::to_string(steepest * 100) + "%");
	});
	this->Key('1');
	this->Look([beside] { return beside(200); }, 0.0, 0.16, 210);
	this->Wait(0.6);
	this->Shot("41-slope-station");
	this->Key('Z', {wi::input::KEYBOARD_BUTTON_LCONTROL});
	this->Wait(0.2);
	this->Do([this, w] { this->Check("undo brings back the slope and the money", w().Facilities().empty() && w().Sections().begin()->second.alignment.Levellings().empty() && w().Balance() == this->balance); });
	this->Key('Y', {wi::input::KEYBOARD_BUTTON_LCONTROL});
	this->Wait(0.2);
	place('4', 50, nullptr);
	this->Do([this, w] { this->Check("a depot is built on the same slope", w().Facilities().size() == 2, this->game.GetMessage()); });
	this->Look([beside] { return beside(130); }, -0.5, 0.35, 330);
	this->Wait(0.6);
	this->Shot("42-slope-line");
}

void Playthrough::Limits()
{
	auto w = [this]() -> const World & { return this->game.GetWorld(); };
	constexpr int ENTER = wi::input::KEYBOARD_BUTTON_ENTER;
	const Vec2 second = Second();
	const double approach = APPROACH;

	/* A straight track, and a second track over it. */
	this->Wait(2);
	this->StartCreative();
	this->Key('2');
	this->ClickGround(second - FromHeading(approach) * 200);
	this->ClickGround(second + FromHeading(approach) * 60);
	this->Key(ENTER);
	this->Wait(0.1);
	this->Key(ENTER);
	this->Wait(0.1);
	this->Do([this, w] { this->Check("the lower track is built", w().Sections().size() == 1, this->game.GetMessage()); });
	auto over = [this, w]() -> TrackPose { return w().Sections().begin()->second.alignment.AtStation(120); };
	this->Key('2');
	auto across = [second, approach](double off) { return second - FromHeading(approach) * 80 + FromHeading(approach + PI / 2) * off; };
	this->ClickGround(across(-130));
	this->ClickGround(across(110));
	this->Key(ENTER);
	for (size_t i : {0, 1}) {
		this->ClickHandle(i);
		this->Type("Height", [over] { return over().pos.y + 3; });
	}
	this->Wait(0.1);
	this->DescribePlan("low crossing");
	this->Do([this] { this->Check("too little clearance is found", this->HasIssue(IssueType::TrackClearance)); });
	for (size_t i : {0, 1}) {
		this->ClickHandle(i);
		this->Type("Height", [over] { return over().pos.y + 7.6; });
	}
	this->Wait(0.1);
	this->DescribePlan("high crossing");
	this->Look([this, across] { return this->Ground(across(0)); }, 0.9, 0.35, 260);
	this->Do([this] { this->Check("with enough clearance it can be built", this->game.GetPlan().CanBuild()); });
	this->Key(ENTER);
	this->Wait(0.8);
	this->Do([this, w] { this->Check("the crossing is built", w().Sections().size() == 2, this->game.GetMessage()); });
	this->Key('1');
	this->Wait(0.3);
	this->Shot("08-crossing");
	this->Look([over] { return over().pos; }, 0.4, 0.5, 60);
	this->Wait(0.2);
	this->Shot("08-crossing-close");

	/* The tightest bend that is allowed. */
	const Vec2 bend[] = {{560, 330}, {760, 330}, {760, 530}};
	this->Key('2');
	for (Vec2 p : bend) this->ClickGround(p);
	this->Key(ENTER);
	this->ClickHandle(1);
	this->Type("Radius", 90);
	this->Wait(0.1);
	this->DescribePlan("too tight");
	this->Do([this] { this->Check("the tight bend is found", this->HasIssue(IssueType::Radius)); });
	this->Type("Radius", rules::MIN_RADIUS);
	this->Wait(0.1);
	this->DescribePlan("tightest bend");
	this->Do([this] { this->Check("the smallest allowed radius can be built", this->game.GetPlan().CanBuild() && std::abs(this->game.GetPlan().alignment.TightestRadius() - rules::MIN_RADIUS) < 0.5); });
	this->Key(ENTER);
	this->Wait(0.2);
	this->Do([this, w] { this->Check("the bend is built", w().Sections().size() == 3, this->game.GetMessage()); });
	this->Key('1');
	this->Key('T');
	this->Key('F');
	this->Key(wi::input::KEYBOARD_BUTTON_SPACE);
	this->ClickButton("2x");
	this->WatchTrain("tightest bend", 120, 30);
	this->Shot("09-tight-bend");
	this->Key('F');
	this->Key('F');
	this->Key('L');
	this->Look([this] { return this->Ground({900, Land::HomeRiverCentre(900)}); }, 0.9, 0.3, 700);
	this->Wait(1);
	this->Shot("10-evening");
}

/** Makes a map of every size through the panel, and looks at it from far and near. */
void Playthrough::Size()
{
	auto w = [this]() -> const World & { return this->game.GetWorld(); };
	auto measure = [this](const std::string &name) {
		this->Do([this] { this->frames = 0; this->worst_jump = 0; });
		this->steps.push_back([this, name](Input &) {
			this->frames++;
			if (this->time < 1.2) return false;
			const double ms = this->time * 1000 / this->frames;
			PROCESS_MEMORY_COUNTERS memory{sizeof(memory)};
			GetProcessMemoryInfo(GetCurrentProcess(), &memory, sizeof(memory));
			this->Check(name + " runs at 30 frames per second or more", ms < 33.4, Number(ms) + " ms for each frame, " + std::to_string(memory.WorkingSetSize >> 20) + " MB, " + std::to_string(this->game.GetScenery().CountTiles()) + " tiles");
			return true;
		});
	};
	this->Wait(1);
	for (int size : MAP_SIZES) {
		const std::string name = std::to_string(size) + " km";
		this->ClickButton("New game");
		this->Wait(0.1);
		this->ClickButton("Width in km " + std::to_string(size));
		this->ClickButton("Height in km " + std::to_string(size));
		if (size == DEFAULT_MAP_SIZE) this->Shot("50-new-game");
		this->Do([this] { this->started = std::chrono::steady_clock::now(); });
		this->ClickButton("Start creative");
		this->steps.push_back([this, w, name, size](Input &) {
			const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - this->started).count();
			const bool opened = w().GetLand().Size() == MapSize{size, size};
			if (!opened && seconds < 10) return false;
			this->Check("a map of " + name + " opens", opened, Number(seconds) + " s");
			return true;
		});
		this->Look([this, w] { return this->Ground({w().Ground().SizeX() / 2, w().Ground().SizeZ() / 2}); }, 0.4, 0.75, std::min(size * 900.0, 20000.0));
		measure(name + " from above");
		this->Shot("51-size-" + std::to_string(size));
	}
	/* Fly over the largest map. */
	this->Look([this] { return this->Ground({16000, 16000}); }, 0.6, 0.35, 3000);
	this->Shot("52-far");
	this->Look([this] { return this->Ground({16000, 16000}); }, 0.6, 0.3, 700);
	this->Shot("53-near");
	this->Do([this] { this->frames = 0; this->worst_jump = 0; this->longest = 0; this->total_before = this->total; });
	this->steps.push_back([this](Input &) {
		this->frames++;
		this->longest = std::max(this->longest, this->total - this->total_before);
		this->total_before = this->total;
		Camera &c = this->game.GetCamera();
		c.target = {8000 + this->time * 800, c.target.y, 9000 + this->time * 500};
		if (this->time < 10) return false;
		const double ms = this->time * 1000 / this->frames;
		this->Check("flying over the land at 3,400 km/h is smooth", ms < 33.4, Number(ms) + " ms for each frame, the longest " + Number(this->longest * 1000) + " ms");
		return true;
	});
	this->Shot("54-after-flight");
	/* The edge of the map. */
	this->Look([this] { return this->Ground({32700, 16000}); }, 1.2, 0.3, 900);
	this->Shot("55-edge");
}

void Playthrough::Speed()
{
	auto measure = [this](const std::string &name) {
		this->Wait(1);
		this->Do([this] { this->frames = 0; });
		this->steps.push_back([this, name](Input &) {
			this->frames++;
			if (this->time < 2) return false;
			const double ms = this->time * 1000 / this->frames;
			this->Check(name + " runs at 30 frames per second or more", ms < 33.4, Number(ms) + " ms for each frame");
			return true;
		});
	};
	this->Wait(2);
	this->Look([] { return Vec3{950, 12, 960}; }, 0.35, 0.5, 900);
	measure("the overview");
	this->Look([this] { return this->Ground({1070, Land::HomeRiverCentre(1070)}); }, 0.5, 0.15, 180);
	measure("the mill by the river");
	this->Key(wi::input::KEYBOARD_BUTTON_F3);
	this->Wait(1.5);
	this->Shot("11-performance");
}

} // namespace

std::function<bool(Input &, float)> MakePlaythrough(Game &game, wi::Application &application, const std::string &part, const std::filesystem::path &folder, bool &failed)
{
	auto play = std::make_shared<Playthrough>(game, application, part, folder, failed);
	return [play](Input &in, float dt) { return play->Step(in, dt); };
}

} // namespace rf
