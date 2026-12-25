# Contributing

Use a separate branch and a disposable Windows VM. Build from a clean tree with the Desktop C++ workload, an x64 and x86 compiler, the Windows SDK and PowerShell 7. Use WiX Toolset 3.14 for the optional -Package build. The app links the C++ runtime statically. The tests use the Windows Installer and ETW administration APIs. Use synthetic data only.

```powershell
./build.ps1
./bin/model.exe
./bin/upgrade.exe
./bin/privilege.exe
./bin/relocate.exe
./bin/capture.exe
./tests/render.ps1
./bin/desktop.exe
./bin/windows.exe msi
./bin/windows.exe chain
./bin/windows.exe shared
./bin/windows.exe network
./bin/windows.exe fast
./bin/windows.exe lifecycle
./bin/windows.exe measure
./bin/windows.exe x86
./bin/windows.exe
./bin/compare.exe
python tests/policy.py
```

Run each command individually and retain its exit code. A failed registry denial check must remain visible. The comparison binary is a laboratory-only build using an extra classic registry source. The product does not enable it. The batch measurement uses a separate harness and omits the desktop UI. The test programs can install and remove their own MSI packages and register throwaway keys. Never run the test suite on a workstation with personal data. Restore the VM checkpoint between independent scenarios for release validation.

The portable model and policy tests also run without Windows.

```sh
g++ -std=c++20 -Wall -Wextra -Wno-missing-field-initializers -pedantic tests/model.cpp -o /tmp/it-model
/tmp/it-model
python3 tests/policy.py
```

For a change, report OS build, architecture, event format, expected observations and actual counts. Keep a failing reproducer with every fix. Do not submit logs containing user paths, raw ETW streams, dumps, tokens, certificates, or personal registry data.

CI is read-only. It tests changes to main, changes to the dedicated validation branch, and other pull requests to main. Documentation-only edits are ignored. Never trigger another run from inside a job. Stop a repair line on two attempts without improvement, an A–B–A oscillation or three fixes to one cause. Count every initiated remote run, including infrastructure retries, against eight per work batch. Preserve unresolved outcomes.
