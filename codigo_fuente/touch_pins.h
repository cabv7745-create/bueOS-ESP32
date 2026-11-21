#pragma once
#include <stdint.h>
// Explicit routable I2C pins; native USB GPIO19/20 remain unused.
constexpr int TOUCH_SDA = 4;
constexpr int TOUCH_SCL = 2;
constexpr uint8_t TOUCH_ADDRESS = 0x38;
// Conservative speed for jumper wires; retain the raw diagnostic read format.
constexpr uint32_t TOUCH_I2C_HZ = 100000;

constexpr int TOUCH_RST = 1;

// Native portrait sensor bounds. Change only after measuring corner readings.
constexpr int TOUCH_X_MIN=0, TOUCH_X_MAX=239;
constexpr int TOUCH_Y_MIN=0, TOUCH_Y_MAX=319;
constexpr bool TOUCH_SWAP_XY=false;
// Normal portrait: raw top-left maps to display (0,0).
// No mounting rotation or axis mirroring; display is 240 wide by 320 high.
constexpr bool TOUCH_MIRROR_X=false;
constexpr bool TOUCH_MIRROR_Y=false;
static_assert(TOUCH_X_MAX>TOUCH_X_MIN && TOUCH_Y_MAX>TOUCH_Y_MIN,"Invalid touch bounds");
