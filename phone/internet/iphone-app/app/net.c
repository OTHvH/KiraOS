#include "net.h"

/* A packet is built here: 1 byte BNEP kind, 14 Ethernet, 20 IP, then UDP or TCP */
enum { ETH = 1, IP = 15, UP = 35, PIECE = 900, WINDOW = 2700, PORT_DNS = 5300, SYN = 2, FIN = 1, RST = 4, ACK = 16, PSH = 8 };
static uint8_t f[360];

static uint32_t g2(const uint8_t *p) { return p[0] << 8 | p[1]; }
static uint32_t g4(const uint8_t *p) { return g2(p) << 16 | g2(p + 2); }
static void s2(uint8_t *p, uint32_t v) { p[0] = v >> 8; p[1] = v; }
static void s4(uint8_t *p, uint32_t v) { s2(p, v >> 16); s2(p + 2, v); }
static void copy(uint8_t *to, const uint8_t *from, uint32_t n) { while (n--) *to++ = *from++; }
static void zero(uint8_t *p, uint32_t n) { volatile uint8_t *q = p; while (n--) *q++ = 0; }
static uint32_t length(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }

static uint32_t sum(const uint8_t *p, uint32_t n, uint32_t s)
{
	for (; n > 1; n -= 2, p += 2)
		s += g2(p);
	if (n)
		s += p[0] << 8;
	while (s >> 16)
		s = (s & 0xFFFF) + (s >> 16);
	return s;
}

static void bad(struct net *n, uint32_t why)
{
	n->bad_at = n->state;
	n->why = why;
	n->state = N_BAD;
}

static int frame(struct net *n, const uint8_t *to, uint32_t kind, uint32_t size)
{
	uint32_t i;

	f[0] = 0;
	for (i = 0; i < 6; i++) {
		f[ETH + i] = to ? to[i] : 0xFF;
		f[ETH + 6 + i] = n->mac[i];
	}
	s2(f + ETH + 12, kind);
	return net_send(f, IP + size);
}

/* size: bytes after the IP header */
static int ip_send(struct net *n, uint32_t to, uint32_t kind, uint32_t size)
{
	uint8_t *p = f + IP;
	uint32_t s;

	zero(p, 20);
	p[0] = 0x45;
	s2(p + 2, 20 + size);
	s2(p + 4, ++n->id);
	p[8] = 64;
	p[9] = kind;
	s4(p + 12, n->ip);
	s4(p + 16, to);
	s2(p + 10, ~sum(p, 20, 0));
	if (kind != 1) {                /* a ping has filled in its own */
		s2(f + UP + (kind == 17 ? 6 : 16), 0);
		s = ~sum(f + UP, size, sum(p + 12, 8, kind + size)) & 0xFFFF;
		s2(f + UP + (kind == 17 ? 6 : 16), s || kind != 17 ? s : 0xFFFF);
	}
	return frame(n, to == 0xFFFFFFFF ? 0 : n->hop, 0x0800, 20 + size);
}

static int udp(struct net *n, uint32_t to, uint32_t from_port, uint32_t to_port, uint32_t size)
{
	s2(f + UP, from_port);
	s2(f + UP + 2, to_port);
	s2(f + UP + 4, 8 + size);
	return ip_send(n, to, 17, 8 + size);
}

static void arp(struct net *n, uint32_t what, const uint8_t *mac, uint32_t ip)
{
	uint8_t *p = f + IP;

	s4(p, 0x00010800);
	s4(p + 4, 0x06040000 | what);
	copy(p + 8, n->mac, 6);
	s4(p + 14, n->ip);
	zero(p + 18, 6);
	if (mac)
		copy(p + 18, mac, 6);
	s4(p + 24, ip);
	frame(n, mac, 0x0806, 28);
}

/* offer = 0: is there anyone; else: yes, that address please */
static void dhcp(struct net *n, uint32_t offer)
{
	uint8_t *p = f + UP + 8;

	zero(p, 300);
	s4(p, 0x01010600);
	s4(p + 4, n->xid);
	copy(p + 28, n->mac, 6);
	s4(p + 236, 0x63825363);
	p += 240;
	*p++ = 53; *p++ = 1; *p++ = offer ? 3 : 1;
	if (offer) {
		*p++ = 50; *p++ = 4; s4(p, offer); p += 4;
		*p++ = 54; *p++ = 4; s4(p, n->server); p += 4;
	}
	*p++ = 57; *p++ = 2; s2(p, 590); p += 2;
	*p++ = 55; *p++ = 3; *p++ = 1; *p++ = 3; *p++ = 6;
	*p = 255;
	udp(n, 0xFFFFFFFF, 68, 67, 300);
}

