/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file scenery.cpp Implementation of the 3D scene. */

#include "scenery.h"
#include "art/industries.h"
#include "art/trees.h"
#include "mesh_tools.h"

#include <chrono>
#include <filesystem>

using namespace wi::ecs;
using namespace wi::scene;

namespace rf {

static XMFLOAT3 ToFloat3(Vec3 v) { return {static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z)}; }

/** Repeating noise texture with all its smaller versions. */
static wi::Resource CreateNoiseTexture(uint32_t size, bool normals, float strength, uint32_t seed)
{
	/* Several sizes of noise, each of which repeats at the edge of the texture. */
	std::vector<float> height(static_cast<size_t>(size) * size, 0.0f);
	float weight = 1;
	for (uint32_t cells = 32; cells <= size / 2; cells *= 2, weight *= 0.62f) {
		std::vector<float> lattice(static_cast<size_t>(cells) * cells);
		for (uint32_t i = 0; i < lattice.size(); i++) {
			uint32_t h = (i + seed * 7919 + cells * 104729) * 0x9E3779B1u;
			h = (h ^ (h >> 15)) * 0x2C1B3C6Du;
			h = (h ^ (h >> 12)) * 0x297A2D39u;
			lattice[i] = static_cast<float>(h ^ (h >> 15)) / 2147483648.0f - 1;
		}
		for (uint32_t y = 0; y < size; y++) {
			for (uint32_t x = 0; x < size; x++) {
				const float fx = static_cast<float>(x) * cells / size, fy = static_cast<float>(y) * cells / size;
				const uint32_t ix = static_cast<uint32_t>(fx), iy = static_cast<uint32_t>(fy);
				float tx = fx - ix, ty = fy - iy;
				tx = tx * tx * (3 - 2 * tx);
				ty = ty * ty * (3 - 2 * ty);
				auto at = [&](uint32_t a, uint32_t b) { return lattice[(b % cells) * cells + a % cells]; };
				const float low = at(ix, iy) * (1 - tx) + at(ix + 1, iy) * tx;
				const float high = at(ix, iy + 1) * (1 - tx) + at(ix + 1, iy + 1) * tx;
				height[y * size + x] += (low * (1 - ty) + high * ty) * weight;
			}
		}
	}

	std::vector<std::vector<uint8_t>> levels;
	std::vector<uint8_t> pixels(height.size() * 4, 255);
	auto byte = [](float f) { return static_cast<uint8_t>(std::clamp(f, 0.0f, 1.0f) * 255 + 0.5f); };
	for (uint32_t y = 0; y < size; y++) {
		for (uint32_t x = 0; x < size; x++) {
			uint8_t *p = &pixels[(y * size + x) * 4];
			if (normals) {
				auto at = [&](uint32_t a, uint32_t b) { return height[(b % size) * size + a % size]; };
				const float dx = (at(x + 1, y) - at(x + size - 1, y)) * strength;
				const float dy = (at(x, y + 1) - at(x, y + size - 1)) * strength;
				const float l = 1 / std::sqrt(dx * dx + dy * dy + 1);
				p[0] = byte(0.5f - dx * l / 2);
				p[1] = byte(0.5f - dy * l / 2);
				p[2] = byte(0.5f + l / 2);
			} else {
				p[0] = p[1] = p[2] = byte(0.72f + height[y * size + x] * strength);
			}
		}
	}
	levels.push_back(std::move(pixels));
	for (uint32_t s = size / 2; s > 0; s /= 2) {
		const std::vector<uint8_t> &from = levels.back();
		std::vector<uint8_t> to(static_cast<size_t>(s) * s * 4);
		for (uint32_t y = 0; y < s; y++) {
			for (uint32_t x = 0; x < s; x++) {
				for (uint32_t c = 0; c < 4; c++) {
					const uint32_t a = (y * 2 * s * 2 + x * 2) * 4 + c;
					to[(y * s + x) * 4 + c] = static_cast<uint8_t>((from[a] + from[a + 4] + from[a + s * 8] + from[a + s * 8 + 4] + 2) / 4);
				}
			}
		}
		levels.push_back(std::move(to));
	}

	wi::graphics::TextureDesc desc;
	desc.width = size;
	desc.height = size;
	desc.mip_levels = static_cast<uint32_t>(levels.size());
	desc.format = wi::graphics::Format::R8G8B8A8_UNORM;
	desc.bind_flags = wi::graphics::BindFlag::SHADER_RESOURCE;
	std::vector<wi::graphics::SubresourceData> data;
	for (size_t i = 0; i < levels.size(); i++) data.push_back({levels[i].data(), (size >> i) * 4, 0});
	wi::graphics::Texture texture;
	wi::graphics::GetDevice()->CreateTexture(&desc, data.data(), &texture);
	wi::Resource resource;
	resource.SetTexture(texture);
	return resource;
}

void WorldView::CreateMaterials()
{
	Scene &scene = GetScene();
	auto make = [&](Surface surface, const char *name, float roughness, float metalness, float reflectance) -> MaterialComponent & {
		const Entity e = scene.Entity_CreateMaterial(name);
		this->materials[static_cast<size_t>(surface)] = e;
		MaterialComponent &m = *scene.materials.GetComponent(e);
		m.SetUseVertexColors(true);
		m.SetRoughness(roughness);
		m.SetMetalness(metalness);
		m.SetReflectance(reflectance);
		return m;
	};

	const wi::Resource grain = CreateNoiseTexture(512, false, 0.08f, 1);
	const wi::Resource bumps = CreateNoiseTexture(512, true, 0.9f, 1);
	const wi::Resource waves = CreateNoiseTexture(256, true, 1.3f, 5);

	/* The engine keeps materials in one array, so set each up completely before making the next. */
	{
		MaterialComponent &ground = make(Surface::Ground, "ground", 0.94f, 0, 0.018f);
		ground.textures[MaterialComponent::BASECOLORMAP].resource = grain;
		ground.textures[MaterialComponent::NORMALMAP].resource = bumps;
		ground.SetNormalMapStrength(0.45f);
	}
	make(Surface::Matte, "matte", 0.88f, 0, 0.02f).textures[MaterialComponent::BASECOLORMAP].resource = grain;
	make(Surface::Paint, "paint", 0.34f, 0, 0.04f);
	make(Surface::Steel, "steel", 0.5f, 0.35f, 0.04f);
	make(Surface::Rail, "rail", 0.27f, 0.9f, 0.05f);
	make(Surface::Glass, "glass", 0.06f, 0, 0.06f);
	{
		MaterialComponent &leaves = make(Surface::Leaves, "leaves", 0.85f, 0, 0.02f);
		leaves.SetSubsurfaceScatteringColor({0.35f, 0.5f, 0.12f});
		leaves.SetSubsurfaceScatteringAmount(0.35f);
	}
	{
		MaterialComponent &water = make(Surface::Water, "water", 0.07f, 0, 0.022f);
		water.shaderType = MaterialComponent::SHADERTYPE_WATER;
		water.SetUseVertexColors(false);
		water.SetBaseColor({0.030f, 0.105f, 0.105f, 0.62f});
		water.SetSheenColor({0.55f, 0.24f, 0.30f});
		water.SetRefractionAmount(0.035f);
		water.SetNormalMapStrength(0.22f);
		water.textures[MaterialComponent::NORMALMAP].resource = waves;
		water.texAnimDirection = XMFLOAT2(0.0011f, 0.00025f);
		water.texAnimFrameRate = 60;
		water.SetCastShadow(false);
	}
	/* Houses have textures of their own, from art/textures.py. */
	wchar_t program[MAX_PATH];
	GetModuleFileNameW(nullptr, program, MAX_PATH);
	const std::filesystem::path folder = std::filesystem::path(program).parent_path() / "assets" / "textures";
	for (size_t i = 0; i < art::MATERIALS; i++) {
		const art::Material kind = static_cast<art::Material>(i);
		const std::string name = art::MaterialName(kind);
		const Entity e = this->house_materials[i] = scene.Entity_CreateMaterial(name);
		MaterialComponent &m = *scene.materials.GetComponent(e);
		m.SetUseVertexColors(true);
		m.SetReflectance(0.03f);
		m.SetRoughness(kind == art::Material::Window ? 0.08f : 0.6f);
		m.SetMetalness(0);
		auto load = [&](const std::string &file, wi::resourcemanager::Flags flags) {
			const std::filesystem::path path = folder / file;
			std::error_code error;
			return std::filesystem::exists(path, error) ? wi::resourcemanager::Load(reinterpret_cast<const char *>(path.generic_u8string().c_str()), flags) : wi::Resource();
		};
		using enum wi::resourcemanager::Flags;
		const bool leaves = kind == art::Material::Leaves;
		m.textures[MaterialComponent::BASECOLORMAP].resource = load(name + (leaves ? "_color.png" : "_color.jpg"), IMPORT_BLOCK_COMPRESSED);
		if (leaves) {
			m.SetAlphaRef(0.45f);
			m.SetDoubleSided(true);
			m.SetSubsurfaceScatteringColor({0.35f, 0.5f, 0.12f});
			m.SetSubsurfaceScatteringAmount(0.35f);
		}
		m.textures[MaterialComponent::NORMALMAP].resource = load(name + "_normal.jpg", IMPORT_NORMALMAP);
		m.textures[MaterialComponent::SURFACEMAP].resource = load(name + "_orm.jpg", IMPORT_BLOCK_COMPRESSED);
		if (m.textures[MaterialComponent::SURFACEMAP].resource.IsValid()) {
			m.SetRoughness(1);
			m.SetMetalness(1);
			m.SetOcclusionEnabled_Primary(true);
		}
		m.CreateRenderData();
	}
	for (Surface s : {Surface::Overlay, Surface::Marker}) {
		MaterialComponent &m = make(s, s == Surface::Overlay ? "overlay" : "marker", 1, 0, 0);
		m.shaderType = MaterialComponent::SHADERTYPE_UNLIT;
		m.userBlendMode = wi::enums::BLENDMODE_ALPHA;
		m.SetCastShadow(false);
		m.SetDoubleSided(true);
	}
}

