# Compatibility and testing

## Integration

MultiListServer loads through the existing DACOM library list. It looks for the Win32 executable names `Freelancer.exe` and `FLServer.exe` and three imported `CGunWrapper` methods from DALib. It redirects the constructor, update method and destructor in the executable's import table for the life of that process. If any import is missing or redirected, installation is skipped. No executable files are patched.

Both game parsers can overwrite a previous hostname or port when the key repeats. The plugin reads the original text in order at wrapper construction, passes the first configured pair to the original constructor and uses the same constructor for the remaining pairs. A single endpoint needs no multiplexing.

The game sees a connected status when a connection is ready. During each update the original wrapper is restored for DALib. The browser requests view 101 and consumes GUN list messages of type `0x7204`. Each source has its own page counter. The plugin forwards unique rows synchronously and delivers an empty page when the pending requests finish or time out. The sixth colon-separated field in `GameOpts` is the signature. Entries without a usable signature are skipped.

FLServer supplies the name, `GameOpts` and `GameDesc`. MultiListServer sends them to connected hosts and replays the last completed report to a host that connects later. An aggregate connected status does not confirm that every directory accepted the listing.

The wrapper layout and virtual calls are specific to the original x86 ABI. Renamed executables, x64 rebuilds, other plugins that replace the same imports, and alternative implementations of DALib require independent verification. Vanilla, Liberty and future HD Edition builds are unverified.

## Automated tests

CTest runs without game files, network access or administrator rights.

| Test | Coverage |
| --- | --- |
| `multi_tests` | Ordered INI entries, comments, port defaults, invalid ports, duplicate endpoints, independent pagination, duplicate signatures, refresh with the first directory offline, recovery without duplicate rows, a silent source, timer wraparound, delayed connections, report replay, rejection by one host and virtual destruction |
| `load_Freelancer` and `load_FLServer` | Test executables import a minimal DALib stub, load the actual plugin and exercise missing, single and repeated host settings, status aggregation and direct destruction |

## Local HD Edition integration run

The original integration and startup runs used the previous DLL name, `MultiList.dll`. The local Windows setup used the [HD Edition EXE tree at 0609337](https://github.com/FLHDE/freelancer-hd-edition/tree/06093372f8ae2d00825d4bfd5346c0f30bb646bf/EXE) with supporting files from an existing 32-bit installation. The tested game files had these SHA-256 digests.

| File | SHA-256 |
| --- | --- |
| Freelancer.exe | `1d124d88953fce3d59c1c84584285786bba35f947ac0845b38f4ec08882aeb5e` |
| FLServer.exe | `42271a8aaa682ef645447baae13e5f4197d05309402a38090d600e9aecca150d` |
| DALib.dll | `f3b2b88135cd7e2777003486087adfe7c0ee93e2a08a075a84eb0e53dd520530` |
| gundll.dll | `1e441bc27cf7779d893dc59d2cf52b39c28dee17172f0ae08edd183e481b2410` |

Both executables loaded the plugin via DACOM. A separate local test module invoked the executable's imported wrapper functions in each process. Two local UDP responders simulated independent directories. The INI listed A, B and A again. Each responder saw exactly one connection per run.

- Both responders received the same server name, version, game options, signature and description.
- The client requested pages 0, 1 and 2 from each responder. Both lists returned the same first signature and a different second signature. The reader received three distinct rows from four records.
- A separate wrapper harness tested native teardown and returned successfully in both roles. Native disconnect retries can take longer than 23 seconds when the test responder does not acknowledge disconnects.

The test module drove these calls directly. The processes were stopped after the probes completed. Local test modules, responders and game files are excluded from the package.

## Normal startup and server reporting

A second run used the same HD Edition executables without the test module. Both loaded the plugin alongside FLSharp 0.9.2 and flplusplus 1.0.0. FLHook was disabled. The test installation combined HD Edition files with assets from a 32-bit REM installation. The game logged missing asset and archetype errors, so this run only verifies the behavior described below.

| Test | Observed result |
| --- | --- |
| Client startup | Freelancer reached the main menu. |
| FLServer with Internet reporting enabled | The server became ready for login. With endpoints A, B and A in the INI, each local responder received one connection and one announcement containing game options and a description. |
| FLServer with Internet reporting disabled | The server became ready for login. Neither responder saw a new connection or announcement during startup or the next 40 seconds. |

## In-game browser check

The windowed HD Edition client loaded `MultiListServer.dll` with the same mix of HD Edition and REM files. A tester opened **Multiplayer → Internet**. The first local directory initially dropped all packets. The second returned `Beta only` and `Common`. Both entries appeared in the browser, which reported “Global server connected.”

With the browser still open, the first directory started answering requests for `Alpha only` and `Common`. The client fetched its pages automatically. The browser then showed exactly three entries, with `Common` listed once. No manual refresh was needed.

The rows represented simulated games. Joining a game, a clean HD Edition install with all plugins and public directories remain unverified.

## First directory unreachable

Two Win32 test hosts loaded `MultiListServer.dll` with the HD Edition DALib and the 32-bit GUN library listed above. The first local UDP endpoint received traffic from both hosts and deliberately discarded every packet. Only the second endpoint answered.

- The client requested pages 0, 1 and 2 twice from the second endpoint. Each pass returned two games and an empty final page.
- The second endpoint received one server announcement with the expected name, game options and description.
- Both test hosts completed native shutdown and exited successfully.

This test covers an unresponsive address. It uses numeric addresses and does not measure DNS delay. A separate automated test simulates the first directory coming back online and verifies that only new signatures are added.

To repeat the browser check manually, first confirm that the working directory returns games on its own. Then put an unused local UDP port first and keep the working host second. Replace the example hostname below with your known working directory.

```ini
[ListServer]
hostname = 127.0.0.1
port = 59999
hostname = directory.example
port = 2300
```

Restart Freelancer and open **Multiplayer → Internet**. Refresh twice. The second directory's games should remain available. Restore the original entries when finished.

## In-game verification checklist

1. In a separate installation, use two controlled directories with different ports. List one game in both and one extra game per directory.
2. Start the client, open the Internet browser and refresh twice. Confirm three distinct games each time. Join a game from each directory.
3. Start FLServer with Internet reporting enabled. Confirm one listing per directory and verify the name, description, player limit, ports and signature.
4. Restart one directory. Confirm the other remains usable and check the report after reconnection. Repeat with the first directory offline.
5. Disable Internet reporting and verify no new announcement. Remove the additional host, restart and verify single-directory behavior.