static void dhcp_answer(struct net *n, const uint8_t *p, uint32_t len, uint32_t now)
{
	const uint8_t *o = p + 240, *end = p + len;
	uint32_t kind = 0, router = 0, dns = 0, server = 0, ip;

	if (n->state != N_ADDRESS || len < 241 || p[0] != 2 || g4(p + 4) != n->xid || g4(p + 236) != 0x63825363)
		return;
	ip = g4(p + 16);
	while (o < end && *o != 255) {
		if (!*o) {
			o++;
			continue;
		}
		if (o + 2 > end || o + 2 + o[1] > end)
			break;
		if (*o == 53 && o[1])
			kind = o[2];
		if (o[1] >= 4) {
			if (*o == 3)
				router = g4(o + 2);
			if (*o == 6)
				dns = g4(o + 2);
			if (*o == 54)
				server = g4(o + 2);
		}
		o += 2 + o[1];
	}
	if (kind == 2 && ip) {
		n->server = server;
		n->next = now + 3000;
		dhcp(n, ip);
	} else if (kind == 5 && ip) {
		n->ip = ip;
		n->router = router ? router : server;
		n->dns = dns ? dns : n->router;
		n->state = N_READY;
		n->have_hop = 0;
		n->tries = 0;
		n->next = now;
	} else if (kind == 6) {
		n->next = now;
	}
}

static void ask_name(struct net *n)
{
	uint8_t *p = f + UP + 8, *q = p + 12, *count = q++;
	const char *h = n->host;

	zero(p, 12);
	s2(p, n->site);
	p[2] = 1;
	p[5] = 1;
	*count = 0;
	for (; *h; h++) {
		if (*h == '.') {
			count = q;
			*q++ = 0;
		} else {
			*q++ = *h;
			++*count;
		}
	}
	*q++ = 0;
	s4(q, 0x00010001);
	udp(n, n->dns, PORT_DNS, 53, q + 4 - p);
}

static uint32_t tcp(struct net *n, uint32_t flags, uint32_t size)
{
	uint8_t *p = f + UP;
	uint32_t head = flags & SYN ? 24 : 20;

	s2(p, n->port);
	s2(p + 2, n->through ? n->through : 80);
	s4(p + 4, n->una);
	s4(p + 8, flags & ACK ? n->ack : 0);
	p[12] = head << 2;
	p[13] = flags;
	s2(p + 14, WINDOW);
	s2(p + 18, 0);
	if (flags & SYN)
		s4(p + 20, 0x02040000 | PIECE);
	return ip_send(n, n->site_ip, 6, head + size);
}

static void ask_page(struct net *n)
{
	static const char part[4][64] = { "GET ", " HTTP/1.0\r\nHost: ", "\r\nUser-Agent: Mozilla/2.0 (small phone)\r\nAccept: text/html",
	                                  ", text/plain\r\nConnection: close\r\n\r\n" };
	const char *all[8];
	uint8_t *q = f + UP + 20;
	uint32_t i;

	all[0] = part[0]; all[1] = n->through ? "http://" : ""; all[2] = n->through ? n->host : ""; all[3] = n->path;
	all[4] = part[1]; all[5] = n->host; all[6] = part[2]; all[7] = part[3];
	for (i = 0; i < 8; i++) {
		copy(q, (const uint8_t *)all[i], length(all[i]));
		q += length(all[i]);
	}
	n->seq = n->una + (q - (f + UP + 20));
	tcp(n, ACK | PSH, q - (f + UP + 20));
}

static void call(struct net *n, uint32_t now)
{
	n->state = N_CALL;
	n->tries = 1;
	n->next = now + 3000;
	n->port = 49152 + ((n->xid + n->site * 7) & 0x3FFF);
	n->una = n->xid * 31 + now * 64;
	n->seq = n->una + 1;
	n->fin = 0;
	tcp(n, SYN, 0);
}

