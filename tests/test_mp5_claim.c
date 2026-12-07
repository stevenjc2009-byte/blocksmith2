#include <math.h>
#include <stdio.h>
#include <string.h>

#include "block.h"
#include "sign.h"
#include "srvbots.h"
#include "test.h"
#include "test_mp.h"
#include "world_coords.h"

/* MP-5: land claimed on a server a chunk at a time (!CLAIM, !UNCLAIM,
 * !LAND), and who else may build there (!TRUST NAME, !UNTRUST NAME). On
 * another's claim a player's cell edits are put back, its chests and
 * furnaces stay shut and its signs keep their words; its owner, those
 * they trust and admins may. Kept in claims.txt with the world. */

enum { A, B, C };

static int bx, iy, iz; /* the claimed chunk's first column; a row of cells in it */
static float fy;       /* the players' feet */

static SrvConn *conn(const char *name)
{
    int i;

    for (i = 0; i < NET_SLOTS; i++)
        if (g_srv->player[i] && !strcmp(g_srv->player[i]->name, name))
            return g_srv->player[i];
    return NULL;
}

static const char *say(int b, const char *line)
{
    g_bot[A].last_text[0] = g_bot[B].last_text[0] = g_bot[C].last_text[0] = 0;
    netclient_chat(&g_bot[b].nc, line);
    bots_run(0.3);
    return g_bot[b].last_text;
}

/* The server has the player at (x, fy, z) (its bot keeps still). */
static void put(const char *name, float x, float z)
{
    SrvConn *c = conn(name);

    if (c) {
        c->x = x;
        c->y = fy;
        c->z = z;
    }
}

static int cell(int x, int y, int z)
{
    return world_get(&g_srv->dim[0].world, x, y, z);
}

/* Bot b sets (x, y, z) to another block: true if the server's world took it. */
static int edit(int b, int x, int y, int z)
{
    int was = cell(x, y, z), want = was == BLOCK_DIRT ? BLOCK_STONE : BLOCK_DIRT;

    netclient_edit(&g_bot[b].nc, x, y, z, want, 0);
    bots_run(0.3);
    return cell(x, y, z) == want;
}

static int box_opens(int b, int x, int y, int z)
{
    int n;

    bots_clear(b);
    netclient_box_open(&g_bot[b].nc, x, y, z);
    bots_run(0.3);
    n = bots_events(b, NETC_EV_BOX);
    netclient_box_close(&g_bot[b].nc);
    bots_run(0.2);
    return n > 0;
}

static void join(void)
{
    float px, pz;

    CHECK_EQ_INT(bots_connect(A, 0x7F000081u, "ALICE", 81), 1);
    CHECK_EQ_INT(bots_connect(B, 0x7F000082u, "BOB", 82), 1);
    CHECK_EQ_INT(bots_connect(C, 0x7F000083u, "CAROL", 83), 1);
    px = net_unfix(g_bot[A].nc.welcome.pos.x);
    fy = net_unfix(g_bot[A].nc.welcome.pos.y);
    pz = net_unfix(g_bot[A].nc.welcome.pos.z);
    bots_move(A, px, fy, pz);
    bots_move(B, px, fy, pz);
    bots_move(C, px, fy, pz);
    bots_run(0.5);
    bx = block_to_chunk((int)floorf(px)) * CHUNK_SIZE;
    iy = (int)floorf(fy) + 1;
    iz = (int)floorf(pz);
    put("ALICE", (float)bx + 0.5f, pz);
    put("BOB", (float)bx + 0.5f, pz);
    put("CAROL", (float)bx + 0.5f, pz);
}

