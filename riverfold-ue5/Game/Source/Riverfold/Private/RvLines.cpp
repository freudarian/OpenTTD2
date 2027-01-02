#include "RvLines.h"
#include "rvui/measure.h"
#include "RvHomes.h"
#include "RvNear.h"
#include "RvOwn.h"
#include "rvui/wash.h"

using namespace rv;

/** Collects points of flat strips. */
struct FStrip
{
	FRvMesh M;
	FVector Origin;
	uint32 Add(const FVector& P, const FVector3f& Normal, double U, double V, FColor Colour = FColor::White)
	{
		const FVector3f Q(P - Origin);
		M.Positions.Add(Q); M.Normals.Add(Normal); M.UVs.Add(FVector2f(U, V)); M.Colours.Add(Colour); M.Box += Q;
		return M.Positions.Num() - 1;
	}
	/** Seen from the side of the normal, for points that turn from x to y. */
	void Quad(uint32 A, uint32 B, uint32 C, uint32 D) { M.Indices.Append({A, C, B, A, D, C}); }
	TSharedPtr<FRvGpuMesh> Make() const { return M.Indices.Num() ? FRvGpuMesh::Make(M, nullptr) : nullptr; }
};

static TSharedPtr<FRvGpuMesh> FromSurface(const Surface& S, const FVector& Origin, const TArray<FColor>* Colours = nullptr)
{
	if (S.indices.empty()) return nullptr;
	FRvMesh M;
	for (const Vertex& V : S.vertices)
	{
		const FVector3f Q(Cm(V.p) - Origin);
		M.Positions.Add(Q); M.Normals.Add(FVector3f::ZeroVector); M.UVs.Add(FVector2f(V.u, V.v)); M.Colours.Add(Colours && Colours->IsValidIndex(M.Colours.Num()) ? (*Colours)[M.Colours.Num()] : FColor::White); M.Box += Q;
	}
	for (size_t i = 0; i < S.indices.size(); i += 3)
	{
		const uint32 A = S.indices[i], B = S.indices[i + 1], C = S.indices[i + 2];
		M.Indices.Append({A, C, B});
		const FVector3f N = FVector3f::CrossProduct(M.Positions[B] - M.Positions[A], M.Positions[C] - M.Positions[A]);
		M.Normals[A] += N; M.Normals[B] += N; M.Normals[C] += N;
	}
	for (FVector3f& N : M.Normals) N = N.GetSafeNormal(1e-8f, FVector3f(0, 0, 1));
	return FRvGpuMesh::Make(M, nullptr);
}

static FRotator Along(Vec2 D) { return FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(D.y, D.x)), 0); }

art::Way RvWayOf(const Edge& E)
{
	if (E.kind != Kind::Track) return art::Way::Rails;
	const Rail Like = LikeOf(E.rail);
	return Like == Rail::Monorail ? art::Way::Beam : Like == Rail::Maglev ? art::Way::Glide : art::Way::Rails;
}

art::Frame RvFrom(const Network& Net, uint32 From, uint32 Id, double S)
{
	const Edge* E = Net.GetEdge(Id);
	for (int32 Hop = 0; ; Hop++)
	{
		const bool bFromA = E->a == From;
		const double Long = E->Length();
		const Node* Far = Net.GetNode(bFromA ? E->b : E->a);
		const Edge* Next = S > Long && Hop < 8 && Far && Far->edges.size() == 2 ? Net.GetEdge(Far->edges[0] == E->id ? Far->edges[1] : Far->edges[0]) : nullptr;
		if (!Next || Next == E || Next->kind != Kind::Track || Next->a == Next->b)
		{
			const double At = FMath::Clamp(bFromA ? S : Long - S, 0.0, Long);
			const Vec2 P = E->path.At(At);
			return FrameAt({P.x, P.y, E->Z(At)}, E->path.Direction(At) * (bFromA ? 1.0 : -1.0));
		}
		S -= Long;
		From = Far->id;
		E = Next;
	}
}

art::SwitchArt RvSwitchOf(const Network& Net, const FRvJoint& J)
{
	art::SwitchArt Art;
	Art.way = J.Way;
	for (uint32 Leg : J.Legs) Art.legs.push_back([&Net, Node = J.Node, Leg](double S) { return RvFrom(Net, Node, Leg, S); });
	return Art;
}

art::CrossArt RvCrossOf(const Network& Net, const FRvJoint& J)
{
	auto Line = [&Net, Node = J.Node](uint32 On, uint32 Back) {
		return [&Net, Node, On, Back](double S) {
			if (S >= 0) return RvFrom(Net, Node, On, S);
			art::Frame F = RvFrom(Net, Node, Back, -S);
			F.x = F.x * -1.0; F.y = F.y * -1.0;
			return F;
		};
	};
	auto Free = [&Net](uint32 Id, double At) {
		return [&Net, Id, At](double S) {
			const Edge* E = Net.GetEdge(Id);
			if (!E) return art::Frame{};
			const double On = FMath::Clamp(At + S, 0.0, E->Length());
			const Vec2 P = E->path.At(On);
			return FrameAt({P.x, P.y, E->Z(On)}, E->path.Direction(On));
		};
	};
	art::CrossArt Art;
	Art.way = J.Way;
	Art.first = J.Node ? std::function<art::Frame(double)>(Line(J.Legs[0], J.Legs[1])) : std::function<art::Frame(double)>(Free(J.Legs[0], J.At[0]));
	Art.second = J.Node ? std::function<art::Frame(double)>(Line(J.Other[0], J.Other[1])) : std::function<art::Frame(double)>(Free(J.Other[0], J.At[1]));
	return Art;
}

void RvJointsAt(const Network& Net, const Node& N, TArray<FRvJoint>& Out)
{
	if (N.edges.size() < 3) return;
	struct FLeg { uint32 Id; Vec2 Out; int32 Group; };
	TArray<FLeg, TInlineAllocator<8>> Legs;
	art::Way Way = art::Way::Rails;
	for (uint32 Id : N.edges)
	{
		const Edge* E = Net.GetEdge(Id);
		if (!E || E->kind != Kind::Track || E->a == E->b) continue;
		const art::Way Is = RvWayOf(*E);
		if (Is == art::Way::Rails || (Way != art::Way::Rails && Is != Way)) continue;
		Way = Is;
		Legs.Add({Id, E->a == N.id ? E->path.Direction(0) : E->path.Direction(E->Length()) * -1.0, -1});
	}
	if (Legs.Num() < 3) return;
	/* Legs that leave on the same side share their direction at the node. */
	int32 Groups = 0;
	for (int32 i = 0; i < Legs.Num(); i++)
	{
		if (Legs[i].Group < 0) Legs[i].Group = Groups++;
		for (int32 k = i + 1; k < Legs.Num(); k++) if (Legs[k].Group < 0 && Legs[i].Out.x * Legs[k].Out.x + Legs[i].Out.y * Legs[k].Out.y > 0.95) Legs[k].Group = Legs[i].Group;
	}
	const FVector Place(N.p.x, N.p.y, N.p.z);
	bool bSwitch = false;
	for (int32 g = 0; g < Groups; g++)
	{
		FRvJoint J;
		J.Node = N.id; J.Way = Way; J.Place = Place;
		for (const FLeg& L : Legs) (L.Group == g ? J.Legs : J.Other).Add(L.Id);
		if (J.Legs.Num() < 2) continue;
		if (J.Legs.Num() > 3) J.Legs.SetNum(3);
		J.Reach = art::SwitchReach(RvSwitchOf(Net, J));
		Out.Add(MoveTemp(J));
		bSwitch = true;
	}
	if (bSwitch || Legs.Num() != 4) return;
	/* Two tracks that go straight on through each other. */
	int32 Across = 1;
	auto Dot = [&](int32 i, int32 k) { return Legs[i].Out.x * Legs[k].Out.x + Legs[i].Out.y * Legs[k].Out.y; };
	for (int32 k = 2; k < 4; k++) if (Dot(0, k) < Dot(0, Across)) Across = k;
	if (Dot(0, Across) > -0.9) return;
	FRvJoint J;
	J.Node = N.id; J.Way = Way; J.Place = Place; J.bCross = true;
	J.Legs = {Legs[0].Id, Legs[Across].Id};
	for (int32 k = 1; k < 4; k++) if (k != Across) J.Other.Add(Legs[k].Id);
	J.Reach = art::CrossReach(RvCrossOf(Net, J));
	Out.Add(MoveTemp(J));
}

