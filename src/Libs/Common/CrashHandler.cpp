#define _CRT_SECURE_NO_WARNINGS
#include "CrashHandler.h"

#include <windows.h>
#include <dbghelp.h>
#include <stdio.h>
#include <stdlib.h>
#include <crtdbg.h>

typedef BOOL(WINAPI* MiniDumpWriteDumpFn)(
    HANDLE, DWORD, HANDLE, MINIDUMP_TYPE,
    PMINIDUMP_EXCEPTION_INFORMATION,
    PMINIDUMP_USER_STREAM_INFORMATION,
    PMINIDUMP_CALLBACK_INFORMATION);

typedef BOOL(WINAPI* SymInitializeFn)(HANDLE, PCSTR, BOOL);
typedef DWORD(WINAPI* SymSetOptionsFn)(DWORD);
typedef BOOL(WINAPI* SymCleanupFn)(HANDLE);
typedef BOOL(WINAPI* StackWalk64Fn)(
    DWORD, HANDLE, HANDLE, LPSTACKFRAME64, PVOID,
    PREAD_PROCESS_MEMORY_ROUTINE64,
    PFUNCTION_TABLE_ACCESS_ROUTINE64,
    PGET_MODULE_BASE_ROUTINE64,
    PTRANSLATE_ADDRESS_ROUTINE64);
typedef BOOL(WINAPI* SymFromAddrFn)(HANDLE, DWORD64, PDWORD64, PSYMBOL_INFO);
typedef BOOL(WINAPI* SymGetLineFromAddr64Fn)(HANDLE, DWORD64, PDWORD, PIMAGEHLP_LINE64);
typedef PVOID(WINAPI* SymFunctionTableAccess64Fn)(HANDLE, DWORD64);
typedef DWORD64(WINAPI* SymGetModuleBase64Fn)(HANDLE, DWORD64);

namespace {
static char g_serviceName[64] = "GoonZuServer";
static char g_exeDir[MAX_PATH] = ".";
static volatile LONG g_dumpInProgress = 0;

static const char* ExceptionCodeName(DWORD code) {
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION:         return "ACCESS_VIOLATION";
    case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:    return "ARRAY_BOUNDS_EXCEEDED";
    case EXCEPTION_BREAKPOINT:               return "BREAKPOINT";
    case EXCEPTION_DATATYPE_MISALIGNMENT:    return "DATATYPE_MISALIGNMENT";
    case EXCEPTION_FLT_DIVIDE_BY_ZERO:       return "FLT_DIVIDE_BY_ZERO";
    case EXCEPTION_ILLEGAL_INSTRUCTION:      return "ILLEGAL_INSTRUCTION";
    case EXCEPTION_IN_PAGE_ERROR:            return "IN_PAGE_ERROR";
    case EXCEPTION_INT_DIVIDE_BY_ZERO:       return "INT_DIVIDE_BY_ZERO";
    case EXCEPTION_INVALID_DISPOSITION:      return "INVALID_DISPOSITION";
    case EXCEPTION_NONCONTINUABLE_EXCEPTION: return "NONCONTINUABLE_EXCEPTION";
    case EXCEPTION_PRIV_INSTRUCTION:         return "PRIV_INSTRUCTION";
    case EXCEPTION_STACK_OVERFLOW:           return "STACK_OVERFLOW";
    default:                                 return "UNKNOWN";
    }
}

