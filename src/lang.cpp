// The string table (lang.h): languages built into the exe and dropped into a lang\ folder.
#include "lang.h"
#ifdef _WIN32
#include <windows.h>
#endif
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unordered_map>

// (no other game file is needed, so headless tests can link this: the game sets these two at start-up)
std::string g_langDir;                       // the saves' folder: a lang\ folder there is read too
void (*g_langLog)(const char* line) = nullptr;
static void logf(const char* fmt, ...) {
    if (!g_langLog) return;
    char b[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    g_langLog(b);
}

std::string g_lang;
static std::unordered_map<std::string, std::string> g_tr;
static std::string g_langName = "English";

const char* TR(const char* en) {
    if (g_tr.empty() || !en) return en;
    auto it = g_tr.find(en);
    return it == g_tr.end() ? en : it->second.c_str();
}
std::string TR(const std::string& en) {
    if (g_tr.empty()) return en;
    auto it = g_tr.find(en);
    return it == g_tr.end() ? en : it->second;
}
std::string TRF(const char* fmt, ...) {
    char buf[2048];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, TR(fmt), ap);
    va_end(ap);
    return buf;
}
const char* langName() { return g_langName.c_str(); }
int langCount() { return (int)g_tr.size(); }

// ---------------- reading a language file ----------------
static std::string unescape(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            char c = s[++i];
            if (c == 'x' && i + 2 < s.size() + 1) { o += (char)strtol(s.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; continue; }
            o += c == 'n' ? '\n' : c == 't' ? '\t' : c;
        } else o += s[i];
    }
    return o;
}
// The printf conversions of a string in order (length modifier and letter; "%%" is not one).
static std::string convs(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] != '%') continue;
        if (i + 1 < s.size() && s[i + 1] == '%') { i++; continue; }
        size_t j = i + 1;
        while (j < s.size() && strchr("-+ #0123456789.*", s[j])) { if (s[j] == '*') o += '*'; j++; }
        while (j < s.size() && strchr("hlLqjzt", s[j])) o += s[j++];
        if (j < s.size()) o += s[j];
        o += ',';
        i = j;
    }
    return o;
}
struct LangText { std::string name; std::unordered_map<std::string, std::string> tr; int bad = 0; };
static void parse(const char* p, size_t n, LangText& out) {
    std::string en;
    bool haveEn = false;
    size_t i = 0;
    if (n >= 3 && (unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) i = 3;  // (a UTF-8 mark from Notepad)
    while (i < n) {
        size_t e = i;
        while (e < n && p[e] != '\n') e++;
        std::string line(p + i, e - i);
        i = e + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.compare(0, 10, "@language ") == 0) out.name = line.substr(10);
        else if (line.compare(0, 3, "en:") == 0) { en = unescape(line.size() > 4 ? line.substr(4) : ""); haveEn = true; }
        else if (line.compare(0, 3, "tr:") == 0 && haveEn) {
            std::string tr = unescape(line.size() > 4 ? line.substr(4) : "");
            haveEn = false;
            if (tr.empty()) continue;
            if (convs(tr) != convs(en)) { out.bad++; logf("lang: the numbers and names in \"%s\" don't match the English; left in English\n", en.c_str()); continue; }
            out.tr[en] = tr;
        }
    }
}
static bool readFile(const std::string& path, std::string& data) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    char buf[65536];
    size_t k;
    data.clear();
    while ((k = fread(buf, 1, sizeof buf, f)) > 0) data.append(buf, k);
    fclose(f);
    return true;
}

// ---------------- where languages are ----------------
// Built in: RCDATA resources named LANG_<CODE> (bryce.rc). A file lang\<code>.txt replaces the built-in one.
// (Built for Linux, as the pacing tool is, there are no resources and no lang folder: English only.)
#ifdef _WIN32
static BOOL CALLBACK enumRes(HMODULE, LPCSTR, LPSTR name, LONG_PTR user) {
    if (IS_INTRESOURCE(name)) return TRUE;
    std::string s = name;
    if (s.compare(0, 5, "LANG_") != 0) return TRUE;
    std::string code = s.substr(5);
    for (char& c : code) c = (char)tolower((unsigned char)c);
    ((std::vector<std::string>*)user)->push_back(code);
    return TRUE;
}
static bool builtIn(const std::string& code, std::string& data) {
    std::string rn = "LANG_" + code;
    for (char& c : rn) c = (char)toupper((unsigned char)c);
    HRSRC r = FindResourceA(nullptr, rn.c_str(), MAKEINTRESOURCEA(10));  // (RT_RCDATA)
    if (!r) return false;
    HGLOBAL g = LoadResource(nullptr, r);
    if (!g) return false;
    data.assign((const char*)LockResource(g), SizeofResource(nullptr, r));
    return true;
}
static std::string exeDir() {
    char p[MAX_PATH] = "";
    GetModuleFileNameA(nullptr, p, MAX_PATH);
    std::string s = p;
    size_t k = s.find_last_of("\\/");
    return k == std::string::npos ? "" : s.substr(0, k + 1);
}
#else
static bool builtIn(const std::string&, std::string&) { return false; }
static std::string exeDir() { return ""; }
#endif
static std::vector<std::string> folders() {
    std::vector<std::string> f{exeDir() + "lang\\"};
    if (!g_langDir.empty() && g_langDir + "lang\\" != f[0]) f.push_back(g_langDir + "lang\\");
    return f;
}
static bool load(const std::string& code, std::string& data) {
    for (const std::string& d : folders())
        if (readFile(d + code + ".txt", data)) return true;
    return builtIn(code, data);
}

std::vector<LangInfo> langList() {
    std::vector<std::string> codes;
#ifdef _WIN32
    EnumResourceNamesA(nullptr, MAKEINTRESOURCEA(10), enumRes, (LONG_PTR)&codes);
    for (const std::string& d : folders()) {
        WIN32_FIND_DATAA fd;
        HANDLE h = FindFirstFileA((d + "*.txt").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) continue;
        do {
            std::string n = fd.cFileName;
            n = n.substr(0, n.size() - 4);
            for (char& c : n) c = (char)tolower((unsigned char)c);
            if (n != "template") codes.push_back(n);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
#endif
    std::sort(codes.begin(), codes.end());
    codes.erase(std::unique(codes.begin(), codes.end()), codes.end());
    std::vector<LangInfo> out{{"", "English"}};
    for (const std::string& c : codes) {
        std::string data;
        if (!load(c, data)) continue;
        LangText t;
        size_t e = data.find("@language ");
        std::string name = c;
        if (e != std::string::npos) {
            size_t k = data.find_first_of("\r\n", e);
            name = data.substr(e + 10, k == std::string::npos ? std::string::npos : k - e - 10);
        }
        out.push_back({c, name});
    }
    std::sort(out.begin() + 1, out.end(), [](const LangInfo& a, const LangInfo& b) { return a.name < b.name; });
    return out;
}

bool langLoad(const std::string& code) {
    g_tr.clear();
    g_lang.clear();
    g_langName = "English";
    if (code.empty()) return true;
    std::string data;
    if (!load(code, data)) { logf("lang: no language \"%s\"; English\n", code.c_str()); return false; }
    LangText t;
    parse(data.data(), data.size(), t);
    g_tr.swap(t.tr);
    g_lang = code;
    g_langName = t.name.empty() ? code : t.name;
    logf("lang: %s (%s), %d strings%s\n", code.c_str(), g_langName.c_str(), (int)g_tr.size(), t.bad ? ", some left in English (see above)" : "");
    return true;
}
