/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file save.cpp Implementation of saving and loading. */

#include "save.h"

#include <array>
#include <cstring>
#include <fstream>
#include <system_error>

namespace rf {

static constexpr char MAGIC[8] = {'R', 'I', 'V', 'F', 'O', 'L', 'D', '\n'};

static uint32_t Checksum(const uint8_t *data, size_t size)
{
	static const auto table = [] {
		std::array<uint32_t, 256> t{};
		for (uint32_t i = 0; i < 256; i++) {
			uint32_t c = i;
			for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
			t[i] = c;
		}
		return t;
	}();
	uint32_t crc = ~0u;
	for (size_t i = 0; i < size; i++) crc = table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
	return ~crc;
}

/** Writes values one after another. */
class Writer {
public:
	std::vector<uint8_t> data;

	template <typename T>
	void operator()(const T &value)
	{
		static_assert(std::is_arithmetic_v<T> || std::is_enum_v<T>);
		const size_t at = this->data.size();
		this->data.resize(at + sizeof(T));
		std::memcpy(this->data.data() + at, &value, sizeof(T));
	}

	/** Write the size of a list. */
	uint32_t Count(size_t count)
	{
		(*this)(static_cast<uint32_t>(count));
		return static_cast<uint32_t>(count);
	}
};

/** Reads the values back in the same order. */
class Reader {
public:
	Reader(const uint8_t *data, size_t size) : at(data), end(data + size) {}

	template <typename T>
	void operator()(T &value)
	{
		if (static_cast<size_t>(this->end - this->at) < sizeof(T)) {
			this->failed = true;
			value = {};
			return;
		}
		std::memcpy(&value, this->at, sizeof(T));
		this->at += sizeof(T);
	}

	/** Read the size of a list, in which each item takes at least one byte. */
	uint32_t Count(size_t)
	{
		uint32_t count = 0;
		(*this)(count);
		if (count > static_cast<size_t>(this->end - this->at)) {
			this->failed = true;
			return 0;
		}
		return count;
	}

	bool Succeeded() const { return !this->failed && this->at == this->end; }
	bool Failed() const { return this->failed; }

private:
	const uint8_t *at;
	const uint8_t *end;
	bool failed = false;
};

/** Gives the save code access to the private parts of the world. */
struct SaveAccess {
	static constexpr double LIMIT = 1e7;

	template <typename Tio>
	static void Value(Tio &io, std::optional<double> &value)
	{
		bool present = value.has_value();
		io(present);
		double v = value.value_or(0);
		io(v);
		value = present ? std::optional(v) : std::nullopt;
	}

	/** The same code reads and writes, so the two cannot differ. */
	template <typename Tio>
	static void Section(Tio &io, TrackSection &s)
	{
		io(s.start);
		io(s.end);
		io(s.draft.start_node);
		io(s.draft.end_node);
		io(s.draft.mode);
		Value(io, s.start_grade);
		Value(io, s.end_grade);
		s.draft.points.resize(io.Count(s.draft.points.size()));
		for (ControlPoint &p : s.draft.points) {
			io(p.pos.x);
			io(p.pos.z);
			io(p.height);
			io(p.radius);
		}
		s.spans.resize(io.Count(s.spans.size()));
		for (StructureSpan &span : s.spans) {
			io(span.type);
			io(span.from);
			io(span.to);
		}
	}

	template <typename Tio>
	static void TrainState(Tio &io, Train &t)
	{
		t.vehicles.resize(io.Count(t.vehicles.size()));
		for (VehicleKind &kind : t.vehicles) io(kind);
		t.route.resize(io.Count(t.route.size()));
		for (RouteLeg &leg : t.route) {
			io(leg.section);
			io(leg.reversed);
			io(leg.start);
			io(leg.length);
		}
		io(t.position);
		io(t.speed);
		io(t.direction);
		io(t.wait_ticks);
		io(t.running);
		io(t.status);
	}

	template <typename Tio>
	static void Whole(Tio &io, World &w)
	{
		io(w.seed);
		io(w.random_state);
		io(w.tick);
		io(w.money);
		io(w.next_id);

		std::vector<int32_t> heights = w.terrain.Raw();
		for (int32_t &h : heights) io(h);
		if constexpr (std::is_same_v<Tio, Reader>) {
			for (uint32_t i = 0; i < heights.size(); i++) w.terrain.SetRaw(i, heights[i]);
		}

		std::vector<bool> standing;
		for (const Tree &t : w.trees) standing.push_back(t.standing);
		standing.resize(io.Count(standing.size()));
		for (size_t i = 0; i < standing.size(); i++) {
			bool s = standing[i];
			io(s);
			if (i < w.trees.size()) w.trees[i].standing = s;
		}
	}

	static std::vector<uint8_t> Pack(const World &world)
	{
		World &w = const_cast<World &>(world); // Shared with reading. Writing does not change anything.
		Writer io;
		Whole(io, w);
		io.Count(w.sections.size());
		for (auto &[id, section] : w.sections) {
			io(id);
			Section(io, section);
		}
		const bool has_train = w.train.has_value();
		io(has_train);
		if (has_train) TrainState(io, *w.train);
		return std::move(io.data);
	}

	static bool IsSane(const TrackSection &s)
	{
		if (s.start == INVALID_ID || s.end == INVALID_ID || s.start == s.end || s.draft.points.size() < 2 || s.draft.mode > StructureMode::Tunnel) return false;
		for (const ControlPoint &p : s.draft.points) {
			/* Written so that it is false for NaN. */
			if (!(Terrain::Contains(p.pos) && std::abs(p.height) < 1000 && p.radius >= 0 && p.radius < LIMIT)) return false;
		}
		for (const StructureSpan &span : s.spans) {
			if (span.type > StructureType::Tunnel || !(span.from >= 0 && span.to >= span.from && span.to < LIMIT)) return false;
		}
		return !s.spans.empty();
	}

