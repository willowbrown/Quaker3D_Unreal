// The online server list: hosts check in every 30 seconds, players ask who is there. Shared by worker.js (Cloudflare) and local.js (testing).
// Nothing is stored on disk; an entry that stops checking in disappears after 90 seconds.
const TTL = 90000, MAX_TOTAL = 500, MAX_PER_IP = 8;

const isPublicV4 = (ip) => {
  const m = /^(\d{1,3})\.(\d{1,3})\.(\d{1,3})\.(\d{1,3})$/.exec(ip || '');
  if (!m) return false;
  const [a, b, c, d] = m.slice(1).map(Number);
  if ([a, b, c, d].some((n) => n > 255)) return false;
  return !(a === 0 || a === 10 || a === 127 || a >= 224 || (a === 100 && b >= 64 && b < 128) ||
    (a === 169 && b === 254) || (a === 172 && b >= 16 && b < 32) || (a === 192 && b === 168));
};
const int = (v, lo, hi) => (Number.isInteger(v) && v >= lo && v <= hi ? v : null);

// servers: Map "ip:port" -> entry. seenIp: the address the request came from. allowPrivate: only for local testing.
export function handle(servers, method, path, body, seenIp, allowPrivate, now = Date.now()) {
  for (const [k, s] of servers) if (now - s.seen > TTL) servers.delete(k);
  if (path !== '/servers') return [404, { error: 'not found' }];
  if (method === 'GET') {
    return [200, { servers: [...servers.values()].map(({ address, name, kind, players }) => ({ address, name, kind, players })) }];
  }
  if (method !== 'POST' && method !== 'DELETE') return [405, { error: 'method not allowed' }];

  // The listed address is the one the request came from. A host that reached us over IPv6 (the game only speaks IPv4) sends its public IPv4 itself.
  let ip = (seenIp || '').replace(/^::ffff:/, '');
  if (ip.includes(':')) ip = isPublicV4(body?.ip) ? body.ip : '';
  if (!ip) return [422, { need: 'ipv4' }];
  if (!allowPrivate && !isPublicV4(ip)) return [403, { error: 'not a public address' }];
  const port = int(body?.port, 1, 65535);
  if (port === null) return [400, { error: 'bad port' }];
  const address = `${ip}:${port}`;

  if (method === 'DELETE') { servers.delete(address); return [200, { ok: true }]; }
  const kind = int(body.kind, 0, 2), players = int(body.players, 0, 999);
  if (kind === null || players === null) return [400, { error: 'bad server' }];
  if (!servers.has(address)) {
    if (servers.size >= MAX_TOTAL || [...servers.keys()].filter((k) => k.startsWith(ip + ':')).length >= MAX_PER_IP) return [429, { error: 'list full' }];
  }
  const name = String(body.name ?? '').replace(/[^ -~]/g, '').slice(0, 32) || 'Quaker 3D server';
  servers.set(address, { address, name, kind, players, seen: now });
  return [200, { ok: true, address }];
}
