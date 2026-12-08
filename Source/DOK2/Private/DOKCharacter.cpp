#include "DOKCharacter.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/HealthComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "GameFramework/PlayerController.h"
#include "Engine/LocalPlayer.h"
#include "SlingshotComponent.h"
#include "TraversalComponent.h"
#include "HUD/DOKGameHUD.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "DOKAudioManagerComponent.h"

ADOKCharacter::ADOKCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);

	// Turning the mouse left/right turns the whole body
	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	// Third person: a spring arm holds the camera behind and over the right
	// shoulder, follows the mouse, and pulls in when something is in the way
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(GetCapsuleComponent());
	CameraBoom->TargetArmLength = NormalArmLength;
	CameraBoom->SocketOffset = NormalSocketOffset;
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 12.f;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// Full body mesh, feet on the floor, facing the capsule's forward
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -96.f));
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));

	SlingshotMesh = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("SlingshotMesh"));
	SlingshotMesh->SetupAttachment(GetMesh(), TEXT("SlingshotSocket"));
	SlingshotMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Slingshot = CreateDefaultSubobject<USlingshotComponent>(TEXT("Slingshot"));

	Traversal = CreateDefaultSubobject<UTraversalComponent>(TEXT("Traversal"));

	HealthComponent = CreateDefaultSubobject<UHealthComponent>(TEXT("HealthComponent"));

	GetCharacterMovement()->NavAgentProps.bCanCrouch = true;
	GetCharacterMovement()->MaxWalkSpeedCrouched = CrouchSpeed;
}

void ADOKCharacter::BeginPlay()
{
	Super::BeginPlay();

	HealthComponent->OnDied.AddDynamic(this, &ADOKCharacter::HandleDied);
	HealthComponent->OnHealthChanged.AddDynamic(this, &ADOKCharacter::HandleHealthChanged);

	UpdateMoveSpeed();

	UE_LOG(LogTemp, Warning, TEXT("DOKCharacter spawned: %s"), *GetName());
}

void ADOKCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	if (APlayerController* PlayerController = Cast<APlayerController>(Controller))
	{
		// Limit looking up and down so the spine bend stays believable
		PlayerController->PlayerCameraManager->ViewPitchMin = -50.f;
		PlayerController->PlayerCameraManager->ViewPitchMax = 50.f;

		if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
			ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(DefaultMappingContext, 0);
		}
	}
}

void ADOKCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ADOKCharacter::Move);
		EnhancedInput->BindAction(LookAction, ETriggerEvent::Triggered, this, &ADOKCharacter::Look);

		EnhancedInput->BindAction(JumpAction, ETriggerEvent::Started, this, &ADOKCharacter::JumpPressed);
		EnhancedInput->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		EnhancedInput->BindAction(CrouchAction, ETriggerEvent::Started, this, &ADOKCharacter::ToggleCrouch);
		EnhancedInput->BindAction(PauseAction, ETriggerEvent::Started, this, &ADOKCharacter::PauseGame);

		EnhancedInput->BindAction(SprintAction, ETriggerEvent::Started, this, &ADOKCharacter::StartSprint);
		EnhancedInput->BindAction(SprintAction, ETriggerEvent::Completed, this, &ADOKCharacter::StopSprint);

		EnhancedInput->BindAction(AimAction, ETriggerEvent::Started, this, &ADOKCharacter::StartAim);
		EnhancedInput->BindAction(AimAction, ETriggerEvent::Completed, this, &ADOKCharacter::StopAim);

		EnhancedInput->BindAction(FireAction, ETriggerEvent::Started, this, &ADOKCharacter::UseItem);
		EnhancedInput->BindAction(FireAction, ETriggerEvent::Completed, this, &ADOKCharacter::ReleaseItem);
		EnhancedInput->BindAction(SelectItemAction, ETriggerEvent::Triggered, this, &ADOKCharacter::SelectItem);
	}
}

void ADOKCharacter::Move(const FInputActionValue& Value)
{
	if (Traversal->IsTraversing()) return;

	const FVector2D Input = Value.Get<FVector2D>();

	AddMovementInput(GetActorForwardVector(), Input.Y);
	AddMovementInput(GetActorRightVector(), Input.X);
}

void ADOKCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D Input = Value.Get<FVector2D>();

	AddControllerYawInput(Input.X);
	AddControllerPitchInput(Input.Y);
}

