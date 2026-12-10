/* Example: read the MXB Engine & Tyre Damage bridge from another plugin or program.
 * Free to use (MIT). Build: gcc exemple_lecture.c -o lecture.exe  (or cl exemple_lecture.c)
 * Run it while MX Bikes is on track: it prints the bike state every second. */
#include <windows.h>
#include <stdio.h>
#include "mxb_engine_damage_bridge.h"

int main(void)
{
	HANDLE h = NULL;
	const MXED_Bridge* b = NULL;
	MXED_Bridge copie, avant;
	memset(&avant, 0, sizeof(avant));
	for (;;) {
		if (!b) {
			h = OpenFileMappingA(FILE_MAP_READ, FALSE, MXED_BRIDGE_NAME);
			if (h) b = (const MXED_Bridge*)MapViewOfFile(h, FILE_MAP_READ, 0, 0, sizeof(MXED_Bridge));
			if (!b) { printf("MX Bikes / plugin not running yet...\n"); if (h) CloseHandle(h); h = NULL; Sleep(2000); continue; }
		}
		if (mxed_bridge_read(b, &copie)) {
			printf("%s | engine %.0f%% | tyres %.0f%% / %.0f%% | radiator %.0f%% | bars %+.3f | mud %.0f%%\n",
			       copie.bikeName, copie.engineWear, copie.tyreWear[0], copie.tyreWear[1],
			       copie.radiatorLeak[0] + copie.radiatorLeak[1], copie.handlebarBend, copie.goggleMud * 100.0f);
			if (copie.crashCount != avant.crashCount) printf("  -> CRASH!\n");
			if (copie.repairCount != avant.repairCount) printf("  -> repaired\n");
			avant = copie;
		}
		Sleep(1000);
	}
}
