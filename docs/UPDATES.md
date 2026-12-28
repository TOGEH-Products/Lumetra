# Update checks and release packages

## Current behavior

Update checks use the public GitHub Releases API for the single configured repository and the stable `/releases/latest` endpoint. Prereleases and draft releases are rejected. Versions are compared using semantic-version precedence. Automatic checks are enabled by default and are attempted no more than once per 24 hours, but remain disabled until a release owner and repository are configured; Settings also offers a manual check and records the last successful check. The left rail's **Updates** card shows the current version, the check state, and a one-click check/update action.

The network requests run on a worker thread with bounded WinHTTP timeouts. Network and metadata errors do not stop normal application use. The update notice can be dismissed for the current session; each dismissal is counted, and once the count crosses a small threshold Lumetra quietly downloads and verifies the package and offers a restart prompt (see **Applying an update** below). Release notes are available from the notice and are remembered after **Got It**. If the installed version changes, Lumetra requests notes for that exact stable version and shows them once.

## Configure the official repository

The canonical public repository is `TOGEH-Products/Lumetra`. Update checking and downloads are disabled when the release owner or repository is empty, so release builds bake the identifiers in at CMake configure time:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DLUMETRA_GITHUB_OWNER=YOUR_OWNER `
  -DLUMETRA_GITHUB_REPO=YOUR_REPOSITORY
```

`build.bat` passes these identifiers automatically. They are public identifiers, not credentials. Do not add a token or secret to the application. The owner and repository values are restricted to URL-safe name characters.

## Expected release package

The updater accepts only a package named `Lumetra-<semantic-version>-win-x64.zip`, served from the configured repository's GitHub Releases URL. The release API must expose an SHA-256 asset digest and exact package size. The download is limited to 500 MiB, must be a ZIP file, and is written under the current user's `Downloads\Lumetra` folder. Interrupted or invalid downloads are discarded.

SHA-256 detects transfer/file corruption and confirms the package matches the digest GitHub publishes for the release; it does **not** authenticate the publisher when both the package and digest come from an unsigned release. The current build does not verify Authenticode or another trusted publisher signature.

## Applying an update

An available update is never forced. The notice offers **Download**, **What's New**, and **Later**; dismissing it (or pressing Escape) increments a persisted strike counter. Once the counter reaches the threshold (three dismissals), the next check quietly downloads and SHA-256-verifies the package in the background and then shows a **Restart to finish updating** prompt.

Clicking **Restart Now** writes a small PowerShell helper to `%TEMP%`, starts it detached, and quits Lumetra. The helper waits for Lumetra to exit, extracts the verified archive over the install folder (retrying while Windows still holds the old binaries), relaunches `Lumetra.exe`, and deletes itself. Nothing is applied without that click — there is no silent background install, and no elevation is requested. The helper and package are only ever used after the SHA-256 check above has passed.

## Test coverage and release prerequisites

`LumetraUpdateTests` covers semantic-version precedence, malformed versions, stable/prerelease metadata, release URL allowlisting, matching release notes, and missing/invalid SHA-256 metadata. It is run by Windows CI with CTest. Tagged pushes additionally package `Lumetra-<version>-win-x64.zip` and attach it to that GitHub release.

| Scenario | Current coverage/status |
|---|---|
| Current version / newer stable / prerelease | Version and stable-metadata unit tests |
| Offline, timeout, API failure | Bounded WinHTTP path; requires integration testing against a configured repository/network |
| Invalid release metadata or unexpected asset | Metadata validation unit tests |
| Interrupted download or invalid checksum | Partial files are discarded; requires integration testing |
| Invalid signature | No signature verifier is configured; SHA-256 integrity only |
| Successful installation or rollback | Applied on user-confirmed restart via a detached helper; rollback is not implemented |
| First launch after updating / repeated notes | Registry state tracks the last run, notes acknowledged, and the dismissal strike count; exercise with signed test releases before enabling production update distribution |

Before enabling public update checks widely, confirm the official repository, publish the exact asset naming/digest convention, and test the full HTTP and install flow from a clean Windows installation.
