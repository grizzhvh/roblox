#pragma once

#include <windows.h>
#include <winioctl.h>
#include <winternl.h>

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

    using NtCreateFile_t = NTSTATUS(NTAPI*)(
        PHANDLE, ACCESS_MASK, POBJECT_ATTRIBUTES, PIO_STATUS_BLOCK,
        PLARGE_INTEGER, ULONG, ULONG, ULONG, ULONG, PVOID, ULONG);

    using RtlInitUnicodeString_t = VOID(NTAPI*)(PUNICODE_STRING, PCWSTR);

    class handle {
    private:
        HANDLE dev{};

        bool send(DRIVER_REQUEST& req) {
            DWORD ret = 0;
            return DeviceIoControl(dev, IOCTL_DISPATCH, &req, sizeof(req), &req, sizeof(req), &ret, nullptr);
        }

        static void derive_name(WCHAR* out) {
            static const WCHAR chars[] = L"abcdefghijklmnopqrstuvwxyz0123456789";
            u64 k = AUTH_KEY;
            for (int i = 0; i < 14; i++) {
                k = k * 6364136223846793005ULL + 1442695040888963407ULL;
                out[i] = chars[(k >> 32) % 36];
            }
            out[14] = L'\0';
        }

    public:
        bool open() {
            if (dev && dev != INVALID_HANDLE_VALUE) return true;

            HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
            auto nt = (NtCreateFile_t)GetProcAddress(ntdll, "NtCreateFile");
            auto rtl_init = (RtlInitUnicodeString_t)GetProcAddress(ntdll, "RtlInitUnicodeString");
            if (!nt || !rtl_init) return false;

            WCHAR name[16];
            derive_name(name);

            WCHAR path[64] = L"\\Device\\";
            wcscat_s(path, name);

            UNICODE_STRING device_name;
            rtl_init(&device_name, path);

            OBJECT_ATTRIBUTES obj_attr;
            InitializeObjectAttributes(&obj_attr, &device_name, OBJ_CASE_INSENSITIVE, NULL, NULL);

            IO_STATUS_BLOCK io_status{};
            HANDLE h = nullptr;
            NTSTATUS status = nt(&h, GENERIC_READ | GENERIC_WRITE, &obj_attr, &io_status,
                nullptr, 0, 0, FILE_OPEN, 0, nullptr, 0);

            if (status != 0 || !h) return false;

            dev = h;

            DRIVER_REQUEST req{};
            req.operation = OP_AUTH;
            req.key = AUTH_KEY;
            if (send(req)) return true;

            CloseHandle(h);
            dev = nullptr;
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
