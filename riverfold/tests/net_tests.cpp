/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */



/** @file net_tests.cpp Games with several players: one server and some clients in one program. */

#include "net/client.h"
#include "sim/dice.h"
#include "test.h"

#include <chrono>
#include <thread>

using namespace rf;
using namespace rf::net;

TEST(net, EveryCommandArrives)
{
	/* Random bytes become commands. What makes sense must come out the same, and the rest must do no harm. */
	Dice dice(12345);
	size_t good = 0;
	std::set<size_t> kinds;
	for (int i = 0; i < 400000; i++) {
		Bytes data(2 + dice.Pick(90));
		const bool small = dice.Next() < 0.9;
		for (uint8_t &b : data) b = small ? static_cast<uint8_t>(dice.Next() < 0.8 ? 0 : dice.Pick(4)) : static_cast<uint8_t>(dice.Pick(256));
		data[0] = static_cast<uint8_t>(i % (std::variant_size_v<Command> + 2));
		Command command;
		ByteReader in(data);
		Value(in, command);
		if (in.Failed()) continue;
		good++;
		kinds.insert(command.index());
		const Bytes again = Pack(command);
		CHECK(again.size() == data.size() - in.Left() && std::equal(again.begin(), again.end(), data.begin()));
	}
	std::printf("    %zu commands of %zu kinds\n", good, kinds.size());
	CHECK(kinds.size() == std::variant_size_v<Command>);

	/* The values of a real one. */
	Order order{7, OrderLoad::Full, OrderUnload::Transfer};
	order.top_speed = 88;
	order.calls = true;
	const Command sent = InsertOrder{3, 2, order};
	Command got;
	REQUIRE(Unpack(Pack(sent), got));
	REQUIRE(std::holds_alternative<InsertOrder>(got));
	CHECK(std::get<InsertOrder>(got).train == 3 && std::get<InsertOrder>(got).index == 2 && std::get<InsertOrder>(got).order == order);
	Command bad;
	CHECK(!Unpack(Pack(Command(BuildHeadquarters{{std::nan(""), 0}, 0})), bad));
	CHECK(!Unpack(Pack(Command(BuildSignals{1, 0, static_cast<SignalType>(99)})), bad));
}

TEST(net, KeysNeedThePassword)
{
	for (bool right : {true, false}) {
		KeyExchange server, client;
		Bytes response;
		REQUIRE(client.Respond(server.Challenge(), right ? "secret" : "guess", response));
		CHECK(server.CheckResponse(response, "secret") == right);
		if (!right) continue;
		REQUIRE(client.Accepted(server.Accept()));
		Cipher sends = client.ToServer(), hears = server.ToServer();
		for (int i = 0; i < 3; i++) {
			Bytes text{1, 2, 3, 4, 5};
			const Mac mac = sends.Encrypt(text.data(), text.size());
			CHECK(text != Bytes({1, 2, 3, 4, 5}));
			CHECK(hears.Decrypt(mac, text.data(), text.size()));
			CHECK(text == Bytes({1, 2, 3, 4, 5}));
		}
		Bytes text{1, 2, 3};
		const Mac mac = sends.Encrypt(text.data(), text.size());
		text[1] ^= 1;
		CHECK(!hears.Decrypt(mac, text.data(), text.size()));
	}
	CHECK(CleanText("  a\nb  ", 10) == "ab");
	CHECK(CleanText("abc\xC3\xA9", 4) == "abc");
}

/** A server with some clients that are connected inside this program. */
struct Party {
	World world;
	Server server;
	std::vector<std::unique_ptr<Client>> clients;

	explicit Party(ServerSettings settings = {}, World start = World(1)) : world(std::move(start)), server(this->world, std::move(settings)) {}

	Client &Join(const std::string &name, const std::string &password = {})
	{
		auto [a, b] = MakePipe();
		this->server.Add(std::move(a));
		this->clients.push_back(std::make_unique<Client>(std::move(b), name, password));
		return *this->clients.back();
	}
	void Run(int frames)
	{
		for (int i = 0; i < frames; i++) {
			this->server.Step();
			for (auto &c : this->clients) c->Step();
		}
	}
	/** Let everybody do what still waits, and compare. */
	bool AllSame()
	{
		const uint64_t hash = this->world.Hash();
		for (auto &c : this->clients) {
			if (c->State() != ClientState::Playing) continue;
			while (c->Behind() > 0) c->Step(100);
			if (c->GetWorld()->Hash() != hash) return false;
		}
		return true;
	}
};

