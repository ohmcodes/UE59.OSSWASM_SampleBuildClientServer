# Number-key tests 1-9 inside BP_ThirdPersonCharacter (Blueprint version)

> **Status of this guide:** written without opening the Unreal editor, from the plugin headers
> (`WasmOssAsyncActions.h`, `WasmOssAchievementActions.h`, `WasmOssSubsystem.h`, `WasmOssTypes.h`) and the plugin guides 02 and 05.
> Nothing in it has been built or run. See "Not confirmed" at the end for what to check on screen.

## Why there are two ways

| | C++ harness (`WasmOssSampleHarness.*`) | This Blueprint version |
|---|---|---|
| Needs Blueprint edits | No. It is a game instance subsystem, so it works on every map. | Yes, you build it in the Event Graph. |
| Best for | Quick test of a packaged build (Windows, web). | Learning the plugin nodes and copying them into your own game. |
| Where | `Source/OSSWASM_Sample/WasmOssSampleHarness.cpp`, keys in `docs/test-keys.md` | `Content/ThirdPerson/Blueprints/BP_ThirdPersonCharacter` |

Both use the same plugin calls, so the results should match `docs/test-keys.md`.

### Turn the C++ harness off while you test the Blueprint

Both react to keys 1-9, so with both active every press runs twice. The only switch is the command-line flag
**`-WasmOssSampleOff`** (read in `WasmOssSampleHarness.cpp`; there is no project setting for it). It also stays off on a
dedicated server and in commandlets automatically.