void WorldView::FillMesh(Entity entity, const MeshData &data, Surface surface)
{
	Scene &scene = GetScene();
	MeshComponent &mesh = *scene.meshes.GetComponent(entity);
	const size_t count = data.vertices.size();
	mesh.vertex_positions.resize(count);
	mesh.vertex_normals.resize(count);
	mesh.vertex_uvset_0.resize(count);
	mesh.vertex_colors.resize(count);
	for (size_t i = 0; i < count; i++) {
		const MeshData::Vertex &v = data.vertices[i];
		mesh.vertex_positions[i] = {v.pos[0], v.pos[1], v.pos[2]};
		mesh.vertex_normals[i] = {v.normal[0], v.normal[1], v.normal[2]};
		mesh.vertex_uvset_0[i] = {v.uv[0], v.uv[1]};
		mesh.vertex_colors[i] = v.colour;
	}
	mesh.vertex_tangents.clear();
	mesh.indices.assign(data.indices.begin(), data.indices.end());
	mesh.subsets.clear();
	MeshComponent::MeshSubset &subset = mesh.subsets.emplace_back();
	subset.materialID = this->materials[static_cast<size_t>(surface)];
	subset.indexCount = static_cast<uint32_t>(mesh.indices.size());
	/* Neighbouring chunks must round their shared border in the same way. */
	if (surface == Surface::Ground || surface == Surface::Rail || surface == Surface::Matte || surface == Surface::Steel || surface == Surface::Water) mesh.SetQuantizedPositionsDisabled(true);
	if (surface == Surface::Overlay) mesh.SetDoubleSided(true);
	mesh.CreateRenderData();
}

Entity WorldView::CreateMesh(const MeshData &data, Surface surface)
{
	const Entity entity = GetScene().Entity_CreateMesh("");
	this->FillMesh(entity, data, surface);
	return entity;
}

void WorldView::Place(Entity entity, const Frame &f, double scale)
{
	TransformComponent &t = *GetScene().transforms.GetComponent(entity);
	const XMMATRIX m(
		static_cast<float>(f.right.x), static_cast<float>(f.right.y), static_cast<float>(f.right.z), 0,
		static_cast<float>(f.up.x), static_cast<float>(f.up.y), static_cast<float>(f.up.z), 0,
		static_cast<float>(f.forward.x), static_cast<float>(f.forward.y), static_cast<float>(f.forward.z), 0,
		0, 0, 0, 1);
	XMStoreFloat4(&t.rotation_local, XMQuaternionNormalize(XMQuaternionRotationMatrix(m)));
	t.translation_local = ToFloat3(f.origin);
	t.scale_local = XMFLOAT3(static_cast<float>(scale), static_cast<float>(scale), static_cast<float>(scale));
	t.SetDirty();
}

Entity WorldView::CreateObject(Entity mesh, const Frame &frame, double scale)
{
	Scene &scene = GetScene();
	const Entity entity = scene.Entity_CreateObject("");
	scene.objects.GetComponent(entity)->meshID = mesh;
	this->Place(entity, frame, scale);
	return entity;
}

Entity WorldView::CreateObject(const MeshData &data, Surface surface, const Frame &frame)
{
	return this->CreateObject(this->CreateMesh(data, surface), frame);
}

/* ---- Land. ---- */

void WorldView::SetAltitude(double altitude)
{
	Scene &scene = GetScene();
	if (scene.weathers.GetCount() == 0) return;
	WeatherComponent &w = scene.weathers[0];
	/* Two limits, so that it does not flicker between them. */
	const bool high = altitude > (w.IsVolumetricClouds() ? 1300 : 1100);
	w.SetVolumetricClouds(!high);
	w.SetRealisticSkyAerialPerspective(!high);
	w.fogDensity = this->haze * static_cast<float>(high ? 1200 / altitude : 1);
}

/** Distance from the eye to the closest point of a tile. */
static double DistanceTo(TileKey key, Vec3 eye)
{
	const double size = key.Size(), x = key.x * size, z = key.z * size;
	const double dx = std::max({0.0, x - eye.x, eye.x - x - size}), dz = std::max({0.0, z - eye.z, eye.z - z - size}), dy = std::max(0.0, eye.y - 200);
	return std::sqrt(dx * dx + dy * dy + dz * dz);
}

uint32_t WorldView::WantedRevision(TileKey key) const
{
	auto changed = this->changed_tiles.find(key), field = this->field_tiles.find(key);
	return std::max(changed == this->changed_tiles.end() ? 0 : changed->second, field == this->field_tiles.end() ? 0 : field->second);
}

bool WorldView::IsReady(TileKey key) const
{
	auto tile = this->tiles.find(key);
	return tile != this->tiles.end() && tile->second.ready;
}

/** Show a tile, or the four smaller ones in its place when it is close. */
void WorldView::ShowTile(const World &world, Vec3 eye, TileKey key)
{
	Tile &tile = this->tiles[key];
	tile.used = this->frame;
	const double distance = DistanceTo(key, eye);
	if (!tile.ready || tile.revision != this->WantedRevision(key)) this->wishes.push_back({key, distance / key.Size() - (tile.ready ? 0 : 1)});

	/* Track on a bank needs small triangles, or the ground covers it. */
	const double reach = key.level <= 3 && this->changed_tiles.contains(key) ? 5.0 : 1.6;
	if (key.level > 0 && distance < reach * key.Size()) {
		bool complete = true;
		for (int i = 0; i < 4; i++) {
			const TileKey child{key.level - 1, key.x * 2 + i % 2, key.z * 2 + i / 2};
			if (this->IsReady(child)) continue;
			complete = false;
			this->tiles[child].used = this->frame;
			this->wishes.push_back({child, distance / key.Size()});
		}
		if (complete) {
			for (int i = 0; i < 4; i++) this->ShowTile(world, eye, {key.level - 1, key.x * 2 + i % 2, key.z * 2 + i / 2});
			return;
		}
	}
	if (tile.ready) this->next_visible.push_back(key);
}

