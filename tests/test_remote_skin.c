#include <string.h>

#include "blocktex.h"
#include "figure.h"
#include "outfit.h"
#include "remote_skins.h"
#include "remoteplayer.h"
#include "skin.h"
#include "test.h"

/* Other players are drawn in their own look, not the local one: each has
 * its own three skin tiles (skin_first_tile()), the figure's faces use
 * them, and remote_skins_sync() paints a player's outfit there, again when
 * it changes, and never touches the local look's tiles. */

static uint32_t s_atlas[BLOCKTEX_TEXELS];
static RemotePlayers s_rps;
static RemoteSkins s_skins;

static uint32_t texel(int tile, int x, int y)
{
    int left = (tile % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE, top = (tile / BLOCKTEX_PER_ROW) * BLOCKTEX_TILE;

    return s_atlas[(top + y) * BLOCKTEX_SIZE + left + x];
}

/* How many texels of tile (a look's skin tile `which`, from first) differ
 * from the same tile of look. */
static int differs(int first, int which, const SkinLook *look)
{
    int x, y, n = 0;

    for (y = 0; y < BLOCKTEX_TILE; y++)
        for (x = 0; x < BLOCKTEX_TILE; x++)
            n += texel(first + which, x, y) != skin_texel(look, TILE_SKIN_HEAD + which, x, y);
    return n;
}

static int differs_all(int first, const SkinLook *look)
{
    return differs(first, 0, look) + differs(first, 1, look) + differs(first, 2, look);
}

static void tiles(void)
{
    int s, other, bad = 0;

    CHECK_EQ_INT(skin_first_tile(0), TILE_SKIN_HEAD);
    CHECK_EQ_INT(skin_first_tile(-1), TILE_SKIN_HEAD);
    CHECK_EQ_INT(skin_first_tile(TILE_REMOTE_SKINS + 1), TILE_SKIN_HEAD);
    CHECK_EQ_INT(TILE_SKIN_BODY - TILE_SKIN_HEAD, 1); /* the three are side by side */
    CHECK_EQ_INT(TILE_SKIN_LIMBS - TILE_SKIN_HEAD, 2);
    for (s = 1; s <= TILE_REMOTE_SKINS; s++) {
        int f = skin_first_tile(s);

        bad += f < TILE_VILL_END || f + 3 > TILE_SPARE_END; /* free spare tiles, past the last group */
        for (other = 1; other < s; other++) /* no two share a tile */
            bad += f < skin_first_tile(other) + 3 && skin_first_tile(other) < f + 3;
        bad += f + 3 > skin_first_tile(1) + 3 * TILE_REMOTE_SKINS;
    }
    CHECK_EQ_INT(bad, 0);
    CHECK_EQ_INT(REMOTE_MAX <= TILE_REMOTE_SKINS, 1);
}

/* Every vertex of a figure's mesh lies in one of the three tiles from first. */
static int uv_outside(const MeshVertex *v, int n, int first)
{
    int i, out = 0;

    for (i = 0; i < n; i++) {
        int col = (int)(v[i].u * BLOCKTEX_PER_ROW), row = (int)((1.0f - v[i].v) * BLOCKTEX_ROWS); /* v runs up from the bottom */
        int tile = row * BLOCKTEX_PER_ROW + col;

        out += tile < first || tile >= first + 3;
    }
    return out;
}

static void figure_tiles(void)
{
    static MeshVertex v[FIGURE_VERTS];
    FigurePose pose;
    int skin;

    memset(&pose, 0, sizeof pose);
    pose.y = 60.0f;
    CHECK_EQ_INT(figure_build(v, &pose), FIGURE_VERTS);
    CHECK_EQ_INT(uv_outside(v, FIGURE_VERTS, TILE_SKIN_HEAD), 0); /* skin 0: the local look */
    for (skin = 1; skin <= TILE_REMOTE_SKINS; skin++) {
        pose.skin = skin;
        CHECK_EQ_INT(figure_build(v, &pose), FIGURE_VERTS);
        CHECK_EQ_INT(uv_outside(v, FIGURE_VERTS, skin_first_tile(skin)), 0);
        CHECK_EQ_INT(uv_outside(v, FIGURE_VERTS, TILE_SKIN_HEAD) > 0, 1); /* and not the local tiles */
    }
}

static void painting(void)
{
    uint8_t red[OUTFIT_PARTS], blue[OUTFIT_PARTS];
    SkinLook lr, lb;
    static uint32_t local_before[BLOCKTEX_TILE * BLOCKTEX_TILE * 3];
    RemotePlayer *a, *b;
    int x, y, t, same = 0;

    blocktex_build(s_atlas);
    outfit_default(red);
    outfit_default(blue);
    outfit_step(red, OUTFIT_SHIRT, 3);
    outfit_step(blue, OUTFIT_SHIRT, 5);
    outfit_step(blue, OUTFIT_HAIR, 2);
    outfit_look(red, &lr);
    outfit_look(blue, &lb);
    CHECK_EQ_INT(lr.shirt != lb.shirt, 1);
    for (t = 0; t < 3; t++)
        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++)
                local_before[(t * BLOCKTEX_TILE + y) * BLOCKTEX_TILE + x] = texel(TILE_SKIN_HEAD + t, x, y);

    remotes_clear(&s_rps);
    remote_skins_reset(&s_skins);
    CHECK_EQ_INT(remote_skins_sync(&s_skins, &s_rps, s_atlas), 0); /* nobody: nothing */
    a = remotes_join(&s_rps, 3, "Ann", red);
    b = remotes_join(&s_rps, 5, "Bob", blue);
    CHECK_EQ_INT(a != NULL && b != NULL, 1);
    if (!a || !b)
        return;
    CHECK_EQ_INT(remote_skins_sync(&s_skins, &s_rps, s_atlas), 1);
    CHECK_EQ_INT(differs_all(skin_first_tile(1), &lr), 0); /* each in its own tiles, its own look */
    CHECK_EQ_INT(differs_all(skin_first_tile(2), &lb), 0);
    CHECK_EQ_INT(differs_all(skin_first_tile(1), &lb) > 0, 1); /* and they are not alike */
    CHECK_EQ_INT(differs(skin_first_tile(1), 1, &lb) > 0, 1);  /* the shirt: the body tile */
    for (x = 0; x < BLOCKTEX_TILE; x++)
        same += texel(skin_first_tile(1) + 1, x, 6) == texel(skin_first_tile(2) + 1, x, 6);
    CHECK_EQ_INT(same, 0); /* one row of the shirts: every texel another colour */

    /* nothing changed: nothing painted; the local look's tiles never touched */
    CHECK_EQ_INT(remote_skins_sync(&s_skins, &s_rps, s_atlas), 0);
    same = 0;
    for (t = 0; t < 3; t++)
        for (y = 0; y < BLOCKTEX_TILE; y++)
            for (x = 0; x < BLOCKTEX_TILE; x++)
                same += local_before[(t * BLOCKTEX_TILE + y) * BLOCKTEX_TILE + x] == texel(TILE_SKIN_HEAD + t, x, y);
    CHECK_EQ_INT(same, 3 * BLOCKTEX_TILE * BLOCKTEX_TILE);

    /* Ann changes her look: hers is painted again, Bob's left alone */
    s_atlas[(skin_first_tile(2) / BLOCKTEX_PER_ROW * BLOCKTEX_TILE) * BLOCKTEX_SIZE +
            (skin_first_tile(2) % BLOCKTEX_PER_ROW) * BLOCKTEX_TILE] = 0x12345678u; /* a mark on Bob's head tile */
    outfit_step(red, OUTFIT_SHIRT, 1);
    outfit_look(red, &lr);
    remotes_join(&s_rps, 3, "Ann", red);
    CHECK_EQ_INT(remote_skins_sync(&s_skins, &s_rps, s_atlas), 1);
    CHECK_EQ_INT(differs_all(skin_first_tile(1), &lr), 0);
    CHECK_EQ_INT(texel(skin_first_tile(2), 0, 0), 0x12345678u);
    CHECK_EQ_INT(remote_skins_sync(&s_skins, &s_rps, s_atlas), 0);

    /* Ann leaves and Carol takes the slot, in Bob's look: painted */
    remotes_leave(&s_rps, 3);
    CHECK_EQ_INT(remote_skins_sync(&s_skins, &s_rps, s_atlas), 0);
    CHECK_EQ_INT(remotes_join(&s_rps, 4, "Carol", blue) == &s_rps.p[0], 1);
    CHECK_EQ_INT(remote_skins_sync(&s_skins, &s_rps, s_atlas), 1);
    CHECK_EQ_INT(differs_all(skin_first_tile(1), &lb), 0);

    /* the atlas drawn again (a texture pack): reset, and both are painted back */
    blocktex_build(s_atlas);
    remote_skins_reset(&s_skins);
    CHECK_EQ_INT(remote_skins_sync(&s_skins, &s_rps, s_atlas), 1);
    CHECK_EQ_INT(differs_all(skin_first_tile(1), &lb) + differs_all(skin_first_tile(2), &lb), 0);
}

void test_remote_skin(void)
{
    tiles();
    figure_tiles();
    painting();
}
