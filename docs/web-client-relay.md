# Web client: join through your backend's relay

A browser cannot send UDP, so the web client sends game traffic to your backend over a WebSocket, and the backend
forwards it to the dedicated server.

```
browser ──wss──► ossb.ohmcodes.com/g/<Game ID>/udp ──UDP──► dedicated server
```

## 1. Backend

- Redeploy it with the latest code (invite codes and Create game need it).
- If you set `ALLOWED_ORIGINS`, it must include the itch.io origins and, for local tests, `http://localhost:*`.
  Left empty, the default already has both.
- The proxy in front of it must allow WebSockets.

## 2. Client settings (already set in this project)

| Where | Value |
|---|---|
| Project Settings > Plugins > OSS WASM | Backend Url `https://ossb.ohmcodes.com`, your Game Id, Build Key |
| Project Settings > Platforms > Wasm > Page Args | `... -WebRelay=wss://ossb.ohmcodes.com:443/g/<Game ID>` |

Keep the `wss://` (without it a page on `http://localhost` tries unencrypted `ws://`, which the proxy refuses) and no `/udp`. In the `.ini` file the whole `PageArgs` value must be in quotes, or it is cut at `//`. Both settings are baked into the build: change one and you must package again.
Never put a server key in the client.

## 3. A server to join (one of the two)

- **Create game:** managed servers set up with a running runner (backend `docs/03-managed-servers.md`).
- **Your own server:** `./scripts/run-server.ps1` with `-PublicAddress <address the backend can reach>:7777`.
  With the backend on your home network that is the LAN address, not your public name.

## 4. Package

```powershell
./scripts/package.ps1 -What Client -ClientPlatform Wasm
```

Add `-Configuration Shipping` for the release you give to players. Output: `Packaged\Wasm` (replaces the old build).

## 5. Test on this PC

```powershell
./scripts/serve-web.ps1
```

Open `http://localhost:8080/index.html` in Chrome or Edge. It still uses your hosted backend and relay. Second player
(Development build): `http://localhost:8080/index.html?args=-WasmOssGuestSuffix=2`.

Click into the game, then:

| Player | Keys |
|---|---|
| First | **1** login, **C** create a game, note the invite code |
| Second | **1** login, **V**, type the code, Enter |

With your own server instead of C: **1**, then **3** (first server) or **V** with the code from the server log.

## 6. itch.io

Zip the **contents** of `Packaged\Wasm`, upload as an HTML project, and turn on
**Embed options > SharedArrayBuffer support**. After a re-upload the old build can stay cached: F12 > Application >
Service Workers > unregister, then hard-refresh.

## If it does not work

| Symptom | Check |
|---|---|
| Login fails | Backend URL, Game Id, Build Key, allowed origins (browser console, F12) |
| C says no runner or rooms disabled | Runner running, build uploaded, game allowed, Hosting tab set to managed |
| Join starts, then times out | F12 > Network > WS: is there a `/udp?to=` connection? If refused, the address is not a registered server of this game. If it opens, the backend cannot reach the server over UDP |
| No `/udp?to=` request at all | Page Args lacks `-WebRelay=` in this build (view page source, `ue-args`) |

Not tested yet: keys **C** and **V** in a browser, and joining a managed server from the web.
