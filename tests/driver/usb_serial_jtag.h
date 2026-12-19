#pragma once
inline bool usbHostActive=false;
inline bool usb_serial_jtag_is_connected() { return usbHostActive; }
