#include "LeakArenaMode.h"
#include "ProceduralMeshComponent.h"
#include "LeakVisualConfig.h"

namespace LeakAttackVisuals
{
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
		const int32 Segments = FMath::Clamp(ULeakVisualConfig::Get().RingSegments, 3, 512);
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

	void ProjectileLayers(const TArray<FLeakDartLayer>& Layers, const FVector& Tip, const FVector& Direction, double Flicker)
	{
		const auto& Style = ULeakVisualConfig::Get();
		const FVector Side(-Direction.Y, Direction.X, 0.);
		for (const auto& Layer : Layers)
		{
			Dart(Tip - Direction * Layer.Back + Side * Layer.Side, Direction,
				Layer.Length + Layer.FlickerLength * Flicker, Layer.Shoulder, Layer.HalfWidth, Style.Tint(Layer.Nose),
				Style.Tint(Layer.Edge).CopyWithNewOpacity(Layer.EdgeAlpha), Style.Tint(Layer.Tail).CopyWithNewOpacity(Layer.TailAlpha));
		}
	}

	void CrossbowBolt(const FLeakBolt& Bolt)
	{
		const auto& Style = ULeakVisualConfig::Get();
		const FVector& D = Bolt.Direction;
		const FVector Side(-D.Y, D.X, 0.);
		const FLinearColor SteelEdge = Style.Tint(TEXT("SteelEdge"));
		for (double Sign : {-1., 1.})
		{
			const FVector Tail = Bolt.Position - D * Style.BoltFinTail.X + Side * (Sign * Style.BoltFinTail.Y);
			const FVector Root = Bolt.Position - D * Style.BoltFinRoot;
			Dart(Root, (Root - Tail).GetSafeNormal(), (Root - Tail).Size(), Style.BoltFinShoulder, Style.BoltFinHalfWidth,
				SteelEdge, Style.Tint(TEXT("Steel")), SteelEdge);
		}
		ProjectileLayers(Style.BoltLayers, Bolt.Position, D, 0.);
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
	const auto& Style = ULeakVisualConfig::Get();
	const FLinearColor FlameEdge = Style.Tint(TEXT("FlameEdge"));
	const FLinearColor Flame = Style.Tint(TEXT("Flame"));
	const FLinearColor Gold = Style.Tint(TEXT("Gold"));
	const FLinearColor HotCore = Style.Tint(TEXT("HotCore"));
	const FLinearColor Steel = Style.Tint(TEXT("Steel"));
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
	if (Combat.UsesFireWaves() && Combat.IsCasting())
	{
		const FVector Tip = Origin + Combat.CastDirection * 400.;
		Effects.Dart(Tip, Combat.CastDirection, 400., 48., 4., Gold, Flame, Flame.CopyWithNewOpacity(0.1f));
		Effects.Dart(Tip, Combat.CastDirection, 45., 32., 12., Gold, Flame, FlameEdge);
	}

	if (FlameUntil > Elapsed)
	{
		const FVector Along = (FlameEnd - FlameStart).GetSafeNormal2D();
		const FVector Side(-Along.Y * FlameWidth * 0.5, Along.X * FlameWidth * 0.5, 0.);
		Effects.Quad(FlameStart - Side, FlameStart + Side, FlameEnd + Side, FlameEnd - Side,
			HotCore, HotCore, Flame.CopyWithNewOpacity(0.25f), Flame.CopyWithNewOpacity(0.25f));
	}
	if (ScorchUntil > Elapsed) Effects.Ring(ScorchCenter, 80., 8., Flame, FlameEdge);
	for (const auto& Charge : Charges) Effects.Ring(Charge.Position, 48., 6., Flame, HotCore);
	for (const auto& Grenade : Grenades)
	{
		if (Elapsed < Grenade.LaunchTime) continue;
		const double T = FMath::Clamp((Elapsed - Grenade.LaunchTime) / (Grenade.ImpactTime - Grenade.LaunchTime), 0., 1.);
		const FVector Position = FMath::Lerp(Grenade.Origin, Grenade.Impact, T) + FVector::UpVector * (180. * T * (1. - T));
		const FVector Direction = (Grenade.Impact - Grenade.Origin).GetSafeNormal2D(UE_SMALL_NUMBER, Pawn.Facing);
		Effects.Dart(Position, Direction, 22., 10., 8., Gold, Steel, FlameEdge);
	}
	for (const auto& Blast : DeathBlasts)
		Effects.Ring(Blast.Center, Blast.Radius, 6., FLinearColor::Red, FlameEdge);
	if (SlashVisibleUntil > Elapsed)
	{
		const double Progress = FMath::Clamp(1. - (SlashVisibleUntil - Elapsed) / FMath::Max(UE_DOUBLE_SMALL_NUMBER, Style.SlashSeconds), 0., 1.);
		const double Head = FMath::Min(1., 0.5 + 1.5 * Progress);
		const double Tail = Progress * Progress;
		const FLinearColor Rim = HotCore.CopyWithNewOpacity(1. - Progress);
		const FLinearColor Inner = Flame.CopyWithNewOpacity(0.28 * (1. - Progress));
		FVector PrevOuter, PrevInner;
		const int32 Segments = FMath::Clamp(Style.SlashSegments, 1, 512);
		for (int32 I = 0; I <= Segments; ++I)
		{
			const double T = double(I) / Segments;
			const double Sweep = FMath::Lerp(Tail, Head, T);
			const FVector Dir = SlashDirection.RotateAngleAxis(FMath::Lerp(-SlashHalfAngle, SlashHalfAngle, Sweep), FVector::UpVector);
			const double Reach = SlashReach * (Style.SlashReachFraction + (1. - Style.SlashReachFraction) * FMath::Sin(UE_PI * Sweep));
			const FVector Outer = SlashOrigin + Dir * Reach;
			const FVector Inside = Outer - Dir * (Style.SlashTipWidth + Style.SlashWidth * FMath::Sin(UE_PI * T));
			if (I > 0) Effects.Quad(PrevInner, PrevOuter, Outer, Inside, Inner, Rim, Rim, Inner);
			PrevInner = Inside;
			PrevOuter = Outer;
		}
	}

	for (const FLeakFireShot& Shot : Shots)
	{
		const double Flicker = FMath::Sin(Elapsed * Style.FlickerRate + Shot.Direction.Y * Style.FlickerDirectionPhase);
		Effects.ProjectileLayers(Style.FireLayers, Shot.Position, Shot.Direction, Flicker);
	}
	for (const FLeakBolt& Bolt : Bolts)
	{
		switch (Bolt.Projectile)
		{
		case ELeakProjectile::GuardianRound:
			Effects.Dart(Bolt.Position, Bolt.Direction, 46., 5., 3., HotCore, Gold, FlameEdge);
			break;
		case ELeakProjectile::Tenzin:
			for (double Angle : {-30., 30.})
				Effects.Dart(Bolt.Position, Bolt.Direction.RotateAngleAxis(Angle, FVector::UpVector),
					48., 24., 8., FLinearColor::White, Steel, Steel.CopyWithNewOpacity(0.15f));
			break;
		case ELeakProjectile::WolfBlade:
			Effects.Dart(Bolt.Position, Bolt.Direction, 65., 18., 11., FLinearColor::White,
				Steel, Steel.CopyWithNewOpacity(0.15f));
			break;
		default:
			Effects.CrossbowBolt(Bolt);
			break;
		}
	}
	for (const FLeakFlash& Flash : Blasts)
	{
		const double Fade = FMath::Clamp((Flash.Expires - Elapsed) / FMath::Max(UE_DOUBLE_SMALL_NUMBER, Style.FlashSeconds), 0., 1.);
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
