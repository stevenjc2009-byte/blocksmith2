#include "dim_story.h"

#include "under_link.h"

/* DIM-12: the story loop (dim_story.h). */

int dim_story_next(int here, const bool reached[DIM_COUNT])
{
    int d;

    for (d = 1; d < DIM_COUNT; d++)
        if (dim_info(d)->key_from == here && !reached[d])
            return d;
    return -1;
}

int dim_story_key(int here, int block)
{
    int d = dim_of_key(block);

    return d > 0 && dim_info(d)->key_from == here ? d : -1;
}

void dim_story_reached(bool reached[DIM_COUNT])
{
    const UnderLink *l = under_link();
    int d;

    reached[DIM_HOME] = true;
    for (d = 1; d < DIM_COUNT; d++)
        reached[d] = l->pair[d].linked || l->dim == d;
}

void dim_story_arrive(DimBanner *b, int here, const bool reached[DIM_COUNT])
{
    int d = dim_story_next(here, reached);

    if (d > 0)
        dim_banner_clue(b, d);
}

void dim_story_broke(DimBanner *b, int here, int block, const bool reached[DIM_COUNT])
{
    int d = dim_story_key(here, block);

    if (d > 0 && !reached[d])
        dim_banner_clue(b, d);
}