void RvOversOn(const Network& Net, const Edge& E, TArray<FRvOver>& Out)
{
	if (E.line.size() < 2) return;
	const art::Way Way = RvWayOf(E);
	Vec2 Low = E.line[0], High = E.line[0];
	for (const Vec2& P : E.line) { Low.x = FMath::Min(Low.x, P.x); Low.y = FMath::Min(Low.y, P.y); High.x = FMath::Max(High.x, P.x); High.y = FMath::Max(High.y, P.y); }
	const double Step = E.Spacing(), Long = E.Length();
	for (uint32 Id : Net.Near(Low.x - 1, Low.y - 1, High.x + 1, High.y + 1))
	{
		const Edge* O = Net.GetEdge(Id);
		if (!O || O == &E || O->line.size() < 2) continue;
		const bool bRoad = O->kind == Kind::Road;
		if (bRoad ? O->crossings.empty() : O->kind != Kind::Track || RvWayOf(*O) != Way) continue;
		const double Other = O->Spacing(), Far = FMath::Square(Step + Other);
		for (size_t j = 0; j + 1 < O->line.size(); j++)
		{
			const Vec2 C = O->line[j], D = O->line[j + 1];
			if (FMath::Max(C.x, D.x) < Low.x || FMath::Min(C.x, D.x) > High.x || FMath::Max(C.y, D.y) < Low.y || FMath::Min(C.y, D.y) > High.y) continue;
			for (size_t i = 0; i + 1 < E.line.size(); i++)
			{
				const Vec2 A = E.line[i], B = E.line[i + 1];
				if (FMath::Square(A.x - C.x) + FMath::Square(A.y - C.y) > Far) continue;
				const double Rx = B.x - A.x, Ry = B.y - A.y, Sx = D.x - C.x, Sy = D.y - C.y, Det = Rx * Sy - Ry * Sx;
				if (FMath::Abs(Det) < 1e-9) continue;
				const double T = ((C.x - A.x) * Sy - (C.y - A.y) * Sx) / Det, U = ((C.x - A.x) * Ry - (C.y - A.y) * Rx) / Det;
				if (T < 0 || T >= 1 || U < 0 || U >= 1) continue;
				FRvOver Over;
				Over.S = FMath::Min(Long, (i + T) * Step); Over.Other = Id; Over.OtherS = FMath::Min(O->Length(), (j + U) * Other); Over.bRoad = bRoad;
				/* Not where they share a node, and not where one goes over or under the other. */
				if (!bRoad && (Over.S < 1 || Over.S > Long - 1 || Over.OtherS < 1 || Over.OtherS > O->Length() - 1)) continue;
				if (FMath::Abs(E.Z(Over.S) - O->Z(Over.OtherS)) > 1 || E.bridge[i] == uint8(Bed::Tunnel) || O->bridge[j] == uint8(Bed::Tunnel)) continue;
				if (bRoad) { bool bGate = false; for (double Gate : O->crossings) bGate |= FMath::Abs(Gate - Over.OtherS) < 4; if (!bGate) continue; }
				const Vec2 From = O->path.Direction(Over.OtherS), To = E.path.Direction(Over.S);
				Over.Angle = FMath::Clamp(FMath::Abs(FMath::Atan2(From.x * To.y - From.y * To.x, From.x * To.x + From.y * To.y)), 0.3, UE_DOUBLE_PI - 0.3);
				bool bTwice = false;
				for (const FRvOver& Was : Out) bTwice |= Was.Other == Id && FMath::Abs(Was.S - Over.S) < 2;
				if (!bTwice) Out.Add(Over);
			}
		}
	}
}

FRvJoint RvCrossAt(const Network& Net, const Edge& E, const FRvOver& Over)
{
	FRvJoint J;
	const bool bFirst = E.id < Over.Other;
	J.Way = RvWayOf(E); J.bCross = true;
	J.Legs = {bFirst ? E.id : Over.Other}; J.Other = {bFirst ? Over.Other : E.id};
	J.At[0] = bFirst ? Over.S : Over.OtherS; J.At[1] = bFirst ? Over.OtherS : Over.S;
	const Vec3 P = E.At(Over.S);
	J.Place = FVector(P.x, P.y, P.z);
	J.Reach = art::CrossReach(RvCrossOf(Net, J));
	return J;
}

/** The places along an edge where its beam must be level: roads and other tracks across it. Kept for the networks that are in use, because the track and every train on it ask for them. */
static FCriticalSection GFlatLock;
struct FRvFlat { const Network* Net; const Edge* Is; size_t Edges; const Edge* Last; TArray<double> At; }; // A new network can lie where an older one was: what is built has a higher number.
static TMap<uint64, FRvFlat> GFlat;
/** Another world: its network can lie at the same place in the memory, with the same numbers. */
void RvForgetLines() { FScopeLock Hold(&GFlatLock); GFlat.Reset(); }
static TArray<double> FlatOn(const Network& Net, const Edge& E)
{
	const uint64 Key = (uint64(reinterpret_cast<UPTRINT>(&Net)) << 20) ^ E.id;
	{
		FScopeLock Hold(&GFlatLock);
		if (const FRvFlat* Was = GFlat.Find(Key); Was && Was->Net == &Net && Was->Is == &E && Was->Edges == Net.edges.size() && Was->Last == Net.edges.back().get()) return Was->At;
	}
	TArray<FRvOver> Over;
	RvOversOn(Net, E, Over);
	TArray<double> At;
	for (const FRvOver& O : Over) At.Add(O.S);
	FScopeLock Hold(&GFlatLock);
	if (GFlat.Num() > 20000) GFlat.Reset();
	GFlat.Add(Key, {&Net, &E, Net.edges.size(), Net.edges.back().get(), At});
	return At;
}

double RvClearAt(const Network& Net, const Edge& E, bool bAtB)
{
	const Node* N = Net.GetNode(bAtB ? E.b : E.a);
	if (!N || N->edges.size() < 3) return 0;
	TArray<FRvJoint> Joints;
	RvJointsAt(Net, *N, Joints);
	for (const FRvJoint& J : Joints) if (J.Legs.Contains(E.id) || (J.bCross && J.Other.Contains(E.id))) return J.Reach;
	return 0;
}

