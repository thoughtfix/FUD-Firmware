// Room for a whole line in the USB serial buffer, or not. Never holds a radio up for a computer that
// stopped reading.
// While nobody reads, the driver lets the buffer fill and stops sending; only a write starts it again.
// Whoever just waits for room would wait forever, and the first answers to a computer that opens the
// port were lost. So start the sending here.
#pragma once
#include <hal/usb_serial_jtag_ll.h>

static void usbKick() {
  usb_serial_jtag_ll_txfifo_flush();
  usb_serial_jtag_ll_ena_intr_mask(USB_SERIAL_JTAG_INTR_SERIAL_IN_EMPTY);
}
static bool usbRoom(int n, uint32_t waitMs) {
  for (uint32_t i = 0; Serial.availableForWrite() < n; i++) {
    if (i >= waitMs) return false;
    usbKick();
    vTaskDelay(pdMS_TO_TICKS(1));
  }
  return true;
}
// Every loop while a computer follows: a line that was written can be left waiting the same way.
static void usbKeep() {
  static int whole = 0; int room = Serial.availableForWrite();
  if (room > whole) whole = room;
  if (room < whole) usbKick();
}
