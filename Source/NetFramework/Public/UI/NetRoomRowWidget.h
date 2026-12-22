#pragma once

#include "CommonButtonBase.h"
#include "CoreMinimal.h"
#include "NetSessionTypes.h"
#include "NetRoomRowWidget.generated.h"

class UCommonTextBlock;

/** One selectable room in the room browser. The selected look comes from its button style. */
UCLASS(Abstract)
class NETFRAMEWORK_API UNetRoomRowWidget : public UCommonButtonBase
{
	GENERATED_BODY()

public:
	void SetSessionInfo(const FNetSessionInfo& SessionInfo);

	int32 GetSessionResultId() const { return SessionResultId; }

	bool IsRoomFull() const { return bIsRoomFull; }

protected:
	virtual void NativeOnInitialized() override;

	UPROPERTY(BlueprintReadOnly, Category = "NetFramework|UI|RoomRow", meta = (BindWidget))
	TObjectPtr<UCommonTextBlock> RoomNameText;

	UPROPERTY(BlueprintReadOnly, Category = "NetFramework|UI|RoomRow", meta = (BindWidget))
	TObjectPtr<UCommonTextBlock> PlayersText;

	UPROPERTY(BlueprintReadOnly, Category = "NetFramework|UI|RoomRow", meta = (BindWidget))
	TObjectPtr<UCommonTextBlock> PingText;

private:
	int32 SessionResultId = INDEX_NONE;
	bool bIsRoomFull = false;
};
