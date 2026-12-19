#include "../SkyDreamerCharacter.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkyDreamerCharacterSpeedTest, "SkyDreamer.Character.WalkAndRunSpeed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSkyDreamerCharacterSpeedTest::RunTest(const FString& Parameters)
{
	UClass* CharacterClass = LoadClass<ASkyDreamerCharacter>(nullptr,
		TEXT("/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter.BP_ThirdPersonCharacter_C"));
	if (!TestNotNull(TEXT("character blueprint"), CharacterClass))
	{
		return false;
	}

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	ASkyDreamerCharacter* Character = World->SpawnActor<ASkyDreamerCharacter>(CharacterClass);
	if (TestNotNull(TEXT("character"), Character))
	{
		Character->DispatchBeginPlay();
		const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
		TestEqual(TEXT("starts at walking speed"), Movement->MaxWalkSpeed, 180.f);
		Character->DoRunStart();
		TestEqual(TEXT("runs while held"), Movement->MaxWalkSpeed, 450.f);
		Character->DoRunEnd();
		TestEqual(TEXT("walks after release"), Movement->MaxWalkSpeed, 180.f);
	}
	World->DestroyWorld(false);
	return true;
}

#endif
