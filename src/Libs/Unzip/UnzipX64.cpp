// UnzipX64.cpp - Self-contained 64-bit ZIP/minizip reader and RFC 1951 DEFLATE decoder
// Replaces legacy 32-bit zlibstat.lib (minizip 0.20) for x64 server builds.

#define _CRT_SECURE_NO_WARNINGS
#include "unzip.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

inline uint16_t ReadLE16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

inline uint32_t ReadLE32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0])
        | (static_cast<uint32_t>(p[1]) << 8)
        | (static_cast<uint32_t>(p[2]) << 16)
        | (static_cast<uint32_t>(p[3]) << 24);
}

uint32_t ComputeCrc32(const uint8_t* data, size_t len) {
    static uint32_t table[256];
    static bool initialized = false;
    if (!initialized) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) {
                c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            }
            table[i] = c;
        }
        initialized = true;
    }
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc = table[(crc ^ data[i]) & 0xFFu] ^ (crc >> 8);
    }
    return crc ^ 0xFFFFFFFFu;
}

void DosDateToTmUnz(uint32_t dosDate, tm_unz* tm) {
    uint32_t d = dosDate >> 16;
    uint32_t t = dosDate & 0xFFFFu;
    tm->tm_year = ((d >> 9) & 0x7Fu) + 1980u;
    tm->tm_mon = ((d >> 5) & 0x0Fu);
    if (tm->tm_mon > 0) tm->tm_mon -= 1;
    tm->tm_mday = (d & 0x1Fu);
    tm->tm_hour = ((t >> 11) & 0x1Fu);
    tm->tm_min = ((t >> 5) & 0x3Fu);
    tm->tm_sec = ((t & 0x1Fu) * 2u);
}

struct HuffmanTree {
    static constexpr int MAX_BITS = 15;
    int maxBits = 0;
    std::vector<int> count;
    std::vector<int> offs;
    std::vector<uint16_t> symbols;

    bool Build(const int* lengths, int numSyms) {
        count.assign(MAX_BITS + 1, 0);
        offs.assign(MAX_BITS + 1, 0);
        maxBits = 0;

        for (int i = 0; i < numSyms; ++i) {
            if (lengths[i] < 0 || lengths[i] > MAX_BITS) return false;
            if (lengths[i] > 0) {
                count[lengths[i]]++;
                if (lengths[i] > maxBits) maxBits = lengths[i];
            }
        }

        if (maxBits == 0) {
            symbols.clear();
            return true;
        }

        // Canonical Huffman offset table
        int left = 1;
        for (int len = 1; len <= MAX_BITS; ++len) {
            left <<= 1;
            left -= count[len];
            if (left < 0) return false;
        }

        int total = 0;
        for (int len = 1; len <= MAX_BITS; ++len) {
            offs[len] = total;
            total += count[len];
        }
        symbols.assign(total, 0);

        std::vector<int> nextOff = offs;
        for (int i = 0; i < numSyms; ++i) {
            if (lengths[i] != 0) {
                symbols[nextOff[lengths[i]]++] = static_cast<uint16_t>(i);
            }
        }
        return true;
    }
};

struct BitReader {
    const uint8_t* data;
    size_t size;
    size_t bytePos = 0;
    uint32_t bitBuf = 0;
    int bitCount = 0;

    void Fill(int needed) {
        while (bitCount < needed && bytePos < size) {
            bitBuf |= static_cast<uint32_t>(data[bytePos++]) << bitCount;
            bitCount += 8;
        }
    }

    bool ReadBits(int n, uint32_t& out) {
        if (n == 0) {
            out = 0;
            return true;
        }
        Fill(n);
        if (bitCount < n) return false;
        out = bitBuf & ((1u << n) - 1u);
        bitBuf >>= n;
        bitCount -= n;
        return true;
    }

    void AlignToByte() {
        int discard = bitCount & 7;
        bitBuf >>= discard;
        bitCount -= discard;
    }

