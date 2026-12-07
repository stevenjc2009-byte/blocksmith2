#include "blocktex.h"
#include "item_art.h"

/* More of the item picks' icons (item_art.h): ITM-6 milk bucket. */

#define N (TILE_IM_END - TILE_IM_FIRST)

static const ItemArt k_art[N] = {
    [TILE_MILK_BUCKET - TILE_IM_FIRST] = { /* ITM-6: the iron pail, white milk in its mouth */
      "o26262cHececf2Mf8f8f4md8dce6lbcbcc4S5a5a64h545460",
      { "................",
        ".....hhhhhh.....",
        "....h......h....",
        "...h........h...",
        "..h..........h..",
        ".oooooooooooooo.",
        ".oMMMMMMMMMMMMo.",
        ".oMmMMMMmMMMMMo.",
        "..oHllllllllSo..",
        "..oHllllllllSo..",
        "..oHllllllllSo..",
        "...oHllllllSo...",
        "...oHllllllSo...",
        "...oHllllllSo...",
        "....oooooooo....",
        "................" } },
    [TILE_CLOCK - TILE_IM_FIRST] = { /* ITM-3: a gold-rimmed clock, the minute hand up, the hour hand right */
      "o3a2a08Ge0b020ga87a10Ff0e8c8H202020Rc81e1e",
      { "......oooo......",
        "....ooGGGGoo....",
        "...oGGFFFFGGo...",
        "..oGGFFFRFFGGo..",
        "..oGFFFFRFFFGo..",
        ".oGGFFFFRFFFGGo.",
        ".oGFFFFFRFFFFGo.",
        ".oGFFFFFHHHHFGo.",
        ".oGFFFFFFFFFFgo.",
        ".oGGFFFFFFFFggo.",
        "..oGFFFFFFFFgo..",
        "..oGGFFFFFFggo..",
        "...oGGFFFFggo...",
        "....ooggggoo....",
        "......oooo......",
        "................" } },
    [TILE_ZOOM_LENS - TILE_IM_FIRST] = { /* ITM-14: a brass spyglass, its glass at the top right */
      "o2a1a0age8c040Gc89820Sa07a14d6a4a0cl6cc4e8Le0f8ff",
      { "................",
        "..........o.....",
        ".........ogo....",
        "........ogLlo...",
        ".......oggGllo..",
        "......oggGGGlSo.",
        ".....odgGGGSSo..",
        ".....ogdGGSSo...",
        "....oggGdSSo....",
        "...oggGGSdo.....",
        "..odgGGSoo......",
        "..oddGSo........",
        ".ogGddo.........",
        "ogGSoo..........",
        "oGSo............",
        ".oo............." } },
    [TILE_GLASS_BOTTLE - TILE_IM_FIRST] = { /* ITM-20: an empty glass bottle with a cork */
      "o3a4a58Ca8723aK6e4820gf0faffmb4d0des88a6b8W7ab8ffw2f6fcfv1f4fa0",
      { "................",
        ".....oooooo.....",
        ".....oCCCKo.....",
        ".....oCCKKo.....",
        ".....oooooo.....",
        "......ogmso.....",
        "......ogmso.....",
        ".....ogmmmso....",
        "....ogmmmmmso...",
        "...ogmmmmmmmso..",
        "...ogmmmmmmmso..",
        "...ogmmmmmmmso..",
        "...ogmmmmmmmso..",
        "...ogmmmmmmsso..",
        "....osssssssso..",
        ".....ooooooo...." } },
    [TILE_WATER_BOTTLE - TILE_IM_FIRST] = { /* ITM-20: the same, water in the lower half */
      "o3a4a58Ca8723aK6e4820gf0faffmb4d0des88a6b8W7ab8ffw2f6fcfv1f4fa0",
      { "................",
        ".....oooooo.....",
        ".....oCCCKo.....",
        ".....oCCKKo.....",
        ".....oooooo.....",
        "......ogmso.....",
        "......ogmso.....",
        ".....ogmmmso....",
        "....ogmmmmmso...",
        "...oWWWWWWWWvo..",
        "...oWwwwwwwwvo..",
        "...oWwwwwwwwvo..",
        "...oWwwwwwwwvo..",
        "...oWwwwwwwvvo..",
        "....ovvvvvvvo...",
        ".....ooooooo...." } },
};

const ItemArt *item_art_b(int tile)
{
    const ItemArt *a = tile >= TILE_IM_FIRST && tile < TILE_IM_END ? &k_art[tile - TILE_IM_FIRST] : NULL;

    return a != NULL && a->pal != NULL ? a : NULL;
}
