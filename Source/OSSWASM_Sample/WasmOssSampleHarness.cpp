#include "WasmOssSampleHarness.h"

#include "Engine/Engine.h"
#include "Engine/Console.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "WasmOssAchievements.h"
#include "WasmOssHttp.h"
#include "WasmOssSettings.h"
#include "WasmOssSubsystem.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

DEFINE_LOG_CATEGORY_STATIC(LogWasmOssSample, Log, All);

// A console variable, not only a command-line switch: Play In Editor does not see "Additional Launch Parameters".
static TAutoConsoleVariable<bool> CVarSampleKeys(TEXT("wasmoss.SampleKeys"), true,
	TEXT("The sample's C++ test keys. Turn off when you use your own Blueprint keys."));

namespace
{
	const TCHAR* const SampleBoard = TEXT("sample");
	const TCHAR* const SampleSlot = TEXT("slot1");

	/** Prints to the log and on screen. Never pass tokens or secrets in here. */
	void Say(const FString& Message, const FColor Color = FColor::Cyan, float Seconds = 12.f)
	{
		UE_LOG(LogWasmOssSample, Log, TEXT("%s"), *Message);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(INDEX_NONE, Seconds, Color, Message);
		}
	}

	void SayOk(const FString& Message) { Say(Message, FColor::Green); }

	void SayError(const FString& Message)
	{
		UE_LOG(LogWasmOssSample, Warning, TEXT("%s"), *Message);
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(INDEX_NONE, 15.f, FColor::Red, Message);
		}
	}
}

/** Slate pre-processor: sees every key press before the game and never swallows it. */
class FWasmOssSampleKeys : public IInputProcessor
{
public:
	explicit FWasmOssSampleKeys(UWasmOssSampleHarness* InOwner) : Owner(InOwner) {}

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}

	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		if (!InKeyEvent.IsRepeat() && !InKeyEvent.IsControlDown() && !InKeyEvent.IsAltDown() && !InKeyEvent.IsCommandDown())
		{
			if (UWasmOssSampleHarness* Harness = Owner.Get())
			{
				// While the code box is open every key belongs to it; Escape closes it.
				if (Harness->IsCodeBoxOpen())
				{
					if (InKeyEvent.GetKey() == EKeys::Escape)
					{
						Harness->CloseCodeBox();
						return true;
					}
				}
				else
				{
					Harness->HandleKey(InKeyEvent.GetKey());
				}
			}
		}
		return false;
	}

	virtual const TCHAR* GetDebugName() const override { return TEXT("WasmOssSampleKeys"); }

private:
	TWeakObjectPtr<UWasmOssSampleHarness> Owner;
};

bool UWasmOssSampleHarness::ShouldCreateSubsystem(UObject* Outer) const
{
	return !IsRunningDedicatedServer() && !IsRunningCommandlet() && !FParse::Param(FCommandLine::Get(), TEXT("WasmOssSampleOff"));
}

void UWasmOssSampleHarness::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UWasmOssSubsystem>();

	if (!FSlateApplication::IsInitialized())
	{
		return;
	}
	KeyListener = MakeShared<FWasmOssSampleKeys>(this);
	FSlateApplication::Get().RegisterInputPreProcessor(KeyListener);

	// Show the key list a moment after start, when the first map is up.
	HelpTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
	{
		ShowHelp();
		return false;
	}), 3.0f);
}

void UWasmOssSampleHarness::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(HelpTicker);
	CloseCodeBox();
	if (KeyListener.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(KeyListener);
	}
	KeyListener.Reset();
	Super::Deinitialize();
}

UWasmOssSubsystem* UWasmOssSampleHarness::Oss() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UWasmOssSubsystem>() : nullptr;
}

APlayerController* UWasmOssSampleHarness::FirstPC() const
{
	UGameInstance* GameInstance = GetGameInstance();
	UWorld* World = GameInstance ? GameInstance->GetWorld() : nullptr;
	return World ? World->GetFirstPlayerController() : nullptr;
}

