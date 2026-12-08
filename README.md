# UE59.OSSWASM_SampleBuildClientServer
Sample for the OSS WASM plugin: Third Person template with a Wasm web client, a Windows dedicated server and a Windows client.

## Test every feature with the number keys
After packaging, press **1-9** in the game (H shows the list): guest login, server list, join, direct connect,
score, top 10, cloud save, achievements, status and backend ping. Results show on screen and in the log.
Details, expected output and the backend settings (self-hosted `http://localhost:3000` or the hosted
`https://ossb.ohmcodes.com`): [docs/test-keys.md](docs/test-keys.md).

**Where the keys live:** they are implemented in C++ (`Source/OSSWASM_Sample/WasmOssSampleHarness.*`, a game instance
subsystem), so you will not see them inside `BP_ThirdPersonCharacter`. To build the same keys as Blueprint nodes in that
character (for learning or customising), follow [docs/blueprint-test-keys.md](docs/blueprint-test-keys.md), and start
with `-WasmOssSampleOff` so the C++ keys do not fire twice.

| Key | Action |
|---|---|
| 1 | Login as guest |
| 2 | Server list |
| 3 | Join the first server (ticket + travel) |
| 4 | Direct connect to `127.0.0.1:7777` |
| 5 | Submit a random score to leaderboard `sample` |
| 6 | Top 10 of `sample` |
| 7 | Cloud save `slot1`, read it back |
| 8 | Achievements |
| 9 | Status (backend, Game ID, login, server, ping) |
| 0 | Type an invite code and join |
| C | Create a game: the backend starts a server and gives you the code (needs the server runner) |

## Scripts (`scripts/`)
`build.ps1` (compile), `package.ps1` (`-ServerPlatform Linux` for a Linux server), `pack-server.ps1` (server `.tar.gz` for the portal), `run-server.ps1` (`-Port -Name -BackendUrl -GameId -BuildKey -PublicAddress -Private`; server key from
`$env:OSSWASM_SERVER_KEY`), `run-client.ps1` (`-Instance -BackendUrl -GameId -BuildKey`), `serve-web.ps1`.
