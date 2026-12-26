/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file game.cpp Implementation of the camera, tools and panels. */

#include "game.h"

#include <set>

#include <random>
#include <cstdarg>

using namespace wi::scene;

namespace rf {

static const wi::Color PANEL(18, 24, 26, 222);
static const wi::Color BUTTON(48, 58, 60, 235);
static const wi::Color BUTTON_HOVER(68, 82, 84, 245);
static const wi::Color BUTTON_ACTIVE(196, 122, 44, 255);
static const wi::Color INK(236, 232, 222, 255);
static const wi::Color INK_DIM(160, 166, 162, 255);
static const wi::Color INK_BAD(255, 132, 104, 255);
static const wi::Color INK_GOOD(150, 214, 150, 255);

static constexpr double SNAP_DISTANCE = 16;

static std::string Format(const char *format, ...)
{
	char buffer[512];
	va_list args;
	va_start(args, format);
	std::vsnprintf(buffer, sizeof(buffer), format, args);
	va_end(args);
	return buffer;
}

static std::string FormatMoney(Money money)
{
	std::string digits = std::to_string(std::abs(money));
	for (int i = static_cast<int>(digits.size()) - 3; i > 0; i -= 3) digits.insert(static_cast<size_t>(i), ",");
	return (money < 0 ? "-£" : "£") + digits;
}

static const char *ToolName(Tool tool)
{
	static const char *const names[] = {"Select", "Track", "Station", "Depot", "Raise", "Lower", "Smooth", "Flatten", "Slope", "Demolish", "Signal"};
	return names[static_cast<size_t>(tool)];
}

Game::Game(std::filesystem::path save_folder, MapSize size) : world(std::make_unique<World>(1, GameMode::Company, size)), save_path(std::move(save_folder) / "riverbend.rvf"), new_size(size)
{
	this->GoHome();
}

void Game::GoHome()
{
	this->view = {};
	const Vec2 home = this->world->GetLand().Home();
	this->view.target = this->view.target + Vec3{home.x, 0, home.z};
	this->shown_view = this->view;
	this->eye = this->view.target;
}

/** Far enough to see most of the map. */
double Game::FarthestView() const
{
	return std::clamp(0.9 * std::max(this->world->Ground().SizeX(), this->world->Ground().SizeZ()), 2600.0, 20000.0);
}

void Game::Load()
{
	this->scenery.Create(*this->world, this->eye);
	this->setAO(AO_MSAO);
	this->setAOPower(1.1f);
	this->setBloomEnabled(true);
	this->setBloomThreshold(3.0f);
	this->setMotionBlurEnabled(false);
	this->setDepthOfFieldEnabled(false);
	this->setEyeAdaptionEnabled(false);
	this->setReflectionsEnabled(true);
	this->setPlanarReflectionQuality(0.5f, 1);
	this->setExposure(1.35f);
	wi::renderer::SetTemporalAAEnabled(true);
	wi::renderer::SetShadowProps2D(2048);
	wi::renderer::SetScreenSpaceShadowsEnabled(false); // They put dark patches between the rails, seen from far away.
	this->Say("Welcome to the River Bend. Connect Hill Farm to the old mill. Press 2 to draw a track.");
}

void Game::ResizeLayout()
{
	RenderPath3D::ResizeLayout();
	this->camera->CreatePerspective(this->GetLogicalWidth(), this->GetLogicalHeight(), 0.4f, 45000.0f, XM_PI / 4.2f);
}

void Game::SetWorld(std::unique_ptr<World> next)
{
	this->last_facility_draft = {};
	this->world = std::move(next);
	this->ClearDraft();
	this->alternatives.clear();
	this->alternative_costs.clear();
	this->ClearSelection();
	this->follow = FollowMode::Free;
	this->tick_time = 0;
	this->paused = true;
	this->RememberPositions();
	this->news_time = 0;
	this->latest_news = this->world->News().empty() ? NewsItem{} : this->world->News().back();
	const auto &deliveries = this->world->GetCompany(FIRST_COMPANY).deliveries;
	this->last_paid = deliveries.empty() ? 0 : deliveries.back().tick;
	this->new_size = this->world->GetLand().Size();
	this->new_seed = this->world->Seed();
	this->GoHome();
	this->scenery.Create(*this->world, this->eye);
	this->scenery.SetDaylight(this->daylight);
}

void Game::Say(const std::string &text, bool bad)
{
	this->message = text;
	this->message_bad = bad;
	this->message_time = 6;
}

void Game::Report(const CommandResult &result, const std::string &success)
{
	if (result.Succeeded()) {
		const bool priced = success.ends_with(" for");
		this->Say(!priced ? success : result.cost > 0 ? success + " " + FormatMoney(result.cost) + "." : success.substr(0, success.size() - 4) + ".");
	} else {
		this->Say(result.error, true);
	}
}

void Game::ReadInput()
{
	this->input = {};
	const XMFLOAT4 pointer = wi::input::GetPointer();
	this->input.x = pointer.x;
	this->input.y = pointer.y;
	this->input.wheel = pointer.z;
	this->input.left = wi::input::Down(wi::input::MOUSE_BUTTON_LEFT);
	this->input.right = wi::input::Down(wi::input::MOUSE_BUTTON_RIGHT);
	this->input.middle = wi::input::Down(wi::input::MOUSE_BUTTON_MIDDLE);
	auto check = [this](int key) {
		if (wi::input::Down(static_cast<wi::input::BUTTON>(key))) this->input.held.insert(key);
		if (wi::input::Press(static_cast<wi::input::BUTTON>(key))) this->input.pressed.insert(key);
	};
	for (int key = '0'; key <= '9'; key++) check(key);
	for (int key = 'A'; key <= 'Z'; key++) check(key);
	for (int key = wi::input::KEYBOARD_BUTTON_UP; key < wi::input::BUTTON_ENUM_SIZE; key++) check(key);
	/* The engine only knows the decimal key of the number pad. */
	const bool point = GetAsyncKeyState(VK_OEM_PERIOD) < 0 || GetAsyncKeyState(VK_OEM_COMMA) < 0;
	if (point && !this->point_held) this->input.pressed.insert(wi::input::KEYBOARD_BUTTON_DECIMAL);
	this->point_held = point;
}

/* ---- Picking and snapping. ---- */

void Game::Ray(Vec3 &origin, Vec3 &direction) const
{
	const float x = static_cast<float>(this->input.x / this->GetLogicalWidth() * 2 - 1);
	const float y = static_cast<float>(1 - this->input.y / this->GetLogicalHeight() * 2);
	/* The depth buffer is reversed: 1 is close and 0 is far. */
	XMFLOAT3 near_point, far_point;
	XMStoreFloat3(&near_point, XMVector3TransformCoord(XMVectorSet(x, y, 1, 1), this->camera->GetInvViewProjection()));
	XMStoreFloat3(&far_point, XMVector3TransformCoord(XMVectorSet(x, y, 0.001f, 1), this->camera->GetInvViewProjection()));
	origin = {near_point.x, near_point.y, near_point.z};
	const Vec3 d = Vec3{far_point.x, far_point.y, far_point.z} - origin;
	direction = d * (1 / Length(d));
}

std::optional<Vec3> Game::PickGround() const
{
	Vec3 origin, direction;
	this->Ray(origin, direction);
	if (!std::isfinite(direction.x + direction.y + direction.z + origin.x)) return {}; // The first frame has no camera yet.
	auto surface = [this](Vec3 p) { return std::max(this->world->Ground().PeekHeightAt(p.Flat()), World::WATER_LEVEL); };
	double t = 0;
	double step = 0.5;
	for (int i = 0; i < 1500 && t < 45000; i++) {
		const Vec3 p = origin + direction * t;
		const double above = p.y - surface(p);
		if (above <= 0 && this->world->Ground().Contains(p.Flat())) {
			/* Close in on the surface. */
			double low = std::max(0.0, t - step), high = t;
			for (int k = 0; k < 24; k++) {
				const double mid = (low + high) / 2;
				const Vec3 q = origin + direction * mid;
				(q.y > surface(q) ? low : high) = mid;
			}
			Vec3 q = origin + direction * high;
			q.y = surface(q);
			return q;
		}
		if (p.y > 250 && direction.y >= 0) return {};
		step = std::max(above * 0.4, 0.25 + t * 0.001);
		t += step;
	}
	return {};
}

std::optional<Vec2> Game::ToScreen(Vec3 pos) const
{
	const XMVECTOR v = XMVector4Transform(XMVectorSet(static_cast<float>(pos.x), static_cast<float>(pos.y), static_cast<float>(pos.z), 1), this->camera->GetViewProjection());
	XMFLOAT4 clip;
	XMStoreFloat4(&clip, v);
	if (clip.w <= 0.1f) return {};
	return Vec2{(clip.x / clip.w + 1) / 2 * this->GetLogicalWidth(), (1 - clip.y / clip.w) / 2 * this->GetLogicalHeight()};
}

TrackJoin Game::FindTrack(Vec3 pos, double reach) const
{
	TrackJoin best;
	for (const auto &[id, section] : this->world->Sections()) {
		const Alignment &a = section.alignment;
		auto distance = [&](double d) { return Distance(a.AtDistance(d).pos.Flat(), pos.Flat()); };
		for (double d = 0; d <= a.Length(); d += 4) {
			if (distance(d) > reach + 4) continue;
			for (double e = std::max(0.0, d - 2); e <= std::min(a.Length(), d + 2); e += 0.25) {
				const double off = distance(e);
				if (off >= reach) continue;
				reach = off;
				best = {id, e};
			}
		}
	}
	return best;
}

Game::Join Game::FindJoin(Vec3 pos) const
{
	/* Open ends attract from farther away than the joints between tracks. */
	Join best;
	double nearest = SNAP_DISTANCE;
	for (const auto &[id, node] : this->world->Nodes()) {
		const double d = Distance(node.pos, pos.Flat()) * (node.sections.size() == 1 ? 1.0 : 2.0);
		if (d >= nearest) continue;
		nearest = d;
		best.node = id;
	}
	if (best.node != INVALID_ID) return best;
	best.on = this->FindTrack(pos, std::max(5.0, this->view.distance * 0.012));
	if (best.on.section == INVALID_ID) return best;
	/* There is no room for two switches so close to each other. */
	const TrackSection &s = *this->world->GetSection(best.on.section);
	const double length = s.alignment.Length();
	if (best.on.distance < rules::JOINT_SPACING) return {s.start, {}};
	if (best.on.distance > length - rules::JOINT_SPACING) return {s.end, {}};
	return best;
}

SectionID Game::FindSection(Vec3 pos) const
{
	SectionID best = INVALID_ID;
	double nearest = std::max(7.0, this->view.distance * 0.018);
	for (const auto &[id, section] : this->world->Sections()) {
		for (double s = 0; s <= section.alignment.HorizontalLength(); s += 3) {
			const double d = Distance(section.alignment.AtStation(s).pos.Flat(), pos.Flat());
			if (d < nearest) {
				nearest = d;
				best = id;
			}
		}
	}
	return best;
}

FacilityID Game::FindFacility(Vec3 pos) const
{
	const double space = std::max(1.0, this->view.distance * 0.008);
	for (const auto &[id, f] : this->world->Facilities()) {
		const Vec2 along = FromHeading(f.heading), rel = pos.Flat() - f.pos;
		if (std::abs(Dot(rel, along)) <= rules::FACILITY_LENGTH / 2 + space && std::abs(Dot(rel, LeftOf(along))) <= 6 + space) return id;
	}
	return INVALID_ID;
}

TrainID Game::FindTrain(Vec3 pos) const
{
	const double reach = std::max(6.0, this->view.distance * 0.014);
	for (const auto &[id, t] : this->world->Trains()) {
		if (t.depot != INVALID_ID) continue;
		for (const VehiclePose &p : TrainPoses(*this->world, t)) {
			if (Distance((p.front.pos.Flat() + p.rear.pos.Flat()) * 0.5, pos.Flat()) < reach) return id;
		}
	}
	return INVALID_ID;
}

/** The train that the camera follows: the selected one, or else the first. */
TrainID Game::Followed() const
{
	if (this->world->GetTrain(this->selected_train) != nullptr) return this->selected_train;
	return this->world->Trains().empty() ? INVALID_ID : this->world->Trains().begin()->first;
}

void Game::ClearSelection()
{
	this->selected_section = this->selected_facility = this->selected_train = INVALID_ID;
}

void Game::RememberPositions()
{
	this->last_positions.clear();
	for (const auto &[id, t] : this->world->Trains()) this->last_positions[id] = t.position;
}

double Game::DefaultHeight(Vec2 pos) const
{
	const double ground = this->world->Ground().HeightAt(pos);
	double height = std::max(ground + 1, this->world->IsRiver(pos) ? World::WATER_LEVEL + 6.0 : 0.0);
	if (!this->draft.points.empty()) {
		/* Follow the ground, but no steeper than trains like. */
		const ControlPoint &last = this->draft.points.back();
		const double reach = Distance(last.pos, pos) * 0.022;
		height = std::clamp(height, last.height - reach, last.height + reach);
	}
	return height + this->height_offset;
}

void Game::SnapToTangent(TrackDraft &d, size_t handle) const
{
	if (this->input.IsHeld(wi::input::KEYBOARD_BUTTON_ALT)) return;
	auto snap = [&](NodeID node, const TrackJoin &on) {
		if (node == INVALID_ID && on.section == INVALID_ID) return;
		const auto open = this->world->JoinPose(node, on, d.points[handle].pos);
		if (!open.has_value()) return;
		const Vec2 out = FromHeading(open->heading);
		const double along = std::max(20.0, Dot(d.points[handle].pos - open->pos.Flat(), out));
		d.points[handle].pos = open->pos.Flat() + out * along;
	};
	if (handle == 1) snap(d.start_node, d.start_on);
	if (handle + 2 == d.points.size()) snap(d.end_node, d.end_on);
}

TrackDraft Game::DraftWithCursor() const
{
	TrackDraft d = this->draft;
	if (!this->placing || !this->cursor.has_value() || this->mouse_on_ui || d.points.empty()) return d;
	const bool snapping = !this->input.IsHeld(wi::input::KEYBOARD_BUTTON_ALT);
	const bool joined = d.points.size() == 1 && (d.start_node != INVALID_ID || d.start_on.section != INVALID_ID);
	auto lead = [&](NodeID node, const TrackJoin &on, Vec2 towards, double most) -> std::optional<ControlPoint> {
		const auto pose = this->world->JoinPose(node, on, towards);
		if (!pose.has_value()) return {};
		const double length = std::min(most, Distance(towards, pose->pos.Flat()) * 0.4);
		return ControlPoint{pose->pos.Flat() + FromHeading(pose->heading) * length, pose->pos.y + pose->grade * length};
	};
	const Join join = snapping ? this->FindJoin(*this->cursor) : Join{};
	if (join.Found() && join != Join{d.start_node, d.start_on}) {
		/* Arrive straight, with an extra handle in front of the existing track. */
		const Vec2 end = join.node != INVALID_ID ? this->world->Nodes().at(join.node).pos : this->world->GetSection(join.on.section)->alignment.AtDistance(join.on.distance).pos.Flat();
		if (joined) {
			if (const auto p = lead(d.start_node, d.start_on, end, 120); p.has_value()) d.points.push_back(*p);
		}
		if (const auto pose = this->world->JoinPose(join.node, join.on, d.points.back().pos); pose.has_value()) {
			d.points.push_back(*lead(join.node, join.on, d.points.back().pos, 120));
			d.points.push_back({pose->pos.Flat(), pose->pos.y});
			d.end_node = join.node;
			d.end_on = join.on;
			return d;
		}
	}
	const Vec2 to = this->cursor->Flat();
	if (joined) {
		/* Beside the old track, one even bend leads to the mouse. */
		const auto pose = this->world->JoinPose(d.start_node, d.start_on, to);
		if (pose.has_value()) {
			const Vec2 out = FromHeading(pose->heading), rel = to - pose->pos.Flat();
			const double ahead = Dot(rel, out), aside = std::abs(Cross(out, rel));
			if (ahead > 20 && aside > std::max(2.0, ahead * 0.05)) {
				const double length = std::clamp((ahead * ahead + aside * aside) / (2 * ahead), 10.0, ahead * 0.9);
				d.points.push_back({pose->pos.Flat() + out * length, pose->pos.y + pose->grade * length});
				d.points.push_back({to, this->DefaultHeight(to)});
				return d;
			}
		}
	}
	d.points.push_back({to, this->DefaultHeight(to)});
	this->SnapToTangent(d, d.points.size() - 1);
	if (Distance(d.points.back().pos, d.points[d.points.size() - 2].pos) < 8) d.points.pop_back();
	return d;
}

int Game::HandleUnderMouse() const
{
	int best = -1;
	double nearest = 16;
	for (size_t i = 0; i < this->draft.points.size(); i++) {
		const ControlPoint &p = this->draft.points[i];
		const auto s = this->ToScreen({p.pos.x, p.height, p.pos.z});
		if (!s.has_value()) continue;
		const double d = std::hypot(s->x - this->input.x, s->z - this->input.y);
		if (d < nearest) {
			nearest = d;
			best = static_cast<int>(i);
		}
	}
	return best;
}

/* ---- Actions. ---- */

void Game::ClearDraft()
{
	const StructureMode mode = this->draft.mode;
	this->draft = {};
	this->draft.mode = mode;
	this->placing = false;
	this->selected = -1;
	this->dragging = false;
	this->height_offset = 0;
	this->field.clear();
}

void Game::BuildDraft()
{
	if (this->draft.points.size() < 2) {
		this->Say("Place at least two handles first.", true);
		return;
	}
	const CommandResult result = this->world->Execute(BuildTrack{this->draft});
	this->Report(result, "Track built for");
	if (!result.Succeeded()) return;
	this->ClearSelection();
	this->selected_section = result.id;
	this->ClearDraft();
	this->alternatives.clear();
	this->alternative_costs.clear();
}

void Game::PlaceTestTrain()
{
	SectionID section = this->selected_section;
	if (this->world->GetSection(section) == nullptr) section = this->world->Sections().empty() ? INVALID_ID : this->world->Sections().rbegin()->first;
	const CommandResult result = this->world->Execute(PlaceTrain{section});
	this->Report(result, "The test train is ready. Press Space to let time run, and F to follow it.");
	if (!result.Succeeded()) return;
	this->ClearSelection();
	this->selected_train = result.id;
}

void Game::Save()
{
	const std::string error = SaveWorld(*this->world, this->save_path);
	this->Say(error.empty() ? "Game saved." : error, !error.empty());
}

void Game::Load_()
{
	std::string error;
	std::unique_ptr<World> loaded = LoadWorld(this->save_path, error);
	if (loaded == nullptr) {
		this->Say(error, true);
		return;
	}
	this->SetWorld(std::move(loaded));
	this->Say(error.empty() ? "Game loaded." : error, !error.empty());
}

void Game::CycleFollow()
{
	if (this->Followed() == INVALID_ID) {
		this->Say("There is no train to follow yet.", true);
	} else {
		this->follow = static_cast<FollowMode>((static_cast<int>(this->follow) + 1) % 3);
		this->trackside_at.reset();
		if (this->follow == FollowMode::Ride) {
			this->view.distance = std::min(this->view.distance, 75.0);
			this->view.pitch = 0.22;
		}
	}
}

void Game::UpdateShortcuts()
{
	if (!this->field.empty()) return; // Keys go to the number that is being typed.
	const Input &in = this->input;
	const bool ctrl = in.IsHeld(wi::input::KEYBOARD_BUTTON_LCONTROL) || in.IsHeld(wi::input::KEYBOARD_BUTTON_RCONTROL);
	const bool shift = in.IsHeld(wi::input::KEYBOARD_BUTTON_LSHIFT) || in.IsHeld(wi::input::KEYBOARD_BUTTON_RSHIFT);

	if (ctrl && in.IsPressed('Z')) {
		if (shift ? this->world->Redo() : this->world->Undo()) {
			this->Say(shift ? "Done again." : "Undone.");
		} else if (this->world->CanUndo()) {
			this->Say("A train is in the way of this.", true);
		} else {
			this->Say("Nothing to undo. Once time has passed, demolish instead.", true);
		}
		return;
	}
	if (ctrl && in.IsPressed('Y')) {
		if (this->world->Redo()) this->Say("Done again.");
		return;
	}
	if (ctrl) return;

	for (int i = 0; i < static_cast<int>(Tool::Count); i++) {
		if (!in.IsPressed(i == 10 ? 'G' : i == 9 ? '0' : '1' + i)) continue;
		this->tool = static_cast<Tool>(i);
		this->slope_start.reset();
	}
	if (in.IsPressed(wi::input::KEYBOARD_BUTTON_SPACE)) this->paused = !this->paused;
	if (in.IsPressed('T') && this->world->Mode() == GameMode::Creative) this->PlaceTestTrain();
	if (in.IsPressed('F')) this->CycleFollow();
	if (in.IsPressed('H')) this->side_panel = this->side_panel == SidePanel::Help ? SidePanel::None : SidePanel::Help;
	if (in.IsPressed('L')) {
		this->daylight = this->daylight == Daylight::Noon ? Daylight::Evening : Daylight::Noon;
		this->scenery.SetDaylight(this->daylight);
	}
	if (in.IsPressed('N')) {
		/* North up, straight down: the planning view. */
		this->view.yaw = 0;
		this->view.pitch = 1.5;
	}
	if (in.IsPressed(wi::input::KEYBOARD_BUTTON_F3)) {
		this->show_performance = !this->show_performance;
		wi::profiler::SetEnabled(this->show_performance);
	}
	if (in.IsPressed(wi::input::KEYBOARD_BUTTON_F2)) this->hide_ui = !this->hide_ui;
	if (in.IsPressed(wi::input::KEYBOARD_BUTTON_F5)) this->Save();
	if (in.IsPressed(wi::input::KEYBOARD_BUTTON_F9)) this->Load_();
}

/* ---- Camera and time. ---- */

Train Game::ShownTrain(TrainID id) const
{
	Train t = *this->world->GetTrain(id);
	auto last = this->last_positions.find(id);
	if (last == this->last_positions.end()) return t;
	const double part = std::clamp(this->tick_time * TICKS_PER_SECOND, 0.0, 1.0);
	/* An extended route can shift all distances. Do not slide the train over such a jump. */
	if (std::abs(t.position - last->second) < 5) t.position = last->second + (t.position - last->second) * part;
	return t;
}

void Game::UpdateSimulation(float dt)
{
	if (this->paused) {
		this->tick_time = 0;
		this->RememberPositions();
		return;
	}
	this->tick_time += std::min(dt, 0.1f) * this->speed;
	constexpr double STEP = 1.0 / TICKS_PER_SECOND;
	while (this->tick_time >= STEP) {
		this->tick_time -= STEP;
		this->RememberPositions();
		this->world->Tick();
	}
}

void Game::UpdateCamera(float dt)
{
	const Input &in = this->input;
	const Vec2 mouse_move{in.x - this->last_input.x, in.y - this->last_input.y};
	const bool shift = in.IsHeld(wi::input::KEYBOARD_BUTTON_LSHIFT) || in.IsHeld(wi::input::KEYBOARD_BUTTON_RSHIFT);
	const Vec2 ahead{std::sin(this->view.yaw), std::cos(this->view.yaw)};
	const Vec2 right{ahead.z, -ahead.x};

	if (in.right && this->last_input.right) {
		this->view.yaw += mouse_move.x * 0.005;
		this->view.pitch = std::clamp(this->view.pitch + mouse_move.z * 0.004, 0.03, 1.5);
	}
	Vec2 move{};
	if (in.middle && this->last_input.middle) {
		const double scale = this->view.distance * 0.0016;
		move = right * (-mouse_move.x * scale) + ahead * (mouse_move.z * scale);
	}
	if (this->field.empty() && !in.IsHeld(wi::input::KEYBOARD_BUTTON_LCONTROL)) {
		const double pace = std::max(20.0, this->view.distance * 0.9) * dt;
		if (in.IsHeld('W') || in.IsHeld(wi::input::KEYBOARD_BUTTON_UP)) move = move + ahead * pace;
		if (in.IsHeld('S') || in.IsHeld(wi::input::KEYBOARD_BUTTON_DOWN)) move = move - ahead * pace;
		if (in.IsHeld('D') || in.IsHeld(wi::input::KEYBOARD_BUTTON_RIGHT)) move = move + right * pace;
		if (in.IsHeld('A') || in.IsHeld(wi::input::KEYBOARD_BUTTON_LEFT)) move = move - right * pace;
	}
	if (move != Vec2{}) {
		this->follow = FollowMode::Free;
		this->view.target.x = std::clamp(this->view.target.x + move.x, 0.0, this->world->Ground().SizeX());
		this->view.target.z = std::clamp(this->view.target.z + move.z, 0.0, this->world->Ground().SizeZ());
	}
	if (in.wheel != 0 && !shift && !this->mouse_on_ui) {
		const double before = this->view.distance;
		this->view.distance = std::clamp(before * std::pow(0.86, in.wheel), 6.0, this->FarthestView());
		if (this->cursor.has_value() && this->follow == FollowMode::Free && this->view.distance < before) {
			/* Zoom towards the cursor. */
			const Vec2 to = this->cursor->Flat() - this->view.target.Flat();
			const Vec2 shifted = this->view.target.Flat() + to * (1 - this->view.distance / before);
			this->view.target.x = shifted.x;
			this->view.target.z = shifted.z;
		}
	}

	/* From far above, look down at the map and not past its edge. */
	if (this->follow == FollowMode::Free) this->view.pitch = std::max(this->view.pitch, std::clamp((this->view.distance - 2600) / 5000, 0.03, 0.8));

	const TrainID followed = this->Followed();
	if (followed == INVALID_ID) this->follow = FollowMode::Free;
	Vec3 look;
	if (this->follow == FollowMode::Trackside) {
		const Train train = this->ShownTrain(followed);
		const double nose = train.direction > 0 ? train.position : train.position - train.Length();
		/* Stand beside the track ahead of the train, and move on when it has passed. */
		const double passed = (nose - this->trackside_at.value_or(0)) * train.direction;
		if (!this->trackside_at.has_value() || passed > train.Length() + 40 || passed < -160) {
			this->trackside_at = std::clamp(nose + train.direction * 85.0, train.RouteStart(), train.RouteEnd());
			this->trackside_pose = RoutePose(*this->world, train, *this->trackside_at);
		}
		const TrackPose at = this->trackside_pose;
		const Frame f = Frame::OnTrack(at);
		this->eye = f.At(5.6, 0, 0);
		this->eye.y = std::max(this->world->Ground().HeightAt(this->eye.Flat()) + 1.7, at.pos.y + 0.9);
		const double subject = std::clamp(*this->trackside_at - train.direction * 3.0, train.position - train.Length() + 3, train.position - 3);
		look = RoutePose(*this->world, train, subject).pos + Vec3{0, 1.8, 0};
		this->shown_view = this->view;
	} else {
		if (this->follow == FollowMode::Ride) {
			const Train train = this->ShownTrain(followed);
			this->view.target = RoutePose(*this->world, train, train.position - train.Length() * 0.4).pos + Vec3{0, 2, 0};
			this->shown_view.target = this->view.target;
		} else {
			this->view.target.y = std::max(this->world->Ground().HeightAt(this->view.target.Flat()), World::WATER_LEVEL) + 1;
		}
		/* Glide to the wanted view. */
		const double t = 1 - std::exp(-dt * 14.0);
		this->shown_view.target = this->shown_view.target + (this->view.target - this->shown_view.target) * t;
		this->shown_view.yaw += WrapAngle(this->view.yaw - this->shown_view.yaw) * t;
		this->shown_view.pitch += (this->view.pitch - this->shown_view.pitch) * t;
		this->shown_view.distance += (this->view.distance - this->shown_view.distance) * t;
		const Camera &c = this->shown_view;
		const Vec3 back{-std::sin(c.yaw) * std::cos(c.pitch), std::sin(c.pitch), -std::cos(c.yaw) * std::cos(c.pitch)};
		this->eye = c.target + back * c.distance;
		this->eye.y = std::max(this->eye.y, std::max(this->world->Ground().HeightAt(this->eye.Flat()), World::WATER_LEVEL) + 1.2);
		look = c.target;
	}

	Vec3 d = look - this->eye;
	d = d * (1 / Length(d));
	this->camera->Eye = XMFLOAT3(static_cast<float>(this->eye.x), static_cast<float>(this->eye.y), static_cast<float>(this->eye.z));
	this->camera->At = XMFLOAT3(static_cast<float>(d.x), static_cast<float>(d.y), static_cast<float>(d.z));
	/* Looking straight down, north stays at the top of the screen. */
	const double yaw = this->shown_view.yaw;
	const Vec3 rough_up = std::abs(d.y) > 0.98 ? Vec3{std::sin(yaw), 0, std::cos(yaw)} : Vec3{0, 1, 0};
	const Vec3 up = rough_up - d * Dot(rough_up, d);
	XMStoreFloat3(&this->camera->Up, XMVector3Normalize(XMVectorSet(static_cast<float>(up.x), static_cast<float>(up.y), static_cast<float>(up.z), 0)));
	this->camera->UpdateCamera();
}

/* ---- Tools. ---- */

void Game::UpdateTrackTool()
{
	const Input &in = this->input;
	const bool shift = in.IsHeld(wi::input::KEYBOARD_BUTTON_LSHIFT) || in.IsHeld(wi::input::KEYBOARD_BUTTON_RSHIFT);
	const bool ctrl = in.IsHeld(wi::input::KEYBOARD_BUTTON_LCONTROL) || in.IsHeld(wi::input::KEYBOARD_BUTTON_RCONTROL);
	auto &points = this->draft.points;

	if (this->field.empty()) {
		double lift = 0;
		if (in.IsPressed('E')) lift += 0.5;
		if (in.IsPressed('Q')) lift -= 0.5;
		if (shift && !this->mouse_on_ui) lift += in.wheel * 0.5;
		if (lift != 0) {
			if (this->selected >= 0 && !this->placing) {
				points[static_cast<size_t>(this->selected)].height += lift;
			} else {
				this->height_offset += lift;
			}
		}
		if (in.IsPressed(wi::input::KEYBOARD_BUTTON_ENTER)) {
			if (this->placing) {
				this->placing = false;
			} else {
				this->BuildDraft();
				return;
			}
		}
		if (in.IsPressed(wi::input::KEYBOARD_BUTTON_ESCAPE)) {
			if (this->placing && points.size() > 1) {
				this->placing = false;
			} else if (!points.empty()) {
				this->ClearDraft();
			} else {
				this->tool = Tool::Select;
			}
		}
		if ((in.IsPressed(wi::input::KEYBOARD_BUTTON_BACKSPACE) || in.IsPressed(wi::input::KEYBOARD_BUTTON_DELETE)) && !points.empty()) {
			const size_t gone = this->selected >= 0 ? static_cast<size_t>(this->selected) : points.size() - 1;
			if (gone == 0) {
				this->draft.start_node = INVALID_ID;
				this->draft.start_on = {};
			}
			if (gone + 1 == points.size()) {
				this->draft.end_node = INVALID_ID;
				this->draft.end_on = {};
			}
			points.erase(points.begin() + static_cast<ptrdiff_t>(gone));
			this->selected = -1;
			this->dragging = false;
			if (points.empty()) this->placing = false;
		}
	}
	if (this->right_clicked && this->placing) this->placing = false;

	const bool snapping = !in.IsHeld(wi::input::KEYBOARD_BUTTON_ALT);
	if (this->left_pressed && !this->mouse_on_ui && this->cursor.has_value()) {
		const int handle = this->HandleUnderMouse();
		if (points.empty()) {
			/* The first handle, on a track if one is close. */
			const Join join = snapping ? this->FindJoin(*this->cursor) : Join{};
			const auto pose = join.Found() ? this->world->JoinPose(join.node, join.on, this->cursor->Flat()) : std::nullopt;
			if (pose.has_value()) {
				points.push_back({pose->pos.Flat(), pose->pos.y});
				this->draft.start_node = join.node;
				this->draft.start_on = join.on;
			} else {
				points.push_back({this->cursor->Flat(), this->DefaultHeight(this->cursor->Flat())});
			}
			this->height_offset = 0;
			this->placing = true;
		} else if (this->placing) {
			const TrackDraft next = this->DraftWithCursor();
			if (next.points.size() > points.size()) {
				this->draft = next;
				this->height_offset = 0;
				if (next.end_node != INVALID_ID || next.end_on.section != INVALID_ID) this->placing = false;
			}
		} else if (handle >= 0) {
			this->selected = handle;
			this->dragging = true;
		} else if (ctrl) {
			/* Add a handle to the closest straight, without changing the line. */
			size_t best = 0;
			double nearest = 40, part = 0;
			for (size_t i = 0; i + 1 < points.size(); i++) {
				const Vec2 a = points[i].pos, d = points[i + 1].pos - a;
				const double t = Dot(this->cursor->Flat() - a, d) / Dot(d, d);
				const double off = Distance(this->cursor->Flat(), a + d * t);
				if (t > 0.05 && t < 0.95 && off < nearest) {
					nearest = off;
					best = i + 1;
					part = t;
				}
			}
			if (best > 0) {
				const ControlPoint &a = points[best - 1], &b = points[best];
				points.insert(points.begin() + static_cast<ptrdiff_t>(best), {a.pos + (b.pos - a.pos) * part, a.height + (b.height - a.height) * part});
				this->selected = static_cast<int>(best);
			}
		} else {
			this->selected = -1;
		}
	}
	if (!in.left) this->dragging = false;
	if (this->dragging && this->cursor.has_value() && (in.x != this->last_input.x || in.y != this->last_input.y)) {
		/* Move the handle at its own height, so that it stays under the mouse. */
		const size_t i = static_cast<size_t>(this->selected);
		Vec3 origin, direction;
		this->Ray(origin, direction);
		Vec2 pos = this->cursor->Flat();
		if (direction.y < -0.02) pos = (origin + direction * ((points[i].height - origin.y) / direction.y)).Flat();
		if (this->world->Ground().Contains(pos)) {
			points[i].pos = pos;
			for (bool end : {false, true}) {
				if (i != (end ? points.size() - 1 : 0)) continue;
				const Join join = snapping ? this->FindJoin({pos.x, 0, pos.z}) : Join{};
				const auto pose = join.Found() ? this->world->JoinPose(join.node, join.on, points[end ? i - (i > 0) : std::min<size_t>(1, points.size() - 1)].pos) : std::nullopt;
				(end ? this->draft.end_node : this->draft.start_node) = pose.has_value() ? join.node : INVALID_ID;
				(end ? this->draft.end_on : this->draft.start_on) = pose.has_value() ? join.on : TrackJoin{};
				if (!pose.has_value()) continue;
				points[i].pos = pose->pos.Flat();
				points[i].height = pose->pos.y;
			}
			this->SnapToTangent(this->draft, i);
		}
	}
}

void Game::UpdateBrush(float dt)
{
	const Input &in = this->input;
	const bool shift = in.IsHeld(wi::input::KEYBOARD_BUTTON_LSHIFT) || in.IsHeld(wi::input::KEYBOARD_BUTTON_RSHIFT);
	if (shift && in.wheel != 0 && !this->mouse_on_ui) this->brush_radius = std::clamp(this->brush_radius * std::pow(1.15, in.wheel), 3.0, 150.0);

	if (this->tool == Tool::Slope) {
		if (!this->left_pressed || this->mouse_on_ui || !this->cursor.has_value()) return;
		if (!this->slope_start.has_value()) {
			this->slope_start = this->cursor;
			this->Say("Now click where the slope ends.");
			return;
		}
		TerrainBrush b{BrushMode::Ramp, this->slope_start->Flat(), this->brush_radius, 1.0, 0.45, this->slope_start->y};
		b.ramp_end = this->cursor->Flat();
		b.ramp_end_height = this->cursor->y;
		this->Report(this->world->Execute(b), "Even slope made for");
		this->slope_start.reset();
		return;
	}

	if (!in.left) this->stroke_active = false;
	if (this->left_pressed && !this->mouse_on_ui && this->cursor.has_value()) {
		this->stroke_active = true;
		this->flatten_height = this->cursor->y;
		this->brush_time = 1;
	}
	if (!this->stroke_active || !this->cursor.has_value()) return;
	this->brush_time += dt;
	if (this->brush_time < 0.05) return;
	this->brush_time = 0;

	TerrainBrush b;
	b.pos = this->cursor->Flat();
	b.radius = this->brush_radius;
	b.falloff = 0.85;
	b.continue_stroke = !this->left_pressed;
	switch (this->tool) {
		case Tool::Raise: b.mode = BrushMode::Raise; b.strength = this->brush_strength * 0.5; break;
		case Tool::Lower: b.mode = BrushMode::Lower; b.strength = this->brush_strength * 0.5; break;
		case Tool::Smooth: b.mode = BrushMode::Smooth; b.strength = this->brush_strength; break;
		default: b.mode = BrushMode::Flatten; b.strength = this->brush_strength * 0.5; b.height = this->flatten_height; break;
	}
	const CommandResult result = this->world->Execute(b);
	if (!result.Succeeded() && this->left_pressed) this->Say(result.error, true);
}

void Game::UpdateTools(float dt)
{
	const Input &in = this->input;
	this->cursor = this->PickGround();

	this->signal_shown = false;
	if (this->tool == Tool::Track) {
		this->UpdateTrackTool();
	} else if (this->tool == Tool::Signal) {
		this->UpdateSignalTool();
	} else if (this->tool == Tool::Station || this->tool == Tool::Depot) {
		this->UpdateFacilityTool();
	} else if (this->tool == Tool::Select || this->tool == Tool::Demolish) {
		if (this->left_pressed && !this->mouse_on_ui && this->cursor.has_value()) {
			const SectionID section = this->FindSection(*this->cursor);
			const FacilityID facility = this->FindFacility(*this->cursor);
			if (this->tool == Tool::Select) {
				this->ClearSelection();
				this->selected_train = this->FindTrain(*this->cursor);
				if (this->selected_train == INVALID_ID) this->selected_facility = facility;
				if (this->selected_train == INVALID_ID && facility == INVALID_ID) this->selected_section = section;
			} else if (const TrackJoin at = this->FindTrack(*this->cursor, 6); at.section != INVALID_ID && this->world->SignalNear(at.section, at.distance, 4) != INVALID_ID) {
				this->Report(this->world->Execute(RemoveSignal{this->world->SignalNear(at.section, at.distance, 4)}), "Signal removed.");
			} else if (facility != INVALID_ID) {
				const std::string name = this->world->Facilities().at(facility).name;
				this->Report(this->world->Execute(DemolishFacility{facility}), name + " removed for");
			} else {
				this->Report(this->world->Execute(DemolishTrack{section}), "Track removed for");
			}
		}
		if (in.IsPressed(wi::input::KEYBOARD_BUTTON_ESCAPE)) {
			this->tool = Tool::Select;
			this->ClearSelection();
		}
	} else {
		this->UpdateBrush(dt);
		if (in.IsPressed(wi::input::KEYBOARD_BUTTON_ESCAPE)) this->tool = Tool::Select;
	}
}

/** Show where a signal would stand, for trains that keep it on their right. */
void Game::UpdateSignalTool()
{
	if (this->input.IsPressed(wi::input::KEYBOARD_BUTTON_ESCAPE)) this->tool = Tool::Select;
	if (this->mouse_on_ui || !this->cursor.has_value()) return;
	const TrackJoin at = this->FindTrack(*this->cursor, std::max(15.0, this->view.distance * 0.04));
	if (at.section == INVALID_ID) return;
	const TrackPose pose = this->world->GetSection(at.section)->alignment.AtDistance(at.distance);
	const bool right = Cross(FromHeading(pose.heading), this->cursor->Flat() - pose.pos.Flat()) < 0;
	this->signal_draft.section = at.section;
	this->signal_draft.distance = at.distance;
	this->signal_draft.faces = this->signal_both ? FACES_BOTH : right ? FACES_FORWARD : FACES_BACKWARD;
	this->signal_draft.spacing = this->signal_repeat ? this->signal_spacing : 0;
	const SignalID old = this->world->SignalNear(at.section, at.distance, rules::SIGNAL_SPACING);
	if (old != INVALID_ID) this->signal_draft.distance = this->world->Signals().at(old).at;
	this->signal_error = this->world->CheckSignal(at.section, this->signal_draft.distance, FIRST_COMPANY, old);
	this->signal_shown = true;
	if (this->right_clicked && old != INVALID_ID) {
		this->Report(this->world->Execute(RemoveSignal{old}), "Signal removed.");
	} else if (this->left_pressed) {
		this->Report(this->world->Execute(this->signal_draft), this->signal_repeat ? "Signals built for" : "Signal built for");
	}
}

/** Show where a station or depot would stand, and build it with a click. */
void Game::UpdateFacilityTool()
{
	this->facility_shown = false;
	if (this->input.IsPressed(wi::input::KEYBOARD_BUTTON_ESCAPE)) this->tool = Tool::Select;
	if (this->mouse_on_ui || !this->cursor.has_value()) return;

	double nearest = std::max(30.0, this->view.distance * 0.06);
	this->facility_draft = {this->tool == Tool::Station ? FacilityKind::Station : FacilityKind::Depot};
	for (const auto &[id, section] : this->world->Sections()) {
		const Alignment &a = section.alignment;
		for (double d = 0; d <= a.Length(); d += 2) {
			const TrackPose p = a.AtDistance(d);
			const Vec2 off = this->cursor->Flat() - p.pos.Flat();
			if (Length(off) >= nearest) continue;
			nearest = Length(off);
			this->facility_draft.section = id;
			this->facility_draft.middle = d;
			this->facility_draft.side = Dot(off, LeftOf(FromHeading(p.heading))) < 0 ? 1 : -1;
		}
	}
	const uint64_t state = static_cast<uint64_t>(this->world->Balance()) * 1000003 + this->world->Revision();
	if (this->facility_draft != this->last_facility_draft || state != this->last_facility_state) {
		this->facility_plan = PlanFacility(*this->world, this->facility_draft);
		this->last_facility_draft = this->facility_draft;
		this->last_facility_state = state;
	}
	this->facility_shown = this->facility_draft.section != INVALID_ID;
	if (!this->left_pressed) return;
	const std::string name = this->facility_plan.facility.name;
	const CommandResult result = this->world->Execute(BuildFacility{this->facility_draft});
	this->Report(result, name + " built for");
	if (!result.Succeeded()) return;
	this->ClearSelection();
	this->selected_facility = result.id;
	this->facility_shown = false;
	if (this->tool == Tool::Depot) this->tool = Tool::Select; // To choose a train there.
}

/** Show new headlines and payments. */
void Game::UpdateNews(float dt)
{
	this->news_time -= dt;
	if (!this->world->News().empty()) {
		const NewsItem &n = this->world->News().back();
		if (n.tick != this->latest_news.tick || n.type != this->latest_news.type || n.place != this->latest_news.place) {
			this->latest_news = n;
			this->news_time = 9;
		}
	}
	const auto &deliveries = this->world->GetCompany(FIRST_COMPANY).deliveries;
	if (deliveries.empty() || deliveries.back().tick == this->last_paid) return;
	const Delivery &d = deliveries.back();
	this->last_paid = d.tick;
	auto to = this->world->Facilities().find(d.destination);
	this->Say(FormatMoney(d.income) + " earned for " + CargoText(d.cargo, d.amount) + (to == this->world->Facilities().end() ? "." : " to " + to->second.name + "."));
}

void Game::UpdatePlan()
{
	if (this->tool != Tool::Station && this->tool != Tool::Depot) this->last_facility_draft = {}; // The ground can change now.
	const bool show = this->tool == Tool::Track && !this->draft.points.empty();
	if (!show) {
		if (this->plan_shown) this->scenery.ShowPlan(*this->world, nullptr);
		this->plan_shown = false;
		this->last_planned = {};
		return;
	}
	TrackDraft next = this->DraftWithCursor();
	/* Money, tracks and ground all change the balance or the revision. */
	const uint64_t state = static_cast<uint64_t>(this->world->Balance()) * 1000003 + this->world->Revision();
	if (this->plan_shown && next.points == this->last_planned.points && next.mode == this->last_planned.mode && next.start_node == this->last_planned.start_node && next.end_node == this->last_planned.end_node && next.start_on == this->last_planned.start_on && next.end_on == this->last_planned.end_on && state == this->last_planned_state) return;
	this->plan = PlanTrack(*this->world, next);
	this->last_planned = std::move(next);
	this->last_planned_state = state;
	if (this->plan.issues.empty() && this->message_bad) this->message_time = 0; // The complaint is out of date.
	this->plan_shown = true;
	this->scenery.ShowPlan(*this->world, &this->plan);
}

void Game::UpdateMarkers()
{
	std::vector<Vec3> positions;
	if (this->tool == Tool::Track) {
		for (const ControlPoint &p : this->draft.points) positions.push_back({p.pos.x, p.height + 0.4, p.pos.z});
	}
	this->scenery.ShowMarkers(positions, this->selected, std::clamp(this->shown_view.distance * 0.0065, 0.35, 9.0));

	auto line = [](Vec3 a, Vec3 b, XMFLOAT4 colour) {
		wi::renderer::RenderableLine l;
		l.start = {static_cast<float>(a.x), static_cast<float>(a.y), static_cast<float>(a.z)};
		l.end = {static_cast<float>(b.x), static_cast<float>(b.y), static_cast<float>(b.z)};
		l.color_start = l.color_end = colour;
		wi::renderer::DrawLine(l);
	};
	for (const Vec3 &p : positions) line({p.x, this->world->Ground().HeightAt(p.Flat()), p.z}, p, {1, 0.85f, 0.4f, 0.9f});
	for (size_t i = 1; i < positions.size(); i++) line(positions[i - 1], positions[i], {1, 1, 1, 0.25f});

	/* The line itself stays visible where the ground covers it. */
	if (this->plan_shown && this->plan.alignment.IsValid()) {
		const Alignment &a = this->plan.alignment;
		Vec3 last = a.AtStation(0).pos;
		for (double s = 4; s < a.HorizontalLength() + 4; s += 4) {
			const Vec3 now = a.AtStation(s).pos;
			line(last, now, {1, 1, 1, 0.55f});
			last = now;
		}
	}
	auto ring = [&line](Vec3 at, double radius, XMFLOAT4 colour) {
		for (int i = 0; i < 24; i++) {
			const double a = 2 * PI * i / 24, b = 2 * PI * (i + 1) / 24;
			line({at.x + radius * std::cos(a), at.y + 0.3, at.z + radius * std::sin(a)}, {at.x + radius * std::cos(b), at.y + 0.3, at.z + radius * std::sin(b)}, colour);
		}
	};
	/* Open ends to snap to, and the place on a track under the mouse. */
	if (this->tool == Tool::Track) {
		for (const auto &[id, node] : this->world->Nodes()) {
			if (node.sections.size() == 1) ring({node.pos.x, node.height, node.pos.z}, 5, {0.4f, 1, 0.6f, 1});
		}
		if (this->cursor.has_value() && !this->mouse_on_ui && (this->placing || this->draft.points.empty())) {
			if (const Join join = this->FindJoin(*this->cursor); join.Found()) {
				if (const auto pose = this->world->JoinPose(join.node, join.on, this->cursor->Flat()); pose.has_value()) ring(pose->pos, 3, {0.4f, 1, 0.6f, 1});
			}
		}
	}
	/* Track that is kept free for trains. */
	for (const auto &[id, t] : this->world->Trains()) {
		if (this->tool != Tool::Signal && id != this->selected_train) continue;
		for (const TrackHold &h : HeldTrack(t)) {
			const Alignment &a = this->world->GetSection(h.section)->alignment;
			for (double side : {-0.75, 0.75}) {
				Vec3 last = Frame::OnTrack(a.AtDistance(h.from)).At(side, 0.25, 0);
				for (double d = h.from; d < h.to;) {
					d = std::min(h.to, d + 6);
					const Vec3 now = Frame::OnTrack(a.AtDistance(d)).At(side, 0.25, 0);
					line(last, now, {0.35f, 0.8f, 1, 1});
					last = now;
				}
			}
		}
	}
	/* The planned signal, with an arrow for the trains that obey it. */
	if (this->signal_shown) {
		const Frame f = Frame::OnTrack(this->world->GetSection(this->signal_draft.section)->alignment.AtDistance(this->signal_draft.distance));
		const XMFLOAT4 colour = this->signal_error.empty() ? XMFLOAT4(0.4f, 1, 0.6f, 1) : XMFLOAT4(1, 0.35f, 0.25f, 1);
		line(f.At(-1.5, 0.3, 0), f.At(1.5, 0.3, 0), colour);
		for (int dir : {1, -1}) {
			if ((this->signal_draft.faces & (dir > 0 ? FACES_FORWARD : FACES_BACKWARD)) == 0) continue;
			line(f.At(dir * 2.4, 0, 0), f.At(dir * 2.4, 4.5, 0), colour);
			line(f.At(dir * 2.4, 2, -dir * 8), f.At(dir * 2.4, 2, dir * 8), colour);
			for (double y : {1.0, 3.0}) line(f.At(dir * 2.4, y, dir * 5), f.At(dir * 2.4, 2, dir * 8), colour);
		}
	}
	/* Outline of a planned station, and the area it serves. */
	if (this->facility_shown && (this->tool == Tool::Station || this->tool == Tool::Depot)) {
		const Facility &f = this->facility_plan.facility;
		const XMFLOAT4 colour = this->facility_plan.error.empty() ? XMFLOAT4(0.4f, 1, 0.6f, 1) : XMFLOAT4(1, 0.35f, 0.25f, 1);
		const auto &level = this->facility_plan.level;
		const Alignment &a = level.has_value() && level->alignment.IsValid() ? level->alignment : this->world->GetSection(f.section)->alignment;
		const double low = f.kind == FacilityKind::Depot ? -3.7 : f.side * 1.75, high = f.kind == FacilityKind::Depot ? 3.7 : f.side * 6.2;
		Frame last = Frame::OnTrack(a.AtDistance(f.from));
		for (double y : {0.8, 4.0}) line(last.At(low, y, 0), last.At(high, y, 0), colour);
		for (double d = f.from + 4; d <= f.to + 0.1; d += 4) {
			const Frame now = Frame::OnTrack(a.AtDistance(d));
			for (double y : {0.8, 4.0}) {
				line(last.At(low, y, 0), now.At(low, y, 0), colour);
				line(last.At(high, y, 0), now.At(high, y, 0), colour);
			}
			for (double x : {low, high}) line(now.At(x, 0.8, 0), now.At(x, 4.0, 0), colour);
			last = now;
		}
		for (double y : {0.8, 4.0}) line(last.At(low, y, 0), last.At(high, y, 0), colour);
		if (f.kind == FacilityKind::Station) {
			Vec3 before{};
			for (int i = 0; i <= 96; i++) {
				const Vec2 p = f.pos + FromHeading(2 * PI * i / 96) * rules::CATCHMENT;
				const Vec3 now{p.x, std::max(this->world->Ground().HeightAt(p), World::WATER_LEVEL) + 0.5, p.z};
				if (i > 0) line(before, now, {1, 0.75f, 0.3f, 0.8f});
				before = now;
			}
		}
	}
	/* Edge of the brush, draped over the ground. */
	if (this->tool >= Tool::Raise && this->tool <= Tool::Slope && this->cursor.has_value() && !this->mouse_on_ui) {
		auto edge = [&](Vec2 centre, double radius, XMFLOAT4 colour) {
			Vec3 before{};
			for (int i = 0; i <= 64; i++) {
				const Vec2 p = centre + FromHeading(2 * PI * i / 64) * radius;
				const Vec3 now{p.x, this->world->Ground().HeightAt(p) + 0.3, p.z};
				if (i > 0) line(before, now, colour);
				before = now;
			}
		};
		edge(this->cursor->Flat(), this->brush_radius, {1, 0.75f, 0.3f, 1});
		if (this->slope_start.has_value()) {
			edge(this->slope_start->Flat(), this->brush_radius, {1, 0.75f, 0.3f, 1});
			line(*this->slope_start + Vec3{0, 0.3, 0}, *this->cursor + Vec3{0, 0.3, 0}, {1, 0.75f, 0.3f, 1});
		}
	}
}

void Game::Update(float dt)
{
	this->frame_ms += (dt * 1000 - this->frame_ms) * 0.05;
	this->last_input = this->input;
	if (this->script) {
		/* Keys are pressed for one frame, and everything else stays as it was. */
		this->input.pressed.clear();
		this->input.wheel = 0;
		if (!this->script(this->input, dt)) this->script = nullptr;
	} else {
		this->ReadInput();
	}
	this->left_pressed = this->input.left && !this->last_input.left;
	if (this->input.right && !this->last_input.right) this->right_moved = 0;
	if (this->input.right) this->right_moved += std::abs(this->input.x - this->last_input.x) + std::abs(this->input.y - this->last_input.y);
	this->right_clicked = !this->input.right && this->last_input.right && this->right_moved < 5;
	this->mouse_on_ui = false;
	for (const Rect &r : this->panels) this->mouse_on_ui |= !this->hide_ui && r.Contains(this->input.x, this->input.y);

	this->UpdateShortcuts();
	this->UpdatePanels();
	this->UpdateTools(dt);
	this->UpdateSimulation(dt);
	this->UpdateNews(dt);
	this->UpdateCamera(dt);
	this->UpdatePlan();
	this->scenery.SetAltitude(this->eye.y);
	this->scenery.Sync(*this->world, this->eye);
	std::map<TrainID, Train> shown;
	std::set<FacilityID> full;
	for (const auto &[id, t] : this->world->Trains()) {
		/* One train shows in a depot. The others are behind it. */
		if (t.depot == INVALID_ID || full.insert(t.depot).second) shown.emplace(id, this->ShownTrain(id));
	}
	this->scenery.ShowTrains(*this->world, shown);
	if (!this->hide_ui) {
		this->UpdateMarkers();
	} else {
		this->scenery.ShowMarkers({}, -1, 1);
	}
	this->message_time -= dt;
	RenderPath3D::Update(dt);
}

/* ---- Panels. ---- */

void Game::Panel(const Rect &rect)
{
	this->rects.push_back({rect, PANEL, 8});
	this->next_panels.push_back(rect);
}

void Game::Text(double x, double y, const std::string &text, int size, wi::Color colour, wi::font::Alignment align, double wrap)
{
	this->texts.push_back({x, y, text, size, colour, align, wrap});
}

bool Game::Button(const Rect &r, const std::string &label, bool active, bool enabled, const std::string &key)
{
	const bool hover = enabled && r.Contains(this->input.x, this->input.y);
	this->rects.push_back({r, active ? BUTTON_ACTIVE : (hover ? BUTTON_HOVER : BUTTON), 5});
	this->Text(r.x + r.w / 2, r.y + r.h / 2, label, 16, enabled ? INK : INK_DIM, wi::font::WIFALIGN_CENTER);
	if (!key.empty()) this->Text(r.x + 6, r.y + 3, key, 11, active ? INK : INK_DIM);
	this->buttons.push_back({label, r});
	return hover && this->left_pressed;
}

void Game::Picture(const Rect &r, Icon icon, float opacity)
{
	/* Draw for the pixels of this screen, so that every edge is sharp. */
	const double scale = static_cast<double>(this->GetPhysicalWidth()) / this->GetLogicalWidth();
	const int size = std::clamp(static_cast<int>(std::lround(std::min(r.w, r.h) * scale)), 8, 256);
	auto [it, is_new] = this->icons.try_emplace({icon, size});
	if (is_new) wi::texturehelper::CreateTexture(it->second, DrawIcon(icon, size).data(), static_cast<uint32_t>(size), static_cast<uint32_t>(size));
	const double x = std::round((r.x + r.w / 2) * scale - size / 2.0) / scale, y = std::round((r.y + r.h / 2) * scale - size / 2.0) / scale;
	this->pictures.push_back({{x, y, size / scale, size / scale}, &it->second, opacity});
}

bool Game::IconButton(const Rect &r, Icon icon, const std::string &name, bool active, bool enabled, const std::string &shortcut, bool digit)
{
	const bool over = r.Contains(this->input.x, this->input.y);
	const bool hover = enabled && over;
	this->rects.push_back({r, active ? BUTTON_ACTIVE : (hover ? BUTTON_HOVER : BUTTON), 5});
	const double size = std::min(r.w, r.h) - (r.h > 40 ? 12 : 5);
	this->Picture({r.x + (r.w - size) / 2 + (digit ? 2 : 0), r.y + (r.h - size) / 2 + (digit ? 2 : 0), size, size}, icon, enabled ? 1.0f : 0.3f);
	if (digit) this->Text(r.x + 5, r.y + 3, shortcut, 12, active ? INK : INK_DIM);
	this->buttons.push_back({name, r});
	if (over) {
		this->tip = name + (shortcut.empty() ? "" : "   " + shortcut);
		this->tip_button = r;
	}
	return hover && this->left_pressed;
}

/** Name of the button under the mouse. */
void Game::ShowTip()
{
	if (this->tip.empty()) return;
	wi::font::Params p;
	p.size = 15;
	const double w = wi::font::TextWidth(this->tip, p) + 20, h = 28;
	const Rect &b = this->tip_button;
	const double x = std::clamp(b.x + b.w / 2 - w / 2, 6.0, this->GetLogicalWidth() - w - 6.0);
	const double y = b.y > this->GetLogicalHeight() / 2 ? b.y - h - 8 : b.y + b.h + 8;
	this->tip_button = {x, y, w, h};
}

std::optional<Vec2> Game::FindButton(const std::string &label) const
{
	for (const ButtonArea &b : this->buttons) {
		if (b.label == label) return Vec2{b.rect.x + b.rect.w / 2, b.rect.y + b.rect.h / 2};
	}
	return {};
}

bool Game::NumberField(double x, double y, double width, const std::string &label, double &value, double step, const char *format)
{
	bool changed = false;
	this->Text(x, y + 6, label, 15, INK_DIM);
	const double fx = x + width - 168;
	if (this->Button({fx, y, 28, 28}, "-")) {
		value -= step;
		changed = true;
	}
	const Rect box{fx + 32, y, 104, 28};
	const bool typing = this->field == label;
	if (this->Button(box, typing ? this->field_text + "|" : Format(format, value), typing) && !typing) {
		this->field = label;
		this->field_text.clear();
	}
	this->buttons.back().label = label;
	if (this->Button({fx + 140, y, 28, 28}, "+")) {
		value += step;
		changed = true;
	}
	if (!typing) return changed;

	for (int key = '0'; key <= '9'; key++) {
		if (this->input.IsPressed(key) || this->input.IsPressed(wi::input::KEYBOARD_BUTTON_NUMPAD0 + key - '0')) this->field_text += static_cast<char>(key);
	}
	if (this->input.IsPressed(wi::input::KEYBOARD_BUTTON_DECIMAL) || this->input.IsPressed(wi::input::KEYBOARD_BUTTON_SEPARATOR)) this->field_text += '.';
	if (this->input.IsPressed(wi::input::KEYBOARD_BUTTON_BACKSPACE) && !this->field_text.empty()) this->field_text.pop_back();
	const bool done = this->input.IsPressed(wi::input::KEYBOARD_BUTTON_ENTER) || (this->left_pressed && !box.Contains(this->input.x, this->input.y));
	if (done && !this->field_text.empty()) {
		value = std::atof(this->field_text.c_str());
		changed = true;
	}
	if (done || this->input.IsPressed(wi::input::KEYBOARD_BUTTON_ESCAPE)) {
		this->field.clear();
		this->input.pressed.clear(); // The same key must not also build the track.
	}
	return changed;
}

void Game::TrackPanel()
{
	const double w = 372;
	const double x = this->GetLogicalWidth() - w - 14;
	const double top = 66;
	double y = top + 12;
	const double left = x + 16, right = x + w - 16;
	const size_t background = this->rects.size();
	this->Panel({x, top, w, 0});

	this->Text(left, y, "New track", 21, INK);
	if (!this->draft.points.empty()) this->Text(right, y + 4, Format("%d handles", static_cast<int>(this->draft.points.size())), 15, INK_DIM, wi::font::WIFALIGN_RIGHT);
	y += 34;

	if (this->draft.points.empty()) {
		this->Text(left, y, "Click on the ground to place handles. The track bends smoothly past each of them.\n\nStart in a green ring to continue a track, or on a track to make a switch. End on a track to join it.", 16, INK_DIM, wi::font::WIFALIGN_LEFT, w - 32);
		y += 134;
	} else if (this->plan.alignment.IsValid()) {
		const Alignment &a = this->plan.alignment;
		auto row = [&](const char *name, const std::string &value, bool bad = false) {
			this->Text(left, y, name, 16, INK_DIM);
			this->Text(right, y, value, 16, bad ? INK_BAD : INK, wi::font::WIFALIGN_RIGHT);
			y += 23;
		};
		const double radius = a.TightestRadius();
		row("Length", Format("%.0f m", a.Length()));
		row("Tightest radius", std::isinf(radius) ? std::string("straight") : Format("%.0f m", radius), radius < rules::MIN_RADIUS - 1e-6);
		row("Steepest grade", Format("%.1f%%", a.SteepestGrade() * 100), a.SteepestGrade() > rules::MAX_GRADE + 1e-9);
		row("Design speed", Format("%.0f km/h", this->plan.design_speed * 3.6));
		if (!this->plan.trees.empty()) row("Trees to clear", Format("%d", static_cast<int>(this->plan.trees.size())));
		y += 6;
		for (const CostItem &c : this->plan.costs) {
			this->Text(left, y, *c.unit != 0 ? Format("%s, %.0f %s", c.name, c.quantity, c.unit) : std::string(c.name), 15, INK_DIM);
			this->Text(right, y, FormatMoney(c.cost), 15, INK, wi::font::WIFALIGN_RIGHT);
			y += 21;
		}
		this->Text(left, y + 3, "Total", 18, INK);
		this->Text(right, y + 3, FormatMoney(this->plan.total), 18, !this->world->CanPay(FIRST_COMPANY, this->plan.total) ? INK_BAD : INK, wi::font::WIFALIGN_RIGHT);
		y += 34;
	}

	if (this->draft.points.size() + (this->placing ? 1 : 0) >= 2) {
		int shown = 0;
		for (const Issue &issue : this->plan.issues) {
			if (++shown > 3) break;
			wi::font::Params p;
			p.size = 15;
			p.h_wrap = static_cast<float>(w - 32);
			this->Text(left, y, issue.message, 15, INK_BAD, wi::font::WIFALIGN_LEFT, w - 32);
			y += wi::font::TextHeight(issue.message, p) + 3;
			this->Text(left, y, issue.fix, 15, INK, wi::font::WIFALIGN_LEFT, w - 32);
			y += wi::font::TextHeight(issue.fix, p) + 10;
		}
		if (this->plan.issues.empty()) {
			this->Text(left, y, "Ready to build.", 16, INK_GOOD);
			y += 27;
		}
	}

	if (this->selected >= 0 && this->selected < static_cast<int>(this->draft.points.size())) {
		ControlPoint &p = this->draft.points[static_cast<size_t>(this->selected)];
		const bool inner = this->selected > 0 && this->selected + 1 < static_cast<int>(this->draft.points.size());
		this->Text(left, y, Format("Handle %d", this->selected + 1), 17, INK);
		this->Text(right, y + 1, Format("ground %.1f m", this->world->Ground().HeightAt(p.pos)), 14, INK_DIM, wi::font::WIFALIGN_RIGHT);
		y += 27;
		this->NumberField(left, y, w - 32, "Height", p.height, 0.5, "%.1f m");
		y += 33;
		if (inner) {
			double radius = p.radius;
			if (radius <= 0 && static_cast<size_t>(this->selected) < this->plan.alignment.Corners().size()) radius = std::round(this->plan.alignment.Corners()[static_cast<size_t>(this->selected)].radius);
			if (this->NumberField(left, y, w - 32, "Radius", radius, 10, p.radius > 0 ? "%.0f m" : "%.0f m auto")) p.radius = std::clamp(radius, 0.0, 20000.0);
			y += 33;
		}
	}

	static const char *const MODES[] = {"Bridges and tunnels where needed", "Only earth", "Viaduct", "Tunnel"};
	static constexpr Icon MODE_ICONS[] = {Icon::Auto, Icon::Embankment, Icon::Viaduct, Icon::Tunnel};
	for (int i = 0; i < 4; i++) {
		if (this->IconButton({left + i * 86.0, y, 82, 36}, MODE_ICONS[i], MODES[i], static_cast<int>(this->draft.mode) == i)) this->draft.mode = static_cast<StructureMode>(i);
	}
	y += 46;

	if (!this->alternatives.empty()) {
		this->Text(left, y, "Alternatives. Click one to edit it.", 14, INK_DIM);
		y += 20;
		for (size_t i = 0; i < this->alternatives.size(); i++) {
			if (this->Button({left, y, w - 32, 27}, Format("%c   ", static_cast<char>('A' + i)) + FormatMoney(this->alternative_costs[i]))) {
				std::swap(this->alternatives[i], this->draft);
				this->alternative_costs[i] = this->plan.total;
				this->selected = -1;
				this->placing = false;
			}
			y += 31;
		}
		y += 4;
	}
	const bool complete = this->draft.points.size() >= 2;
	if (this->IconButton({left, y, 82, 36}, Icon::Compare, "Compare", false, complete && this->alternatives.size() < 4)) {
		/* Keep this version, and go on with a copy. */
		this->alternatives.push_back(this->draft);
		this->alternative_costs.push_back(this->plan.total);
		this->placing = false;
		this->Say("This version is kept. Change the copy, and compare the prices.");
	}
	if (this->IconButton({left + 86, y, 82, 36}, Icon::Clear, "Clear", false, !this->draft.points.empty())) this->ClearDraft();
	if (this->IconButton({left + 172, y, 168, 36}, Icon::Build, "Build", complete && this->plan.CanBuild(), complete, "Enter")) {
		this->placing = false;
		this->BuildDraft();
	}
	y += 48;
	this->rects[background].rect.h = y - top;
	this->next_panels.back().h = y - top;
}

void Game::Paragraph(double x, double &y, double width, const std::string &text, int size, wi::Color colour)
{
	wi::font::Params p;
	p.size = size;
	p.h_wrap = static_cast<float>(width);
	this->Text(x, y, text, size, colour, wi::font::WIFALIGN_LEFT, width);
	y += wi::font::TextHeight(text, p) + 6;
}

static const char *LoadName(OrderLoad load)
{
	return load == OrderLoad::Full ? "Full load" : (load == OrderLoad::None ? "Only unload" : "Load what is there");
}

void Game::OrderList(TrainID id, const Train &t, double x, double &y, double width)
{
	this->Text(x, y, "Orders", 17, INK);
	y += 26;
	if (t.orders.empty()) this->Paragraph(x, y, width, "Tell the train where to go. Add a station with a farm, and then the one at the mill.", 15, INK_DIM);
	for (size_t i = 0; i < t.orders.size(); i++) {
		const Order &o = t.orders[i];
		auto f = this->world->Facilities().find(o.station);
		const bool next = i == t.current_order;
		this->Text(x, y + 5, Format("%d. ", static_cast<int>(i) + 1) + (f == this->world->Facilities().end() ? std::string("gone") : f->second.name), 15, next ? INK_GOOD : INK);
		std::vector<Order> orders = t.orders;
		if (this->Button({x + width - 176, y, 144, 26}, LoadName(o.load))) {
			orders[i].load = o.load == OrderLoad::IfPossible ? OrderLoad::Full : (o.load == OrderLoad::Full ? OrderLoad::None : OrderLoad::IfPossible);
			this->Report(this->world->Execute(SetOrders{id, orders}), "Order changed.");
		} else if (this->IconButton({x + width - 28, y, 28, 26}, Icon::Remove, "Remove this order")) {
			orders.erase(orders.begin() + static_cast<ptrdiff_t>(i));
			this->Report(this->world->Execute(SetOrders{id, orders}), "Order removed.");
			return;
		}
		y += 31;
	}
	y += 2;
	double bx = x;
	for (const auto &[station, f] : this->world->Facilities()) {
		if (f.kind != FacilityKind::Station || f.owner != t.owner) continue;
		if (bx > x + width - 100) {
			bx = x;
			y += 33;
		}
		if (this->Button({bx, y, 164, 28}, "+ " + f.name)) {
			std::vector<Order> orders = t.orders;
			bool farm = false;
			for (const Industry &i : this->world->Industries()) farm |= i.kind == IndustryKind::Farm && Serves(*this->world, f, i);
			orders.push_back({station, farm ? OrderLoad::Full : OrderLoad::None});
			this->Report(this->world->Execute(SetOrders{id, orders}), f.name + " added to the orders.");
			return;
		}
		bx += 172;
	}
	y += 40;
}

void Game::TrainPanel(TrainID id, double x, double &y, double width)
{
	const Train t = *this->world->GetTrain(id);
	this->Text(x, y, t.name, 21, INK);
	this->Text(x + width, y + 3, Format("%.0f km/h", t.speed * 3.6), 17, INK, wi::font::WIFALIGN_RIGHT);
	y += 32;
	this->Paragraph(x, y, width, DescribeTrain(*this->world, t), 16, t.status == TrainStatus::NoRoute || t.status == TrainStatus::NoOrders ? INK_BAD : INK_GOOD);
	const TrackPose pose = RoutePose(*this->world, t, t.direction > 0 ? t.position : t.position - t.Length());
	auto row = [&](const char *name, const std::string &value) {
		this->Text(x, y, name, 15, INK_DIM);
		this->Text(x + width, y, value, 15, INK, wi::font::WIFALIGN_RIGHT);
		y += 22;
	};
	if (!t.test) {
		row("Cargo", t.CargoText());
		row("Paid deliveries", Format("%u", t.trips));
		row("Income", FormatMoney(t.income));
		row("Running costs", FormatMoney(t.costs));
		row("Profit", FormatMoney(t.income - t.costs));
		row("Time spent waiting", Format("%d:%02d", static_cast<int>(t.waited / TICKS_PER_SECOND / 60), static_cast<int>(t.waited / TICKS_PER_SECOND % 60)));
	}
	row("Track here", Format("%.1f%%, %s", pose.grade * t.direction * 100, std::abs(pose.curvature) < 1e-5 ? "straight" : Format("%.0f m bend", 1 / std::abs(pose.curvature)).c_str()));
	y += 6;
	const double b = (width - 18) / 4;
	if (this->IconButton({x, y, b, 36}, t.running ? Icon::Stop : Icon::Go, t.running ? "Stop" : "Go")) this->Report(this->world->Execute(SetTrainRunning{id, !t.running}), t.running ? "The train stops." : (this->paused ? "Ready. Press Space to let time run." : "On its way."));
	if (this->IconButton({x + b + 6, y, b, 36}, Icon::Follow, "Follow", false, true, "F")) {
		this->selected_train = id;
		this->CycleFollow();
	}
	if (t.test) {
		if (this->IconButton({x + 2 * (b + 6), y, b, 36}, Icon::Remove, "Remove")) (void)this->world->Execute(RemoveTrain{id});
		y += 46;
		return;
	}
	if (this->IconButton({x + 2 * (b + 6), y, b, 36}, Icon::Skip, "Skip to the next order", false, t.orders.size() > 1)) this->Report(this->world->Execute(SkipOrder{id}), "On to the next order.");
	if (t.depot != INVALID_ID) {
		if (this->IconButton({x + 3 * (b + 6), y, b, 36}, Icon::Sell, "Sell")) {
			this->Report(this->world->Execute(SellTrain{id}), "Sold for " + FormatMoney(t.value) + ".");
			return;
		}
	} else if (this->IconButton({x + 3 * (b + 6), y, b, 36}, Icon::ToDepot, "To depot", t.to_depot)) {
		this->Report(this->world->Execute(SendToDepot{id}), "The train goes to the depot.");
	}
	y += 48;
	this->OrderList(id, t, x, y, width);
}

void Game::FacilityPanel(FacilityID id, double x, double &y, double width)
{
	const Facility f = this->world->Facilities().at(id);
	this->Text(x, y, f.name, 21, INK);
	y += 32;
	if (f.kind == FacilityKind::Station) {
		bool farm = false, mill = false;
		for (const Industry &i : this->world->Industries()) {
			if (!Serves(*this->world, f, i)) continue;
			(i.IsSupplier() ? farm : mill) = true;
			for (const auto *stores : {&i.inputs, &i.outputs}) {
				for (const IndustryStore &s : *stores) {
					this->Text(x, y, "At " + IndustryName(*this->world, i), 15, INK_DIM);
					this->Text(x + width, y, CargoText(s.cargo, s.amount), 15, INK, wi::font::WIFALIGN_RIGHT);
					y += 22;
				}
			}
		}
		for (size_t c = 0; c < CARGO_TYPES; c++) {
			const CargoType cargo = static_cast<CargoType>(c);
			const StationCargo &here = f.Cargo(cargo);
			if (!here.rated && here.packets.empty()) continue;
			this->Text(x, y, "Waiting on the platform", 15, INK_DIM);
			this->Text(x + width, y, CargoText(cargo, here.Waiting()), 15, INK, wi::font::WIFALIGN_RIGHT);
			y += 22;
			this->Text(x, y, Format("Rating for %s", GetCargoSpec(cargo).name), 15, INK_DIM);
			this->Text(x + width, y, Format("%d%%", here.rating * 100 / 255), 15, here.rating < 128 ? INK_BAD : INK_GOOD, wi::font::WIFALIGN_RIGHT);
			y += 22;
		}
		this->Text(x, y, "Trains that called here", 15, INK_DIM);
		this->Text(x + width, y, Format("%u", f.arrivals), 15, INK, wi::font::WIFALIGN_RIGHT);
		y += 28;
		if (!farm && !mill) this->Paragraph(x, y, width, "There is no farm or mill within 200 m, so there is nothing to load or deliver.", 15, INK_BAD);
		if (farm && f.arrivals == 0) this->Paragraph(x, y, width, "Cargo comes here once a train has called to load it. Trains that come often get a bigger share.", 15, INK_DIM);
		if (mill) this->Paragraph(x, y, width, "The mill pays for grain by weight, by the distance in a straight line from where it was loaded, and by how fresh it is.", 15, INK_DIM);
	} else {
		for (const auto &[train_id, t] : this->world->Trains()) {
			if (t.depot != id) continue;
			if (this->Button({x, y, width, 30}, t.name + Format(", %u wagons", static_cast<uint32_t>(t.vehicles.size() - 1)))) {
				this->ClearSelection();
				this->selected_train = train_id;
				return;
			}
			y += 36;
		}
		{
			if (this->NumberField(x, y, width, "Grain wagons", this->wagons, 1, "%.0f")) this->wagons = std::clamp(std::round(this->wagons), 1.0, static_cast<double>(rules::MAX_WAGONS));
			y += 38;
			const uint32_t n = static_cast<uint32_t>(this->wagons);
			const VehicleSpec &engine = GetVehicleSpec(VehicleKind::Locomotive), &wagon = GetVehicleSpec(VehicleKind::GrainWagon);
			auto row = [&](const std::string &name, const std::string &value, int size = 15) {
				this->Text(x, y, name, size, INK_DIM);
				this->Text(x + width, y, value, size, INK, wi::font::WIFALIGN_RIGHT);
				y += size + 7;
			};
			row(engine.name, FormatMoney(engine.price));
			row(Format("%u x ", n) + wagon.name, FormatMoney(wagon.price * n));
			row("Carries", CargoText(wagon.cargo, n * wagon.capacity));
			row("Running costs each minute", FormatMoney(rules::TRAIN_UPKEEP));
			row("Total", FormatMoney(TrainPrice(n)), 18);
			y += 6;
			if (this->Button({x, y, 160, 34}, "Buy train", true)) {
				const CommandResult result = this->world->Execute(BuyTrain{id, n});
				this->Report(result, "Train bought for");
				if (result.Succeeded()) {
					this->ClearSelection();
					this->selected_train = result.id;
					return;
				}
			}
			y += 44;
		}
	}
	if (this->IconButton({x, y, 82, 36}, Icon::Demolish, "Demolish")) this->Report(this->world->Execute(DemolishFacility{id}), f.name + " removed for");
	y += 48;
}

void Game::FacilityToolPanel(double x, double &y, double width)
{
	const bool station = this->tool == Tool::Station;
	this->Text(x, y, station ? "New station" : "New depot", 21, INK);
	y += 34;
	if (!this->facility_shown) {
		this->Paragraph(x, y, width, station ? "Point at a track. The platform comes on the side of the mouse, and the orange ring shows which farm or mill it serves." : "Point at a track. Trains are bought and sold in the depot.", 16, INK_DIM);
		y += 8;
		return;
	}
	const FacilityPlan &p = this->facility_plan;
	this->Text(x, y, p.facility.name, 17, INK);
	this->Text(x + width, y, FormatMoney(p.total), 17, INK, wi::font::WIFALIGN_RIGHT);
	y += 28;
	if (!p.error.empty()) {
		this->Paragraph(x, y, width, p.error, 15, INK_BAD);
		this->Paragraph(x, y, width, p.fix, 15, INK);
	} else {
		this->Paragraph(x, y, width, p.serves, 15, INK_DIM);
		if (p.level.has_value()) this->Paragraph(x, y, width, Format("The track climbs %.1f%% here. It is levelled to %.1f%% for you, which moves %.0f m3 of earth. That is in the price.", p.level->before * 100, p.level->after * 100, p.level->volume), 15, INK);
		this->Paragraph(x, y, width, "Click to build.", 16, INK_GOOD);
	}
	y += 6;
}

void Game::SignalToolPanel(double x, double &y, double width)
{
	/* With the usual ones first, as in the signal window of OpenTTD. */
	static constexpr struct { SignalType type; const char *help; } TYPES[] = {
		{SignalType::PathOneWay, "Green when a free path is kept for the train. Trains cannot pass it from behind."},
		{SignalType::Path, "Green when a free path is kept for the train. Trains may pass it from behind."},
		{SignalType::Block, "Green when the whole track up to the next signals is empty."},
		{SignalType::Entry, "A block signal that also waits until one of the exit signals behind it is green."},
		{SignalType::Exit, "A block signal that tells the entry signal before it whether there is room."},
		{SignalType::Combo, "An entry and an exit signal in one."},
	};
	this->Text(x, y, "Signals", 21, INK);
	y += 34;
	const char *help = "";
	int n = 0;
	for (const auto &t : TYPES) {
		const bool active = this->signal_draft.type == t.type;
		if (active) help = t.help;
		if (this->Button({x + (n % 2) * (width / 2 + 3), y, width / 2 - 3, 30}, SignalTypeName(t.type), active)) this->signal_draft.type = t.type;
		if (++n % 2 == 0) y += 36;
	}
	y += 4;
	this->Paragraph(x, y, width, help, 15, INK_DIM);
	y += 4;
	if (this->Button({x, y, width / 2 - 3, 30}, "Both directions", this->signal_both)) this->signal_both = !this->signal_both;
	if (this->Button({x + width / 2 + 3, y, width / 2 - 3, 30}, "Fill the track", this->signal_repeat)) this->signal_repeat = !this->signal_repeat;
	y += 40;
	if (this->signal_repeat) {
		if (this->NumberField(x, y, width, "Space between", this->signal_spacing, 25, "%.0f m")) this->signal_spacing = std::clamp(this->signal_spacing, 25.0, 2000.0);
		y += 36;
	}
	if (!this->signal_shown) {
		this->Paragraph(x, y, width, "Point at a track. The signal is for trains that have the mouse on their right. A right click removes a signal. Blue lines show the track that is kept free for each train.", 15, INK_DIM);
	} else if (!this->signal_error.empty()) {
		this->Paragraph(x, y, width, this->signal_error, 15, INK_BAD);
	} else {
		this->Paragraph(x, y, width, "Click to build, for " + FormatMoney(this->world->Mode() == GameMode::Creative ? 0 : rules::SIGNAL_PRICE) + " each.", 16, INK_GOOD);
	}
	y += 6;
}

/** Names over stations and businesses. */
void Game::WorldLabels()
{
	/* From far above there is only room for some of the names. */
	const bool high = this->eye.y > 900;
	const double range = high ? this->eye.y * 2.5 : 1500;
	std::vector<Rect> taken;
	auto label = [&](Vec3 at, const std::string &name, const std::string &full_detail) {
		const std::string detail = high ? "" : full_detail;
		const std::optional<Vec2> s = this->ToScreen(at);
		if (!s.has_value() || Distance(at, this->eye) > range) return;
		wi::font::Params p;
		p.size = 15;
		const double w = std::max(wi::font::TextWidth(name, p), wi::font::TextWidth(detail, p)) + 18, h = detail.empty() ? 24 : 42;
		for (const Rect &r : this->panels) {
			if (s->x + w / 2 > r.x && s->x - w / 2 < r.x + r.w && s->z > r.y && s->z - h < r.y + r.h) return;
		}
		const Rect box{s->x - w / 2, s->z - h, w, h};
		if (box.x + w < 0 || box.y + h < 0 || box.x > this->GetLogicalWidth() || box.y > this->GetLogicalHeight()) return;
		for (const Rect &r : taken) {
			if (high && box.x < r.x + r.w + 8 && r.x < box.x + w + 8 && box.y < r.y + r.h + 4 && r.y < box.y + h + 4) return;
		}
		taken.push_back(box);
		this->rects.push_back({box, wi::Color(18, 24, 26, 170), 5});
		this->Text(s->x, s->z - h + 12, name, 15, INK, wi::font::WIFALIGN_CENTER);
		if (!detail.empty()) this->Text(s->x, s->z - 12, detail, 14, INK_DIM, wi::font::WIFALIGN_CENTER);
	};
	for (const auto &[id, f] : this->world->Facilities()) {
		label({f.pos.x, f.height + 11, f.pos.z}, f.kind == FacilityKind::Depot ? f.name : f.name + " Station", f.kind == FacilityKind::Depot ? "" : Format("%u waiting", f.Waiting()));
	}
	std::vector<Industry> industries = this->world->Industries();
	std::stable_partition(industries.begin(), industries.end(), [](const Industry &i) { return i.kind == IndustryKind::Mill; });
	for (const Industry &i : industries) {
		const Building &b = this->world->Buildings()[i.building];
		if (Distance(b.pos, this->eye.Flat()) > range) continue;
		label({b.pos.x, this->world->Ground().PeekHeightAt(b.pos) + b.height + 9, b.pos.z}, i.kind == IndustryKind::Farm ? IndustryName(*this->world, i) : b.name, i.IsSupplier() ? CargoText(i.outputs[0].cargo, i.outputs[0].amount) : CargoText(i.inputs[0].cargo, i.inputs[0].amount));
	}
}

void Game::LeftPanel()
{
	if (this->side_panel == SidePanel::None) return;
	const double x = 14, top = 74, w = 440, left = x + 16, right = x + w - 16;
	double y = top + 12;
	const size_t background = this->rects.size();
	this->Panel({x, top, w, 0});
	const size_t panel = this->next_panels.size() - 1;
	auto row = [&](const std::string &name, Money value, int size = 16) {
		this->Text(left, y, name, size, INK_DIM);
		this->Text(right, y, FormatMoney(value), size, value < 0 ? INK_BAD : INK, wi::font::WIFALIGN_RIGHT);
		y += size + 8;
	};
	if (this->side_panel == SidePanel::Ledger) {
		const Company &c = this->world->GetCompany(FIRST_COMPANY);
		this->Text(left, y, c.name, 21, INK);
		y += 34;
		row("Start", World::START_MONEY);
		row("Construction", c.Total(LedgerKind::Construction));
		row("Trains bought and sold", c.Total(LedgerKind::Vehicles));
		row("Running costs", c.Total(LedgerKind::RunningCosts));
		row("Maintenance", c.Total(LedgerKind::Maintenance));
		row("Income from cargo", c.Total(LedgerKind::CargoIncome));
		row("Balance", c.money, 19);
		y += 8;
		this->Text(left, y, std::string("Deliveries"), 17, INK);
		y += 27;
		if (c.deliveries.empty()) this->Paragraph(left, y, w - 32, "Nothing has been delivered yet.", 15, INK_DIM);
		for (size_t i = 0; i < std::min<size_t>(8, c.deliveries.size()); i++) {
			const Delivery &d = c.deliveries[c.deliveries.size() - 1 - i];
			const uint64_t at = d.tick / TICKS_PER_SECOND;
			this->Text(left, y, Format("%02d:%02d   %s, %u m in %.0f s", static_cast<int>(at / 60), static_cast<int>(at % 60), CargoText(d.cargo, d.amount).c_str(), d.metres, static_cast<double>(d.periods * scale::CARGO_AGING_TICKS) / TICKS_PER_SECOND), 15, INK_DIM);
			this->Text(right, y, FormatMoney(d.income), 15, INK_GOOD, wi::font::WIFALIGN_RIGHT);
			y += 22;
		}
	} else if (this->side_panel == SidePanel::News) {
		this->Text(left, y, "River Bend News", 21, INK);
		y += 34;
		if (this->world->News().empty()) this->Paragraph(left, y, w - 32, "Nothing has happened yet.", 15, INK_DIM);
		for (size_t i = 0; i < std::min<size_t>(10, this->world->News().size()); i++) {
			const NewsItem &n = this->world->News()[this->world->News().size() - 1 - i];
			const uint64_t at = n.tick / TICKS_PER_SECOND;
			this->Text(left, y, Format("%02d:%02d", static_cast<int>(at / 60), static_cast<int>(at % 60)), 15, INK_DIM);
			this->Paragraph(left + 58, y, w - 90, NewsText(*this->world, n), 15, INK);
			y += 4;
		}
	} else if (this->side_panel == SidePanel::Help) {
		this->Text(left, y, "Help", 21, INK);
		y += 34;
		static const char *const LINES[][2] = {
			{"Right button", "Turn the view"}, {"Middle button, W A S D", "Move"}, {"Wheel", "Zoom to the mouse"}, {"N", "View from above"}, {"L", "Evening light"}, {"F", "Follow the train"},
			{"Shift and wheel, Q and E", "Height of a handle, or size of a brush"}, {"Ctrl and click", "Add a handle to a track"}, {"Alt", "Do not snap"}, {"Enter", "Finish drawing, then build"},
			{"G", "Signals. Right click removes one"}, {"Ctrl Z, Ctrl Y", "Undo, redo"}, {"F2, F3", "Hide the panels, show frame times"},
		};
		for (const auto &[keys, what] : LINES) {
			this->Text(left, y, keys, 15, INK);
			this->Text(left + 178, y, what, 15, INK_DIM);
			y += 23;
		}
	} else {
		this->Text(left, y, "New game", 21, INK);
		y += 34;
		this->Paragraph(left, y, w - 32, "This replaces the current game. Save it first if you want to keep it.", 15, INK_DIM);
		this->Paragraph(left, y, w - 32, "Company: start with £3,000,000 and earn the rest.\nCreative: build without money, with a free test train.", 15, INK_DIM);
		y += 6;
		auto choose = [&](const char *name, int &value) {
			this->Text(left, y + 7, name, 16, INK_DIM);
			for (size_t i = 0; i < MAP_SIZES.size(); i++) {
				if (this->Button({left + 118 + i * 58.0, y, 54, 32}, Format("%d", MAP_SIZES[i]), value == MAP_SIZES[i])) value = MAP_SIZES[i];
				this->buttons.back().label = Format("%s %d", name, MAP_SIZES[i]);
			}
			y += 38;
		};
		choose("Width in km", this->new_size.width);
		choose("Height in km", this->new_size.height);
		this->Text(left, y + 7, "Land", 16, INK_DIM);
		this->Text(left + 118, y + 7, Format("number %u", this->new_seed), 16, INK);
		if (this->Button({left + 292, y, 112, 32}, "Other land")) this->new_seed = std::random_device()() % 1000000;
		y += 46;
		for (GameMode mode : {GameMode::Company, GameMode::Creative}) {
			const bool company = mode == GameMode::Company;
			if (!this->Button({left + (company ? 0 : 172), y, 164, 34}, company ? "Start company" : "Start creative")) continue;
			this->side_panel = SidePanel::None;
			this->SetWorld(std::make_unique<World>(this->new_seed, mode, this->new_size));
			this->Say(company ? "A new company starts." : "Creative mode: nothing costs money.");
			return;
		}
		y += 40;
	}
	y += 10;
	this->rects[background].rect.h = y - top;
	this->next_panels[panel].h = y - top;
}

void Game::UpdatePanels()
{
	this->rects.clear();
	this->texts.clear();
	this->pictures.clear();
	this->tip.clear();
	this->buttons.clear();
	this->next_panels.clear();
	if (this->hide_ui) {
		this->panels.clear();
		return;
	}
	const double width = this->GetLogicalWidth(), height = this->GetLogicalHeight();

	this->WorldLabels();

	/* Status along the top. */
	const double status_width = 748;
	this->Panel({14, 12, status_width, 52});
	this->Text(30, 27, this->world->Mode() == GameMode::Creative ? std::string("Creative") : FormatMoney(this->world->Balance()), 20, this->world->Balance() < 0 ? INK_BAD : INK);
	const uint64_t seconds = this->world->TickCount() / TICKS_PER_SECOND;
	this->Text(178, 30, Format("%02d:%02d", static_cast<int>(seconds / 60), static_cast<int>(seconds % 60)), 16, INK_DIM);
	if (this->IconButton({240, 18, 44, 40}, this->paused ? Icon::Play : Icon::Pause, this->paused ? "Let time run" : "Pause", this->paused, true, "Space")) this->paused = !this->paused;
	static const int SPEEDS[] = {1, 2, 4, 8};
	for (int i = 0; i < 4; i++) {
		if (this->Button({290 + i * 42.0, 18, 38, 40}, Format("%dx", SPEEDS[i]), !this->paused && this->speed == SPEEDS[i])) {
			this->speed = SPEEDS[i];
			this->paused = false;
		}
	}
	if (this->IconButton({470, 18, 44, 40}, Icon::Save, "Save", false, true, "F5")) this->Save();
	if (this->IconButton({518, 18, 44, 40}, Icon::Load, "Load", false, true, "F9")) this->Load_();
	auto toggle = [&](double x, Icon icon, const char *label, SidePanel panel, const char *key = "") {
		if (this->IconButton({x, 18, 44, 40}, icon, label, this->side_panel == panel, true, key)) this->side_panel = this->side_panel == panel ? SidePanel::None : panel;
	};
	toggle(574, Icon::Ledger, "Ledger", SidePanel::Ledger);
	toggle(620, Icon::News, "News", SidePanel::News);
	toggle(666, Icon::NewGame, "New game", SidePanel::NewGame);
	toggle(712, Icon::Help, "Help", SidePanel::Help, "H");
	this->LeftPanel();

	/* Tools along the lower edge. */
	constexpr double SIZE = 56;
	const bool creative = this->world->Mode() == GameMode::Creative;
	const double bar = static_cast<double>(Tool::Count) * SIZE + 16 + (creative ? 3 : 2) * SIZE + 8;
	double bx = (width - bar) / 2;
	this->Panel({bx, height - 74, bar, 62});
	bx += 8;
	for (Tool t : {Tool::Select, Tool::Track, Tool::Station, Tool::Depot, Tool::Signal, Tool::Raise, Tool::Lower, Tool::Smooth, Tool::Flatten, Tool::Slope, Tool::Demolish}) {
		const int i = static_cast<int>(t);
		if (this->IconButton({bx + 2, height - 69, SIZE - 4, 52}, static_cast<Icon>(i), ToolName(t), this->tool == t, true, t == Tool::Signal ? std::string("G") : Format("%d", (i + 1) % 10), true)) {
			this->tool = t;
			this->slope_start.reset();
		}
		bx += SIZE;
	}
	bx += 16;
	if (this->IconButton({bx + 2, height - 69, SIZE - 4, 52}, Icon::Undo, "Undo", false, this->world->CanUndo(), "Ctrl Z")) {
		if (!this->world->Undo()) this->Say("A train is in the way of this.", true);
	}
	if (this->IconButton({bx + SIZE + 2, height - 69, SIZE - 4, 52}, Icon::Redo, "Redo", false, this->world->CanRedo(), "Ctrl Y")) this->world->Redo();
	if (creative && this->IconButton({bx + 2 * SIZE + 2, height - 69, SIZE - 4, 52}, Icon::TestTrain, "Test train", false, !this->world->Sections().empty(), "T")) this->PlaceTestTrain();

	/* What is selected, at the right. */
	const double w = 372, x = width - w - 14;
	if (this->tool == Tool::Track) {
		this->TrackPanel();
	} else {
		const size_t background = this->rects.size();
		const double top = 66;
		double y = top + 12;
		this->Panel({x, top, w, 0});
		bool any = false;
		if (this->tool >= Tool::Raise && this->tool <= Tool::Slope) {
			static const char *const HELP[] = {"Hold the left button to raise the ground.", "Hold the left button to lower the ground.", "Hold the left button to smooth the ground.", "The ground becomes as high as where you start.", "Click the start and the end of an even slope."};
			this->Text(x + 16, y, ToolName(this->tool), 21, INK);
			y += 32;
			this->Text(x + 16, y, HELP[static_cast<int>(this->tool) - static_cast<int>(Tool::Raise)], 15, INK_DIM, wi::font::WIFALIGN_LEFT, w - 32);
			y += 28;
			if (this->NumberField(x + 16, y, w - 32, "Brush size", this->brush_radius, 2, "%.0f m")) this->brush_radius = std::clamp(this->brush_radius, 3.0, 150.0);
			y += 34;
			if (this->tool != Tool::Slope) {
				double percent = this->brush_strength * 100;
				if (this->NumberField(x + 16, y, w - 32, "Strength", percent, 10, "%.0f%%")) this->brush_strength = std::clamp(percent / 100, 0.05, 1.0);
				y += 34;
			}
			if (this->cursor.has_value()) {
				this->Text(x + 16, y, Format("Ground here: %.1f m", this->world->Ground().HeightAt(this->cursor->Flat())), 15, INK_DIM);
				y += 24;
			}
			any = true;
		}
		if (this->tool == Tool::Station || this->tool == Tool::Depot) {
			this->FacilityToolPanel(x + 16, y, w - 32);
			any = true;
		} else if (this->tool == Tool::Signal) {
			this->SignalToolPanel(x + 16, y, w - 32);
			any = true;
		} else if (this->tool == Tool::Select && this->world->Facilities().contains(this->selected_facility)) {
			this->FacilityPanel(this->selected_facility, x + 16, y, w - 32);
			any = true;
		}
		if (const TrackSection *s = this->world->GetSection(this->selected_section); s != nullptr && this->tool == Tool::Select) {
			const Alignment &a = s->alignment;
			const double radius = a.TightestRadius();
			this->Text(x + 16, y, Format("Track %u", this->selected_section), 21, INK);
			y += 32;
			this->Text(x + 16, y, Format("%.0f m long, steepest grade %.1f%%", a.Length(), a.SteepestGrade() * 100), 15, INK_DIM);
			y += 21;
			this->Text(x + 16, y, std::isinf(radius) ? std::string("Straight") : Format("Tightest radius %.0f m, good for %.0f km/h", radius, CurveSpeed(1 / radius) * 3.6), 15, INK_DIM);
			y += 30;
			if (this->IconButton({x + 16, y, 82, 36}, Icon::Demolish, "Demolish track")) this->Report(this->world->Execute(DemolishTrack{this->selected_section}), "Track removed for");
			y += 50;
			any = true;
		}
		if (this->tool == Tool::Select && this->world->GetTrain(this->selected_train) != nullptr) {
			this->TrainPanel(this->selected_train, x + 16, y, w - 32);
			any = true;
		}
		if (!any) {
			/* Nothing is selected, so leave the view free. */
			this->rects.resize(background);
			this->next_panels.pop_back();
		} else {
			this->rects[background].rect.h = y - top;
			this->next_panels.back().h = y - top;
		}
	}

	if (this->news_time > 0) {
		wi::font::Params p;
		p.size = 18;
		const std::string text = NewsText(*this->world, this->latest_news);
		const double tw = std::max(300.0, static_cast<double>(wi::font::TextWidth(text, p))) + 48;
		this->rects.push_back({{(width - tw) / 2, 66, tw, 62}, wi::Color(232, 224, 204, 240), 4});
		this->Text(width / 2, 81, "RIVER BEND NEWS", 13, wi::Color(120, 60, 30, 255), wi::font::WIFALIGN_CENTER);
		this->Text(width / 2, 106, text, 18, wi::Color(30, 28, 24, 255), wi::font::WIFALIGN_CENTER);
	}
	if (this->message_time > 0) {
		wi::font::Params p;
		p.size = 17;
		const double tw = wi::font::TextWidth(this->message, p) + 36;
		this->rects.push_back({{(width - tw) / 2, height - 156, tw, 36}, PANEL, 8});
		this->Text(width / 2, height - 138, this->message, 17, this->message_bad ? INK_BAD : INK, wi::font::WIFALIGN_CENTER);
	}
	if (this->show_performance) {
		this->Text(16, 74, Format("%.1f ms, %.0f fps, %.0f x %.0f", this->frame_ms, 1000 / this->frame_ms, static_cast<double>(this->GetPhysicalWidth()), static_cast<double>(this->GetPhysicalHeight())), 15, INK);
	}
	this->ShowTip();
	this->panels = this->next_panels;
}

void Game::Compose(wi::graphics::CommandList cmd) const
{
	RenderPath3D::Compose(cmd);
	auto draw_rect = [cmd](const DrawRect &r) {
		wi::image::Params p(static_cast<float>(r.rect.x), static_cast<float>(r.rect.y), static_cast<float>(r.rect.w), static_cast<float>(r.rect.h), r.colour);
		p.blendFlag = wi::enums::BLENDMODE_ALPHA;
		p.enableCornerRounding();
		for (auto &corner : p.corners_rounding) corner = {static_cast<float>(r.rounding), 8};
		wi::image::Draw(nullptr, p, cmd);
	};
	auto draw_text = [cmd](const DrawText &t) {
		wi::font::Params p;
		p.position = XMFLOAT3(static_cast<float>(t.x), static_cast<float>(t.y), 0);
		p.size = t.size;
		p.color = t.colour;
		p.h_align = t.align;
		p.v_align = t.align == wi::font::WIFALIGN_CENTER ? wi::font::WIFALIGN_CENTER : wi::font::WIFALIGN_TOP;
		p.h_wrap = static_cast<float>(t.wrap);
		wi::font::Draw(t.text, p, cmd);
	};
	for (const DrawRect &r : this->rects) draw_rect(r);
	for (const DrawPicture &i : this->pictures) {
		wi::image::Params p(static_cast<float>(i.rect.x), static_cast<float>(i.rect.y), static_cast<float>(i.rect.w), static_cast<float>(i.rect.h), wi::Color(255, 255, 255, static_cast<uint8_t>(255 * i.opacity)));
		p.blendFlag = wi::enums::BLENDMODE_ALPHA;
		wi::image::Draw(i.texture, p, cmd);
	}
	for (const DrawText &t : this->texts) draw_text(t);
	if (!this->tip.empty()) {
		const Rect &r = this->tip_button;
		draw_rect({r, wi::Color(232, 224, 204, 245), 5});
		draw_text({r.x + r.w / 2, r.y + r.h / 2, this->tip, 15, wi::Color(30, 28, 24, 255), wi::font::WIFALIGN_CENTER, -1});
	}
	if (this->show_performance) wi::profiler::DrawData(*this, 16, 96, cmd);
}

} // namespace rf