bool UWasmOssSampleHarness::CanReceiveKeys() const
{
	UGameInstance* GameInstance = GetGameInstance();
	UWorld* World = GameInstance ? GameInstance->GetWorld() : nullptr;
	if (!CVarSampleKeys.GetValueOnGameThread() || !World || !World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	UGameViewportClient* Viewport = World->GetGameViewport();
	if (Viewport && Viewport->ViewportConsole && Viewport->ViewportConsole->ConsoleActive())
	{
		return false; // typing a console command
	}
#if WITH_EDITOR
	// In the editor Slate sees every window: only react while the game viewport has focus.
	if (GIsEditor && (!Viewport || !Viewport->Viewport || !Viewport->Viewport->HasFocus()))
	{
		return false;
	}
#endif
	return true;
}

bool UWasmOssSampleHarness::HandleKey(const FKey& Key)
{
	static const FKey Digits[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	static const FKey Pad[] = { EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine };

	int32 Number = 0;
	for (int32 Index = 0; Index < 9; ++Index)
	{
		if (Key == Digits[Index] || Key == Pad[Index])
		{
			Number = Index + 1;
			break;
		}
	}
	const bool bCodeKey = Key == EKeys::V;
	if (Number == 0 && !bCodeKey && Key != EKeys::H && Key != EKeys::C)
	{
		return false;
	}
	if (!CanReceiveKeys())
	{
		return false;
	}
	if (!Oss())
	{
		SayError(TEXT("OSS WASM plugin subsystem not found: is the plugin enabled?"));
		return true;
	}

	if (bCodeKey)
	{
		OpenCodeBox();
		return true;
	}
	if (Key == EKeys::C)
	{
		DoCreateGame();
		return true;
	}

	switch (Number)
	{
	case 1: DoLogin(); break;
	case 2: DoServerList(); break;
	case 3: DoJoinFirst(); break;
	case 4: DoDirectConnect(); break;
	case 5: DoSubmitScore(); break;
	case 6: DoShowLeaderboard(); break;
	case 7: DoCloudSave(); break;
	case 8: DoAchievements(); break;
	case 9: DoStatus(); break;
	default: ShowHelp(); break;
	}
	return true;
}

void UWasmOssSampleHarness::ShowHelp()
{
	if (!CVarSampleKeys.GetValueOnGameThread() || !Oss())
	{
		return;
	}
	Say(TEXT("OSS WASM sample keys (H = this list):"), FColor::Yellow, 30.f);
	Say(TEXT("  1 login as guest      2 server list       3 join first server"), FColor::White, 30.f);
	Say(TEXT("  4 direct connect (127.0.0.1:7777, no ticket)"), FColor::White, 30.f);
	Say(TEXT("  5 submit random score to 'sample'    6 top 10 of 'sample'"), FColor::White, 30.f);
	Say(TEXT("  7 cloud save 'slot1' + read back     8 achievements      9 status + backend ping"), FColor::White, 30.f);
	Say(TEXT("  C create a game and get a code       V join by invite code"), FColor::White, 30.f);
}

bool UWasmOssSampleHarness::RequireLogin(UWasmOssSubsystem* Subsystem) const
{
	if (Subsystem->IsLoggedIn())
	{
		return true;
	}
	SayError(TEXT("Not logged in. Press 1 first."));
	return false;
}

// ---- 1 ---------------------------------------------------------------------------------------------------------------

void UWasmOssSampleHarness::DoLogin()
{
	UWasmOssSubsystem* Subsystem = Oss();
	Say(TEXT("[1] Logging in as guest to ") + Subsystem->GetBackendUrl() + TEXT(" ..."));
	TWeakObjectPtr<UWasmOssSampleHarness> Weak(this);
	Subsystem->LoginAsGuest(FString(), [Weak](bool bOk, const FWasmOssPlayer& Player, const FString& Error)
	{
		if (!bOk)
		{
			SayError(TEXT("[1] Login failed: ") + Error);
			return;
		}
		SayOk(FString::Printf(TEXT("[1] Logged in as '%s' (player id %s)"), *Player.DisplayName, *Player.Id));

		// Best effort: the plugin keeps the install credential in a save slot named WasmOssInstall_<GameId>_<hash>.
		const FString GameId = GetDefault<UWasmOssSettings>()->GetEffectiveGameId();
		TArray<FString> Found;
		IFileManager::Get().FindFiles(Found, *(FPaths::ProjectSavedDir() / TEXT("SaveGames") / TEXT("WasmOssInstall_") + GameId + TEXT("_*.sav")), true, false);
		Say(Found.Num() > 0 ? TEXT("[1] Install credential kept on this device: yes (renews the login without asking)")
			: TEXT("[1] Install credential kept on this device: not found (the web build keeps it in browser storage, which this check cannot see)"));
	});
}

// ---- 2 ---------------------------------------------------------------------------------------------------------------

void UWasmOssSampleHarness::DoServerList()
{
	UWasmOssSubsystem* Subsystem = Oss();
	Say(TEXT("[2] Fetching the server list ..."));
	TWeakObjectPtr<UWasmOssSampleHarness> Weak(this);
	Subsystem->GetServerList(FString(), true, [Weak](bool bOk, const TArray<FWasmOssServerInfo>& Servers, const FString& Error)
	{
		if (!bOk)
		{
			SayError(TEXT("[2] Server list failed: ") + Error);
			return;
		}
		if (UWasmOssSampleHarness* Self = Weak.Get())
		{
			Self->LastServers = Servers;
		}
		if (Servers.Num() == 0)
		{
			Say(TEXT("[2] 0 servers (start one with scripts/run-server.ps1; its Game Version must match this client)"), FColor::Yellow);
			return;
		}
		SayOk(FString::Printf(TEXT("[2] %d server(s):"), Servers.Num()));
		for (int32 Index = 0; Index < Servers.Num(); ++Index)
		{
			const FWasmOssServerInfo& S = Servers[Index];
			Say(FString::Printf(TEXT("  [%d] %s | %d/%d players | map %s | %s | %s | id %s"), Index, *S.Name, S.Players, S.MaxPlayers, *S.Map, *S.ConnectUrl, *S.State, *S.Id), FColor::White, 20.f);
		}
	});
}

// ---- 3 ---------------------------------------------------------------------------------------------------------------

void UWasmOssSampleHarness::DoJoinFirst()
{
	UWasmOssSubsystem* Subsystem = Oss();
	if (!RequireLogin(Subsystem))
	{
		return;
	}
	if (LastServers.Num() > 0)
	{
		const FWasmOssServerInfo* Pick = LastServers.FindByPredicate([](const FWasmOssServerInfo& S) { return !S.IsFull(); });
		JoinServer(Pick ? *Pick : LastServers[0]);
		return;
	}
	Say(TEXT("[3] No list yet, fetching it first ..."));
	TWeakObjectPtr<UWasmOssSampleHarness> Weak(this);
	Subsystem->GetServerList(FString(), true, [Weak](bool bOk, const TArray<FWasmOssServerInfo>& Servers, const FString& Error)
	{
		UWasmOssSampleHarness* Self = Weak.Get();
		if (!bOk || !Self)
		{
			SayError(TEXT("[3] Server list failed: ") + Error);
			return;
		}
		Self->LastServers = Servers;
		if (Servers.Num() == 0)
		{
			SayError(TEXT("[3] No servers to join. Start one with scripts/run-server.ps1."));
			return;
		}
		const FWasmOssServerInfo* Pick = Servers.FindByPredicate([](const FWasmOssServerInfo& S) { return !S.IsFull(); });
		Self->JoinServer(Pick ? *Pick : Servers[0]);
	});
}

void UWasmOssSampleHarness::JoinServer(const FWasmOssServerInfo& Server)
{
	UWasmOssSubsystem* Subsystem = Oss();
	if (!Subsystem)
	{
		return;
	}
	Say(FString::Printf(TEXT("[3] Requesting a join ticket for '%s' (%s) ..."), *Server.Name, *Server.ConnectUrl));
	TWeakObjectPtr<UWasmOssSampleHarness> Weak(this);
	const FString Name = Server.Name;
	Subsystem->RequestJoinTicket(Server.Id, [Weak, Name](bool bOk, const FString& Address, const FString& Ticket, const FString& Error)
	{
		UWasmOssSampleHarness* Self = Weak.Get();
		UWasmOssSubsystem* S = Self ? Self->Oss() : nullptr;
		if (!bOk || !S)
		{
			SayError(TEXT("[3] Join failed: ") + Error);
			return;
		}
		if (!S->TravelToServer(Self->FirstPC(), Address, Ticket))
		{
			SayError(TEXT("[3] Join failed: no player controller"));
			return;
		}
		Self->LastJoinedName = Name;
		SayOk(FString::Printf(TEXT("[3] Ticket received, travelling to %s (%s) ..."), *Name, *Address));
		if (!S->GetInviteCode().IsEmpty())
		{
			Say(TEXT("[3] Invite code: ") + S->GetInviteCode(), FColor::Yellow, 30.f);
		}
	});
}

// ---- C / V: invite codes -------------------------------------------------------------------------------------------

void UWasmOssSampleHarness::OpenCodeBox()
{
	if (!RequireLogin(Oss()))
	{
		return;
	}
	UWorld* World = GetGameInstance()->GetWorld();
	UGameViewportClient* Viewport = World ? World->GetGameViewport() : nullptr;
	if (!Viewport || CodeBox.IsValid())
	{
		return;
	}

	TWeakObjectPtr<UWasmOssSampleHarness> Weak(this);
	SAssignNew(CodeBox, SBox)
	.HAlign(HAlign_Center)
	.VAlign(VAlign_Center)
	[
		SNew(SBorder)
		.Padding(20.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
			[
				SNew(STextBlock).Text(FText::FromString(TEXT("Invite code (Ctrl+V to paste, Enter to join)")))
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox).MinDesiredWidth(260.f)
				[
					SAssignNew(CodeInput, SEditableTextBox)
					.HintText(FText::FromString(TEXT("ABC123")))
					.OnTextCommitted_Lambda([Weak](const FText& Text, ETextCommit::Type Commit)
					{
						UWasmOssSampleHarness* Self = Weak.Get();
						if (Self && Commit == ETextCommit::OnEnter)
						{
							const FString Code = Text.ToString();
							Self->CloseCodeBox();
							Self->DoJoinByCode(Code);
						}
					})
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.f, 8.f, 0.f, 0.f)
			[
				SNew(SButton)
				.Text(FText::FromString(TEXT("Close")))
				.OnClicked_Lambda([Weak]()
				{
					if (UWasmOssSampleHarness* Self = Weak.Get())
					{
						Self->CloseCodeBox();
					}
					return FReply::Handled();
				})
			]
			]
		];
	Viewport->AddViewportWidgetContent(CodeBox.ToSharedRef(), 100);
	if (APlayerController* PC = FirstPC())
	{
		PC->SetInputMode(FInputModeUIOnly());
		PC->SetShowMouseCursor(true);
	}
	// Focus on the next frame, otherwise the "V" that opened the box is typed into it.
	FocusTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
	{
		if (CodeInput.IsValid())
		{
			FSlateApplication::Get().SetKeyboardFocus(CodeInput);
		}
		return false;
	}), 0.f);
}