void WorldView::SetShown(Tile &tile, bool shown)
{
	if (tile.shown == shown) return;
	tile.shown = shown;
	Scene &scene = GetScene();
	auto set = [&](Entity e) { if (e != INVALID_ENTITY) scene.objects.GetComponent(e)->SetRenderable(shown); };
	set(tile.ground);
	set(tile.crowns);
	for (Entity e : tile.trees) set(e);
}

void WorldView::RemoveTile(Tile &tile)
{
	if (tile.ground != INVALID_ENTITY) this->Remove(tile.ground);
	if (tile.crowns != INVALID_ENTITY) this->Remove(tile.crowns);
	for (Entity e : tile.trees) GetScene().Entity_Remove(e);
}

/** Mesh that all trees with this shape share. It is made when the first one shows up. */
Entity WorldView::TreeMesh(const TreePlace &t, bool near_by)
{
	Entity &mesh = this->tree_meshes[{t.kind, t.variant, t.snow, near_by}];
	if (mesh == INVALID_ENTITY) mesh = this->CreateModelMesh(SplitModel(art::BuildTree(t.kind, t.variant, near_by ? art::Detail::Near : art::Detail::Middle, t.snow)));
	return mesh;
}

void WorldView::FillTile(const TileWorkers::Result &result)
{
	auto found = this->tiles.find(result.key);
	if (found == this->tiles.end()) return;
	Tile &tile = found->second;
	if (tile.ready && result.revision < tile.revision) return;
	Scene &scene = GetScene();
	const bool shown = tile.shown;
	if (tile.ground == INVALID_ENTITY) {
		tile.ground = this->CreateObject(result.model.ground, Surface::Ground);
		if (result.key.level > 4) scene.objects.GetComponent(tile.ground)->SetCastShadow(false);
	} else {
		this->FillMesh(scene.objects.GetComponent(tile.ground)->meshID, result.model.ground, Surface::Ground);
	}
	if (tile.crowns != INVALID_ENTITY) this->Remove(tile.crowns);
	tile.crowns = result.model.crowns.IsEmpty() ? INVALID_ENTITY : this->CreateObject(result.model.crowns, Surface::Leaves);
	for (Entity e : tile.trees) scene.Entity_Remove(e);
	tile.trees.clear();
	for (const TreePlace &t : result.model.trees) tile.trees.push_back(this->CreateObject(this->TreeMesh(t, result.key.level == 0), t.frame, t.size));
	tile.ready = true;
	tile.revision = result.revision;
	/* New objects are always shown. */
	tile.shown = true;
	this->SetShown(tile, shown);
}

/** @param milliseconds Time to spend on tiles that are ready. */
void WorldView::StreamGround(const World &world, Vec3 eye, double milliseconds)
{
	this->frame++;
	const Terrain &t = world.Ground();
	if (this->ground_revision != t.Revision()) {
		this->ground_revision = t.Revision();
		this->changes++;
		for (int cz = 0; cz < t.ChunksZ(); cz++) {
			for (int cx = 0; cx < t.ChunksX(); cx++) {
				uint32_t &seen = this->chunk_revisions[static_cast<size_t>(cz) * t.ChunksX() + cx];
				if (seen == t.ChunkRevision(cx, cz)) continue;
				seen = t.ChunkRevision(cx, cz);
				for (int level = 0; level <= TileKey::MAX_LEVEL; level++) this->changed_tiles[{level, cx >> level, cz >> level}] = this->changes;
			}
		}
	}

	this->UpdateFields(world);

	const auto start = std::chrono::steady_clock::now();
	do {
		const std::vector<TileWorkers::Result> results = this->workers->Take(1);
		if (results.empty()) break;
		this->FillTile(results[0]);
	} while (std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() < milliseconds);

	this->wishes.clear();
	this->next_visible.clear();
	const double size = TileKey{TileKey::MAX_LEVEL}.Size();
	const int across = static_cast<int>(std::ceil((t.SizeX() + Land::BEYOND) / size)), up = static_cast<int>(std::ceil((t.SizeZ() + Land::BEYOND) / size));
	for (int z = -1; z < up; z++) {
		for (int x = -1; x < across; x++) this->ShowTile(world, eye, {TileKey::MAX_LEVEL, x, z});
	}
	for (TileKey key : this->visible) {
		if (std::find(this->next_visible.begin(), this->next_visible.end(), key) == this->next_visible.end()) this->SetShown(this->tiles.at(key), false);
	}
	for (TileKey key : this->next_visible) this->SetShown(this->tiles.at(key), true);
	std::swap(this->visible, this->next_visible);

	this->missing = this->wishes.size();
	std::sort(this->wishes.begin(), this->wishes.end(), [](const Wish &a, const Wish &b) { return a.urgency < b.urgency; });
	std::vector<TileWorkers::Job> jobs;
	for (const Wish &wish : this->wishes) {
		if (jobs.size() >= 48) break;
		const uint32_t revision = this->WantedRevision(wish.key);
		if (this->workers->IsBusyWith(wish.key, revision)) continue;
		const int n = wish.key.Blocks();
		TileWorkers::Job job{wish.key, revision, world.ViewGround(wish.key.x * n - 1, wish.key.z * n - 1, (wish.key.x + 1) * n, (wish.key.z + 1) * n)};
		jobs.push_back(std::move(job));
	}
	this->workers->SetWork(std::move(jobs));

	/* Forget land that nobody has looked at for a while. */
	if (this->frame % 60 == 0) {
		for (auto it = this->tiles.begin(); it != this->tiles.end();) {
			if (it->second.used + 600 > this->frame) {
				++it;
				continue;
			}
			this->RemoveTile(it->second);
			it = this->tiles.erase(it);
		}
	}
}

/** Show the buildings within a few kilometres. */
/** Make the ground again where farmers have been at work. From far away one crop looks much like another. */
void WorldView::UpdateFields(const World &world)
{
	if (this->field_revision == world.FieldRevision() && this->shown_fields.size() == world.Fields().size()) return;
	constexpr int MOST_LEVEL = 4;
	this->field_revision = world.FieldRevision();
	const std::vector<FarmField> &fields = world.Fields();
	const bool first = this->shown_fields.empty();
	this->changes++;
	for (size_t i = 0; i < fields.size(); i++) {
		const std::pair<uint8_t, bool> now{fields[i].crop, fields[i].gone};
		if (i < this->shown_fields.size() && this->shown_fields[i] == now) continue;
		const bool other_shape = i >= this->shown_fields.size() || this->shown_fields[i].second != now.second;
		if (i < this->shown_fields.size()) this->shown_fields[i] = now; else this->shown_fields.push_back(now);
		if (first) continue;
		const Vec2 low = fields[i].Low(), high = fields[i].High();
		for (int level = 0; level <= (other_shape ? TileKey::MAX_LEVEL : MOST_LEVEL); level++) {
			const double size = TileKey{level}.Size();
			for (int z = static_cast<int>(std::floor(low.z / size)); z <= static_cast<int>(std::floor(high.z / size)); z++) {
				for (int x = static_cast<int>(std::floor(low.x / size)); x <= static_cast<int>(std::floor(high.x / size)); x++) this->field_tiles[{level, x, z}] = this->changes;
			}
		}
	}
	this->shown_fields.resize(fields.size());
}