static const CommandResult *ResultOf(const std::vector<Event> &events, uint32_t number)
{
	for (const Event &e : events) {
		if (e.kind == EventKind::Done && e.number == number) return &e.result;
	}
	return nullptr;
}

static uint32_t CountEvents(const std::vector<Event> &events, EventKind kind)
{
	return static_cast<uint32_t>(std::count_if(events.begin(), events.end(), [kind](const Event &e) { return e.kind == kind; }));
}

static const BuildTrack LINE{{{{{370, 1440}, 27}, {{640, 1440}, 25, 160}, {{790, 1320}, 20}, {{870, 1010}, 16, 160}, {{1240, 1125}, 15}}}};

TEST(net, SeveralPlayersOneWorld)
{
	ServerSettings settings;
	settings.full_check_every = 50;
	Party party(settings);
	party.world.FoundTowns(PlaceTowns(party.world));
	Client &ann = party.Join("Ann"), &bob = party.Join("Ann");
	party.Run(20);
	REQUIRE(ann.State() == ClientState::Playing && bob.State() == ClientState::Playing);
	CHECK(party.server.Players().size() == 3 && party.server.Players()[2].name == "Ann #2");
	CHECK(ann.Company() == SPECTATOR);
	CHECK(party.AllSame());

	/* Somebody who only watches can do nothing. */
	uint32_t number = ann.Execute(LINE);
	party.Run(3);
	auto events = ann.TakeEvents();
	const CommandResult *result = ResultOf(events, number);
	REQUIRE(result != nullptr);
	CHECK(!result->Succeeded());
	CHECK(party.world.Sections().empty());

	/* Ann starts a company, and Bob plays in the one of the host. */
	ann.MoveTo(NEW_COMPANY, "ann's");
	bob.MoveTo(FIRST_COMPANY);
	party.Run(3);
	CHECK(ann.Company() == 2 && bob.Company() == FIRST_COMPANY);
	CHECK(party.world.GetCompany(2).name == "Ann Lines" && ann.LockedCompanies() == std::vector<CompanyID>{2});

	/* Bob builds the line, and the host the stations. */
	number = bob.Execute(LINE);
	party.Run(3);
	events = bob.TakeEvents();
	result = ResultOf(events, number);
	REQUIRE(result != nullptr);
	REQUIRE(result->Succeeded());
	const SectionID line = result->id;
	CHECK(party.world.Sections().at(line).owner == FIRST_COMPANY);
	const double length = party.world.GetSection(line)->alignment.Length();
	const uint32_t a = party.server.Execute(BuildFacility{{FacilityKind::Depot, line, 45, -1}}), b = party.server.Execute(BuildFacility{{FacilityKind::Station, line, 130, 1}}), c = party.server.Execute(BuildFacility{{FacilityKind::Station, line, length - 105, -1}});
	party.Run(2);
	events = party.server.TakeEvents();
	REQUIRE(ResultOf(events, a) != nullptr && ResultOf(events, b) != nullptr && ResultOf(events, c) != nullptr);
	const FacilityID depot = ResultOf(events, a)->id, from = ResultOf(events, b)->id, to = ResultOf(events, c)->id;
	number = bob.Execute(BuyTrain{depot, 3});
	party.Run(3);
	events = bob.TakeEvents();
	REQUIRE(ResultOf(events, number) != nullptr);
	const TrainID train = ResultOf(events, number)->id;
	/* Another company cannot use it. */
	number = ann.Execute(SetTrainRunning{train, true});
	party.Run(3);
	events = ann.TakeEvents();
	REQUIRE(ResultOf(events, number) != nullptr);
	CHECK(!ResultOf(events, number)->Succeeded());
	bob.Execute(SetOrders{train, {{from, OrderLoad::Full}, {to, OrderLoad::None}}});
	bob.Execute(SetTrainRunning{train, true});
	party.Run(2000);

	/* A third player comes while the train is on its way. */
	Client &eve = party.Join("Eve");
	party.Run(8000);
	CHECK(eve.State() == ClientState::Playing);
	std::printf("    %u trips, frame %u, step %llu\n", party.world.GetTrain(train)->trips, party.server.Frame(), static_cast<unsigned long long>(party.world.TickCount()));
	CHECK(party.world.GetTrain(train)->trips > 0);
	CHECK(party.AllSame());
	for (auto &client : party.clients) CHECK(CountEvents(client->TakeEvents(), EventKind::NewWorld) <= 1);

	/* Words. */
	party.server.TakeEvents();
	ann.Chat(ChatTo::Everybody, 0, "Hello\n all");
	bob.Chat(ChatTo::Company, FIRST_COMPANY, "Only us");
	party.Run(3);
	CHECK(CountEvents(eve.TakeEvents(), EventKind::Chat) == 1);
	events = party.server.TakeEvents();
	CHECK(CountEvents(events, EventKind::Chat) == 2);

	/* Bob leaves, and the others go on. */
	bob.Leave();
	party.Run(200);
	CHECK(party.server.Players().size() == 3 && ann.Players().size() == 3);
	CHECK(party.AllSame());
}

