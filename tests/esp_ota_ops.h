#pragma once
struct esp_partition_t { unsigned size; };
inline esp_partition_t testSlot{1310720};
inline const esp_partition_t* esp_ota_get_running_partition() { return &testSlot; }