/** Airships, UFOs and other things that nobody asked for. */
void WorldView::ShowVisitors(const World &world)
{
	Scene &scene = GetScene();
	for (auto it = this->visitors.begin(); it != this->visitors.end();) {
		auto now = world.Visitors().find(it->first);
		if (now != world.Visitors().end() && now->second.kind == it->second.kind) {
			++it;
			continue;
		}
		for (Entity e : {it->second.body, it->second.rotor, it->second.fire}) if (e != INVALID_ENTITY) this->Remove(e);
		it = this->visitors.erase(it);
	}
	for (const auto &[id, v] : world.Visitors()) {
		VisitorView &view = this->visitors[id];
		const Vec3 pos{v.pos.x, v.height, v.pos.z};
		if (view.body == INVALID_ENTITY) {
			view.kind = v.kind;
			view.body = this->CreateObject(BuildVisitor(v.kind), Surface::Paint);
			if (v.kind == VisitorKind::Helicopter) view.rotor = this->CreateObject(BuildRotor(), Surface::Steel);
			view.pos = pos;
			view.heading = v.heading;
		}
		/* Follow the simulation smoothly. */
		const double part = Distance(view.pos, pos) > 60 ? 1 : std::min(1.0, static_cast<double>(scene.dt) * 9);
		view.pos = view.pos + (pos - view.pos) * part;
		view.heading += WrapAngle(v.heading - view.heading) * std::min(1.0, static_cast<double>(scene.dt) * 3);
		const bool ufo = v.kind == VisitorKind::SmallUfo || v.kind == VisitorKind::BigUfo;
		const double seconds = static_cast<double>(world.TickCount()) / TICKS_PER_SECOND;
		this->Place(view.body, Frame::Upright(view.pos, ufo ? std::fmod(seconds * 0.9, 2 * PI) : view.heading));
		if (view.rotor != INVALID_ENTITY) this->Place(view.rotor, Frame::Upright(view.pos, std::fmod(seconds * 21, 2 * PI)));

		const bool burns = v.stage == VisitorStage::Burning && v.target < world.Industries().size();
		if (burns && view.fire == INVALID_ENTITY) view.fire = this->CreateObject(BuildFlames(), Surface::Marker);
		if (view.fire == INVALID_ENTITY) continue;
		scene.objects.GetComponent(view.fire)->SetRenderable(burns);
		if (!burns) continue;
		const Vec2 at = world.Industries()[v.target].pos;
		this->Place(view.fire, Frame::Upright({at.x, world.Ground().HeightAt(at) + 2, at.z}, seconds), 2.2 + 0.5 * std::sin(seconds * 11));
	}
}

/** Fences around the land that companies bought. */
void WorldView::ShowPlots(const World &world, Vec3 eye)
{
	constexpr double REACH = 2500;
	uint64_t state = world.Plots().size();
	for (const auto &[key, owner] : world.Plots()) state = (state ^ (static_cast<uint64_t>(static_cast<uint32_t>(key.first)) << 32 | static_cast<uint32_t>(key.second)) ^ static_cast<uint64_t>(world.GetCompany(owner).colour) << 24) * 0x100000001B3ull;
	if (state == this->shown_plots && (world.Plots().empty() || Distance(eye.Flat(), this->plots_around) < REACH / 3)) return;
	this->shown_plots = state;
	this->plots_around = eye.Flat();
	if (this->plots != INVALID_ENTITY) this->Remove(this->plots);
	const MeshData mesh = BuildPlots(world, this->plots_around, REACH);
	this->plots = mesh.IsEmpty() ? INVALID_ENTITY : this->CreateObject(mesh, Surface::Matte);
}

void WorldView::StreamBuildings(const World &world, Vec3 eye, size_t most)
{
	/* Metres up to which a building gets each level of detail. It keeps the better one a little longer. */
	constexpr double NEAR_BY = 170, MIDDLE = 700, SHOW = 4500, KEEP = 1.12;
	const std::vector<Building> &all = world.Buildings();
	for (auto it = this->buildings.begin(); it != this->buildings.end();) {
		const bool same = it->first < all.size() && all[it->first].pos == it->second.pos && all[it->first].height == it->second.height;
		if (same && Distance(it->second.pos, eye.Flat()) < SHOW * KEEP) {
			++it;
			continue;
		}
		if (it->second.model != INVALID_ENTITY) this->Remove(it->second.model);
		it = this->buildings.erase(it);
	}
	for (uint32_t i = 0; i < all.size() && most > 0; i++) {
		const Building &b = all[i];
		const Vec2 away = b.pos - eye.Flat();
		if (std::abs(away.x) > SHOW || std::abs(away.z) > SHOW) continue;
		auto old = this->buildings.find(i);
		const bool is_new = old == this->buildings.end();
		const double height = is_new ? 0 : old->second.ground;
		const double distance = std::max(0.0, Distance(Vec3{b.pos.x, height, b.pos.z}, is_new ? Vec3{eye.x, 0, eye.z} : eye) - std::max(b.half_size.x, b.half_size.z));
		if (is_new && distance > SHOW) continue;
		auto within = [&](double reach, art::Detail detail) { return distance < reach * (!is_new && old->second.detail <= detail ? KEEP : 1); };
		const art::Detail detail = within(NEAR_BY, art::Detail::Near) ? art::Detail::Near : within(MIDDLE, art::Detail::Middle) ? art::Detail::Middle : art::Detail::Far;
		if (!is_new && old->second.detail == detail) continue;
		most--;
		art::Model model = art::BuildBuilding(world, i, detail);
		model.Freeze(0); // The machines rest for now.
		const double ground = b.kind == BuildingKind::RigPlatform ? Land::WATER_LEVEL : world.Ground().HeightAt(b.pos);
		const Frame f = Frame::Upright({b.pos.x, ground, b.pos.z}, b.heading);
		BuildingView &view = this->buildings[i];
		if (view.model != INVALID_ENTITY) this->Remove(view.model);
		view.pos = b.pos;
		view.height = b.height;
		view.ground = ground;
		view.detail = detail;
		if (detail == art::Detail::Far) {
			const MeshData mesh = FlattenModel(model);
			view.model = mesh.IsEmpty() ? INVALID_ENTITY : this->CreateObject(mesh, Surface::Matte, f);
		} else {
			view.model = this->ShowHouses(SplitModel(model), f);
		}
	}
}

/** One object for all houses of a part of a square, with a piece for each material. */
Entity WorldView::CreateModelMesh(const HouseParts &parts)
{
	Scene &scene = GetScene();
	size_t vertices = 0, indices = 0;
	for (const MeshData &p : parts) {
		vertices += p.vertices.size();
		indices += p.indices.size();
	}
	if (indices == 0) return INVALID_ENTITY;
	const Entity entity = scene.Entity_CreateMesh("");
	MeshComponent &mesh = *scene.meshes.GetComponent(entity);
	mesh.vertex_positions.reserve(vertices);
	mesh.vertex_normals.reserve(vertices);
	mesh.vertex_uvset_0.reserve(vertices);
	mesh.vertex_colors.reserve(vertices);
	mesh.indices.reserve(indices);
	mesh.subsets.clear();
	for (size_t i = 0; i < parts.size(); i++) {
		if (parts[i].IsEmpty()) continue;
		const uint32_t first = static_cast<uint32_t>(mesh.vertex_positions.size());
		MeshComponent::MeshSubset &subset = mesh.subsets.emplace_back();
		subset.materialID = this->house_materials[i];
		subset.indexOffset = static_cast<uint32_t>(mesh.indices.size());
		subset.indexCount = static_cast<uint32_t>(parts[i].indices.size());
		for (const MeshData::Vertex &v : parts[i].vertices) {
			mesh.vertex_positions.push_back({v.pos[0], v.pos[1], v.pos[2]});
			mesh.vertex_normals.push_back({v.normal[0], v.normal[1], v.normal[2]});
			mesh.vertex_uvset_0.push_back({v.uv[0], v.uv[1]});
			mesh.vertex_colors.push_back(v.colour);
		}
		for (uint32_t k : parts[i].indices) mesh.indices.push_back(first + k);
	}
	mesh.SetQuantizedPositionsDisabled(true);
	mesh.CreateRenderData();
	return entity;
}