TEST(net, PasswordsAndRules)
{
	ServerSettings settings;
	settings.password = "secret";
	settings.max_clients = 3;
	settings.max_companies = 2;
	Party party(settings);
	Client &wrong = party.Join("Eve", "guess"), &ann = party.Join("Ann", "secret"), &bob = party.Join("Bob", "secret");
	party.Run(10);
	CHECK(wrong.State() == ClientState::Closed && wrong.Problem() == "The password is wrong.");
	REQUIRE(ann.State() == ClientState::Playing && bob.State() == ClientState::Playing);
	ann.MoveTo(NEW_COMPANY, "mine");
	party.Run(3);
	bob.MoveTo(NEW_COMPANY);
	party.Run(3);
	CHECK(ann.Company() == 2 && bob.Company() == SPECTATOR);
	bob.MoveTo(2, "yours");
	party.Run(3);
	CHECK(bob.Company() == SPECTATOR);
	bob.MoveTo(2, "mine");
	party.Run(3);
	CHECK(bob.Company() == 2);
	ann.SetCompanyPassword("");
	party.Run(3);
	CHECK(bob.LockedCompanies().empty());

	/* Only the host changes the rules. */
	bob.Execute(ChangeSetting{SettingID::InfiniteMoney, 1});
	bob.Execute(FoundCompany{"Another"});
	party.Run(3);
	CHECK(!party.world.Settings().infinite_money && party.world.Companies().size() == 2);
	party.server.Execute(ChangeSetting{SettingID::InfiniteMoney, 1});
	party.Run(3);
	CHECK(party.world.Settings().infinite_money && bob.GetWorld()->Settings().infinite_money);

	/* Pausing stops the time, but not the building. */
	party.server.SetPaused(true);
	party.Run(2);
	const uint64_t step = party.world.TickCount();
	ann.Execute(RenamePresident{"Ann"});
	party.Run(10);
	CHECK(party.world.TickCount() == step && party.world.GetCompany(2).president == "Ann" && ann.IsPaused());
	party.server.SetPaused(false);

	party.Join("Joe", "secret");
	Client &late = party.Join("Late", "secret");
	party.Run(10);
	CHECK(late.State() == ClientState::Closed && late.Problem() == "The server is full.");
	CHECK(party.AllSame());
	party.server.Kick(bob.ID(), {});
	party.Run(3);
	CHECK(bob.State() == ClientState::Closed);
	party.server.Shutdown("Good night.");
	ann.Step();
	CHECK(ann.State() == ClientState::Closed && ann.Problem() == "Good night.");

	/* Ask what game it is. */
	Party other(settings);
	auto [a, b] = MakePipe();
	other.server.Add(std::move(a));
	InfoQuery query(std::move(b));
	other.Run(1);
	const auto info = query.Step();
	REQUIRE(info.has_value());
	CHECK(info->Fits() && info->password && info->companies == 1 && info->most_players == 4 && info->year == 1950);
}

