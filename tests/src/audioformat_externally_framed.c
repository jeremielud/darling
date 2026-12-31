// kAudioFormatProperty_FormatIsExternallyFramed tells whether a format requires packet descriptions.
#include <AudioToolbox/AudioToolbox.h>
#include <stdio.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static UInt32 framed(const AudioStreamBasicDescription* format)
{
	UInt32 value = 99, size = 0;

	CHECK(AudioFormatGetPropertyInfo(kAudioFormatProperty_FormatIsExternallyFramed, sizeof(*format), format, &size) == noErr);
	CHECK(size == sizeof(value));
	size = sizeof(value);
	CHECK(AudioFormatGetProperty(kAudioFormatProperty_FormatIsExternallyFramed, sizeof(*format), format, &size, &value) == noErr);
	CHECK(size == sizeof(value));
	return value;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);

	AudioStreamBasicDescription aac = { 44100, kAudioFormatMPEG4AAC, 0, 0, 1024, 0, 2, 0, 0 };
	AudioStreamBasicDescription pcm = { 44100, kAudioFormatLinearPCM,
		kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked, 4, 1, 4, 2, 16, 0 };

	CHECK(framed(&aac) == 1);
	CHECK(framed(&pcm) == 0);

	UInt32 value = 0, size = 1;
	CHECK(AudioFormatGetProperty(kAudioFormatProperty_FormatIsExternallyFramed, sizeof(pcm), &pcm, &size, &value) != noErr);

	printf("%s (%d failures)\n", g_failures ? "FAIL" : "PASS", g_failures);
	return g_failures != 0;
}