Entity WorldView::ShowHouses(const HouseParts &parts, const Frame &frame)
{
	const Entity mesh = this->CreateModelMesh(parts);
	return mesh == INVALID_ENTITY ? INVALID_ENTITY : this->CreateObject(mesh, frame);
}

/** Show houses and roads, square by square. */
void WorldView::StreamTowns(const World &world, Vec3 eye, bool all)
{
	/* Up to here houses have all details, or most of them, and roads have theirs. */
	constexpr double NEAR_BY = 150, MIDDLE = 600, DETAIL = 1100, SHOW = 9000, KEEP = 1.12;
	if (this->town_revision != world.Revision()) {
		/* Which squares have anything at all? */
		this->town_revision = world.Revision();
		std::set<std::pair<int, int>> places;
		auto add = [&](Vec2 p) { places.emplace(static_cast<int>(std::floor(p.x / TOWN_CELL)), static_cast<int>(std::floor(p.z / TOWN_CELL))); };
		for (const auto &[id, h] : world.Houses()) add(h.pos);
		for (const auto &[id, r] : world.Roads().Roads()) add(r.At(r.Length() / 2).pos.Flat());
		for (const auto &[place, cell] : this->town_cells) places.insert(place); // They may have become empty.
		this->town_places.assign(places.begin(), places.end());
	}
	const auto start = std::chrono::steady_clock::now();
	auto finish = [&] { if (!all) this->worst_town_ms = std::max(this->worst_town_ms, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count()); };
	const size_t looks = all ? this->town_places.size() : std::min<size_t>(this->town_places.size(), 150);
	for (size_t i = 0; i < looks; i++) {
		if (this->next_town_place >= this->town_places.size()) this->next_town_place = 0;
		const std::pair<int, int> place = this->town_places[this->next_town_place]; // It moves on when this square is complete.
		this->next_town_place++;
		const double distance = Distance(eye, Vec3{(place.first + 0.5) * TOWN_CELL, world.GetLand().WATER_LEVEL, (place.second + 0.5) * TOWN_CELL});
		auto found = this->town_cells.find(place);
		if (distance > SHOW) {
			if (found == this->town_cells.end() || distance < SHOW * 1.1) continue;
			for (Entity e : found->second.entities) this->Remove(e);
			for (TownCell::Piece &q : found->second.pieces) if (q.houses != INVALID_ENTITY) this->Remove(q.houses);
			this->town_cells.erase(found);
			continue;
		}
		TownCell &cell = this->town_cells[place];
		const bool is_new = found == this->town_cells.end();
		Frame f;
		f.origin = {place.first * TOWN_CELL, 0, place.second * TOWN_CELL};
		auto reach = [&](Vec2 low, double size) {
			const Vec2 closest{std::clamp(eye.x, low.x, low.x + size), std::clamp(eye.z, low.z, low.z + size)};
			return std::hypot(Distance(closest, eye.Flat()), std::max(0.0, eye.y - world.Ground().PeekHeightAt(closest)));
		};
		const bool far_off = reach(f.origin.Flat(), TOWN_CELL) > (is_new || cell.with_houses ? MIDDLE : MIDDLE * KEEP);
		auto spent = [&] { return !all && std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() > 3; };
		if (!far_off) {
			for (int i = 0; i < TOWN_PARTS * TOWN_PARTS; i++) {
				if (spent()) {
					this->next_town_place--;
					return finish();
				} // The rest comes in the next frame, and until then the houses of before stay.
				TownCell::Piece &q = cell.pieces[i];
				const Vec2 low = f.origin.Flat() + Vec2{(i % TOWN_PARTS) * TOWN_CELL / TOWN_PARTS, (i / TOWN_PARTS) * TOWN_CELL / TOWN_PARTS};
				const int detail = reach(low, TOWN_CELL / TOWN_PARTS) < (q.detail == 2 ? NEAR_BY * KEEP : NEAR_BY) ? 2 : 1;
				const uint64_t houses = HousesState(world, place.first, place.second, i);
				if (q.detail == detail && q.state == houses) continue;
				const Entity before = q.houses;
				q = {detail, houses, this->ShowHouses(BuildHouses(world, place.first, place.second, i, detail == 2), f)};
				if (before != INVALID_ENTITY) this->Remove(before);
			}
		}
		const uint64_t state = TownCellState(world, place.first, place.second);
		const bool simple = distance > (!is_new && !cell.simple ? DETAIL * 1.15 : DETAIL);
		if (is_new || cell.state != state || cell.simple != simple || cell.with_houses != far_off) {
			for (Entity e : cell.entities) this->Remove(e);
			cell.entities.clear();
			cell.state = state;
			cell.simple = simple;
			cell.with_houses = far_off;
			const TownModel model = BuildTownCell(world, place.first, place.second, simple, far_off);
			auto show = [&](const MeshData &mesh, Surface surface) { if (!mesh.IsEmpty()) cell.entities.push_back(this->CreateObject(mesh, surface, f)); };
			show(model.matte, Surface::Matte);
			show(model.steel, Surface::Steel);
			show(model.glass, Surface::Glass);
			show(model.leaves, Surface::Leaves);
		}
		if (far_off) {
			for (TownCell::Piece &q : cell.pieces) {
				if (q.houses != INVALID_ENTITY) this->Remove(q.houses);
				q = {};
			}
		}
		if (spent()) break;
	}
	finish();
}

/** Sea, lakes and rivers of a new map. */
void WorldView::AddWater(const World &world)
{
	const Land &land = world.GetLand();
	auto show = [&](const MeshData &mesh, bool reflect) {
		if (mesh.IsEmpty()) return;
		const Entity water = this->CreateObject(mesh, Surface::Water);
		ObjectComponent &object = *GetScene().objects.GetComponent(water);
		object.SetCastShadow(false);
		object.SetRequestPlanarReflection(reflect);
	};
	constexpr double TILE = 4096;
	for (double z = -Land::BEYOND; z < world.Ground().SizeZ() + Land::BEYOND; z += TILE) {
		for (double x = -Land::BEYOND; x < world.Ground().SizeX() + Land::BEYOND; x += TILE) show(BuildSeaMesh({x, z}, {x + TILE, z + TILE}), true);
	}
	for (const Lake &lake : land.Plan()->Lakes()) show(BuildLakeMesh(land, lake), false);
	constexpr size_t PIECE = 64;
	for (const River &river : land.Plan()->Rivers()) {
		for (size_t i = 0; i + 1 < river.points.size(); i += PIECE) show(BuildFlowMesh(river, i, std::min(i + PIECE, river.points.size() - 1)), false);
	}
}