TEST(net, ClosesCompaniesNobodyPlays)
{
	ServerSettings settings;
	settings.dedicated = true;
	settings.clean_empty_after = 2;
	settings.full_check_every = 100;
	Party party(settings);
	Client &ann = party.Join("Ann"), &ben = party.Join("Ben");
	party.Run(10);
	ann.MoveTo(NEW_COMPANY);
	ben.MoveTo(NEW_COMPANY);
	party.Run(10);
	REQUIRE(party.world.CountCompanies() == 3);
	/* A player cannot close a company. */
	const uint32_t number = ann.Execute(CloseCompany{ben.Company()});
	party.Run(5);
	const CommandResult *refused = nullptr;
	const std::vector<Event> events = ann.TakeEvents();
	refused = ResultOf(events, number);
	CHECK(refused != nullptr && !refused->Succeeded());
	ben.MoveTo(SPECTATOR);
	party.Run(2 * calendar::MONTH);
	CHECK(party.world.CountCompanies() == 3);
	party.Run(2 * calendar::MONTH);
	CHECK(party.world.CountCompanies() == 1 && !party.world.GetCompany(ann.Company()).gone);
	CHECK(party.AllSame());
}

TEST(net, JoinsBetweenEdits)
{
	/* What can be undone is not in a saved game, so a new player must not make a difference. */
	Party party;
	Client &ann = party.Join("Ann");
	party.Run(10);
	ann.MoveTo(FIRST_COMPANY);
	party.Run(3);
	party.server.SetPaused(true);
	ann.Execute(LINE);
	party.Run(3);
	CHECK(party.world.CanUndo() && ann.GetWorld()->CanUndo());
	Client &bob = party.Join("Bob");
	party.Run(10);
	CHECK(!party.world.CanUndo() && !ann.GetWorld()->CanUndo());
	ann.Execute(UndoEdit{});
	party.Run(3);
	CHECK(party.world.Sections().size() == 1);
	/* Without anybody in between, it works. */
	ann.Execute(DemolishTrack{party.world.Sections().begin()->first});
	ann.Execute(UndoEdit{});
	party.Run(3);
	CHECK(party.world.Sections().size() == 1 && bob.State() == ClientState::Playing);
	party.server.SetPaused(false);
	party.Run(300);
	CHECK(party.AllSame());
}

TEST(net, FindsItsWayBack)
{
	/* Somebody's world is not the same any more. The server sends it again, a few times. */
	Party party;
	Client &ann = party.Join("Ann");
	party.Run(10);
	ann.TakeEvents();
	for (int i = 0; i < 3; i++) {
		ann.WorldForTests()->Execute(BorrowMoney{LoanChoice::Step});
		ann.WorldForTests()->Execute(RepayMoney{LoanChoice::Most});
		party.Run(210);
		CHECK(ann.State() == ClientState::Playing);
		CHECK(CountEvents(ann.TakeEvents(), EventKind::NewWorld) == 1);
		CHECK(party.AllSame());
	}
	ann.WorldForTests()->Execute(RepayMoney{LoanChoice::Most});
	party.Run(210);
	CHECK(ann.State() == ClientState::Closed);
}

