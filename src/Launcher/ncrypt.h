#pragma once

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma pack(push, 1)
struct NCryptHeader {
    BYTE  id[4];
    WORD  version;
    WORD  encodeType;
    DWORD dwDataSize;
    BYTE  key;
    BYTE  chksum;
    BYTE  reserved[10];
};
#pragma pack(pop)

static_assert(sizeof(NCryptHeader) == 24, "NCryptHeader must match NLib 24-byte layout");

inline void NByteEncryptCompat(const BYTE* pSrc, BYTE* pDest, int size, BYTE key) {
    if (!pSrc || !pDest || size <= 0) return;
    const BYTE* pCurSrc = pSrc + size - 1;
    BYTE* pCurDest = pDest + size - 1;
    *pCurDest = static_cast<BYTE>(*pCurSrc ^ key);
    --pCurSrc;
    --pCurDest;
    while (pCurSrc >= pSrc) {
        *pCurDest = static_cast<BYTE>(*pCurSrc ^ *(pCurDest + 1));
        *pCurDest = static_cast<BYTE>(*pCurDest + key);
        --pCurSrc;
        --pCurDest;
    }
}

inline void NByteDecryptCompat(const BYTE* pSrc, BYTE* pDest, int size, BYTE key) {
    if (!pSrc || !pDest || size <= 0) return;
    const BYTE* pEndSrc = pSrc + size - 1;
    while (pSrc < pEndSrc) {
        BYTE tmp = static_cast<BYTE>(*pSrc - key);
        *pDest = static_cast<BYTE>(tmp ^ *(pSrc + 1));
        ++pSrc;
        ++pDest;
    }
    *pDest = static_cast<BYTE>(*pSrc ^ key);
}

// Writes a Luminary-compatible NCR-encrypted ServerIP.dat file (e.g., for cltClient::GetServeIPInFile).
inline bool WriteEncryptedServerIpDat(const char* filepath, const char* serverIp) {
    if (!filepath || !serverIp || !serverIp[0]) return false;
    int len = static_cast<int>(strlen(serverIp));
    if (len <= 0 || len > 255) return false;

    DWORD totalSize = sizeof(NCryptHeader) + static_cast<DWORD>(len);
    BYTE* buf = new BYTE[totalSize];
    ZeroMemory(buf, totalSize);

    NCryptHeader* hdr = reinterpret_cast<NCryptHeader*>(buf);
    hdr->id[0] = 'N';
    hdr->id[1] = 'C';
    hdr->id[2] = 'R';
    hdr->id[3] = '\0';
    hdr->version = 1;
    hdr->encodeType = 1;
    hdr->dwDataSize = static_cast<DWORD>(len);
    hdr->key = static_cast<BYTE>('A' + (GetTickCount() % ('Z' - 'A')));
    hdr->chksum = 0;

    NByteEncryptCompat(reinterpret_cast<const BYTE*>(serverIp), buf + sizeof(NCryptHeader), len, hdr->key);

    HANDLE hFile = CreateFileA(filepath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) {
        delete[] buf;
        return false;
    }
    DWORD written = 0;
    BOOL ok = WriteFile(hFile, buf, totalSize, &written, NULL);
    CloseHandle(hFile);
    delete[] buf;
    return ok && written == totalSize;
}
