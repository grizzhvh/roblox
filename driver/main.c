#include <ntifs.h>
#include <ntddk.h>

#define IOCTL_READ_MEMORY  CTL_CODE(FILE_DEVICE_UNKNOWN, 0x800, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_WRITE_MEMORY CTL_CODE(FILE_DEVICE_UNKNOWN, 0x801, METHOD_BUFFERED, FILE_ANY_ACCESS)

NTKERNELAPI NTSTATUS IoCreateDriver(_In_opt_ PUNICODE_STRING DriverName, _In_ PDRIVER_INITIALIZE InitializationFunction);
NTKERNELAPI NTSTATUS MmCopyVirtualMemory(PEPROCESS SourceProcess, PVOID SourceAddress, PEPROCESS TargetProcess, PVOID TargetAddress, SIZE_T BufferSize, KPROCESSOR_MODE PreviousMode, PSIZE_T ReturnSize);

typedef struct _MEM_REQUEST {
    ULONG ProcessId;
    ULONGLONG Address;
    ULONG Size;
    UCHAR Buffer[128];
} MEM_REQUEST, * PMEM_REQUEST;

static ULONG_PTR g_DriverBase;
static ULONG g_DriverSize;
static WCHAR g_RandomName[32];

static void BuildPath(WCHAR* dst, const WCHAR* prefix, const WCHAR* name) {
    SIZE_T plen = wcslen(prefix);
    RtlCopyMemory(dst, prefix, plen * sizeof(WCHAR));
    SIZE_T nlen = wcslen(name);
    RtlCopyMemory(dst + plen, name, (nlen + 1) * sizeof(WCHAR));
}

static void GenerateRandomName(void) {
    LARGE_INTEGER t;
    KeQuerySystemTime(&t);
    ULONG seed = (ULONG)t.QuadPart ^ (ULONG)__rdtsc();
    if (!seed) seed = 0x12345678;

    static const WCHAR chars[] = L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    const ULONG nameLen = 12;
    for (ULONG i = 0; i < nameLen; i++) {
        seed = seed * 1664525u + 1013904223u;
        g_RandomName[i] = chars[(seed >> 16) % 62];
    }
    g_RandomName[nameLen] = L'.';
    g_RandomName[nameLen + 1] = L's';
    g_RandomName[nameLen + 2] = L'y';
    g_RandomName[nameLen + 3] = L's';
    g_RandomName[nameLen + 4] = L'\0';
}

static BOOLEAN IsDriverRange(ULONGLONG Address, ULONG Size) {
    ULONGLONG End = Address + Size;
    return (Address < g_DriverBase + g_DriverSize) && (End > g_DriverBase);
}

static NTSTATUS ReadProcessMemory(PEPROCESS Process, PVOID Address, PVOID Buffer, SIZE_T Size) {
    SIZE_T bytes = 0;
    return MmCopyVirtualMemory(Process, Address, PsGetCurrentProcess(), Buffer, Size, KernelMode, &bytes);
}

static NTSTATUS WriteProcessMemory(PEPROCESS Process, PVOID Address, PVOID Buffer, SIZE_T Size) {
    SIZE_T bytes = 0;
    return MmCopyVirtualMemory(PsGetCurrentProcess(), Buffer, Process, Address, Size, KernelMode, &bytes);
}

static NTSTATUS DispatchCreateClose(PDEVICE_OBJECT DeviceObject, PIRP Irp) {
    UNREFERENCED_PARAMETER(DeviceObject);
    Irp->IoStatus.Status = STATUS_SUCCESS;
    Irp->IoStatus.Information = 0;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return STATUS_SUCCESS;
}

static NTSTATUS DispatchIoctl(PDEVICE_OBJECT DeviceObject, PIRP Irp) {
    UNREFERENCED_PARAMETER(DeviceObject);
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    ULONG code = stack->Parameters.DeviceIoControl.IoControlCode;
    ULONG inputLen = stack->Parameters.DeviceIoControl.InputBufferLength;
    NTSTATUS status = STATUS_INVALID_DEVICE_REQUEST;

    if (inputLen >= sizeof(MEM_REQUEST)) {
        PMEM_REQUEST req = Irp->AssociatedIrp.SystemBuffer;
        if (req->Size > 0 && req->Size <= sizeof(req->Buffer) &&
            req->Address >= 0x10000 && req->Address < 0x7FFFFFFFFFFF &&
            !IsDriverRange(req->Address, req->Size)) {
            PEPROCESS Process = NULL;
            if (NT_SUCCESS(PsLookupProcessByProcessId((HANDLE)(ULONG_PTR)req->ProcessId, &Process))) {
                if (code == IOCTL_READ_MEMORY)
                    status = ReadProcessMemory(Process, (PVOID)req->Address, req->Buffer, req->Size);
                else if (code == IOCTL_WRITE_MEMORY)
                    status = WriteProcessMemory(Process, (PVOID)req->Address, req->Buffer, req->Size);
                ObDereferenceObject(Process);
            }
            else {
                status = STATUS_NOT_FOUND;
            }
        }
    }

    Irp->IoStatus.Status = status;
    Irp->IoStatus.Information = NT_SUCCESS(status) ? sizeof(MEM_REQUEST) : 0;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return status;
}

static VOID DriverUnload(PDRIVER_OBJECT DriverObject) {
    UNICODE_STRING symlink;
    WCHAR symBuf[64];
    BuildPath(symBuf, L"\\DosDevices\\", g_RandomName);
    RtlInitUnicodeString(&symlink, symBuf);
    IoDeleteSymbolicLink(&symlink);
    if (DriverObject->DeviceObject) IoDeleteDevice(DriverObject->DeviceObject);
}

static NTSTATUS DriverInitialize(PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath) {
    UNREFERENCED_PARAMETER(RegistryPath);

    g_DriverBase = (ULONG_PTR)&DriverInitialize & ~0xFFFULL;
    g_DriverSize = 0x100000;

    WCHAR deviceBuf[64], symBuf[64];
    BuildPath(deviceBuf, L"\\Device\\", g_RandomName);
    BuildPath(symBuf, L"\\DosDevices\\", g_RandomName);

    UNICODE_STRING deviceName, symlink;
    RtlInitUnicodeString(&deviceName, deviceBuf);
    RtlInitUnicodeString(&symlink, symBuf);

    PDEVICE_OBJECT device = NULL;
    NTSTATUS status = IoCreateDevice(DriverObject, 0, &deviceName,
        FILE_DEVICE_UNKNOWN, FILE_DEVICE_SECURE_OPEN, FALSE, &device);
    if (!NT_SUCCESS(status)) return status;

    device->Flags &= ~DO_DEVICE_INITIALIZING;

    status = IoCreateSymbolicLink(&symlink, &deviceName);
    if (!NT_SUCCESS(status)) { IoDeleteDevice(device); return status; }

    DriverObject->MajorFunction[IRP_MJ_CREATE] = DispatchCreateClose;
    DriverObject->MajorFunction[IRP_MJ_CLOSE] = DispatchCreateClose;
    DriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = DispatchIoctl;
    DriverObject->DriverUnload = DriverUnload;

    return STATUS_SUCCESS;
}

NTSTATUS DriverEntry(PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath) {
    UNREFERENCED_PARAMETER(DriverObject);
    UNREFERENCED_PARAMETER(RegistryPath);

    GenerateRandomName();

    WCHAR driverBuf[64];
    BuildPath(driverBuf, L"\\Driver\\", g_RandomName);
    UNICODE_STRING driverName;
    RtlInitUnicodeString(&driverName, driverBuf);

    return IoCreateDriver(&driverName, &DriverInitialize);
}