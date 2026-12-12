// Resolves crash RVAs from ed3e-crash.txt to function names and source lines.
//
// Usage: resolve_pdb <path-to.exe> <path-to.pdb> <rva> [<rva> ...]
// The RVAs are the "offset=" / "frame=" values in ed3e-crash.txt (relative to the module base).

#include <windows.h>
#include <dbghelp.h>

#include <cstdio>
#include <cstdlib>

#pragma comment(lib, "dbghelp.lib")

int main(int argc, char **argv)
{
	if (argc < 4) {
		std::fprintf(stderr, "usage: %s <exe> <pdb> <rva> [<rva> ...]\n", argv[0]);
		return 2;
	}

	HANDLE process = GetCurrentProcess();
	SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES);
	if (!SymInitialize(process, nullptr, FALSE)) {
		std::fprintf(stderr, "SymInitialize failed: %lu\n", GetLastError());
		return 1;
	}

	DWORD64 base = SymLoadModuleEx(process, nullptr, argv[1], argv[2], 0, 0, nullptr, 0);
	if (base == 0) {
		std::fprintf(stderr, "SymLoadModuleEx failed: %lu\n", GetLastError());
		return 1;
	}
	std::printf("module base: 0x%llx\n", static_cast<unsigned long long>(base));

	union {
		SYMBOL_INFO info;
		char buffer[sizeof(SYMBOL_INFO) + 512];
	} symbol;
	symbol.info.SizeOfStruct = sizeof(SYMBOL_INFO);
	symbol.info.MaxNameLen = 511;

	for (int i = 3; i < argc; i++) {
		DWORD64 rva = std::strtoull(argv[i], nullptr, 0);
		DWORD64 address = base + rva;
		DWORD64 displacement = 0;
		IMAGEHLP_LINE64 line {};
		line.SizeOfStruct = sizeof(line);

		std::printf("RVA 0x%llx: ", static_cast<unsigned long long>(rva));
		if (SymFromAddr(process, address, &displacement, &symbol.info)) {
			std::printf("%s + 0x%llx", symbol.info.Name, static_cast<unsigned long long>(displacement));
			DWORD lineDisplacement = 0;
			if (SymGetLineFromAddr64(process, address, &lineDisplacement, &line)) {
				std::printf("   [%s:%lu]", line.FileName, line.LineNumber);
			}
			std::printf("\n");
		} else {
			std::printf("unresolved (%lu)\n", GetLastError());
		}
	}

	SymCleanup(process);
	return 0;
}
