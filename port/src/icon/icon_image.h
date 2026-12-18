/*
 * icon_image.h - square icons of any size from the small icon of a J2ME game, with pixel-art enlargement.
 * Used by the j2icon tool (the .ico of the executable) and by lcdui (the window icon). Reliability: certain.
 */
#ifndef J2ME_ICON_IMAGE_H
#define J2ME_ICON_IMAGE_H

#include <stdint.h>

/* Scale3x (AdvMAME3x) enlargement of an RGBA image: out must hold (3w)*(3h)*4 bytes. */
void icon_scale3x(const uint8_t *rgba, int w, int h, uint8_t *out);

/* An RGBA icon of size x size (malloc'd) from an RGBA image of w x h: the image is centered on a transparent
 * square, enlarged with Scale3x and Scale2x to the smallest multiple of `size` they can reach (factor 2^a 3^b up
 * to 64), then reduced to `size` by averaging boxes of pixels weighted by alpha. Sizes no factor reaches use
 * nearest pixels. NULL if memory runs out or a size is not positive. */
uint8_t *icon_resize(const uint8_t *rgba, int w, int h, int size);

#endif
