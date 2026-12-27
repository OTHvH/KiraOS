/*
 * A very small internet: Ethernet over Bluetooth (BNEP), an address from the iPhone (ARP, DHCP)
 * and one connection (TCP) to our program on it. Nothing here knows about the phone; road.c gives
 * time, packets and a way to send. (IPHONE.APP has a larger one, with names and pages.)
 */
#ifndef NET_H
#define NET_H
#include <stdint.h>

enum { N_HELLO, N_ADDRESS, N_READY, N_LINE, N_BAD };
enum { T_SHUT, T_CALL, T_OPEN };
/* why N_BAD, or why the connection ended */
enum { B_REFUSED = 1, B_NO_ANSWER, B_NO_ADDRESS, B_NO_NAME, B_NO_SITE, B_SITE_SHUT, B_CUT };
enum { PORT = 1082, OUT = 1024 };

struct net {
	uint32_t state, why, bad_at;            /* bad_at: the state in which it went wrong */
	uint32_t ip, router, dns, server;       /* first byte highest */
	uint8_t mac[6], hop[6], have_hop, tries;
	uint32_t next, id, xid;
	uint8_t line, owe;                      /* the connection, T_; 1 = tell what we have */
	uint16_t port;
	uint32_t seq, ack, una;                 /* sent, got, and what of ours arrived */
	uint32_t end;                           /* where what we have to say ends; in out[], round and round */
	uint32_t again, heard;                  /* when to repeat; last sign of life */
	uint8_t out[OUT];
};

void net_start(struct net *n, uint32_t now, uint32_t seed);     /* ms; mac filled in before */
void net_packet(struct net *n, uint8_t *p, uint32_t len, uint32_t now);
void net_tick(struct net *n, uint32_t now);
void net_call(struct net *n, uint32_t now, uint32_t seed);      /* from N_LINE on; then set end = una + 1 */
void net_line(struct net *n, uint32_t now);
void net_hang_up(struct net *n);

/* given by road.c */
int net_send(const uint8_t *p, uint32_t len);   /* 0 = no room now */
void net_byte(uint32_t b);
#endif
