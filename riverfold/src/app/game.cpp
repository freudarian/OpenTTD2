/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file game.cpp Implementation of the camera, tools and panels. */

#include "game.h"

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
	static const char *const names[] = {"Select", "Track", "Raise", "Lower", "Smooth", "Flatten", "Slope", "Demolish"};
	return names[static_cast<size_t>(tool)];
}

Game::Game(std::filesystem::path save_folder) : world(std::make_unique<World>(1)), save_path(std::move(save_folder) / "riverbend.rvf")
{
}

void Game::Load()
{
	this->scenery.Create(*this->world);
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
	wi::renderer::SetScreenSpaceShadowsEnabled(true);
	this->Say("Welcome to the River Bend. Press 2 to draw a track.");
}

void Game::ResizeLayout()
{
	RenderPath3D::ResizeLayout();
	this->camera->CreatePerspective(this->GetLogicalWidth(), this->GetLogicalHeight(), 0.4f, 16000.0f, XM_PI / 4.2f);
}

void Game::SetWorld(std::unique_ptr<World> next)
{
	this->world = std::move(next);
	this->ClearDraft();
	this->alternatives.clear();
	this->alternative_costs.clear();
	this->selected_section = INVALID_ID;
	this->follow = FollowMode::Free;
	this->tick_time = 0;
	this->paused = true;
	if (this->world->GetTrain().has_value()) this->last_position = this->world->GetTrain()->position;
	this->scenery.Create(*this->world);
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
		this->Say(result.cost > 0 ? success + " " + FormatMoney(result.cost) + "." : success);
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
	auto surface = [this](Vec3 p) { return std::max(this->world->Ground().HeightAt(p.Flat()), World::WATER_LEVEL); };
	double t = 0;
	double step = 0.5;
	for (int i = 0; i < 4000 && t < 6000; i++) {
		const Vec3 p = origin + direction * t;
		const double above = p.y - surface(p);
		if (above <= 0 && Terrain::Contains(p.Flat())) {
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
		step = std::clamp(above * 0.4, 0.25, 40.0);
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

NodeID Game::FindOpenNode(Vec3 pos) const
{
	NodeID best = INVALID_ID;
	double nearest = SNAP_DISTANCE;
	for (const auto &[id, node] : this->world->Nodes()) {
		const double d = Distance(node.pos, pos.Flat());
		if (d < nearest && node.sections.size() == 1) {
			nearest = d;
			best = id;
		}
	}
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
	auto snap = [&](NodeID node) {
		const auto open = this->world->OpenEnd(node);
		if (!open.has_value()) return;
		const Vec2 out = FromHeading(open->heading);
		const double along = std::max(20.0, Dot(d.points[handle].pos - open->pos.Flat(), out));
		d.points[handle].pos = open->pos.Flat() + out * along;
	};
	if (handle == 1 && d.start_node != INVALID_ID) snap(d.start_node);
	if (handle + 2 == d.points.size() && d.end_node != INVALID_ID) snap(d.end_node);
}

TrackDraft Game::DraftWithCursor() const
{
	TrackDraft d = this->draft;
	if (!this->placing || !this->cursor.has_value() || this->mouse_on_ui || d.points.empty()) return d;
	const bool snapping = !this->input.IsHeld(wi::input::KEYBOARD_BUTTON_ALT);
	const NodeID node = snapping ? this->FindOpenNode(*this->cursor) : INVALID_ID;
	if (node != INVALID_ID && node != d.start_node) {
		/* Arrive straight, with an extra handle in front of the existing track. */
		const TrackPose open = *this->world->OpenEnd(node);
		const double lead = std::min(120.0, Distance(d.points.back().pos, open.pos.Flat()) * 0.4);
		d.points.push_back({open.pos.Flat() + FromHeading(open.heading) * lead, open.pos.y + open.grade * lead});
		d.points.push_back({open.pos.Flat(), open.pos.y});
		d.end_node = node;
		return d;
	}
	d.points.push_back({this->cursor->Flat(), this->DefaultHeight(this->cursor->Flat())});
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
	if (result.Succeeded()) this->last_position = this->world->GetTrain()->position;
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
			this->Say("Remove the train first.", true);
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
		if (!in.IsPressed('1' + i)) continue;
		this->tool = static_cast<Tool>(i);
		this->slope_start.reset();
	}
	if (in.IsPressed(wi::input::KEYBOARD_BUTTON_SPACE)) this->paused = !this->paused;
	if (in.IsPressed('T')) this->PlaceTestTrain();
	if (in.IsPressed('F')) {
		if (!this->world->GetTrain().has_value()) {
			this->Say("There is no train to follow yet.", true);
		} else {
			this->follow = static_cast<FollowMode>((static_cast<int>(this->follow) + 1) % 3);
			this->trackside_at = -1;
			if (this->follow == FollowMode::Ride) {
				this->view.distance = std::min(this->view.distance, 75.0);
				this->view.pitch = 0.22;
			}
		}
	}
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

Train Game::ShownTrain() const
{
	Train t = *this->world->GetTrain();
	const double part = std::clamp(this->tick_time * TICKS_PER_SECOND, 0.0, 1.0);
	/* An extended route can shift all distances. Do not slide the train over such a jump. */
	if (std::abs(t.position - this->last_position) < 5) t.position = this->last_position + (t.position - this->last_position) * part;
	return t;
}

void Game::UpdateSimulation(float dt)
{
	if (this->paused) {
		this->tick_time = 0;
		if (this->world->GetTrain().has_value()) this->last_position = this->world->GetTrain()->position;
		return;
	}
	this->tick_time += std::min(dt, 0.1f) * this->speed;
	constexpr double STEP = 1.0 / TICKS_PER_SECOND;
	while (this->tick_time >= STEP) {
		this->tick_time -= STEP;
		if (this->world->GetTrain().has_value()) this->last_position = this->world->GetTrain()->position;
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
		this->view.target.x = std::clamp(this->view.target.x + move.x, 0.0, Terrain::SIZE);
		this->view.target.z = std::clamp(this->view.target.z + move.z, 0.0, Terrain::SIZE);
	}
	if (in.wheel != 0 && !shift && !this->mouse_on_ui) {
		const double before = this->view.distance;
		this->view.distance = std::clamp(before * std::pow(0.86, in.wheel), 6.0, 2600.0);
		if (this->cursor.has_value() && this->follow == FollowMode::Free && this->view.distance < before) {
			/* Zoom towards the cursor. */
			const Vec2 to = this->cursor->Flat() - this->view.target.Flat();
			const Vec2 shifted = this->view.target.Flat() + to * (1 - this->view.distance / before);
			this->view.target.x = shifted.x;
			this->view.target.z = shifted.z;
		}
	}

	if (!this->world->GetTrain().has_value()) this->follow = FollowMode::Free;
	Vec3 look;
	if (this->follow == FollowMode::Trackside) {
		const Train train = this->ShownTrain();
		const double nose = train.direction > 0 ? train.position : train.position - train.Length();
		/* Stand beside the track ahead of the train, and move on when it has passed. */
		const double passed = (nose - this->trackside_at) * train.direction;
		if (this->trackside_at < 0 || passed > train.Length() + 40 || passed < -160) {
			this->trackside_at = std::clamp(nose + train.direction * 85.0, 12.0, train.RouteLength() - 12);
		}
		const TrackPose at = RoutePose(*this->world, train, this->trackside_at);
		const Frame f = Frame::OnTrack(at);
		this->eye = f.At(5.6, 0, 0);
		this->eye.y = std::max(this->world->Ground().HeightAt(this->eye.Flat()) + 1.7, at.pos.y + 0.9);
		const double subject = std::clamp(this->trackside_at - train.direction * 3.0, train.position - train.Length() + 3, train.position - 3);
		look = RoutePose(*this->world, train, subject).pos + Vec3{0, 1.8, 0};
		this->shown_view = this->view;
	} else {
		if (this->follow == FollowMode::Ride) {
			const Train train = this->ShownTrain();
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
			if (gone == 0) this->draft.start_node = INVALID_ID;
			if (gone + 1 == points.size()) this->draft.end_node = INVALID_ID;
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
			/* The first handle, on an open track end if one is close. */
			const NodeID node = snapping ? this->FindOpenNode(*this->cursor) : INVALID_ID;
			if (node != INVALID_ID) {
				const TrackPose open = *this->world->OpenEnd(node);
				points.push_back({open.pos.Flat(), open.pos.y});
				this->draft.start_node = node;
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
				if (next.end_node != INVALID_ID) this->placing = false;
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
		if (Terrain::Contains(pos)) {
			points[i].pos = pos;
			for (bool end : {false, true}) {
				if (i != (end ? points.size() - 1 : 0)) continue;
				NodeID &node = end ? this->draft.end_node : this->draft.start_node;
				node = snapping ? this->FindOpenNode({pos.x, 0, pos.z}) : INVALID_ID;
				if (node == INVALID_ID) continue;
				const TrackPose open = *this->world->OpenEnd(node);
				points[i].pos = open.pos.Flat();
				points[i].height = open.pos.y;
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

	if (this->tool == Tool::Track) {
		this->UpdateTrackTool();
	} else if (this->tool == Tool::Select || this->tool == Tool::Demolish) {
		if (this->left_pressed && !this->mouse_on_ui && this->cursor.has_value()) {
			const SectionID section = this->FindSection(*this->cursor);
			if (this->tool == Tool::Select) {
				this->selected_section = section;
			} else {
				this->Report(this->world->Execute(DemolishTrack{section}), "Track removed for");
			}
		}
		if (in.IsPressed(wi::input::KEYBOARD_BUTTON_ESCAPE)) {
			this->tool = Tool::Select;
			this->selected_section = INVALID_ID;
		}
	} else {
		this->UpdateBrush(dt);
		if (in.IsPressed(wi::input::KEYBOARD_BUTTON_ESCAPE)) this->tool = Tool::Select;
	}
}

void Game::UpdatePlan()
{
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
	if (this->plan_shown && next.points == this->last_planned.points && next.mode == this->last_planned.mode && next.start_node == this->last_planned.start_node && next.end_node == this->last_planned.end_node && state == this->last_planned_state) return;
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
	/* Open ends to snap to. */
	if (this->tool == Tool::Track) {
		for (const auto &[id, node] : this->world->Nodes()) {
			if (node.sections.size() != 1) continue;
			for (int i = 0; i < 24; i++) {
				const double a = 2 * PI * i / 24, b = 2 * PI * (i + 1) / 24;
				line({node.pos.x + 5 * std::cos(a), node.height + 0.3, node.pos.z + 5 * std::sin(a)}, {node.pos.x + 5 * std::cos(b), node.height + 0.3, node.pos.z + 5 * std::sin(b)}, {0.4f, 1, 0.6f, 1});
			}
		}
	}
	/* Edge of the brush, draped over the ground. */
	if (this->tool >= Tool::Raise && this->tool <= Tool::Slope && this->cursor.has_value() && !this->mouse_on_ui) {
		auto ring = [&](Vec2 centre, double radius, XMFLOAT4 colour) {
			Vec3 before{};
			for (int i = 0; i <= 64; i++) {
				const Vec2 p = centre + FromHeading(2 * PI * i / 64) * radius;
				const Vec3 now{p.x, this->world->Ground().HeightAt(p) + 0.3, p.z};
				if (i > 0) line(before, now, colour);
				before = now;
			}
		};
		ring(this->cursor->Flat(), this->brush_radius, {1, 0.75f, 0.3f, 1});
		if (this->slope_start.has_value()) {
			ring(this->slope_start->Flat(), this->brush_radius, {1, 0.75f, 0.3f, 1});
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
	this->UpdateCamera(dt);
	this->UpdatePlan();
	this->scenery.Sync(*this->world);
	if (this->world->GetTrain().has_value()) {
		const Train shown = this->ShownTrain();
		this->scenery.ShowTrain(*this->world, &shown);
	} else {
		this->scenery.ShowTrain(*this->world, nullptr);
	}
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
		this->Text(left, y, "Click on the ground to place handles. The track bends smoothly past each of them.\n\nStart in a green ring to continue an existing track.", 16, INK_DIM, wi::font::WIFALIGN_LEFT, w - 32);
		y += 112;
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
		this->Text(right, y + 3, FormatMoney(this->plan.total), 18, this->plan.total > this->world->Balance() ? INK_BAD : INK, wi::font::WIFALIGN_RIGHT);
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

	static const char *const MODES[] = {"Auto", "Earth", "Viaduct", "Tunnel"};
	for (int i = 0; i < 4; i++) {
		if (this->Button({left + i * 86.0, y, 82, 28}, MODES[i], static_cast<int>(this->draft.mode) == i)) this->draft.mode = static_cast<StructureMode>(i);
	}
	y += 38;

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
	if (this->Button({left, y, 108, 34}, "Compare", false, complete && this->alternatives.size() < 4)) {
		/* Keep this version, and go on with a copy. */
		this->alternatives.push_back(this->draft);
		this->alternative_costs.push_back(this->plan.total);
		this->placing = false;
		this->Say("This version is kept. Change the copy, and compare the prices.");
	}
	if (this->Button({left + 114, y, 90, 34}, "Clear", false, !this->draft.points.empty())) this->ClearDraft();
	if (this->Button({left + 210, y, 130, 34}, "Build", complete && this->plan.CanBuild(), complete)) {
		this->placing = false;
		this->BuildDraft();
	}
	y += 46;
	this->rects[background].rect.h = y - top;
	this->next_panels.back().h = y - top;
}

void Game::TrainPanel(double x, double &y, double width)
{
	const Train &t = *this->world->GetTrain();
	this->Text(x, y, "Test train", 19, INK);
	this->Text(x + width, y + 2, Format("%.0f km/h", t.speed * 3.6), 17, INK, wi::font::WIFALIGN_RIGHT);
	y += 28;
	const double nose = t.direction > 0 ? t.position : t.position - t.Length();
	const TrackPose pose = RoutePose(*this->world, t, nose);
	std::string status;
	switch (t.status) {
		case TrainStatus::Running: status = Format("Running to the %s end of the line.", t.direction > 0 ? "far" : "near"); break;
		case TrainStatus::Braking: status = "Slowing down for a bend or the end of the line."; break;
		case TrainStatus::WaitingAtEnd: status = Format("At the end of the line. It returns in %.0f s.", std::ceil(t.wait_ticks / static_cast<double>(TICKS_PER_SECOND))); break;
		case TrainStatus::Stopped: status = t.running ? "Ready to go. Press Space." : "Stopped by you."; break;
	}
	this->Text(x, y, status, 15, INK_DIM, wi::font::WIFALIGN_LEFT, width);
	y += 24;
	this->Text(x, y, Format("Grade %.1f%%, bend %s", pose.grade * t.direction * 100, std::abs(pose.curvature) < 1e-5 ? "none" : Format("%.0f m", 1 / std::abs(pose.curvature)).c_str()), 15, INK_DIM);
	y += 28;
	if (this->Button({x, y, 100, 30}, t.running ? "Stop" : "Go")) this->Report(this->world->Execute(SetTrainRunning{!t.running}), "Done.");
	if (this->Button({x + 106, y, 100, 30}, "Follow")) this->input.pressed.insert('F');
	if (this->Button({x + 212, y, 100, 30}, "Remove")) (void)this->world->Execute(RemoveTrain{});
	y += 40;
}

void Game::UpdatePanels()
{
	this->rects.clear();
	this->texts.clear();
	this->buttons.clear();
	this->next_panels.clear();
	if (this->hide_ui) {
		this->panels.clear();
		return;
	}
	const double width = this->GetLogicalWidth(), height = this->GetLogicalHeight();

	/* Status along the top. */
	const double status_width = 620;
	this->Panel({14, 12, status_width, 44});
	this->Text(30, 23, FormatMoney(this->world->Balance()), 20, INK);
	const uint64_t seconds = this->world->TickCount() / TICKS_PER_SECOND;
	this->Text(178, 26, Format("%02d:%02d", static_cast<int>(seconds / 60), static_cast<int>(seconds % 60)), 16, INK_DIM);
	if (this->Button({240, 19, 84, 30}, this->paused ? "Paused" : "Pause", this->paused)) this->paused = !this->paused;
	static const int SPEEDS[] = {1, 2, 4, 8};
	for (int i = 0; i < 4; i++) {
		if (this->Button({330 + i * 42.0, 19, 38, 30}, Format("%dx", SPEEDS[i]), !this->paused && this->speed == SPEEDS[i])) {
			this->speed = SPEEDS[i];
			this->paused = false;
		}
	}
	if (this->Button({506, 19, 58, 30}, "Save")) this->Save();
	if (this->Button({568, 19, 58, 30}, "Load")) this->Load_();

	/* Tools along the lower edge. */
	constexpr double SIZE = 92;
	const double bar = static_cast<double>(Tool::Count) * SIZE + 16 + 3 * SIZE + 24;
	double bx = (width - bar) / 2;
	this->Panel({bx, height - 66, bar, 54});
	bx += 8;
	for (int i = 0; i < static_cast<int>(Tool::Count); i++, bx += SIZE) {
		const Tool t = static_cast<Tool>(i);
		if (this->Button({bx + 2, height - 60, SIZE - 4, 42}, ToolName(t), this->tool == t, true, Format("%d", i + 1))) {
			this->tool = t;
			this->slope_start.reset();
		}
	}
	bx += 16;
	if (this->Button({bx + 2, height - 60, SIZE - 4, 42}, "Undo", false, this->world->CanUndo())) {
		if (!this->world->Undo()) this->Say("Remove the train first.", true);
	}
	if (this->Button({bx + SIZE + 2, height - 60, SIZE - 4, 42}, "Redo", false, this->world->CanRedo())) this->world->Redo();
	if (this->Button({bx + 2 * SIZE + 2, height - 60, SIZE - 4, 42}, "Test train", false, !this->world->Sections().empty(), "T")) this->PlaceTestTrain();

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
		if (const TrackSection *s = this->world->GetSection(this->selected_section); s != nullptr && this->tool == Tool::Select) {
			const Alignment &a = s->alignment;
			const double radius = a.TightestRadius();
			this->Text(x + 16, y, Format("Track %u", this->selected_section), 21, INK);
			y += 32;
			this->Text(x + 16, y, Format("%.0f m long, steepest grade %.1f%%", a.Length(), a.SteepestGrade() * 100), 15, INK_DIM);
			y += 21;
			this->Text(x + 16, y, std::isinf(radius) ? std::string("Straight") : Format("Tightest radius %.0f m, good for %.0f km/h", radius, CurveSpeed(1 / radius) * 3.6), 15, INK_DIM);
			y += 30;
			if (this->Button({x + 16, y, 160, 30}, "Demolish track")) this->Report(this->world->Execute(DemolishTrack{this->selected_section}), "Track removed for");
			y += 44;
			any = true;
		}
		if (this->world->GetTrain().has_value()) {
			this->TrainPanel(x + 16, y, w - 32);
			any = true;
		}
		if (!any) {
			this->Text(x + 16, y, "The River Bend", 21, INK);
			y += 32;
			this->Text(x + 16, y, "Right mouse button: turn the view\nMiddle button or W A S D: move\nWheel: zoom to the cursor\nN: plan view, L: evening light\n\n2: draw a track\nShift and wheel, or Q and E: height\nCtrl and click: add a handle\nAlt: do not snap\nEnter: finish drawing, then build\nT: test train, F: follow it\nCtrl Z: undo, F5: save, F9: load", 15, INK_DIM);
			y += 238;
		}
		this->rects[background].rect.h = y - top;
		this->next_panels.back().h = y - top;
	}

	if (this->message_time > 0) {
		wi::font::Params p;
		p.size = 17;
		const double tw = wi::font::TextWidth(this->message, p) + 36;
		this->rects.push_back({{(width - tw) / 2, height - 112, tw, 36}, PANEL, 8});
		this->Text(width / 2, height - 94, this->message, 17, this->message_bad ? INK_BAD : INK, wi::font::WIFALIGN_CENTER);
	}
	if (this->show_performance) {
		this->Text(16, 66, Format("%.1f ms, %.0f fps, %.0f x %.0f", this->frame_ms, 1000 / this->frame_ms, static_cast<double>(this->GetPhysicalWidth()), static_cast<double>(this->GetPhysicalHeight())), 15, INK);
	}
	this->panels = this->next_panels;
}

void Game::Compose(wi::graphics::CommandList cmd) const
{
	RenderPath3D::Compose(cmd);
	for (const DrawRect &r : this->rects) {
		wi::image::Params p(static_cast<float>(r.rect.x), static_cast<float>(r.rect.y), static_cast<float>(r.rect.w), static_cast<float>(r.rect.h), r.colour);
		p.blendFlag = wi::enums::BLENDMODE_ALPHA;
		p.enableCornerRounding();
		for (auto &corner : p.corners_rounding) corner = {static_cast<float>(r.rounding), 8};
		wi::image::Draw(nullptr, p, cmd);
	}
	for (const DrawText &t : this->texts) {
		wi::font::Params p;
		p.position = XMFLOAT3(static_cast<float>(t.x), static_cast<float>(t.y), 0);
		p.size = t.size;
		p.color = t.colour;
		p.h_align = t.align;
		p.v_align = t.align == wi::font::WIFALIGN_CENTER ? wi::font::WIFALIGN_CENTER : wi::font::WIFALIGN_TOP;
		p.h_wrap = static_cast<float>(t.wrap);
		wi::font::Draw(t.text, p, cmd);
	}
	if (this->show_performance) wi::profiler::DrawData(*this, 16, 96, cmd);
}

} // namespace rf