static uint32_t skip_name(const uint8_t *p, uint32_t i, uint32_t len)
{
	while (i < len && p[i]) {
		if (p[i] >= 0xC0)
			return i + 2;
		i += p[i] + 1;
	}
	return i + 1;
}

static void name_answer(struct net *n, const uint8_t *p, uint32_t len, uint32_t now)
{
	uint32_t i, k;

	if (n->state != N_NAME || len < 12 || g2(p) != (n->site & 0xFFFF) || !(p[2] & 0x80))
		return;
	i = skip_name(p, 12, len) + 4;
	for (k = g2(p + 6); k && i < len; k--) {
		i = skip_name(p, i, len);
		if (i + 10 > len)
			break;
		if (g2(p + i) == 1 && g2(p + i + 8) == 4 && i + 14 <= len) {
			n->site_ip = g4(p + i + 10);
			call(n, now);
			return;
		}
		i += 10 + g2(p + i + 8);
	}
	bad(n, B_NO_NAME);
}

static void tcp_in(struct net *n, const uint8_t *p, uint32_t len, uint32_t now)
{
	uint32_t flags, head, seq, ack;

	if (len < 20 || g2(p) != (n->through ? n->through : 80u) || g2(p + 2) != n->port || n->state != N_CALL && n->state != N_PAGE)
		return;
	head = p[12] >> 4 << 2;
	if (head < 20 || head > len)
		return;
	flags = p[13];
	seq = g4(p + 4);
	ack = g4(p + 8);
	p += head;
	len -= head;
	if (n->state == N_CALL) {
		if (!(flags & ACK) || ack != n->seq)
			return;
		if (flags & RST) {
			bad(n, B_SITE_SHUT);
			return;
		}
		if (!(flags & SYN))
			return;
		n->ack = seq + 1;
		n->una = ack;
		n->state = N_PAGE;
		n->tries = 1;
		n->next = now + 3000;
		n->got = 0;
		ask_page(n);
		return;
	}
	if (flags & RST) {
		if (seq != n->ack)
			return;
		if (n->got)
			n->state = N_DONE;
		else
			bad(n, B_CUT);
		return;
	}
	if (flags & SYN) {                      /* our answer to it was lost */
		ask_page(n);
		return;
	}
	if (flags & ACK && ack == n->seq && n->una != ack) {
		n->una = ack;
		n->next = now + 20000;
		n->tries = 0;
	}
	if (!len && !(flags & FIN))
		return;
	if (seq != n->ack) {                    /* again, or too early */
		uint32_t old = n->ack - seq;

		if (old > 0x7FFFFFFF || old >= len) {
			tcp(n, ACK, 0);
			return;
		}
		p += old;
		len -= old;
	}
	n->ack += len;
	n->got += len;
	if (len)
		net_text(p, len);
	n->next = now + 20000;
	if (flags & FIN) {
		n->ack++;
		n->una = n->seq;
		tcp(n, ACK | FIN, 0);
		n->state = N_DONE;
	} else {
		tcp(n, ACK, 0);
	}
}

static void ip_in(struct net *n, uint8_t *p, uint32_t len, uint32_t now)
{
	uint32_t head, all;

	if (len < 20 || p[0] >> 4 != 4)
		return;
	head = (p[0] & 15) << 2;
	all = g2(p + 2);
	if (head < 20 || all < head || all > len || g2(p + 6) & 0x3FFF || sum(p, head, 0) != 0xFFFF)
		return;
	len = all - head;
	if (p[9] == 17 && len >= 8) {
		uint8_t *u = p + head;

		if (g2(u + 4) < 8 || g2(u + 4) > len)
			return;
		len = g2(u + 4) - 8;
		if (g2(u + 2) == 68)
			dhcp_answer(n, u + 8, len, now);
		else if (n->ip && g4(p + 16) == n->ip && g2(u) == 53 && g2(u + 2) == PORT_DNS)
			name_answer(n, u + 8, len, now);
	} else if (n->ip && g4(p + 16) == n->ip) {
		if (p[9] == 6 && g4(p + 12) == n->site_ip && sum(p + head, len, sum(p + 12, 8, 6 + len)) == 0xFFFF)
			tcp_in(n, p + head, len, now);
		if (p[9] == 1 && len >= 8 && len <= 128 && p[head] == 8) {      /* "are you there?" */
			uint8_t *q = f + UP;

			copy(q, p + head, len);
			q[0] = 0;
			s2(q + 2, 0);
			s2(q + 2, ~sum(q, len, 0));
			ip_send(n, g4(p + 12), 1, len);
		}
	}
}

