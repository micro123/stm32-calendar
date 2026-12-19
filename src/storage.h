#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

bool ext_flash_init(void);
uint32_t ext_flash_size(void);
bool ext_flash_read(uint32_t offset, void *buf, size_t len);
bool ext_flash_program(uint32_t offset, const void *data, size_t len);
bool ext_flash_erase_sector(uint32_t offset);
void storage_status(char *buf, size_t size);
