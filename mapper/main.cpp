#ifndef KDLIBMODE

#include <Windows.h>
#include <string>
#include <vector>
#include <filesystem>

#include "kdmapper.hpp"
#include "utils.hpp"
#include "intel_driver.hpp"

LONG WINAPI CrashHandler(EXCEPTION_POINTERS*) {
	if (intel_driver::hDevice)
		intel_driver::Unload();
	return EXCEPTION_EXECUTE_HANDLER;
}

static void ClearEventLogs() {
	const wchar_t* logs[] = { L"System", L"Security", L"Application" };
	for (auto& name : logs) {
		HANDLE hLog = OpenEventLogW(nullptr, name);
		if (hLog) {
			ClearEventLogW(hLog, nullptr);
			CloseEventLog(hLog);
		}
	}
}

int wmain(const int argc, wchar_t** argv) {
	SetUnhandledExceptionFilter(CrashHandler);

	if (argc < 2)
		return -1;

	int drvIndex = -1;
	for (int i = 1; i < argc; i++) {
		if (std::filesystem::path(argv[i]).extension().string().compare(".sys") == 0) {
			drvIndex = i;
			break;
		}
	}

	if (drvIndex <= 0)
		return -1;

	const std::wstring driver_path = argv[drvIndex];
	if (!std::filesystem::exists(driver_path))
		return -1;

	if (!NT_SUCCESS(intel_driver::Load()))
		return -1;

	std::vector<uint8_t> raw_image = { 0 };
	if (!kdmUtils::ReadFileToMemory(driver_path, &raw_image)) {
		intel_driver::Unload();
		return -1;
	}

	NTSTATUS exitCode = 0;
	if (!kdmapper::MapDriver(raw_image.data(), 0, 0, false, true, kdmapper::AllocationMode::AllocatePool, false, nullptr, &exitCode)) {
		intel_driver::Unload();
		return -1;
	}

	intel_driver::Unload();
	ClearEventLogs();
	return 0;
}

#endif
