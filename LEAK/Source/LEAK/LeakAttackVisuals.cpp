#include "LeakArenaMode.h"
#include "ProceduralMeshComponent.h"

namespace LeakAttackVisuals
{
const FLinearColor FlameEdge(0.52f, 0.045f, 0.008f);
const FLinearColor Flame(1.f, 0.30f, 0.025f);
const FLinearColor Gold(1.f, 0.72f, 0.13f);
const FLinearColor HotCore(1.f, 0.98f, 0.74f);
const FLinearColor SteelEdge(0.025f, 0.08f, 0.14f);
const FLinearColor Steel(0.24f, 0.73f, 0.89f);

struct FAttackGeometry
{
	TArray<FVector> Vertices;
	TArray<FLinearColor> Colors;

	void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D,
		const FLinearColor& ColorA, const FLinearColor& ColorB, const FLinearColor& ColorC, const FLinearColor& ColorD)
	{
		Vertices.Append({A, B, C, D});
		Colors.Append({ColorA, ColorB, ColorC, ColorD});
	}

	// All distances are relative to the leading tip, along the flight path and across it.
	void Dart(const FVector& Tip, const FVector& Forward, double Length, double Shoulder, double HalfWidth,
		const FLinearColor& Nose, const FLinearColor& Edge, const FLinearColor& Tail)
	{
		const FVector Center = Tip - Forward * Shoulder;
		const FVector Side(-Forward.Y * HalfWidth, Forward.X * HalfWidth, 0.);
		Quad(Tip, Center + Side, Tip - Forward * Length, Center - Side, Nose, Edge, Tail, Edge);
	}

	void Ring(const FVector& Center, double Radius, double Width, const FLinearColor& Outer, const FLinearColor& Inner)
	{
		constexpr int32 Segments = 48;
		const double InnerRadius = FMath::Max(0., Radius - Width);
		FVector Prev = FVector::ForwardVector;
		for (int32 I = 1; I <= Segments; ++I)
		{
			const double Angle = I * (2. * UE_PI / Segments);
			const FVector Next(FMath::Cos(Angle), FMath::Sin(Angle), 0.);
			Quad(Center + Prev * InnerRadius, Center + Prev * Radius, Center + Next * Radius, Center + Next * InnerRadius,
				Inner, Outer, Outer, Inner);
			Prev = Next;
		}
	}

	void Fireball(const FLeakFireShot& Shot, double Time)
	{
		const FVector& D = Shot.Direction;
		const FVector Tip = Shot.Position;
		const FVector Side(-D.Y, D.X, 0.);
		const double Flicker = FMath::Sin(Time * 26. + D.Y * 8.);
		Dart(Tip, D, 155. + 10. * Flicker, 27., 22., Gold, FlameEdge, Flame.CopyWithNewOpacity(0.));
		Dart(Tip - D * 12. + Side * 8., D, 85. + 9. * Flicker, 22., 11., Gold, Flame, Flame.CopyWithNewOpacity(0.));
		Dart(Tip - D * 3., D, 96., 22., 13., HotCore, Gold, Flame);
		Dart(Tip - D * 8., D, 55., 15., 7., FLinearColor::White, HotCore, Gold);
	}

	void CrossbowBolt(const FLeakBolt& Bolt)
	{
		const FVector& Tip = Bolt.Position;
		const FVector& D = Bolt.Direction;
		const FVector Side(-D.Y, D.X, 0.);
		Dart(Tip - D * 60., D, 88., 25., 11., Steel, Steel.CopyWithNewOpacity(0.55f), Steel.CopyWithNewOpacity(0.));
		for (double Sign : {-1., 1.})
		{
			const FVector Tail = Tip - D * 109. + Side * (Sign * 14.);
			const FVector Root = Tip - D * 74.;
			Dart(Root, (Root - Tail).GetSafeNormal(), (Root - Tail).Size(), 22., 5., SteelEdge, Steel, SteelEdge);
		}
		Dart(Tip, D, 112., 70., 6., SteelEdge, SteelEdge, Steel);
		Dart(Tip - D * 10., D, 93., 62., 2.5, FLinearColor::White, Steel, Steel);
		Dart(Tip, D, 47., 34., 16., FLinearColor::White, SteelEdge, SteelEdge);
		Dart(Tip - D * 3., D, 35., 27., 10., FLinearColor::White, Steel, SteelEdge);
	}

