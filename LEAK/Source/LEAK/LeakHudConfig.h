#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Layout/Margin.h"
#include "LeakHudConfig.generated.h"

UCLASS(Config=LeakHud, DefaultConfig)
class ULeakHudConfig : public UObject
{
	GENERATED_BODY()

public:
	static const ULeakHudConfig& Get() { return *GetDefault<ULeakHudConfig>(); }

	UPROPERTY(Config) FString HealthLabel;
	UPROPERTY(Config) FString EquipmentLabel;
	UPROPERTY(Config) FString RelicsLabel;
	UPROPERTY(Config) FString RankedItem;
	UPROPERTY(Config) FString InventoryCount;
	UPROPERTY(Config) FString EmptyInventory;
	UPROPERTY(Config) FString Casting;
	UPROPERTY(Config) FString SkillReady;
	UPROPERTY(Config) FString MaxLevel;
	UPROPERTY(Config) FString WaveStatus;
	UPROPERTY(Config) FString LevelLabel;
	UPROPERTY(Config) FString ExperienceLabel;
	UPROPERTY(Config) FString SkillStatus;
	UPROPERTY(Config) FString BarrierValue;
	UPROPERTY(Config) FString SelectHeading;
	UPROPERTY(Config) FString ChestHeading;
	UPROPERTY(Config) FString SupplyHeading;
	UPROPERTY(Config) FString Victory;
	UPROPERTY(Config) FString Defeat;
	UPROPERTY(Config) FString ResultStats;
	UPROPERTY(Config) FString FirstEvolution;
	UPROPERTY(Config) FString Restart;
	UPROPERTY(Config) FString DeveloperTitle;
	UPROPERTY(Config) FString SwitchMap;
	UPROPERTY(Config) FString MapUnavailable;
	UPROPERTY(Config) FString SpawnButton;
	UPROPERTY(Config) FString EnemyCount;
	UPROPERTY(Config) int32 SmallFont;
	UPROPERTY(Config) int32 StatusFont;
	UPROPERTY(Config) int32 HeadingFont;
	UPROPERTY(Config) int32 CardFont;
	UPROPERTY(Config) int32 DeveloperFont;
	UPROPERTY(Config) float PortraitSize;
	UPROPERTY(Config) float InventoryIconSize;
	UPROPERTY(Config) float SkillIconSize;
	UPROPERTY(Config) FString SkillReadyMarkerIcon;
	UPROPERTY(Config) float CardIconSize;
	UPROPERTY(Config) float MenuMinWidth;
	UPROPERTY(Config) float MenuMaxWidth;
	UPROPERTY(Config) float MenuMaxHeight;
	UPROPERTY(Config) float BarWidth;
	UPROPERTY(Config) float HealthBarHeight;
	UPROPERTY(Config) float ExperienceBarHeight;
	UPROPERTY(Config) float InventoryWrapWidth;
	UPROPERTY(Config) float ResultWrapWidth;
	UPROPERTY(Config) FLinearColor PanelInk;
	UPROPERTY(Config) FLinearColor SecondaryText;
	UPROPERTY(Config) FLinearColor RecordLime;
	UPROPERTY(Config) FLinearColor SignalYellow;
	UPROPERTY(Config) FLinearColor BarBackground;
	UPROPERTY(Config) FLinearColor HealthFill;
	UPROPERTY(Config) FLinearColor CardNormal;
	UPROPERTY(Config) FLinearColor CardPressed;
	UPROPERTY(Config) FLinearColor CardText;
	UPROPERTY(Config) FLinearColor CardDetail;
	UPROPERTY(Config) FLinearColor DeveloperText;
	UPROPERTY(Config) FLinearColor CoolingIcon;
	UPROPERTY(Config) FLinearColor EntryArrow;
	UPROPERTY(Config) FLinearColor ChestMarker;
	UPROPERTY(Config) FMargin PanelPadding;
	UPROPERTY(Config) FMargin ScreenMargin;
	UPROPERTY(Config) FMargin VitalsRowPadding;
	UPROPERTY(Config) FMargin OperatorRowPadding;
	UPROPERTY(Config) FMargin IconLabelPadding;
	UPROPERTY(Config) FMargin BarPadding;
	UPROPERTY(Config) FMargin LevelPadding;
	UPROPERTY(Config) FMargin RowPadding;
	UPROPERTY(Config) FMargin InventoryPadding;
	UPROPERTY(Config) FMargin MenuPadding;
	UPROPERTY(Config) FMargin HeadingPadding;
	UPROPERTY(Config) FMargin CardIconPadding;
	UPROPERTY(Config) FMargin CardContentPadding;
	UPROPERTY(Config) FMargin CardPadding;
	UPROPERTY(Config) FMargin MapButtonPadding;
	UPROPERTY(Config) FMargin EnemyCountPadding;
	UPROPERTY(Config) FMargin SpawnButtonPadding;
	UPROPERTY(Config) FMargin GroupPadding;
	UPROPERTY(Config) FMargin ItemLabelPadding;
	UPROPERTY(Config) FVector2D ItemSpacing;
	UPROPERTY(Config) float MarkerMargin;
	UPROPERTY(Config) float MarkerLineWidth;
	UPROPERTY(Config) float ArrowLength;
	UPROPERTY(Config) float ArrowHalfWidth;
	UPROPERTY(Config) float EntryArrowInset;
	UPROPERTY(Config) float ChestMarkerRadius;
	UPROPERTY(Config) TArray<int32> SpawnCounts;
};
