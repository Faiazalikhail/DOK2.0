// Fill out your copyright notice in the Description page of Project Settings.


#include "DOKAudioManagerComponent.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "GameFramework/GameModeBase.h"
#include "Engine/World.h"
#include "Engine/Engine.h"

UDOKAudioManagerComponent::UDOKAudioManagerComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	bWantsInitializeComponent = true;
}

void UDOKAudioManagerComponent::InitializeComponent()
{
	Super::InitializeComponent();
	LoadDefinitions();
}

UDOKAudioManagerComponent* UDOKAudioManagerComponent::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	const AGameModeBase* GameMode = World ? World->GetAuthGameMode() : nullptr;
	return GameMode ? GameMode->FindComponentByClass<UDOKAudioManagerComponent>() : nullptr;
}


void UDOKAudioManagerComponent::LoadDefinitions()
{
	const FString Path = FPaths::ProjectContentDir() / DefinitionsFile;

	FString Text;

	if (!FFileHelper::LoadFileToString(Text, *Path))
	{
		UE_LOG(LogTemp, Error, TEXT("Failed to load audio definitions from %s"), *Path);
		return;
	}

	TSharedPtr<FJsonObject> Root;

	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("Audio: %s is not valid JSON"), *Path);
		return;
	}

	for (const TPair<FString, TSharedPtr<FJsonValue>>& Entry : Root->Values)
	{
		const TSharedPtr<FJsonObject> Json = Entry.Value->AsObject();
		if (!Json.IsValid())
		{
			continue;
		}

		FDOKAudioDef Def;
		Def.Category = FName(Json->GetStringField(TEXT("Category")));
		Json->TryGetNumberField(TEXT("Volume"), Def.Volume);
		Json->TryGetNumberField(TEXT("PitchMin"), Def.PitchMin);
		Json->TryGetNumberField(TEXT("PitchMax"), Def.PitchMax);
		Json->TryGetBoolField(TEXT("Is3D"), Def.bIs3D);

		if (Def.bIs3D)
		{
			float MinDistance = 200.0f;
			float MaxDistance = 2000.0f;
			Json->TryGetNumberField(TEXT("MinDistance"), MinDistance);
			Json->TryGetNumberField(TEXT("MaxDistance"), MaxDistance);

			Def.Attenuation = NewObject<USoundAttenuation>(this);
			FSoundAttenuationSettings& Settings = Def.Attenuation->Attenuation;
			Settings.bAttenuate = true;
			Settings.bSpatialize = true;
			Settings.AttenuationShape = EAttenuationShape::Sphere;
			Settings.AttenuationShapeExtents = FVector(MinDistance, 0.0f, 0.0f);
			Settings.FalloffDistance = FMath::Max(MaxDistance - MinDistance, 1.0f);
		}

		const TArray<TSharedPtr<FJsonValue>>* Files;
		if (Json->TryGetArrayField(TEXT("Files"), Files))
		{
			for (const TSharedPtr<FJsonValue>& File : *Files)
			{
				const FString Name = File->AsString();
				const FString AssetPath = AudioFolder + Name + TEXT(".") + Name;

				if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, *AssetPath))
				{
					Def.Sounds.Add(Sound);
				}
				else
				{
					UE_LOG(LogTemp, Warning, TEXT("Audio: %s not found for %s"), *AssetPath, *Entry.Key);
				}
			}
		}
		UE_LOG(LogTemp, Log, TEXT("Audio: %s loaded with %d sounds"), *Entry.Key, Def.Sounds.Num());
		Definitions.Add(FName(Entry.Key), Def);
	}
}

const FDOKAudioDef* UDOKAudioManagerComponent::FindDef(FName Id) const
{
	const FDOKAudioDef* Def = Definitions.Find(Id);
	if (!Def || Def->Sounds.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("Audio: no sound called %s"), *Id.ToString());
		return nullptr;
	}
	return Def;
}

USoundBase* UDOKAudioManagerComponent::PickSound(const FDOKAudioDef& Def) const
{
	return Def.Sounds[FMath::RandRange(0, Def.Sounds.Num() - 1)];
}

