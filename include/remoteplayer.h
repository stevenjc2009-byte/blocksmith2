#ifndef REMOTEPLAYER_H
#define REMOTEPLAYER_H

#include <stdbool.h>
#include <stdint.h>

#include "camera.h"
#include "figure.h"
#include "mesh.h"
#include "outfit.h"

/* Row 9-16: other players, seen moving in the world. The network code
 * (not here) hands in what it hears about each player: where they stand
 * and look, at about 10 a second (remote_update()), a hit or place swing
 * (remote_swing()), what they hold and whether they sneak. Each frame
 * remote_step() moves the drawn player smoothly from where it was drawn to
 * the last place heard, over the time between the last two updates, so a
 * steady 10 a second still walks evenly; a jump of more than REMOTE_SNAP
 * blocks (a respawn) is not walked but taken at once.
 *
 * The body is the player figure (figure.h), so another player looks like
 * the local one in the third person views: the legs swing opposite each
 * other, faster and wider the faster they walk (figure_walk()), still when
 * stopped; the arms swing against the legs; the head turns and tips with
 * the look on its own, at most REMOTE_HEAD_MAX either side of the body,
 * the body turning after it past that, and turning to follow the look as
 * they walk; the right arm swings on a hit or place; sneaking leans it.
 *
 * Over the head, the player's name (REMOTE_NAME_MAX letters of the font,
 * font.h) in white on a dark see-through box, facing the camera, out to
 * REMOTE_TAG_FAR blocks; it grows with distance so it stays readable.
 * Pure C, no 3DS calls, so the PC tests run it; remoteplayer_draw.h draws. */

#define REMOTE_MAX 8               /* other players at once */
#define REMOTE_NAME_MAX 16         /* letters in a name */
#define REMOTE_HEAD_MAX 1.30899694f /* 75 degrees: the head's turn either side of the body */
#define REMOTE_BODY_EASE 6.0f      /* how fast the body turns after the look when walking, a second */
#define REMOTE_MOVING 0.5f         /* blocks a second: walking, for the body's turn */
#define REMOTE_GAP_FIRST 0.1f      /* seconds between updates, until two have come */
#define REMOTE_GAP_MIN 0.03f       /* the time between two updates kept to this.. */
#define REMOTE_GAP_MAX 0.5f        /* ..and this */
#define REMOTE_GAP_SLACK 1.25f     /* each move takes this much longer than the updates came apart, so a
                                    * late update (they come on uneven frames) finds it still moving */
#define REMOTE_SNAP 8.0f           /* blocks: a jump further than this is not walked */
#define REMOTE_SWING_TIME 0.25f    /* seconds of a hit or place swing (held.h's) */
#define REMOTE_TAG_FAR 32.0f       /* blocks: no name tag further than this */
#define REMOTE_TAG_PX 0.03f        /* a font pixel of the tag near to, in blocks */
#define REMOTE_TAG_GROW 0.008f     /* ..at least this much a block away: about 1.7 screen pixels */
#define REMOTE_TAG_LIFT 0.3f       /* the tag's bottom over the head */
#define REMOTE_TAG_SNEAK 0.15f     /* ..this much lower when sneaking */
#define REMOTE_TAG_VERTS ((1 + REMOTE_NAME_MAX) * MESH_FACE_VERTS) /* the box and every letter */

/* Where a player is and looks, as the network hears it. */
typedef struct {
    float x, y, z; /* the feet's middle */
    float yaw;     /* the look, as a camera's (camera.h): 0 north, more to the right */
    float pitch;   /* the look up (more) or down */
} RemoteAt;

typedef struct {
    bool live;    /* this slot holds a player */
    int id;       /* the network's number for them */
    char name[REMOTE_NAME_MAX + 1]; /* cleaned (remote_name_clean()) */
    uint8_t outfit[OUTFIT_PARTS];   /* their look, painted by remote_skins_sync() and drawn in their own skin tiles */
    int held;     /* the block or item in the right hand (hotbar_block()'s numbers), 0 none */
    bool sneak;   /* sneaking: leans, tag lower */
    /* The last two places heard, and the time between them. */
    RemoteAt from, to;
    float since;  /* seconds since `to` came */
    float gap;    /* seconds from `from` to `to` */
    bool have;    /* an update has come */
    /* Drawn this frame (remote_step()). */
    float x, y, z;  /* the feet */
    float head_yaw; /* the look */
    float pitch;
    float body_yaw; /* the body: within REMOTE_HEAD_MAX of the look */
    float speed;    /* blocks a second across the ground */
    float swing;    /* seconds left of a hit or place swing, 0 none */
    FigureWalk walk;
    float lit;      /* torch and sky light at the eye (MeshVertex.t), set by the draw */
    float lit_age;  /* seconds since lit was read; under 0 never */
} RemotePlayer;

/* Everyone else in the world. */
typedef struct {
    RemotePlayer p[REMOTE_MAX];
} RemotePlayers;

/* name into out with only what the font can draw: small letters made
 * capitals, anything else the font lacks left out, spaces at the ends cut,
 * no more than REMOTE_NAME_MAX letters; "PLAYER" if nothing is left.
 * Returns out's length. */
int remote_name_clean(const char *name, char out[REMOTE_NAME_MAX + 1]);

/* An empty slot made player id, named name (cleaned), wearing outfit
 * (NULL: the default look). Not drawn until the first remote_update(). */
void remote_init(RemotePlayer *rp, int id, const char *name, const uint8_t outfit[OUTFIT_PARTS]);

/* A new place heard for the player. */
void remote_update(RemotePlayer *rp, const RemoteAt *at);

/* A hit or place swing of the right arm starts. */
void remote_swing(RemotePlayer *rp);

/* Move on dt seconds: the drawn place, look, body turn, walk and swing. */
void remote_step(RemotePlayer *rp, float dt);

/* The figure's pose for the player now (figure_build()). */
void remote_pose(const RemotePlayer *rp, FigurePose *pose);

/* The head's turn right of the body now, radians (FigurePose.head). */
float remote_head_turn(const RemotePlayer *rp);

/* The name tag seen from eye: the box then the letters into out
 * (REMOTE_TAG_VERTS at most), the box with brightness 0, the letters 1;
 * none past REMOTE_TAG_FAR blocks or before the first update. Returns how
 * many vertices. */
int remote_tag_build(const RemotePlayer *rp, const Camera *eye, MeshVertex *out);

/* The table: all slots empty. */
void remotes_clear(RemotePlayers *rps);

/* Player id joins (or, there already, is renamed and dressed again):
 * their slot, or NULL with every slot taken. */
RemotePlayer *remotes_join(RemotePlayers *rps, int id, const char *name, const uint8_t outfit[OUTFIT_PARTS]);

/* Player id's slot, or NULL. */
RemotePlayer *remotes_get(RemotePlayers *rps, int id);

/* Player id leaves. */
void remotes_leave(RemotePlayers *rps, int id);

/* remote_step() for every player. */
void remotes_step(RemotePlayers *rps, float dt);

#endif
