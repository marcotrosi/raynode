#ifndef FFMPEG_H
#define FFMPEG_H

#include "raynode.h"

// adds all FFmpeg nodes to the pool, the program "ffmpeg" has to be installed
// the videos that go through the links are only descriptions, they are executed by Save Video and View Frame
// also sets the function that frees them, see rn_pool_set_free_value
extern void ff_pool_add_types(RN_Pool *pool);

#endif // FFMPEG_H

// vim: fdm=marker fmr=<<<,>>>
