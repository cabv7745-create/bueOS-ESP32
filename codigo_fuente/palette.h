#pragma once
#include <stdint.h>
namespace bue { namespace palette {
// Standard RGB565: red bits 15..11, green 10..5, blue 4..0.
// These are pixel values, not inverted controller values or byte-swapped data.
constexpr uint16_t rgb565(uint8_t r,uint8_t g,uint8_t b){
 return uint16_t((uint16_t(r & 0xf8)<<8) | (uint16_t(g & 0xfc)<<3) | (b>>3));
}
constexpr uint16_t BG_BLACK=rgb565(0,0,0);
constexpr uint16_t BG_DARK=rgb565(18,27,38);
constexpr uint16_t BG_DIALOG=rgb565(32,32,32);
constexpr uint16_t HEADER_BG=rgb565(24,39,55);
constexpr uint16_t GREEN_MAIN=rgb565(51,181,229);
constexpr uint16_t GREEN_DARK=rgb565(0,121,165);
constexpr uint16_t ORANGE_MAIN=rgb565(255,137,0);
constexpr uint16_t ORANGE_LIGHT=rgb565(255,186,49);
constexpr uint16_t ORANGE_DARK=rgb565(205,101,0);
constexpr uint16_t BTN_TOP=rgb565(230,230,230);
constexpr uint16_t BTN_BOT=rgb565(156,153,156);
constexpr uint16_t BTN_BORDER=rgb565(82,85,82);
constexpr uint16_t BTN_DISABLED=rgb565(57,56,57);
constexpr uint16_t INPUT_BG=rgb565(255,255,255);
constexpr uint16_t INPUT_BORDER=rgb565(139,137,139);
constexpr uint16_t TEXT_WHITE=rgb565(255,255,255);
constexpr uint16_t TEXT_BLACK=rgb565(0,0,0);
constexpr uint16_t TEXT_GRAY=rgb565(189,190,189);
constexpr uint16_t TEXT_DIM=rgb565(98,101,98);
constexpr uint16_t DIVIDER=rgb565(49,48,49);
constexpr uint16_t WIN_BORDER=rgb565(106,105,106);
constexpr uint16_t ALERT_RED=rgb565(205,0,0);
constexpr uint16_t WARN_YELLOW=rgb565(255,206,0);
}}
