// The input proc of AudioConverterFillComplexBuffer may supply several packets of a compressed format at once, each with a
// description. A decoder that holds a decoded frame takes no further packet until that frame is read, which isn't an error.
#include <AudioToolbox/AudioToolbox.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define PACKETS 8 // of one call of the input proc
#define CALLS 4

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// A raw AAC-LC frame of silence in stereo
static const unsigned char kSilence[] = { 0x21, 0x00, 0x49, 0x90, 0x02, 0x19, 0x00, 0x23, 0x80 };

static unsigned char g_data[PACKETS * sizeof(kSilence)];
static AudioStreamPacketDescription g_packets[PACKETS];

static OSStatus several_packets(AudioConverterRef converter, UInt32* count, AudioBufferList* data,
	AudioStreamPacketDescription** description, void* user)
{
	int* left = user;

	(void) converter;
	*count = *left ? PACKETS : 0;
	data->mBuffers[0].mData = *left ? g_data : NULL;
	data->mBuffers[0].mDataByteSize = *left ? sizeof(g_data) : 0;
	data->mBuffers[0].mNumberChannels = 2;
	if (description)
		*description = g_packets;
	if (*left)
		(*left)--;
	return noErr;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);

	for (int i = 0; i < PACKETS; i++)
	{
		memcpy(g_data + i * sizeof(kSilence), kSilence, sizeof(kSilence));
		g_packets[i].mStartOffset = i * sizeof(kSilence);
		g_packets[i].mDataByteSize = sizeof(kSilence);
	}

	AudioStreamBasicDescription aac = { 44100, kAudioFormatMPEG4AAC, 0, 0, 1024, 0, 2, 0, 0 };
	AudioStreamBasicDescription pcm = { 44100, kAudioFormatLinearPCM,
		kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked, 8, 1, 8, 2, 32, 0 };
	AudioConverterRef converter = NULL;

	OSStatus status = AudioConverterNew(&aac, &pcm, &converter);
	if (status == kAudioConverterErr_FormatNotSupported)
	{
		printf("SKIP: no host FFmpeg\n");
		return 77;
	}
	CHECK(status == noErr);
	if (status != noErr)
		return 1;

	static float samples[2 * 1024 * PACKETS * CALLS];
	AudioBufferList out = { 1, { { 2, sizeof(samples), samples } } };
	UInt32 frames = 1024 * PACKETS * CALLS;
	int left = CALLS;
	float loudest = 0;

	status = AudioConverterFillComplexBuffer(converter, several_packets, &left, &frames, &out, NULL);
	CHECK(status == noErr);
	// The decoder may keep the frames of its delay
	CHECK(frames >= 1024 * (PACKETS * CALLS - 3) && frames <= 1024 * PACKETS * CALLS);
	CHECK(out.mBuffers[0].mDataByteSize == frames * pcm.mBytesPerFrame);
	for (UInt32 i = 0; i < 2 * frames && i < 2 * 1024 * PACKETS * CALLS; i++)
		if (fabsf(samples[i]) > loudest)
			loudest = fabsf(samples[i]);
	CHECK(loudest < 0.001f);
	CHECK(AudioConverterDispose(converter) == noErr);

	printf("%s (%d failures)\n", g_failures ? "FAIL" : "PASS", g_failures);
	return g_failures != 0;
}
