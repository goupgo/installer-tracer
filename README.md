# InstallTracker

[Tiếng Việt](README.vi.md) · [0.2 upgrade](docs/upgrade.md) · [Discord and Explorer check](docs/discord.md) · [0.1 test evidence](docs/validation.md) · [Implementation](docs/design.md) · [Apache-2.0](LICENSE)

An on-demand Windows x64 installation observer with a Vietnamese desktop interface. Open an EXE or MSI in the app or register an optional per-user Explorer command. Review the file and choose whether to record. After the capture you can inspect the evidence, reopen local history, rescan known objects, or export offline reports.

**Evaluation build for isolated Windows VMs only.** No production release or signing certificate. The negative registry test is still failing. A write attempted through a read-only key returns access denied to the fixture, yet the tested event sources did not report that call. This limitation is visible in the reports. Existing services, other installers, and activities after a restart can also escape attribution.

## Try it in a disposable Windows VM

1. Extract the evaluation archive to a directory you control and compare the executable's SHA-256 with the build evidence.
2. Start InstallTracker.exe under a standard interactive desktop account. Keep Windows security controls enabled. The app refuses an elevated desktop launch. A dedicated collector requests elevation after confirmation.
3. Select a synthetic test installer using **Chọn tệp…**. The optional **Thêm menu** command registers a classic Explorer action. **Gỡ menu** removes it.
4. Review the information and use **Theo dõi và cài đặt**. This executes the file on that Windows system. The observer does not isolate the program.
5. Use **Dừng và lưu** to stop recording while the installer continues. Check partial results, product registration, and the evidence for each change. **Lịch sử…** opens a local .itdb file. **Quét lại** checks known paths and MSI registrations. **Xuất báo cáo…** offers a redacted preview and local HTML, JSON, and CSV exports.

The data directory defaults to %LOCALAPPDATA%\InstallTracker. Keep the executable in a stable location while the Explorer command is registered. Remove the command before deleting the executable. History and exported copies are separate. The observer does not remove files belonging to installed software.

## Build and verify

Use an x64 Windows VM with Visual Studio Desktop development with C++, the Windows SDK and PowerShell 7. The app uses C++20, the static MSVC runtime and inbox Windows libraries. No NuGet or other application package dependencies are required. The verification build also compiles an x86 fixture. Check [the contributor guide](CONTRIBUTING.md) for test commands.

```powershell
./build.ps1
Get-FileHash ./bin/InstallTracker.exe -Algorithm SHA256
```

Windows CI uploads an **evaluation** binary even when behavioral checks fail, so that the exact binary can be inspected. Inspect the matching run and test matrix before use. No workflow creates releases, writes commits or retries itself.