    bool ReadAlignedBytes(uint8_t* dst, size_t n) {
        AlignToByte();
        size_t pos = 0;
        while (bitCount >= 8 && pos < n) {
            dst[pos++] = static_cast<uint8_t>(bitBuf & 0xFFu);
            bitBuf >>= 8;
            bitCount -= 8;
        }
        size_t rem = n - pos;
        if (bytePos + rem > size) return false;
        if (rem > 0) {
            std::memcpy(dst + pos, data + bytePos, rem);
            bytePos += rem;
        }
        return true;
    }

    bool DecodeSymbol(const HuffmanTree& tree, int& sym) {
        int code = 0;
        int first = 0;
        int index = 0;
        for (int len = 1; len <= tree.maxBits; ++len) {
            Fill(1);
            if (bitCount < 1) return false;
            code |= static_cast<int>(bitBuf & 1u);
            bitBuf >>= 1;
            bitCount -= 1;

            int c = tree.count[len];
            if (code - c < first) {
                sym = tree.symbols[index + (code - first)];
                return true;
            }
            index += c;
            first += c;
            first <<= 1;
            code <<= 1;
        }
        return false;
    }
};

bool BuildFixedTrees(HuffmanTree& litLenTree, HuffmanTree& distTree) {
    int lengths[288];
    for (int i = 0; i <= 143; ++i) lengths[i] = 8;
    for (int i = 144; i <= 255; ++i) lengths[i] = 9;
    for (int i = 256; i <= 279; ++i) lengths[i] = 7;
    for (int i = 280; i <= 287; ++i) lengths[i] = 8;
    if (!litLenTree.Build(lengths, 288)) return false;

    int distLengths[32];
    for (int i = 0; i < 32; ++i) distLengths[i] = 5;
    return distTree.Build(distLengths, 32);
}