double RvLeanAt(const Network& Net, const Edge& E, double S)
{
	const art::Way Way = RvWayOf(E);
	if (Way == art::Way::Rails) return 0;
	const double Long = E.Length();
	/* The track goes on through a node with two tracks of the same kind. */
	struct FNext { const Edge* Is = nullptr; bool bSame = true; };
	auto Beyond = [&](const Edge& From, bool bAtB) {
		FNext Out;
		const Node* N = Net.GetNode(bAtB ? From.b : From.a);
		if (!N || N->edges.size() != 2) return Out;
		const Edge* Other = Net.GetEdge(N->edges[0] == From.id ? N->edges[1] : N->edges[0]);
		if (!Other || Other->id == From.id || RvWayOf(*Other) != Way) return Out;
		Out.Is = Other;
		/* It goes on in the same direction when it begins where this one ends. */
		Out.bSame = bAtB ? Other->a == From.b : Other->b == From.a;
		return Out;
	};
	auto Bend = [&](double At) {
		if (At >= 0 && At <= Long) return E.path.Curve(At);
		const bool bAtB = At > Long;
		const FNext Next = Beyond(E, bAtB);
		if (!Next.Is) return 0.0;
		const double Past = bAtB ? At - Long : -At, Far = Next.Is->Length();
		if (Past > Far) return 0.0;
		const double There = bAtB ? (Next.bSame ? Past : Far - Past) : (Next.bSame ? Far - Past : Past);
		return Next.Is->path.Curve(There) * (Next.bSame ? 1 : -1);
	};
	/* Metres to the nearest place that must be level: an end, a switch, or a road. */
	auto Level = [&](double At) {
		double Near = 1e9;
		for (double Road : FlatOn(Net, E)) Near = FMath::Min(Near, FMath::Abs(At - Road));
		for (const bool bAtB : {false, true})
		{
			double Gone = bAtB ? Long - At : At;
			const Edge* Now = &E;
			bool bEnd = bAtB;
			for (int32 Hops = 0; Hops < 8 && Gone < art::LEAN_ROOM + 5; Hops++)
			{
				const FNext Next = Beyond(*Now, bEnd);
				if (!Next.Is) { Near = FMath::Min(Near, FMath::Max(0.0, Gone - RvClearAt(Net, *Now, bEnd))); break; }
				/* We leave the next one at its other end. */
				const bool bCameAtA = bEnd ? Next.bSame : !Next.bSame;
				for (double Road : FlatOn(Net, *Next.Is)) Near = FMath::Min(Near, Gone + (bCameAtA ? Road : Next.Is->Length() - Road));
				Gone += Next.Is->Length();
				bEnd = bCameAtA;
				Now = Next.Is;
			}
		}
		return Near;
	};
	return art::LeanAt(Way, Bend, Level, FMath::Clamp(S, 0.0, Long));
}

bool RvInLeaf(const Edge& E, double S, double Room)
{
	for (const Leaf& L : E.leaves) if (FMath::Abs(S - L.s) < L.half + Room) return true;
	return false;
}

art::LeafArt RvLeafOf(const Edge& E, const Leaf& Leaf, const Lanes* Lanes)
{
	art::LeafArt Art;
	Art.road = E.kind == Kind::Road;
	Art.style = art::BridgeArt::Style(LikeOf(E.bridge_kind));
	Art.along = [&E](double S) {
		const double T = FMath::Clamp(S, 0.0, E.Length());
		const Vec2 D = E.path.Direction(T);
		const double Climb = E.Slope(T);
		const Vec3 P = E.At(T);
		art::Frame F;
		F.o = {P.x, P.y, P.z};
		F.x = art::Norm({D.x, D.y, Climb});
		F.y = {-D.y, D.x, 0};
		F.z = art::Norm({-D.x * Climb, -D.y * Climb, 1});
		return F;
	};
	Art.s = Leaf.s; Art.half = Leaf.half;
	if (Art.road)
	{
		const RoadSpec& Spec = SpecOf(E.road);
		Art.asphalt = Spec.half; Art.side = Spec.side; Art.kerb = Spec.kerb;
		const int32 Count = !Spec.cars ? 0 : E.road == RoadKind::Highway ? Spec.lanes : Spec.lanes * 2;
		Art.dashes.clear();
		if (Count == 2) Art.dashes = {0};
		else if (Count > 2 && E.one_way) for (int32 i = 1; i < Count; i++) Art.dashes.push_back((i - Count / 2.0) * Spec.lane);
		else if (Count > 2) { Art.lines = {-0.12, 0.12}; for (int32 i = 1; i < Count / 2; i++) { Art.dashes.push_back(i * Spec.lane); Art.dashes.push_back(-i * Spec.lane); } }
		const Street* S = E.tram && Lanes ? Lanes->Of(E.id) : nullptr;
		if (S) for (const bool bForward : {false, true}) if (S->lanes[bForward])
		{
			const double Off = Lanes->OffsetOf(Lane(Way{E.id, bForward}, 0));
			Art.rails.push_back(bForward ? Off : -Off);
		}
	}
	else Art.way = RvWayOf(E);
	return Art;
}

static void AddTrack(const Edge& E, bool bOpenA, bool bOpenB, FStrip& Bed, FStrip& Rails, TArray<FTransform>& Sleepers)
{
	/* A beam or a guideway comes with the buildings, and has no rails and sleepers. */
	const bool bRails = RvWayOf(E) == art::Way::Rails;
	const int32 Count = int32(E.line.size());
	const FVector3f Up(0, 0, 1);
	for (int32 i = 0; i < Count; i++)
	{
		const double S = i * E.Spacing();
		const FVector P(E.line[i].x * 100, E.line[i].y * 100, E.z[i] * 100);
		const Vec2 D = E.path.Direction(S);
		const FVector Left(-D.y, D.x, 0);
		const FVector3f L(Left);
		/* The bed: a bank with a round shoulder. On a bridge the sides are walls. The first number of a point is the distance from the middle, for the stones and the grass at the foot. */
		const bool bHigh = E.bridge[i] == uint8(Bed::Bridge);
		const double Foot = bHigh ? 215 : 340, Deep = bHigh ? 150 : 80, Edge = bHigh ? 210 : 205, Low = bHigh ? 12 : 24, Top = bHigh ? 210 : 155;
		const float FootU = bHigh ? 2.1f : 3.4f, EdgeU = bHigh ? 2.1f : 2.05f, TopU = bHigh ? 2.1f : 1.55f;
		const FVector3f BankR = bHigh ? -L : (Up * 1.35f - L * 0.56f).GetUnsafeNormal(), BankL = bHigh ? L : (Up * 1.35f + L * 0.56f).GetUnsafeNormal();
		const FVector3f RoundR = bHigh ? BankR : (BankR + Up).GetUnsafeNormal(), RoundL = bHigh ? BankL : (BankL + Up).GetUnsafeNormal();
		const FVector3f CrownR = bHigh ? Up : (Up * 4 - L).GetUnsafeNormal(), CrownL = bHigh ? Up : (Up * 4 + L).GetUnsafeNormal();
		/* The foot takes the light as the land does. With the slope of the bank its side stood out from far away as a dark line, as if the track floated. */
		const uint32 B = Bed.Add(P - Left * Foot - FVector(0, 0, Deep), bHigh ? BankR : Up, -FootU, S);
		Bed.Add(P - Left * Edge - FVector(0, 0, Low), RoundR, -EdgeU, S);
		Bed.Add(P - Left * Edge - FVector(0, 0, Low), RoundR, -EdgeU, S);
		Bed.Add(P - Left * Top - FVector(0, 0, 12), CrownR, -TopU, S);
		Bed.Add(P - Left * Top - FVector(0, 0, 12), bHigh ? Up : CrownR, -TopU, S);
		Bed.Add(P + Left * Top - FVector(0, 0, 12), bHigh ? Up : CrownL, TopU, S);
		Bed.Add(P + Left * Top - FVector(0, 0, 12), CrownL, TopU, S);
		Bed.Add(P + Left * Edge - FVector(0, 0, Low), RoundL, EdgeU, S);
		Bed.Add(P + Left * Edge - FVector(0, 0, Low), RoundL, EdgeU, S);
		Bed.Add(P + Left * Foot - FVector(0, 0, Deep), bHigh ? BankL : Up, FootU, S);
		Bed.Add(P + Left * Foot - FVector(0, 0, Deep), -Up, FootU, S);
		Bed.Add(P - Left * Foot - FVector(0, 0, Deep), -Up, -FootU, S);
		/* The model of the bridge has its own sides. */
		/* The part of a bridge that opens brings its own track. */
		const bool bGap = i > 0 && RvInLeaf(E, S - E.Spacing() / 2, E.Spacing() / 2 - 0.3);
		if (i > 0 && !bGap) for (uint32 k : {0u, 2u, 4u, 6u, 8u, 10u}) if (k == 4 || !bHigh || E.bridge[i - 1] != uint8(Bed::Bridge)) Bed.Quad(B + k - 12, B + k, B + k + 1, B + k - 11);
		const bool bFirst = i == 0 && bOpenA, bLast = i == Count - 1 && bOpenB;
		if (bFirst || bLast)
		{
			const FVector3f N = (FVector3f(D.x, D.y, 0) * (bLast ? 1.f : -1.f) + Up * 0.8f).GetUnsafeNormal();
			const uint32 C = Bed.Add(P - Left * Foot - FVector(0, 0, Deep) + FVector(D.x, D.y, 0) * (bLast ? 110 : -110), N, -FootU, S);
			Bed.Add(P + Left * Foot - FVector(0, 0, Deep) + FVector(D.x, D.y, 0) * (bLast ? 110 : -110), N, FootU, S);
			Bed.Add(P + Left * Top - FVector(0, 0, 12), N, TopU, S);
			Bed.Add(P - Left * Top - FVector(0, 0, 12), N, -TopU, S);
			if (bLast) Bed.Quad(C, C + 1, C + 2, C + 3); else Bed.Quad(C + 3, C + 2, C + 1, C);
		}
		if (bRails) for (int32 Side = -1; Side <= 1; Side += 2)
		{
			const FVector C = P + Left * (Side * 75.0);
			const double Top = RAIL_TOP * 100;
			const uint32 Q = Rails.Add(C - Left * 4 - FVector(0, 0, 2), -L, 0, S);
			Rails.Add(C - Left * 4 + FVector(0, 0, Top), -L, 0, S);
			Rails.Add(C - Left * 4 + FVector(0, 0, Top), Up, 1, S);
			Rails.Add(C + Left * 4 + FVector(0, 0, Top), Up, 1, S);
			Rails.Add(C + Left * 4 + FVector(0, 0, Top), L, 0, S);
			Rails.Add(C + Left * 4 - FVector(0, 0, 2), L, 0, S);
			if (i > 0 && !bGap) for (uint32 k : {0u, 2u, 4u}) Rails.Quad(Q + k - 12, Q + k, Q + k + 1, Q + k - 11);
		}
	}
	const int32 Rows = bRails && !RvOwnPiece(Good::Track, int32(E.rail)) ? FMath::Max(1, FMath::RoundToInt(E.Length() / 0.65)) : 0;
	for (int32 i = 0; i < Rows; i++)
	{
		const double S = (i + 0.5) * E.Length() / Rows;
		if (RvInLeaf(E, S)) continue;
		Sleepers.Add(FTransform(Along(E.path.Direction(S)), Cm(E.At(S))));
	}
}