- Editor: start the editor with the flag, for example
  `UnrealEditor.exe "<path>\OSSWASM_Sample.uproject" -WasmOssSampleOff` (the subsystem is created when the game instance
  starts, so the flag must be on the editor's command line, not in a PIE setting).
- Packaged client: `OSSWASM_Sample.exe -WasmOssSampleOff` (or add it to a copy of `scripts/run-client.ps1`'s argument list).
- Web: the page's launch arguments, `index.html?args=-WasmOssSampleOff` (works for a Development web build).

Remove the flag again to get the C++ harness back (then do not leave the Blueprint keys in, or accept double presses).

## Before you start

1. Backend running and plugin settings set (see `docs/test-keys.md`, "Settings").
2. Open `BP_ThirdPersonCharacter` > **Event Graph**. Work in a clearly separated area: add a **Comment** box titled
   `OSS WASM key tests`.
3. Create one asset for key 7: a Blueprint class with parent **Save Game**, name `BP_OssSampleSave`, add a variable
   `Text` (String). Compile and save. (This is a new asset; nothing existing changes.)
4. Add helper variables in `BP_ThirdPersonCharacter` (My Blueprint > Variables):
   - `ServerList` : array of **Wasm Oss Server Info** (the struct is Blueprint-readable).
   - `BoardName` : String, default `sample`.
   - `SlotName` : String, default `slot1`.

## Keyboard events and input

A character receives key events only while it is **possessed** and **Auto Receive Input** is on. In the Third Person
template the character is possessed by the player controller, so legacy key events work. Right-click the Event Graph, search
for the key by name. Number-row keys are called **One, Two, Three, Four, Five, Six, Seven, Eight, Nine**
(`Keyboard Events > One` etc.); the number pad is **NumPadOne** ... **NumPadNine** (optional, duplicate the chains).

On each key event, in Details: untick **Consume Input** (so nothing else loses the key) and leave **Execute When Paused** off.

If the keys do nothing (for example this character is not possessed, or the project uses only Enhanced Input assets):

```
Event BeginPlay
  -> Get Player Controller (Player Index 0)
  -> Enable Input (Target: Self, Player Controller: the one above)
```

(Node **Enable Input**, pin **Player Controller**.) Do this only if needed; the possessed template character does not need it.

## Printing results

Use **Print String** (In String = text, **Print to Screen** on, **Print to Log** on, Duration 8). Text colour: set
**Text Color** green for success, red for failure (right-click the pin > Expose / or use the Print String advanced arrow).
Build text with **Append** or **Format Text**.

Make two small reusable custom events so every chain below stays short:

- Custom event **`ShowOk`** with input `Msg` (String) -> Print String (In String = Msg, Text Color green, Duration 8).
- Custom event **`ShowErr`** with input `Msg` (String) -> Print String (In String = Msg, Text Color red, Duration 10).

In the chains below, "ShowOk(x)" means: call the custom event with x.

## Failure handling (every plugin node)

Every OSS WASM latent node has two exec output pins, **On Success** and **On Failure**, and both carry an **Error**
string (empty on success). Wire **On Failure** to `ShowErr` with `Append("[N] failed: ", Error)`. A node that you
connect only on On Success will just do nothing on failure, which is the most common reason a test "does not react".
Latent nodes cannot be used in functions; keep them in the Event Graph.

Login-required nodes (Join Server, Submit Score, the cloud save nodes) fail with a readable Error when you did not press 1 first.

## The nine chains

Node names below are the display names the plugin sets (category **OSS WASM**). The "World Context Object" pin is hidden
and filled automatically.

### Key 1 - Login As Guest

```
Event  One (Pressed)
  -> Login As Guest            (Display Name: "")
       On Success (pins: Player, Error)
         -> ShowOk( Format("[1] Logged in as '{0}' (player id {1})", Break WasmOssPlayer.Display Name, Break WasmOssPlayer.Id) )
       On Failure (pins: Player, Error)
         -> ShowErr( Append("[1] Login failed: ", Error) )
```
Break the **Player** pin with **Break Wasm Oss Player** (or right-click the pin > Split Struct Pin).

### Key 2 - Get Server List

```
Event  Two (Pressed)
  -> Get Server List           (Region: "", Include Full: true)
       On Success (pins: Servers, Error)
         -> Set ServerList = Servers
         -> ShowOk( Format("[2] {0} server(s):", Length(Servers)) )
         -> ForEachLoop (Array: Servers)
              Loop Body -> ShowOk( Format("{0}: {1}  players {2}/{3}  map {4}  {5}  state {6}  id {7}",
                                   Array Index, Name, Players, Max Players, Map, Connect Url, State, Id) )
                           (Break Wasm Oss Server Info on Array Element)
       On Failure
         -> ShowErr( Append("[2] Server list failed: ", Error) )
```

### Key 3 - Join the first non-full server

```
Event  Three (Pressed)
  -> Branch (Condition: Length(ServerList) > 0)
       False -> Get Server List (Region "", Include Full true) -> On Success: Set ServerList = Servers -> (then the True path below)
                                                              -> On Failure: ShowErr( Append("[3] Server list failed: ", Error) )
       True  -> ForEachLoop (Array: ServerList)  [Break wasm Oss Server Info on Array Element]
                  Loop Body -> Branch (Condition: NOT( Players >= Max Players ) AND NOT( State == "full" ))
                                 True -> Join Server (Player Controller: Get Player Controller(0), Server Id: Id)
                                           On Success (pins: Address, Error) -> ShowOk( Append("[3] Ticket received, travelling to ", Address) )
                                           On Failure (pins: Address, Error) -> ShowErr( Append("[3] Join failed: ", Error) )
                                         -> Break (the loop; use a "Break" node from the For Each Loop with Break)
                  Completed -> (optional) ShowErr("[3] No free server in the list")
```
Use **ForEachLoopWithBreak** so only the first free server is joined. Press 1 first (login is required). **Join Server** travels
the player when the ticket arrives; the map changes, so the Event Graph is destroyed with the character.

### Key 4 - Direct connect to 127.0.0.1:7777

The plugin's direct connect (`TravelToAddress`) is a C++ function, not a node. Use the console command the plugin registers:

```
Event  Four (Pressed)
  -> ShowOk("[4] Connecting directly to 127.0.0.1:7777 ...")
  -> Execute Console Command   (Command: "wasmoss.Connect 127.0.0.1:7777", Specific Player Controller: Get Player Controller(0))
```
Fallback if that command does not exist in your build: `open 127.0.0.1:7777`. A server started with `-WasmOssRequireTicket` refuses direct connections.

### Key 5 - Submit Score

```
Event  Five (Pressed)
  -> Submit Score              (Board: BoardName, Score: Random Integer in Range(1, 1000) converted to float/double)
       On Success (pins: Entry, Improved, Error)
         -> ShowOk( Format("[5] Score {0} sent. Rank {1}, best on the board {2}{3}", Score sent, Entry.Rank, Entry.Score,
                           Select(Improved, "", " (not better than your best)")) )
       On Failure
         -> ShowErr( Append("[5] Score failed: ", Error) )
```
Store the random number in a local variable first so you can print the value you sent. Break **Entry** (Wasm Oss Leaderboard Entry): Rank, Player Id, Display Name, Score.

### Key 6 - Top 10

```
Event  Six (Pressed)
  -> Get Leaderboard           (Board: BoardName, Limit: 10, Offset: 0)
       On Success (pins: Entries, Total, Error)
         -> ShowOk( Format("[6] '{0}': {1} entries in total, top 10:", BoardName, Total) )
         -> ForEachLoop (Array: Entries)
              Loop Body -> ShowOk( Format("#{0} {1} {2}", Rank, Display Name, Score) )   (Break Wasm Oss Leaderboard Entry)
       On Failure
         -> ShowErr( Append("[6] Leaderboard failed: ", Error) )
```

### Key 7 - Cloud save write, then read back

```
Event  Seven (Pressed)
  -> Create Save Game Object   (Save Game Class: BP_OssSampleSave)  -> Return Value
  -> Set Text (on that object) = Append("OSS WASM sample save, written ", Now (UTC) to String)
  -> Save Game To Cloud        (Save Game: the object, Slot: SlotName)
       On Success (pin: Error)
         -> ShowOk("[7] Saved. Reading it back ...")
         -> Load Game From Cloud (Slot: SlotName)
              On Success (pins: Save Game, Error)
                -> Cast To BP_OssSampleSave (Object: Save Game)
                     Cast Succeeded -> ShowOk( Append("[7] Read back OK: ", As BP Oss Sample Save . Text) )
                     Cast Failed    -> ShowErr("[7] Read back: wrong save class")
              On Failure (pins: Save Game, Error)
                -> ShowErr( Append("[7] Read failed: ", Error) )
       On Failure (pin: Error)
         -> ShowErr( Append("[7] Save failed: ", Error) )
```
Use **Utc Now** (Date Time) -> **To String** for the timestamp.

### Key 8 - Achievements

```
Event  Eight (Pressed)
  -> Get Achievements          (no inputs)
       On Success (pins: Achievements, Error)
         -> Branch (Length(Achievements) == 0)
              True  -> ShowOk("[8] No achievements for this game (see guide 08)")
              False -> ShowOk( Format("[8] {0} achievements:", Length(Achievements)) )
                       -> ForEachLoop (Array: Achievements)   (Break Wasm Oss Achievement)
                            Loop Body -> ShowOk( Format("{0} {1} - {2}", Select(Unlocked, "[x]", "[ ]"), Title, Description) )
       On Failure
         -> ShowErr( Append("[8] Achievements failed: ", Error) )
```
Title and Description are Text: use **Format Text** or **To String (Text)**. A client cannot report stats; the dedicated server awards achievements.
(**Get Achievements** lives in `WasmOssAchievementActions.h`, category OSS WASM, same On Success / On Failure pattern.)

### Key 9 - Status and backend ping

```
Event  Nine (Pressed)
  -> Get Game Instance -> Get Subsystem (class: Wasm Oss Subsystem)    [or search "Get Game Instance Subsystem"]
       Is Logged In  -> bool
       Get Player    -> Wasm Oss Player (Display Name, Id)
       Get Backend Url -> String
  -> ShowOk( Format("[9] Backend {0}, logged in: {1}, player: {2}", Get Backend Url, Is Logged In, Display Name) )
  -> Call Backend              (Verb: "GET", Path: "/health", Json Body: "", With Player Token: false)
       On Success (pins: Status, Response Body)  -> ShowOk( Format("[9] Backend ping: OK (HTTP {0})", Status) )
       On Failure (pins: Status, Response Body)  -> ShowErr( Format("[9] Backend ping: unreachable (HTTP {0})", Status) )
```
Game Id, Build Key and Game Version are not Blueprint getters; read them in Project Settings > Plugins > OSS WASM. Connected server and ping milliseconds are only in the C++ harness.

## Key -> node -> expected result

| Key | Plugin node | Expected on screen |
|---|---|---|
| 1 | Login As Guest | `[1] Logged in as '<name>' (player id ...)` |
| 2 | Get Server List | `[2] n server(s):` then one line per server (`0 servers` if none registered) |
| 3 | Join Server (after login + list) | `[3] Ticket received, travelling to <address>`; map changes |
| 4 | Execute Console Command `wasmoss.Connect 127.0.0.1:7777` | `[4] Connecting directly ...`, then travel (refused with `-WasmOssRequireTicket`) |
| 5 | Submit Score | `[5] Score <n> sent. Rank ...` (best score stays) |
| 6 | Get Leaderboard | `[6] 'sample': n entries ...` then `#1 name score` lines |
| 7 | Save Game To Cloud, Load Game From Cloud | `[7] Saved. Reading it back ...` then `[7] Read back OK: "OSS WASM sample save, written ..."` |
| 8 | Get Achievements | list with `[x]`/`[ ]`, or `No achievements for this game` |
| 9 | Get Subsystem getters + Call Backend `/health` | backend URL, logged in yes/no, `Backend ping: OK` |

Errors appear red: `Login failed: ...`, `Server list failed: ...`, `Join failed: ...`.

## Invite codes: keys C and V

Build the plugin first so the two nodes exist. Not built or run in Blueprint.

### Key C - Create Game (needs managed servers and a running runner)

```
Event  C (Pressed)
  -> Create Game               (Player Controller: Get Player Controller(0), Public: false, Max Players: 0)
       On Success (pins: Address, Error)
         -> Get Game Instance Subsystem (Wasm Oss Subsystem) -> Get Invite Code -> ShowOk( Append("[C] Invite code: ", code) )
       On Failure
         -> ShowErr( Append("[C] Create failed: ", Error) )
```
The map changes right after On Success, so the message may vanish. Show the code from BeginPlay too
(Get Invite Code, print it when not empty).

### Key V - Join By Invite Code

1. New Widget Blueprint `WBP_JoinCode`: a **Canvas Panel** with one **Editable Text Box** named `CodeBox`.
2. In its graph:

```
CodeBox  On Text Committed (Text, Commit Method)
  -> Branch (Commit Method == On Enter)
       True -> Join By Invite Code (Player Controller: Get Owning Player, Code: To String(Text))
                 On Success -> Set Input Mode Game Only -> Remove from Parent
                 On Failure -> Print String( Append("[V] Join failed: ", Error) )
```
3. Close button: an **Overlay** root with a **Vertical Box** holding `CodeBox` and a **Button** `Button_Close`.
   Wire `Button_Close` **On Clicked** into the same chain as On Success: Set Input Mode Game Only -> Set Show Mouse
   Cursor (false) -> Remove from Parent.
4. In `BP_ThirdPersonCharacter`:

```
Event  V (Pressed)
  -> Create Widget (WBP_JoinCode, Owning Player: Get Player Controller(0)) -> Add to Viewport
  -> Set Input Mode Game And UI (Widget to Focus: the widget) -> CodeBox -> Set Keyboard Focus
```

## Not confirmed (check on screen when you build it)

- Exact node search names in your editor build. The names above come from each node's `DisplayName` in the headers:
  Login As Guest, Login With Provider, Get Server List, Join Server, Submit Score, Get Leaderboard, Save Game To Cloud,
  Load Game From Cloud, Get Achievements, Call Backend. Pin names (On Success / On Failure, `Player`, `Servers`, `Address`,
  `Entry`, `Improved`, `Entries`, `Total`, `Save Game`, `Status`, `Response Body`, `Error`) come from the delegate
  declarations. Engine node names (Event One..Nine, Print String, Execute Console Command, Create Save Game Object, ForEachLoopWithBreak) are standard engine names.
- `Get Game Instance Subsystem`/`Get Subsystem` dropdown label for the class (shown as Wasm Oss Subsystem).
- Whether the plugin's console command `wasmoss.Connect` is available in packaged Shipping builds (checked only in source, `WasmOssConsole.cpp`).
- That the legacy key events fire next to Enhanced Input in your template version (they normally do).
- Whether `Break Wasm Oss Player/Server Info/Leaderboard Entry/Achievement` appear (the structs are `BlueprintType` with `BlueprintReadOnly` fields; Split Struct Pin is the fallback).
- Nothing here was compiled or run; the printed texts are suggestions, not what the harness prints byte for byte.