TEST(net, NonsenseDoesNoHarm)
{
	Party party;
	Client &ann = party.Join("Ann");
	Dice dice(99);
	/* Before there are keys. */
	for (int i = 0; i < 300; i++) {
		auto [a, b] = MakePipe();
		party.server.Add(std::move(a));
		Bytes data(dice.Pick(200));
		for (uint8_t &v : data) v = static_cast<uint8_t>(dice.Next() < 0.5 ? 0 : dice.Pick(256));
		b->Send(data.data(), data.size());
		party.Run(1);
	}
	/* And from a player who has them. */
	int thrown_out = 0;
	for (int i = 0; i < 300; i++) {
		auto [a, b] = MakePipe();
		party.server.Add(std::move(a));
		Channel channel(std::move(b));
		KeyExchange keys;
		Bytes response;
		channel.SetLimit(limits::MESSAGE);
		channel.Send(MessageType::Hello, HelloMessage{});
		party.server.Pump();
		REQUIRE(keys.Respond(channel.Next()->data, "", response));
		channel.Send(MessageType::Response, response);
		party.server.Pump();
		REQUIRE(keys.Accepted(channel.Next()->data));
		channel.Encrypt(keys.ToServer(), keys.ToClient());
		channel.Send(MessageType::Identify, IdentifyMessage{"Eve"});
		channel.Send(MessageType::Move, MoveMessage{FIRST_COMPANY});
		for (int k = 0; k < 5; k++) {
			Bytes data(dice.Pick(60));
			for (uint8_t &v : data) v = static_cast<uint8_t>(dice.Next() < 0.7 ? 0 : dice.Pick(256));
			if (data.size() > 4) data[4] = static_cast<uint8_t>(dice.Pick(std::variant_size_v<Command>));
			channel.Send(k < 4 ? MessageType::Request : static_cast<MessageType>(dice.Pick(static_cast<size_t>(MessageType::End))), data);
		}
		party.Run(2);
		while (channel.Next().has_value()) {}
		thrown_out += !channel.GetLink().IsOpen();
	}
	std::printf("    %d of 300 were thrown out\n", thrown_out);
	party.Run(450);
	CHECK(ann.State() == ClientState::Playing);
	CHECK(party.server.Players().size() == 2);
	CHECK(party.AllSame());
}

TEST(net, OverARealConnection)
{
	std::string error;
	auto listener = Listen(0, error);
	REQUIRE(listener != nullptr);
	World world(5, GameMode::Company, {8, 8}, MapSettings{});
	world.FoundTowns(PlaceTowns(world));
	Server server(world, {});
	auto link = Connect("127.0.0.1", listener->Port(), error);
	REQUIRE(link != nullptr);
	Client client(std::move(link), "Ann");
	const auto start = std::chrono::steady_clock::now();
	int frames = 0;
	double slowest = 0;
	for (; frames < 1500 && std::chrono::steady_clock::now() - start < std::chrono::seconds(60); frames++) {
		if (auto next = listener->Accept()) server.Add(std::move(next));
		const auto before = std::chrono::steady_clock::now();
		server.Step();
		slowest = std::max(slowest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - before).count());
		client.Step();
		if (client.State() != ClientState::Playing) std::this_thread::sleep_for(std::chrono::milliseconds(1));
	}
	REQUIRE(client.State() == ClientState::Playing);
	for (int i = 0; i < 1000 && (client.Behind() > 0 || client.GetWorld()->TickCount() < world.TickCount()); i++) {
		client.Step(100);
		std::this_thread::sleep_for(std::chrono::milliseconds(1));
	}
	std::printf("    %d frames, step %llu, the slowest took %.0f ms, %zu bytes for the world\n", frames, static_cast<unsigned long long>(world.TickCount()), slowest, PackWorld(world).size());
	CHECK(world.TickCount() > 1000 && client.GetWorld()->Hash() == world.Hash());

	/* Nobody listens here any more. */
	const uint16_t port = listener->Port();
	listener.reset();
	link = Connect("127.0.0.1", port, error);
	if (link != nullptr) {
		Client lost(std::move(link), "Bob");
		for (int i = 0; i < 200 && lost.State() != ClientState::Closed; i++) {
			lost.Step();
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
		}
		CHECK(lost.State() == ClientState::Closed && lost.Problem() == "The server does not answer.");
	}
}

/** Somebody with another program, who sends anything after getting access. */
struct Intruder {
	Channel channel;
	KeyExchange keys;