	static std::unique_ptr<World> Unpack(Reader &io, uint32_t seed)
	{
		auto w = std::make_unique<World>(seed);
		Whole(io, *w);
		const uint32_t count = io.Count(0);
		for (uint32_t i = 0; i < count; i++) {
			SectionID id;
			io(id);
			TrackSection section;
			Section(io, section);
			if (io.Failed() || id == INVALID_ID || w->sections.contains(id) || !IsSane(section)) return nullptr;
			section.alignment = Alignment(section.draft.points, section.start_grade, section.end_grade);
			if (!section.alignment.IsValid()) return nullptr;
			w->AddSection(id, section);
			for (NodeID node : {section.start, section.end}) {
				if (w->nodes.at(node).sections.size() > 2) return nullptr;
			}
		}
		bool has_train = false;
		io(has_train);
		if (has_train) {
			Train t;
			TrainState(io, t);
			if (t.vehicles.empty() || t.route.empty() || std::abs(t.direction) != 1 || t.status > TrainStatus::Stopped) return nullptr;
			for (VehicleKind kind : t.vehicles) {
				if (kind > VehicleKind::GrainWagon) return nullptr;
			}
			for (const RouteLeg &leg : t.route) {
				if (!w->sections.contains(leg.section)) return nullptr;
			}
			if (!(t.speed >= 0 && t.speed < 200 && t.position >= 0 && t.position <= t.RouteLength())) return nullptr;
			w->train = std::move(t);
		}
		w->revision++;
		return io.Succeeded() ? std::move(w) : nullptr;
	}
};

std::vector<uint8_t> PackWorld(const World &world)
{
	const std::vector<uint8_t> body = SaveAccess::Pack(world);
	Writer io;
	for (char c : MAGIC) io(c);
	io(SAVE_VERSION);
	io(static_cast<uint64_t>(body.size()));
	io(Checksum(body.data(), body.size()));
	io.data.insert(io.data.end(), body.begin(), body.end());
	return std::move(io.data);
}

std::unique_ptr<World> UnpackWorld(const std::vector<uint8_t> &data, std::string &error)
{
	constexpr size_t HEADER = sizeof(MAGIC) + 4 + 8 + 4;
	if (data.size() < HEADER || std::memcmp(data.data(), MAGIC, sizeof(MAGIC)) != 0) {
		error = "This is not a Riverfold save.";
		return nullptr;
	}
	Reader header(data.data() + sizeof(MAGIC), HEADER - sizeof(MAGIC));
	uint32_t version, checksum;
	uint64_t size;
	header(version);
	header(size);
	header(checksum);
	if (version > SAVE_VERSION) {
		error = "This save was made by a newer version of Riverfold.";
		return nullptr;
	}
	if (version < OLDEST_SAVE_VERSION || size != data.size() - HEADER || Checksum(data.data() + HEADER, data.size() - HEADER) != checksum) {
		error = "This save is damaged.";
		return nullptr;
	}
	Reader seed_reader(data.data() + HEADER, data.size() - HEADER);
	uint32_t seed;
	seed_reader(seed);

	Reader io(data.data() + HEADER, data.size() - HEADER);
	auto world = SaveAccess::Unpack(io, seed);
	if (world == nullptr) error = "This save is damaged.";
	return world;
}

std::string SaveWorld(const World &world, const std::filesystem::path &path)
{
	std::error_code ec;
	std::filesystem::create_directories(path.parent_path(), ec);
	const std::vector<uint8_t> data = PackWorld(world);

	std::filesystem::path temporary = path;
	temporary += ".tmp";
	{
		std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
		file.write(reinterpret_cast<const char *>(data.data()), static_cast<std::streamsize>(data.size()));
		file.flush();
		if (!file) return "The save could not be written. Is the disk full?";
	}
	if (std::filesystem::exists(path, ec)) {
		std::filesystem::path backup = path;
		backup += ".bak";
		std::filesystem::rename(path, backup, ec);
		if (ec) return "The previous save could not be kept as a backup, so nothing was replaced.";
	}
	std::filesystem::rename(temporary, path, ec);
	if (ec) return "The save could not be put in place.";
	return {};
}

static std::vector<uint8_t> ReadFile(const std::filesystem::path &path)
{
	std::ifstream file(path, std::ios::binary | std::ios::ate);
	if (!file) return {};
	std::vector<uint8_t> data(static_cast<size_t>(file.tellg()));
	file.seekg(0);
	file.read(reinterpret_cast<char *>(data.data()), static_cast<std::streamsize>(data.size()));
	return file ? data : std::vector<uint8_t>{};
}

std::unique_ptr<World> LoadWorld(const std::filesystem::path &path, std::string &error)
{
	std::error_code ec;
	std::filesystem::path backup = path;
	backup += ".bak";
	if (!std::filesystem::exists(path, ec) && !std::filesystem::exists(backup, ec)) {
		error = "There is no save yet.";
		return nullptr;
	}
	auto world = UnpackWorld(ReadFile(path), error);
	if (world != nullptr) return world;

	std::string ignored;
	world = UnpackWorld(ReadFile(backup), ignored);
	if (world != nullptr) error = "The save was damaged, so the backup before it was loaded.";
	return world;
}

} // namespace rf
