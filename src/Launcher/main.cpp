#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#include "ncrypt.h"

#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "comctl32.lib")

namespace {

constexpr int IDC_EDIT_IP      = 101;
constexpr int IDC_EDIT_URL     = 102;
constexpr int IDC_CHK_WINDOWED = 103;
constexpr int IDC_BTN_UPDATE   = 104;
constexpr int IDC_BTN_PLAY     = 105;
constexpr int IDC_LBL_STATUS   = 106;
constexpr int IDC_PROGRESS     = 107;
constexpr UINT WM_LAUNCHER_PROGRESS = WM_APP + 1;
constexpr UINT WM_LAUNCHER_DONE     = WM_APP + 2;

struct PatchEntry {
    std::string path;
    long long   size;
    std::string sha256;
};

struct LauncherConfig {
    char serverIp[128];
    char patchUrl[512];
    char gameExe[260];
    bool windowed;
};

static char g_baseDir[MAX_PATH] = ".";
static char g_selfExePath[MAX_PATH] = "";
static HWND g_hwnd = NULL;
static HFONT g_font = NULL;
static volatile LONG g_busy = 0;

static void InitBaseDir() {
    if (GetModuleFileNameA(NULL, g_selfExePath, sizeof(g_selfExePath)) > 0) {
        std::string oldSelf = std::string(g_selfExePath) + ".old";
        DeleteFileA(oldSelf.c_str());

        strncpy(g_baseDir, g_selfExePath, sizeof(g_baseDir) - 1);
        g_baseDir[sizeof(g_baseDir) - 1] = '\0';
        char* slash = strrchr(g_baseDir, '\\');
        if (slash) *slash = '\0';
    }
}

static std::string JoinPath(const std::string& base, const std::string& rel) {
    std::string fixed = rel;
    for (size_t i = 0; i < fixed.size(); ++i) {
        if (fixed[i] == '/') fixed[i] = '\\';
    }
    while (!fixed.empty() && fixed[0] == '\\') fixed.erase(0, 1);
    return base + "\\" + fixed;
}

static void EnsureParentDirs(const std::string& filePath) {
    for (size_t i = 0; i < filePath.size(); ++i) {
        if (filePath[i] == '\\' && i > 2) {
            std::string sub = filePath.substr(0, i);
            CreateDirectoryA(sub.c_str(), NULL);
        }
    }
}

static LauncherConfig LoadConfig() {
    LauncherConfig cfg;
    std::string ini = std::string(g_baseDir) + "\\launcher.ini";
    GetPrivateProfileStringA("Server", "ServerIP", "127.0.0.1", cfg.serverIp, sizeof(cfg.serverIp), ini.c_str());
    GetPrivateProfileStringA("Server", "PatchURL", "http://127.0.0.1:8080/patch/manifest.json", cfg.patchUrl, sizeof(cfg.patchUrl), ini.c_str());
    GetPrivateProfileStringA("Server", "GameExe", "Goonzu_Client.exe", cfg.gameExe, sizeof(cfg.gameExe), ini.c_str());
    cfg.windowed = GetPrivateProfileIntA("Server", "Windowed", 1, ini.c_str()) != 0;
    return cfg;
}

static void SaveConfig(const LauncherConfig& cfg) {
    std::string ini = std::string(g_baseDir) + "\\launcher.ini";
    WritePrivateProfileStringA("Server", "ServerIP", cfg.serverIp, ini.c_str());
    WritePrivateProfileStringA("Server", "PatchURL", cfg.patchUrl, ini.c_str());
    WritePrivateProfileStringA("Server", "GameExe", cfg.gameExe, ini.c_str());
    WritePrivateProfileStringA("Server", "Windowed", cfg.windowed ? "1" : "0", ini.c_str());
}

static bool ApplyClientConfigs(const LauncherConfig& cfg) {
    std::string ipDat = std::string(g_baseDir) + "\\ServerIP.dat";
    if (!WriteEncryptedServerIpDat(ipDat.c_str(), cfg.serverIp)) {
        return false;
    }
    std::string fsTxt = std::string(g_baseDir) + "\\fullscreen.txt";
    FILE* fp = fopen(fsTxt.c_str(), "wb");
    if (fp) {
        fputc(cfg.windowed ? '0' : '1', fp);
        fclose(fp);
    }
    return true;
}

static bool ComputeFileSha256(const std::string& path, std::string& outHex) {
    HANDLE hFile = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (hFile == INVALID_HANDLE_VALUE) return false;

    BCRYPT_ALG_HANDLE hAlg = NULL;
    BCRYPT_HASH_HANDLE hHash = NULL;
    bool ok = false;

    if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, NULL, 0) == 0) {
        DWORD hashLen = 0, cbData = 0;
        if (BCryptGetProperty(hAlg, BCRYPT_HASH_LENGTH, reinterpret_cast<PUCHAR>(&hashLen), sizeof(DWORD), &cbData, 0) == 0 && hashLen == 32) {
            if (BCryptCreateHash(hAlg, &hHash, NULL, 0, NULL, 0, 0) == 0) {
                BYTE buf[65536];
                DWORD readBytes = 0;
                bool readOk = true;
                while (ReadFile(hFile, buf, sizeof(buf), &readBytes, NULL) && readBytes > 0) {
                    if (BCryptHashData(hHash, buf, readBytes, 0) != 0) {
                        readOk = false;
                        break;
                    }
                }
                BYTE digest[32];
                if (readOk && BCryptFinishHash(hHash, digest, sizeof(digest), 0) == 0) {
                    static const char hex[] = "0123456789abcdef";
                    outHex.resize(64);
                    for (int i = 0; i < 32; ++i) {
                        outHex[i * 2]     = hex[(digest[i] >> 4) & 0xF];
                        outHex[i * 2 + 1] = hex[digest[i] & 0xF];
                    }
                    ok = true;
                }
                BCryptDestroyHash(hHash);
            }
        }
        BCryptCloseAlgorithmProvider(hAlg, 0);
    }
    CloseHandle(hFile);
    return ok;
}

