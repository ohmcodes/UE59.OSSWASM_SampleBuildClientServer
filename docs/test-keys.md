# Test keys

The sample has a built-in test harness (`Source/OSSWASM_Sample/WasmOssSampleHarness.*`). Package the sample, start it,
press the number keys. No Blueprint, no console, no menu. It works on every map, in the Windows client, the web (Wasm)
client and Play In Editor (click into the game window first). It does nothing on the dedicated server. Add
`-WasmOssSampleOff` to the command line to disable it.

Results appear as coloured on-screen text (green = ok, cyan = info, yellow = note, red = error) and in the log
(`LogWasmOssSample`). Tokens, install credentials and keys are never printed. The key list shows 3 seconds after start
and again on **H**. The number-pad keys work too.

## Keys

| Key | Does | Expected on screen |
|---|---|---|
| 1 | Guest login (renames nothing) | `[1] Logged in as '<name>' (player id ...)`, then whether an install credential is kept (PC: looks for the save file; the web build keeps it in browser storage, which this check cannot see) |
| 2 | Server list for this Game ID and Game Version | `[2] n server(s):` one line per server: index, name, players, map, connect url, state, id. `0 servers` when none is registered |
| 3 | Join the first non-full server: join ticket, then travel | `[3] Ticket received, travelling to <name> (<address>)`. Needs key 1 first. Fetches the list itself if key 2 was not pressed |
| 4 | Direct connect to `127.0.0.1:7777`, no ticket | `[4] Connecting directly to 127.0.0.1:7777 ...`. Refused by servers started with `-WasmOssRequireTicket`. Another address: `-WasmOssSampleAddress=host:port` |
| 5 | Submit a random score 1-1000 to leaderboard `sample` | `[5] Score 421 sent. Your best on the board: 640, rank 2 (not better than your best)`. Needs key 1 |
| 6 | Top 10 of leaderboard `sample` | `[6] 'sample': n entries in total, top 10:` then `#1 name score` lines |
| 7 | Write cloud slot `slot1` (text with a UTC timestamp), then read it back | `[7] Saved. Reading it back ...` then `[7] Read back OK: "OSS WASM sample save, written ..."`. Needs key 1 |
| 8 | Achievements list with your progress | `[8] 2 of 5 unlocked:` one line each. `No achievements for this game` when none are configured/published (guide 08). A client cannot report stats; the dedicated server awards achievements |
| 9 | Status and backend ping | Backend URL, Game ID, build key set/none, game version, logged in or not, connected server (host:port) or `none (offline)`, then `Backend ping: OK, 42 ms` (one `GET /health`). The plugin has no log-out; delete the install save or clear browser storage for a new guest |
| V | Opens a text box: type an invite code, Enter joins, Esc closes | `[V] Joining with code ...`, then `[V] Invite code: ABC123`. A wrong code: `No game with this invite code`. Needs key 1 |
| C | Create a game: the backend starts a server for you (needs managed servers and a running runner, see the backend's `docs/03-managed-servers.md`) | `[C] Creating a game ...`, then travel and `[C] Invite code: ABC123`. Needs key 1 |
| H | Show the key list | |

Every server has an invite code: key 3 shows it after joining, key 9 shows it again, and a server prints it in its log
(`Registered ... invite code ABC123`). A server started with `./scripts/run-server.ps1 -Private` is not in the list and
can only be joined with the code.

Typical errors (always red, never a crash): `Not logged in. Press 1 first.`, `Login failed: ...` with the backend's
message or the transport error (backend not running, CORS, wrong URL), `Server list failed: ...`, `Join failed: ...`,
`Backend ping: unreachable (...)`.

## Settings

The sample leaves the plugin settings as they are in `Config/DefaultGame.ini`, section
`[/Script/OnlineSubsystemWASM.WasmOssSettings]` (Backend Url, Game Id, Build Key, Game Version). Change them in
**Project Settings > Plugins > OSS WASM** (keep the quotes around the URL if you edit the ini by hand), or override at
launch without touching any file: `-WasmOssBackendUrl=`, `-WasmOssGameId=`, `-WasmOssBuildKey=`.

### Self-hosted backend on this PC

1. In `Node.OSSWASMBackend`: `npm run dev` (http://localhost:3000).
2. Backend Url `http://localhost:3000`, Game Id `default` (the plugin default when the line is missing), no Build Key.
3. Server: `./scripts/run-server.ps1` (uses the backend's development server key for game `default`).
4. Windows client: `./scripts/run-client.ps1` (defaults to `http://localhost:3000`; a second client: `-Instance 2`).
5. Web client: `./scripts/serve-web.ps1`, open `http://localhost:8080/index.html` (relay on `ws://localhost:8889`).

### Hosted backend (`https://ossb.ohmcodes.com`)

1. Sign up at `https://ossb.ohmcodes.com/portal/`, wait for approval, create a game: you get a **Game ID** (public)
   and, if you want to restrict builds, a **Build Key** (`oss_bld_...`, public) and a **server key** (`oss_srv_...`, SECRET).
2. Client: Project Settings > OSS WASM: Backend Url `https://ossb.ohmcodes.com`, Game Id `<your Game ID>`, Build Key
   (optional). Or at launch: `./scripts/run-client.ps1 -BackendUrl https://ossb.ohmcodes.com -GameId <Game ID> [-BuildKey <key>]`.
3. Server key only in the environment, never in a file, an argument or a log:

   ```powershell
   $env:OSSWASM_SERVER_KEY = "<server key from the portal>"     # this shell only
   ./scripts/run-server.ps1 -BackendUrl https://ossb.ohmcodes.com -GameId <Game ID> [-BuildKey <key>] -PublicAddress <reachable ip>:7777
   ```

   The script refuses to start for a non-default game id without the variable, and hides the key in its output.
   `-PublicAddress` must be reachable by the backend (it relays web clients over UDP) and by the players; for a test on
   one PC `127.0.0.1:7777` works only when the backend can reach it too.
4. Web client over the hosted relay: the page needs `-WebRelay=ossb.ohmcodes.com:443/g/<Game ID>` (the engine appends
   `/udp?to=<ip>:<port>`). For a Development web build served locally: `http://localhost:8080/index.html?args=-WebRelay=ossb.ohmcodes.com:443/g/<Game ID>`.
   itch.io builds: see the plugin's guide 04 (set `-WebRelay` in the page's launch arguments).
   Backend Url must be `https` for a page served over https.

## Using it

1. Start backend, then `run-server.ps1`, then the client.
2. Press **1** (login), **2** (the server must be listed), **3** (join), or **4** for a server on `127.0.0.1:7777`.
3. **5** a few times and **6**: your best score stays. **7** and **8** and **9** at any time.

## How it works (for developers)

`UWasmOssSampleHarness` is a `UGameInstanceSubsystem`, so it exists on every map without asset changes. It registers a
Slate input pre-processor that watches key presses and never consumes them (the character keeps its own bindings).
It only reacts while the game viewport has focus (editor), the console is closed and the game is not a dedicated server.
Every plugin call is the plain C++ API of `UWasmOssSubsystem`: copy a function into your own code to see how a feature is used.

## Notes

- The **V** box has a **Close** button. In Play In Editor, Esc stops play instead of closing the box.
- **C** puts the invite code on the clipboard: paste it with Ctrl+V in the other player's box.
- If you also built the Blueprint keys, run `wasmoss.SampleKeys 0` (already set in `DefaultEngine.ini`) or remove one set: otherwise **C** and **V** run
  twice (two boxes, and `Replaced by a newer request`).