	Intruder(Party &party, std::unique_ptr<Link> link) : channel(std::move(link))
	{
		this->channel.SetLimit(limits::MESSAGE);
		this->channel.Send(MessageType::Hello, HelloMessage{});
		for (int i = 0; i < 20; i++) {
			party.Run(1);
			while (const auto message = this->channel.Next()) {
				Bytes response;
				if (message->type == MessageType::Challenge && this->keys.Respond(message->data, "", response)) this->channel.Send(MessageType::Response, response);
				if (message->type == MessageType::Accept && this->keys.Accepted(message->data)) {
					this->channel.Encrypt(this->keys.ToServer(), this->keys.ToClient());
					this->channel.Send(MessageType::Identify, IdentifyMessage{"Mallory"});
				}
				if (message->type == MessageType::MapEnd) this->channel.Send(MessageType::Ready, Bytes{});
			}
		}
	}
	/** Messages of a kind that came in. */
	size_t Count(MessageType type)
	{
		size_t count = 0;
		while (const auto message = this->channel.Next()) count += message->type == type;
		return count;
	}
};

TEST(net, NobodyCanStopTheOthers)
{
	Party party;
	Client &ann = party.Join("Ann");
	party.Run(10);
	ann.MoveTo(NEW_COMPANY, "mine");
	party.Run(5);
	REQUIRE(ann.Company() == 2);
	auto intrude = [&party] {
		auto [a, b] = MakePipe();
		party.server.Add(std::move(a));
		return Intruder(party, std::move(b));
	};

	/* Guesses of a password: only a few in a minute. The rest waits its turn, so a frame stays short. */
	Intruder guesser = intrude();
	REQUIRE(party.server.Players().size() == 3);
	for (int i = 0; i < 20000; i++) guesser.channel.Send(MessageType::Move, MoveMessage{2, "guess" + std::to_string(i)});
	party.server.Step();
	const size_t heard = guesser.Count(MessageType::Rejected);
	CHECK(heard >= limits::WRONG_PASSWORDS && heard < 200);
	party.server.Step();
	CHECK(guesser.Count(MessageType::Rejected) < 10);
	guesser.channel.GetLink().Close();
	/* Even the right one has to wait now. */
	Client &ben = party.Join("Ben");
	party.Run(10);
	ben.MoveTo(2, "mine");
	party.Run(3);
	CHECK(ben.Company() == SPECTATOR);
	party.Run(1300);
	ben.MoveTo(2, "mine");
	party.Run(3);
	CHECK(ben.Company() == 2);

	/* A message that is much too long costs only its sender the connection. */
	Intruder talker = intrude();
	REQUIRE(party.server.Players().size() == 4);
	talker.channel.Send(MessageType::Move, MoveMessage{FIRST_COMPANY, {}});
	party.Run(2);
	talker.channel.Send(MessageType::Request, RequestMessage{1, RenameCompany{std::string((4 << 20) - 100, 'x')}});
	party.Run(5);
	CHECK(party.server.Players().size() == 3 && ann.State() == ClientState::Playing && ben.State() == ClientState::Playing);
	/* Many that are just short enough are spread over the frames. */
	Intruder writer = intrude();
	writer.channel.Send(MessageType::Move, MoveMessage{FIRST_COMPANY, {}});
	for (uint32_t i = 0; i < 60; i++) writer.channel.Send(MessageType::Request, RequestMessage{i, RenameCompany{std::string(60000, 'x')}});
	for (int i = 0; i < 40; i++) party.server.Execute(RenameCompany{std::string(60000, 'y')});
	party.Run(20);
	CHECK(ann.State() == ClientState::Playing && ben.State() == ClientState::Playing);
	const uint32_t number = ann.Execute(RenameCompany{std::string(1 << 20, 'z')});
	const std::vector<Event> events = ann.TakeEvents();
	CHECK(ResultOf(events, number) != nullptr && !ResultOf(events, number)->Succeeded());
	CHECK(party.AllSame());
}

TEST(net, OrdersThatNoSaveCanHold)
{
	/* The value after the last one of an enum. It once got through, and then nobody could join any more. */
	for (int i = 0; i < 6; i++) {
		Order order;
		if (i == 0) order.condition = OrderCondition::End;
		if (i == 1) order.comparator = OrderComparator::End;
		if (i == 2) order.depot = DepotAction::End;
		if (i == 3) order.stop = StopPlace::End;
		if (i == 4) order.kind = OrderKind::End;
		if (i == 5) order.load = static_cast<OrderLoad>(9);
		Command got;
		CHECK(!Unpack(Pack(Command(SetOrders{1, {order}})), got));
	}
}

