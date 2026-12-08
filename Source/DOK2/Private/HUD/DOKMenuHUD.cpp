// Fill out your copyright notice in the Description page of Project Settings.


#include "HUD/DOKMenuHUD.h"
#include "DOKAudioManagerComponent.h"

void ADOKMenuHUD::BeginPlay()
{
	Super::BeginPlay();

	if (UDOKAudioManagerComponent* Audio = UDOKAudioManagerComponent::Get(this))
	{
		Audio->PlayMusic(TEXT("MusicMenu"));
	}

	SpawnMainMenuWidget();
}

void ADOKMenuHUD::SpawnMainMenuWidget()
{
	if (!MainMenuWidgetClass) return;

	APlayerController* PC = GetOwningPlayerController();
	if (!PC) return;

	MainMenuWidgetContainer = CreateWidget<UDOKMainMenuWidget>(PC, MainMenuWidgetClass);
	if (!MainMenuWidgetContainer) return;

	MainMenuWidgetContainer->AddToViewport();

	PC->SetInputMode(FInputModeUIOnly());
	PC->SetShowMouseCursor(true);
}
