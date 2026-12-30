// The tables of the sound's transform; whole numbers are enough for the player, as every rounding is far below what is heard
    for (int n = 0; n < FILM_TONE / 2; n++) { float a = -3.14159265f * (4 * n + 1) / (4 * FILM_TONE); h->turn[n][0] = (int32_t)(cosf(a) * 2147483000.0f); h->turn[n][1] = (int32_t)(sinf(a) * 2147483000.0f); }
    for (int n = 0; n < 128; n++) { float a = -6.28318531f * n / 256; h->round[n][0] = (int32_t)(cosf(a) * 2147483000.0f); h->round[n][1] = (int32_t)(sinf(a) * 2147483000.0f); }
    for (int n = 0; n < FILM_TONE; n++) h->window[n] = (int32_t)(sinf(3.14159265f * (n + 0.5f) / (2 * FILM_TONE)) * 2147483000.0f);
    for (int n = 0; n < 128; n++) { float s = 16 * powf(2, (n - 8) / 4.0f); h->step[n] = s > 2e9f ? 2000000000 : (int32_t)(s + 0.5f); }