static void claim_one(void)
{
    char text[256];

    CHECK_EQ_INT(g_srv->ex.claims_n, 0); /* a world from before MP-5: none */
    CHECK_EQ_INT(srv_admin(g_srv, "o carol", text, sizeof text), 1);
    CHECK_EQ_INT(strcmp(say(A, "!LAND"), "NO ONE'S LAND: !CLAIM IT"), 0);
    snprintf(text, sizeof text, "CLAIMED X %d TO %d, Z %d TO %d", bx, bx + 15, block_to_chunk(iz) * CHUNK_SIZE,
             block_to_chunk(iz) * CHUNK_SIZE + 15);
    CHECK_EQ_INT(strcmp(say(A, "!CLAIM"), text), 0);
    CHECK_EQ_INT(g_bot[B].last_text[0], 0); /* to A only */
    CHECK_EQ_INT(g_srv->ex.claims_n, 1);
    CHECK_EQ_INT(g_srv->ex.claims_dirty, 1);
    CHECK_EQ_INT(srv_claim_at(g_srv, 0, bx + 15, iz) != NULL, 1);
    CHECK_EQ_INT(srv_claim_at(g_srv, 0, bx - 1, iz) == NULL, 1);  /* the next chunk */
    CHECK_EQ_INT(srv_claim_at(g_srv, 0, bx + 16, iz) == NULL, 1);
    CHECK_EQ_INT(srv_claim_at(g_srv, 1, bx, iz) == NULL, 1);      /* below: not */
    CHECK_EQ_INT(strcmp(say(A, "!CLAIM"), "THIS LAND IS YOURS ALREADY"), 0);
    CHECK_EQ_INT(strcmp(say(A, "!LAND"), "YOUR LAND"), 0);
    CHECK_EQ_INT(strcmp(say(B, "!LAND"), "THIS LAND IS ALICE'S"), 0);
    CHECK_EQ_INT(strcmp(say(B, "!CLAIM"), "THIS LAND IS ALICE'S"), 0);
    CHECK_EQ_INT(strcmp(say(B, "!UNCLAIM"), "THIS LAND IS ALICE'S"), 0);
    CHECK_EQ_INT(g_srv->ex.claims_n, 1);
}

static void build(void)
{
    int was;
    const Sign *sg;

    g_bot[B].last_text[0] = 0;
    was = cell(bx, iy, iz);
    CHECK_EQ_INT(edit(B, bx, iy, iz), 0); /* not BOB's */
    CHECK_EQ_INT(bots_edit_at(B, bx, iy, iz), was); /* put back */
    CHECK_EQ_INT(strcmp(g_bot[B].last_text, "THIS LAND IS ALICE'S"), 0);
    g_bot[B].last_text[0] = 0;
    CHECK_EQ_INT(edit(B, bx, iy, iz), 0);
    CHECK_EQ_INT(g_bot[B].last_text[0], 0); /* told once a while */
    CHECK_EQ_INT(edit(B, bx - 1, iy, iz), 1); /* the next chunk: free */
    CHECK_EQ_INT(edit(A, bx, iy, iz), 1);     /* the owner */
    CHECK_EQ_INT(edit(C, bx, iy, iz), 1);     /* an admin */
    /* a chest: ALICE's own, shut to BOB */
    netclient_edit(&g_bot[A].nc, bx + 1, iy, iz, BLOCK_CHEST, 0);
    bots_run(0.3);
    CHECK_EQ_INT(cell(bx + 1, iy, iz), BLOCK_CHEST);
    CHECK_EQ_INT(box_opens(A, bx + 1, iy, iz), 1);
    CHECK_EQ_INT(box_opens(B, bx + 1, iy, iz), 0);
    /* a sign: BOB's words not taken */
    netclient_edit(&g_bot[A].nc, bx + 2, iy, iz, BLOCK_SIGN, 0);
    bots_run(0.3);
    netclient_sign(&g_bot[A].nc, bx + 2, iy, iz, "MINE");
    bots_run(0.3);
    netclient_sign(&g_bot[B].nc, bx + 2, iy, iz, "BOB WAS HERE");
    bots_run(0.3);
    sg = sign_at(&g_srv->dim[0].world.signs, bx + 2, iy, iz);
    CHECK_EQ_INT(sg && !strcmp(sg->line[0], "MINE"), 1);
}

/* ALICE's trust lets BOB build on ALICE's land only: not on CAROL's
 * claim, the chunk north of ALICE's. */
static void trusted_owner(void)
{
    int zc = block_to_chunk(iz) * CHUNK_SIZE - 1;

    put("CAROL", (float)bx + 0.5f, (float)zc + 0.5f);
    put("BOB", (float)bx + 0.5f, (float)zc + 0.5f);
    CHECK_EQ_INT(strncmp(say(C, "!CLAIM"), "CLAIMED", 7), 0);
    CHECK_EQ_INT(edit(B, bx + 2, iy, zc), 0);
    CHECK_EQ_INT(strcmp(say(C, "!UNCLAIM"), "UNCLAIMED"), 0);
    put("CAROL", (float)bx + 0.5f, (float)iz);
    put("BOB", (float)bx + 0.5f, (float)iz);
}