/**
 * The worn strip beside a line, lying on the land. Its material makes it thinner outwards, with an uneven edge.
 * @param Beside Metres from the middle where it begins. @param Wide Its width. @param Raise How far the first row lies below the line, metres.
 */
static void AddVerge(const Terrain& Land, const Edge& E, FStrip& Out, double Beside, double Wide, double Raise, bool bTrack)
{
	constexpr int32 ROWS = 4;
	const FVector3f Up(0, 0, 1);
	const FColor Mark(bTrack ? 255 : 0, 0, 0, 255);
	const int32 Count = int32(E.line.size());
	for (int32 Side = -1; Side <= 1; Side += 2)
	{
		bool bBefore = false;
		for (int32 i = 0; i < Count; i++)
		{
			const double S = i * E.Spacing();
			if (E.bridge[i] != uint8(Bed::Ground)) { bBefore = false; continue; }
			/* Not inside a crossing of roads, and not over a track: there the strip lay just under the other road, and showed through it as thin brown lines from the corners of the pavement. */
			bool bOver = !bTrack && (S < E.cut_a - 0.5 || S > E.Length() - E.cut_b + 0.5);
			if (!bTrack) for (double Rails : E.crossings) bOver |= FMath::Abs(S - Rails) < Beside + Wide + 4;
			if (bOver) { bBefore = false; continue; }
			const Vec2 D = E.path.Direction(S), Out2 = D.Left() * double(Side);
			uint32 First = 0;
			for (int32 k = 0; k < ROWS; k++)
			{
				const double Part = double(k) / (ROWS - 1);
				const Vec2 Q = E.line[i] + Out2 * (Beside + Wide * Part);
				const double Ground = Land.Height(Q.x, Q.y) + 0.05;
				const double Z = k == 0 ? FMath::Max(Ground, E.z[i] - Raise) : k == 1 ? Ground + 0.04 : Ground;
				const uint32 Id = Out.Add(FVector(Q.x, Q.y, Z) * 100, Up, Part, S, Mark);
				if (k == 0) First = Id;
			}
			if (bBefore) for (int32 k = 0; k + 1 < ROWS; k++)
			{
				const uint32 A = First - ROWS + k, B = First + k;
				if (Side > 0) Out.Quad(A, B, B + 1, A + 1); else Out.Quad(A, A + 1, B + 1, B);
			}
			bBefore = true;
		}
	}
}

/** A tunnel for a road is 14 m wide inside. A narrower road has a raised walk on both sides there, or one would look below the land between the road and the wall. */
static void AddTunnelWalks(Surface& Out, const Edge& E)
{
	const RoadSpec& Spec = SpecOf(E.road);
	const double From = Spec.half + Spec.side - 0.02, Wide = art::TunnelHalf(art::TunnelArt::Kind::Road) + 0.15 - From; // A little into the wall, which goes straight on for 4 m in a bend.
	if (Wide < 0.2) return;
	const size_t Count = E.bridge.size();
	for (size_t i = 0; i < Count; i++)
	{
		if (E.bridge[i] != uint8(Bed::Tunnel)) continue;
		size_t End = i;
		while (End + 1 < Count && E.bridge[End + 1] == uint8(Bed::Tunnel)) End++;
		/* From mouth to mouth, as in MouthsIn(). */
		const double A = FMath::Max(0.0, (double(i) - 0.5) * E.Spacing()), B = FMath::Min(E.Length(), (double(End) + 0.5) * E.Spacing());
		const int32 Pieces = FMath::Max(1, FMath::CeilToInt32((B - A) / 2));
		uint32 Before = 0;
		for (const double Side : {-1.0, 1.0}) for (int32 k = 0; k <= Pieces; k++)
		{
			const double S = A + (B - A) * k / Pieces, Z = E.Z(S), Top = Z + FMath::Max(Spec.kerb, 0.12);
			const Vec2 Away = E.path.Direction(S).Left() * Side, P = E.path.At(S) + Away * From, Q = P + Away * Wide;
			/* The same four corners as in each row of a pavement: see Wide in MakeLines(). */
			auto Row = [&] { const uint32 N = uint32(Out.vertices.size()); Out.vertices.insert(Out.vertices.end(), {{{P.x, P.y, Z - 0.6}, -0.2, S}, {{P.x, P.y, Top}, 0, S}, {{Q.x, Q.y, Top}, Wide, S}, {{Q.x, Q.y, Z - 0.6}, Wide + 0.7, S}}); return N; };
			/* Closed at the mouth, down to the land before it. */
			if (k == 0 || k == Pieces)
			{
				const uint32 C = Row();
				if ((Side > 0) == (k == 0)) Out.indices.insert(Out.indices.end(), {C, C + 1, C + 2, C, C + 2, C + 3}); else Out.indices.insert(Out.indices.end(), {C, C + 2, C + 1, C, C + 3, C + 2});
			}
			const uint32 N = Row();
			if (k > 0) for (uint32 c : {0u, 1u})
			{
				if (Side > 0) Out.indices.insert(Out.indices.end(), {Before + c, N + c, N + c + 1, Before + c, N + c + 1, Before + c + 1});
				else Out.indices.insert(Out.indices.end(), {Before + c, N + c + 1, N + c, Before + c, Before + c + 1, N + c + 1});
			}
			Before = N;
		}
		i = End;
	}
}

