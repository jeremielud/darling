// A program can have a few hundred forks open at once, each with a reference number and a mark of its own.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define FORKS 300

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);

	static FSIORefNum forks[FORKS];
	char path[] = "/tmp/many-forks-XXXXXX";
	int fd = mkstemp(path);
	CHECK(write(fd, "0123456789", 10) == 10);
	close(fd);

	FSRef ref;
	CHECK(FSPathMakeRef((const UInt8*) path, &ref, NULL) == noErr);

	int opened = 0;
	OSErr err = noErr;
	while (opened < FORKS && (err = FSOpenFork(&ref, 0, NULL, fsRdPerm, &forks[opened])) == noErr)
		opened++;
	CHECK(err == noErr);
	CHECK(opened == FORKS);

	for (int i = 0; i < opened; i++)
		CHECK(FSSetForkPosition(forks[i], fsFromStart, i % 10) == noErr);
	for (int i = 0; i < opened; i++)
	{
		char byte = 0;
		ByteCount count = 0;
		CHECK(FSReadFork(forks[i], fsAtMark, 0, 1, &byte, &count) == noErr);
		CHECK(count == 1 && byte == '0' + i % 10);
	}
	for (int i = 0; i < opened; i++)
		CHECK(FSCloseFork(forks[i]) == noErr);

	unlink(path);
	printf("%s (%d failures)\n", g_failures ? "FAIL" : "PASS", g_failures);
	return g_failures != 0;
}