// Jump first tries to vault or mantle whatever is in front, and only jumps if nothing is in the way
void ADOKCharacter::JumpPressed()
{
	if (Traversal->IsTraversing()) return;

	if (bIsCrouched)
	{
		UnCrouch();
		return;
	}

	if (Traversal->TryTraverse())
	{
		if (Slingshot->IsRaised())
		{
			StopAim();
		}
		return;
	}

	// A wall in front with no top in reach can't be climbed, so the press is ignored instead of jumping into it
	if (Traversal->IsWallAhead()) return;

	Jump();
}

void ADOKCharacter::ToggleCrouch()
{
	if (Traversal->IsTraversing()) return;

	if (bIsCrouched)
	{
		UnCrouch();
	}
	else
	{
		Crouch();
	}
}

void ADOKCharacter::PauseGame()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	ADOKGameHUD* HUD = PC ? PC->GetHUD<ADOKGameHUD>() : nullptr;
	if (HUD)
	{
		HUD->ShowPauseMenu();
	}
}

void ADOKCharacter::StartSprint()
{
	bWantsToSprint = true;
	UpdateMoveSpeed();
}

void ADOKCharacter::StopSprint()
{
	bWantsToSprint = false;
	UpdateMoveSpeed();
}

void ADOKCharacter::StartAim()
{
	Slingshot->Raise();
	UpdateMoveSpeed();
}

void ADOKCharacter::StopAim()
{
	Slingshot->Lower();
	UpdateMoveSpeed();
}

void ADOKCharacter::UpdateMoveSpeed()
{
	float NewSpeed = WalkSpeed;
	if (Slingshot->IsRaised()) 
	{
		NewSpeed = AimWalkSpeed;
	}
	else if (bWantsToSprint) 
	{
		NewSpeed = SprintSpeed;
	}

	GetCharacterMovement()->MaxWalkSpeed = NewSpeed;
}

void ADOKCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdatePouch();
	UpdateCamera(DeltaSeconds);
	UpdateFootsteps(DeltaSeconds);
}

void ADOKCharacter::UpdateFootsteps(float DeltaSeconds)
{
	if (!GetCharacterMovement()->IsMovingOnGround())
	{
		StepDistance = 0.0f;
		return;
	}

	StepDistance += GetVelocity().Size2D() * DeltaSeconds;
	if (StepDistance >= FootstepStride)
	{
		StepDistance = 0.0f;
		PlayFootstep(bIsCrouched ? CrouchFootstepVolume : 1.0f);
	}
}

void ADOKCharacter::PlayFootstep(float VolumeScale)
{
	if (UDOKAudioManagerComponent* Audio = UDOKAudioManagerComponent::Get(this))
	{
		const FVector Feet = GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		Audio->PlayAtLocation(TEXT("Footstep"), Feet, VolumeScale);
	}
}

void ADOKCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	PlayFootstep(1.5f);
}

// Update the slingshot pouch position based on the character's hand position and the band also streches with the draw progress

void ADOKCharacter::UpdatePouch() 
{
	if (Slingshot->IsRaised()) 
	{
		const FVector Pinch = GetMesh()->GetSocketLocation(TEXT("PouchSocket"));
		SlingshotMesh->SetBoneLocationByName(TEXT("Pouch"), Pinch, EBoneSpaces::WorldSpace);
	}
	else
	{
		SlingshotMesh->ResetBoneTransformByName(TEXT("Pouch"));
	}
}

// Aiming: the camera turns around the same spine joint the AnimBP bends, so body and view move together
void ADOKCharacter::UpdateCamera(float DeltaSeconds)
{
	const bool bAiming = Slingshot->IsRaised();

	// Where spine_03 is, seen from the capsule (the spring arm's parent)
	const FVector SpinePivot = GetCapsuleComponent()->GetComponentTransform().InverseTransformPosition(
		GetMesh()->GetBoneLocation(TEXT("spine_03")));

	const FVector TargetPivot = bAiming ? SpinePivot : FVector::ZeroVector;
	const float TargetLength = bAiming ? AimArmLength : NormalArmLength;
	const FVector TargetOffset = bAiming ? AimSocketOffset : NormalSocketOffset;
	const float TargetFOV = bAiming ? AimFOV : NormalFOV;

	CameraBoom->SetRelativeLocation(FMath::VInterpTo(CameraBoom->GetRelativeLocation(), TargetPivot, DeltaSeconds, CameraBlendSpeed));
	CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, TargetLength, DeltaSeconds, CameraBlendSpeed);
	CameraBoom->SocketOffset = FMath::VInterpTo(CameraBoom->SocketOffset, TargetOffset, DeltaSeconds, CameraBlendSpeed);
	FollowCamera->SetFieldOfView(FMath::FInterpTo(FollowCamera->FieldOfView, TargetFOV, DeltaSeconds, CameraBlendSpeed));

	// Lag makes the camera trail the body; while aiming it must be locked to it
	CameraBoom->bEnableCameraLag = !bAiming;
}

float ADOKCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float Applied = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);

	if (HealthComponent->IsDead()) return Applied;

	HealthComponent->ApplyHealthChange(-Applied);

	if (!HealthComponent->IsDead())
	{
		if (UDOKAudioManagerComponent* Audio = UDOKAudioManagerComponent::Get(this))
		{
			Audio->Play(TEXT("PlayerHurt"));
		}
	}

	APlayerController* PC = Cast<APlayerController>(GetController());
	if (ADOKGameHUD* HUD = PC ? PC->GetHUD<ADOKGameHUD>() : nullptr)
	{
		HUD->ShowDamage();
	}

	return Applied;
}

void ADOKCharacter::HandleDied()
{
	DisableInput(Cast<APlayerController>(GetController()));
	GetCharacterMovement()->DisableMovement();

	GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	GetMesh()->SetSimulatePhysics(true);

	if (UDOKAudioManagerComponent* Audio = UDOKAudioManagerComponent::Get(this))
	{
		Audio->Play(TEXT("PlayerDeath"));
		Audio->PlayMusic(NAME_None);
	}

	GetWorldTimerManager().SetTimer(RestartHandle, this, &ADOKCharacter::RestartLevel, RestartDelay, false);
}

void ADOKCharacter::RestartLevel()
{
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
}

void ADOKCharacter::SelectItem(const FInputActionValue& Value)
{
	// Can't swap what is in the pouch while drawing
	if (Slingshot->GetDrawProgress() > 0.0f) return;

	// Mouse wheel steps through stone, clay and dressing
	const int32 Step = Value.Get<float>() > 0.0f ? 1 : ItemCounts.Num() - 1;
	SelectedItem = static_cast<EDOKItem>((static_cast<int32>(SelectedItem) + Step) % ItemCounts.Num());
	UpdateItemHUD();
}

void ADOKCharacter::UseItem()
{
	const int32 Index = static_cast<int32>(SelectedItem);
	if (ItemCounts[Index] <= 0) return;

	if (SelectedItem == EDOKItem::Dressing)
	{
		if (HealthComponent->GetPercent() >= 1.0f) return;

		HealthComponent->ApplyHealthChange(DressingHeal);
		ItemCounts[Index]--;

		if (UDOKAudioManagerComponent* Audio = UDOKAudioManagerComponent::Get(this))
		{
			Audio->Play(TEXT("Heal"));
		}

		UpdateItemHUD();
		return;
	}

	Slingshot->StartDraw();
}

void ADOKCharacter::ReleaseItem()
{
	const ESlingshotState State = Slingshot->GetState();
	if (State != ESlingshotState::Drawing && State != ESlingshotState::FullDraw) return;

	Slingshot->Release();
	ItemCounts[static_cast<int32>(SelectedItem)]--;
	UpdateItemHUD();
}

void ADOKCharacter::RefillItem(EDOKItem Item)
{
	if (ItemCounts[static_cast<int32>(Item)] < MaxItemCount)
	{
		if (UDOKAudioManagerComponent* Audio = UDOKAudioManagerComponent::Get(this))
		{
			Audio->Play(TEXT("Pickup"));
		}
	}

	ItemCounts[static_cast<int32>(Item)] = MaxItemCount;
	UpdateItemHUD();
}

void ADOKCharacter::UpdateItemHUD()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	ADOKGameHUD* HUD = PC ? PC->GetHUD<ADOKGameHUD>() : nullptr;

	if (HUD && HUD->GetGameHUDWidget())
	{
		const int32 Index = static_cast<int32>(SelectedItem);
		HUD->GetGameHUDWidget()->UpdateItem(Index, static_cast<float>(ItemCounts[Index]) / MaxItemCount);
	}
}

void ADOKCharacter::HandleHealthChanged(float NewHealth, float MaxHealth)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	ADOKGameHUD* HUD = PC ? PC->GetHUD<ADOKGameHUD>() : nullptr;

	if (HUD && HUD->GetGameHUDWidget())
	{
		HUD->GetGameHUDWidget()->UpdateHealthBar(MaxHealth > 0.0f ? NewHealth / MaxHealth : 0.0f);
	}
}

