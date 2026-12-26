/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file game.h The playable game: camera, tools and panels around a World. */

#ifndef RIVERFOLD_APP_GAME_H
#define RIVERFOLD_APP_GAME_H

#include "sim/town_list.h"
#include "icons.h"
#include "net/client.h"
#include "sim/height_picture.h"
#include "scenery.h"
#include "sim/save.h"

#include <functional>
#include <future>
#include <map>
#include <set>
#include <string>

namespace rf {

/** Mouse and keyboard during one frame. The playthrough test makes these itself, so it uses the same controls as a player. */
struct Input {
	double x = 0, y = 0; ///< Cursor in canvas units.
	bool left = false, right = false, middle = false;
	double wheel = 0;
	std::set<int> held;    ///< Keys that are down, as wi::input::BUTTON.
	std::set<int> pressed; ///< Keys that went down in this frame.
	std::string typed;     ///< Text from the keyboard in this frame, for names.

	bool IsHeld(int key) const { return this->held.contains(key); }
	bool IsPressed(int key) const { return this->pressed.contains(key); }
};

enum class Tool { Select, Track, Station, Depot, Raise, Lower, Smooth, Flatten, Slope, Demolish, Signal, Road, BusStop, TruckStop, RoadDepot, Count, /* Not in the bar. */ Trees = Count, BuyLand, Sign, Headquarters, Industry, Town, House, TramTracks, Waypoint };

/** Remember a letter that Windows says was typed. */
void TypeLetter(wchar_t letter);

/** Panel at the left. */
enum class SidePanel { None, Ledger, News, NewGame, Help, Towns, Settings, Vehicles, Land, Online };

enum class FollowMode { Free, Ride, Trackside };

struct Camera {
	Vec3 target{1000, 14, 980};
	double yaw = 0.35;   ///< Direction of view, 0 is north, positive is east.
	double pitch = 0.55; ///< Down from the horizon.
	double distance = 520;
};

class Game : public wi::RenderPath3D {
public:
	/** @param new_map Start on a new map with towns, instead of in the River Bend. */
	Game(std::filesystem::path save_folder, MapSize size, bool new_map);

	void Load() override;
	void Update(float dt) override;
	void ResizeLayout() override;
	void Compose(wi::graphics::CommandList cmd) const override;

	/** Replaces the mouse and keyboard while it is set. Returns false when it is done. */
	std::function<bool(Input &, float)> script;

	/* For the playthrough test. */
	const World &GetWorld() const { return *this->world; }
	CompanyID Me() const { return this->me; }
	bool IsWatching() const { return this->watching; }
	bool IsWithOthers() const { return this->IsOnline(); }
	size_t CountPlayers() const { return this->server != nullptr ? this->server->Players().size() : this->client != nullptr ? this->client->Players().size() : 1; }
	bool HasChat(const std::string &text) const { return std::any_of(this->chat.begin(), this->chat.end(), [&text](const ChatLine &l) { return l.text.find(text) != std::string::npos; }); }
	const WorldView &GetScenery() const { return this->scenery; }
	const TrackDraft &GetDraft() const { return this->draft; }
	const TrackPlan &GetPlan() const { return this->plan; }
	const RoadPlan &GetRoadPlan() const { return this->road_plan; }
	bool HasSelection() const { return this->selected_section != INVALID_ID || this->selected_facility != INVALID_ID || this->selected_train != INVALID_ID || this->selected_town != INVALID_ID || this->selected_industry != NO_INDUSTRY || this->selected_road != INVALID_ID; }
	TownID GetSelectedTown() const { return this->selected_town; }
	const FacilityPlan &GetFacilityPlan() const { return this->facility_plan; }
	TrainID GetSelectedVehicle() const { return this->selected_train; }
	TrainID GetFollowed() const { return this->Followed(); }
	FacilityID GetSelectedFacility() const { return this->selected_facility; }
	Camera &GetCamera() { return this->view; }
	Tool GetTool() const { return this->tool; }
	bool IsPaused() const { return this->paused; }
	FollowMode GetFollowMode() const { return this->follow; }
	const std::string &GetMessage() const { return this->message; }
	std::optional<Vec2> ToScreen(Vec3 pos) const;
	/** Middle of the last drawn button with this label. */
	std::optional<Vec2> FindButton(const std::string &label) const;
	/** Largest distance in metres between the drawn wheels and the rails. */
	double WheelOffset() const { return this->scenery.LargestWheelOffset(*this->world); }
	WorldView &GetWorldView() { return this->scenery; }
	double GetFrameTime() const { return this->frame_ms; }
	const std::filesystem::path &GetSavePath() const { return this->save_path; }

private:
	struct Rect {
		double x, y, w, h;
		bool Contains(double px, double py) const { return px >= this->x && py >= this->y && px < this->x + this->w && py < this->y + this->h; }
	};
	struct DrawRect { Rect rect; wi::Color colour; double rounding; };
	struct DrawText { double x, y; std::string text; int size; wi::Color colour; wi::font::Alignment align; double wrap; };
	struct ButtonArea { std::string label; Rect rect; };