/**
 * A road that ends has a round end, with the pavement around it. Until version 35 it stopped as if it were cut off.
 * It stays within half the width of the road from its last point, where nobody may build, and follows the land there.
 */
static void AddEnd(RoadSurface& Out, FStrip& Earth, const Terrain& Land, const Network& Net, uint32 Id)
{
	const Node* N = Net.GetNode(Id);
	if (!N || N->edges.size() != 1) return;
	const Edge& E = *Net.GetEdge(N->edges[0]);
	const bool bAtB = E.b == Id && E.a != Id;
	if (E.kind != Kind::Road || (bAtB ? E.cut_b : E.cut_a) > 0.01 || E.bridge[bAtB ? E.bridge.size() - 1 : 0] != uint8(Bed::Ground)) return;
	const RoadSpec& Spec = SpecOf(E.road);
	const double S = bAtB ? E.Length() : 0, Z = E.Z(S), Half = Spec.half, Deep = Half * 0.8, Wide = Spec.side;
	const Vec2 P = E.path.At(S), F = E.path.Direction(S) * (bAtB ? 1.0 : -1.0), L = F.Left();
	/* Nothing else may lie there. */
	const Vec2 Before = P + F * (Deep + Wide + 0.5);
	for (const Vec2& Q : {Before, P + F * Deep + L * Half, P + F * Deep - L * Half})
	{
		if (Land.Water(Q.x, Q.y) != Terrain::NO_WATER || FMath::Abs(Land.Height(Q.x, Q.y) - Z) > 1.2) return;
		for (const Kind Other : {Kind::Road, Kind::Track, Kind::Canal}) if (const Hit H = Net.Nearest(Q, 14, Other); const Edge* O = H.edge == E.id ? nullptr : Net.GetEdge(H.edge)) if (H.distance < RulesOf(*O).side + 0.5) return;
	}
	constexpr int32 STEPS = 16;
	Surface& Beside = Spec.Paved() ? Out.pavement : Out.verge;
	auto Quad = [](Surface& M, uint32 A, uint32 B, uint32 C, uint32 D) { M.indices.insert(M.indices.end(), {A, B, C, A, C, D}); };
	const uint32 Base = uint32(Beside.vertices.size()), Middle = uint32(Out.asphalt.vertices.size());
	uint32 Last = 0;
	double Along = 0;
	Vec2 Then = P + L * Half;
	std::vector<Vec3> Rim;
	/* From its left side around the end to the right side: the pavement lies at the left then. */
	for (int32 i = 0; i <= STEPS; i++)
	{
		const double A = UE_DOUBLE_PI * i / STEPS, C = FMath::Cos(A), D = FMath::Sin(A);
		const Vec2 Q = P + L * (Half * C) + F * (Deep * D), Away = i == 0 ? L : i == STEPS ? L * -1.0 : (L * (Deep * C) + F * (Half * D)).Unit(), O = Q + Away * Wide;
		const double Up = Lerp(Z, FMath::Clamp(Land.Height(Q.x, Q.y) + 0.06, Z - 0.4, Z + 0.4), SmoothStep(0, 1, D)), Top = Up + Spec.kerb;
		Along += (Q - Then).Length(); Then = Q;
		Rim.push_back({Q.x, Q.y, Up});
		Beside.vertices.push_back({{Q.x, Q.y, Up - 0.05}, -0.2, Along});
		Beside.vertices.push_back({{Q.x, Q.y, Top}, 0, Along});
		Beside.vertices.push_back({{O.x, O.y, Top}, Wide, Along});
		Beside.vertices.push_back({{O.x, O.y, Up - 0.6}, Wide + 0.7, Along});
		const uint32 N1 = Base + uint32(i) * 4;
		if (i > 0) for (uint32 k = 0; k < 3; k++) Quad(Beside, N1 - 4 + k, N1 + k, N1 + k + 1, N1 - 3 + k);
		/* Earth against the kerb, as along the road. */
		constexpr int32 ROWS = 4;
		uint32 First = 0;
		for (int32 k = 0; k < ROWS; k++)
		{
			const double Part = double(k) / (ROWS - 1);
			const Vec2 G = Q + Away * (Wide - 0.04 + 1.9 * Part);
			const double Ground = Land.Height(G.x, G.y) + 0.05;
			const uint32 Made = Earth.Add(FVector(G.x, G.y, k == 0 ? FMath::Max(Ground, Up - 0.03) : k == 1 ? Ground + 0.04 : Ground) * 100, FVector3f(0, 0, 1), Part, S + Along, FColor(0, 0, 0, 255));
			if (k == 0) First = Made;
		}
		if (i > 0) for (int32 k = 0; k + 1 < ROWS; k++) Earth.Quad(Last + k, First + k, First + k + 1, Last + k + 1);
		Last = First;
	}
	/* The asphalt in rows across, without lines: 100 says so. */
	for (int32 i = 0; i <= STEPS / 2; i++)
	{
		Out.asphalt.vertices.push_back({Rim[STEPS - i], 100, 0});
		Out.asphalt.vertices.push_back({Rim[i], 100, 0});
		const uint32 N1 = Middle + uint32(i) * 2;
		if (i > 0) Quad(Out.asphalt, N1 - 2, N1, N1 + 1, N1 - 1);
	}
}

/** Whether a pillar can stand below a line: never on a road or a track that runs under it. */
bool IsFreeBelow(const Network& Net, const Edge& E, double S)
{
	const Vec3 P = E.At(FMath::Clamp(S, 0.0, E.Length()));
	for (uint32_t Id : Net.Near(P.x - 12, P.y - 12, P.x + 12, P.y + 12))
	{
		const Edge& Other = *Net.GetEdge(Id);
		if (Id == E.id) continue;
		const double Room = RulesOf(Other.kind).side + (E.kind == Kind::Road ? 5.5 : 2.5);
		for (size_t k = 0; k < Other.line.size(); k++) if (Other.bridge[k] != uint8(Bed::Tunnel) && Other.z[k] < P.z - 1 && (Other.line[k] - P.XY()).Length() < Room) return false;
	}
	return true;
}

TArray<FRvPortal> PortalsIn(const Network& Net, Vec2 Low, Vec2 High)
{
	TArray<FRvPortal> Out;
	const std::vector<Mouth> All = MouthsIn(Net, Low, High);
	for (size_t i = 0; i < All.size(); i++)
	{
		const Mouth& M = All[i];
		FRvPortal P;
		P.A = M;
		P.P = M.p;
		P.In = M.in;
		const bool bRoad = Net.GetEdge(M.edge)->kind == Kind::Road;
		P.Kind = bRoad ? art::TunnelArt::Kind::Road : art::TunnelArt::Kind::Track;
		if (!bRoad && i + 1 < All.size() && All[i + 1].group == M.group && Net.GetEdge(All[i + 1].edge)->kind == Kind::Track)
		{
			P.B = All[++i];
			P.Kind = art::TunnelArt::Kind::Double;
			P.P = Mix(M.p, P.B.p, 0.5);
			P.Between = FMath::Clamp(FMath::Abs((M.p.XY() - P.B.p.XY()).Dot(M.in.Left())), 4.5, 7.5);
		}
		Out.Add(P);
	}
	return Out;
}

