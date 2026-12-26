#include "RvHomes.h"

using namespace rv;

FRvHomes MakeHomes(const Terrain& Land, const Network& Net, const TArray<House>& Houses, bool bTrees)
{
	FRvHomes Out;
	auto Add = [&](const art::Placement& P) {
		const art::Frame& F = P.frame;
		auto V = [](art::V3 A) { return FVector(A.x, A.y, A.z); };
		const FMatrix M(V(F.x), V(F.y), V(F.z), FVector::ZeroVector);
		Out.Where[P.piece].Add(FTransform(FQuat(M), V(F.o) * 100, FVector(P.scale)));
		Out.Tint[P.piece].Append({float(P.tint.x), float(P.tint.y), float(P.tint.z)});
	};
	for (const House& H : Houses)
	{
		/* The room that the rules keep free for each kind is enough for these bodies. */
		const uint64 Seed = uint64(uint32(FMath::RoundToInt(H.p.x * 100))) << 32 | uint32(FMath::RoundToInt(H.p.y * 100));
		art::Site Site;
		Site.body = H.kind == 0 ? art::Body::Cottage : H.kind == 3 ? art::Body::Shop : H.kind == 1 ? art::Body::Merchant : art::Random(Seed).Chance(0.5) ? art::Body::Corner : art::Body::Gable;
		Site.seed = Seed;
		Site.frame.o = {H.p.x, H.p.y, Land.Height(H.p.x, H.p.y)};
		Site.frame = Site.frame.Turned(H.turn);
		const art::Frame Frame = Site.frame;
		const double Street = Net.Nearest(H.p.XY(), 40, Kind::Road).distance - ROAD_HALF - PAVEMENT - art::PlanOf(Site.body).High().x - 0.2;
		Site.front = Site.body == art::Body::Shop ? 0 : FMath::Clamp(Street, 0.0, 5.0);
		Site.ground = [&Land, Frame](double X, double Y) { const art::V3 P = Frame.At({X, Y, 0}); return Land.Height(P.x, P.y) - Frame.o.z; };
		for (const art::Placement& P : art::BuildHouse(Site)) Add(P);
		if (!bTrees) continue;
		art::Random R(Seed + 1);
		art::Placement Tree;
		Tree.piece = R.Chance(0.5) ? art::piece::OAK : art::piece::BIRCH;
		Tree.scale = R.In(0.75, 1.1);
		const double Back = R.In(-13, -9), Side = R.Around(3), Turn = R.In(0, UE_DOUBLE_TWO_PI);
		Tree.frame.o = Frame.At({Back, Side, 0});
		Tree.frame.o.z = Land.Height(Tree.frame.o.x, Tree.frame.o.y);
		Tree.frame = Tree.frame.Turned(Turn);
		Add(Tree);
	}
	return Out;
}
