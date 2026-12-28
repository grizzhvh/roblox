#pragma once

#include "typedefs.h"

#include <windows.h>
#include <TlHelp32.h>

#include <string>

namespace memory
{
    class process
    {
    private:
        HANDLE handle{};
        u32 pid{};

    public:
        process() = default;

        ~process() {
            disconnect();
        }

        process(const process&) = delete;
        process& operator=(const process&) = delete;

        // find a process by its executable name
        u32 find_process(const std::wstring& name) {
            HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);

            if (snapshot == INVALID_HANDLE_VALUE)
                return 0;

            PROCESSENTRY32W entry{};
            entry.dwSize = sizeof(entry);

            u32 found = 0;

            if (Process32FirstW(snapshot, &entry)) {
                do {
                    if (_wcsicmp(name.c_str(), entry.szExeFile) == 0) {
                        found = entry.th32ProcessID;
                        break;
                    }
                } while (Process32NextW(snapshot, &entry));
            }

            CloseHandle(snapshot);
            return found;
        }

        // connect to a process with query-only access
        bool connect(const std::wstring& name) {
            disconnect();

            const auto process_id = find_process(name);

            if (!process_id)
                return false;

            const auto process_handle = OpenProcess(
                PROCESS_QUERY_LIMITED_INFORMATION,
                FALSE,
                process_id
            );

            if (!process_handle)
                return false;

            handle = process_handle;
            pid = process_id;

            return true;
        }

        void disconnect() {
            if (handle) {
                CloseHandle(handle);
                handle = nullptr;
            }

            pid = 0;
        }

        // are we connected?
        inline bool is_connected() const noexcept {
            return handle != nullptr;
        }

        inline u32 get_pid() const noexcept {
            return pid;
        }

        inline HANDLE get_handle() const noexcept {
            return handle;
        }

        u64 get_module_base(const std::wstring& module) const {
            if (!pid) return 0;

            HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
            if (snap == INVALID_HANDLE_VALUE) return 0;

            MODULEENTRY32W me{};
            me.dwSize = sizeof(me);
            u64 base = 0;

            if (Module32FirstW(snap, &me)) {
                do {
                    if (_wcsicmp(me.szModule, module.c_str()) == 0) {
                        base = (u64)me.modBaseAddr;
                        break;
                    }
                } while (Module32NextW(snap, &me));
            }

            CloseHandle(snap);
            return base;
        }

        u64 get_module_size(const std::wstring& module) const {
            if (!pid) return 0;

            HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
            if (snap == INVALID_HANDLE_VALUE) return 0;

            MODULEENTRY32W me{};
            me.dwSize = sizeof(me);
            u64 size = 0;

            if (Module32FirstW(snap, &me)) {
                do {
                    if (_wcsicmp(me.szModule, module.c_str()) == 0) {
                        size = (u64)me.modBaseSize;
                        break;
                    }
                } while (Module32NextW(snap, &me));
            }

            CloseHandle(snap);
            return size;
        }
    };

    singleton(g_process, memory::process)
}