FRvLines MakeLines(const Terrain& Land, const Network& Net, const TArray<uint32>& Edges, const TArray<uint32>& Nodes, const FVector& Origin, const TArray<FRvLay>& Lays, const std::vector<TownSpot>* Towns)
{
	FRvLines Out;
	Out.Origin = Origin;
	RoadSurface Roads;
	TArray<FColor> Paint; // For the asphalt: what kind of road it is, see M_Road.
	TArray<uint8> Dust; // For the pavement, of each corner: RvDustAt.
	constexpr uint8 STONES = 128; // One surface of stones, from wall to wall: RoadKind::Lane.
	auto Dusty = [&](Vec2 P, bool bStones) {
		const uint8 Here = uint8(RvDustAt(Towns, P));
		while (Dust.Num() < int32(Roads.pavement.vertices.size())) Dust.Add(Here + (bStones ? STONES : 0));
		return Here;
	};
	FStrip Bed, Rails, Verge;
	Bed.Origin = Rails.Origin = Verge.Origin = Origin;
	for (uint32 Id : Edges)
	{
		const Edge& E = *Net.GetEdge(Id);
		if (E.kind == Kind::Canal) continue; // Its banks are models, and its water comes with the land.
		if (E.kind == Kind::Road)
		{
			/* Without the plain sides of a bridge. */
			const size_t Points = Roads.deck.vertices.size(), Corners = Roads.deck.indices.size();
			const size_t Before[3] = {Roads.asphalt.indices.size(), Roads.pavement.indices.size(), Roads.verge.indices.size()};
			AddRoad(Roads, E);
			AddTunnelWalks(Roads.pavement, E);
			/* A bay beside the lane brings its own kerb and pavement on its side. */
			for (const FRvLay& Lay : Lays)
			{
				if (Lay.Edge != Id) continue;
				const Vec3 Mid = E.At(FMath::Clamp(Lay.Middle, 0.0, E.Length()));
				const Vec2 Dir = E.path.Direction(FMath::Clamp(Lay.Middle, 0.0, E.Length())), Left = Dir.Left();
				const double Half = SpecOf(E.road).half;
				int32 Which = 1;
				for (Surface* Part : {&Roads.pavement, &Roads.verge})
				{
					std::vector<uint32_t>& Ix = Part->indices;
					size_t To = Before[Which++];
					for (size_t t = To; t + 2 < Ix.size(); t += 3)
					{
						double On = 0, Off = 0;
						for (int32 c = 0; c < 3; c++)
						{
							const auto& Q = Part->vertices[Ix[t + c]].p;
							On += ((Q.x - Mid.x) * Dir.x + (Q.y - Mid.y) * Dir.y) / 3;
							Off += ((Q.x - Mid.x) * Left.x + (Q.y - Mid.y) * Left.y) / 3;
						}
						if (FMath::Abs(On) < art::LAY_LONG / 2 && Off * Lay.Side > Half - 0.05) continue;
						Ix[To] = Ix[t]; Ix[To + 1] = Ix[t + 1]; Ix[To + 2] = Ix[t + 2];
						To += 3;
					}
					Ix.resize(To);
				}
			}
			/* The part of a bridge that opens brings its own road: take out what lies there. */
			for (const Leaf& L : E.leaves)
			{
				const Vec3 Mid = E.At(L.s);
				const Vec2 Dir = E.path.Direction(L.s);
				int32 Which = 0;
				for (Surface* Part : {&Roads.asphalt, &Roads.pavement, &Roads.verge})
				{
					std::vector<uint32_t>& Ix = Part->indices;
					size_t To = Before[Which++];
					for (size_t t = To; t + 2 < Ix.size() + 0 && t + 2 < Ix.size() + 1; t += 3)
					{
						if (t + 2 >= Ix.size()) break;
						double Sum = 0, Most = 0;
						for (int32 c = 0; c < 3; c++)
						{
							const auto& Q = Part->vertices[Ix[t + c]].p;
							const double On = (Q.x - Mid.x) * Dir.x + (Q.y - Mid.y) * Dir.y;
							Sum += On / 3; Most = FMath::Max(Most, FMath::Abs(On));
						}
						if (FMath::Abs(Sum) < L.half && Most < L.half + 0.6) continue;
						Ix[To] = Ix[t]; Ix[To + 1] = Ix[t + 1]; Ix[To + 2] = Ix[t + 2];
						To += 3;
					}
					Ix.resize(To);
				}
			}
			const RoadSpec& Spec = SpecOf(E.road);
			const int32 Lanes = !Spec.cars ? 0 : E.road == RoadKind::Highway ? Spec.lanes : Spec.lanes * 2;
			const FColor Kind(uint8(FMath::Clamp(FMath::RoundToInt(Spec.half * 10), 0, 127) + (E.one_way ? 0 : 128)), uint8(E.road == RoadKind::Lane && !E.tram ? 120 : Lanes * 20 + (E.tram || !Spec.cars ? 128 : 0)), uint8(FMath::Clamp(Spec.lane * 50, 0.0, 255.0)), uint8(E.id * 97 % 61 * 4 + Dusty(E.At(E.Length() / 2).XY(), E.road == RoadKind::Lane))); // The last one tells streets apart.
			while (Paint.Num() < int32(Roads.asphalt.vertices.size())) Paint.Add(Kind);
			Roads.deck.vertices.resize(Points);
			Roads.deck.indices.resize(Corners);
			/* Earth against the kerb, so that the pavement does not stand on the grass like a box. */
			AddVerge(Land, E, Verge, RulesOf(E).side - 0.04, 1.9, 0.03, false);
		}
		else AddVerge(Land, E, Verge, 2.85, 2.5, 0.52, true);
		if (E.kind != Kind::Road) AddTrack(E, Net.GetNode(E.a)->edges.size() == 1, Net.GetNode(E.b)->edges.size() == 1, Bed, Rails, Out.Sleepers);
	}
	static const bool bEnds = RvHas(TEXT("RoadEnds"));
	for (const bool bEnd : {false, true}) for (uint32 Id : Nodes)
	{
		if (!bEnd) AddCrossing(Roads, Net, Id);
		else if (bEnds) AddEnd(Roads, Verge, Land, Net, Id);
		const Node* N = Net.GetNode(Id);
		const bool bStones = N && std::all_of(N->edges.begin(), N->edges.end(), [&](uint32 Id2) { const Edge* E = Net.GetEdge(Id2); return !E || E->kind != Kind::Road || E->road == RoadKind::Lane; });
		const FColor Kind(255, bStones ? 120 : 255, 255, uint8(252 + Dusty(N ? N->p.XY() : Vec2{}, bStones)));
		while (Paint.Num() < int32(Roads.asphalt.vertices.size())) Paint.Add(Kind);
	}
	Out.Parts[RvRoad] = FromSurface(Roads.asphalt, Origin, &Paint);
	Out.Parts[RvShoulder] = FromSurface(Roads.verge, Origin);
	/* Each row of a pavement begins below the kerb and has four corners, and the third one lies at the houses. The material wants to know how far that is. */
	TArray<FColor> Wide;
	const std::vector<Vertex>& Row = Roads.pavement.vertices;
	for (size_t i = 0; i < Row.size(); i++)
	{
		const bool bRow = Row[i].u < 0 && i + 3 < Row.size();
		for (int32 k = 0; k < (bRow ? 4 : 1); k++) Wide.Add(FColor(uint8(bRow ? FMath::Clamp(FMath::RoundToInt(Row[i + 2].u * 25), 0, 255) : 255), Dust[int32(i) + k] & 3, Dust[int32(i) + k] & STONES ? 255 : 0));
		if (bRow) i += 3;
	}
	Out.Parts[RvPavement] = FromSurface(Roads.pavement, Origin, &Wide);
	Out.Parts[RvDeck] = FromSurface(Roads.deck, Origin);
	Out.Parts[RvBed] = Bed.Make();
	Out.Parts[RvRail] = Rails.Make();
	Out.Parts[RvVerge] = Verge.Make();
	return Out;
}