void net_packet(struct net *n, uint8_t *p, uint32_t len, uint32_t now)
{
	uint32_t kind, more, type = 0;

	if (!len)
		return;
	kind = p[0] & 0x7F;
	more = p[0] & 0x80;
	p++;
	len--;
	if (kind == 1) {
		static const uint8_t yes[2][4] = { { 1, 4, 0, 0 }, { 1, 6, 0, 0 } };
		uint8_t no[3];

		no[0] = 1;
		no[1] = 0;

		if (!len)
			return;
		if (p[0] == 2 && len >= 3 && n->state == N_HELLO) {
			if (g2(p + 1)) {
				n->bad_at = g2(p + 1);
				n->why = B_REFUSED;
				n->state = N_BAD;
				return;
			}
			n->state = N_ADDRESS;
			n->tries = 0;
			n->next = now;
		} else if (p[0] == 3) {
			net_send(yes[0], 4);
		} else if (p[0] == 5) {
			net_send(yes[1], 4);
		} else if (p[0] > 6) {
			no[2] = p[0];
			net_send(no, 3);
		}
		return;
	}
	if (kind > 4 || kind == 0 && len < 14 || len < 2)
		return;
	if (kind == 0) {
		p += 12;
		len -= 12;
	} else if (kind > 2) {
		if (len < 8)
			return;
		p += 6;
		len -= 6;
	}
	type = g2(p);
	p += 2;
	len -= 2;
	while (more) {
		if (len < 2 || len < 2u + p[1])
			return;
		more = p[0] & 0x80;
		len -= 2 + p[1];
		p += 2 + p[1];
	}
	if (type == 0x0800) {
		ip_in(n, p, len, now);
	} else if (type == 0x0806 && len >= 28 && n->ip && g4(p + 24) == n->ip) {
		uint32_t from = g4(p + 14);

		if (from == n->router) {
			copy(n->hop, p + 8, 6);
			n->have_hop = 1;
			n->tries = 0;
			n->next = now;
		}
		if (g2(p + 6) == 1)
			arp(n, 2, p + 8, from);
	}
}

static int again(struct net *n, uint32_t now, uint32_t most, uint32_t wait, uint32_t why)
{
	if (n->tries >= most) {
		bad(n, why);
		return 0;
	}
	n->tries++;
	n->next = now + wait;
	return 1;
}

void net_tick(struct net *n, uint32_t now)
{
	static const uint8_t hello[7] = { 1, 1, 2, 0x11, 0x16, 0x11, 0x15 };

	if ((int32_t)(now - n->next) < 0)
		return;
	if (n->state >= N_READY && n->state <= N_NAME && !n->have_hop) {
		if (again(n, now, 6, 1000, B_NO_ANSWER))
			arp(n, 1, 0, n->router);
		return;
	}
	switch (n->state) {
	case N_HELLO:
		if (again(n, now, 4, 3000, B_NO_ANSWER))
			net_send(hello, 7);
		break;
	case N_ADDRESS:
		if (again(n, now, 8, 2500, B_NO_ADDRESS))
			dhcp(n, 0);
		break;
	case N_READY:
		n->next = now + 60000;
		break;
	case N_NAME:
		if (n->through) {               /* the proxy finds the name itself */
			n->site_ip = n->router;
			call(n, now);
			break;
		}
		if (again(n, now, 5, 2500, B_NO_NAME))
			ask_name(n);
		break;
	case N_CALL:
		if (again(n, now, 6, 3000, B_NO_SITE)) {
			tcp(n, SYN, 0);
		}
		break;
	case N_PAGE:
		if (n->una != n->seq) {
			if (again(n, now, 6, 3000, B_CUT))
				ask_page(n);
		} else {
			bad(n, B_CUT);
		}
		break;
	}
}

void net_start(struct net *n, uint32_t now, uint32_t seed)
{
	n->state = N_HELLO;
	n->ip = n->router = n->dns = n->server = 0;
	n->tries = n->have_hop = 0;
	n->xid = seed;
	n->next = now;
}

void net_get(struct net *n, uint32_t now)
{
	n->state = N_NAME;
	n->site++;
	n->tries = 0;
	n->got = 0;
	n->next = now;
}
