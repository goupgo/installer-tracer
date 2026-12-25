# Changelog

## Unreleased · 0.3 evaluation

- Add a per-machine x64 installer, a normal-user desktop and a separate elevated collector. Keep the portable package.
- Organize the Vietnamese desktop into four pages with a new application icon, a recent-session list, remembered storage, keyboard shortcuts and explicit repair for stale archive-based Explorer registrations.
- Separate intake, ordered correlation, batch transmission and checkpoint writes. Report dropped work and missing evidence separately. Preserve numeric diagnostics in redacted reports.
- Read scheduled tasks through Task Scheduler with deadlines and explicit partial coverage.
- Offer optional review of verified 0.2 copies alongside 0.1 and 0.1.1. Add experimental one-folder-at-a-time relocation and restoration for Discord on fixed NTFS volumes, retaining backups.
- Preserve the failing blocked registry write test and report the limitation in the application. See [the Windows verification record](docs/validation-03.md).


## Unreleased · 0.2 evaluation

- Review previous InstallTracker packages and individually selected historical sessions. Keep everything by default. Verify backups before removal and leave unrelated files alone.
- Offer migration of the existing Explorer command when opening the new portable copy. No network updater or background service.

## Unreleased · 0.1.1 evaluation

- Forward a local EXE or MSI selection to the idle desktop instance. The user still chooses whether to run the file. A busy recorder keeps its current target.
- Exercise the native window procedure with two processes, a Unicode path and the signed public Discord installer. Use the desktop aggregation and limits for the isolated capture check. See [evidence and remaining gaps](docs/discord.md).

## Unreleased · 0.1 evaluation

- Added the Vietnamese Win32 desktop, optional per-user Explorer verbs, SHA-256 and offline signature inspection.
- Added a dedicated ETW collector with readiness probes, limits and lifecycle checks.
- Added process, file, registry and network correlation, MSI component checks and selected configuration snapshots.
- Added SQLite history, rescans and HTML, CSV and JSON reports.
- Added isolated Windows fixtures and portable tests. The denied registry write remains an open failure.
