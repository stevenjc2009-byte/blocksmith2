#ifndef SURVIVE_BUCKET_H
#define SURVIVE_BUCKET_H

#include <stdbool.h>

#include "dropped.h"
#include "survive.h"

/* bkt- group: buckets in the game (bucket.h): the 3DS glue, split from
 * survive.c (400-line rule). 3DS only. */

/* L with a bucket in hand: aim its own way (bucket_aim()) and take up or
 * pour out (bucket_use()), a full bucket with no room dropping into d; a
 * splash for water, the place sound for lava, the hand swinging and the
 * meshes round the cell rebuilt. True if a bucket was in hand (L then does
 * nothing else, even when the bucket did nothing), *ok false only if a
 * rebuild ran out of memory; false, doing nothing, with no bucket. */
bool survive_bucket_use(const SurviveParts *sp, Dropped *d, bool *ok);

#endif
