#pragma once
#include "common.h"

// Thin wrapper over a gta_sa.exe handle (read + write).
class Memory {
public:
    HANDLE h    = nullptr;
    DWORD  pid  = 0;
    DWORD  lastErr = 0;
    HWND   wnd  = nullptr;

    bool attached() const { return h != nullptr; }

    bool attach(const wchar_t* exe = L"gta_sa.exe") {
        detach();
        lastErr = 0;
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snap == INVALID_HANDLE_VALUE) { lastErr = GetLastError(); return false; }

        PROCESSENTRY32W pe{};
        pe.dwSize = sizeof(pe);
        DWORD found = 0;
        if (Process32FirstW(snap, &pe)) {
            do {
                if (_wcsicmp(pe.szExeFile, exe) == 0) { found = pe.th32ProcessID; break; }
            } while (Process32NextW(snap, &pe));
        }
        CloseHandle(snap);
        if (!found) return false;

        HANDLE p = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION |
                               PROCESS_QUERY_LIMITED_INFORMATION, FALSE, found);
        if (!p) { lastErr = GetLastError(); return false; }
        h = p; pid = found; wnd = nullptr;
        return true;
    }

    void detach() {
        if (h) CloseHandle(h);
        h = nullptr; pid = 0; wnd = nullptr;
    }

    bool alive() const {
        if (!h) return false;
        DWORD code = 0;
        return GetExitCodeProcess(h, &code) && code == STILL_ACTIVE;
    }

    bool readRaw(uint32_t addr, void* buf, size_t size) const {
        if (!h) return false;
        SIZE_T n = 0;
        return ReadProcessMemory(h, (LPCVOID)(uintptr_t)addr, buf, size, &n) && n == size;
    }

    template <class T>
    bool read(uint32_t addr, T& out) const { return readRaw(addr, &out, sizeof(T)); }

    template <class T>
    bool write(uint32_t addr, const T& v) const {
        if (!h) return false;
        SIZE_T n = 0;
        return WriteProcessMemory(h, (LPVOID)(uintptr_t)addr, &v, sizeof(T), &n) && n == sizeof(T);
    }

    // ---- window ----------------------------------------------------------
    void refreshWindow() {
        if (wnd && IsWindow(wnd)) return;
        wnd = nullptr;
        EnumData d{ pid, nullptr, 0 };
        EnumWindows(enumCb, (LPARAM)&d);
        wnd = d.best;
    }

    // client area of the game window in screen coordinates
    bool clientRect(RECT& out) const {
        if (!wnd) return false;
        RECT c{};
        if (!GetClientRect(wnd, &c)) return false;
        POINT tl{ 0, 0 };
        if (!ClientToScreen(wnd, &tl)) return false;
        out.left = tl.x; out.top = tl.y;
        out.right = tl.x + (c.right - c.left);
        out.bottom = tl.y + (c.bottom - c.top);
        return true;
    }

private:
    struct EnumData { DWORD pid; HWND best; long area; };

    static BOOL CALLBACK enumCb(HWND w, LPARAM lp) {
        EnumData* d = (EnumData*)lp;
        DWORD wp = 0;
        GetWindowThreadProcessId(w, &wp);
        if (wp != d->pid || !IsWindowVisible(w) || GetWindow(w, GW_OWNER) != nullptr) return TRUE;
        RECT r{};
        if (!GetClientRect(w, &r)) return TRUE;
        long area = (r.right - r.left) * (r.bottom - r.top);
        if (area > d->area) { d->area = area; d->best = w; }
        return TRUE;
    }
};
