# Freelancer MultiListServer

MultiListServer lets the 32-bit Freelancer HD Edition client browse several global server lists in one multiplayer browser. The same DLL lets FLServer announce a game to those lists. Client and server installations are independent.

**Preview for Windows x86.** The plugin was tested with the HD Edition executables and local list servers. See [test coverage](docs/testing.md) for the exact build and what still needs an in-game check.

## Install

**Upgrading from MultiList?** Replace the old `MultiList.dll` line with `MultiListServer.dll` in each loader file you use. Remove the old DLL after closing both programs. Load only one version. Your existing `[ListServer]` entries can stay in place.

1. Close Freelancer and FLServer. Back up the INI files you plan to edit.
2. Copy `MultiListServer.dll` into the game's `EXE` directory, alongside `DALib.dll`. The original game libraries must remain in place.
3. Add a line containing only `MultiListServer.dll` at the end of the existing `[Libraries]` section in each applicable file.

   | Role | File |
   | --- | --- |
   | Browse lists in Freelancer | `EXE\dacom.ini` |
   | Announce a game in FLServer | `EXE\dacomsrv.ini` |

4. Edit the existing `[ListServer]` section of `EXE\freelancer.ini`. Restart the program. For server announcements, enable **Internet accessible** in FLServer.

Install only on the client to browse additional lists, only on the server to publish to additional lists, or on both. The plugin does not change LAN discovery or enable Internet reporting by itself.

## Configure

```ini
[ListServer]
hostname = gun.freeport7.org
port = 2300

hostname = gun.fllistserver.com
; This host also uses 2300.
```

The first entry follows the [Freeport 7 connection guide](https://servers.freeport7.org/). Use only the hostname in `freelancer.ini`, without `https://` or a trailing slash. The second entry is optional. Choose list operators you trust. Each receives the usual game query or server announcement.

- Each active `hostname` starts a new entry. A following `port` applies only to that host. The default resets to **2300** at every new host, even after a custom port.
- Use DNS names or IPv4 addresses and decimal ports from 1 to 65535. Semicolons begin comments. Keys and hostnames are case-insensitive.
- The first valid entry uses the game's original connection. Each additional distinct host and port gets one extra connection. Repeating the same pair does nothing. Different DNS aliases are treated as different hosts.
- A port before the first host is ignored. A malformed port invalidates its entry. If the file cannot be read or contains no usable entries, the game keeps its own settings.
- Use a plain text INI. Binary INI files and separate plugin configuration files are unsupported.

## If the first list server is offline

Each directory has its own connection. As soon as the second directory connects, the client can browse its games and FLServer can publish there, even if the first directory never replies. You do not need to reorder the INI. Native startup and DNS lookup can still take time.

If the first directory connects later, the client queries it and adds any new signatures. FLServer sends it the most recent completed report. If all directories are offline, no new listings are available until a connection succeeds.

## What appears in the browser

Each list advances through its own pages. The first valid reply for a game signature wins for that refresh. Servers with the same name and different signatures remain separate. A page containing only duplicates still advances. Late connections can add entries after the initial replies.

If a connected directory stops answering a page request, the browser can still receive rows from the other directories. After eight seconds without a reply, MultiListServer stops waiting for that page so the refresh can finish. Each list has a limit of 4,096 pages per refresh. The existing game interfaces still control connection retries, filtering and game compatibility.

## Remove

Close the programs, remove the `MultiListServer.dll` lines and leave **one** hostname with its explicit port in `freelancer.ini`. Then delete the plugin DLL. Without the plugin, repeated keys can overwrite earlier settings.

## Build and test

Use Visual Studio 2022 with **Desktop development with C++**, the Windows SDK and CMake 3.21 or newer. From a developer shell, run

```powershell
cmake -S . -B build -A Win32
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
cmake --install build --prefix out --config Release
```

Copy only `out\MultiListServer.dll` into the game. The files under `build\fixtures` are test doubles. The [Windows build workflow](https://github.com/Freeport-7/Freelancer-MultiListServer/actions/workflows/build.yml) also packages the DLL, documentation and example as an artifact.

See [implementation and testing notes](docs/testing.md) for compatibility details. MultiListServer is distributed under the [MIT license](LICENSE). Game binaries and assets are not included.
