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

static WCHAR g_Name[16];

static void DeriveName(void) {
    static const WCHAR chars[] = L"abcdefghijklmnopqrstuvwxyz0123456789";
    ULONGLONG k = AUTH_KEY;
    for (int i = 0; i < 14; i++) {
        k = k * 6364136223846793005ULL + 1442695040888963407ULL;
        g_Name[i] = chars[(k >> 32) % 36];
    }
    g_Name[14] = L'\0';
}

static void BuildPath(WCHAR* dst, const WCHAR* prefix, const WCHAR* name) {
    SIZE_T plen = wcslen(prefix);
    RtlCopyMemory(dst, prefix, plen * sizeof(WCHAR));
    SIZE_T nlen = wcslen(name);
    RtlCopyMemory(dst + plen, name, (nlen + 1) * sizeof(WCHAR));
}

static ULONGLONG ReadPhysAddr(ULONGLONG pa) {
    MM_COPY_ADDRESS addr;
    addr.PhysicalAddress.QuadPart = (LONGLONG)pa;
    ULONGLONG val = 0;
    SIZE_T bytes = 0;
    if (!NT_SUCCESS(MmCopyMemory(&val, addr, sizeof(val), MM_COPY_MEMORY_PHYSICAL, &bytes)))
        return 0;
    return val;
}

static ULONGLONG TranslateVirtual(ULONGLONG cr3, ULONGLONG va) {
    cr3 &= ~0xFULL;

    ULONGLONG pml4e = ReadPhysAddr(cr3 + ((va >> 39) & 0x1FF) * 8);
    if (!(pml4e & 1)) return 0;

    ULONGLONG pdpte = ReadPhysAddr((pml4e & 0xFFFFFFFFFF000) + ((va >> 30) & 0x1FF) * 8);
    if (!(pdpte & 1)) return 0;
    if (pdpte & 0x80)
        return (pdpte & 0xFFFFFC0000000) + (va & 0x3FFFFFFF);

    ULONGLONG pde = ReadPhysAddr((pdpte & 0xFFFFFFFFFF000) + ((va >> 21) & 0x1FF) * 8);
    if (!(pde & 1)) return 0;
    if (pde & 0x80)
        return (pde & 0xFFFFFFFE00000) + (va & 0x1FFFFF);

    ULONGLONG pte = ReadPhysAddr((pde & 0xFFFFFFFFFF000) + ((va >> 12) & 0x1FF) * 8);
    if (!(pte & 1)) return 0;

    return (pte & 0xFFFFFFFFFF000) + (va & 0xFFF);
}

static ULONGLONG GetProcessCr3(PEPROCESS Process) {
    KAPC_STATE apc;
    KeStackAttachProcess(Process, &apc);
    ULONGLONG cr3 = __readcr3();
    KeUnstackDetachProcess(&apc);
    return cr3;
}

static NTSTATUS ReadPhysicalBuffer(ULONGLONG cr3, ULONGLONG va, PVOID buffer, SIZE_T size) {
    SIZE_T done = 0;
    while (done < size) {
        ULONGLONG phys = TranslateVirtual(cr3, va + done);
        if (!phys) return STATUS_ACCESS_VIOLATION;

        SIZE_T page_left = PAGE_SIZE - ((va + done) & 0xFFF);
        SIZE_T chunk = (size - done < page_left) ? (size - done) : page_left;

        PHYSICAL_ADDRESS pa;
        pa.QuadPart = (LONGLONG)phys;
        PVOID mapped = MmMapIoSpace(pa, chunk, MmNonCached);
        if (!mapped) return STATUS_INSUFFICIENT_RESOURCES;

        __try {
            RtlCopyMemory((PUCHAR)buffer + done, mapped, chunk);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            MmUnmapIoSpace(mapped, chunk);
            return STATUS_ACCESS_VIOLATION;
        }

        MmUnmapIoSpace(mapped, chunk);
        done += chunk;
    }
    return STATUS_SUCCESS;
}

static NTSTATUS WritePhysicalBuffer(ULONGLONG cr3, ULONGLONG va, PVOID buffer, SIZE_T size) {
    SIZE_T done = 0;
    while (done < size) {
        ULONGLONG phys = TranslateVirtual(cr3, va + done);
        if (!phys) return STATUS_ACCESS_VIOLATION;

        SIZE_T page_left = PAGE_SIZE - ((va + done) & 0xFFF);
        SIZE_T chunk = (size - done < page_left) ? (size - done) : page_left;

        PHYSICAL_ADDRESS pa;
        pa.QuadPart = (LONGLONG)phys;
        PVOID mapped = MmMapIoSpace(pa, chunk, MmNonCached);
        if (!mapped) return STATUS_INSUFFICIENT_RESOURCES;

        __try {
            RtlCopyMemory(mapped, (PUCHAR)buffer + done, chunk);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            MmUnmapIoSpace(mapped, chunk);
            return STATUS_ACCESS_VIOLATION;
        }

        MmUnmapIoSpace(mapped, chunk);
        done += chunk;
    }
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

    ULONGLONG cr3 = GetProcessCr3(process);
    ObDereferenceObject(process);

    if (!cr3) {
        status = STATUS_UNSUCCESSFUL;
        goto done;
    }

    if (req->Operation == OP_READ)
        status = ReadPhysicalBuffer(cr3, req->Address, req->Buffer, req->Size);
    else if (req->Operation == OP_WRITE)
        status = WritePhysicalBuffer(cr3, req->Address, req->Buffer, req->Size);

done:
    Irp->IoStatus.Status = status;
    Irp->IoStatus.Information = NT_SUCCESS(status) ? sizeof(DRIVER_REQUEST) : 0;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return status;
}

static VOID DriverUnload(PDRIVER_OBJECT DriverObject) {
    if (DriverObject->DeviceObject)
        IoDeleteDevice(DriverObject->DeviceObject);
}

static NTSTATUS DriverInitialize(PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath) {
    UNREFERENCED_PARAMETER(RegistryPath);

    WCHAR deviceBuf[64];
    BuildPath(deviceBuf, L"\\Device\\", g_Name);

    UNICODE_STRING deviceName;
    RtlInitUnicodeString(&deviceName, deviceBuf);

    PDEVICE_OBJECT device = NULL;
    NTSTATUS status = IoCreateDevice(DriverObject, 0, &deviceName,
        FILE_DEVICE_UNKNOWN, FILE_DEVICE_SECURE_OPEN, FALSE, &device);
    if (!NT_SUCCESS(status)) return status;

    device->Flags |= DO_BUFFERED_IO;
    device->Flags &= ~DO_DEVICE_INITIALIZING;

    DriverObject->MajorFunction[IRP_MJ_CREATE]         = DispatchCreate;
    DriverObject->MajorFunction[IRP_MJ_CLOSE]          = DispatchClose;
    DriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = DispatchIoctl;
    DriverObject->DriverUnload = DriverUnload;

    return STATUS_SUCCESS;
}

NTSTATUS DriverEntry(PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath) {
    UNREFERENCED_PARAMETER(DriverObject);
    UNREFERENCED_PARAMETER(RegistryPath);

    DeriveName();

    WCHAR driverBuf[64];
    BuildPath(driverBuf, L"\\Driver\\", g_Name);
    UNICODE_STRING driverName;
    RtlInitUnicodeString(&driverName, driverBuf);

    return IoCreateDriver(&driverName, &DriverInitialize);
}
