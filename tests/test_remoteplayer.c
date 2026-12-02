#include <math.h>
#include <string.h>

#include "block.h"
#include "figure.h"
#include "font.h"
#include "remoteplayer.h"
#include "skin.h"
#include "test.h"

/* Row 9-16: other players' moving bodies. Names cleaned to the font; the
 * drawn place moves evenly between 10-a-second updates; the legs swing
 * opposite each other, wider and faster with speed, still when stopped,
 * the arms against them; the head turns at most 75 degrees off the body,
 * which follows; a hit swings the right arm; the table of players. */

#define PI 3.14159265f
#define FRAME (1.0f / 60.0f)
#define PART(p) (s_v + (p) * MESH_BLOCK_VERTS)

static MeshVertex s_v[FIGURE_VERTS];
static RemotePlayer s_rp;

static void test_names(void)
{
    char out[REMOTE_NAME_MAX + 1];
    const char *odd[] = { "Steve", "  a-b_c!9 ", "x\xC3\xA9y", "A B", "lower case 123" };
    int i, k, bad = 0;

    CHECK_EQ_INT(remote_name_clean("Steve", out), 5);
    CHECK_EQ_INT(strcmp(out, "STEVE"), 0);
    CHECK_EQ_INT(remote_name_clean("  a-b_c!9 ", out), 5); /* ends cut, '_' and '!' not in the font */
    CHECK_EQ_INT(strcmp(out, "A-BC9"), 0);
    CHECK_EQ_INT(remote_name_clean("ABCDEFGHIJKLMNOPQRST", out), REMOTE_NAME_MAX);
    CHECK_EQ_INT(strcmp(out, "ABCDEFGHIJKLMNOP"), 0);
    CHECK_EQ_INT(remote_name_clean("x\xC3\xA9y", out), 2); /* UTF-8 dropped */
    CHECK_EQ_INT(strcmp(out, "XY"), 0);
    CHECK_EQ_INT(remote_name_clean("A B", out), 3);
    CHECK_EQ_INT(strcmp(out, "A B"), 0);
    remote_name_clean("", out);
    CHECK_EQ_INT(strcmp(out, "PLAYER"), 0);
    remote_name_clean(NULL, out);
    CHECK_EQ_INT(strcmp(out, "PLAYER"), 0);
    remote_name_clean("!!!   ", out);
    CHECK_EQ_INT(strcmp(out, "PLAYER"), 0);
    for (i = 0; i < 5; i++) { /* only what the font draws */
        remote_name_clean(odd[i], out);
        for (k = 0; out[k]; k++)
            bad += out[k] != ' ' && font_glyph_index(out[k]) < 0;
        bad += (int)strlen(out) > REMOTE_NAME_MAX;
    }
    CHECK_EQ_INT(bad, 0);
}

/* How far part's middle is ahead of the feet, along the way yaw faces. */
static float ahead(int part, const FigurePose *p)
{
    float m[3] = { 0, 0, 0 };
    int i;

    for (i = 0; i < MESH_BLOCK_VERTS; i++) {
        m[0] += PART(part)[i].x / MESH_BLOCK_VERTS;
        m[2] += PART(part)[i].z / MESH_BLOCK_VERTS;
    }
    return (m[0] - p->x) * sinf(p->yaw) - (m[2] - p->z) * cosf(p->yaw);
}

/* Walk east at speed for secs, an update every 0.1 s, 60 frames a
 * second: the widest leg swing, how far the swing's phase went, and any
 * frame breaking the legs' or arms' opposition. */
typedef struct {
    float most;  /* the right leg's furthest forward, blocks */
    float swing; /* the widest FigurePose.swing */
    float phase; /* radians the walk's phase went */
    int bad;     /* frames with the legs not opposite, or an arm with its leg */
} Walked;