void WorldView::Create(const World &world, Vec3 eye)
{
	Scene &scene = GetScene();
	scene.Clear();
	*this = WorldView();
	this->CreateMaterials();

	this->workers = std::make_unique<TileWorkers>();
	this->chunk_revisions.assign(static_cast<size_t>(world.Ground().ChunksX()) * world.Ground().ChunksZ(), 1);
	do {
		this->StreamGround(world, eye, 1000);
		if (!this->IsSettled()) std::this_thread::sleep_for(std::chrono::milliseconds(2));
	} while (!this->IsSettled());
	this->StreamBuildings(world, eye, SIZE_MAX);

	this->StreamTowns(world, eye, true);

	const Land &land = world.GetLand();
	if (land.Plan() != nullptr) this->AddWater(world);
	constexpr double STRIP = 1024;
	for (int river = land.FirstRiver(); river <= land.LastRiver(); river++) {
		for (double x = -Land::BEYOND; x < world.Ground().SizeX() + Land::BEYOND; x += STRIP) {
			const Entity water = this->CreateObject(BuildRiverMesh(land, river, x, x + STRIP), Surface::Water);
			scene.objects.GetComponent(water)->SetCastShadow(false);
			scene.objects.GetComponent(water)->SetRequestPlanarReflection(true);
		}
	}

	this->bogie_mesh = this->CreateMesh(BuildBogie(), Surface::Steel);
	this->wheel_mesh = this->CreateMesh(BuildWheelset(), Surface::Steel);
	this->barrier_mesh = this->CreateMesh(BuildBarrier(), Surface::Paint);
	this->marker_mesh = this->CreateMesh(BuildMarker(), Surface::Marker);
	for (int i = 0; i < 2; i++) this->lamp_meshes[i] = this->CreateMesh(BuildLamp(i == 1), Surface::Marker);
	for (int i = 0; i < 2; i++) this->arm_meshes[i] = this->CreateMesh(BuildSignalArm(i == 1), Surface::Paint);

	this->sun = scene.Entity_CreateLight("sun", XMFLOAT3(0, 0, 0), XMFLOAT3(1, 1, 1), 8, 100, LightComponent::DIRECTIONAL);
	LightComponent &light = *scene.lights.GetComponent(this->sun);
	light.SetCastShadow(true);
	light.cascade_distances = {40, 160, 700, 3200};
	this->SetDaylight(Daylight::Noon);
	this->Sync(world, eye);
}

void WorldView::SetDaylight(Daylight daylight)
{
	Scene &scene = GetScene();
	if (scene.weathers.GetCount() == 0) scene.weathers.Create(CreateEntity());
	WeatherComponent &w = scene.weathers[0];
	const bool noon = daylight == Daylight::Noon;
	w.SetRealisticSky(true);
	w.SetRealisticSkyAerialPerspective(true);
	w.SetVolumetricClouds(true);
	w.SetVolumetricCloudsCastShadow(false);
	w.volumetricCloudParameters.layerFirst.coverageAmount = noon ? 0.55f : 1.0f;
	w.ambient = noon ? XMFLOAT3(0.42f, 0.41f, 0.42f) : XMFLOAT3(0.24f, 0.24f, 0.30f);
	w.fogStart = 700;
	w.fogDensity = this->haze = noon ? 0.00006f : 0.00014f;
	w.windDirection = XMFLOAT3(0.6f, 0, 0.2f);
	w.windSpeed = 1.2f;

	TransformComponent &t = *scene.transforms.GetComponent(this->sun);
	t.ClearTransform();
	t.RotateRollPitchYaw(noon ? XMFLOAT3(XMConvertToRadians(52), XMConvertToRadians(-38), 0) : XMFLOAT3(XMConvertToRadians(77), XMConvertToRadians(-68), 0));
	t.SetDirty();
	LightComponent &light = *scene.lights.GetComponent(this->sun);
	light.color = noon ? XMFLOAT3(1.0f, 0.90f, 0.74f) : XMFLOAT3(1.0f, 0.86f, 0.70f);
	light.intensity = noon ? 10.5f : 10.0f;
}

/** A number that changes when the pile on a platform has to look different. */
static uint64_t WaitingState(const Facility &f)
{
	uint64_t state = 0;
	if (!f.IsStation()) return state;
	for (size_t c = 0; c < CARGO_TYPES; c++) state = state * 1099511628211ull + (f.Cargo(static_cast<CargoType>(c)).Waiting() + 3) / 4;
	return state;
}

void WorldView::Sync(const World &world, Vec3 eye)
{
	/* Changes near the player show at once, and new land appears a little later. */
	this->StreamGround(world, eye, 3);
	this->StreamBuildings(world, eye, 3);
	this->StreamTowns(world, eye, false);

	this->UpdateCrossings(world);
	this->ShowVisitors(world);
	this->ShowPlots(world, eye);

	/* Cargo and people on the platforms. */
	for (auto &[id, view] : this->facilities) {
		auto f = world.Facilities().find(id);
		if (f == world.Facilities().end() || WaitingState(f->second) == view.waiting) continue;
		view.waiting = WaitingState(f->second);
		if (view.heap != INVALID_ENTITY) this->Remove(view.heap);
		const MeshData heap = BuildWaiting(world, f->second);
		view.heap = heap.IsEmpty() ? INVALID_ENTITY : this->CreateObject(heap, Surface::Matte);
	}

	if (this->shown_revision == world.Revision()) {
		if (this->shown_tick != world.TickCount()) this->UpdateLamps(world, false);
		return;
	}
	this->shown_revision = world.Revision();
	/* Towns build all the time, and that does not change the tracks. */
	const uint64_t tracks = this->CountTracks(world);
	if (tracks == this->shown_tracks) {
		this->UpdateLamps(world, false);
		return;
	}
	this->shown_tracks = tracks;
	this->ShowTrackside(world);

	/* Tracks are few, so make all of them again. Neighbours decide where buffer stops go. */
	for (auto &[id, view] : this->sections) {
		for (Entity e : view.entities) this->Remove(e);
	}
	this->sections.clear();
	for (auto &[id, view] : this->facilities) {
		for (Entity e : view.entities) this->Remove(e);
		if (view.heap != INVALID_ENTITY) this->Remove(view.heap);
	}
	this->facilities.clear();
	for (const auto &[id, f] : world.Facilities()) {
		FacilityView &view = this->facilities[id];
		const FacilityModel model = f.IsOnRoad() ? BuildRoadFacilityModel(world, f) : BuildFacilityModel(world, f);
		view.entities.push_back(this->CreateObject(model.matte, Surface::Matte));
		view.entities.push_back(this->CreateObject(model.steel, Surface::Steel));
		view.entities.push_back(this->CreateObject(model.glass, Surface::Glass));
		view.waiting = WaitingState(f);
		const MeshData heap = BuildWaiting(world, f);
		if (!heap.IsEmpty()) view.heap = this->CreateObject(heap, Surface::Matte);
	}
	constexpr double STRETCH = 200;
	for (const auto &[id, section] : world.Sections()) {
		SectionView &view = this->sections[id];
		const double length = section.alignment.HorizontalLength();
		for (double s = 0; s < length; s += STRETCH) {
			const TrackMeshes meshes = BuildTrackMeshes(world, section, s, std::min(length, s + STRETCH));
			if (!meshes.matte.IsEmpty()) view.entities.push_back(this->CreateObject(meshes.matte, Surface::Matte));
			if (!meshes.steel.IsEmpty()) view.entities.push_back(this->CreateObject(meshes.steel, Surface::Steel));
			if (!meshes.rails.IsEmpty()) view.entities.push_back(this->CreateObject(meshes.rails, Surface::Rail));
		}
	}
}

/** A number that changes with every track, station and signal. */
uint64_t WorldView::CountTracks(const World &world) const
{
	uint64_t state = 1;
	auto add = [&state](uint64_t v) { state = (state ^ v) * 0x100000001B3ull + 0x9E3779B97F4A7C15ull; };
	auto number = [&add](double v) { add(static_cast<uint64_t>(static_cast<int64_t>(v * 1000))); };
	for (const auto &[id, s] : world.Sections()) {
		add(id);
		add(s.owner);
		number(s.alignment.Length());
		number(s.alignment.AtStation(0).pos.y);
	}
	for (const auto &[id, n] : world.Nodes()) add(uint64_t{id} << 8 | n.sections.size());
	for (const auto &[id, f] : world.Facilities()) {
		add(id);
		add(world.GetCompany(f.owner).colour);
	}
	for (const auto &[id, s] : world.Signals()) {
		add(uint64_t{id} << 16 | static_cast<uint64_t>(s.type) << 8 | s.faces);
		number(s.at);
	}
	return state;
}