void UWasmOssSampleHarness::CloseCodeBox()
{
	if (!CodeBox.IsValid())
	{
		return;
	}
	FTSTicker::GetCoreTicker().RemoveTicker(FocusTicker);
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (UGameViewportClient* Viewport = World ? World->GetGameViewport() : nullptr)
	{
		Viewport->RemoveViewportWidgetContent(CodeBox.ToSharedRef());
	}
	CodeBox.Reset();
	CodeInput.Reset();
	if (APlayerController* PC = FirstPC())
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
	}
}

void UWasmOssSampleHarness::DoJoinByCode(const FString& Code)
{
	Say(FString::Printf(TEXT("[V] Joining with code %s ..."), *Code.ToUpper()));
	TWeakObjectPtr<UWasmOssSampleHarness> Weak(this);
	Oss()->JoinByInviteCode(Code, [Weak](bool bOk, const FString& Address, const FString& Ticket, const FString& Error)
	{
		if (UWasmOssSampleHarness* Self = Weak.Get())
		{
			Self->TravelWithTicket(TEXT("[V]"), bOk, Address, Ticket, Error);
		}
	});
}

void UWasmOssSampleHarness::DoCreateGame()
{
	UWasmOssSubsystem* Subsystem = Oss();
	if (!RequireLogin(Subsystem))
	{
		return;
	}
	Say(TEXT("[C] Creating a game, waiting for its server to start ..."));
	TWeakObjectPtr<UWasmOssSampleHarness> Weak(this);
	Subsystem->CreateRoom(false, 0, [Weak](bool bOk, const FString& Address, const FString& Ticket, const FString& Error)
	{
		if (UWasmOssSampleHarness* Self = Weak.Get())
		{
			Self->TravelWithTicket(TEXT("[C]"), bOk, Address, Ticket, Error);
		}
	});
}