static Walked walk_at(float speed, float secs)
{
    Walked w = { 0, 0, 0, 0 };
    RemoteAt at = { 0.5f, 64.0f, 0.5f, PI / 2, 0.0f };
    float t = 0.0f, next = 0.1f, was;
    int f;

    remote_init(&s_rp, 1, "STEVE", NULL);
    remote_update(&s_rp, &at);
    was = s_rp.walk.phase;
    for (f = 0; f < (int)(secs * 60.0f); f++) {
        FigurePose p;
        float r, l, ar, al;

        t += FRAME;
        if (t >= next) {
            next += 0.1f;
            at.x += speed * 0.1f;
            remote_update(&s_rp, &at);
        }
        remote_step(&s_rp, FRAME);
        w.phase += fmodf(s_rp.walk.phase - was + 2 * PI, 2 * PI);
        was = s_rp.walk.phase;
        remote_pose(&s_rp, &p);
        figure_build(s_v, &p);
        r = ahead(SKIN_LEG_R, &p);
        l = ahead(SKIN_LEG_L, &p);
        ar = ahead(SKIN_ARM_R, &p);
        al = ahead(SKIN_ARM_L, &p);
        w.bad += fabsf(r + l) > 1e-3f || fabsf(ar + al) > 1e-3f;
        w.bad += fabsf(r) > 0.02f && (ar > 0.0f) == (r > 0.0f); /* the right arm against the right leg */
        if (r > w.most)
            w.most = r;
        if (fabsf(p.swing) > w.swing)
            w.swing = fabsf(p.swing);
    }
    return w;
}

static void test_legs(void)
{
    Walked still = walk_at(0.0f, 1.0f);
    Walked sneak = walk_at(4.3f * 0.3f, 2.0f);
    Walked walk = walk_at(4.3f, 2.0f);
    Walked run = walk_at(5.6f, 2.0f);

    CHECK_NEAR(still.swing, 0.0f, 1e-6); /* stopped: legs straight */
    CHECK_NEAR(still.most, 0.0f, 1e-4);
    CHECK_NEAR(still.phase, 0.0f, 1e-6);
    CHECK_EQ_INT(walk.swing > 0.8f * FIGURE_SWING_MAX, 1); /* walking: apart mid-stride */
    CHECK_EQ_INT(walk.most > 0.1f, 1);
    CHECK_EQ_INT(walk.bad + sneak.bad + run.bad + still.bad, 0); /* opposite legs, arms against them */
    CHECK_EQ_INT(sneak.swing > 0.1f && sneak.swing < walk.swing - 0.2f, 1); /* wider with speed.. */
    CHECK_EQ_INT(run.swing >= walk.swing - 1e-4f, 1);                       /* ..up to the full swing */
    CHECK_EQ_INT(sneak.phase < walk.phase && walk.phase < run.phase, 1);    /* and faster */
    CHECK_NEAR(walk.phase, 4.3f * 1.9f * 2 * PI / FIGURE_STRIDE, 0.5); /* a whole swing a stride (first heard at 0.1 s) */
}

