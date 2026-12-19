#ifndef IMAGEMAGICK_H
#define IMAGEMAGICK_H

#include "raynode.h"

// adds all ImageMagick nodes to the pool, the program "magick" (version 7) has to be installed
// the images that go through the links are only commands, they are executed by Save Image, View Image and Image Info
// also sets the function that frees the values, see rn_pool_set_free_value
extern void im_pool_add_types(RN_Pool *pool);

#endif // IMAGEMAGICK_H

// vim: fdm=marker fmr=<<<,>>>
