#include <ntifs.h>
#include <ntddk.h>

#define IOCTL_DISPATCH CTL_CODE(FILE_DEVICE_UNKNOWN, 0x9A3, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define AUTH_KEY       0x7A3F9C2E1D8B4A56ULL

NTKERNELAPI NTSTATUS IoCreateDriver(_In_opt_ PUNICODE_STRING DriverName, _In_ PDRIVER_INITIALIZE InitializationFunction);

enum {
    OP_AUTH  = 0x1,
    OP_READ  = 0x2,
    OP_WRITE = 0x3,
};

typedef struct _DRIVER_REQUEST {
    ULONG     Operation;
    ULONG     ProcessId;
    ULONGLONG Address;
    ULONG     Size;
    ULONGLONG Key;
    UCHAR     Buffer[512];
} DRIVER_REQUEST, *PDRIVER_REQUEST;

static ULONG_PTR g_DriverBase;
static ULONG     g_DriverSize;
static WCHAR     g_Name[32];

static void BuildPath(WCHAR* dst, const WCHAR* prefix, const WCHAR* name) {
    SIZE_T plen = wcslen(prefix);
    RtlCopyMemory(dst, prefix, plen * sizeof(WCHAR));
    SIZE_T nlen = wcslen(name);
    RtlCopyMemory(dst + plen, name, (nlen + 1) * sizeof(WCHAR));
}

static void GenerateName(void) {
    LARGE_INTEGER t;
    KeQuerySystemTime(&t);
    ULONG seed = (ULONG)(t.QuadPart ^ __rdtsc());
    if (!seed) seed = 0xABCDEF01;

    static const WCHAR chars[] = L"abcdefghijklmnopqrstuvwxyz0123456789";
    for (int i = 0; i < 14; i++) {
        seed = seed * 1664525u + 1013904223u;
        g_Name[i] = chars[(seed >> 16) % 36];
    }
    g_Name[14] = L'\0';
}

static BOOLEAN IsDriverRange(ULONGLONG Address, ULONG Size) {
    return (Address < g_DriverBase + g_DriverSize) && (Address + Size > g_DriverBase);
}

