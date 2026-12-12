# Launcher updates

The installed launcher checks its own files separately from the verified game
package on startup and when **Check for updates** is selected. If an update is
available, the link opens the installer download in the browser. The launcher
does not run it. Close the launcher and game before running setup. Offline or
failed checks are reported as unavailable; they do not prevent cached game
packages from working.

Existing launchers do not contain this check: they need this installer once
before they can be notified of subsequent updates. The installer is unsigned
and may trigger Windows SmartScreen.

## Publishing

From a committed, clean launcher source checkout, run
`powershell -NoProfile -ExecutionPolicy Bypass -File scripts\operation-salvage\launcher\Build-LauncherRelease.ps1 -OutputDirectory <output-directory>`.
This creates `Operation-Salvage-Setup.exe`, `Operation-Salvage-Launcher.zip`,
and `launcher-manifest.json`, all from the same source revision.

Publish the setup and launcher manifest together in one commit on
`GITitdoneboi/Operation-Salvage` branch `salvage-player-release`. Update the
existing game `manifest.json` entry for `Operation-Salvage-Setup.exe` to the
new installer's SHA-256 in that same commit, without changing its game source
revision or other game files. Otherwise game verification will fail. The
launcher compares installed payload hashes with the launcher manifest at the
same pinned release commit and links to that commit's installer. Publish the
setup and ZIP to the public repository's default branch as well so new users
receive the current launcher. Repeat this process for every launcher change,
including installer changes.

When publishing a prepared game package, its manifest must identify an
available source commit and its `Play-Operation-Salvage.ps1` must match that
commit. Fetch the source commit first if needed. This prevents a compatible
launcher from being paired with a stale game launch script.