static void test_interp(void)
{
    RemoteAt at = { 0.0f, 64.0f, 0.0f, 0.0f, 0.0f };
    float most = 0.0f, least = 1e9f, t = 0.0f, next = 0.1f;
    int f;

    remote_init(&s_rp, 1, "A", NULL);
    remote_update(&s_rp, &at);
    CHECK_NEAR(s_rp.x, 0.0f, 1e-6);
    for (f = 0; f < 6; f++)
        remote_step(&s_rp, 0.1f / 6.0f);
    at.x = 0.43f;
    at.yaw = 0.4f;
    remote_update(&s_rp, &at);
    CHECK_NEAR(s_rp.gap, 0.1f * REMOTE_GAP_SLACK, 1e-4); /* the gap heard, and a little more */
    remote_step(&s_rp, 0.05f);
    CHECK_NEAR(s_rp.x, 0.43f * 0.05f / s_rp.gap, 1e-3); /* part way, not snapped */
    CHECK_NEAR(s_rp.head_yaw, 0.4f * 0.05f / s_rp.gap, 1e-3);
    CHECK_NEAR(s_rp.speed, 0.43f / s_rp.gap, 0.05);
    remote_step(&s_rp, 0.05f);
    CHECK_EQ_INT(s_rp.x > 0.3f && s_rp.x < 0.43f, 1);
    remote_step(&s_rp, 0.2f);
    CHECK_NEAR(s_rp.x, 0.43f, 1e-4); /* no more heard: stays */
    remote_step(&s_rp, FRAME);
    CHECK_NEAR(s_rp.speed, 0.0f, 1e-6);

    /* A steady walk heard 10 times a second moves the same each frame. */
    remote_init(&s_rp, 1, "A", NULL);
    at.x = 0.0f;
    remote_update(&s_rp, &at);
    for (f = 0; f < 180; f++) {
        float was = s_rp.x, d;

        t += FRAME;
        if (t >= next) {
            next += 0.1f;
            at.x += 0.43f;
            remote_update(&s_rp, &at);
        }
        remote_step(&s_rp, FRAME);
        d = s_rp.x - was;
        if (f >= 12) {
            most = d > most ? d : most;
            least = d < least ? d : least;
        }
    }
    CHECK_NEAR(least / (4.3f * FRAME), 1.0, 0.4); /* never stops.. */
    CHECK_NEAR(most / (4.3f * FRAME), 1.0, 0.4);  /* ..nor jumps */

    /* The look turns the short way round: 350 to 10 degrees through 0. */
    remote_init(&s_rp, 1, "A", NULL);
    at.yaw = 350.0f * PI / 180.0f;
    remote_update(&s_rp, &at);
    remote_step(&s_rp, 0.1f);
    at.yaw = 10.0f * PI / 180.0f;
    remote_update(&s_rp, &at);
    remote_step(&s_rp, 0.05f);
    CHECK_NEAR(cosf(s_rp.head_yaw - (350.0f + 20.0f * 0.05f / s_rp.gap) * PI / 180.0f), 1.0f, 1e-5); /* 358, not 214 */

    /* A jump (a respawn) is there at once, legs still. */
    at.x += 20.0f;
    remote_update(&s_rp, &at);
    remote_step(&s_rp, FRAME);
    CHECK_NEAR(s_rp.x, at.x, 1e-4);
    CHECK_NEAR(s_rp.walk.amp, 0.0f, 1e-6);
}

/* The way part's face face looks out from the part's middle, as a yaw. */
static float facing(int part, int face)
{
    const MeshVertex *v = PART(part) + face * MESH_FACE_VERTS;
    float c[2] = { 0, 0 }, m[2] = { 0, 0 };
    int i;

    for (i = 0; i < MESH_FACE_VERTS; i++) {
        c[0] += v[i].x / MESH_FACE_VERTS;
        c[1] += v[i].z / MESH_FACE_VERTS;
    }
    for (i = 0; i < MESH_BLOCK_VERTS; i++) {
        m[0] += PART(part)[i].x / MESH_BLOCK_VERTS;
        m[1] += PART(part)[i].z / MESH_BLOCK_VERTS;
    }
    return atan2f(c[0] - m[0], -(c[1] - m[1]));
}

/* Stand looking at yaw degrees (body first at 0); the body's and the
 * head's way afterwards, from the built figure, in degrees. */
static void look(float yaw, bool walking, float *body, float *head)
{
    RemoteAt at = { 0.5f, 64.0f, 0.5f, 0.0f, 0.0f };
    FigurePose p;
    int f;

    remote_init(&s_rp, 1, "A", NULL);
    remote_update(&s_rp, &at);
    at.yaw = yaw * PI / 180.0f;
    for (f = 0; f < 60; f++) {
        if (f % 6 == 0) {
            at.z -= walking ? 0.43f : 0.0f;
            remote_update(&s_rp, &at);
        }
        remote_step(&s_rp, FRAME);
    }
    remote_pose(&s_rp, &p);
    figure_build(s_v, &p);
    *body = facing(SKIN_BODY, FACE_NEG_Z) * 180.0f / PI;
    *head = facing(SKIN_HEAD, FACE_NEG_Z) * 180.0f / PI;
}