void UWasmOssSampleHarness::TravelWithTicket(const FString& Tag, bool bOk, const FString& Address, const FString& Ticket, const FString& Error)
{
	UWasmOssSubsystem* Subsystem = Oss();
	if (Error == TEXT("Cancelled"))
	{
		// Seen when the Blueprint keys are active next to these C++ ones: both ask, the second replaces the first.
		Say(Tag + TEXT(" Replaced by a newer request. Using Blueprint keys too? Console: wasmoss.SampleKeys 0"), FColor::Yellow);
		return;
	}
	if (!bOk || !Subsystem)
	{
		SayError(Tag + TEXT(" Failed: ") + Error);
		return;
	}
	if (!Subsystem->TravelToServer(FirstPC(), Address, Ticket))
	{
		SayError(Tag + TEXT(" Failed: no player controller"));
		return;
	}
	LastJoinedName = Subsystem->GetInviteCode();
	SayOk(FString::Printf(TEXT("%s Travelling to %s ..."), *Tag, *Address));
	Say(FString::Printf(TEXT("%s Invite code: %s (press 9 to see it again; a created game's code is on the clipboard)"), *Tag, *Subsystem->GetInviteCode()), FColor::Yellow, 60.f);
}

// ---- 4 ---------------------------------------------------------------------------------------------------------------

