#if WITH_DEV_AUTOMATION_TESTS

#include "LeakArenaMode.h"
#include "LeakArenaWidget.h"
#include "SpineSkeletonAnimationComponent.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "GameMapsSettings.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "PaperTileLayer.h"
#include "PaperTileMap.h"
#include "PaperTileMapComponent.h"
#include "Tests/AutomationCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeakCombatTimingTest, "LEAK.Slice.CombatTiming",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLeakCombatTimingTest::RunTest(const FString& Parameters)
{
	ULeakCombatComponent* Combat = NewObject<ULeakCombatComponent>();
	TestFalse(TEXT("Skill waits for 60 combat seconds"), Combat->StartCast(59.99, FVector::RightVector));
	TestTrue(TEXT("Full skill can be cast"), Combat->StartCast(60., FVector::RightVector));
	TestFalse(TEXT("Cannot change aim during a cast"), Combat->StartCast(61., FVector::ForwardVector));
	TestEqual(TEXT("Aim remains locked"), Combat->CastDirection, FVector::RightVector);
	TArray<int32> Waves;
	for (int32 Frame = 0; Frame <= 360; ++Frame)
	{
		int32 Rays = 0;
		if (Combat->TakeFireWave(60. + Frame / 60., Rays)) Waves.Add(Rays);
	}
	const TArray<int32> Expected = {3, 3, 3, 5, 5, 5, 5};
	TestTrue(TEXT("Seven waves with the overload spread"), Waves == Expected);
	TestFalse(TEXT("Sword available after six seconds"), Combat->IsCasting());
	TestEqual(TEXT("Recharge starts at cast end"), Combat->SkillReadyAt, 126.);

	Combat->Experience = 11;
	Combat->ApplyUpgrade(ELeakUpgrade::Heater);
	TestEqual(TEXT("First level carries excess experience"), Combat->Experience, 7);
	const double Step = 1. / 60.;
	for (int32 Frame = 1; Frame <= 540; ++Frame)
	{
		const FVector From((Frame - 1) * 5., 0., 0.);
		Combat->AdvanceHeater(Frame * Step, Step, From, From + FVector(5., 0., 0.));
		if (Frame == 495) TestTrue(TEXT("Warning precedes expansion"), Combat->IsWarning(Frame * Step));
		if (Frame == 537) TestTrue(TEXT("Level two reaches 3.2 metres"), FMath::IsNearlyEqual(Combat->WaveRadius, 320., 0.01));
	}
	TestEqual(TEXT("One heat wave"), Combat->HeatWaveId, 1);
	TestTrue(TEXT("Center locks at warning end"), Combat->HeatCenter.Equals(FVector(2550., 0., 0.), 0.01));
	TestEqual(TEXT("Only unexpired embers remain"), Combat->Embers.Num(), 7);
	for (int32 Sample = 19; Sample <= 25; ++Sample)
	{
		const FVector ExpectedPoint(Sample * 105., 0., 0.);
		TestTrue(TEXT("Ember lies on the sampled path"), Combat->Embers.ContainsByPredicate(
			[&](const FLeakEmber& Ember) { return Ember.Position.Equals(ExpectedPoint, 0.01); }));
	}
	for (int32 Frame = 541; Frame <= 700; ++Frame)
		Combat->AdvanceHeater(Frame * Step, Step, FVector::ZeroVector, FVector::ZeroVector);
	TestTrue(TEXT("Stationary player leaves no new embers"), Combat->Embers.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeakRunTest, "LEAK.Slice.RunFlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLeakRunTest::RunTest(const FString& Parameters)
{
	FTestWorldWrapper Wrapper;
	if (!Wrapper.CreateTestWorld(EWorldType::Game)) return false;
	UWorld* World = Wrapper.GetTestWorld();
	World->GetWorldSettings()->DefaultGameMode = ALeakArenaMode::StaticClass();
	if (!Wrapper.BeginPlayInTestWorld()) return false;
	ALeakArenaMode* Mode = World->GetAuthGameMode<ALeakArenaMode>();
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	ALeakArenaPawn* Pawn = World->SpawnActor<ALeakArenaPawn>();
	if (!TestNotNull(TEXT("Arena mode"), Mode) || !Controller || !Pawn) return false;
	Controller->Possess(Pawn);

	for (int32 Frame = 0; Frame < 400 && Mode->State() == ELeakRunState::Combat; ++Frame)
		Mode->Tick(0.1f);
	if (!TestTrue(TEXT("First real kill drops collected within 40 seconds"), Mode->State() == ELeakRunState::Supply)) return false;
	AddInfo(FString::Printf(TEXT("First supply at %.2f combat seconds after %d kills"), Mode->Time(), Mode->KillCount()));
	const double SupplyTime = Mode->Time();
	const int32 SupplyKills = Mode->KillCount();
	const TArray<ELeakUpgrade> Expected = {ELeakUpgrade::Heater, ELeakUpgrade::Blade, ELeakUpgrade::RiotGear};
	TestTrue(TEXT("First offer has fixed choices"), Mode->Choices() == Expected);
	Mode->Tick(5.f);
	TestEqual(TEXT("Supply freezes clock"), Mode->Time(), SupplyTime);
	TestEqual(TEXT("Supply freezes enemies"), Mode->KillCount(), SupplyKills);
	Mode->ChooseUpgrade(99);
	TestTrue(TEXT("Invalid submission keeps offer open"), Mode->State() == ELeakRunState::Supply);
	Mode->ChooseUpgrade(0);
	Mode->ChooseUpgrade(0);
	TestEqual(TEXT("Only one heater upgrade is applied"), Pawn->Combat->HeaterLevel, 2);
	TestEqual(TEXT("Only one level is spent"), Pawn->Combat->Level, 2);

	// Keep the player alive while exercising normal spawning and combat up to extraction.
	for (int32 Frame = 0; Frame < 1000 && Mode->Time() < Mode->Duration; ++Frame)
	{
		if (Mode->State() == ELeakRunState::Supply) Mode->ChooseUpgrade(0);
		Pawn->Combat->Health = 100.f;
		Mode->Tick(0.1f);
	}
	TestTrue(TEXT("Timer ends in victory"), Mode->State() == ELeakRunState::Victory);
	Mode->Tick(1.f);
	TestEqual(TEXT("Result freezes the clock"), Mode->Time(), Mode->Duration);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeakSnowfieldRoundTripTest, "LEAK.Slice.SnowfieldRoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLeakSnowfieldRoundTripTest::RunTest(const FString& Parameters)
{
	FTestWorldWrapper Wrapper;
	if (!Wrapper.CreateTestWorld(EWorldType::Game)) return false;
	UWorld* World = Wrapper.GetTestWorld();
	World->GetWorldSettings()->DefaultGameMode = ALeakArenaMode::StaticClass();
	if (!Wrapper.BeginPlayInTestWorld()) return false;
	auto* Mode = World->GetAuthGameMode<ALeakArenaMode>();
	auto* Controller = World->SpawnActor<APlayerController>();
	auto* Pawn = World->SpawnActor<ALeakArenaPawn>();
	if (!Mode || !Controller || !Pawn) return false;
	Controller->Possess(Pawn);
	Mode->Tick(0.05f);

	auto ReadGround = [Mode]()
	{
		TMap<FIntPoint, int32> Ground;
		TInlineComponentArray<UPaperTileMapComponent*> Chunks(Mode);
		for (UPaperTileMapComponent* Chunk : Chunks)
		{
			if (!Chunk->IsVisible()) continue;
			for (int32 Y = 0; Y < Chunk->TileMap->MapHeight; ++Y)
			{
				for (int32 X = 0; X < Chunk->TileMap->MapWidth; ++X)
				{
					const FVector Center = Chunk->GetTileCenterPosition(X, Y, 0, true);
					Ground.Add(FIntPoint(FMath::RoundToInt(Center.X), FMath::RoundToInt(Center.Y)),
						Chunk->GetTile(X, Y, 0).PackedTileIndex);
				}
			}
		}
		return Ground;
	};
	const auto StartGround = ReadGround();
	const FIntPoint Post(-256, -512);
	if (!TestEqual(TEXT("Carved post at the starting fork"), StartGround.FindRef(Post), 27)) return false;
	const FVector Drop(Post.X, Post.Y, 35.);
	Mode->ExperienceDrops.Add(Drop);
	const FVector Start = Pawn->GetActorLocation();
	const FVector Diagonal = FVector(1., -1., 0.).GetSafeNormal();
	Pawn->Move(Diagonal, 24.);
	Mode->Tick(0.05f);
	TestTrue(TEXT("Both axes cross the old arena boundary"), Pawn->GetActorLocation().X > 2800. && Pawn->GetActorLocation().Y < -2800.);
	const auto FarGround = ReadGround();
	TestFalse(TEXT("Starting fork has left the visible terrain"), FarGround.Contains(Post));
	TestEqual(TEXT("Distant ground covers the same number of tiles"), FarGround.Num(), StartGround.Num());
	TestTrue(TEXT("Drop retains its world position"), Mode->ExperienceDrops.Contains(Drop));
	Pawn->Move(-Diagonal, 24.);
	Mode->Tick(0.05f);
	TestTrue(TEXT("Round trip returns to start"), Pawn->GetActorLocation().Equals(Start, 0.01));
	TestTrue(TEXT("Every returning tile matches its original artwork"), StartGround.OrderIndependentCompareEqual(ReadGround()));
	const FVector ToPost = FVector(Drop.X, Drop.Y, Start.Z) - Start;
	Pawn->Move(ToPost.GetSafeNormal(), ToPost.Size() / 500.);
	Mode->Tick(0.1f);
	TestEqual(TEXT("Returning to the post awards experience once"), Pawn->Combat->Experience, 1);
	TestTrue(TEXT("Collected drop is removed"), Mode->ExperienceDrops.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeakMovementTest, "LEAK.Slice.CameraRelativeMovement",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter | EAutomationTestFlags::NonNullRHI)

bool FLeakMovementTest::RunTest(const FString& Parameters)
{
	AutomationOpenMap(UGameMapsSettings::GetGameDefaultMap(), true);
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		APlayerController* Controller = World->GetFirstPlayerController();
		ALeakArenaPawn* Pawn = Controller ? Cast<ALeakArenaPawn>(Controller->GetPawn()) : nullptr;
		ALeakArenaMode* Mode = World->GetAuthGameMode<ALeakArenaMode>();
		if (!TestNotNull(TEXT("Arena pawn"), Pawn) || !TestNotNull(TEXT("Arena mode"), Mode)) return true;
		auto* Animation = Pawn->FindComponentByClass<USpineSkeletonAnimationComponent>();
		if (!TestNotNull(TEXT("Talulah animation"), Animation)) return true;
		Mode->Tick(0.1f);
		const FKey Keys[] = { EKeys::W, EKeys::A, EKeys::S, EKeys::D };
		const FVector2D ScreenDirections[] = { {0, -1}, {-1, 0}, {0, 1}, {1, 0} };
		for (const double Yaw : {0., 125.})
		{
			Pawn->SetActorRotation(FRotator(0., Yaw, 0.));
			Controller->SetControlRotation(Pawn->GetActorRotation());
			Controller->UpdateCameraManager(0.1f);
			for (int32 Index = 0; Index < UE_ARRAY_COUNT(Keys); ++Index)
			{
				const float PreviousScale = Animation->GetScaleX();
				const FVector Before = Pawn->GetActorLocation();
				Controller->InputKey(FInputKeyEventArgs::CreateSimulated(Keys[Index], IE_Pressed, 1.f));
				Controller->PlayerTick(0.1f);
				Mode->Tick(0.1f);
				Controller->InputKey(FInputKeyEventArgs::CreateSimulated(Keys[Index], IE_Released, 0.f));
				Controller->PlayerTick(0.1f);
				FVector2D Start(0.), End(0.);
				const bool bProjected = Controller->ProjectWorldLocationToScreen(Before, Start)
					&& Controller->ProjectWorldLocationToScreen(Pawn->GetActorLocation(), End);
				TestTrue(FString::Printf(TEXT("%s at yaw %.0f: world delta %s, projected %d, screen delta %s"),
					*Keys[Index].ToString(), Yaw, *(Pawn->GetActorLocation() - Before).ToString(), bProjected, *(End - Start).ToString()),
					bProjected && (End - Start).GetSafeNormal().Equals(ScreenDirections[Index], 0.01));
				const double Horizontal = ScreenDirections[Index].X;
				const float ExpectedScale = Horizontal == 0. ? PreviousScale : float(Horizontal);
				TestEqual(TEXT("Sprite faces horizontal travel and keeps facing on vertical travel"),
					Animation->GetScaleX(), ExpectedScale);
			}
		}
		Pawn->PlaySlash(-Pawn->GetActorRightVector());
		TestEqual(TEXT("Slash faces a target on the left"), Animation->GetScaleX(), -1.f);
		Pawn->Move(FVector::ZeroVector, Animation->GetAnimationDuration(TEXT("Attack")) + 0.1);
		TestEqual(TEXT("After the slash, idle faces the last horizontal movement"), Animation->GetScaleX(), 1.f);
		return true;
	}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeakRestartTest, "LEAK.Slice.RestartFromResult",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FLeakRestartTest::RunTest(const FString& Parameters)
{
	AutomationOpenMap(UGameMapsSettings::GetGameDefaultMap(), true);
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		ALeakArenaMode* Mode = World->GetAuthGameMode<ALeakArenaMode>();
		ALeakArenaPawn* Pawn = Cast<ALeakArenaPawn>(World->GetFirstPlayerController()->GetPawn());
		if (!TestNotNull(TEXT("Default map uses arena rules"), Mode) || !TestNotNull(TEXT("Default pawn"), Pawn)) return true;
		Pawn->Combat->Health = 0.f;
		Mode->Tick(0.1f);
		TestTrue(TEXT("Zero health ends run"), Mode->State() == ELeakRunState::Defeat);
		TArray<UUserWidget*> Widgets;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, ULeakArenaWidget::StaticClass());
		if (!TestEqual(TEXT("One arena HUD in the viewport"), Widgets.Num(), 1)) return true;
		TArray<UWidget*> Controls;
		Widgets[0]->WidgetTree->GetAllWidgets(Controls);
		for (UWidget* Control : Controls)
		{
			UButton* Button = Cast<UButton>(Control);
			if (Button && Button->IsVisible())
			{
				Button->OnClicked.Broadcast();
				ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([this, OldMode = TWeakObjectPtr<ALeakArenaMode>(Mode)]()
				{
					UWorld* NewWorld = AutomationCommon::GetAnyGameWorld();
					ALeakArenaMode* NewMode = NewWorld ? NewWorld->GetAuthGameMode<ALeakArenaMode>() : nullptr;
					if (!NewMode || NewMode == OldMode.Get() || NewMode->Time() <= 0.) return false;
					ALeakArenaPawn* NewPawn = CastChecked<ALeakArenaPawn>(NewWorld->GetFirstPlayerController()->GetPawn());
					TestEqual(TEXT("Fresh health"), NewPawn->Combat->Health, 100.f);
					TestEqual(TEXT("Fresh equipment"), NewPawn->Combat->HeaterLevel, 1);
					TestEqual(TEXT("Fresh kill count"), NewMode->KillCount(), 0);
					TestTrue(TEXT("Fresh combat clock"), NewMode->State() == ELeakRunState::Combat && NewMode->Time() < 2.);
					return true;
				}, [this]() { AddError(TEXT("Restart button did not load a fresh run")); return true; }, 20.f));
				return true;
			}
		}
		AddError(TEXT("No result button visible"));
		return true;
	}));
	return true;
}

#endif
