// Checks for updates: SHA-256, ECDSA P-256 signature (Windows CNG, no extra library), version numbers and the few
// fields of update.json. Used by the loader (before it loads an updated core) and the core (before it installs one).
#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <wincrypt.h>
#include <string>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "update_pubkey.h"

namespace upd {

inline bool Sha256(const void* data, size_t n, unsigned char out[32]) {
    BCRYPT_ALG_HANDLE alg = nullptr; BCRYPT_HASH_HANDLE h = nullptr; bool ok = false;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) return false;
    if (BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0) == 0) {
        const unsigned char* p = (const unsigned char*)data;
        ok = true;
        while (n && ok) { ULONG k = n > 0x40000000 ? 0x40000000 : (ULONG)n; ok = BCryptHashData(h, (PUCHAR)p, k, 0) == 0; p += k; n -= k; }
        ok = ok && BCryptFinishHash(h, out, 32, 0) == 0;
        BCryptDestroyHash(h);
    }
    BCryptCloseAlgorithmProvider(alg, 0);
    return ok;
}

inline bool ReadFile(const std::wstring& path, std::vector<unsigned char>& out, size_t maxSize = 256u << 20) {
    FILE* f = _wfopen(path.c_str(), L"rb"); if (!f) return false;
    _fseeki64(f, 0, SEEK_END); long long n = _ftelli64(f); _fseeki64(f, 0, SEEK_SET);
    bool ok = n >= 0 && (size_t)n <= maxSize;
    if (ok) { out.resize((size_t)n); ok = n == 0 || fread(out.data(), 1, (size_t)n, f) == (size_t)n; }
    fclose(f); return ok;
}

inline std::string Hex(const unsigned char* d, size_t n) {
    static const char* x = "0123456789abcdef"; std::string s;
    for (size_t i = 0; i < n; i++) { s += x[d[i] >> 4]; s += x[d[i] & 15]; }
    return s;
}

inline bool Sha256FileHex(const std::wstring& path, std::string& hex) {
    std::vector<unsigned char> b; unsigned char h[32];
    if (!ReadFile(path, b) || !Sha256(b.data(), b.size(), h)) return false;
    hex = Hex(h, 32); return true;
}

// signature: base64 of r|s (64 bytes) over the exact bytes of the signed data
// key: a BCRYPT_ECCPUBLIC_BLOB (P-256: "ECS1", 32, x, y) - MXB-UI's own key, or another plugin's (MXBUI_UpdateInfo "key")
inline bool VerifySignatureKey(const void* data, size_t n, const char* b64, const unsigned char* keyBlob, size_t keyLen);
inline bool VerifySignature(const void* data, size_t n, const char* b64) { return VerifySignatureKey(data, n, b64, kUpdatePubKey, sizeof kUpdatePubKey); }
inline bool VerifySignatureKey(const void* data, size_t n, const char* b64, const unsigned char* keyBlob, size_t keyLen) {
    if (!b64 || !keyBlob || keyLen != 72) return false;
    BYTE sig[128]; DWORD sigLen = sizeof sig;
    std::string s(b64); while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) s.pop_back();
    if (!CryptStringToBinaryA(s.c_str(), (DWORD)s.size(), CRYPT_STRING_BASE64, sig, &sigLen, nullptr, nullptr) || sigLen != 64) return false;
    unsigned char hash[32]; if (!Sha256(data, n, hash)) return false;
    BCRYPT_ALG_HANDLE alg = nullptr; BCRYPT_KEY_HANDLE key = nullptr; bool ok = false;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0) != 0) return false;
    if (BCryptImportKeyPair(alg, nullptr, BCRYPT_ECCPUBLIC_BLOB, &key, (PUCHAR)keyBlob, (ULONG)keyLen, 0) == 0) {
        ok = BCryptVerifySignature(key, nullptr, hash, 32, sig, 64, 0) == 0;
        BCryptDestroyKey(key);
    }
    BCryptCloseAlgorithmProvider(alg, 0);
    return ok;
}

// "x.y.z" -> comparable number; -1 if not a version
inline long long VersionKey(const std::string& v) {
    int a, b, c; char end;
    if (sscanf(v.c_str(), "%d.%d.%d%c", &a, &b, &c, &end) != 3 || a < 0 || b < 0 || c < 0 || a > 9999 || b > 9999 || c > 9999) return -1;
    return (long long)a * 100000000LL + b * 10000LL + c;
}

// the few fields of update.json (flat object, written by tools\Sign-Update.ps1)
inline std::string JsonStr(const std::string& j, const char* key) {
    std::string k = std::string("\"") + key + "\":\"";
    size_t p = j.find(k); if (p == std::string::npos) return "";
    std::string r;
    for (p += k.size(); p < j.size() && j[p] != '"'; p++) {
        if (j[p] == '\\' && p + 1 < j.size()) { p++; r += j[p] == 'n' ? '\n' : j[p]; }
        else r += j[p];
    }
    return r;
}
inline long long JsonNum(const std::string& j, const char* key) {
    std::string k = std::string("\"") + key + "\":";
    size_t p = j.find(k); if (p == std::string::npos) return -1;
    return atoll(j.c_str() + p + k.size());
}

// An installed update folder is usable if its update.json is signed, names this version and the core matches it
inline bool CheckVersionFolder(const std::wstring& dir, const std::string& version, std::string* why) {
    std::vector<unsigned char> j, s;
    if (!ReadFile(dir + L"update.json", j, 1 << 20) || !ReadFile(dir + L"update.json.sig", s, 4096)) { if (why) *why = "update.json missing"; return false; }
    s.push_back(0);
    if (!VerifySignature(j.data(), j.size(), (const char*)s.data())) { if (why) *why = "signature invalid"; return false; }
    std::string js(j.begin(), j.end());
    if (JsonStr(js, "version") != version) { if (why) *why = "version does not match the folder"; return false; }
    std::string want = JsonStr(js, "core_sha256"), have;
    if (want.size() != 64 || !Sha256FileHex(dir + L"mxbui_core.dll", have) || have != want) { if (why) *why = "core file does not match"; return false; }
    return true;
}

}   // namespace upd
