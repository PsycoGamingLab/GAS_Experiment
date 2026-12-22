#pragma once

#include "CoreMinimal.h"
#include "NetSessionTypes.generated.h"

/** One session found by a search. Carries no Online Subsystem type. */
USTRUCT(BlueprintType)
struct NETSESSION_API FNetSessionInfo
{
	GENERATED_BODY()

	/** Pass this to JoinSession. Valid until the next search. */
	UPROPERTY(BlueprintReadOnly, Category = "NetSession|Session")
	int32 ResultId = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "NetSession|Session")
	FString HostName;

	UPROPERTY(BlueprintReadOnly, Category = "NetSession|Session")
	int32 CurrentPlayers = 0;

	UPROPERTY(BlueprintReadOnly, Category = "NetSession|Session")
	int32 MaxPlayers = 0;

	UPROPERTY(BlueprintReadOnly, Category = "NetSession|Session")
	int32 PingInMilliseconds = 0;
};

USTRUCT(BlueprintType)
struct NETSESSION_API FNetHostSessionParams
{
	GENERATED_BODY()

	/** Zero or less uses the value from the project settings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NetSession|Session")
	int32 MaxPlayers = 0;
};