static void trusted(void)
{
    CHECK_EQ_INT(strcmp(say(A, "!TRUST BOB"), "BOB MAY BUILD ON YOUR LAND"), 0);
    CHECK_EQ_INT(strcmp(g_bot[B].last_text, "ALICE LETS YOU BUILD ON THEIR LAND"), 0);
    CHECK_EQ_INT(strcmp(say(B, "!LAND"), "THIS LAND IS ALICE'S: YOU MAY BUILD"), 0);
    CHECK_EQ_INT(edit(B, bx, iy, iz), 1);
    CHECK_EQ_INT(box_opens(B, bx + 1, iy, iz), 1);
    CHECK_EQ_INT(strcmp(say(B, "!UNCLAIM"), "THIS LAND IS ALICE'S"), 0); /* building only */
    CHECK_EQ_INT(strcmp(say(A, "!TRUST BOB"), "BOB IS TRUSTED ALREADY"), 0);
    CHECK_EQ_INT(strcmp(say(A, "!TRUST ALICE"), "NOT YOURSELF"), 0);
    CHECK_EQ_INT(strcmp(say(A, "!TRUST ZED"), "NO PLAYER ZED"), 0);
    CHECK_EQ_INT(strcmp(say(A, "!TRUST"), "!TRUST NAME"), 0);
    CHECK_EQ_INT(g_srv->ex.trust_n, 1);
    CHECK_EQ_INT(strcmp(say(B, "!TRUST ALICE"), "ALICE MAY BUILD ON YOUR LAND"), 0); /* BOB's, not ALICE's */
    CHECK_EQ_INT(strcmp(say(B, "!UNTRUST ALICE"), "ALICE MAY NO LONGER BUILD ON YOUR LAND"), 0);
    CHECK_EQ_INT(g_srv->ex.trust_n, 1);
    CHECK_EQ_INT(strcmp(say(C, "!UNTRUST BOB"), "BOB IS NOT TRUSTED"), 0); /* ALICE's trust is not CAROL's */
    CHECK_EQ_INT(g_srv->ex.trust_n, 1);
    trusted_owner();
}

static void limits(void)
{
    char text[64];
    int k, n;

    for (k = 1; k < SRV_CLAIMS_EACH; k++) {
        put("ALICE", (float)(bx + 16 * k) + 0.5f, (float)iz);
        CHECK_EQ_INT(strncmp(say(A, "!CLAIM"), "CLAIMED", 7), 0);
    }
    put("ALICE", (float)(bx + 16 * k) + 0.5f, (float)iz);
    snprintf(text, sizeof text, "YOU HAVE %d CLAIMS: !UNCLAIM ONE FIRST", SRV_CLAIMS_EACH);
    CHECK_EQ_INT(strcmp(say(A, "!CLAIM"), text), 0);
    for (k = 0; k <= SRV_CLAIMS_EACH; k++) { /* an admin: no limit */
        put("CAROL", (float)bx + 0.5f, (float)(iz + 16 * (k + 1)));
        CHECK_EQ_INT(strncmp(say(C, "!CLAIM"), "CLAIMED", 7), 0);
    }
    n = g_srv->ex.claims_n;
    CHECK_EQ_INT(n, 2 * SRV_CLAIMS_EACH + 1);
    put("CAROL", (float)bx + 0.5f, (float)(iz + 16 * (k + 1))); /* a chunk not claimed */
    g_srv->ex.claims_n = SRV_CLAIMS_MAX;
    CHECK_EQ_INT(strcmp(say(C, "!CLAIM"), "NO ROOM FOR MORE CLAIMS"), 0);
    g_srv->ex.claims_n = n;
    conn("ALICE")->dead = true;
    CHECK_EQ_INT(strcmp(say(A, "!CLAIM"), "NOT WHILE DEAD"), 0);
    conn("ALICE")->dead = false;
    conn("ALICE")->crossing = true;
    CHECK_EQ_INT(strcmp(say(A, "!CLAIM"), "NOT NOW"), 0);
    conn("ALICE")->crossing = false;
    /* unclaimed by the owner or an admin */
    put("ALICE", (float)(bx + 16) + 0.5f, (float)iz);
    put("CAROL", (float)(bx + 32) + 0.5f, (float)iz);
    CHECK_EQ_INT(strcmp(say(A, "!UNCLAIM"), "UNCLAIMED"), 0);
    CHECK_EQ_INT(strcmp(say(C, "!UNCLAIM"), "UNCLAIMED"), 0);
    CHECK_EQ_INT(strcmp(say(A, "!UNCLAIM"), "NO ONE'S LAND"), 0);
    CHECK_EQ_INT(g_srv->ex.claims_n, n - 2);
    CHECK_EQ_INT(srv_claim_at(g_srv, 0, bx + 16, iz) == NULL, 1);
    CHECK_EQ_INT(srv_claim_at(g_srv, 0, bx + 48, iz) != NULL, 1); /* the others kept */
    CHECK_EQ_INT(srv_claim_at(g_srv, 0, bx, iz) != NULL, 1);
    CHECK_EQ_INT(srv_save(g_srv), 1);
    CHECK_EQ_INT(g_srv->ex.claims_dirty, 0); /* written */
    put("ALICE", (float)bx + 0.5f, (float)iz);
    put("CAROL", (float)bx + 0.5f, (float)iz);
}