static void WriteStackTrace(HMODULE hDbgHelp, FILE* fp, PCONTEXT ctx) {
    if (!fp || !ctx || !hDbgHelp) return;

    auto pSymSetOptions = (SymSetOptionsFn)GetProcAddress(hDbgHelp, "SymSetOptions");
    auto pSymInitialize = (SymInitializeFn)GetProcAddress(hDbgHelp, "SymInitialize");
    auto pSymCleanup = (SymCleanupFn)GetProcAddress(hDbgHelp, "SymCleanup");
    auto pStackWalk64 = (StackWalk64Fn)GetProcAddress(hDbgHelp, "StackWalk64");
    auto pSymFromAddr = (SymFromAddrFn)GetProcAddress(hDbgHelp, "SymFromAddr");
    auto pSymGetLine = (SymGetLineFromAddr64Fn)GetProcAddress(hDbgHelp, "SymGetLineFromAddr64");
    auto pSymFTA = (SymFunctionTableAccess64Fn)GetProcAddress(hDbgHelp, "SymFunctionTableAccess64");
    auto pSymGMB = (SymGetModuleBase64Fn)GetProcAddress(hDbgHelp, "SymGetModuleBase64");

    if (!pStackWalk64 || !pSymFTA || !pSymGMB) {
        fprintf(fp, "StackWalk64 unavailable in dbghelp.dll\n");
        return;
    }

    HANDLE hProc = GetCurrentProcess();
    HANDLE hThread = GetCurrentThread();
    BOOL symOk = FALSE;
    if (pSymSetOptions && pSymInitialize) {
        pSymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES);
        symOk = pSymInitialize(hProc, g_exeDir, TRUE);
    }

    CONTEXT copyCtx = *ctx;
    STACKFRAME64 frame;
    ZeroMemory(&frame, sizeof(frame));
#ifdef _M_IX86
    DWORD machine = IMAGE_FILE_MACHINE_I386;
    frame.AddrPC.Offset = copyCtx.Eip;
    frame.AddrPC.Mode = AddrModeFlat;
    frame.AddrFrame.Offset = copyCtx.Ebp;
    frame.AddrFrame.Mode = AddrModeFlat;
    frame.AddrStack.Offset = copyCtx.Esp;
    frame.AddrStack.Mode = AddrModeFlat;
#else
    DWORD machine = IMAGE_FILE_MACHINE_AMD64;
    frame.AddrPC.Offset = copyCtx.Rip;
    frame.AddrPC.Mode = AddrModeFlat;
    frame.AddrFrame.Offset = copyCtx.Rbp;
    frame.AddrFrame.Mode = AddrModeFlat;
    frame.AddrStack.Offset = copyCtx.Rsp;
    frame.AddrStack.Mode = AddrModeFlat;
#endif

    fprintf(fp, "\nStack Trace:\n");
    for (int depth = 0; depth < 64; ++depth) {
        if (!pStackWalk64(machine, hProc, hThread, &frame, &copyCtx, NULL, pSymFTA, pSymGMB, NULL))
            break;
        if (frame.AddrPC.Offset == 0)
            break;

        char symBuf[sizeof(SYMBOL_INFO) + MAX_SYM_NAME];
        ZeroMemory(symBuf, sizeof(symBuf));
        PSYMBOL_INFO pSym = (PSYMBOL_INFO)symBuf;
        pSym->SizeOfStruct = sizeof(SYMBOL_INFO);
        pSym->MaxNameLen = MAX_SYM_NAME;

        DWORD64 disp64 = 0;
        const char* symName = "<unknown>";
        if (symOk && pSymFromAddr && pSymFromAddr(hProc, frame.AddrPC.Offset, &disp64, pSym)) {
            symName = pSym->Name;
        }

        IMAGEHLP_LINE64 lineInfo;
        ZeroMemory(&lineInfo, sizeof(lineInfo));
        lineInfo.SizeOfStruct = sizeof(IMAGEHLP_LINE64);
        DWORD dispLine = 0;
#ifdef _M_X64
        const char* addrFmtLine = "  #%02d 0x%016llX %s + 0x%llX (%s:%lu)\n";
        const char* addrFmtNoLine = "  #%02d 0x%016llX %s + 0x%llX\n";
#else
        const char* addrFmtLine = "  #%02d 0x%08llX %s + 0x%llX (%s:%lu)\n";
        const char* addrFmtNoLine = "  #%02d 0x%08llX %s + 0x%llX\n";
#endif
        if (symOk && pSymGetLine && pSymGetLine(hProc, frame.AddrPC.Offset, &dispLine, &lineInfo)) {
            fprintf(fp, addrFmtLine,
                    depth, (unsigned long long)frame.AddrPC.Offset,
                    symName, (unsigned long long)disp64,
                    lineInfo.FileName, (unsigned long)lineInfo.LineNumber);
        } else {
            fprintf(fp, addrFmtNoLine,
                    depth, (unsigned long long)frame.AddrPC.Offset,
                    symName, (unsigned long long)disp64);
        }
    }

    if (symOk && pSymCleanup) {
        pSymCleanup(hProc);
    }
}