	World *world = nullptr;     ///< The one on the screen: ours, or that of a server.
	std::unique_ptr<World> own; ///< Not while this computer is a guest.
	CompanyID me = FIRST_COMPANY; ///< Company of the player. Somebody who watches sees the first one.
	bool watching = false;

	/* Playing together. */
	using Answer = std::function<void(const CommandResult &)>;
	std::unique_ptr<net::Listener> listener;
	std::unique_ptr<net::Server> server;
	std::unique_ptr<net::Client> client;
	std::map<uint32_t, Answer> answers; ///< Commands that the server has not done yet.
	struct ChatLine { std::string text; double age = 0; bool ours = false; };
	std::deque<ChatLine> chat;
	std::string player_name = "Player", game_name = "Riverfold", game_password, join_address = "localhost", company_password;
	std::filesystem::path player_path;
	bool open_to_network = false;
	double port = net::DEFAULT_PORT;
	bool chatting = false;
	bool IsOnline() const { return this->server != nullptr || (this->client != nullptr && this->client->GetWorld() != nullptr); }
	void Do(Command command, Answer answer);
	void Do(Command command, std::string success);
	void Do(Command command) { this->Do(std::move(command), Answer{}); }
	void ShowVehicle(const CommandResult &result);
	void ShowWorld(World *next, bool go_home);
	void WriteSign(uint32_t sign);
	bool CanUndo() const { return !this->IsOnline() && this->world->CanUndo(this->me); }
	bool CanRedo() const { return !this->IsOnline() && this->world->CanRedo(this->me); }
	bool Undo() { return !this->IsOnline() && this->world->Undo(this->me); }
	bool Redo() { return !this->IsOnline() && this->world->Redo(this->me); }
	void TogglePause();
	void HostGame();
	void JoinGame();
	void LeaveOnline();
	void UpdateOnline(float dt);
	void UpdateJoining(float dt);
	void HandleEvents(std::vector<net::Event> events);
	void AddChat(const std::string &text, bool ours = false);
	void LoadPlayer();
	void SavePlayer() const;
	void OnlinePanel(double x, double &y, double width);
	void ChatLines();
	WorldView scenery;
	std::filesystem::path save_path;

	Input input, last_input;
	bool left_pressed = false, right_clicked = false;
	bool point_held = false;
	double right_moved = 0;
	bool mouse_on_ui = false;
	std::vector<Rect> panels, next_panels;

	Camera view, shown_view;
	FollowMode follow = FollowMode::Free;
	std::optional<double> trackside_at; ///< Place on the route of the trackside camera.
	TrackPose trackside_pose;
	Vec3 eye;
	Daylight daylight = Daylight::Noon;

	bool paused = true;
	int speed = 1;
	double tick_time = 0;
	std::map<TrainID, std::vector<RoadVehiclePose>> last_poses; ///< The same for buses and trucks.
	std::map<TrainID, double> last_positions; ///< Train positions before the last step, for smooth movement.

