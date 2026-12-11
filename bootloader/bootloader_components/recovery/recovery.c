#include "bootloader_common.h"
#include "bootloader_utility.h"
#include "esp_rom_sys.h"
#include "soc/reset_reasons.h"

void bootloader_hooks_include(void) {}

void bootloader_after_init(void) {
    if (esp_rom_get_reset_reason(0) == RESET_REASON_CPU0_SW) {
        return;
    }

    bootloader_state_t state = {0};
    if (bootloader_utility_load_partition_table(&state) && state.ota[0].offset != 0) {
        bootloader_utility_load_boot_image(&state, 0);
    }
}
