// kAudioConverterPropertyMaximumOutputPacketSize of a converter that decodes to linear PCM is the size of a PCM packet.
#include <AudioToolbox/AudioToolbox.h>
#include <stdio.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int check(UInt32 bits, UInt32 flags)
{
	AudioStreamBasicDescription aac = { 44100, kAudioFormatMPEG4AAC, 0, 0, 1024, 0, 2, 0, 0 };
	AudioStreamBasicDescription pcm = { 44100, kAudioFormatLinearPCM, flags | kAudioFormatFlagIsPacked,
		2 * bits / 8, 1, 2 * bits / 8, 2, bits, 0 };
	AudioConverterRef converter = NULL;

	OSStatus status = AudioConverterNew(&aac, &pcm, &converter);
	if (status == kAudioConverterErr_FormatNotSupported)
		return 0;
	CHECK(status == noErr);
	if (status != noErr)
		return 1;

	UInt32 value = 0, size = sizeof(value);
	CHECK(AudioConverterGetProperty(converter, kAudioConverterPropertyMaximumOutputPacketSize, &size, &value) == noErr);
	CHECK(size == sizeof(value));
	CHECK(value == 2 * bits / 8);

	size = 1;
	CHECK(AudioConverterGetProperty(converter, kAudioConverterPropertyMaximumOutputPacketSize, &size, &value)
		== kAudioConverterErr_BadPropertySizeError);
	CHECK(AudioConverterDispose(converter) == noErr);
	return 1;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);

	if (!check(16, kAudioFormatFlagIsSignedInteger) || !check(32, kAudioFormatFlagIsFloat))
	{
		printf("SKIP: no host FFmpeg\n");
		return 77;
	}

	printf("%s (%d failures)\n", g_failures ? "FAIL" : "PASS", g_failures);
	return g_failures != 0;
}