void UWasmOssSampleHarness::DoDirectConnect()
{
	FString Address = TEXT("127.0.0.1:7777");
	FParse::Value(FCommandLine::Get(), TEXT("WasmOssSampleAddress="), Address); // optional override, e.g. -WasmOssSampleAddress=192.168.1.20:7777
	FString Error;
	if (!Oss()->TravelToAddress(FirstPC(), Address, Error))
	{
		SayError(TEXT("[4] Direct connect failed: ") + Error);
		return;
	}
	LastJoinedName = Address;
	Say(FString::Printf(TEXT("[4] Connecting directly to %s (no ticket). The server must not use -WasmOssRequireTicket."), *Address), FColor::Green);
}

// ---- 5 / 6 -----------------------------------------------------------------------------------------------------------

void UWasmOssSampleHarness::DoSubmitScore()
{
	UWasmOssSubsystem* Subsystem = Oss();
	if (!RequireLogin(Subsystem))
	{
		return;
	}
	const int32 Score = FMath::RandRange(1, 1000);
	Say(FString::Printf(TEXT("[5] Submitting score %d to '%s' ..."), Score, SampleBoard));
	Subsystem->SubmitScore(SampleBoard, Score, [Score](bool bOk, const FWasmOssLeaderboardEntry& Entry, bool bImproved, const FString& Error)
	{
		if (!bOk)
		{
			SayError(TEXT("[5] Submit failed: ") + Error);
			return;
		}
		SayOk(FString::Printf(TEXT("[5] Score %d sent. Your best on the board: %.0f, rank %d%s"), Score, Entry.Score, Entry.Rank,
			bImproved ? TEXT(" (new personal best)") : TEXT(" (not better than your best)")));
	});
}