/** Lights and barriers where a road crosses a track. */
void WorldView::UpdateCrossings(const World &world)
{
	Scene &scene = GetScene();
	const std::vector<LevelCrossing> &all = world.Roads().Crossings();
	if (all != this->shown_crossings) {
		for (const CrossingView &v : this->crossings) {
			for (Entity e : v.barriers) if (e != INVALID_ENTITY) scene.Entity_Remove(e);
			for (Entity e : v.lamps) if (e != INVALID_ENTITY) scene.Entity_Remove(e);
		}
		this->crossings.clear();
		this->shown_crossings = all;
		for (const LevelCrossing &c : all) {
			CrossingView v;
			for (const Frame &post : CrossingPosts(world, c)) {
				if (v.count == 2) break;
				v.posts[v.count] = post;
				v.posts[v.count].origin = post.At(0, 0.98, 0);
				v.barriers[v.count] = this->CreateObject(this->barrier_mesh, v.posts[v.count]);
				for (int lamp = 0; lamp < 2; lamp++) {
					Frame f = post;
					f.origin = post.At(8.6 + (lamp == 0 ? -0.2 : 0.2), 2.45, 0.14);
					v.lamps[v.count * 2 + lamp] = this->CreateObject(this->lamp_meshes[0], f, 0.8);
					scene.objects.GetComponent(v.lamps[v.count * 2 + lamp])->SetRenderable(false);
				}
				v.count++;
			}
			v.raised = -1; // To place it for the first time.
			this->crossings.push_back(v);
		}
	}
	for (size_t i = 0; i < this->crossings.size(); i++) {
		CrossingView &v = this->crossings[i];
		const bool closed = i < world.CrossingStates().size() && world.CrossingStates()[i] != CrossingState::Open; // A new crossing has no state before the next step.
		const bool left = world.TickCount() / 10 % 2 == 0;
		for (int k = 0; k < v.count * 2; k++) scene.objects.GetComponent(v.lamps[k])->SetRenderable(closed && (k % 2 == 0) == left);
		const double goal = closed ? 0 : 1;
		if (v.raised == goal) continue;
		v.raised = v.raised < 0 ? goal : std::clamp(v.raised + (closed ? -1 : 1) * static_cast<double>(scene.dt) * 0.6, 0.0, 1.0);
		const double angle = v.raised * 1.45;
		for (int k = 0; k < v.count; k++) {
			Frame f = v.posts[k];
			const Vec3 right = f.right;
			f.right = right * std::cos(angle) + f.up * std::sin(angle);
			f.up = f.up * std::cos(angle) - right * std::sin(angle);
			this->Place(v.barriers[k], f);
		}
	}
}

void WorldView::ShowRoadVehicles(const World &world, const std::map<TrainID, std::vector<RoadVehiclePose>> &shown)
{
	Scene &scene = GetScene();
	auto remove = [&scene](RoadVehicleView &v) {
		for (Entity &e : v.parts) {
			if (e != INVALID_ENTITY) scene.Entity_Remove(e);
			e = INVALID_ENTITY;
		}
	};
	for (auto it = this->road_vehicles.begin(); it != this->road_vehicles.end();) {
		if (auto still = shown.find(it->first.first); still != shown.end() && it->first.second < still->second.size()) {
			++it;
			continue;
		}
		remove(it->second);
		it = this->road_vehicles.erase(it);
	}
	for (const auto &[id, poses] : shown) for (size_t part = 0; part < poses.size(); part++) {
		const RoadVehiclePose &pose = poses[part];
		const RoadVehicle &vehicle = world.RoadVehicles().at(id);
		const std::tuple<VehicleKind, uint8_t, uint8_t> key{vehicle.vehicles[0].kind, world.ColourOf(vehicle), static_cast<uint8_t>(part)};
		auto [it, is_new] = this->road_vehicles.try_emplace({id, static_cast<uint8_t>(part)});
		RoadVehicleView &v = it->second;
		if (is_new || v.model != key) {
			remove(v);
			v.model = key;
			auto [model, missing_model] = this->road_models.try_emplace(key);
			if (missing_model) {
				const VehicleMeshes meshes = BuildRoadVehicleBody(std::get<0>(key), std::get<1>(key), std::get<2>(key));
				model->second = {this->CreateMesh(meshes.paint, Surface::Paint), this->CreateMesh(meshes.metal, Surface::Steel), meshes.load.IsEmpty() ? INVALID_ENTITY : this->CreateMesh(meshes.load, Surface::Matte)};
			}
			for (int i = 0; i < 3; i++) if (model->second[i] != INVALID_ENTITY) v.parts[i] = this->CreateObject(model->second[i], Frame{});
		}

		/* The body rests on both axles. */
		Frame body;
		body.origin = (pose.front + pose.rear) * 0.5;
		const Vec3 along = pose.front - pose.rear;
		body.forward = along * (1 / std::max(0.01, Length(along)));
		const double flat = std::max(0.01, std::hypot(body.forward.x, body.forward.z));
		body.right = {body.forward.z / flat, 0, -body.forward.x / flat};
		body.up = {-body.forward.y * body.forward.x / flat, flat, -body.forward.y * body.forward.z / flat};
		if (vehicle.wreck_ticks > 0) {
			/* On its side. */
			const Vec3 right = body.right;
			body.right = right * std::cos(1.35) + body.up * std::sin(1.35);
			body.up = body.up * std::cos(1.35) - right * std::sin(1.35);
			body.origin.y += 1.2;
		}
		for (int i = 0; i < 2; i++) this->Place(v.parts[i], body);
		if (v.parts[2] != INVALID_ENTITY) {
			const double full = static_cast<double>(vehicle.Amount()) / std::max(1u, vehicle.Spec().capacity);
			scene.objects.GetComponent(v.parts[2])->SetRenderable(full > 0);
			body.origin = body.origin - body.up * (0.9 * (1 - full));
			this->Place(v.parts[2], body);
		}
	}
}

/** Make the signals and the motors of switches. */
void WorldView::ShowTrackside(const World &world)
{
	for (Entity e : this->trackside) this->Remove(e);
	this->trackside.clear();
	for (const auto &[id, v] : this->signals) {
		GetScene().Entity_Remove(v.red_lamp);
		GetScene().Entity_Remove(v.green_lamp);
	}
	this->signals.clear();
	for (const auto &[id, s] : world.Signals()) {
		const FacilityModel model = BuildSignalModel(world, s);
		this->trackside.push_back(this->CreateObject(model.matte, Surface::Matte));
		this->trackside.push_back(this->CreateObject(model.steel, Surface::Steel));
		for (bool reversed : {false, true}) {
			if (!s.Faces(reversed)) continue;
			const Entity *const looks = s.semaphore ? this->arm_meshes : this->lamp_meshes;
			this->signals.emplace(id, SignalView{reversed, false, this->CreateObject(looks[0], SignalLamp(world, s, reversed, false)), this->CreateObject(looks[1], SignalLamp(world, s, reversed, true))});
		}
	}
	for (const auto &[id, node] : world.Nodes()) {
		if (world.GetNetwork().IsSwitch(id)) this->trackside.push_back(this->CreateObject(BuildSwitchStand(world, id), Surface::Matte));
	}
	this->UpdateLamps(world, true);
}

void WorldView::UpdateLamps(const World &world, bool all)
{
	this->shown_tick = world.TickCount();
	for (auto &[id, v] : this->signals) {
		const bool green = world.IsSignalGreen(id, v.reversed);
		if (green == v.green && !all) continue;
		v.green = green;
		GetScene().objects.GetComponent(v.red_lamp)->SetRenderable(!green);
		GetScene().objects.GetComponent(v.green_lamp)->SetRenderable(green);
	}
}

void WorldView::Remove(Entity object)
{
	Scene &scene = GetScene();
	const Entity mesh = scene.objects.GetComponent(object)->meshID;
	scene.Entity_Remove(object);
	scene.Entity_Remove(mesh);
}

