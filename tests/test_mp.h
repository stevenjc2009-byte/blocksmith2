#ifndef TEST_MP_H
#define TEST_MP_H

/* The v0.4.0 picks' tests (test.h is full): the multiplayer and menu ones. */

void test_mp1_pvp(void); /* MP-1: fighting other players on a server, switched by pvp in server.cfg */
void test_mp2_cmd(void); /* MP-2: admin and chat commands on a server */
void test_mp5_claim(void); /* MP-5: land claimed on a server, and who else may build on it */
void test_mp3_sleep(void); /* MP-3: a server's night slept by a share of its players */

#endif