static const FColor GOOD(255, 176, 70, 200), HIGH(90, 190, 255, 200), DEEP(190, 120, 255, 200), WRONG(255, 28, 14, 230), PALE(255, 236, 224, 255);
/** Too dear: stripes in crimson, so that nobody needs the colour to tell it from what cannot be built. */
static FColor Dear(int32 Point) { return Point / 2 % 2 ? FColor(255, 40, 110, 235) : FColor(255, 40, 110, 70); }

/** A ribbon just above a line, and a curtain down to the ground where it is a bridge. */
static void AddRibbon(FStrip& Out, const std::vector<Vec3>& Line, TFunctionRef<FColor(int32)> Colour, const std::vector<double>* Ground, double Half)
{
	const int32 Count = int32(Line.size());
	double Way = 0, Cross = Half;
	for (int32 i = 0; i < Count; i++)
	{
		const Vec3& P = Line[i];
		if (i > 0) Way += (P.XY() - Line[i - 1].XY()).Length();
		const Vec2 D = (Line[FMath::Min(i + 1, Count - 1)].XY() - Line[FMath::Max(i - 1, 0)].XY()).Unit();
		const FVector Side = FVector(-D.y, D.x, 0) * Half * 100, At = Cm(P) + FVector(0, 0, 35);
		const FColor C = Colour(i);
		const uint32 A = Out.Add(At - Side, FVector3f(0, 0, 1), -1, Way, C);
		Out.Add(At + Side, FVector3f(0, 0, 1), 1, Way, C);
		if (i > 0) Out.Quad(A - 2, A, A + 1, A - 1);
		/* Crosses on what can't be built, so that nobody needs the red to see it. */
		if (C != WRONG || Way < Cross) continue;
		Cross = Way + FMath::Max(4 * Half, 12.0);
		const FVector Along = (Cm(Line[FMath::Min(i + 1, Count - 1)]) - Cm(Line[FMath::Max(i - 1, 0)])).GetSafeNormal() * Half * 100, Up(0, 0, 8);
		for (const double Turn : {-0.6, 0.6})
		{
			const FVector Arm = Along * 0.6 + Side * Turn, Thick = (Along * Turn - Side * 0.6) * 0.16;
			const uint32 X = Out.Add(At + Up - Arm - Thick, FVector3f(0, 0, 1), 1, Way, PALE);
			Out.Add(At + Up + Arm - Thick, FVector3f(0, 0, 1), 1, Way, PALE);
			Out.Add(At + Up + Arm + Thick, FVector3f(0, 0, 1), 1, Way, PALE);
			Out.Add(At + Up - Arm + Thick, FVector3f(0, 0, 1), 1, Way, PALE);
			Out.Quad(X, X + 1, X + 2, X + 3);
		}
	}
	if (!Ground) return;
	for (int32 i = 1; i < Count; i++)
	{
		const double Deep = FMath::Max(Line[i].z - FMath::Max(0.0, (*Ground)[i]), Line[i - 1].z - FMath::Max(0.0, (*Ground)[i - 1]));
		if (Deep < 2.5) continue;
		FColor C = Colour(i);
		C.A = 45;
		const FVector P = Cm(Line[i - 1]), Q = Cm(Line[i]);
		const uint32 A = Out.Add(FVector(P.X, P.Y, FMath::Max(0.0, (*Ground)[i - 1]) * 100), FVector3f(0, 0, 1), 0, 0, C);
		Out.Add(FVector(Q.X, Q.Y, FMath::Max(0.0, (*Ground)[i]) * 100), FVector3f(0, 0, 1), 0, 0, C);
		Out.Add(Q, FVector3f(0, 0, 1), 0, 0, C);
		Out.Add(P, FVector3f(0, 0, 1), 0, 0, C);
		Out.Quad(A, A + 1, A + 2, A + 3);
	}
}

TSharedPtr<FRvPreview> MakePreview(const Terrain& Land, const Network& Net, const std::vector<House>& Houses, const Draft& Draft, const Surroundings* Around, const std::vector<rv::Draft>& More, const rvui::Purse& Purse, const Woods* Trees)
{
	auto Out = MakeShared<FRvPreview>();
	Out->More = More;
	std::vector<rv::Draft> All{Draft};
	All.insert(All.end(), More.begin(), More.end());
	std::vector<Plan> Plans = MakePlans(Land, Net, Houses, All, Around);
	if (Plans.empty()) return Out;
	int64 Cost = 0;
	bool bAll = true;
	for (const Plan& P : Plans) { Cost += P.cost; bAll &= P.ok; }
	Out->bShort = bAll && Purse.Lacks(Cost) > 0;
	const auto Beyond = Out->bShort ? rvui::BeyondMoney(Plans, Purse.cash) : std::vector<std::pair<size_t, size_t>>(Plans.size());
	FStrip Strip;
	bool bAny = false;
	for (size_t n = 0; n < Plans.size(); n++)
	{
		const Plan& P = Plans[n];
		if (P.line.size() < 2) continue;
		if (!bAny) Strip.Origin = Out->Origin = Cm(P.line[0]);
		bAny = true;
		AddRibbon(Strip, P.line, [&](int32 i) { return size_t(i) >= Beyond[n].first && size_t(i) < Beyond[n].second ? Dear(i) : P.state[i] == 2 ? WRONG : P.state[i] == 1 ? HIGH : P.state[i] == 3 ? DEEP : GOOD; }, &P.ground, RulesOf(Draft.kind).side);
	}
	if (Draft.kind == Kind::Track || (Draft.kind == Kind::Road && !SpecOf(Draft.road).path))
	{
		std::vector<const Plan*> Rides;
		for (const Plan& P : Plans) Rides.push_back(&P);
		rvui::AddView(Out->View, Rides, Land, Trees);
	}
	/* One plan for the panel: the parts in a row. */
	Plan& P = Out->Plan = MoveTemp(Plans[0]);
	for (size_t i = 1; i < Plans.size(); i++)
	{
		const Plan& Q = Plans[i];
		if (Q.line.size() > 1 && Q.ground.size() == Q.line.size() && Q.state.size() == Q.line.size())
		{
			P.line.insert(P.line.end(), Q.line.begin() + 1, Q.line.end());
			P.ground.insert(P.ground.end(), Q.ground.begin() + 1, Q.ground.end());
			P.state.insert(P.state.end(), Q.state.begin() + 1, Q.state.end());
		}
		P.joints.insert(P.joints.end(), Q.joints.begin(), Q.joints.end());
		P.locks.insert(P.locks.end(), Q.locks.begin(), Q.locks.end());
		P.length += Q.length; P.cost += Q.cost; P.trees += Q.trees; P.tunnel_length += Q.tunnel_length;
		P.radius = std::min(P.radius, Q.radius); P.grade = std::max(P.grade, Q.grade);
		if (Q.speed > 0) P.speed = P.speed > 0 ? std::min(P.speed, Q.speed) : Q.speed;
		if (Q.bridge_length > P.bridge_length) { P.bridge = Q.bridge; P.bridge_length = Q.bridge_length; P.bridge_height = Q.bridge_height; }
		if (!Q.ok) { P.ok = false; P.problem = Q.problem; P.where = Q.where; }
		P.after = Q.after;
	}
	if (bAny) Out->Mesh = Strip.Make();
	return Out;
}

