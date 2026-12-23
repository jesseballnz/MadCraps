#pragma once

#include "CoreMinimal.h"
#include "MadCrapsRulesWrapper.generated.h"

/**
 * UMadCrapsRulesWrapper
 * Blueprint roll preview. Use ACrapsTableManager for live wagers.
 * Preview returns point and per-unit line and field profit, not a second bankroll.
 */
UCLASS(BlueprintType)
class MADCRAPSRULES_API UMadCrapsRulesWrapper : public UObject
{
	GENERATED_BODY()

public:
	UMadCrapsRulesWrapper();

	UFUNCTION(BlueprintCallable, Category = "MadCraps|Rules")
	void SetTableConfigFromJSON(const FString& JsonString);

	UFUNCTION(BlueprintCallable, Category = "MadCraps|Rules")
	void Seed(int64 Seed);

	// Zero dice request seeded random values.
	UFUNCTION(BlueprintCallable, Category = "MadCraps|Rules")
	void ResolveRoll(int32 Die1, int32 Die2, int32 CurrentPoint);

	UPROPERTY(BlueprintReadOnly, Category="MadCraps|Rules") int32 Total=0;
	UPROPERTY(BlueprintReadOnly, Category="MadCraps|Rules") int32 NextPoint=0;
	UPROPERTY(BlueprintReadOnly, Category="MadCraps|Rules") float PassNet=0;
	UPROPERTY(BlueprintReadOnly, Category="MadCraps|Rules") float FieldNet=0;
private:
	FRandomStream Stream;
	float Two=2.f, Twelve=3.f;
};