bool InflateRawDeflate(const uint8_t* src, size_t srcLen, size_t expectedOutLen, std::vector<uint8_t>& out) {
    static const uint16_t kLenBase[29] = {
        3, 4, 5, 6, 7, 8, 9, 10, 11, 13,
        15, 17, 19, 23, 27, 31, 35, 43, 51, 59,
        67, 83, 99, 115, 131, 163, 195, 227, 258
    };
    static const uint8_t kLenExtra[29] = {
        0, 0, 0, 0, 0, 0, 0, 0, 1, 1,
        1, 1, 2, 2, 2, 2, 3, 3, 3, 3,
        4, 4, 4, 4, 5, 5, 5, 5, 0
    };
    static const uint16_t kDistBase[30] = {
        1, 2, 3, 4, 5, 7, 9, 13, 17, 25,
        33, 49, 65, 97, 129, 193, 257, 385, 513, 769,
        1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577
    };
    static const uint8_t kDistExtra[30] = {
        0, 0, 0, 0, 1, 1, 2, 2, 3, 3,
        4, 4, 5, 5, 6, 6, 7, 7, 8, 8,
        9, 9, 10, 10, 11, 11, 12, 12, 13, 13
    };
    static const int kCodeOrder[19] = {
        16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
    };

    out.clear();
    out.reserve(expectedOutLen);

    BitReader br{src, srcLen};
    uint32_t bfinal = 0;

    do {
        uint32_t btype = 0;
        if (!br.ReadBits(1, bfinal) || !br.ReadBits(2, btype)) return false;

        if (btype == 0) {
            uint8_t hdr[4];
            if (!br.ReadAlignedBytes(hdr, 4)) return false;
            uint16_t len = ReadLE16(hdr);
            uint16_t nlen = ReadLE16(hdr + 2);
            if (static_cast<uint16_t>(len ^ 0xFFFFu) != nlen) return false;
            if (out.size() + len > expectedOutLen && expectedOutLen > 0) return false;
            size_t oldSz = out.size();
            out.resize(oldSz + len);
            if (!br.ReadAlignedBytes(out.data() + oldSz, len)) return false;
            continue;
        }

        if (btype == 3) return false;

        HuffmanTree litLenTree;
        HuffmanTree distTree;

        if (btype == 1) {
            if (!BuildFixedTrees(litLenTree, distTree)) return false;
        } else {
            uint32_t hlit = 0, hdist = 0, hclen = 0;
            if (!br.ReadBits(5, hlit) || !br.ReadBits(5, hdist) || !br.ReadBits(4, hclen)) return false;
            int numLit = static_cast<int>(hlit) + 257;
            int numDist = static_cast<int>(hdist) + 1;
            int numCodeLen = static_cast<int>(hclen) + 4;
            if (numLit > 286 || numDist > 30) return false;

            int codeLenLengths[19] = {};
            for (int i = 0; i < numCodeLen; ++i) {
                uint32_t v = 0;
                if (!br.ReadBits(3, v)) return false;
                codeLenLengths[kCodeOrder[i]] = static_cast<int>(v);
            }
            HuffmanTree codeLenTree;
            if (!codeLenTree.Build(codeLenLengths, 19)) return false;

            std::vector<int> allLengths(numLit + numDist, 0);
            int idx = 0;
            while (idx < numLit + numDist) {
                int sym = 0;
                if (!br.DecodeSymbol(codeLenTree, sym)) return false;
                if (sym < 16) {
                    allLengths[idx++] = sym;
                } else {
                    int repLen = 0;
                    uint32_t extra = 0;
                    int val = 0;
                    if (sym == 16) {
                        if (idx == 0 || !br.ReadBits(2, extra)) return false;
                        val = allLengths[idx - 1];
                        repLen = 3 + static_cast<int>(extra);
                    } else if (sym == 17) {
                        if (!br.ReadBits(3, extra)) return false;
                        val = 0;
                        repLen = 3 + static_cast<int>(extra);
                    } else if (sym == 18) {
                        if (!br.ReadBits(7, extra)) return false;
                        val = 0;
                        repLen = 11 + static_cast<int>(extra);
                    } else {
                        return false;
                    }
                    if (idx + repLen > numLit + numDist) return false;
                    for (int r = 0; r < repLen; ++r) {
                        allLengths[idx++] = val;
                    }
                }
            }
            if (allLengths[256] == 0) return false;
            if (!litLenTree.Build(allLengths.data(), numLit)) return false;
            if (!distTree.Build(allLengths.data() + numLit, numDist)) return false;
        }

        while (true) {
            int sym = 0;
            if (!br.DecodeSymbol(litLenTree, sym)) return false;
            if (sym < 256) {
                out.push_back(static_cast<uint8_t>(sym));
            } else if (sym == 256) {
                break;
            } else {
                int lenIdx = sym - 257;
                if (lenIdx < 0 || lenIdx >= 29) return false;
                uint32_t extraLen = 0;
                if (!br.ReadBits(kLenExtra[lenIdx], extraLen)) return false;
                size_t matchLen = static_cast<size_t>(kLenBase[lenIdx]) + extraLen;

                int distSym = 0;
                if (!br.DecodeSymbol(distTree, distSym)) return false;
                if (distSym < 0 || distSym >= 30) return false;
                uint32_t extraDist = 0;
                if (!br.ReadBits(kDistExtra[distSym], extraDist)) return false;
                size_t dist = static_cast<size_t>(kDistBase[distSym]) + extraDist;

                if (dist == 0 || dist > out.size()) return false;
                for (size_t k = 0; k < matchLen; ++k) {
                    uint8_t b = out[out.size() - dist];
                    out.push_back(b);
                }
            }
        }
    } while (!bfinal);

    return true;
}

struct ZipEntry {
    unz_file_info info{};
    std::string filename;
    std::vector<uint8_t> extraField;
    std::string comment;
    uint32_t localHeaderOffset = 0;
};

struct ZipArchive {
    FILE* fp = nullptr;
    unz_global_info globalInfo{};
    std::string globalComment;
    std::vector<ZipEntry> entries;
    size_t currentIndex = 0;
    bool hasCurrentFile = false;

    bool currentOpen = false;
    bool currentRaw = false;
    uint32_t currentExpectedCrc = 0;
    std::vector<uint8_t> currentData;
    size_t currentReadPos = 0;
    std::vector<uint8_t> currentLocalExtra;
};

