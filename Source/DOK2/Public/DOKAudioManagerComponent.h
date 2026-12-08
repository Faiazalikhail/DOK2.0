// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DOKAudioManagerComponent.generated.h"


class USoundBase;
class USoundAttenuation;
class UAudioComponent;

USTRUCT()
struct FDOKAudioDef
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> Sounds;

	UPROPERTY()
	TObjectPtr<USoundAttenuation> Attenuation;

	FName Category;
	float Volume = 1.0f;
	float PitchMin = 1.0f;
	float PitchMax = 1.0f;
	bool bIs3D = false;
};

UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class DOK2_API UDOKAudioManagerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDOKAudioManagerComponent();

	static UDOKAudioManagerComponent* Get(const UObject* WorldContext);

	UFUNCTION(BlueprintCallable, Category = "Audio")
	UAudioComponent* Play(FName Id, float VolumeScale = 1.0f);

	UFUNCTION(BlueprintCallable, Category = "Audio")
	UAudioComponent* PlayAtLocation(FName Id, FVector Location, float VolumeScale = 1.0f);

	UFUNCTION(BlueprintCallable, Category = "Audio")
	void PlayMusic(FName Id, float FadeTime = 1.5f);

	UFUNCTION(BlueprintCallable, Category = "Audio")
	void PlayAmbience(FName Id, float FadeTime = 2.0f);

	void SetInCombat(const UObject* Source, bool bInCombat);

	UFUNCTION(BlueprintCallable, Category = "Audio")
	void SetCategoryVolume(FName Category, float Volume);

protected:
	virtual void InitializeComponent() override;

private:
	void LoadDefinitions();
	const FDOKAudioDef* FindDef(FName Id) const;
	USoundBase* PickSound(const FDOKAudioDef& Def) const;
	float PickPitch(const FDOKAudioDef& Def) const;
	float GetVolume(const FDOKAudioDef& Def, float VolumeScale) const;
	void SwitchLoop(TObjectPtr<UAudioComponent>& Slot, FName& CurrentId, FName NewId, float FadeTime);
	void RefreshLoopVolume(UAudioComponent* Slot, FName Id) const;

	UPROPERTY(EditDefaultsOnly, Category = "Audio")
	FString DefinitionsFile = TEXT("Data/AudioDefinitions.json");

	UPROPERTY(EditDefaultsOnly, Category = "Audio")
	FString AudioFolder = TEXT("/Game/Audio/");

	UPROPERTY(EditDefaultsOnly, Category = "Audio")
	FName CombatMusic = TEXT("MusicCombat");

	UPROPERTY()
	TMap<FName, FDOKAudioDef> Definitions;

	TMap<FName, float> CategoryVolumes;

	UPROPERTY()
	TObjectPtr<UAudioComponent> MusicComponent;

	UPROPERTY()
	TObjectPtr<UAudioComponent> AmbienceComponent;

	FName CurrentMusic;
	FName CurrentAmbience;
	FName MusicBeforeCombat;

	TSet<TWeakObjectPtr<const UObject>> CombatSources;
};
