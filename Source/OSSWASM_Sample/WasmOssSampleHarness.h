#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "WasmOssTypes.h"
#include "WasmOssSampleHarness.generated.h"

class FWasmOssSampleKeys;
class APlayerController;
class SEditableTextBox;
class SWidget;
class UWasmOssSubsystem;

/**
 * Test harness of the sample: number keys 1-9 (and H for help) exercise every OSS WASM client feature, with the
 * result printed on screen and in the log. No Blueprint, no console, no menu: it is created with the game instance and
 * listens for keys through Slate, so it works on every map. It does nothing on a dedicated server.
 *
 *   1 login as guest           4 direct connect (no ticket)    7 cloud save write + read back
 *   2 server list              5 submit a score                8 achievements
 *   3 join first server        6 top 10 of the leaderboard     9 status, backend ping
 *   0 join by invite code      C create a game (managed servers)
 *
 * Add -WasmOssSampleOff to the command line to turn it off.
 */
UCLASS()
class UWasmOssSampleHarness : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Called by the Slate key listener for a fresh key press. Returns true when the key was one of ours. */
	bool HandleKey(const FKey& Key);

	bool IsCodeBoxOpen() const { return CodeBox.IsValid(); }
	void CloseCodeBox();

private:
	bool CanReceiveKeys() const;
	void ShowHelp();
	UWasmOssSubsystem* Oss() const;
	APlayerController* FirstPC() const;
	bool RequireLogin(UWasmOssSubsystem* Oss) const;

	void DoLogin();
	void DoServerList();
	void DoJoinFirst();
	void DoDirectConnect();
	void DoSubmitScore();
	void DoShowLeaderboard();
	void DoCloudSave();
	void DoAchievements();
	void DoStatus();
	void OpenCodeBox();
	void DoJoinByCode(const FString& Code);
	void DoCreateGame();
	/** Travels with a ticket from an invite code or a created game, and shows the code to share. */
	void TravelWithTicket(const FString& Tag, bool bOk, const FString& Address, const FString& Ticket, const FString& Error);

	void JoinServer(const FWasmOssServerInfo& Server);

	TSharedPtr<FWasmOssSampleKeys> KeyListener;
	FTSTicker::FDelegateHandle HelpTicker;
	TArray<FWasmOssServerInfo> LastServers;
	FString LastJoinedName;
	/** The invite-code input on screen (null while closed). */
	TSharedPtr<SWidget> CodeBox;
	TSharedPtr<SEditableTextBox> CodeInput;
	FTSTicker::FDelegateHandle FocusTicker;
};