bool ParseArchive(ZipArchive* za) {
    if (!za || !za->fp) return false;

    if (std::fseek(za->fp, 0, SEEK_END) != 0) return false;
    long fileSizeLong = std::ftell(za->fp);
    if (fileSizeLong < 22) return false;
    size_t fileSize = static_cast<size_t>(fileSizeLong);

    size_t searchLen = std::min<size_t>(fileSize, 22u + 65535u);
    size_t searchStart = fileSize - searchLen;
    if (std::fseek(za->fp, static_cast<long>(searchStart), SEEK_SET) != 0) return false;
    std::vector<uint8_t> tail(searchLen);
    if (std::fread(tail.data(), 1, searchLen, za->fp) != searchLen) return false;

    size_t eocdRel = std::string::npos;
    for (size_t i = searchLen - 22 + 1; i-- > 0;) {
        if (tail[i] == 0x50 && tail[i + 1] == 0x4B && tail[i + 2] == 0x05 && tail[i + 3] == 0x06) {
            uint16_t cmtLen = ReadLE16(tail.data() + i + 20);
            if (i + 22 + cmtLen == searchLen) {
                eocdRel = i;
                break;
            }
        }
    }
    if (eocdRel == std::string::npos) return false;

    const uint8_t* eocd = tail.data() + eocdRel;
    uint16_t totalEntries = ReadLE16(eocd + 10);
    uint32_t cdSize = ReadLE32(eocd + 12);
    uint32_t cdOffset = ReadLE32(eocd + 16);
    uint16_t globalCmtLen = ReadLE16(eocd + 20);

    za->globalInfo.number_entry = totalEntries;
    za->globalInfo.size_comment = globalCmtLen;
    if (globalCmtLen > 0) {
        za->globalComment.assign(reinterpret_cast<const char*>(eocd + 22), globalCmtLen);
    }

    if (static_cast<uint64_t>(cdOffset) + cdSize > fileSize) return false;
    std::vector<uint8_t> cd(cdSize);
    if (cdSize > 0) {
        if (std::fseek(za->fp, static_cast<long>(cdOffset), SEEK_SET) != 0) return false;
        if (std::fread(cd.data(), 1, cdSize, za->fp) != cdSize) return false;
    }

    za->entries.reserve(totalEntries);
    size_t pos = 0;
    for (uint16_t i = 0; i < totalEntries; ++i) {
        if (pos + 46 > cdSize) return false;
        const uint8_t* h = cd.data() + pos;
        if (ReadLE32(h) != 0x02014B50u) return false;

        ZipEntry entry;
        entry.info.version = ReadLE16(h + 4);
        entry.info.version_needed = ReadLE16(h + 6);
        entry.info.flag = ReadLE16(h + 8);
        entry.info.compression_method = ReadLE16(h + 10);
        entry.info.dosDate = ReadLE32(h + 12);
        DosDateToTmUnz(entry.info.dosDate, &entry.info.tmu_date);
        entry.info.crc = ReadLE32(h + 16);
        entry.info.compressed_size = ReadLE32(h + 20);
        entry.info.uncompressed_size = ReadLE32(h + 24);
        uint16_t fnameLen = ReadLE16(h + 28);
        uint16_t extraLen = ReadLE16(h + 30);
        uint16_t commentLen = ReadLE16(h + 32);
        entry.info.size_filename = fnameLen;
        entry.info.size_file_extra = extraLen;
        entry.info.size_file_comment = commentLen;
        entry.info.disk_num_start = ReadLE16(h + 34);
        entry.info.internal_fa = ReadLE16(h + 36);
        entry.info.external_fa = ReadLE32(h + 38);
        entry.localHeaderOffset = ReadLE32(h + 42);

        pos += 46;
        if (pos + fnameLen + extraLen + commentLen > cdSize) return false;
        entry.filename.assign(reinterpret_cast<const char*>(cd.data() + pos), fnameLen);
        pos += fnameLen;
        if (extraLen > 0) {
            entry.extraField.assign(cd.data() + pos, cd.data() + pos + extraLen);
        }
        pos += extraLen;
        if (commentLen > 0) {
            entry.comment.assign(reinterpret_cast<const char*>(cd.data() + pos), commentLen);
        }
        pos += commentLen;

        za->entries.push_back(std::move(entry));
    }

    za->hasCurrentFile = !za->entries.empty();
    za->currentIndex = 0;
    return true;
}

} // namespace

