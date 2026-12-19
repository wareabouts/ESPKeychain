#pragma once
#include <driver/usb_serial_jtag.h>

// Frame traffic from a USB host is detectable even with a closed serial
// monitor. Wall chargers and the battery charger's status LED are separate.
inline bool usbHostPresent() { return usb_serial_jtag_is_connected(); }
