// Copyright (c) 2026 Jahir Fiquitiva
// SPDX-License-Identifier: MIT

// Functions the firmware hands to downloaded apps, on top of the loader's own libc list, which
// has no snprintf, memmove or math. Written in C, because C++ overloads sqrt and the others.

// Only the Sticky build carries the ELF loader.
#ifdef CONFIG_ELF_LOADER

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "private/elf_symbol.h"

const struct esp_elfsym sticky_app_symbols[] = {
    ESP_ELFSYM_EXPORT(snprintf),
    ESP_ELFSYM_EXPORT(vsnprintf),
    ESP_ELFSYM_EXPORT(memmove),
    ESP_ELFSYM_EXPORT(memcmp),
    ESP_ELFSYM_EXPORT(strncpy),
    ESP_ELFSYM_EXPORT(strncmp),
    ESP_ELFSYM_EXPORT(strstr),
    ESP_ELFSYM_EXPORT(strcpy),
    ESP_ELFSYM_EXPORT(strcat),
    ESP_ELFSYM_EXPORT(abs),
    ESP_ELFSYM_EXPORT(sqrt),
    ESP_ELFSYM_EXPORT(sin),
    ESP_ELFSYM_EXPORT(cos),
    ESP_ELFSYM_EXPORT(tan),
    ESP_ELFSYM_EXPORT(atan),
    ESP_ELFSYM_EXPORT(atan2),
    ESP_ELFSYM_EXPORT(hypot),
    ESP_ELFSYM_EXPORT(fabs),
    ESP_ELFSYM_EXPORT(floor),
    ESP_ELFSYM_EXPORT(ceil),
    ESP_ELFSYM_EXPORT(round),
    ESP_ELFSYM_EXPORT(lround),
    ESP_ELFSYM_EXPORT(fmod),
    ESP_ELFSYM_EXPORT(pow),
    ESP_ELFSYM_END,
};

#endif  // CONFIG_ELF_LOADER
