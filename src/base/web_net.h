/* AnnoeuLan Edition, browser version: UDP packets through a WebSocket.
	A page can't open a UDP socket. The program on the server PC (web/pont) gives the page and
	relays the packets to the Teeworlds servers of the same PC, and only to them.
	One WebSocket is one UDP socket. Message: port (2 bytes, big endian), then the packet. */
#ifndef BASE_WEB_NET_H
#define BASE_WEB_NET_H

int web_net_create();
void web_net_send(int sock, int port, const void *data, int size);
/* the size of the packet, 0 when there is none */
int web_net_recv(int sock, int *port, void *data, int maxsize);
int web_net_pending(int sock);
void web_net_close(int sock);

#endif