void UWasmOssSampleHarness::DoShowLeaderboard()
{
	Say(FString::Printf(TEXT("[6] Fetching the top 10 of '%s' ..."), SampleBoard));
	Oss()->GetLeaderboard(SampleBoard, 10, 0, [](bool bOk, const TArray<FWasmOssLeaderboardEntry>& Entries, int32 Total, const FString& Error)
	{
		if (!bOk)
		{
			SayError(TEXT("[6] Leaderboard failed: ") + Error);
			return;
		}
		SayOk(FString::Printf(TEXT("[6] '%s': %d entries in total, top %d:"), SampleBoard, Total, Entries.Num()));
		for (const FWasmOssLeaderboardEntry& E : Entries)
		{
			Say(FString::Printf(TEXT("  #%d  %s  %.0f"), E.Rank, *E.DisplayName, E.Score), FColor::White, 20.f);
		}
	});
}

// ---- 7 ---------------------------------------------------------------------------------------------------------------

void UWasmOssSampleHarness::DoCloudSave()
{
	UWasmOssSubsystem* Subsystem = Oss();
	if (!RequireLogin(Subsystem))
	{
		return;
	}
	const FString Data = FString::Printf(TEXT("OSS WASM sample save, written %s UTC"), *FDateTime::UtcNow().ToIso8601());
	Say(FString::Printf(TEXT("[7] Writing cloud slot '%s' ..."), SampleSlot));
	TWeakObjectPtr<UWasmOssSampleHarness> Weak(this);
	Subsystem->SaveToCloud(SampleSlot, Data, [Weak, Data](bool bOk, const FString& Error)
	{
		UWasmOssSubsystem* S = Weak.IsValid() ? Weak->Oss() : nullptr;
		if (!bOk || !S)
		{
			SayError(TEXT("[7] Cloud save failed: ") + Error);
			return;
		}
		SayOk(TEXT("[7] Saved. Reading it back ..."));
		S->LoadFromCloud(SampleSlot, [Data](bool bLoaded, const FString& Loaded, const FString& LoadError)
		{
			if (!bLoaded)
			{
				SayError(TEXT("[7] Cloud load failed: ") + LoadError);
				return;
			}
			if (Loaded == Data)
			{
				SayOk(FString::Printf(TEXT("[7] Read back OK: \"%s\""), *Loaded));
			}
			else
			{
				SayError(FString::Printf(TEXT("[7] Read back DIFFERS: \"%s\""), *Loaded));
			}
		});
	});
}

// ---- 8 ---------------------------------------------------------------------------------------------------------------

