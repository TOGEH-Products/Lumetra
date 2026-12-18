#include "updates/UpdateInstaller.h"

#include "utilities/Logger.h"

#include <windows.h>

#include <cstring>
#include <filesystem>
#include <string>

namespace prismshift {
namespace {

// PowerShell helper: waits for Lumetra to exit, expands the SHA-256-verified
// archive over the install folder (retrying while the old binaries are still
// locked by the OS), relaunches the app, then removes itself.
constexpr const char* kApplyScript = R"PS(
param(
  [int]$WaitPid,
  [string]$Zip,
  [string]$Dest,
  [string]$Exe
)
$ErrorActionPreference = 'SilentlyContinue'
for ($i = 0; $i -lt 900; $i++) {
  if (-not (Get-Process -Id $WaitPid -ErrorAction SilentlyContinue)) { break }
  Start-Sleep -Milliseconds 200
}
Start-Sleep -Milliseconds 700
$staging = Join-Path $env:TEMP ('LumetraUpdate_' + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $staging -Force | Out-Null
Expand-Archive -LiteralPath $Zip -DestinationPath $staging -Force
$entries = @(Get-ChildItem -LiteralPath $staging -Force)
if ($entries.Count -eq 1 -and $entries[0].PSIsContainer) {
  $source = $entries[0].FullName
} else {
  $source = $staging
}
for ($i = 0; $i -lt 40; $i++) {
  Copy-Item -Path (Join-Path $source '*') -Destination $Dest -Recurse -Force
  if ($?) { break }
  Start-Sleep -Milliseconds 300
}
Remove-Item -LiteralPath $staging -Recurse -Force
if (Test-Path -LiteralPath $Exe) { Start-Process -FilePath $Exe }
Remove-Item -LiteralPath $MyInvocation.MyCommand.Path -Force
)PS";

std::wstring GetTempDirectory() {
    wchar_t buffer[MAX_PATH] = {};
    const DWORD length = GetTempPathW(MAX_PATH, buffer);
    if (length == 0) return {};
    return std::wstring(buffer, length);
}

bool WriteScript(const std::wstring& path, std::wstring& error) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                              CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        error = L"Could not create the temporary update helper script.";
        return false;
    }
    const DWORD size = static_cast<DWORD>(std::strlen(kApplyScript));
    DWORD written = 0;
    const BOOL ok = WriteFile(file, kApplyScript, size, &written, nullptr);
    CloseHandle(file);
    if (!ok || written != size) {
        DeleteFileW(path.c_str());
        error = L"Could not write the temporary update helper script.";
        return false;
    }
    return true;
}

std::wstring Quote(const std::wstring& value) {
    return L"\"" + value + L"\"";
}

} // namespace

bool LaunchUpdateInstall(const std::wstring& packagePath,
                         const std::wstring& installDirectory,
                         const std::wstring& executablePath,
                         std::wstring& error) {
    if (packagePath.empty() || installDirectory.empty() ||
        executablePath.empty()) {
        error = L"The update package could not be located.";
        return false;
    }
    if (GetFileAttributesW(packagePath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        error = L"The verified update package is no longer available.";
        return false;
    }

    const std::wstring tempDirectory = GetTempDirectory();
    if (tempDirectory.empty()) {
        error = L"Windows did not report a temporary folder.";
        return false;
    }
    const std::filesystem::path scriptPath =
        std::filesystem::path(tempDirectory) /
        (L"lumetra-apply-" + std::to_wstring(GetCurrentProcessId()) + L".ps1");
    if (!WriteScript(scriptPath.wstring(), error)) return false;

    const std::wstring command =
        L"powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass "
        L"-WindowStyle Hidden -File " +
        Quote(scriptPath.wstring()) + L" -WaitPid " +
        std::to_wstring(GetCurrentProcessId()) + L" -Zip " +
        Quote(packagePath) + L" -Dest " + Quote(installDirectory) + L" -Exe " +
        Quote(executablePath);

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    std::wstring mutableCommand = command;
    const BOOL created = CreateProcessW(
        nullptr, mutableCommand.data(), nullptr, nullptr, FALSE,
        CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process);
    if (!created) {
        DeleteFileW(scriptPath.c_str());
        error = L"Windows could not start the update helper (error " +
                std::to_wstring(GetLastError()) + L").";
        Logger::Warn(L"Failed to launch the update helper process.");
        return false;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    Logger::Info(
        L"Launched the detached update helper; Lumetra will restart after exit.");
    return true;
}

} // namespace prismshift
