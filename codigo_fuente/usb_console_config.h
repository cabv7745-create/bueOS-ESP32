#pragma once
// Prevent a future build/export from silently reclaiming touch GPIO20/21.
#if !defined(ARDUINO_USB_CDC_ON_BOOT) || !ARDUINO_USB_CDC_ON_BOOT || !defined(ARDUINO_USB_MODE) || ARDUINO_USB_MODE != 1
#error "bueOS requires native USB CDC: ARDUINO_USB_MODE=1 and ARDUINO_USB_CDC_ON_BOOT=1; UART0 conflicts with touch GPIO20/21"
#endif
