/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file scenery.cpp Implementation of the 3D scene. */

#include "scenery.h"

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

	const wi::Resource grain = CreateNoiseTexture(512, false, 0.13f, 1);
	const wi::Resource bumps = CreateNoiseTexture(512, true, 0.9f, 1);
	const wi::Resource waves = CreateNoiseTexture(256, true, 1.3f, 5);

	/* The engine keeps materials in one array, so set each up completely before making the next. */
	{
		MaterialComponent &ground = make(Surface::Ground, "ground", 0.94f, 0, 0.018f);
		ground.textures[MaterialComponent::BASECOLORMAP].resource = grain;
		ground.textures[MaterialComponent::NORMALMAP].resource = bumps;
		ground.SetNormalMapStrength(0.8f);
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
		water.SetBaseColor({0.030f, 0.052f, 0.040f, 0.62f});
		water.SetSheenColor({0.55f, 0.24f, 0.30f});
		water.SetRefractionAmount(0.035f);
		water.SetNormalMapStrength(0.22f);
		water.textures[MaterialComponent::NORMALMAP].resource = waves;
		water.texAnimDirection = XMFLOAT2(0.0011f, 0.00025f);
		water.texAnimFrameRate = 60;
		water.SetCastShadow(false);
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
	if (surface == Surface::Ground || surface == Surface::Rail || surface == Surface::Matte || surface == Surface::Steel) mesh.SetQuantizedPositionsDisabled(true);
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

void WorldView::Create(const World &world)
{
	Scene &scene = GetScene();
	scene.Clear();
	*this = WorldView();
	this->CreateMaterials();

	/* Ground. */
	for (int cz = 0; cz < Terrain::CHUNKS; cz++) {
		for (int cx = 0; cx < Terrain::CHUNKS; cx++) {
			this->chunks.push_back(this->CreateObject(BuildTerrainMesh(world, cx, cz), Surface::Ground));
			this->chunk_revisions.push_back(world.Ground().ChunkRevision(cx, cz));
		}
	}

	const Entity backdrop = this->CreateObject(BuildBackdropMesh(world, false), Surface::Ground);
	scene.objects.GetComponent(backdrop)->SetCastShadow(false);
	for (const MeshData &mesh : {BuildRiverMesh(), BuildBackdropMesh(world, true)}) {
		const Entity river = this->CreateObject(mesh, Surface::Water);
		scene.objects.GetComponent(river)->SetCastShadow(false);
		scene.objects.GetComponent(river)->SetRequestPlanarReflection(true);
	}

	uint32_t variant = 0;
	for (const Building &b : world.Buildings()) {
		const BuildingModel model = BuildBuilding(b, variant++);
		const Frame f = Frame::Upright({b.pos.x, world.Ground().HeightAt(b.pos), b.pos.z}, b.heading);
		if (!model.walls.IsEmpty()) this->CreateObject(model.walls, Surface::Matte, f);
		if (!model.roof.IsEmpty()) this->CreateObject(model.roof, Surface::Matte, f);
		if (!model.glass.IsEmpty()) this->CreateObject(model.glass, Surface::Glass, f);
	}

	Entity tree_meshes[TREE_KINDS][TREE_VARIANTS];
	for (int k = 0; k < TREE_KINDS; k++) {
		for (int v = 0; v < TREE_VARIANTS; v++) tree_meshes[k][v] = this->CreateMesh(BuildTree(k, v), Surface::Leaves);
	}
	uint32_t number = 0;
	for (const Tree &t : world.Trees()) {
		const Frame f = Frame::Upright({t.pos.x, world.Ground().HeightAt(t.pos), t.pos.z}, number * 2.4);
		this->trees.push_back(this->CreateObject(tree_meshes[t.kind][number % TREE_VARIANTS], f, t.size));
		this->tree_shown.push_back(1);
		number++;
	}

	this->bogie_mesh = this->CreateMesh(BuildBogie(), Surface::Steel);
	this->wheel_mesh = this->CreateMesh(BuildWheelset(), Surface::Steel);
	this->marker_mesh = this->CreateMesh(BuildMarker(), Surface::Marker);

	this->sun = scene.Entity_CreateLight("sun", XMFLOAT3(0, 0, 0), XMFLOAT3(1, 1, 1), 8, 100, LightComponent::DIRECTIONAL);
	LightComponent &light = *scene.lights.GetComponent(this->sun);
	light.SetCastShadow(true);
	light.cascade_distances = {40, 160, 600, 2200};
	this->SetDaylight(Daylight::Noon);
	this->Sync(world);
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
	w.volumetricCloudParameters.layerFirst.coverageAmount = noon ? 0.75f : 1.0f;
	w.ambient = noon ? XMFLOAT3(0.30f, 0.36f, 0.45f) : XMFLOAT3(0.24f, 0.24f, 0.30f);
	w.fogStart = 700;
	w.fogDensity = noon ? 0.00006f : 0.00014f;
	w.windDirection = XMFLOAT3(0.6f, 0, 0.2f);
	w.windSpeed = 1.2f;

	TransformComponent &t = *scene.transforms.GetComponent(this->sun);
	t.ClearTransform();
	t.RotateRollPitchYaw(noon ? XMFLOAT3(XMConvertToRadians(41), XMConvertToRadians(-38), 0) : XMFLOAT3(XMConvertToRadians(77), XMConvertToRadians(-68), 0));
	t.SetDirty();
	LightComponent &light = *scene.lights.GetComponent(this->sun);
	light.color = noon ? XMFLOAT3(1.0f, 0.955f, 0.88f) : XMFLOAT3(1.0f, 0.86f, 0.70f);
	light.intensity = noon ? 9.0f : 10.0f;
}

void WorldView::Sync(const World &world)
{
	Scene &scene = GetScene();
	bool ground_changed = false;
	for (size_t i = 0; i < this->chunks.size(); i++) {
		const int cx = static_cast<int>(i % Terrain::CHUNKS), cz = static_cast<int>(i / Terrain::CHUNKS);
		const uint32_t revision = world.Ground().ChunkRevision(cx, cz);
		if (revision == this->chunk_revisions[i]) continue;
		this->chunk_revisions[i] = revision;
		ground_changed = true;
		this->FillMesh(scene.objects.GetComponent(this->chunks[i])->meshID, BuildTerrainMesh(world, cx, cz), Surface::Ground);
	}
	/* Grain on the platforms. */
	for (auto &[id, view] : this->facilities) {
		auto f = world.Facilities().find(id);
		if (f == world.Facilities().end() || f->second.waiting / 4 == view.waiting / 4) continue;
		view.waiting = f->second.waiting;
		if (view.heap != INVALID_ENTITY) this->Remove(view.heap);
		const MeshData heap = BuildGrainHeap(world, f->second);
		view.heap = heap.IsEmpty() ? INVALID_ENTITY : this->CreateObject(heap, Surface::Matte);
	}

	const bool tracks_changed = this->shown_revision != world.Revision();
	if (!ground_changed && !tracks_changed) return;
	this->shown_revision = world.Revision();

	/* Trees follow the ground. */
	for (size_t i = 0; i < this->trees.size(); i++) {
		const Tree &tree = world.Trees()[i];
		if ((this->tree_shown[i] != 0) != tree.standing) {
			this->tree_shown[i] = tree.standing;
			scene.objects.GetComponent(this->trees[i])->SetRenderable(tree.standing);
		}
		TransformComponent &t = *scene.transforms.GetComponent(this->trees[i]);
		const float y = static_cast<float>(world.Ground().HeightAt(tree.pos));
		if (t.translation_local.y != y) {
			t.translation_local.y = y;
			t.SetDirty();
		}
	}
	if (!tracks_changed) return;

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
		const FacilityModel model = BuildFacilityModel(world, f);
		view.entities.push_back(this->CreateObject(model.matte, Surface::Matte));
		view.entities.push_back(this->CreateObject(model.steel, Surface::Steel));
		view.entities.push_back(this->CreateObject(model.glass, Surface::Glass));
		view.waiting = f.waiting;
		const MeshData heap = BuildGrainHeap(world, f);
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
		const bool same = train != shown.end() && std::equal(it->second.begin(), it->second.end(), train->second.vehicles.begin(), train->second.vehicles.end(), [](const VehicleView &a, const Vehicle &b) { return a.kind == b.kind; });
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
			const VehicleModel model = BuildVehicleBody(kind);
			VehicleView v{kind};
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
			const double full = train.test ? 1 : static_cast<double>(train.vehicles[i].Tonnes()) / GetVehicleSpec(v.kind).capacity;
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
