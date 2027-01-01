#pragma once

enum esp_bt_mode_t { ESP_BT_MODE_BTDM = 3 };
int esp_bt_controller_mem_release(esp_bt_mode_t mode);
