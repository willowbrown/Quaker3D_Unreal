// Cloudflare Worker for the online server list. One Durable Object holds the list so every visitor sees the same one.
import { handle } from './list.js';

export class ServerList {
  constructor() { this.servers = new Map(); }
  async fetch(request) {
    let body = null;
    if (request.method !== 'GET') {
      const text = await request.text();
      if (text.length > 1000) return Response.json({ error: 'too big' }, { status: 413 });
      try { body = JSON.parse(text); } catch { return Response.json({ error: 'bad json' }, { status: 400 }); }
    }
    const [status, out] = handle(this.servers, request.method, new URL(request.url).pathname, body, request.headers.get('CF-Connecting-IP'), false);
    return Response.json(out, { status, headers: { 'Cache-Control': 'no-store' } });
  }
}

export default {
  fetch(request, env) { return env.LIST.get(env.LIST.idFromName('main')).fetch(request); },
};
