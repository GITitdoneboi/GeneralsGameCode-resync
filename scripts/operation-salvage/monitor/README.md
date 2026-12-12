# Salvage diagnostics prototype

This is a **partial prototype**, not the requested complete live diagnostics
subsystem. It reads existing local files and experimental opt-in live data;
the only game request is a read-only unit lookup. It requires Python 3.9 or newer.

To opt a game process into live streaming, set
`GENERALS_SALVAGE_DIAGNOSTICS=1` in its environment before starting it.
Optionally set `GENERALS_SALVAGE_DIAGNOSTICS_SESSION` to the same identifier
for all local peers in a match (1–64 ASCII letters, digits, `.`, `_` or `-`).
Without it, the identifier is `unbound-pid-<pid>` and does not identify a
shared match. Streaming is off by default. Configuration is per process and
cannot be changed by this monitor.

For a test package, open PowerShell in its extracted directory and start the
game from that same window so the game inherits the setting:

```powershell
$env:GENERALS_SALVAGE_DIAGNOSTICS = '1'
$env:GENERALS_SALVAGE_DIAGNOSTICS_SESSION = 'my-test'
.\Play-Operation-Salvage.ps1
```

In another PowerShell window in the package directory, run
`python .\salvage_monitor.py`. Close the monitor with Ctrl+C. Each peer must
be started with diagnostics enabled and the same session label; the monitor
only sees processes on its own machine. Starting the game normally leaves
streaming disabled.

Run `python salvage_monitor.py` for one-second console summaries and new
events, or `python salvage_monitor.py --mcp` for a local MCP server over
standard input/output. The MCP tools are `list_peers`, `summary`, `unit`, and
`history`. Tool calls take the explicit session and peer identifiers returned
by `list_peers`. `unit` accepts an object ID. `history` accepts an optional
event ID in `after` and returns at most 200 events.

The monitor detects active Windows processes with existing private-network
diagnostic files under `%LOCALAPPDATA%\OperationSalvageLAN\*\UserData`.
Processes with a matching game executable name but no attributable diagnostics
are listed as `candidate-pid-<pid>` with unverified identity; the name alone
cannot distinguish Operation Salvage from another installation of the game.
Additional directories can be supplied with `--profile`. An enabled game also
announces itself with live packets; `peer` is its local process ID. It stores bounded
event history in `%LOCALAPPDATA%\OperationSalvageMonitor\history.sqlite3`;
use `--history` and `--history-limit` to change this. New events are polled
at 250 ms, and the in-memory display queue is limited to 256 events.
`--categories` selects comma-separated categories from `network`, `units`,
`crc`, `checkpoint`, `recovery`, `construction`, `movement`, and `patrol`;
`--verbosity normal` suppresses console event lines. Live output and requests
use UDP on loopback only; the monitor exclusively binds port 46193, so only
one monitor can receive live packets at a time. Packets and requests are not
authenticated. On Windows the monitor checks the sending UDP socket's owning
process ID, and the game accepts requests only from the monitor port. These
checks do not verify the process executable or match label, and another local
process can occupy the port before the monitor starts, receive data, or flood
packets. Use only on a trusted machine. A peer becomes stale after five seconds;
unit lookups time out after two seconds, including while the game is paused.

Limitations:

- Existing log-based network samples are normally five seconds apart. Live
  samples are produced approximately once per second while the game updates.
- Without live streaming, unit information covers only tracked patrols in the
  existing snapshot. A changing snapshot is reported unavailable instead of
  being treated as an empty list.
- Current files do not reliably associate shared non-network logs with
  multiple running processes. In that case the monitor withholds those logs
  and patrol records rather than guessing a peer.
- Live session labels are operator-supplied, not verified match identities;
  log-only session identifiers are local filenames. Live checkpoint binding
  and recovery coverage is incomplete.
- When a private-LAN per-peer network log is available, telemetry startup
  failures are recorded in its next five-second sample and shown as network
  events. No such fallback is guaranteed outside private LAN or if logging
  fails. This is not immediate failure notification.
- The new channel has bounded queues and nonwaiting game-thread enqueue, but
  its effects on determinism and recovery have not been verified in a real
  multiplayer session. Existing game-side logging may still use synchronous
  file I/O. Do not include this prototype in a publication as complete.

Run the focused tests from the repository root with:

```
python -m unittest discover -s scripts\operation-salvage\monitor -p "test_*.py" -v
```