static std::wstring ToWide(const std::string& s) {
    if (s.empty()) return std::wstring();
    int needed = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, NULL, 0);
    std::wstring out(needed > 0 ? needed - 1 : 0, L'\0');
    if (needed > 1) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &out[0], needed);
    return out;
}

static bool HttpDownload(const std::string& url, std::string* outMemory, const std::string* outFilePath, std::string& errOut) {
    std::wstring wurl = ToWide(url);
    URL_COMPONENTS uc;
    ZeroMemory(&uc, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    wchar_t host[256] = {0};
    wchar_t path[2048] = {0};
    uc.lpszHostName = host;
    uc.dwHostNameLength = 256;
    uc.lpszUrlPath = path;
    uc.dwUrlPathLength = 2048;

    if (!WinHttpCrackUrl(wurl.c_str(), static_cast<DWORD>(wurl.size()), 0, &uc)) {
        errOut = "Invalid URL: " + url;
        return false;
    }

    HINTERNET hSession = WinHttpOpen(L"LuminaryLauncher/2.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) {
        errOut = "WinHttpOpen failed";
        return false;
    }
    WinHttpSetTimeouts(hSession, 4000, 4000, 10000, 30000);

    HINTERNET hConn = WinHttpConnect(hSession, host, uc.nPort, 0);
    if (!hConn) {
        WinHttpCloseHandle(hSession);
        errOut = "Connect failed: " + url;
        return false;
    }

    DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hReq = WinHttpOpenRequest(hConn, L"GET", path[0] ? path : L"/", NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!hReq) {
        WinHttpCloseHandle(hConn);
        WinHttpCloseHandle(hSession);
        errOut = "OpenRequest failed";
        return false;
    }

    bool success = false;
    HANDLE hOutFile = INVALID_HANDLE_VALUE;
    std::string tmpPath;

    if (WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(hReq, NULL)) {
        DWORD statusCode = 0, szStatus = sizeof(statusCode);
        WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &szStatus, WINHTTP_NO_HEADER_INDEX);
        if (statusCode == 200) {
            if (outFilePath) {
                EnsureParentDirs(*outFilePath);
                tmpPath = *outFilePath + ".tmp";
                hOutFile = CreateFileA(tmpPath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
            }
            if (!outFilePath || hOutFile != INVALID_HANDLE_VALUE) {
                success = true;
                BYTE buf[32768];
                DWORD avail = 0;
                while (WinHttpQueryDataAvailable(hReq, &avail) && avail > 0) {
                    DWORD toRead = avail > sizeof(buf) ? sizeof(buf) : avail;
                    DWORD readBytes = 0;
                    if (!WinHttpReadData(hReq, buf, toRead, &readBytes) || readBytes == 0) break;
                    if (outMemory) {
                        outMemory->append(reinterpret_cast<const char*>(buf), readBytes);
                    }
                    if (hOutFile != INVALID_HANDLE_VALUE) {
                        DWORD written = 0;
                        if (!WriteFile(hOutFile, buf, readBytes, &written, NULL) || written != readBytes) {
                            success = false;
                            break;
                        }
                    }
                }
            } else {
                errOut = "Failed writing temp file: " + tmpPath;
            }
        } else {
            char msg[64];
            _snprintf(msg, sizeof(msg), "HTTP %lu for %s", static_cast<unsigned long>(statusCode), url.c_str());
            errOut = msg;
        }
    } else {
        char msg[128];
        _snprintf(msg, sizeof(msg), "HTTP request error (%lu)", GetLastError());
        errOut = msg;
    }

    if (hOutFile != INVALID_HANDLE_VALUE) {
        CloseHandle(hOutFile);
        if (success && outFilePath) {
            if (g_selfExePath[0] && _stricmp(outFilePath->c_str(), g_selfExePath) == 0) {
                std::string oldSelf = *outFilePath + ".old";
                MoveFileExA(outFilePath->c_str(), oldSelf.c_str(), MOVEFILE_REPLACE_EXISTING);
            }
            if (!MoveFileExA(tmpPath.c_str(), outFilePath->c_str(), MOVEFILE_REPLACE_EXISTING)) {
                errOut = "Failed replacing target file: " + *outFilePath;
                success = false;
                DeleteFileA(tmpPath.c_str());
            }
        } else if (!tmpPath.empty()) {
            DeleteFileA(tmpPath.c_str());
        }
    }

    WinHttpCloseHandle(hReq);
    WinHttpCloseHandle(hConn);
    WinHttpCloseHandle(hSession);
    return success;
}

static bool ExtractJsonString(const std::string& obj, const char* key, std::string& out) {
    std::string pat = std::string("\"") + key + "\"";
    size_t pos = obj.find(pat);
    if (pos == std::string::npos) return false;
    pos = obj.find(':', pos + pat.size());
    if (pos == std::string::npos) return false;
    size_t q1 = obj.find('"', pos + 1);
    if (q1 == std::string::npos) return false;
    std::string val;
    for (size_t i = q1 + 1; i < obj.size(); ++i) {
        if (obj[i] == '\\' && i + 1 < obj.size()) {
            val.push_back(obj[++i]);
        } else if (obj[i] == '"') {
            out = val;
            return true;
        } else {
            val.push_back(obj[i]);
        }
    }
    return false;
}

static bool ExtractJsonNumber(const std::string& obj, const char* key, long long& out) {
    std::string pat = std::string("\"") + key + "\"";
    size_t pos = obj.find(pat);
    if (pos == std::string::npos) return false;
    pos = obj.find(':', pos + pat.size());
    if (pos == std::string::npos) return false;
    ++pos;
    while (pos < obj.size() && (obj[pos] == ' ' || obj[pos] == '\t')) ++pos;
    char* endp = nullptr;
    out = _strtoi64(obj.c_str() + pos, &endp, 10);
    return endp != (obj.c_str() + pos);
}

static bool IsSafeDeletePath(const std::string& relPath) {
    if (relPath.empty()) return false;
    if (relPath.find("..") != std::string::npos) return false;
    if (relPath.find(':') != std::string::npos) return false;
    if (relPath[0] == '/' || relPath[0] == '\\') return false;
    if (_stricmp(relPath.c_str(), "LuminaryLauncher.exe") == 0) return false;
    if (_stricmp(relPath.c_str(), "Goonzu_Client.exe") == 0) return false;
    if (_stricmp(relPath.c_str(), "launcher.ini") == 0) return false;
    return true;
}

static bool ParseManifest(const std::string& jsonText, std::vector<PatchEntry>& entries, std::vector<std::string>& deleteFiles) {
    entries.clear();
    deleteFiles.clear();

    size_t delPos = jsonText.find("\"delete_files\"");
    if (delPos != std::string::npos) {
        size_t delBracket = jsonText.find('[', delPos);
        size_t delEnd = (delBracket != std::string::npos) ? jsonText.find(']', delBracket) : std::string::npos;
        if (delBracket != std::string::npos && delEnd != std::string::npos) {
            size_t j = delBracket + 1;
            while (j < delEnd) {
                if (jsonText[j] == '"') {
                    std::string val;
                    ++j;
                    while (j < delEnd) {
                        if (jsonText[j] == '\\' && j + 1 < delEnd) {
                            val.push_back(jsonText[++j]);
                        } else if (jsonText[j] == '"') {
                            if (IsSafeDeletePath(val)) {
                                deleteFiles.push_back(val);
                            }
                            break;
                        } else {
                            val.push_back(jsonText[j]);
                        }
                        ++j;
                    }
                }
                ++j;
            }
        }
    }

    size_t arrPos = jsonText.find("\"files\"");
    if (arrPos == std::string::npos) return false;
    size_t bracket = jsonText.find('[', arrPos);
    if (bracket == std::string::npos) return false;

    size_t i = bracket + 1;
    while (i < jsonText.size()) {
        if (jsonText[i] == ']') break;
        if (jsonText[i] == '{') {
            size_t end = jsonText.find('}', i + 1);
            if (end == std::string::npos) break;
            std::string obj = jsonText.substr(i, end - i + 1);
            PatchEntry e;
            e.size = 0;
            if (ExtractJsonString(obj, "path", e.path) && ExtractJsonString(obj, "sha256", e.sha256)) {
                ExtractJsonNumber(obj, "size", e.size);
                // Reject path traversal
                if (e.path.find("..") == std::string::npos) {
                    entries.push_back(e);
                }
            }
            i = end + 1;
        } else {
            ++i;
        }
    }
    return true;
}

static std::string BaseFilesUrl(const std::string& manifestUrl) {
    size_t slash = manifestUrl.rfind('/');
    std::string base = (slash == std::string::npos) ? manifestUrl : manifestUrl.substr(0, slash);
    return base + "/files/";
}

static void ReportStatus(int pct, const std::string& msg, bool cli) {
    if (cli) {
        printf("[%3d%%] %s\n", pct, msg.c_str());
        fflush(stdout);
    } else if (g_hwnd) {
        char* copy = _strdup(msg.c_str());
        PostMessageA(g_hwnd, WM_LAUNCHER_PROGRESS, static_cast<WPARAM>(pct), reinterpret_cast<LPARAM>(copy));
    }
}

static bool RunPatchCycle(const LauncherConfig& cfg, std::string& summary, bool cli) {
    ReportStatus(5, "Fetching patch manifest...", cli);
    std::string manifestJson;
    std::string err;
    if (!HttpDownload(cfg.patchUrl, &manifestJson, nullptr, err)) {
        summary = "Manifest error: " + err;
        return false;
    }

    std::vector<PatchEntry> entries;
    std::vector<std::string> deleteFiles;
    if (!ParseManifest(manifestJson, entries, deleteFiles)) {
        summary = "Invalid patch manifest JSON";
        return false;
    }

    std::vector<PatchEntry> needed;
    for (size_t i = 0; i < entries.size(); ++i) {
        std::string localPath = JoinPath(g_baseDir, entries[i].path);
        std::string localHash;
        if (!ComputeFileSha256(localPath, localHash) || _stricmp(localHash.c_str(), entries[i].sha256.c_str()) != 0) {
            needed.push_back(entries[i]);
        }
    }

    if (!needed.empty()) {
        std::string filesBase = BaseFilesUrl(cfg.patchUrl);
        for (size_t i = 0; i < needed.size(); ++i) {
            int pct = 10 + static_cast<int>((i * 80) / needed.size());
            ReportStatus(pct, "Downloading " + needed[i].path + "...", cli);

            std::string localPath = JoinPath(g_baseDir, needed[i].path);
            std::string dlErr;
            if (!HttpDownload(filesBase + needed[i].path, nullptr, &localPath, dlErr)) {
                summary = "Download failed (" + needed[i].path + "): " + dlErr;
                return false;
            }
            std::string newHash;
            if (!ComputeFileSha256(localPath, newHash) || _stricmp(newHash.c_str(), needed[i].sha256.c_str()) != 0) {
                summary = "SHA-256 verification failed for " + needed[i].path;
                return false;
            }
        }
    }

    size_t deletedCount = 0;
    for (size_t i = 0; i < deleteFiles.size(); ++i) {
        std::string targetPath = JoinPath(g_baseDir, deleteFiles[i]);
        DWORD attr = GetFileAttributesA(targetPath.c_str());
        if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
            if (DeleteFileA(targetPath.c_str())) {
                ++deletedCount;
            }
        }
    }

    if (needed.empty() && deletedCount == 0) {
        ReportStatus(100, "Client is up to date.", cli);
        summary = "Up to date (" + std::to_string(entries.size()) + " files verified)";
        return true;
    }

    if (!needed.empty() && deletedCount > 0) {
        summary = "Updated " + std::to_string(needed.size()) + " file(s), removed " + std::to_string(deletedCount) + " obsolete file(s)";
    } else if (!needed.empty()) {
        summary = "Updated " + std::to_string(needed.size()) + " file(s)";
    } else {
        summary = "Cleaned " + std::to_string(deletedCount) + " obsolete file(s)";
    }
    ReportStatus(100, summary + ".", cli);
    return true;
}

