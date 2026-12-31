// Copyright (C) 2026 Darling developers
//
// kAudioDevicePropertyStreamFormats of a device: the AudioStreamBasicDescriptions that it supports. The current format
// (kAudioDevicePropertyStreamFormat) is one of them, and so is each of the available nominal sample rates.
#include <CoreAudio/CoreAudio.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;

static void expect(const char* what, int ok)
{
	if (!ok)
	{
		printf("FAIL: %s\n", what);
		failures++;
	}
}

int main(void)
{
	AudioDeviceID device = kAudioObjectUnknown;
	UInt32 size = sizeof(device);

	if (AudioHardwareGetProperty(kAudioHardwarePropertyDefaultOutputDevice, &size, &device) != noErr || device == kAudioObjectUnknown)
	{
		printf("SKIP: no default output device\n");
		return 0;
	}

	AudioStreamBasicDescription current = { 0 };
	size = sizeof(current);
	expect("the current format", AudioDeviceGetProperty(device, 0, false, kAudioDevicePropertyStreamFormat, &size, &current) == noErr);

	size = 0;
	OSStatus status = AudioDeviceGetPropertyInfo(device, 0, false, kAudioDevicePropertyStreamFormats, &size, NULL);
	expect("the size of the list", status == noErr && size >= sizeof(current) && size % sizeof(current) == 0);
	if (failures)
	{
		printf("status %d, size %u\n", (int) status, (unsigned) size);
		return 1;
	}

	AudioStreamBasicDescription* formats = calloc(1, size);
	expect("the list", AudioDeviceGetProperty(device, 0, false, kAudioDevicePropertyStreamFormats, &size, formats) == noErr);
	const UInt32 count = size / sizeof(*formats);
	int found = 0;
	for (UInt32 i = 0; i < count; i++)
	{
		expect("a format with channels and a sample rate", formats[i].mChannelsPerFrame > 0 && formats[i].mSampleRate > 0);
		found |= formats[i].mFormatID == current.mFormatID && formats[i].mSampleRate == current.mSampleRate
			&& formats[i].mChannelsPerFrame == current.mChannelsPerFrame;
	}
	expect("the current format is in the list", found);

	AudioValueRange rates[64];
	size = sizeof(rates);
	if (AudioDeviceGetProperty(device, 0, false, kAudioDevicePropertyAvailableNominalSampleRates, &size, rates) == noErr)
		for (UInt32 r = 0; r < size / sizeof(*rates); r++)
		{
			found = 0;
			for (UInt32 i = 0; i < count; i++)
				found |= formats[i].mSampleRate >= rates[r].mMinimum && formats[i].mSampleRate <= rates[r].mMaximum;
			expect("each available sample rate has a format", found);
		}
	free(formats);

	if (!failures)
		printf("PASS\n");
	return failures != 0;
}