static void players(void)
{
    CHECK_EQ_INT(bots_server(true), 1);
    join();
    if (!conn("ALICE") || !conn("BOB") || !conn("CAROL")) {
        CHECK_EQ_INT(0, 1);
        return;
    }
    claim_one();
    build();
    trusted();
    limits();
    bots_server_stop();
}

/* Through a restart; junk lines passed over; wiped: none. */
static void kept(void)
{
    static const uint8_t alice[NET_ID_BYTES] = {81, 0x5A, 1, 2, 3, 4, 5, 6};
    char path[300];
    const SrvClaim *cl;
    FILE *f;

    CHECK_EQ_INT(bots_server(false), 1);
    CHECK_EQ_INT(g_srv->ex.claims_n, 2 * SRV_CLAIMS_EACH - 1);
    CHECK_EQ_INT(g_srv->ex.trust_n, 1);
    CHECK_EQ_INT(g_srv->ex.claims_dirty, 0);
    cl = srv_claim_at(g_srv, 0, bx, iz);
    CHECK_EQ_INT(cl && !strcmp(cl->name, "ALICE") && !memcmp(cl->owner, alice, NET_ID_BYTES), 1);
    join();
    if (!conn("ALICE") || !conn("BOB")) {
        CHECK_EQ_INT(0, 1);
        return;
    }
    CHECK_EQ_INT(edit(B, bx, iy, iz), 1); /* still trusted, by the 3DS's id */
    CHECK_EQ_INT(strcmp(say(A, "!UNTRUST BOB"), "BOB MAY NO LONGER BUILD ON YOUR LAND"), 0);
    CHECK_EQ_INT(edit(B, bx, iy, iz), 0);
    CHECK_EQ_INT(strcmp(say(A, "!UNTRUST BOB"), "BOB IS NOT TRUSTED"), 0);
    bots_server_stop();
    snprintf(path, sizeof path, "%s/claims.txt", BOTS_ROOT);
    f = fopen(path, "w");
    CHECK_EQ_INT(f != NULL, 1);
    if (f) {
        fputs("C zz5a010203040506 0 7 8 X\nC zz 0 1 2 X\nC 515a010203040506 9 1 2 X\nC 515a010203040506 0 1 2 ALICE\n"
              "C 515a010203040506 0 1 2 ALICE\nC 515a010203040506 0 99999999999 2 X\nC 515a010203040506 0 3\n"
              "C 525a010203040506 0 5 6 MR B\nT 515a010203040506 zz5a010203040506 BOB\nT 515a010203040506 zz BOB\nT 515a010203040506 525a010203040506 BOB\nX\n\n",
              f);
        fclose(f);
    }
    CHECK_EQ_INT(bots_server(false), 1);
    CHECK_EQ_INT(g_srv->ex.claims_n, 2); /* no zz, no world 9, once, no far, not short */
    CHECK_EQ_INT(g_srv->ex.trust_n, 1);
    CHECK_EQ_INT(srv_claim_at(g_srv, 0, 16, 32) != NULL, 1);
    cl = srv_claim_at(g_srv, 0, 80, 96); /* a name with a space in it, whole */
    CHECK_EQ_INT(cl && !strcmp(cl->name, "MR B"), 1);
    bots_server_stop();
    CHECK_EQ_INT(bots_server(true), 1);
    CHECK_EQ_INT(g_srv->ex.claims_n, 0);
    CHECK_EQ_INT(g_srv->ex.trust_n, 0);
    bots_server_stop();
}

void test_mp5_claim(void)
{
    players();
    kept();
}
