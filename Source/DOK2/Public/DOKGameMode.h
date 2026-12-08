#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DOKGameMode.generated.h"

class UDOKAudioManagerComponent;

UCLASS()
class DOK2_API ADOKGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ADOKGameMode();

	UDOKAudioManagerComponent* GetAudio() const { return Audio; }

protected: 
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Audio")
	TObjectPtr<UDOKAudioManagerComponent> Audio;
	
};