void UWasmOssSampleHarness::DoAchievements()
{
	Say(TEXT("[8] Fetching achievements (clients cannot report stats: the dedicated server awards them) ..."));
	Oss()->GetAchievements([](bool bOk, const TArray<FWasmOssAchievement>& List, const FString& Error)
	{
		if (!bOk)
		{
			SayError(TEXT("[8] Achievements failed: ") + Error);
			return;
		}
		if (List.Num() == 0)
		{
			Say(TEXT("[8] No achievements for this game. None are configured: set an Achievement Set and publish it (guide 08)."), FColor::Yellow);
			return;
		}
		int32 Unlocked = 0;
		for (const FWasmOssAchievement& A : List)
		{
			Unlocked += A.bUnlocked ? 1 : 0;
		}
		SayOk(FString::Printf(TEXT("[8] %d of %d unlocked:"), Unlocked, List.Num()));
		const int32 Shown = FMath::Min(List.Num(), 12);
		for (int32 Index = 0; Index < Shown; ++Index)
		{
			const FWasmOssAchievement& A = List[Index];
			Say(FString::Printf(TEXT("  [%s] %s - %s (%d pts%s)"), A.bUnlocked ? TEXT("x") : TEXT(" "), *A.Title.ToString(), *A.Id, A.Points,
				A.bHasProgress && !A.bUnlocked ? *FString::Printf(TEXT(", %.0f/%.0f"), A.ProgressCurrent, A.ProgressTarget) : TEXT("")),
				A.bUnlocked ? FColor::Green : FColor::White, 20.f);
		}
		if (List.Num() > Shown)
		{
			Say(FString::Printf(TEXT("  ... and %d more"), List.Num() - Shown), FColor::White, 20.f);
		}
	});
}

// ---- 9 ---------------------------------------------------------------------------------------------------------------

void UWasmOssSampleHarness::DoStatus()
{
	UWasmOssSubsystem* Subsystem = Oss();
	const UWasmOssSettings* Settings = GetDefault<UWasmOssSettings>();
	const FString GameId = Settings->GetEffectiveGameId();
	const FString BuildKey = Settings->GetEffectiveBuildKey();

	Say(TEXT("[9] Status"), FColor::Yellow);
	Say(TEXT("  Backend: ") + Subsystem->GetBackendUrl(), FColor::White);
	Say(FString::Printf(TEXT("  Game ID: %s | Build key: %s | Game version: %s"), GameId.IsEmpty() ? TEXT("(refused: looked like a secret)") : *GameId,
		BuildKey.IsEmpty() ? TEXT("none") : TEXT("set"), *Settings->GameVersion), FColor::White);
	if (Subsystem->IsLoggedIn())
	{
		Say(FString::Printf(TEXT("  Logged in: yes, '%s' (%s)"), *Subsystem->GetPlayer().DisplayName, *Subsystem->GetPlayer().Id), FColor::White);
	}
	else
	{
		Say(TEXT("  Logged in: no (press 1)"), FColor::White);
	}

	FString Connected = TEXT("none (offline)");
	if (UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr)
	{
		if (World->GetNetMode() == NM_Client && World->GetNetDriver() && World->GetNetDriver()->ServerConnection)
		{
			const FURL& Url = World->GetNetDriver()->ServerConnection->URL;
			Connected = FString::Printf(TEXT("%s:%d%s"), *Url.Host, Url.Port, LastJoinedName.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" (%s)"), *LastJoinedName));
		}
	}
	Say(TEXT("  Connected server: ") + Connected, FColor::White);
	if (!Subsystem->GetInviteCode().IsEmpty())
	{
		Say(TEXT("  Invite code: ") + Subsystem->GetInviteCode(), FColor::Yellow);
	}
	Say(TEXT("  Log out: not offered by the plugin API (restart or clear browser storage for a new guest)."), FColor::White);

	// Ping: time of one GET /health (no login, no token).
	const double Started = FPlatformTime::Seconds();
	Subsystem->CallBackend(TEXT("GET"), TEXT("/health"), FString(), false, [Started](const FWasmOssHttpResponse& Response)
	{
		const double Ms = (FPlatformTime::Seconds() - Started) * 1000.0;
		if (!Response.bConnected)
		{
			SayError(FString::Printf(TEXT("  Backend ping: unreachable (%s)"), *Response.TransportError));
		}
		else if (!Response.IsOk())
		{
			SayError(FString::Printf(TEXT("  Backend ping: HTTP %d after %.0f ms"), Response.Status, Ms));
		}
		else
		{
			SayOk(FString::Printf(TEXT("  Backend ping: OK, %.0f ms"), Ms));
		}
	});
}
