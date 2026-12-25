#include "wiGaussianSplatModel.h"
#include "wiScene.h"

// Riverfold: the original implementation contains code derived from Apache-2.0 samples,
//	which cannot be combined with GPLv2-only code. Gaussian splats are not used by the game,
//	so this file replaces them with an inert implementation.

using namespace wi::graphics;

namespace wi
{
	void GaussianSplatModel::CreateRenderData() {}
	void GaussianSplatModel::Update(const XMFLOAT4X4&) {}
	void GaussianSplatModel::Serialize(wi::Archive&, wi::ecs::EntitySerializer&) {}
	void GaussianSplatModel::Initialize() {}
	int GaussianSplatModel::GetSphericalHarmonicsDegree() const { return 0; }
	size_t GaussianSplatModel::GetMemorySizeCPU() const { return 0; }
	size_t GaussianSplatModel::GetMemorySizeGPU() const { return 0; }

	void GaussianSplatScene::MakeReservations(const GaussianSplatModel*, size_t) {}
	void GaussianSplatScene::UpdateGPU(const GaussianSplatModel**, size_t, CommandList, const XMFLOAT4X4*, uint32_t) const {}
	void GaussianSplatScene::Draw(CommandList, uint32_t) const {}
	void GaussianSplatScene::Clear() {}
}