extern "C" {

int ZEXPORT unzStringFileNameCompare(const char* fileName1, const char* fileName2, int iCaseSensitivity) {
    if (iCaseSensitivity == 0) iCaseSensitivity = 2; // Windows default: case-insensitive
    if (iCaseSensitivity == 1) {
        return std::strcmp(fileName1, fileName2);
    }
    return _stricmp(fileName1, fileName2);
}

unzFile ZEXPORT unzOpen(const char* path) {
    if (!path || !*path) return nullptr;
    FILE* fp = std::fopen(path, "rb");
    if (!fp) return nullptr;

    auto* za = new ZipArchive();
    za->fp = fp;
    if (!ParseArchive(za)) {
        std::fclose(za->fp);
        delete za;
        return nullptr;
    }
    return reinterpret_cast<unzFile>(za);
}

unzFile ZEXPORT unzOpen2(const char* path, zlib_filefunc_def* /*pzlib_filefunc_def*/) {
    return unzOpen(path);
}

int ZEXPORT unzClose(unzFile file) {
    auto* za = reinterpret_cast<ZipArchive*>(file);
    if (!za) return UNZ_PARAMERROR;
    if (za->fp) {
        std::fclose(za->fp);
        za->fp = nullptr;
    }
    delete za;
    return UNZ_OK;
}

int ZEXPORT unzGetGlobalInfo(unzFile file, unz_global_info* pglobal_info) {
    auto* za = reinterpret_cast<ZipArchive*>(file);
    if (!za || !pglobal_info) return UNZ_PARAMERROR;
    *pglobal_info = za->globalInfo;
    return UNZ_OK;
}

int ZEXPORT unzGetGlobalComment(unzFile file, char* szComment, uLong uSizeBuf) {
    auto* za = reinterpret_cast<ZipArchive*>(file);
    if (!za) return UNZ_PARAMERROR;
    if (uSizeBuf > 0 && szComment) {
        uLong copyLen = std::min<uLong>(uSizeBuf, static_cast<uLong>(za->globalComment.size()));
        if (copyLen > 0) std::memcpy(szComment, za->globalComment.data(), copyLen);
        if (copyLen < uSizeBuf) szComment[copyLen] = '\0';
        return static_cast<int>(copyLen);
    }
    return static_cast<int>(za->globalComment.size());
}

int ZEXPORT unzGoToFirstFile(unzFile file) {
    auto* za = reinterpret_cast<ZipArchive*>(file);
    if (!za) return UNZ_PARAMERROR;
    if (za->entries.empty()) {
        za->hasCurrentFile = false;
        return UNZ_END_OF_LIST_OF_FILE;
    }
    za->currentIndex = 0;
    za->hasCurrentFile = true;
    return UNZ_OK;
}

int ZEXPORT unzGoToNextFile(unzFile file) {
    auto* za = reinterpret_cast<ZipArchive*>(file);
    if (!za) return UNZ_PARAMERROR;
    if (!za->hasCurrentFile || za->currentIndex + 1 >= za->entries.size()) {
        return UNZ_END_OF_LIST_OF_FILE;
    }
    ++za->currentIndex;
    return UNZ_OK;
}

int ZEXPORT unzLocateFile(unzFile file, const char* szFileName, int iCaseSensitivity) {
    auto* za = reinterpret_cast<ZipArchive*>(file);
    if (!za || !szFileName) return UNZ_PARAMERROR;
    size_t savedIdx = za->currentIndex;
    bool savedHas = za->hasCurrentFile;
    for (size_t i = 0; i < za->entries.size(); ++i) {
        if (unzStringFileNameCompare(za->entries[i].filename.c_str(), szFileName, iCaseSensitivity) == 0) {
            za->currentIndex = i;
            za->hasCurrentFile = true;
            return UNZ_OK;
        }
    }
    za->currentIndex = savedIdx;
    za->hasCurrentFile = savedHas;
    return UNZ_END_OF_LIST_OF_FILE;
}

int ZEXPORT unzGetFilePos(unzFile file, unz_file_pos* file_pos) {
    auto* za = reinterpret_cast<ZipArchive*>(file);
    if (!za || !file_pos || !za->hasCurrentFile) return UNZ_PARAMERROR;
    file_pos->pos_in_zip_directory = static_cast<uLong>(za->currentIndex);
    file_pos->num_of_file = static_cast<uLong>(za->currentIndex);
    return UNZ_OK;
}

int ZEXPORT unzGoToFilePos(unzFile file, unz_file_pos* file_pos) {
    auto* za = reinterpret_cast<ZipArchive*>(file);
    if (!za || !file_pos) return UNZ_PARAMERROR;
    if (file_pos->num_of_file >= za->entries.size()) return UNZ_END_OF_LIST_OF_FILE;
    za->currentIndex = file_pos->num_of_file;
    za->hasCurrentFile = true;
    return UNZ_OK;
}

int ZEXPORT unzGetCurrentFileInfo(
    unzFile file,
    unz_file_info* pfile_info,
    char* szFileName,
    uLong fileNameBufferSize,
    void* extraField,
    uLong extraFieldBufferSize,
    char* szComment,
    uLong commentBufferSize) {
    auto* za = reinterpret_cast<ZipArchive*>(file);
    if (!za || !za->hasCurrentFile || za->currentIndex >= za->entries.size()) return UNZ_PARAMERROR;

    const ZipEntry& e = za->entries[za->currentIndex];
    if (pfile_info) {
        *pfile_info = e.info;
    }
    if (szFileName && fileNameBufferSize > 0) {
        uLong copyLen = std::min<uLong>(fileNameBufferSize, static_cast<uLong>(e.filename.size()));
        if (copyLen > 0) std::memcpy(szFileName, e.filename.data(), copyLen);
        if (copyLen < fileNameBufferSize) szFileName[copyLen] = '\0';
    }
    if (extraField && extraFieldBufferSize > 0) {
        uLong copyLen = std::min<uLong>(extraFieldBufferSize, static_cast<uLong>(e.extraField.size()));
        if (copyLen > 0) std::memcpy(extraField, e.extraField.data(), copyLen);
    }
    if (szComment && commentBufferSize > 0) {
        uLong copyLen = std::min<uLong>(commentBufferSize, static_cast<uLong>(e.comment.size()));
        if (copyLen > 0) std::memcpy(szComment, e.comment.data(), copyLen);
        if (copyLen < commentBufferSize) szComment[copyLen] = '\0';
    }
    return UNZ_OK;
}

int ZEXPORT unzOpenCurrentFile2(unzFile file, int* method, int* level, int raw) {
    auto* za = reinterpret_cast<ZipArchive*>(file);
    if (!za || !za->hasCurrentFile || za->currentIndex >= za->entries.size()) return UNZ_PARAMERROR;

    if (za->currentOpen) {
        unzCloseCurrentFile(file);
    }

    const ZipEntry& e = za->entries[za->currentIndex];
    if (method) *method = static_cast<int>(e.info.compression_method);
    if (level) *level = 0;

    if (e.info.compression_method != 0 && e.info.compression_method != Z_DEFLATED) {
        return UNZ_INTERNALERROR;
    }
    if ((e.info.flag & 1u) != 0) {
        return UNZ_INTERNALERROR;
    }

    uint8_t lfh[30];
    if (std::fseek(za->fp, static_cast<long>(e.localHeaderOffset), SEEK_SET) != 0) return UNZ_ERRNO;
    if (std::fread(lfh, 1, sizeof(lfh), za->fp) != sizeof(lfh)) return UNZ_ERRNO;
    if (ReadLE32(lfh) != 0x04034B50u) return UNZ_BADZIPFILE;

    uint16_t lfnameLen = ReadLE16(lfh + 26);
    uint16_t lextraLen = ReadLE16(lfh + 28);
    if (lfnameLen > 0) {
        if (std::fseek(za->fp, static_cast<long>(lfnameLen), SEEK_CUR) != 0) return UNZ_ERRNO;
    }
    za->currentLocalExtra.resize(lextraLen);
    if (lextraLen > 0) {
        if (std::fread(za->currentLocalExtra.data(), 1, lextraLen, za->fp) != lextraLen) return UNZ_ERRNO;
    }

    std::vector<uint8_t> compBuf(e.info.compressed_size);
    if (e.info.compressed_size > 0) {
        if (std::fread(compBuf.data(), 1, e.info.compressed_size, za->fp) != e.info.compressed_size) {
            return UNZ_ERRNO;
        }
    }

    za->currentData.clear();
    if (raw || e.info.compression_method == 0) {
        za->currentData = std::move(compBuf);
    } else {
        if (!InflateRawDeflate(compBuf.data(), compBuf.size(), e.info.uncompressed_size, za->currentData)) {
            za->currentData.clear();
            return UNZ_BADZIPFILE;
        }
        if (za->currentData.size() != e.info.uncompressed_size) {
            za->currentData.clear();
            return UNZ_BADZIPFILE;
        }
    }

    za->currentRaw = (raw != 0);
    za->currentExpectedCrc = e.info.crc;
    za->currentReadPos = 0;
    za->currentOpen = true;
    return UNZ_OK;
}

int ZEXPORT unzOpenCurrentFile(unzFile file) {
    return unzOpenCurrentFile2(file, nullptr, nullptr, 0);
}

int ZEXPORT unzReadCurrentFile(unzFile file, voidp buf, unsigned len) {
    auto* za = reinterpret_cast<ZipArchive*>(file);
    if (!za || !za->currentOpen) return UNZ_PARAMERROR;
    if (len == 0) return 0;
    if (!buf) return UNZ_PARAMERROR;

    size_t avail = (za->currentReadPos < za->currentData.size())
        ? (za->currentData.size() - za->currentReadPos)
        : 0;
    size_t toRead = std::min<size_t>(len, avail);
    if (toRead > 0) {
        std::memcpy(buf, za->currentData.data() + za->currentReadPos, toRead);
        za->currentReadPos += toRead;
    }
    return static_cast<int>(toRead);
}

z_off_t ZEXPORT unztell(unzFile file) {
    auto* za = reinterpret_cast<ZipArchive*>(file);
    if (!za || !za->currentOpen) return UNZ_PARAMERROR;
    return static_cast<z_off_t>(za->currentReadPos);
}

int ZEXPORT unzeof(unzFile file) {
    auto* za = reinterpret_cast<ZipArchive*>(file);
    if (!za || !za->currentOpen) return UNZ_PARAMERROR;
    return (za->currentReadPos >= za->currentData.size()) ? 1 : 0;
}

int ZEXPORT unzGetLocalExtrafield(unzFile file, voidp buf, unsigned len) {
    auto* za = reinterpret_cast<ZipArchive*>(file);
    if (!za || !za->currentOpen) return UNZ_PARAMERROR;
    if (!buf) return static_cast<int>(za->currentLocalExtra.size());
    size_t toCopy = std::min<size_t>(len, za->currentLocalExtra.size());
    if (toCopy > 0) std::memcpy(buf, za->currentLocalExtra.data(), toCopy);
    return static_cast<int>(toCopy);
}

int ZEXPORT unzCloseCurrentFile(unzFile file) {
    auto* za = reinterpret_cast<ZipArchive*>(file);
    if (!za || !za->currentOpen) return UNZ_PARAMERROR;

    int res = UNZ_OK;
    if (!za->currentRaw && za->currentReadPos == za->currentData.size()) {
        uint32_t actualCrc = ComputeCrc32(za->currentData.data(), za->currentData.size());
        if (actualCrc != za->currentExpectedCrc) {
            res = UNZ_CRCERROR;
        }
    }

    za->currentOpen = false;
    za->currentReadPos = 0;
    za->currentData.clear();
    za->currentLocalExtra.clear();
    return res;
}

} // extern "C"