static LONG WINAPI GoonZuUnhandledExceptionFilter(EXCEPTION_POINTERS* pExInfo) {
    if (InterlockedCompareExchange(&g_dumpInProgress, 1, 0) != 0) {
        return EXCEPTION_EXECUTE_HANDLER;
    }

    SYSTEMTIME st;
    GetLocalTime(&st);
    DWORD pid = GetCurrentProcessId();
    DWORD tid = GetCurrentThreadId();

    char dumpDir[MAX_PATH];
    _snprintf(dumpDir, sizeof(dumpDir), "%s\\CrashDumps", g_exeDir);
    dumpDir[sizeof(dumpDir) - 1] = '\0';
    CreateDirectoryA(dumpDir, NULL);

    char basePath[MAX_PATH];
    _snprintf(basePath, sizeof(basePath), "%s\\%s_%04u%02u%02u_%02u%02u%02u_PID%lu",
              dumpDir, g_serviceName,
              st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
              (unsigned long)pid);
    basePath[sizeof(basePath) - 1] = '\0';

    char dmpPath[MAX_PATH];
    char txtPath[MAX_PATH];
    _snprintf(dmpPath, sizeof(dmpPath), "%s.dmp", basePath);
    _snprintf(txtPath, sizeof(txtPath), "%s.crash.txt", basePath);
    dmpPath[sizeof(dmpPath) - 1] = '\0';
    txtPath[sizeof(txtPath) - 1] = '\0';

    HMODULE hDbgHelp = LoadLibraryA("dbghelp.dll");
    BOOL wroteDump = FALSE;

    if (hDbgHelp) {
        auto pMiniDump = (MiniDumpWriteDumpFn)GetProcAddress(hDbgHelp, "MiniDumpWriteDump");
        if (pMiniDump) {
            HANDLE hFile = CreateFileA(dmpPath, GENERIC_WRITE, FILE_SHARE_READ, NULL,
                                       CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
            if (hFile != INVALID_HANDLE_VALUE) {
                MINIDUMP_EXCEPTION_INFORMATION mei;
                mei.ThreadId = tid;
                mei.ExceptionPointers = pExInfo;
                mei.ClientPointers = FALSE;

                MINIDUMP_TYPE dumpType = (MINIDUMP_TYPE)(
                    MiniDumpWithDataSegs |
                    MiniDumpWithHandleData |
                    MiniDumpWithThreadInfo |
                    MiniDumpWithIndirectlyReferencedMemory);

                wroteDump = pMiniDump(GetCurrentProcess(), pid, hFile, dumpType,
                                      pExInfo ? &mei : NULL, NULL, NULL);
                CloseHandle(hFile);
            }
        }
    }

    FILE* fp = fopen(txtPath, "w");
    DWORD exCode = (pExInfo && pExInfo->ExceptionRecord) ? pExInfo->ExceptionRecord->ExceptionCode : 0;
    PVOID exAddr = (pExInfo && pExInfo->ExceptionRecord) ? pExInfo->ExceptionRecord->ExceptionAddress : NULL;
    if (fp) {
        fprintf(fp, "Service: %s\n", g_serviceName);
        fprintf(fp, "Timestamp: %04u-%02u-%02u %02u:%02u:%02u.%03u\n",
                st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
        fprintf(fp, "PID: %lu  TID: %lu\n", (unsigned long)pid, (unsigned long)tid);
        fprintf(fp, "ExceptionCode: 0x%08lX (%s)\n", (unsigned long)exCode, ExceptionCodeName(exCode));
        fprintf(fp, "ExceptionAddress: 0x%p\n", exAddr);
        fprintf(fp, "MiniDumpWritten: %s (%s)\n", wroteDump ? "YES" : "NO", dmpPath);

        if (pExInfo && pExInfo->ContextRecord) {
#ifdef _M_IX86
            PCONTEXT c = pExInfo->ContextRecord;
            fprintf(fp, "Registers (x86): EIP=0x%08lX ESP=0x%08lX EBP=0x%08lX EAX=0x%08lX EBX=0x%08lX ECX=0x%08lX EDX=0x%08lX ESI=0x%08lX EDI=0x%08lX\n",
                    c->Eip, c->Esp, c->Ebp, c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi);
#elif defined(_M_X64)
            PCONTEXT c = pExInfo->ContextRecord;
            fprintf(fp, "Registers (x64): RIP=0x%016llX RSP=0x%016llX RBP=0x%016llX RAX=0x%016llX RBX=0x%016llX RCX=0x%016llX RDX=0x%016llX RSI=0x%016llX RDI=0x%016llX\n",
                    (unsigned long long)c->Rip, (unsigned long long)c->Rsp, (unsigned long long)c->Rbp,
                    (unsigned long long)c->Rax, (unsigned long long)c->Rbx, (unsigned long long)c->Rcx,
                    (unsigned long long)c->Rdx, (unsigned long long)c->Rsi, (unsigned long long)c->Rdi);
            fprintf(fp, "                 R8 =0x%016llX R9 =0x%016llX R10=0x%016llX R11=0x%016llX R12=0x%016llX R13=0x%016llX R14=0x%016llX R15=0x%016llX\n",
                    (unsigned long long)c->R8, (unsigned long long)c->R9, (unsigned long long)c->R10,
                    (unsigned long long)c->R11, (unsigned long long)c->R12, (unsigned long long)c->R13,
                    (unsigned long long)c->R14, (unsigned long long)c->R15);
#endif
            WriteStackTrace(hDbgHelp, fp, pExInfo->ContextRecord);
        }
        fclose(fp);
    }

    fprintf(stderr, "[CrashHandler] Unhandled exception 0x%08lX (%s) -> wrote %s and %s\n",
            (unsigned long)exCode, ExceptionCodeName(exCode), dmpPath, txtPath);
    fflush(stderr);

    if (hDbgHelp) {
        FreeLibrary(hDbgHelp);
    }

    return EXCEPTION_EXECUTE_HANDLER;
}

static void GoonZuInvalidParameterHandler(const wchar_t*, const wchar_t*, const wchar_t*, unsigned int, uintptr_t) {
    RaiseException(EXCEPTION_INVALID_HANDLE, 0, 0, NULL);
}

static void GoonZuPureCallHandler() {
    RaiseException(EXCEPTION_NONCONTINUABLE_EXCEPTION, 0, 0, NULL);
}
} // namespace

void InstallCrashHandler(const char* serviceName) {
    if (serviceName && serviceName[0]) {
        _snprintf(g_serviceName, sizeof(g_serviceName), "%s", serviceName);
        g_serviceName[sizeof(g_serviceName) - 1] = '\0';
    }

    if (GetModuleFileNameA(NULL, g_exeDir, sizeof(g_exeDir)) > 0) {
        char* lastSlash = strrchr(g_exeDir, '\\');
        if (lastSlash) {
            *lastSlash = '\0';
        }
    }

    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    SetUnhandledExceptionFilter(GoonZuUnhandledExceptionFilter);
    _set_invalid_parameter_handler(GoonZuInvalidParameterHandler);
    _set_purecall_handler(GoonZuPureCallHandler);
}
