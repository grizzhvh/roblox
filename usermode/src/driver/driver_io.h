#pragma once

#include <windows.h>
#include <winioctl.h>

#include <string>
#include <cwchar>

#include "../../inc/typedefs.h"

#define IOCTL_DISPATCH CTL_CODE(FILE_DEVICE_UNKNOWN, 0x9A3, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define AUTH_KEY       0x7A3F9C2E1D8B4A56ULL

enum {
    OP_AUTH  = 0x1,
    OP_READ  = 0x2,
    OP_WRITE = 0x3,
};

struct DRIVER_REQUEST {
    u32  operation;
    u32  process_id;
    u64  address;
    u32  size;
    u64  key;
    u8   buffer[512];
};

namespace driver {

    class handle {
    private:
        HANDLE dev{};

        bool send(DRIVER_REQUEST& req) {
            DWORD ret = 0;
            return DeviceIoControl(dev, IOCTL_DISPATCH, &req, sizeof(req), &req, sizeof(req), &ret, nullptr);
        }

    public:
        bool open() {
            if (dev && dev != INVALID_HANDLE_VALUE) return true;

            WCHAR buf[65536];
            DWORD len = QueryDosDeviceW(nullptr, buf, ARRAYSIZE(buf));
            if (!len) return false;

            for (WCHAR* p = buf; *p; p += wcslen(p) + 1) {
                SIZE_T n = wcslen(p);
                if (n < 8 || n > 20)
                    continue;

                bool alpha_num = true;
                for (SIZE_T i = 0; i < n; i++) {
                    WCHAR c = p[i];
                    if (!((c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9'))) {
                        alpha_num = false;
                        break;
                    }
                }
                if (!alpha_num) continue;

                std::wstring path = L"\\\\.\\" + std::wstring(p);
                HANDLE h = CreateFileW(
                    path.c_str(),
                    GENERIC_READ | GENERIC_WRITE,
                    0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr
                );

                if (h == INVALID_HANDLE_VALUE) continue;

                dev = h;
                DRIVER_REQUEST req{};
                req.operation = OP_AUTH;
                req.key = AUTH_KEY;
                if (send(req)) return true;

                CloseHandle(h);
                dev = nullptr;
            }

            return false;
        }

        void close() {
            if (dev && dev != INVALID_HANDLE_VALUE) CloseHandle(dev);
            dev = nullptr;
        }

        ~handle() { close(); }

        bool read(u32 pid, u64 addr, void* dst, u32 size) {
            if (!dev || !dst || size == 0 || size > sizeof(DRIVER_REQUEST::buffer)) return false;

            DRIVER_REQUEST req{};
            req.operation = OP_READ;
            req.process_id = pid;
            req.address = addr;
            req.size = size;

            if (!send(req)) return false;
            memcpy(dst, req.buffer, size);
            return true;
        }

        bool write(u32 pid, u64 addr, const void* src, u32 size) {
            if (!dev || !src || size == 0 || size > sizeof(DRIVER_REQUEST::buffer)) return false;

            DRIVER_REQUEST req{};
            req.operation = OP_WRITE;
            req.process_id = pid;
            req.address = addr;
            req.size = size;
            memcpy(req.buffer, src, size);

            return send(req);
        }

        template <typename T>
        bool read(u32 pid, u64 addr, T& out) { return read(pid, addr, &out, sizeof(T)); }

        template <typename T>
        bool write(u32 pid, u64 addr, const T& in) { return write(pid, addr, &in, sizeof(T)); }

        bool is_open() const { return dev && dev != INVALID_HANDLE_VALUE; }
    };

    singleton(g_driver, driver::handle)
}