	void Submit(UProceduralMeshComponent& Mesh) const
	{
		const FProcMeshSection* Section = Mesh.GetProcMeshSection(0);
		if (Vertices.IsEmpty())
		{
			if (Section) Mesh.ClearAllMeshSections();
			return;
		}
		if (Section && Section->ProcVertexBuffer.Num() == Vertices.Num())
		{
			Mesh.UpdateMeshSection_LinearColor(0, Vertices, {}, {}, Colors, {}, false);
			return;
		}
		TArray<int32> Indices;
		Indices.Reserve(Vertices.Num() / 4 * 6);
		for (int32 I = 0; I < Vertices.Num(); I += 4)
			Indices.Append({I, I + 2, I + 1, I, I + 3, I + 2});
		Mesh.CreateMeshSection_LinearColor(0, Vertices, Indices, {}, {}, Colors, {}, false);
	}
};
}

void ALeakArenaMode::UpdateAttackVisuals(const ALeakArenaPawn& Pawn)
{
	using namespace LeakAttackVisuals;
	const ULeakCombatComponent& Combat = *Pawn.Combat;
	const FVector Origin = Pawn.GetActorLocation();
	FAttackGeometry Effects;
	for (const FLeakEmber& Ember : Combat.Embers)
	{
		const FVector Tip = Ember.Position + FVector::ForwardVector * 15.;
		Effects.Dart(Tip, FVector::ForwardVector, 30., 14., 10., Gold, FlameEdge, Flame);
	}
	if (Combat.IsWarning(Elapsed))
		Effects.Ring(Origin, 75., 8., Gold, FlameEdge);
	if (Combat.WaveRadius > 0.)
		Effects.Ring(Combat.HeatCenter, Combat.WaveRadius, 24., Gold, Flame.CopyWithNewOpacity(0.08f));
	if (Combat.IsCasting())
	{
		const FVector Tip = Origin + Combat.CastDirection * 400.;
		Effects.Dart(Tip, Combat.CastDirection, 400., 48., 4., Gold, Flame, Flame.CopyWithNewOpacity(0.1f));
		Effects.Dart(Tip, Combat.CastDirection, 45., 32., 12., Gold, Flame, FlameEdge);
	}

	if (SlashVisibleUntil > Elapsed)
	{
		const double Progress = FMath::Clamp(1. - (SlashVisibleUntil - Elapsed) / SlashTrailDuration, 0., 1.);
		const double Head = FMath::Min(1., 0.5 + 1.5 * Progress);
		const double Tail = Progress * Progress;
		const FLinearColor Rim = HotCore.CopyWithNewOpacity(1. - Progress);
		const FLinearColor Inner = Flame.CopyWithNewOpacity(0.28 * (1. - Progress));
		FVector PrevOuter, PrevInner;
		for (int32 I = 0; I <= 20; ++I)
		{
			const double T = I / 20.;
			const double Sweep = FMath::Lerp(Tail, Head, T);
			const FVector Dir = SlashDirection.RotateAngleAxis(FMath::Lerp(-SlashHalfAngle, SlashHalfAngle, Sweep), FVector::UpVector);
			const double Reach = SlashReach * (0.72 + 0.28 * FMath::Sin(UE_PI * Sweep));
			const FVector Outer = SlashOrigin + Dir * Reach;
			const FVector Inside = Outer - Dir * (2. + 20. * FMath::Sin(UE_PI * T));
			if (I > 0) Effects.Quad(PrevInner, PrevOuter, Outer, Inside, Inner, Rim, Rim, Inner);
			PrevInner = Inside;
			PrevOuter = Outer;
		}
	}

	for (const FLeakFireShot& Shot : Shots) Effects.Fireball(Shot, Elapsed);
	for (const FLeakBolt& Bolt : Bolts) Effects.CrossbowBolt(Bolt);
	for (const FLeakFlash& Flash : Blasts)
	{
		const double Fade = FMath::Clamp((Flash.Expires - Elapsed) / FLeakFlash::Lifetime, 0., 1.);
		const FLinearColor Edge = (Flash.bBoltHit ? Steel : Flame).CopyWithNewOpacity(Fade);
		if (!Flash.bBoltHit)
			Effects.Ring(Flash.Position, Flash.Radius * (1. - 0.75 * Fade * Fade), 18. * Fade, Gold.CopyWithNewOpacity(Fade), Edge);
		const double Reach = Flash.Radius * (Flash.bBoltHit ? 1. : 0.55) * Fade;
		for (int32 Ray = 0; Ray < 4; ++Ray)
		{
			const FVector Dir = FVector::ForwardVector.RotateAngleAxis(25. + Ray * 90., FVector::UpVector);
			Effects.Dart(Flash.Position + Dir * Reach, Dir, Reach, Reach * 0.83, Reach * 0.16,
				Edge, HotCore.CopyWithNewOpacity(Fade), FLinearColor::White.CopyWithNewOpacity(Fade));
		}
	}
	Effects.Submit(*AttackMesh);
}
