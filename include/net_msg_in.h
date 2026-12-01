#ifndef NET_MSG_IN_H
#define NET_MSG_IN_H

#include "net_msg.h"

/* mp-: net_msg.c's field readers, shared with net_msg2.c and net_list.c. */
void net_msg_put_pos(NetW *w, const NetPos *p);
bool net_msg_get_pos(NetR *r, NetPos *p);
bool net_msg_get_slot(NetR *r, NetSlot *s);
bool net_msg_open(NetR *r, const uint8_t *p, int n, int type);

#endif
