/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Margen contributors */

#include "helpers.h"

int main(void)
{
    margen_window_init init;
    margen_window_init_default(&init);
    init.html = S("<h1>Hello</h1>");
    init.width = 390;
    init.height = 844;
    init.device_pixel_ratio = 3;

    margen_window* phone = NULL;
    check(margen_window_new(&init, &phone));
    printf("%u %u\n", margen_window_inner_width(phone), margen_window_inner_height(phone));

    init.color_scheme = S("sepia");
    margen_window* wrong = NULL;
    if (margen_window_new(&init, &wrong) != MARGEN_OK)
        print(margen_last_error_name());

    margen_window_release(phone);
    return 0;
}