TSharedPtr<FRvPreview> MakeSite(const std::vector<std::vector<Vec3>>& Lines, double Half, bool bOk, bool bShort)
{
	auto Out = MakeShared<FRvPreview>();
	if (Lines.empty() || Lines[0].size() < 2) return Out;
	FStrip Strip;
	Strip.Origin = Out->Origin = Cm(Lines[0][0]);
	for (const std::vector<Vec3>& L : Lines) if (L.size() > 1) AddRibbon(Strip, L, [&](int32 i) { return bShort ? Dear(i) : bOk ? GOOD : WRONG; }, nullptr, Half);
	Out->Mesh = Strip.Make();
	return Out;
}

TSharedPtr<FRvPreview> MakeFresh(const Network& After, const std::vector<uint32_t>& Edges, const Terrain& Land, bool bOk, bool bShort, const std::vector<Vec3>& Beyond)
{
	auto Out = MakeShared<FRvPreview>();
	FStrip Strip;
	bool bAny = false;
	for (const uint32_t Id : Edges)
	{
		const Edge* E = After.GetEdge(Id);
		if (!E || E->line.size() < 2) continue;
		std::vector<Vec3> Line;
		std::vector<double> Ground;
		for (size_t i = 0; i < E->line.size(); i++) { Line.push_back({E->line[i].x, E->line[i].y, E->z[i]}); Ground.push_back(Land.Height(E->line[i].x, E->line[i].y)); }
		if (!bAny) Strip.Origin = Out->Origin = Cm(Line[0]);
		bAny = true;
		auto On = [&](int32 i) { return i < int32(E->bridge.size()) ? Bed(E->bridge[i]) : Bed::Ground; };
		auto Reached = [&](int32 i) { if (!bShort) return true; for (const Vec3& Q : Beyond) if ((Q.XY() - Line[i].XY()).Length() < 4) return false; return !Beyond.empty(); };
		AddRibbon(Strip, Line, [&](int32 i) { return !Reached(i) ? Dear(i) : !bOk && !bShort ? WRONG : On(i) == Bed::Bridge ? HIGH : On(i) == Bed::Tunnel ? DEEP : GOOD; }, &Ground, E->kind == Kind::Canal ? CANAL_HALF : RulesOf(*E).side);
	}
	if (bAny) Out->Mesh = Strip.Make();
	return Out;
}

TSharedPtr<FRvPreview> MakeBlocked(const std::vector<Hindrance>& All, const Terrain& Land)
{
	auto Out = MakeShared<FRvPreview>();
	FStrip Strip;
	bool bAny = false;
	for (const Hindrance& Each : All)
	{
		const size_t N = Each.corners.size();
		if (N < 3) continue;
		if (!bAny) Strip.Origin = Out->Origin = Cm(Each.corners[0]);
		bAny = true;
		/* Rings around the middle. The outermost one is the bright edge of the material. */
		Vec3 Middle;
		double Wide = 0;
		for (const Vec3& P : Each.corners) { Middle.x += P.x / double(N); Middle.y += P.y / double(N); Middle.z += P.z / double(N); }
		for (const Vec3& P : Each.corners) Wide = FMath::Max(Wide, (P.XY() - Middle.XY()).Length());
		const int32 Rings = FMath::Clamp(FMath::CeilToInt32(Wide / 16), 1, 6);
		auto Part = [&](const Vec3& P, double Far) { return Vec3{Middle.x + (P.x - Middle.x) * Far, Middle.y + (P.y - Middle.y) * Far, Middle.z + (P.z - Middle.z) * Far}; };
		auto Put = [&](const Vec3& P, double U, double Up) { return Strip.Add(Cm({P.x, P.y, FMath::Max3(P.z, Land.Height(P.x, P.y), Land.Water(P.x, P.y)) + 0.3 + Up}), FVector3f(0, 0, 1), U, 8, WRONG); };
		for (size_t i = 0; i < N; i++)
		{
			const Vec3 &A = Each.corners[i], &B = Each.corners[(i + 1) % N];
			for (int32 k = 0; k < Rings; k++)
			{
				const double In = double(k) / Rings, To = double(k + 1) / Rings;
				Strip.Quad(Put(Part(A, In), In, Each.high), Put(Part(A, To), To, Each.high), Put(Part(B, To), To, Each.high), Put(Part(B, In), In, Each.high));
			}
			if (Each.high > 0) Strip.Quad(Put(A, 0, 0), Put(B, 0, 0), Put(B, 0, Each.high), Put(A, 0, Each.high));
		}
	}
	if (bAny) Out->Mesh = Strip.Make();
	return Out;
}

TSharedPtr<FRvPreview> MakeWash(const rvui::Washed& Washed, const Terrain& Land, bool bClear)
{
	auto Look = [bClear](uint32 C, int32 I, int32 J) { if (bClear) C = rvui::ClearAt(C, I, J); return FColor(uint8(C >> 16 & 255), uint8(C >> 8 & 255), uint8(C & 255), uint8(C >> 24)); };
	auto Out = MakeShared<FRvPreview>();
	FStrip Strip;
	Strip.Origin = Out->Origin = FVector(Washed.middle.x, Washed.middle.y, Land.Height(Washed.middle.x, Washed.middle.y)) * 100;
	const rvui::WashField& F = Washed.field;
	if (F.across > 0 && F.cells.size() == size_t(F.across) * size_t(F.across))
	{
		/* A square has a height at each corner, and smaller parts when it is large, so that it follows the hills. */
		const int32 Parts = FMath::Clamp(FMath::CeilToInt32(F.side / 24), 1, 3);
		const double Side = F.side / Parts;
		for (int32 J = 0; J < F.across; J++) for (int32 I = 0; I < F.across; I++)
		{
			const uint32 C = F.cells[size_t(J * F.across + I)];
			if (!(C >> 24)) continue;
			const FColor Colour = Look(C, I, J);
			const double X = F.low.x + I * F.side, Y = F.low.y + J * F.side;
			uint32 First = 0;
			for (int32 V = 0; V <= Parts; V++) for (int32 U = 0; U <= Parts; U++)
			{
				const double Px = X + U * Side, Py = Y + V * Side;
				const uint32 At = Strip.Add(FVector(Px, Py, FMath::Max(Land.Height(Px, Py), Land.Water(Px, Py)) + 0.25) * 100, FVector3f(0, 0, 1), 0, 0, Colour);
				if (!U && !V) First = At;
			}
			for (int32 V = 0; V < Parts; V++) for (int32 U = 0; U < Parts; U++)
			{
				const uint32 A = First + V * (Parts + 1) + U;
				Strip.Quad(A, A + 1, A + Parts + 2, A + Parts + 1);
			}
		}
	}
	for (const rvui::Stripe& S : Washed.stripes) if (S.line.size() > 1)
		AddRibbon(Strip, S.line, [&](int32 i) { return Look(S.rgb | 190u << 24, i, 0); }, nullptr, S.half);
	Out->Mesh = Strip.Make();
	return Out;
}

TSharedPtr<FRvPreview> MakeMark(const Edge& E)
{
	auto Out = MakeShared<FRvPreview>();
	std::vector<Vec3> Line;
	for (size_t i = 0; i < E.line.size(); i++) Line.push_back({E.line[i].x, E.line[i].y, E.z[i]});
	FStrip Strip;
	Strip.Origin = Out->Origin = Cm(Line[0]);
	AddRibbon(Strip, Line, [](int32) { return WRONG; }, nullptr, RulesOf(E).side);
	Out->Mesh = Strip.Make();
	return Out;
}
