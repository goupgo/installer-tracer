# InstallTracker 0.3

[Tiếng Việt](README.vi.md) · [Test record](docs/validation-03.md) · [Capture diagnostics](docs/capture.md) · [Apache-2.0](LICENSE)

An on-demand installation observer for x64 Windows with a Vietnamese user interface. Review a local EXE or MSI before launch, follow installer processes and inspect changes to files, registry keys, products and scheduled tasks. Open earlier captures, rescan known objects and export offline reports. The optional Explorer command forwards a selection to the idle desktop window. It never starts an installation on its own.

**Unsigned evaluation build for isolated Windows VMs.** Tracking runs the selected program on that machine. A blocked registry write through a read-only key is missing in the T02 test. Existing services, changes after restarting and unrelated processes may escape attribution. The application cannot determine exclusive ownership or prove a machine is clean.

## Try the evaluation build

1. Extract all files and compare both SHA-256 values against the checksums and CI log. Keep Windows security controls enabled. Do not register a command from an archive viewer's temporary directory.
2. Run InstallTrackerSetup.exe for a machine-wide install in Program Files. Start the application from Start as a normal user. Alternatively, use the portable InstallTracker.exe directly from a stable local directory. A separate collector requests elevation after confirmation. An elevated desktop launch tries the signed-in user's Explorer once, then refuses if it cannot run with standard rights.
3. Use **Theo dõi → Chọn bộ cài…** to choose a disposable test package. Review it before clicking **Theo dõi và cài đặt**. After observing the desired stages, use **Dừng và lưu**. The installed app can keep running. Inspect partial results in **Báo cáo** and reopen sessions using **Lịch sử**.
4. **Công cụ** offers per-user storage and Explorer preferences, opt-in maintenance of verified old InstallTracker copies and an experimental Discord folder move. The move copies one folder at a time, verifies content, keeps the source backup and uses an NTFS junction. Test only in a disposable profile. It neither configures Discord Setup nor guarantees future updates or recovery after disk loss.
5. Use **Gỡ menu** for each account that registered the Explorer command before removing the application through Windows Settings or deleting the portable directory. Uninstalling leaves captures, preferences, backups, exports and Discord locations in place.

## Build and verify

Use an x64 Windows VM with Visual Studio Desktop development with C++, the Windows SDK and PowerShell 7. The project uses C++20, the static MSVC runtime and inbox Windows libraries. The packaging switch requires WiX Toolset 3.14. The test build also compiles an x86 fixture. See [the contributor guide](CONTRIBUTING.md).

~~~powershell
./build.ps1 -Package
Get-FileHash ./bin/InstallTracker.exe, ./bin/InstallTrackerSetup.exe -Algorithm SHA256
~~~

The Windows workflow retains test binaries after a successful compile even when behavioral checks fail. Inspect the matching run and evidence. The workflow never publishes a release, creates commits or triggers retries.

Earlier records cover [the initial design](docs/design.md), [0.1](docs/validation.md), [0.1.1](docs/discord.md) and [0.2](docs/upgrade.md).
