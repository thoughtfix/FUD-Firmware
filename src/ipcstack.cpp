// More stack for ESP-IDF's "ipc0" and "ipc1" tasks. The prebuilt Arduino libraries give them 1024
// bytes. Starting Bluetooth runs its interrupt setup on ipc0 and uses nearly all of that, so an
// interrupt at that moment ran off the end and restarted the board at boot (seen on a Cardputer
// ADV: reset=4, core dump in ipc0 under btdm_intr_alloc). The size is compiled into the library,
// so the linker sends task creation through here (-Wl,--wrap in platformio.ini).
#include <Arduino.h>

extern "C" BaseType_t __real_xTaskCreatePinnedToCore(TaskFunction_t fn, const char* name, const uint32_t stack,
                                                     void* arg, UBaseType_t prio, TaskHandle_t* out, const BaseType_t core);
extern "C" BaseType_t __wrap_xTaskCreatePinnedToCore(TaskFunction_t fn, const char* name, const uint32_t stack,
                                                     void* arg, UBaseType_t prio, TaskHandle_t* out, const BaseType_t core) {
  bool ipc = name && name[0] == 'i' && name[1] == 'p' && name[2] == 'c' && (name[3] == '0' || name[3] == '1') && !name[4];
  return __real_xTaskCreatePinnedToCore(fn, name, ipc && stack < 2048 ? 2048 : stack, arg, prio, out, core);
}
