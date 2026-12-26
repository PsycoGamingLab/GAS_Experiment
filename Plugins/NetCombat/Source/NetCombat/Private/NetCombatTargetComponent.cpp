#include "NetCombatTargetComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "NetProjectileLauncherComponent.h"
#include "TimerManager.h"

UNetCombatTargetComponent::UNetCombatTargetComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	// Sample after movement
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UNetCombatTargetComponent::BeginPlay()
{
	Super::BeginPlay();

	// Only a server with remote players has something to rewind
	const ENetMode NetMode = GetNetMode();
	SetComponentTickEnabled(GetOwner()->HasAuthority() && NetMode != NM_Standalone);
}

void UNetCombatTargetComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ExpiryTimer);
	}
	Super::EndPlay(EndPlayReason);
}

void UNetCombatTargetComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const float Now = static_cast<float>(GetWorld()->GetTimeSeconds());
	History.Add({ Now, GetOwner()->GetActorLocation() });

	// Keep one sample older than the window, to interpolate at its edge
	while (History.Num() > 2 && History[1].Time < Now - HistorySeconds)
	{
		History.RemoveAt(0, 1, EAllowShrinking::No);
	}
}

void UNetCombatTargetComponent::GetRewoundCylinder(float RewindSeconds, FVector& OutCenter, float& OutRadius, float& OutHalfHeight) const
{
	GetOwner()->GetSimpleCollisionCylinder(OutRadius, OutHalfHeight);
	OutCenter = GetOwner()->GetActorLocation();
	if (RewindSeconds <= 0.f || History.IsEmpty())
	{
		return;
	}

	const float WantedTime = static_cast<float>(GetWorld()->GetTimeSeconds()) - FMath::Min(RewindSeconds, HistorySeconds);
	OutCenter = History[0].Center;
	for (int32 Index = History.Num() - 1; Index >= 0; --Index)
	{
		if (History[Index].Time <= WantedTime)
		{
			const FPositionSample& Older = History[Index];
			const FPositionSample& Newer = History[FMath::Min(Index + 1, History.Num() - 1)];
			const float Span = Newer.Time - Older.Time;
			OutCenter = Span > 0.f ? FMath::Lerp(Older.Center, Newer.Center, (WantedTime - Older.Time) / Span) : Older.Center;
			return;
		}
	}
}

void UNetCombatTargetComponent::AddPredictedDamage(const UNetProjectileLauncherComponent* Launcher, uint16 ShotId, float Damage, float TimeoutSeconds)
{
	PredictedHits.Add({ Launcher, ShotId, Damage, static_cast<float>(GetWorld()->GetTimeSeconds()) + TimeoutSeconds });
	ScheduleExpiry();
	OnNetCombatTarget_PredictedDamageChanged.Broadcast();
}

void UNetCombatTargetComponent::CancelPredictedDamage(const UNetProjectileLauncherComponent* Launcher, uint16 ShotId)
{
	const int32 Removed = PredictedHits.RemoveAll([Launcher, ShotId](const FPredictedHit& Hit)
	{
		return Hit.Launcher.Get() == Launcher && Hit.ShotId == ShotId;
	});
	if (Removed > 0)
	{
		OnNetCombatTarget_PredictedDamageChanged.Broadcast();
	}
}

void UNetCombatTargetComponent::ConfirmDamage(float ConfirmedDamage)
{
	// Oldest first. No broadcast: the caller is already refreshing with the new health
	while (ConfirmedDamage > 0.f && !PredictedHits.IsEmpty())
	{
		const float Consumed = FMath::Min(ConfirmedDamage, PredictedHits[0].Damage);
		PredictedHits[0].Damage -= Consumed;
		ConfirmedDamage -= Consumed;
		if (PredictedHits[0].Damage <= 0.f)
		{
			PredictedHits.RemoveAt(0);
		}
	}
}

float UNetCombatTargetComponent::GetPredictedDamage() const
{
	float Total = 0.f;
	for (const FPredictedHit& Hit : PredictedHits)
	{
		Total += Hit.Damage;
	}
	return Total;
}

void UNetCombatTargetComponent::ScheduleExpiry()
{
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	Timers.ClearTimer(ExpiryTimer);
	if (PredictedHits.IsEmpty())
	{
		return;
	}

	float NextExpireTime = PredictedHits[0].ExpireTime;
	for (const FPredictedHit& Hit : PredictedHits)
	{
		NextExpireTime = FMath::Min(NextExpireTime, Hit.ExpireTime);
	}
	Timers.SetTimer(ExpiryTimer, this, &UNetCombatTargetComponent::ExpirePredictions, FMath::Max(NextExpireTime - static_cast<float>(GetWorld()->GetTimeSeconds()), 0.01f), false);
}

void UNetCombatTargetComponent::ExpirePredictions()
{
	const float Now = static_cast<float>(GetWorld()->GetTimeSeconds());
	const int32 Removed = PredictedHits.RemoveAll([Now](const FPredictedHit& Hit) { return Hit.ExpireTime <= Now + KINDA_SMALL_NUMBER; });
	ScheduleExpiry();
	if (Removed > 0)
	{
		OnNetCombatTarget_PredictedDamageChanged.Broadcast();
	}
}
