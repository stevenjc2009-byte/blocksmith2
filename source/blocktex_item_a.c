#include "blocktex.h"
#include "item_art.h"

/* The food and drops: ITM-23 gold nugget, ITM-22 feather, ITM-10 egg. */

#define N (TILE_IM_END - TILE_IM_FIRST)

static const ItemArt k_art[N] = {
    [TILE_GOLD_NUGGET - TILE_IM_FIRST] = { /* ITM-23: a small lump of gold */
      "o6a4a00ne8b820Nfff0a0",
      { "................",
        "................",
        "................",
        "................",
        "................",
        "......ooo.......",
        ".....oNnno......",
        "....oNnnnnoo....",
        "....onnnnnnno...",
        "....onnnnnnno...",
        ".....onnnnno....",
        "......ooooo.....",
        "................",
        "................",
        "................",
        "................" } },
    [TILE_FEATHER - TILE_IM_FIRST] = { /* ITM-22: a white quill feather, tip down-left */
      "o4a4a5aWf4f4f8gcfd2dcs9aa0b4qc9b27a",
      { "..............oo",
        "............ooWo",
        "..........ooWWgo",
        "........ooWWWggo",
        "......ooWWWWggso",
        ".....oWWWWgggso.",
        "....oWWWWgggsso.",
        "...oWWWWggsso...",
        "..oWWWWgsso.....",
        "..oWWWgsso......",
        ".oWWgssoo.......",
        ".ogssoo.........",
        "oqso............",
        "oqo.............",
        "oo..............",
        "................" } },
    [TILE_EGG - TILE_IM_FIRST] = { /* ITM-10: a pale brown egg */
      "o6b4a2eEeedcb0Dc9a070wfff6e0",
      { "................",
        "................",
        "......oooo......",
        ".....oEEEEo.....",
        "....oEwEEEEo....",
        "....oEwEEEEo....",
        "...oEEEEEEEEo...",
        "...oEEEEEEEDo...",
        "...oEEEEEEEDo...",
        "...oEEEEEEDDo...",
        "....oEEEEDDo....",
        "....oDEEDDDo....",
        ".....oDDDDo.....",
        "......oooo......",
        "................",
        "................" } },
    [TILE_GOLDEN_APPLE - TILE_IM_FIRST] = { /* ITM-7: a gold apple with a green leaf */
      "o7a4a00Gffd83agfbc020db88a10hfff6a0l4a9a2as6a4a1a",
      { "................",
        ".........s......",
        "........sl.ll...",
        "...ooooosooooo..",
        "..oGGGGGGGGGGGo.",
        ".oGhhGGGGGGGGGgo",
        ".oGhGGGGGGGGGggo",
        ".oGGGGGGGGGGGggo",
        ".oGGGGGGGGGGggdo",
        ".oGGGGGGGGGgggdo",
        ".oggGGGGGGgggddo",
        "..oggGGGgggdddo.",
        "..oogggggggddoo.",
        "...ooogggdddoo..",
        ".....ooooooo....",
        "................" } },
    [TILE_COOKIE - TILE_IM_FIRST] = { /* ITM-9: a round cookie with chocolate chips */
      "o6a4420Cd9a35acb9803ak4a2a14hf0c987",
      { "................",
        "................",
        "................",
        "....oooooooo....",
        "..ooChhCCCCCoo..",
        ".oChhCCCkCCCCCo.",
        ".oChCCCCCCCkCCo.",
        "oCCCCkCCCCCCCCco",
        "oCCCCCCCCkCCCCco",
        "oCCkCCCCCCCCCcco",
        ".oCCCCCkCCCCcco.",
        ".occCCCCCCCcco..",
        "..ooccccccoo....",
        "....oooooooo....",
        "................",
        "................" } },
};

const ItemArt *item_art_a(int tile)
{
    const ItemArt *a = tile >= TILE_IM_FIRST && tile < TILE_IM_END ? &k_art[tile - TILE_IM_FIRST] : NULL;

    return a != NULL && a->pal != NULL ? a : NULL;
}
