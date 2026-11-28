#pragma once
// System sounds disabled; radio owns its separate audio output.
#define BUE_AUDIO_ENABLED 0
namespace bue {
enum class Sound {Click, Startup, Notice, Success, Error};
void soundPlay(Sound sound);
void soundTick();
void soundSuspend(bool suspended);
}