	Tool tool = Tool::Select;
	TrackDraft draft;
	TrackPlan plan;
	bool plan_shown = false;
	bool placing = false;
	int selected = -1;
	bool dragging = false;
	double height_offset = 0;
	std::vector<TrackDraft> alternatives;
	std::vector<Money> alternative_costs;
	TrackDraft last_planned;
	uint64_t last_planned_state = 0;
	SectionID selected_section = INVALID_ID; ///< At most one of these is set.
	FacilityID selected_facility = INVALID_ID;
	TrainID selected_train = INVALID_ID;
	TownID selected_town = INVALID_ID;
	RoadID selected_road = INVALID_ID;
	static constexpr uint32_t NO_INDUSTRY = UINT32_MAX; ///< Industries are numbered from 0, unlike everything else.
	uint32_t selected_industry = NO_INDUSTRY;
	bool pointing = false;    ///< A click on a station adds it to the orders.
	int open_order = -1;      ///< Its details show.
	VehicleKind road_model = VehicleKind::RobinBus;
	RoadDraft road_draft;
	RoadDraft last_road;
	RoadPlan road_plan;
	uint64_t last_road_state = 0;
	bool road_shown = false;
	size_t town_page = 0;
	VehicleKind engine_model = VehicleKind::Locomotive;
	VehicleKind wagon_model = VehicleKind::GrainWagon;
	FacilityDraft facility_draft;
	FacilityPlan facility_plan;
	BuildSignals signal_draft;
	std::string signal_error;
	bool signal_shown = false;
	bool signal_both = false;     ///< For trains from both sides.
	bool signal_repeat = false;
	double signal_spacing = 200;
	FacilityDraft last_facility_draft;
	uint64_t last_facility_state = 0;
	bool facility_shown = false;
	double wagon_count = 3;
	SidePanel side_panel = SidePanel::None;
	int settings_page = 0, company_page = 0, new_page = 0, graph = 0, paint_scheme = 0, train_page = 0;
	int vehicle_kind = 0, vehicle_sort = 0;
	size_t vehicle_page = 0;
	uint32_t shown_group = 0;
	uint8_t tree_kind = 255;  ///< To plant. 255: what fits.
	uint8_t house_type = 1;
	IndustryKind industry_kind = IndustryKind::PowerStation;
	TownSeed town_seed{"", {}, 19};
	uint32_t selected_sign = INVALID_ID;
	RoadID tram_road = INVALID_ID; ///< The last one that got tracks while the button is down.
	std::optional<Vec2> box_start; ///< Of land to buy or to plant.
	std::string land_error;
	std::optional<HeightPicture> picture; ///< For the hills of a new map.
	std::vector<TownEntry> town_entries;  ///< For the towns of a new map.
	int picture_turns = 0;
	bool field_drawn = false;
	NewsItem latest_news;
	double news_time = 0;
	uint64_t last_paid = 0; ///< Step of the last delivery that was reported.

	double brush_radius = 22;
	double brush_strength = 0.5;
	double brush_time = 0;
	bool stroke_active = false;
	double flatten_height = 0;
	std::optional<Vec3> slope_start;

	std::string field; ///< Name of the number that is being typed.
	std::string field_text;

	std::optional<Vec3> cursor; ///< Ground under the mouse.
	std::string message;
	double message_time = 0;
	bool message_bad = false;
	bool show_performance = false;
	bool hide_ui = false;
	double frame_ms = 16;

	std::vector<DrawRect> rects;
	std::vector<DrawText> texts;
	std::vector<ButtonArea> buttons;
	struct DrawPicture { Rect rect; const wi::graphics::Texture *texture; float opacity; };
	std::vector<DrawPicture> pictures;
	std::map<std::pair<Icon, int>, wi::graphics::Texture> icons; ///< By size in pixels.
	std::string tip; ///< Name of the button under the mouse.
	Rect tip_button{};

	void ReadInput();
	void Say(const std::string &text, bool bad = false);
	void Report(const CommandResult &result, const std::string &success);
	void SetWorld(std::unique_ptr<World> next);
	void GoHome(); ///< Look at the River Bend.
	double FarthestView() const;
	MapSize new_size;
	uint32_t new_seed = 1;
	MapSettings new_settings;
	bool new_river_bend = false;
	std::future<std::unique_ptr<World>> coming; ///< New game that is being made.
	void StartNewGame(GameMode mode);
	void NewGamePanel(double left, double &y, double width);

	void UpdateShortcuts();
	void CycleFollow();
	void UpdateCamera(float dt);
	void UpdateSimulation(float dt);
	void UpdateTools(float dt);
	void UpdateTrackTool();
	void UpdateRoadTool();
	RoadEnd FindRoadEnd(Vec3 pos) const;
	RoadDraft RoadDraftWithCursor() const;
	void BuildRoadDraft();
	void RoadPanel();
	void TownPanel(TownID id, double x, double &y, double width);
	void IndustryPanel(uint32_t index, double x, double &y, double width);
	void TownList(double left, double &y, double width);
	HouseID FindHouse(Vec3 pos) const;
	uint32_t FindIndustry(Vec3 pos) const;
	void LookAt(Vec2 pos, double distance);
	void OpenLink(const NewsLink &link);
	void UpdateBrush(float dt);
	void UpdateLandTool();
	void ChoosePicture();
	void ChooseTownList();
public:
	/** Use the towns of this file for the next new map. */
	void ReadTowns(const std::filesystem::path &name);
private:
	uint32_t FindSign(double x, double y) const;
	std::vector<IndustryKind> IndustriesToBuild() const;
	std::vector<VehicleKind> ModelsForSale(bool engines) const; ///< For trains.
	std::string DateText(uint64_t tick) const;
	void SettingsPanel(double x, double &y, double width);
	void CompanyPanel(double x, double &y, double width);
	void FinancePage(double x, double &y, double width);
	void GraphPage(double x, double &y, double width);
	void PerformancePage(double x, double &y, double width);
	void SubsidyPage(double x, double &y, double width);
	void CompanyPage(double x, double &y, double width);
	void VehicleList(double x, double &y, double width);
	void VehicleDetails(TrainID id, double x, double &y, double width);
	void TimetablePage(TrainID id, double x, double &y, double width);
	void LandPanel(double x, double &y, double width);
	void SelectedRoadPanel(double x, double &y, double width);
	void UpdatePlan();
	void UpdateFacilityTool();
	void UpdateNews(float dt);
	void UpdateMarkers();

