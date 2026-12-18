#pragma once

#include <string>

namespace prismshift {

// Hands the verified release package off to a detached helper that waits for
// the current process to exit, extracts the archive over `installDirectory`,
// and relaunches `executablePath`. The caller is expected to quit right after.
//
// Returns false (with `error` filled in) when the helper could not be started;
// the caller should keep running in that case.
bool LaunchUpdateInstall(const std::wstring& packagePath,
                         const std::wstring& installDirectory,
                         const std::wstring& executablePath,
                         std::wstring& error);

} // namespace prismshift
