#include "sounds.h"
namespace bue {
// Startup and system sounds remain disabled. Radio playback is independent.
void soundPlay(Sound) {}
void soundSuspend(bool) {}
void soundTick() {}
}