static bool LaunchGame(const LauncherConfig& cfg, std::string& errOut) {
    if (!ApplyClientConfigs(cfg)) {
        errOut = "Failed writing ServerIP.dat";
        return false;
    }
    std::string exePath = JoinPath(g_baseDir, cfg.gameExe);
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    ZeroMemory(&pi, sizeof(pi));
    si.cb = sizeof(si);
    if (!CreateProcessA(exePath.c_str(), NULL, NULL, NULL, FALSE, 0, NULL, g_baseDir, &si, &pi)) {
        char buf[128];
        _snprintf(buf, sizeof(buf), "Failed to start %s (err=%lu)", cfg.gameExe, GetLastError());
        errOut = buf;
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

struct WorkerArgs {
    LauncherConfig cfg;
    bool launchAfter;
};

static DWORD WINAPI UpdateWorkerThread(LPVOID lp) {
    WorkerArgs* args = reinterpret_cast<WorkerArgs*>(lp);
    std::string summary;
    bool ok = RunPatchCycle(args->cfg, summary, false);
    if (ok && args->launchAfter) {
        std::string launchErr;
        if (!LaunchGame(args->cfg, launchErr)) {
            ok = false;
            summary = launchErr;
        }
    }
    char* copy = _strdup(summary.c_str());
    PostMessageA(g_hwnd, WM_LAUNCHER_DONE, ok ? 1 : 0, reinterpret_cast<LPARAM>(copy));
    delete args;
    return 0;
}

static LauncherConfig ReadFormConfig() {
    LauncherConfig cfg = LoadConfig();
    GetWindowTextA(GetDlgItem(g_hwnd, IDC_EDIT_IP), cfg.serverIp, sizeof(cfg.serverIp));
    GetWindowTextA(GetDlgItem(g_hwnd, IDC_EDIT_URL), cfg.patchUrl, sizeof(cfg.patchUrl));
    cfg.windowed = (SendDlgItemMessageA(g_hwnd, IDC_CHK_WINDOWED, BM_GETCHECK, 0, 0) == BST_CHECKED);
    return cfg;
}

static void SetControlsEnabled(bool enabled) {
    EnableWindow(GetDlgItem(g_hwnd, IDC_EDIT_IP), enabled);
    EnableWindow(GetDlgItem(g_hwnd, IDC_EDIT_URL), enabled);
    EnableWindow(GetDlgItem(g_hwnd, IDC_CHK_WINDOWED), enabled);
    EnableWindow(GetDlgItem(g_hwnd, IDC_BTN_UPDATE), enabled);
    EnableWindow(GetDlgItem(g_hwnd, IDC_BTN_PLAY), enabled);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        g_font = CreateFontA(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, "Segoe UI");
        LauncherConfig cfg = LoadConfig();

        auto mk = [&](const char* cls, const char* txt, DWORD style, int x, int y, int w, int h, int id) {
            HWND ctrl = CreateWindowExA(0, cls, txt, WS_CHILD | WS_VISIBLE | style, x, y, w, h, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), NULL, NULL);
            SendMessageA(ctrl, WM_SETFONT, reinterpret_cast<WPARAM>(g_font), TRUE);
            return ctrl;
        };

        mk("STATIC", "Luminary: Rise of the GoonZu", SS_LEFT, 18, 14, 420, 22, 0);
        mk("STATIC", "Server IP:", SS_LEFT, 18, 48, 90, 20, 0);
        mk("EDIT", cfg.serverIp, WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, 115, 45, 330, 24, IDC_EDIT_IP);

        mk("STATIC", "Patch URL:", SS_LEFT, 18, 82, 90, 20, 0);
        mk("EDIT", cfg.patchUrl, WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, 115, 79, 330, 24, IDC_EDIT_URL);

        HWND chk = mk("BUTTON", "Windowed Mode (Recommended)", BS_AUTOCHECKBOX | WS_TABSTOP, 115, 113, 250, 22, IDC_CHK_WINDOWED);
        SendMessageA(chk, BM_SETCHECK, cfg.windowed ? BST_CHECKED : BST_UNCHECKED, 0);

        mk("STATIC", "Ready.", SS_LEFT, 18, 146, 427, 20, IDC_LBL_STATUS);
        HWND pb = CreateWindowExA(0, PROGRESS_CLASSA, NULL, WS_CHILD | WS_VISIBLE, 18, 170, 427, 20, hwnd, reinterpret_cast<HMENU>(IDC_PROGRESS), NULL, NULL);
        SendMessageA(pb, PBM_SETRANGE, 0, MAKELPARAM(0, 100));

        mk("BUTTON", "Update && Play", BS_DEFPUSHBUTTON | WS_TABSTOP, 18, 206, 205, 34, IDC_BTN_UPDATE);
        mk("BUTTON", "Launch Directly", WS_TABSTOP, 240, 206, 205, 34, IDC_BTN_PLAY);
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == IDC_BTN_UPDATE) {
            if (InterlockedCompareExchange(&g_busy, 1, 0) != 0) return 0;
            LauncherConfig cfg = ReadFormConfig();
            SaveConfig(cfg);
            SetControlsEnabled(false);
            SendDlgItemMessageA(hwnd, IDC_PROGRESS, PBM_SETPOS, 0, 0);
            WorkerArgs* args = new WorkerArgs{cfg, true};
            HANDLE hThread = CreateThread(NULL, 0, UpdateWorkerThread, args, 0, NULL);
            if (hThread) CloseHandle(hThread);
            return 0;
        }
        if (id == IDC_BTN_PLAY) {
            LauncherConfig cfg = ReadFormConfig();
            SaveConfig(cfg);
            std::string err;
            if (LaunchGame(cfg, err)) {
                PostQuitMessage(0);
            } else {
                SetDlgItemTextA(hwnd, IDC_LBL_STATUS, err.c_str());
                MessageBoxA(hwnd, err.c_str(), "Launch Error", MB_OK | MB_ICONERROR);
            }
            return 0;
        }
        break;
    }
    case WM_LAUNCHER_PROGRESS: {
        char* text = reinterpret_cast<char*>(lParam);
        SendDlgItemMessageA(hwnd, IDC_PROGRESS, PBM_SETPOS, wParam, 0);
        if (text) {
            SetDlgItemTextA(hwnd, IDC_LBL_STATUS, text);
            free(text);
        }
        return 0;
    }
    case WM_LAUNCHER_DONE: {
        char* text = reinterpret_cast<char*>(lParam);
        InterlockedExchange(&g_busy, 0);
        SetControlsEnabled(true);
        if (text) {
            SetDlgItemTextA(hwnd, IDC_LBL_STATUS, text);
        }
        if (wParam == 1) {
            free(text);
            PostQuitMessage(0);
        } else {
            if (text) {
                MessageBoxA(hwnd, text, "Patch / Launch Failed", MB_OK | MB_ICONWARNING);
                free(text);
            }
        }
        return 0;
    }
    case WM_DESTROY:
        if (g_font) DeleteObject(g_font);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

} // namespace

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR lpCmdLine, int nCmdShow) {
    InitBaseDir();

    // Headless CLI automation flags for automated testing & staging
    if (lpCmdLine && lpCmdLine[0]) {
        if (strstr(lpCmdLine, "--write-ip") != NULL) {
            const char* p = strstr(lpCmdLine, "--write-ip");
            p += strlen("--write-ip");
            while (*p == ' ' || *p == '\t') ++p;
            char ipBuf[128] = {0};
            sscanf(p, "%127s", ipBuf);
            if (!ipBuf[0]) return 2;
            LauncherConfig cfg = LoadConfig();
            _snprintf(cfg.serverIp, sizeof(cfg.serverIp), "%s", ipBuf);
            SaveConfig(cfg);
            return ApplyClientConfigs(cfg) ? 0 : 1;
        }
        if (strstr(lpCmdLine, "--check-only") != NULL) {
            AttachConsole(ATTACH_PARENT_PROCESS);
            LauncherConfig cfg = LoadConfig();
            std::string summary;
            bool ok = RunPatchCycle(cfg, summary, true);
            printf("Summary: %s\n", summary.c_str());
            return ok ? 0 : 1;
        }
    }

    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_PROGRESS_CLASS};
    InitCommonControlsEx(&icc);

    WNDCLASSA wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = "LuminaryLauncherWnd";
    RegisterClassA(&wc);

    g_hwnd = CreateWindowExA(0, "LuminaryLauncherWnd", "Luminary: Rise of the GoonZu — Launcher",
                             WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                             CW_USEDEFAULT, CW_USEDEFAULT, 480, 295, NULL, NULL, hInst, NULL);
    ShowWindow(g_hwnd, nCmdShow);
    UpdateWindow(g_hwnd);

    MSG msg;
    while (GetMessageA(&msg, NULL, 0, 0) > 0) {
        if (!IsDialogMessageA(g_hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
    }
    return static_cast<int>(msg.wParam);
}
