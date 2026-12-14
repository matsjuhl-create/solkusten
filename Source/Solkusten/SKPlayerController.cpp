#include "SKPlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputCoreTypes.h"
#include "Camera/PlayerCameraManager.h"

ASKPlayerController::ASKPlayerController()
{
}

void ASKPlayerController::BeginPlay()
{
	Super::BeginPlay();
	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;
	AddContext();
	// Kameran får inte vända rakt upp eller ner
	if (PlayerCameraManager)
	{
		PlayerCameraManager->ViewPitchMin = -60.f;
		PlayerCameraManager->ViewPitchMax = 35.f;
	}
}

void ASKPlayerController::OnPossess(APawn* InPawn)
{
	BuildInput();  // knapparna måste finnas innan figuren/bilen kopplar in sig
	Super::OnPossess(InPawn);
	AddContext();
}

static UInputAction* MakeAction(UObject* Outer, const TCHAR* Name, EInputActionValueType Type)
{
	UInputAction* A = NewObject<UInputAction>(Outer, Name);
	A->ValueType = Type;
	return A;
}

void ASKPlayerController::BuildInput()
{
	if (Context) return;
	Context = NewObject<UInputMappingContext>(this, TEXT("IMC_Solkusten"));

	Move = MakeAction(this, TEXT("IA_Move"), EInputActionValueType::Axis2D);
	Look = MakeAction(this, TEXT("IA_Look"), EInputActionValueType::Axis2D);
	Jump = MakeAction(this, TEXT("IA_Jump"), EInputActionValueType::Boolean);
	Sprint = MakeAction(this, TEXT("IA_Sprint"), EInputActionValueType::Boolean);
	Walk = MakeAction(this, TEXT("IA_Walk"), EInputActionValueType::Boolean);
	Interact = MakeAction(this, TEXT("IA_Interact"), EInputActionValueType::Boolean);
	Rob = MakeAction(this, TEXT("IA_Rob"), EInputActionValueType::Boolean);
	Handbrake = MakeAction(this, TEXT("IA_Handbrake"), EInputActionValueType::Boolean);
	Horn = MakeAction(this, TEXT("IA_Horn"), EInputActionValueType::Boolean);
	Phone = MakeAction(this, TEXT("IA_Phone"), EInputActionValueType::Boolean);
	Fire = MakeAction(this, TEXT("IA_Fire"), EInputActionValueType::Boolean);
	Aim = MakeAction(this, TEXT("IA_Aim"), EInputActionValueType::Boolean);
	Weapon = MakeAction(this, TEXT("IA_Weapon"), EInputActionValueType::Boolean);
	CameraView = MakeAction(this, TEXT("IA_Camera"), EInputActionValueType::Boolean);
	Outfit = MakeAction(this, TEXT("IA_Outfit"), EInputActionValueType::Boolean);
	Grenade = MakeAction(this, TEXT("IA_Grenade"), EInputActionValueType::Boolean);
	Wheel = MakeAction(this, TEXT("IA_Wheel"), EInputActionValueType::Boolean);

	auto Swizzle = [this]() { UInputModifierSwizzleAxis* M = NewObject<UInputModifierSwizzleAxis>(this); M->Order = EInputAxisSwizzle::YXZ; return M; };
	auto Negate = [this](bool X, bool Y) { UInputModifierNegate* M = NewObject<UInputModifierNegate>(this); M->bX = X; M->bY = Y; M->bZ = false; return M; };

	// Gå/köra: W = fram, S = bak, D = höger, A = vänster
	Context->MapKey(Move, EKeys::W).Modifiers.Add(Swizzle());
	{
		FEnhancedActionKeyMapping& S = Context->MapKey(Move, EKeys::S);
		S.Modifiers.Add(Swizzle());
		S.Modifiers.Add(Negate(true, true));
	}
	Context->MapKey(Move, EKeys::D);
	Context->MapKey(Move, EKeys::A).Modifiers.Add(Negate(true, true));
	Context->MapKey(Move, EKeys::Up).Modifiers.Add(Swizzle());
	{
		FEnhancedActionKeyMapping& S = Context->MapKey(Move, EKeys::Down);
		S.Modifiers.Add(Swizzle());
		S.Modifiers.Add(Negate(true, true));
	}
	Context->MapKey(Move, EKeys::Right);
	Context->MapKey(Move, EKeys::Left).Modifiers.Add(Negate(true, true));
	Context->MapKey(Move, EKeys::Gamepad_Left2D);

	Context->MapKey(Look, EKeys::Mouse2D).Modifiers.Add(Negate(false, true));
	Context->MapKey(Look, EKeys::Gamepad_Right2D).Modifiers.Add(Negate(false, true));

	Context->MapKey(Jump, EKeys::SpaceBar);
	Context->MapKey(Jump, EKeys::Gamepad_FaceButton_Bottom);
	Context->MapKey(Handbrake, EKeys::SpaceBar);
	Context->MapKey(Handbrake, EKeys::Gamepad_FaceButton_Right);
	Context->MapKey(Sprint, EKeys::LeftShift);
	Context->MapKey(Sprint, EKeys::Gamepad_LeftThumbstick);
	Context->MapKey(Walk, EKeys::LeftAlt);
	Context->MapKey(Interact, EKeys::E);
	Context->MapKey(Interact, EKeys::F);
	Context->MapKey(Interact, EKeys::Gamepad_FaceButton_Top);
	Context->MapKey(Rob, EKeys::R);
	Context->MapKey(Rob, EKeys::Gamepad_FaceButton_Left);
	Context->MapKey(Horn, EKeys::H);
	Context->MapKey(Horn, EKeys::Gamepad_LeftShoulder);
	Context->MapKey(Phone, EKeys::J);
	Context->MapKey(Phone, EKeys::Gamepad_DPad_Up);
	Context->MapKey(Fire, EKeys::LeftMouseButton);
	Context->MapKey(Fire, EKeys::Gamepad_RightTrigger);
	Context->MapKey(Aim, EKeys::RightMouseButton);
	Context->MapKey(Aim, EKeys::Gamepad_LeftTrigger);
	Context->MapKey(Weapon, EKeys::Q);
	Context->MapKey(Weapon, EKeys::Gamepad_DPad_Left);
	Context->MapKey(CameraView, EKeys::V);
	Context->MapKey(CameraView, EKeys::Gamepad_Special_Left);
	Context->MapKey(Outfit, EKeys::K);
	Context->MapKey(Grenade, EKeys::G);
	Context->MapKey(Grenade, EKeys::Gamepad_RightShoulder);
	Context->MapKey(Wheel, EKeys::Tab);
	Context->MapKey(Wheel, EKeys::Gamepad_DPad_Right);
}

void ASKPlayerController::AddContext()
{
	BuildInput();
	if (UEnhancedInputLocalPlayerSubsystem* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		if (!Sub->HasMappingContext(Context))
		{
			Sub->AddMappingContext(Context, 0);
		}
	}
}
