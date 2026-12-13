#ifndef EFFECTS_
#define EFFECTS_

#include "arena.h"

int rect_shadow_effect(u8* pixel, u32 stride, u32 xi, u32 yi, u32 xf, u32 yf, f32 darkness_level) {
	if (!pixel) {
		fprintf(stderr, "[ERROR] : Invalid Pixel pointer: %p\n", pixel);
		return 0;
	}

	f32 factor = 1.0f - darkness_level;

	for (int x = xi; x <= xf; x++){
        for (int y = yi; y <= yf; y++){
            u32 index = y * stride + x * 4;
            
            pixel[index + 0] *= factor;
			pixel[index + 1] *= factor;
			pixel[index + 2] *= factor;
		}
    }
	return 1;
}


int rect_bright_effect(u8* pixel, u32 stride, u32 xi, u32 yi, u32 xf, u32 yf, f32 brightness_level) {
    if (!pixel) {
        fprintf(stderr, "[ERROR] : Invalid, pixel pointer: %p\n", pixel);
        return 0;
    }

    for (u32 y = yi; y <= yf; y++) {
        for (u32 x = xi; x <= xf; x++) {
            u32 index = y * stride + x * 4;

            pixel[index + 0] = (u8)min(255.0f, pixel[index + 0] * brightness_level);
            pixel[index + 1] = (u8)min(255.0f, pixel[index + 1] * brightness_level);
            pixel[index + 2] = (u8)min(255.0f, pixel[index + 2] * brightness_level);
        }
    }

    return 1;
}



#endif
