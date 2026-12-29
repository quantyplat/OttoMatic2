// AUDIOLATENCY.C
// How long a sound takes from the game to the ears. Almost nothing with loudspeakers, a fifth of a second with wireless headphones.
// (No game.h here: the headers of the system and those of Pomme define the same types.)
// This file is part of Otto Matic. https://github.com/jorio/ottomatic

float GetAudioLatency(void);									// seconds; 0 if the system doesn't tell

#if   defined(__APPLE__)

#include <CoreAudio/CoreAudio.h>

static UInt32 GetValue(AudioObjectID object, AudioObjectPropertySelector selector, AudioObjectPropertyScope scope)
{
	AudioObjectPropertyAddress address = {selector, scope, 0};
	UInt32 value = 0, size = sizeof(value);
	return AudioObjectGetPropertyData(object, &address, 0, NULL, &size, &value) == noErr ? value : 0;
}

float GetAudioLatency(void)
{
	AudioObjectID device = GetValue(kAudioObjectSystemObject, kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal);
	AudioObjectPropertyAddress address = {kAudioDevicePropertyNominalSampleRate, kAudioObjectPropertyScopeGlobal, 0};
	Float64 rate = 0;
	UInt32 size = sizeof(rate);
	if (device == kAudioObjectUnknown || AudioObjectGetPropertyData(device, &address, 0, NULL, &size, &rate) != noErr || rate <= 0)
		return 0;

	UInt32 frames = GetValue(device, kAudioDevicePropertyLatency, kAudioObjectPropertyScopeOutput)
				+ GetValue(device, kAudioDevicePropertySafetyOffset, kAudioObjectPropertyScopeOutput)
				+ GetValue(device, kAudioDevicePropertyBufferFrameSize, kAudioObjectPropertyScopeOutput);

	AudioObjectID streams[8];
	size = sizeof(streams);
	address = (AudioObjectPropertyAddress) {kAudioDevicePropertyStreams, kAudioObjectPropertyScopeOutput, 0};
	if (AudioObjectGetPropertyData(device, &address, 0, NULL, &size, streams) == noErr && size >= sizeof(streams[0]))
		frames += GetValue(streams[0], kAudioStreamPropertyLatency, kAudioObjectPropertyScopeGlobal);
	return (float) (frames / rate);
}

#else

float GetAudioLatency(void)
{
	return 0;
}

#endif