TEST(net, WaitsForEnoughPlayers)
{
	ServerSettings settings;
	settings.min_players = 2;
	Party party(settings);
	Client &ann = party.Join("Ann");
	party.Run(10);
	CHECK(party.server.IsPaused() && party.world.TickCount() == 0);
	ann.MoveTo(FIRST_COMPANY);
	party.Run(10);
	CHECK(!party.server.IsPaused() && party.world.TickCount() > 0);
	CHECK(party.AllSame());
}

TEST(net, StrangeCommandsAreRefused)
{
	/* Commands that are well formed, but with any numbers in them. The world must survive them, and stay the same for everybody. */
	Party party;
	Client &ann = party.Join("Ann");
	party.Run(10);
	ann.MoveTo(FIRST_COMPANY);
	/* The numbers of what there is are low, so that the commands often find something. */
	party.server.Execute(LINE);
	party.server.Execute(ChangeSetting{SettingID::InfiniteMoney, 1});
	party.Run(2);
	const SectionID line = party.world.Sections().begin()->first;
	const double length = party.world.GetSection(line)->alignment.Length();
	for (const FacilityDraft &f : {FacilityDraft{FacilityKind::Depot, line, 45, -1}, FacilityDraft{FacilityKind::Station, line, 130, 1}, FacilityDraft{FacilityKind::Station, line, length - 105, -1}}) party.server.Execute(BuildFacility{f});
	party.Run(2);
	const FacilityID depot = party.world.Facilities().begin()->first;
	for (int i = 0; i < 3; i++) party.server.Execute(BuyTrain{depot, 2});
	party.server.Execute(CreateGroup{});
	/* And two airports with aircraft. */
	for (double x = 400; x < 3000 && party.world.Planes().size() < 3; x += 100) {
		FacilityDraft draft;
		draft.kind = FacilityKind::Airport;
		draft.pos = {x, 500};
		party.server.Execute(BuildFacility{draft});
		party.Run(2);
		std::vector<FacilityID> airports;
		for (const auto &[id, f] : party.world.Facilities()) {
			if (f.IsAirport()) airports.push_back(id);
		}
		if (airports.size() < 2) continue;
		for (int i = 0; i < 3; i++) party.server.Execute(BuyAircraft{airports[0], VehicleKind::Stork});
		party.Run(2);
		for (const auto &[id, a] : party.world.Planes()) {
			party.server.Execute(SetOrders{id, {{airports[0]}, {airports[1]}}});
			party.server.Execute(SetTrainRunning{id, true});
		}
	}
	party.Run(5);
	REQUIRE(party.world.Trains().size() == 3 && party.world.Groups().size() == 1 && party.world.Planes().size() == 3);
	Dice dice(7);
	size_t sent = 0, done = 0;
	for (int i = 0; i < 60000 && party.server.Players().size() == 2; i++) {
		Bytes data(110);
		const double zeros = dice.Next();
		for (uint8_t &v : data) v = static_cast<uint8_t>(dice.Next() < zeros ? 0 : dice.Next() < 0.7 ? dice.Pick(16) : dice.Pick(256));
		data[0] = static_cast<uint8_t>(i % std::variant_size_v<Command>);
		Command command;
		ByteReader in(data);
		Value(in, command);
		if (in.Failed()) continue;
		ann.Execute(std::move(command));
		sent++;
		if (sent % 3 == 0) party.Run(1);
		if (sent % 300 != 0) continue;
		for (const Event &e : ann.TakeEvents()) done += e.kind == EventKind::Done && e.result.Succeeded();
	}
	party.Run(100);
	std::printf("    %zu commands, of which %zu worked\n", sent, done);
	/* Whoever joins now must be able to open this world, and see the same. */
	std::string error;
	const std::unique_ptr<World> copy = UnpackWorld(PackWorld(party.world), error);
	CHECK(copy != nullptr && copy->Hash() == party.world.Hash());
	if (copy == nullptr) std::printf("    %s\n", error.c_str());
	CHECK(ann.State() == ClientState::Playing);
	CHECK(party.AllSame());
}
