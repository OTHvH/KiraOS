/*
 * A very small internet: Ethernet over Bluetooth (BNEP), an address from the other side
 * (ARP, DHCP), names (DNS) and one connection at a time (TCP). No encryption, so only http://
 * pages. Nothing here knows about the phone; the app gives time, packets and a way to send.
 */
#ifndef NET_H
#define NET_H
#include <stdint.h>

enum { N_HELLO, N_ADDRESS, N_READY, N_NAME, N_CALL, N_PAGE, N_DONE, N_BAD };
/* why N_BAD */
enum { B_REFUSED = 1, B_NO_ANSWER, B_NO_ADDRESS, B_NO_NAME, B_NO_SITE, B_SITE_SHUT, B_CUT };

struct net {
	uint32_t state, why, bad_at;    /* bad_at: the state in which it went wrong */
	uint32_t ip, router, dns, server;       /* first byte highest */
	uint32_t site, site_ip;         /* counts; address of the site */
	uint32_t got;                   /* bytes of the page */
	uint8_t mac[6], hop[6], have_hop;
	/* inside */
	uint8_t tries, open, fin;
	uint32_t next, id, xid, seq, ack, una;
	uint16_t port;
	uint16_t through;               /* not 0: ask the router's own proxy on this port (Shadowrocket) */
	char host[40], path[72];
};

void net_start(struct net *n, uint32_t now, uint32_t seed);     /* ms; mac filled in before */
void net_packet(struct net *n, uint8_t *p, uint32_t len, uint32_t now);
void net_tick(struct net *n, uint32_t now);
void net_get(struct net *n, uint32_t now);      /* fetches http://host/path, from N_READY or later */

/* given by the app */
int net_send(const uint8_t *p, uint32_t len);   /* 0 = no room now */
void net_text(const uint8_t *p, uint32_t len);  /* what the site says, headers too */
#endif
