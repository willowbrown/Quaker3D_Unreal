// The same list on your own computer, for testing:  node local.js   then start the game with -serverlist=http://127.0.0.1:8787
import http from 'node:http';
import { handle } from './list.js';

const servers = new Map();
http.createServer((req, res) => {
  let text = '';
  req.on('data', (d) => { text += d; if (text.length > 1000) req.destroy(); });
  req.on('end', () => {
    let body = null;
    try { if (text) body = JSON.parse(text); } catch { res.writeHead(400).end(); return; }
    const [status, out] = handle(servers, req.method, req.url.split('?')[0], body, req.socket.remoteAddress, true);
    console.log(req.method, req.url, status, text);
    res.writeHead(status, { 'Content-Type': 'application/json' }).end(JSON.stringify(out));
  });
}).listen(8787, '127.0.0.1', () => console.log('server list on http://127.0.0.1:8787'));
