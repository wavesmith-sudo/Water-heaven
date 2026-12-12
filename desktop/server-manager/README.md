# Wave Culture Server Manager

A desktop app that runs **on the server computer** and keeps an eye on the Jellyfin
server and the other services next to it. Same navy, aqua and yellow look as the
Wave Culture Media TV app.

![Overview](docs/overview.png)

## What it does

- **Services**: shows whether each service is running and answering, with Start,
  Restart and Stop buttons, its log, and a link to open it. Polls every 5 seconds.
  The tray icon warns when a running service stops.
- **Now playing**: who is watching what on Jellyfin, on which device, how far in, and
  whether it is direct play or transcoding (with the reason).
- **Libraries**: item counts, library folders, free disk space for each drive, and a
  "Scan all libraries" button with live progress.
- **Logs**: Jellyfin's own log files, plus Docker Compose and systemd logs.
- **Jellyfin**: version, pending restart and update flags, and a restart button.
- Starts with Windows (optional) and keeps running in the system tray when closed.

| Now playing | Libraries | Settings |
|---|---|---|
| ![](docs/now-playing.png) | ![](docs/libraries.png) | ![](docs/settings.png) |

(Screenshots use the test server in `tests/fake_jellyfin_admin.py`, not real data.)

## Install on the server

**Windows:** download the `WaveServerManager-windows` zip from the latest
[Server Manager workflow run](../../actions/workflows/server-manager.yml), unzip it
anywhere (for example `C:\Program Files\WaveServerManager`), and run
`WaveServerManager.exe`.

**Build it yourself** (Windows, Linux or Mac) with Qt 6.4 or newer:

```
cmake -S desktop/server-manager -B build/server-manager -DCMAKE_BUILD_TYPE=Release
cmake --build build/server-manager --config Release
```

On Windows run `windeployqt --qmldir desktop/server-manager/qml <exe>` once to copy the Qt
files next to the exe.

## First run

1. **Settings > Jellyfin**: leave the address as `http://localhost:8096` (the app runs
   on the server), then make an API key in Jellyfin (Dashboard > API Keys > +, name it
   "Server Manager"), paste it and press **Check and save**. The key is only stored if
   Jellyfin accepts it. On Windows it is encrypted for your Windows account (DPAPI);
   on Linux and Mac it sits in the app's settings file, readable only by your user.
2. **Overview**: check the services. On first run on Windows the app writes a services
   file with **Jellyfin** (as the `JellyfinServer` Windows service, or the Jellyfin tray
   app if no service is installed) and **Clipper** (Docker Compose in
   `Documents\GitHub\clipper`). If Clipper lives somewhere else, its card says
   "Not found": press **Choose folder** and pick the folder with `docker-compose.yml`.
   Docker Desktop has to be running for Clipper's status and buttons to work.
   Anything else is edited in **Settings > Services file > Open file**, then **Reload**.

Starting or stopping a **Windows service** needs admin rights, so Windows shows one
admin (UAC) prompt each time. Restarting Jellyfin from the Jellyfin panel goes through
Jellyfin's API and needs no prompt.

## services.json

Location: `%LOCALAPPDATA%\Wave Culture\Server Manager\services.json` on Windows,
`~/.config/Wave Culture/Server Manager/services.json` on Linux. Set
`SERVER_MANAGER_CONFIG` to use another file.

```json
{
  "services": [
    { "id": "jellyfin", "name": "Jellyfin", "kind": "windows-service", "service": "JellyfinServer",
      "healthUrl": "http://localhost:8096/health", "openUrl": "http://localhost:8096" },
    { "id": "clipper", "name": "Clipper", "kind": "docker-compose",
      "directory": "C:/Users/you/Documents/GitHub/clipper",
      "healthUrl": "http://localhost:5173", "openUrl": "http://localhost:5173" }
  ]
}
```

Every entry takes `id`, `name`, `kind`, and optionally `healthUrl` (any 2xx/3xx answer
counts as healthy) and `openUrl` (the Open button).

| kind | fields | notes |
|---|---|---|
| `windows-service` | `service` (name from `sc query`) | Start/Stop/Restart through one UAC prompt |
| `systemd` | `service` (unit name) | Linux; start/stop through `pkexec`, logs from `journalctl` |
| `docker-compose` | `directory`, optional `composeFile` | `up -d`, `stop`, `restart`, `logs`; Docker must be running |
| `process` | `program`, `args`, `processName` | Starts the program detached; stops by process name (`taskkill /F` or `pkill`) |
| `command` | `statusCommand`, `startCommand`, `stopCommand`, optional `restartCommand`, `logsCommand` | Each is an argv list, run without a shell; status exit code 0 = running |

Service, unit and process names may only contain letters, digits and `_ . @ -`;
anything else disables the controls for that entry.

The Jellyfin tray-app install (no Windows service) uses `process`:

```json
{ "id": "jellyfin", "name": "Jellyfin", "kind": "process",
  "program": "C:/Program Files/Jellyfin/Server/jellyfin-windows-tray/Jellyfin.Windows.Tray.exe",
  "processName": "jellyfin.exe", "healthUrl": "http://localhost:8096/health",
  "openUrl": "http://localhost:8096" }
```

## Tests

```
cmake -S desktop/server-manager -B /tmp/sm -DSERVER_MANAGER_BUILD_TESTS=ON
cmake --build /tmp/sm -j && ctest --test-dir /tmp/sm --output-on-failure
```

- `tst_managedservice`: `sc query` and `docker compose ps` parsing, the start/stop/
  restart/logs cycle with `command` services, failure reporting, unsafe-name rejection,
  health checks, and services.json loading.
- `tst_jellyfinadmin`: against `tests/fake_jellyfin_admin.py`: key check and storage,
  sessions, libraries, counts, scan progress, logs, restart, forgetting the key.
- `tst_ui`: loads every page with the real backend objects and fails on any QML warning.
  Set `SCREENSHOT_DIR` to save screenshots.

## Tested vs not tested

Tested on Linux (Qt 6.4, offscreen) with the fake Jellyfin and `command` services.
**Not tested yet:** real Jellyfin, the `windows-service`, `process` and
`docker-compose` kinds on a real machine, the UAC prompt, DPAPI key storage, the tray
icon and start-with-Windows. The Windows job in CI only proves it compiles and packages.
