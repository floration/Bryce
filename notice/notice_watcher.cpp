// notice_watcher.cpp - shows a Windows popup with the contents of NOTICE.txt
// every time that file changes. Pure Win32, no external libraries.
//
// Usage: notice_watcher.exe [path\to\NOTICE.txt]
//   Default path is NOTICE.txt next to the executable.
// Only one instance runs at a time (named mutex).
#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <shellapi.h>
#include <string>
#include <vector>

static std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    if (n <= 0) { // not valid UTF-8, fall back to the ANSI code page
        n = MultiByteToWideChar(CP_ACP, 0, s.data(), (int)s.size(), nullptr, 0);
        std::wstring w(n, L'\0');
        MultiByteToWideChar(CP_ACP, 0, s.data(), (int)s.size(), &w[0], n);
        return w;
    }
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}

// Reads the whole file, retrying briefly if a writer still has it locked.
static bool ReadFileText(const std::wstring& path, std::string& out) {
    for (int attempt = 0; attempt < 20; ++attempt) {
        HANDLE h = CreateFileW(path.c_str(), GENERIC_READ,
                               FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                               nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) {
            DWORD e = GetLastError();
            if (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND) return false;
            Sleep(50);
            continue;
        }
        out.clear();
        char buf[8192];
        DWORD got = 0;
        while (ReadFile(h, buf, sizeof(buf), &got, nullptr) && got > 0) out.append(buf, got);
        CloseHandle(h);
        return true;
    }
    return false;
}

static std::wstring CleanText(std::string raw) {
    if (raw.size() >= 3 && (unsigned char)raw[0] == 0xEF && (unsigned char)raw[1] == 0xBB &&
        (unsigned char)raw[2] == 0xBF)
        raw.erase(0, 3);  // strip UTF-8 BOM
    std::wstring w = Utf8ToWide(raw);
    while (!w.empty() && (w.back() == L'\r' || w.back() == L'\n' || w.back() == L' ')) w.pop_back();
    if (w.size() > 4000) w = w.substr(0, 4000) + L"\n\n[...truncated]";
    return w;
}

static std::wstring DirOf(const std::wstring& p) {
    size_t i = p.find_last_of(L"\\/");
    return i == std::wstring::npos ? L"." : p.substr(0, i);
}

static std::wstring FullPath(const std::wstring& p) {
    wchar_t buf[MAX_PATH * 4];
    DWORD n = GetFullPathNameW(p.c_str(), (DWORD)(sizeof(buf) / sizeof(buf[0])), buf, nullptr);
    return (n > 0 && n < sizeof(buf) / sizeof(buf[0])) ? std::wstring(buf) : p;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\BryceNoticeWatcher");
    if (GetLastError() == ERROR_ALREADY_EXISTS) return 0;  // already running

    std::wstring path;
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv && argc > 1) {
        path = argv[1];
    } else {
        wchar_t exe[MAX_PATH * 4];
        GetModuleFileNameW(nullptr, exe, (DWORD)(sizeof(exe) / sizeof(exe[0])));
        path = DirOf(exe) + L"\\NOTICE.txt";
    }
    if (argv) LocalFree(argv);
    path = FullPath(path);
    std::wstring dir = DirOf(path);

    // Remember what is there now so we only pop up on changes.
    std::string last;
    bool haveLast = ReadFileText(path, last);

    for (;;) {
        HANDLE ch = FindFirstChangeNotificationW(
            dir.c_str(), FALSE,
            FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_SIZE);
        if (ch == INVALID_HANDLE_VALUE) {  // folder missing: wait and retry
            Sleep(2000);
            continue;
        }
        // Wake on a change notification, or every 2 s as a polling fallback.
        WaitForSingleObject(ch, 2000);
        FindCloseChangeNotification(ch);
        Sleep(250);  // let the writer finish (debounce)

        std::string now;
        if (!ReadFileText(path, now)) { haveLast = false; continue; }
        if (haveLast && now == last) continue;
        last = now;
        haveLast = true;

        std::wstring text = CleanText(now);
        if (text.empty()) continue;  // emptied file: stay quiet
        MessageBeep(MB_ICONINFORMATION);
        MessageBoxW(nullptr, text.c_str(), L"Bryce notice",
                    MB_OK | MB_ICONINFORMATION | MB_TOPMOST | MB_SETFOREGROUND | MB_SYSTEMMODAL);
        // If the file changed while the box was open, the next loop catches it.
    }
    CloseHandle(mutex);
    return 0;
}