static NTSTATUS ReadMemoryMdl(PEPROCESS Process, PVOID Target, PVOID Buffer, SIZE_T Size) {
    KAPC_STATE apc;
    KeStackAttachProcess(Process, &apc);

    PMDL mdl = IoAllocateMdl(Target, (ULONG)Size, FALSE, FALSE, NULL);
    if (!mdl) {
        KeUnstackDetachProcess(&apc);
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    __try {
        MmProbeAndLockPages(mdl, UserMode, IoReadAccess);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        IoFreeMdl(mdl);
        KeUnstackDetachProcess(&apc);
        return STATUS_ACCESS_VIOLATION;
    }

    KeUnstackDetachProcess(&apc);

    PVOID mapped = MmMapLockedPagesSpecifyCache(
        mdl, KernelMode, MmNonCached, NULL, FALSE, NormalPagePriority);
    if (!mapped) {
        MmUnlockPages(mdl);
        IoFreeMdl(mdl);
        return STATUS_NONE_MAPPED;
    }

    __try {
        RtlCopyMemory(Buffer, mapped, Size);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        MmUnmapLockedPages(mapped, mdl);
        MmUnlockPages(mdl);
        IoFreeMdl(mdl);
        return STATUS_ACCESS_VIOLATION;
    }

    MmUnmapLockedPages(mapped, mdl);
    MmUnlockPages(mdl);
    IoFreeMdl(mdl);
    return STATUS_SUCCESS;
}

static NTSTATUS WriteMemoryMdl(PEPROCESS Process, PVOID Target, PVOID Buffer, SIZE_T Size) {
    KAPC_STATE apc;
    KeStackAttachProcess(Process, &apc);

    PMDL mdl = IoAllocateMdl(Target, (ULONG)Size, FALSE, FALSE, NULL);
    if (!mdl) {
        KeUnstackDetachProcess(&apc);
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    __try {
        MmProbeAndLockPages(mdl, UserMode, IoWriteAccess);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        IoFreeMdl(mdl);
        KeUnstackDetachProcess(&apc);
        return STATUS_ACCESS_VIOLATION;
    }

    KeUnstackDetachProcess(&apc);

    PVOID mapped = MmMapLockedPagesSpecifyCache(
        mdl, KernelMode, MmNonCached, NULL, FALSE, NormalPagePriority);
    if (!mapped) {
        MmUnlockPages(mdl);
        IoFreeMdl(mdl);
        return STATUS_NONE_MAPPED;
    }

    __try {
        RtlCopyMemory(mapped, Buffer, Size);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        MmUnmapLockedPages(mapped, mdl);
        MmUnlockPages(mdl);
        IoFreeMdl(mdl);
        return STATUS_ACCESS_VIOLATION;
    }

    MmUnmapLockedPages(mapped, mdl);
    MmUnlockPages(mdl);
    IoFreeMdl(mdl);
    return STATUS_SUCCESS;
}

static NTSTATUS DispatchCreate(PDEVICE_OBJECT DeviceObject, PIRP Irp) {
    UNREFERENCED_PARAMETER(DeviceObject);
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    stack->FileObject->FsContext = NULL;
    Irp->IoStatus.Status = STATUS_SUCCESS;
    Irp->IoStatus.Information = 0;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return STATUS_SUCCESS;
}

static NTSTATUS DispatchClose(PDEVICE_OBJECT DeviceObject, PIRP Irp) {
    UNREFERENCED_PARAMETER(DeviceObject);
    Irp->IoStatus.Status = STATUS_SUCCESS;
    Irp->IoStatus.Information = 0;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return STATUS_SUCCESS;
}

static NTSTATUS DispatchIoctl(PDEVICE_OBJECT DeviceObject, PIRP Irp) {
    UNREFERENCED_PARAMETER(DeviceObject);
    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);
    NTSTATUS status = STATUS_INVALID_DEVICE_REQUEST;

    if (stack->Parameters.DeviceIoControl.IoControlCode != IOCTL_DISPATCH)
        goto done;

    if (stack->Parameters.DeviceIoControl.InputBufferLength < sizeof(DRIVER_REQUEST))
        goto done;

    PDRIVER_REQUEST req = (PDRIVER_REQUEST)Irp->AssociatedIrp.SystemBuffer;

    if (req->Operation == OP_AUTH) {
        if (req->Key == AUTH_KEY) {
            stack->FileObject->FsContext = (PVOID)1;
            status = STATUS_SUCCESS;
        } else {
            status = STATUS_ACCESS_DENIED;
        }
        goto done;
    }

    if (stack->FileObject->FsContext != (PVOID)1) {
        status = STATUS_ACCESS_DENIED;
        goto done;
    }

    if (req->Size == 0 || req->Size > sizeof(req->Buffer))
        goto done;

    if (req->Address < 0x10000 || req->Address >= 0x7FFFFFFFFFFF)
        goto done;

    if (IsDriverRange(req->Address, req->Size))
        goto done;

    PEPROCESS process = NULL;
    if (!NT_SUCCESS(PsLookupProcessByProcessId((HANDLE)(ULONG_PTR)req->ProcessId, &process))) {
        status = STATUS_NOT_FOUND;
        goto done;
    }

    if (process == PsGetCurrentProcess()) {
        ObDereferenceObject(process);
        status = STATUS_ACCESS_DENIED;
        goto done;
    }

    if (req->Operation == OP_READ)
        status = ReadMemoryMdl(process, (PVOID)req->Address, req->Buffer, req->Size);
    else if (req->Operation == OP_WRITE)
        status = WriteMemoryMdl(process, (PVOID)req->Address, req->Buffer, req->Size);

    ObDereferenceObject(process);

done:
    Irp->IoStatus.Status = status;
    Irp->IoStatus.Information = NT_SUCCESS(status) ? sizeof(DRIVER_REQUEST) : 0;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return status;
}

static VOID DriverUnload(PDRIVER_OBJECT DriverObject) {
    WCHAR buf[64];
    UNICODE_STRING symlink;
    BuildPath(buf, L"\\DosDevices\\", g_Name);
    RtlInitUnicodeString(&symlink, buf);
    IoDeleteSymbolicLink(&symlink);
    if (DriverObject->DeviceObject)
        IoDeleteDevice(DriverObject->DeviceObject);
}

static NTSTATUS DriverInitialize(PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath) {
    UNREFERENCED_PARAMETER(RegistryPath);

    g_DriverBase = (ULONG_PTR)DriverObject->DriverStart;
    g_DriverSize = DriverObject->DriverSize;

    WCHAR deviceBuf[64], symBuf[64];
    BuildPath(deviceBuf, L"\\Device\\", g_Name);
    BuildPath(symBuf, L"\\DosDevices\\", g_Name);

    UNICODE_STRING deviceName, symlink;
    RtlInitUnicodeString(&deviceName, deviceBuf);
    RtlInitUnicodeString(&symlink, symBuf);

    PDEVICE_OBJECT device = NULL;
    NTSTATUS status = IoCreateDevice(DriverObject, 0, &deviceName,
        FILE_DEVICE_UNKNOWN, FILE_DEVICE_SECURE_OPEN, FALSE, &device);
    if (!NT_SUCCESS(status)) return status;

    device->Flags |= DO_BUFFERED_IO;
    device->Flags &= ~DO_DEVICE_INITIALIZING;

    status = IoCreateSymbolicLink(&symlink, &deviceName);
    if (!NT_SUCCESS(status)) {
        IoDeleteDevice(device);
        return status;
    }

    DriverObject->MajorFunction[IRP_MJ_CREATE]         = DispatchCreate;
    DriverObject->MajorFunction[IRP_MJ_CLOSE]          = DispatchClose;
    DriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = DispatchIoctl;
    DriverObject->DriverUnload = DriverUnload;

    return STATUS_SUCCESS;
}

NTSTATUS DriverEntry(PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath) {
    UNREFERENCED_PARAMETER(DriverObject);
    UNREFERENCED_PARAMETER(RegistryPath);

    GenerateName();

    WCHAR driverBuf[64];
    BuildPath(driverBuf, L"\\Driver\\", g_Name);
    UNICODE_STRING driverName;
    RtlInitUnicodeString(&driverName, driverBuf);

    return IoCreateDriver(&driverName, &DriverInitialize);
}
