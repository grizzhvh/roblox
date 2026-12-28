#pragma once

#include <windows.h>
#include <winioctl.h>

#include <string>
#include <cwchar>

#include "../../inc/typedefs.h"

#define IOCTL_READ_MEMORY  CTL_CODE(FILE_DEVICE_UNKNOWN, 0x800, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_WRITE_MEMORY CTL_CODE(FILE_DEVICE_UNKNOWN, 0x801, METHOD_BUFFERED, FILE_ANY_ACCESS)

struct MEM_REQUEST {
    u32  process_id;
    u64  address;
    u32  size;
    u8   buffer[128];
};

namespace driver {

    class handle {
    private:
        HANDLE dev{};

    public:
        bool open() {
            if (dev && dev != INVALID_HANDLE_VALUE) return true;

            WCHAR buf[65536];
            DWORD len = QueryDosDeviceW(nullptr, buf, ARRAYSIZE(buf));
            if (!len) return false;

            for (WCHAR* p = buf; *p; p += wcslen(p) + 1) {
                SIZE_T n = wcslen(p);
                if (n < 4 || _wcsicmp(p + n - 4, L".sys") != 0)
                    continue;

                std::wstring path = L"\\\\.\\" + std::wstring(p);
                HANDLE h = CreateFileW(
                    path.c_str(),
                    GENERIC_READ | GENERIC_WRITE,
                    0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr
                );

                if (h != INVALID_HANDLE_VALUE) {
                    dev = h;
                    return true;
                }
            }

            return false;
        }

        void close() {
            if (dev && dev != INVALID_HANDLE_VALUE) CloseHandle(dev);
            dev = nullptr;
        }

        ~handle() { close(); }

        bool read(u32 pid, u64 addr, void* dst, u32 size) {
            if (!dev || !dst || size == 0 || size > sizeof(MEM_REQUEST::buffer)) return false;

            MEM_REQUEST req{};
            req.process_id = pid;
            req.address = addr;
            req.size = size;

            DWORD ret = 0;
            if (!DeviceIoControl(dev, IOCTL_READ_MEMORY, &req, sizeof(req), &req, sizeof(req), &ret, nullptr))
                return false;

            memcpy(dst, req.buffer, size);
            return true;
        }

        bool write(u32 pid, u64 addr, const void* src, u32 size) {
            if (!dev || !src || size == 0 || size > sizeof(MEM_REQUEST::buffer)) return false;

            MEM_REQUEST req{};
            req.process_id = pid;
            req.address = addr;
            req.size = size;
            memcpy(req.buffer, src, size);

            DWORD ret = 0;
            return DeviceIoControl(dev, IOCTL_WRITE_MEMORY, &req, sizeof(req), &req, sizeof(req), &ret, nullptr);
        }

        template <typename T>
        bool read(u32 pid, u64 addr, T& out) { return read(pid, addr, &out, sizeof(T)); }

        template <typename T>
        bool write(u32 pid, u64 addr, const T& in) { return write(pid, addr, &in, sizeof(T)); }

        bool is_open() const { return dev && dev != INVALID_HANDLE_VALUE; }
    };

    singleton(g_driver, driver::handle)
}