# How the observer works

The desktop and elevated collector are separate processes of one x64 executable. Native C++20 keeps the application independent of additional desktop runtimes. Windows supplies the ETW decoder, shell, signature, installer and SQLite APIs. There is no bundled third-party package graph to restore.

## Capture

The desktop holds a read handle while inspecting a candidate, refuses its own file by identity, verifies the selected identity again at launch, and uses the ordinary shell action. It never asks the elevated process to launch a selected program. A local, message-mode named pipe rejects remote clients and checks the helper PID and peer image. The collector uses a named ETW session and never stops a pre-existing session of the same name.

Before launch, a short-lived probe creates a marked temporary file and a volatile registry value. A real process start, file event and successful registry event must be seen. The preflight evidence is excluded. A missing network provider requires explicit consent to partial capture. Provider enablement does not prove every protocol is observable.

| Source | Selection | Evidence and limits |
|---|---|---|
| Microsoft-Windows-Kernel-Process | Start and stop | Process ID plus creation time from the actual process handle. Parent must be live at child start. The model retains the attribution of children after the parent exits. |
| Microsoft-Windows-Kernel-File | Open, create, write, close, delete, rename and operation completion | Joins file objects and operation IDs, then rechecks local paths. A fallback for writes uses matching file keys scoped to an observed process lifetime. This is indirect evidence, excluded from verified size totals. A successful open alone is insufficient. Missing completion remains uncertain. |
| Microsoft-Windows-Kernel-Registry | Create, open, set, delete and close | Joins key objects to earlier names. Does not store value payloads. Some rejected API calls never showed up during tests. |
| Microsoft-Windows-Kernel-Network | TCP, UDP, IPv4 and IPv6 | Uses payload PID and endpoints. Reports observed traffic, not URLs or payloads. Retransmit events are excluded. |

All four providers use manifest events and TDH field lookup. Write and close layouts are checked against TDH before using offsets. The optimized file completion path requires version 0, a 64-bit header and the expected payload length. The comparison executable additionally checks classic registry operation 14. The production binary never switches silently between schemas.

The application uses a 30-second readiness deadline after the elevation prompt, a bounded in-memory queue, a short reordering window, 64 ancestry levels and a single stop transition. The normal limit is 60 minutes or 512 MiB. The user may extend to 120 minutes. A separate 60,000-row or estimated 48 MiB observation limit can stop a session earlier. Collection limits and missing events are distinct indicators. The app never kills the target.

Each worker has a bounded role. The callback decodes events into a limited queue. A single ordered consumer maintains process and request lifetimes. The pipe writer accepts batches on a separate queue. The GUI worker handles incoming messages and schedules at most one asynchronous SQLite transaction at a time. See [queue budgets and counters](capture.md).

A short-lived elevated collector reads local Task Scheduler folders, including hidden tasks, before and after tracing. The comparison uses transient hashes of task XML. It reports task paths and counts, omits task contents and suppresses claims of creation or removal when the required baseline or final inventory is incomplete.

## Evidence

The SQLite file uses a versioned header and length-prefixed Unicode row fields. Batches commit periodically. A normal final transaction replaces the provisional observations with the reconciled report. A crash may leave only committed batches. A bounded startup check looks for interrupted sessions in the selected history directory. Reopening history does not restart monitoring. A later rescan saves a separate copy. History files are local and should only be opened from trusted sources.

The before and after inventories cover selected startup keys, PATH entries, services, task registration, firewall rules, startup directory entries and uninstall registrations. A difference alone does not identify a writer. MSI checks query product registration, locally installed component paths and component clients. They do not assign all service activity to the current package. Network traffic, attempted writes and net file growth use different units.

The observer checks known local paths without intentionally walking reparse points or recalling offline files. It does not scan entire volumes. Old file sizes generally remain unknown unless a baseline was selected or the file was newly created. The table is an evidence list and supports search. It is not a complete installer dependency graph.

## Build and update notes

The application embeds an asInvoker manifest. The separate setup bootstrapper embeds a requireAdministrator manifest and stages a fixed per-machine MSI in a unique directory with restricted access under Program Files. Shell elevation, scaling, control appearance and long path behavior need interactive Windows 11 verification. The verification workflow pins the checkout and artifact actions to full commits. The hosted Windows image and system libraries can change independently. The build uses the MSVC toolchain supplied by the image, so binary reproducibility across different image versions is not guaranteed. Rebuild and verify after compiler or Windows changes. See the test record for the actual image, timings and open issues.

Technical references include [StartTraceW](https://learn.microsoft.com/windows/win32/api/evntrace/nf-evntrace-starttracew), [TDH](https://learn.microsoft.com/windows/win32/api/tdh/nf-tdh-tdhgetproperty), [WinVerifyTrust](https://learn.microsoft.com/windows/win32/api/wintrust/nf-wintrust-winverifytrust), [named pipe access checks](https://learn.microsoft.com/windows/win32/ipc/named-pipe-security-and-access-rights) and [MSI component paths](https://learn.microsoft.com/windows/win32/api/msi/nf-msi-msigetcomponentpathw).
