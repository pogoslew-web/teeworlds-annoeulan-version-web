/* AnnoeuLan Edition, browser version: see web_net.h */
#include "detect.h"

#if defined(CONF_PLATFORM_WEB)
#include "web_net.h"
#include <emscripten.h>

EM_JS(int, web_net_create, (), {
	Module.aeSockets = Module.aeSockets || [];
	Module.aeSockets.push({ws: null, retry: 0, wait: [], got: []});
	return Module.aeSockets.length;
});

EM_JS(void, web_net_send, (int sock, int port, const void *data, int size), {
	const s = Module.aeSockets[sock-1];
	if(!s)
		return;
	/* opened with the first packet, and again after the connection was lost */
	if(!s.ws)
	{
		if(performance.now() < s.retry)
			return;
		const url = new URL("pont", document.baseURI);
		url.protocol = url.protocol == "https:" ? "wss:" : "ws:";
		const ws = new WebSocket(url);
		ws.binaryType = "arraybuffer";
		ws.onopen = function() {
			for(const m of s.wait)
				ws.send(m);
			s.wait = [];
		};
		ws.onmessage = function(e) {
			/* a page which doesn't read any more loses packets, as UDP does */
			if(s.got.length < 2048)
				s.got.push(new Uint8Array(e.data));
		};
		ws.onclose = function() {
			if(s.ws == ws)
			{
				s.ws = null;
				s.wait = [];
				s.retry = performance.now()+1000;
			}
		};
		s.ws = ws;
	}
	const m = new Uint8Array(size+2);
	m[0] = port>>8;
	m[1] = port&255;
	m.set(HEAPU8.subarray(data, data+size), 2);
	if(s.ws.readyState == 1)
	{
		/* don't pile up old packets on a slow network */
		if(s.ws.bufferedAmount < 262144)
			s.ws.send(m);
	}
	else if(s.ws.readyState == 0 && s.wait.length < 64)
		s.wait.push(m);
});

EM_JS(int, web_net_recv, (int sock, int *port, void *data, int maxsize), {
	const s = Module.aeSockets[sock-1];
	while(s && s.got.length)
	{
		const m = s.got.shift();
		const size = m.length-2;
		if(size <= 0 || size > maxsize)
			continue;
		HEAP32[port>>2] = m[0]<<8|m[1];
		HEAPU8.set(m.subarray(2), data);
		return size;
	}
	return 0;
});

EM_JS(int, web_net_pending, (int sock), {
	const s = Module.aeSockets[sock-1];
	return s && s.got.length ? 1 : 0;
});

EM_JS(void, web_net_close, (int sock), {
	const s = Module.aeSockets[sock-1];
	Module.aeSockets[sock-1] = null;
	if(s && s.ws)
	{
		const ws = s.ws;
		s.ws = null;
		ws.close();
	}
});
#endif