float UDOKAudioManagerComponent::PickPitch(const FDOKAudioDef& Def) const
{
	return FMath::FRandRange(Def.PitchMin, Def.PitchMax);
}

float UDOKAudioManagerComponent::GetVolume(const FDOKAudioDef& Def, float VolumeScale) const
{
	const float* CategoryVolume = CategoryVolumes.Find(Def.Category);
	return Def.Volume * VolumeScale * (CategoryVolume ? *CategoryVolume : 1.0f);
}

UAudioComponent* UDOKAudioManagerComponent::Play(FName Id, float VolumeScale)
{
	const FDOKAudioDef* Def = FindDef(Id);
	if (!Def) return nullptr;

	return UGameplayStatics::SpawnSound2D(this, PickSound(*Def), GetVolume(*Def, VolumeScale), PickPitch(*Def));
}

UAudioComponent* UDOKAudioManagerComponent::PlayAtLocation(FName Id, FVector Location, float VolumeScale)
{
	const FDOKAudioDef* Def = FindDef(Id);
	if (!Def) return nullptr;

	return UGameplayStatics::SpawnSoundAtLocation(this, PickSound(*Def), Location, FRotator::ZeroRotator,
		GetVolume(*Def, VolumeScale), PickPitch(*Def), 0.0f, Def->Attenuation);
}

void UDOKAudioManagerComponent::PlayMusic(FName Id, float FadeTime)
{
	SwitchLoop(MusicComponent, CurrentMusic, Id, FadeTime);
}

void UDOKAudioManagerComponent::PlayAmbience(FName Id, float FadeTime)
{
	SwitchLoop(AmbienceComponent, CurrentAmbience, Id, FadeTime);
}

void UDOKAudioManagerComponent::SwitchLoop(TObjectPtr<UAudioComponent>& Slot, FName& CurrentId, FName NewId, float FadeTime)
{
	if (NewId == CurrentId) return;

	if (Slot)
	{
		Slot->FadeOut(FadeTime, 0.0f);
		Slot = nullptr;
	}

	CurrentId = NewId;
	if (NewId.IsNone()) return;

	const FDOKAudioDef* Def = FindDef(NewId);
	if (!Def) return;

	Slot = UGameplayStatics::CreateSound2D(this, PickSound(*Def), GetVolume(*Def, 1.0f));
	if (Slot)
	{
		Slot->FadeIn(FadeTime);
	}
}

void UDOKAudioManagerComponent::SetInCombat(const UObject* Source, bool bInCombat)
{
	const bool bWasInCombat = !CombatSources.IsEmpty();

	if (bInCombat)
	{
		CombatSources.Add(Source);
	}
	else
	{
		CombatSources.Remove(Source);
	}

	for (auto It = CombatSources.CreateIterator(); It; ++It)
	{
		if (!It->IsValid()) It.RemoveCurrent();
	}

	const bool bIsInCombat = !CombatSources.IsEmpty();
	if (bIsInCombat && !bWasInCombat)
	{
		MusicBeforeCombat = CurrentMusic;
		PlayMusic(CombatMusic, 0.5f);
	}
	else if (!bIsInCombat && bWasInCombat)
	{
		PlayMusic(MusicBeforeCombat, 3.0f);
	}
}

void UDOKAudioManagerComponent::SetCategoryVolume(FName Category, float Volume)
{
	CategoryVolumes.Add(Category, FMath::Clamp(Volume, 0.0f, 1.0f));

	RefreshLoopVolume(MusicComponent, CurrentMusic);
	RefreshLoopVolume(AmbienceComponent, CurrentAmbience);
}

void UDOKAudioManagerComponent::RefreshLoopVolume(UAudioComponent* Slot, FName Id) const
{
	const FDOKAudioDef* Def = Definitions.Find(Id);
	if (Slot && Def)
	{
		Slot->SetVolumeMultiplier(GetVolume(*Def, 1.0f));
	}
}
