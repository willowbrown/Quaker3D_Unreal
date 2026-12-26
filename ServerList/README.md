# Quaker 3D server list

A small free Cloudflare Worker that remembers which servers are online. Hosts that choose to be listed check in every 30 seconds; the game's Multiplayer menu reads the list.

## Put it online (once)
You need a free Cloudflare account. In this folder:

    npx wrangler login
    npx wrangler deploy

`deploy` prints an address like `https://quaker3d-servers.<your-name>.workers.dev`. Put it in `Config/DefaultGame.ini`:

    [Quaker3D]
    ServerListUrl=https://quaker3d-servers.<your-name>.workers.dev

then package the game and build the installer again.

## Hosting
In the Multiplayer menu turn **Show my game in the online list** on before hosting. Dedicated servers use `-public` (and optionally `-servername="..."`). Listed servers show their public IP address to everyone. The list cannot open your router: forward UDP 7777 to the host computer.

## Test on your own computer
    node local.js
and start the game with `-serverlist=http://127.0.0.1:8787`.