	std::optional<Vec3> PickGround() const;
	void Ray(Vec3 &origin, Vec3 &direction) const;
	/** Place on the tracks where a new track can start or end. */
	struct Join {
		NodeID node = INVALID_ID;
		TrackJoin on;
		bool Found() const { return this->node != INVALID_ID || this->on.section != INVALID_ID; }
		bool operator==(const Join &) const = default;
	};
	Join FindJoin(Vec3 pos) const;
	/** Closest place on a track, no farther than the reach. */
	TrackJoin FindTrack(Vec3 pos, double reach) const;
	void UpdateSignalTool();
	void SignalToolPanel(double x, double &y, double width);
	SectionID FindSection(Vec3 pos) const;
	FacilityID FindFacility(Vec3 pos) const;
	TrainID FindTrain(Vec3 pos) const;
	TrainID Followed() const;
	void ClearSelection();
	void RememberPositions();
	double DefaultHeight(Vec2 pos) const;
	TrackDraft DraftWithCursor() const;
	void SnapToTangent(TrackDraft &d, size_t handle) const;
	int HandleUnderMouse() const;
	void BuildDraft();
	void ClearDraft();
	void PlaceTestTrain();
	void Save();
	void Load_();
	Train ShownTrain(TrainID id) const;
	RoadVehiclePose ShownPose(TrainID id) const { return this->ShownParts(id).at(0); }
	std::vector<RoadVehiclePose> ShownParts(TrainID id) const;
	bool IsFacilityTool() const { return this->tool == Tool::Station || this->tool == Tool::Depot || this->tool == Tool::Waypoint || this->IsRoadFacilityTool(); }
	bool IsRoadFacilityTool() const { return this->tool == Tool::BusStop || this->tool == Tool::TruckStop || this->tool == Tool::RoadDepot; }
	void AddOrder(TrainID id, Order order);
	bool InDepot(TrainID id) const;
	/** Choose one of the models that are for sale. */
	void ModelChooser(const char *name, VehicleKind &model, const std::vector<VehicleKind> &all, double x, double &y, double width);

	void UpdatePanels();
	void Panel(const Rect &rect);
	void Text(double x, double y, const std::string &text, int size, wi::Color colour, wi::font::Alignment align = wi::font::WIFALIGN_LEFT, double wrap = -1);
	bool Button(const Rect &rect, const std::string &label, bool active = false, bool enabled = true, const std::string &key = {});
	/**
	 * Button with a picture. The name and the shortcut show when the mouse is on it.
	 * @param shortcut Keys, such as "Ctrl Z".
	 * @param digit Show the shortcut in the corner too.
	 */
	bool IconButton(const Rect &rect, Icon icon, const std::string &name, bool active = false, bool enabled = true, const std::string &shortcut = {}, bool digit = false);
	void Picture(const Rect &rect, Icon icon, float opacity = 1);
	void ShowTip();
	/** Number that can be stepped with buttons or typed. */
	bool NumberField(double x, double y, double width, const std::string &label, double &value, double step, const char *format);
	/** Line of text that can be changed. @return True when the player is done, and then the value is new. */
	bool TextField(const Rect &box, const std::string &id, std::string &value, const std::string &empty = {}, bool secret = false);
	int Tabs(double x, double &y, double width, const std::vector<std::string> &names, int chosen);
	int ColourChoice(double x, double &y, double width, const std::string &name, int chosen);
	void TrackPanel();
	void TrainPanel(TrainID id, double x, double &y, double width);
	void OrderList(TrainID id, double x, double &y, double width);
	void FacilityPanel(FacilityID id, double x, double &y, double width);
	void FacilityToolPanel(double x, double &y, double width);
	void LeftPanel();
	void WorldLabels();
	/** Text over as many lines as it needs. Moves y below it. */
	void Paragraph(double x, double &y, double width, const std::string &text, int size, wi::Color colour);
};

/**
 * Commands of the playthrough test, which plays the first milestone and writes a report.
 * @param part "draw" for the S-curve and the train, "earn" for the first payment, "slope" for stations on a climb, "limits" for the crossing and the tightest bend, or "speed" for the frame time.
 */
std::function<bool(Input &, float)> MakePlaythrough(Game &game, wi::Application &application, const std::string &part, const std::filesystem::path &folder, bool &failed);

} // namespace rf

#endif /* RIVERFOLD_APP_GAME_H */
