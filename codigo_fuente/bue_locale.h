#pragma once
#include <Arduino.h>
namespace bue {
void localeBegin(); bool spanish(); bool languageChosen(); bool setSpanish(bool enabled);
String translate(const String& text);
}