static void test_head(void)
{
    float body, head;
    FigurePose p;

    look(40.0f, false, &body, &head); /* within 75: only the head turns */
    CHECK_NEAR(body, 0.0f, 0.1);
    CHECK_NEAR(head, 40.0f, 0.1);
    look(120.0f, false, &body, &head); /* past it: the body follows */
    CHECK_NEAR(head, 120.0f, 0.1);
    CHECK_NEAR(body, 45.0f, 0.1);
    CHECK_NEAR(remote_head_turn(&s_rp), REMOTE_HEAD_MAX, 1e-4);
    look(-120.0f, false, &body, &head);
    CHECK_NEAR(head, -120.0f, 0.1);
    CHECK_NEAR(body, -45.0f, 0.1);
    look(40.0f, true, &body, &head); /* walking: the body turns to the look */
    CHECK_NEAR(head, 40.0f, 0.1);
    CHECK_EQ_INT(body > 35.0f && body <= 40.0f, 1);

    /* The head tips with the pitch; a hit swings the right arm; sneaking leans. */
    remote_swing(&s_rp);
    remote_step(&s_rp, REMOTE_SWING_TIME / 2);
    remote_pose(&s_rp, &p);
    CHECK_NEAR(p.hit, 1.0f, 1e-3);
    remote_step(&s_rp, REMOTE_SWING_TIME);
    remote_pose(&s_rp, &p);
    CHECK_NEAR(p.hit, 0.0f, 1e-6);
    s_rp.sneak = true;
    s_rp.lit = 0.4f;
    remote_pose(&s_rp, &p);
    CHECK_EQ_INT(p.lean && !p.sit, 1);
    CHECK_NEAR(p.t, 0.4f, 1e-6);
}

static void test_table(void)
{
    RemotePlayers rps;
    RemotePlayer *a;
    uint8_t bad[OUTFIT_PARTS], fit[OUTFIT_PARTS];
    int k, got = 0;

    remotes_clear(&rps);
    for (k = 0; k < REMOTE_MAX; k++)
        got += remotes_join(&rps, 100 + k, "P", NULL) != NULL;
    CHECK_EQ_INT(got, REMOTE_MAX);
    CHECK_EQ_INT(remotes_join(&rps, 999, "FULL", NULL) == NULL, 1);
    a = remotes_get(&rps, 103);
    CHECK_EQ_INT(a != NULL && a->id == 103, 1);
    CHECK_EQ_INT(remotes_join(&rps, 103, "new name", NULL) == a, 1); /* again: renamed */
    CHECK_EQ_INT(strcmp(a->name, "NEW NAME"), 0);
    remotes_leave(&rps, 103);
    CHECK_EQ_INT(remotes_get(&rps, 103) == NULL, 1);
    CHECK_EQ_INT(remotes_join(&rps, 999, "FULL", NULL) == a, 1); /* its slot free again */
    CHECK_EQ_INT(a->have, 0); /* not drawn before an update */
    memset(bad, 250, sizeof bad);
    outfit_default(fit);
    a = remotes_join(&rps, 50, "X", bad); /* full: */
    CHECK_EQ_INT(a == NULL, 1);
    remotes_leave(&rps, 100);
    a = remotes_join(&rps, 50, "X", bad);
    CHECK_EQ_INT(a != NULL && memcmp(a->outfit, fit, OUTFIT_PARTS) == 0, 1); /* a bad look: the default */
    outfit_step(fit, OUTFIT_SHIRT, 1);
    remotes_join(&rps, 50, "X", fit);
    CHECK_EQ_INT(memcmp(a->outfit, fit, OUTFIT_PARTS), 0);
}

void test_remoteplayer(void)
{
    test_names();
    test_legs();
    test_interp();
    test_head();
    test_table();
}
