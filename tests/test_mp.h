#ifndef TEST_MP_H
#define TEST_MP_H

/* The v0.4.0 picks' tests (test.h is full): the multiplayer and menu ones. */

void test_mp1_pvp(void); /* MP-1: fighting other players on a server, switched by pvp in server.cfg */
void test_mp2_cmd(void); /* MP-2: admin and chat commands on a server */
void test_mp5_claim(void); /* MP-5: land claimed on a server, and who else may build on it */
void test_mp3_sleep(void); /* MP-3: a server's night slept by a share of its players */
void test_ui1_waypoint(void); /* UI-1: waypoints on the map, named, shared or not, in waypoints.dat */
void test_ui1_mark(void); /* UI-1: waypoints on a server (marks.txt), the shared ones told to the others */
void test_net_spill(void); /* hunt: a dying player's worn armor goes to the server too */
void test_mp_spill(void); /* hunt: a dead player's spill lands on the server's ground */
void test_ui4_sort(void); /* UI-4: SORT for the bag and a chest, a held slot tapped again moves across */

#endif