void WorldView::ShowTrains(const World &world, const std::map<TrainID, Train> &shown)
{
	Scene &scene = GetScene();
	for (auto it = this->trains.begin(); it != this->trains.end();) {
		auto train = shown.find(it->first);
		const bool same = train != shown.end() && std::equal(it->second.begin(), it->second.end(), train->second.vehicles.begin(), train->second.vehicles.end(), [colour = train == shown.end() ? uint8_t{0} : world.ColourOf(train->second)](const VehicleView &a, const Vehicle &b) { return a.kind == b.kind && a.colour == colour; });
		if (same) {
			++it;
			continue;
		}
		for (const VehicleView &v : it->second) {
			for (Entity e : v.body) this->Remove(e);
			if (v.load != INVALID_ENTITY) this->Remove(v.load);
			for (Entity e : v.bogies) scene.Entity_Remove(e);
			for (Entity e : v.wheelsets) scene.Entity_Remove(e);
		}
		it = this->trains.erase(it);
	}
	for (const auto &[id, train] : shown) {
		std::vector<VehicleView> &vehicles = this->trains[id];
		while (vehicles.size() < train.vehicles.size()) {
			const VehicleKind kind = train.vehicles[vehicles.size()].kind;
			const uint8_t colour = world.ColourOf(train);
			const VehicleMeshes model = BuildVehicleBody(kind, colour);
			VehicleView v{kind, colour};
			v.body[0] = this->CreateObject(model.paint, Surface::Paint);
			v.body[1] = this->CreateObject(model.metal, Surface::Steel);
			v.load = model.load.IsEmpty() ? INVALID_ENTITY : this->CreateObject(model.load, Surface::Matte);
			for (Entity &e : v.bogies) e = this->CreateObject(this->bogie_mesh, {});
			for (Entity &e : v.wheelsets) e = this->CreateObject(this->wheel_mesh, {});
			vehicles.push_back(v);
		}
		this->MoveTrain(world, train, vehicles);
	}
}

void WorldView::MoveTrain(const World &world, const Train &train, const std::vector<VehicleView> &vehicles)
{
	const std::vector<VehiclePose> poses = TrainPoses(world, train);
	for (size_t i = 0; i < poses.size(); i++) {
		const VehiclePose &p = poses[i];
		const VehicleView &v = vehicles[i];

		/* The body rests on both bogies and does not bend. */
		Frame body;
		body.origin = (p.front.pos + p.rear.pos) * 0.5;
		const Vec3 along = p.front.pos - p.rear.pos;
		body.forward = along * (1 / Length(along));
		const double flat = std::hypot(body.forward.x, body.forward.z);
		body.right = {body.forward.z / flat, 0, -body.forward.x / flat};
		body.up = {-body.forward.y * body.forward.x / flat, flat, -body.forward.y * body.forward.z / flat};
		for (Entity e : v.body) this->Place(e, body);
		if (v.load != INVALID_ENTITY) {
			const double full = train.test ? 1 : static_cast<double>(train.vehicles[i].Amount()) / GetVehicleSpec(v.kind).capacity;
			GetScene().objects.GetComponent(v.load)->SetRenderable(full > 0);
			Frame load = body;
			load.origin = load.origin - load.up * (1.45 * (1 - full));
			this->Place(v.load, load);
		}

		for (int b = 0; b < 2; b++) {
			const TrackPose &pivot = b == 0 ? p.front : p.rear;
			const double distance = b == 0 ? p.front_distance : p.rear_distance;
			this->Place(v.bogies[b], Frame::OnTrack(pivot));
			for (int w = 0; w < 2; w++) {
				/* Each axle sits on the rail itself, and turns by the distance it has rolled. */
				const double at = distance + (w == 0 ? WHEELBASE / 2 : -WHEELBASE / 2);
				Frame f = Frame::OnTrack(RoutePose(world, train, at));
				f.origin = f.origin + f.up * WHEEL_RADIUS;
				const double angle = std::fmod(at / WHEEL_RADIUS, 2 * PI);
				const Vec3 forward = f.forward * std::cos(angle) - f.up * std::sin(angle);
				f.up = f.up * std::cos(angle) + f.forward * std::sin(angle);
				f.forward = forward;
				this->Place(v.wheelsets[b * 2 + w], f);
			}
		}
	}
}

double WorldView::LargestWheelOffset(const World &world) const
{
	const Scene &scene = GetScene();
	double largest = 0;
	std::vector<Entity> wheelsets;
	for (const auto &[id, vehicles] : this->trains) {
		for (const VehicleView &v : vehicles) wheelsets.insert(wheelsets.end(), std::begin(v.wheelsets), std::end(v.wheelsets));
	}
	{
		for (Entity e : wheelsets) {
			const XMFLOAT3 &t = scene.transforms.GetComponent(e)->translation_local;
			const Vec3 centre{t.x, t.y, t.z};
			double nearest = INFINITY;
			for (const auto &[id, section] : world.Sections()) {
				const Alignment &a = section.alignment;
				auto distance = [&](double s) { return Distance(a.AtStation(s).pos, centre); };
				double best = 0, closest = INFINITY;
				for (double s = 0; s <= a.HorizontalLength() + 2; s += 2) {
					const double d = distance(s);
					if (d < closest) {
						closest = d;
						best = s;
					}
				}
				for (double step = 1; step > 0.001; step /= 2) {
					for (double s : {best - step, best + step}) {
						const double d = distance(s);
						if (d < closest) {
							closest = d;
							best = s;
						}
					}
				}
				nearest = std::min(nearest, closest);
			}
			largest = std::max(largest, std::abs(nearest - WHEEL_RADIUS));
		}
	}
	return largest;
}

void WorldView::UpdateOverlay(Entity &entity, const MeshData &data)
{
	Scene &scene = GetScene();
	if (data.IsEmpty()) {
		if (entity != INVALID_ENTITY) scene.objects.GetComponent(entity)->SetRenderable(false);
		return;
	}
	if (entity == INVALID_ENTITY) {
		entity = this->CreateObject(data, Surface::Overlay);
		scene.objects.GetComponent(entity)->SetCastShadow(false);
		scene.objects.GetComponent(entity)->SetNotVisibleInReflections(true);
	} else {
		this->FillMesh(scene.objects.GetComponent(entity)->meshID, data, Surface::Overlay);
		scene.objects.GetComponent(entity)->SetRenderable(true);
	}
}

void WorldView::ShowPlan(const World &world, const TrackPlan *plan)
{
	this->UpdateOverlay(this->plan_ribbon, plan == nullptr ? MeshData{} : BuildPlanRibbon(*plan));
	this->UpdateOverlay(this->plan_ground, plan == nullptr ? MeshData{} : BuildEarthworkOverlay(world, plan->terrain));
}

void WorldView::ShowRoadPlan(const World &world, const RoadPlan *plan)
{
	this->UpdateOverlay(this->plan_ribbon, plan == nullptr ? MeshData{} : BuildRoadRibbon(*plan));
	this->UpdateOverlay(this->plan_ground, plan == nullptr ? MeshData{} : BuildEarthworkOverlay(world, plan->terrain));
}

void WorldView::ShowMarkers(const std::vector<Vec3> &positions, int selected, double scale)
{
	Scene &scene = GetScene();
	while (this->markers.size() < positions.size()) {
		this->markers.push_back(this->CreateObject(this->marker_mesh, {}));
		scene.objects.GetComponent(this->markers.back())->SetCastShadow(false);
	}
	for (size_t i = 0; i < this->markers.size(); i++) {
		ObjectComponent &object = *scene.objects.GetComponent(this->markers[i]);
		object.SetRenderable(i < positions.size());
		if (i >= positions.size()) continue;
		const bool chosen = static_cast<int>(i) == selected;
		object.color = chosen ? XMFLOAT4(1.0f, 0.62f, 0.12f, 0.98f) : XMFLOAT4(0.95f, 0.97f, 1.0f, 0.9f);
		Frame f;
		f.origin = positions[i];
		this->Place(this->markers[i], f, scale * (chosen ? 1.35 : 1));
	}
}

} // namespace rf
