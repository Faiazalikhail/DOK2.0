#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "DOKCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UInputMappingContext;
class UInputAction;
class UPoseableMeshComponent;
class USlingshotComponent;
class UTraversalComponent;
class UHealthComponent;
struct FInputActionValue;

UENUM(BlueprintType)
enum class EDOKItem : uint8
{
	Stone,
	Clay,
	Dressing
};


UCLASS()
class DOK2_API ADOKCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ADOKCharacter();

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, class AController* EventInstigator, AActor* DamageCauser) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category ="Health")
	TObjectPtr<UHealthComponent> HealthComponent;

	void RefillItem(EDOKItem Item);

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void NotifyControllerChanged() override;
	virtual void Landed(const FHitResult& Hit) override;

private:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly,Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY(EditDefaultsOnly, Category = "Movement")
	float WalkSpeed = 400.f;

	UPROPERTY(EditDefaultsOnly, Category = "Movement")
	float SprintSpeed = 700.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Slingshot", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UPoseableMeshComponent> SlingshotMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Slingshot", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USlingshotComponent> Slingshot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Traversal", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UTraversalComponent> Traversal;

	UPROPERTY(EditDefaultsOnly, Category = "Health")
	float RestartDelay = 3.0f;

	FTimerHandle RestartHandle;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> CrouchAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> PauseAction;

	UPROPERTY(EditDefaultsOnly, Category = "Movement")
	float CrouchSpeed = 225.f;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> AimAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> FireAction;

	UPROPERTY(EditDefaultsOnly, Category = "Movement")
	float AimWalkSpeed = 250.f;

	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	float NormalArmLength = 350.f;

	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	FVector NormalSocketOffset = FVector(0.f, 60.f, 70.f);

	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	float NormalFOV = 90.f;

	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	float AimArmLength = 75.f;

	// Measured from the spine pivot, not the capsule centre
	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	FVector AimSocketOffset = FVector(0.f, 45.f, 40.f);

	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	float AimFOV = 70.f;

	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	float CameraBlendSpeed = 10.f;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> SelectItemAction;

	UPROPERTY(EditDefaultsOnly, Category = "Items")
	int32 MaxItemCount = 6;

	UPROPERTY(EditDefaultsOnly, Category = "Items")
	float DressingHeal = 25.0f;

	// How many stones, clay balls and dressings the player carries, in EDOKItem order
	UPROPERTY(VisibleInstanceOnly, Category = "Items")
	TArray<int32> ItemCounts = { 6, 6, 2 };

	EDOKItem SelectedItem = EDOKItem::Stone;

	bool bWantsToSprint = false;

	// A footstep sound plays every time the player has moved this far on the ground
	UPROPERTY(EditDefaultsOnly, Category = "Audio")
	float FootstepStride = 170.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Audio")
	float CrouchFootstepVolume = 0.35f;

	float StepDistance = 0.0f;

	void UpdateFootsteps(float DeltaSeconds);
	void PlayFootstep(float VolumeScale);

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void JumpPressed();
	void ToggleCrouch();
	void PauseGame();
	void StartSprint();
	void StopSprint();

	void StartAim();
	void StopAim();
	void UpdateMoveSpeed();
	void UpdatePouch();
	void UpdateCamera(float DeltaSeconds);

	UFUNCTION()
	void HandleDied();

	void RestartLevel();

	void SelectItem(const FInputActionValue& Value);
	void UseItem();
	void ReleaseItem();
	void UpdateItemHUD();

	UFUNCTION()
	void HandleHealthChanged(float NewHealth, float MaxHealth);
};