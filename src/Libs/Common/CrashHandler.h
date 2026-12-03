#pragma once

// Installs process-wide unhandled exception MiniDump (.dmp) + PDB symbol stack-trace logging.
// Safe for both console and Win32 GUI server executables (never displays modal dialogs).
void InstallCrashHandler(const char* serviceName);
