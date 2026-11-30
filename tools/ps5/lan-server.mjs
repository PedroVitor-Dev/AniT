import { randomBytes } from 'node:crypto';
import { createReadStream } from 'node:fs';
import { readFile, readdir, realpath, lstat } from 'node:fs/promises';
import { createServer } from 'node:http';
import { createSocket } from 'node:dgram';
import { networkInterfaces } from 'node:os';
import { isIPv4 } from 'node:net';
import { extname, isAbsolute, join, relative, sep } from 'node:path';
import { pipeline } from 'node:stream/promises';

const [directory, bindAddress, port = '8765'] = process.argv.slice(2);
const host = bindAddress === 'auto' ? Object.values(networkInterfaces()).flat()
    .find(n => n.family === 'IPv4' && !n.internal && /^(10\.|192\.168\.|172\.(1[6-9]|2\d|3[01])\.)/.test(n.address))?.address : bindAddress;
if (!directory || !isIPv4(host) || host === '0.0.0.0' ||
    !/^\d+$/.test(port) || Number(port) < 1 || Number(port) > 65535) {
    console.error('Uso: node lan-server.mjs <pasta de episódios> <IPv4 do PC> [porta]');
    process.exit(1);
}

const types = new Map([
    ['.mkv', 'video/x-matroska'], ['.mp4', 'video/mp4'],
    ['.m4v', 'video/mp4'], ['.webm', 'video/webm'],
    ['.mov', 'video/quicktime'], ['.avi', 'video/x-msvideo'],
    ['.wmv', 'video/x-ms-wmv'],
]);
const root = await realpath(directory);
const accessPath = '/' + randomBytes(24).toString('hex');
const origin = new URL(`http://${host}:${Number(port)}`).origin;
const episodes = [];

async function scan(folder) {
    const entries = await readdir(folder, { withFileTypes: true });
    entries.sort((a, b) => a.name.localeCompare(b.name, undefined, { numeric: true }));
    for (const entry of entries) {
        const file = join(folder, entry.name);
        if (entry.isDirectory()) {
            await scan(file);
        } else if (entry.isFile()) {
            const type = types.get(extname(entry.name).toLowerCase());
            if (type) {
                const name = relative(root, file).split(sep).join('/');
                episodes.push({ file, name, type, url: `${accessPath}/media/${episodes.length}` });
            }
        }
    }
}

function getRange(header, size) {
    const match = /^bytes=(\d*)-(\d*)$/.exec(header);
    if (!match || (!match[1] && !match[2]) || size === 0) return null;

    const start = match[1] ? Number(match[1]) : Math.max(0, size - Number(match[2]));
    const end = match[1] && match[2] ? Math.min(size - 1, Number(match[2])) : size - 1;
    return start <= end ? { start, end } : null;
}

await scan(root);
const catalog = JSON.stringify({
    episodes: episodes.map(({ name, url }) => ({ name, url })),
});
const page = await readFile(new URL('./lan-browser.html', import.meta.url));
let command = null;
let sequence = 0;
const sharedStreams = new Map();
const streamKeys = new Map();

// Discovery shares the currently selected stream on the chosen LAN interface.
function startDiscovery() {
    const nic = Object.values(networkInterfaces()).flat().find(n => n.address === host);
    if (!nic) throw new Error('Interface LAN não encontrada.');
    const ipv4 = ip => ip.split('.').reduce((v, octet) => (v << 8) | Number(octet), 0);
    const network = ipv4(host) & ipv4(nic.netmask);
    const discovery = createSocket('udp4');
    discovery.on('error', error => {
        console.error('Descoberta UDP indisponível:', error.message);
        discovery.close();
    });
    discovery.on('message', (data, peer) => {
        if (data.length !== 15 || data.toString() !== 'AniT discover 1' ||
            (ipv4(peer.address) & ipv4(nic.netmask)) !== network) return;
        const index = command?.index ?? episodes.findIndex(e => e.type === 'video/mp4');
        if (index < 0) return;
        let key = streamKeys.get(index);
        if (!key) {
            key = randomBytes(24).toString('hex');
            streamKeys.set(index, key);
            sharedStreams.set(`/${key}/media/0`, episodes[index]);
        }
        discovery.send(`AniT/1 ${port} ${key} 0`, peer.port, peer.address);
    });
    discovery.bind(48765);
}

async function serve(request, response) {
    response.setHeader('Cache-Control', 'no-store');
    response.setHeader('Referrer-Policy', 'no-referrer');
    response.setHeader('X-Content-Type-Options', 'nosniff');
    const commandPrefix = accessPath + '/play/';
    if (request.method === 'POST' && request.url.startsWith(commandPrefix)) {
        if (request.headers.origin !== origin || request.headers['x-anit-command'] !== 'play') {
            response.writeHead(403).end();
            return;
        }
        const id = request.url.slice(commandPrefix.length);
        if (!/^(0|[1-9]\d*)$/.test(id) || !episodes[Number(id)]) {
            response.writeHead(404).end();
            return;
        }
        command = { index: Number(id), sequence: ++sequence, expires: Date.now() + 30_000 };
        response.writeHead(204).end();
        return;
    }
    if (request.method !== 'GET' && request.method !== 'HEAD') {
        response.writeHead(405, { Allow: 'GET, HEAD' }).end();
        return;
    }
    if (request.url === accessPath + '/catalog') {
        response.writeHead(200, { 'Content-Type': 'application/json; charset=utf-8' });
        response.end(catalog);
        return;
    }
    if (request.url === accessPath + '/command') {
        response.writeHead(200, { 'Content-Type': 'application/json; charset=utf-8' });
        response.end(JSON.stringify(command && command.expires > Date.now() ? command : null));
        return;
    }
    if (request.url === accessPath + '/watch' || request.url === accessPath + '/remote') {
        response.writeHead(200, {
            'Content-Type': 'text/html; charset=utf-8',
            'Content-Security-Policy': "default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; connect-src 'self'; media-src 'self'; frame-ancestors 'none'",
        });
        response.end(page);
        return;
    }

    const prefix = accessPath + '/media/';
    const id = request.url.startsWith(prefix) ? request.url.slice(prefix.length) : '';
    const episode = sharedStreams.get(request.url) ?? (/^(0|[1-9]\d*)$/.test(id) ? episodes[Number(id)] : undefined);
    if (!episode) {
        response.writeHead(404).end();
        return;
    }

    const file = await realpath(episode.file);
    const relativePath = relative(root, file);
    if (relativePath === '..' || relativePath.startsWith('..' + sep) || isAbsolute(relativePath)) {
        response.writeHead(404).end();
        return;
    }
    const stat = await lstat(file);
    if (!stat.isFile()) {
        response.writeHead(404).end();
        return;
    }

    const { size } = stat;
    const headers = { 'Content-Type': episode.type, 'Accept-Ranges': 'bytes' };
    const range = request.method === 'GET' && request.headers.range;
    const bounds = range ? getRange(range, size) : null;
    if (range && !bounds) {
        response.writeHead(416, { ...headers, 'Content-Range': `bytes */${size}` }).end();
        return;
    }
    if (bounds) {
        const { start, end } = bounds;
        headers['Content-Range'] = `bytes ${start}-${end}/${size}`;
        headers['Content-Length'] = end - start + 1;
    } else {
        headers['Content-Length'] = size;
    }
    response.writeHead(bounds ? 206 : 200, headers);
    if (request.method === 'HEAD' || size === 0) {
        response.end();
        return;
    }
    await pipeline(createReadStream(file, bounds ?? {}), response);
}

createServer((request, response) => {
    serve(request, response).catch((error) => {
        if (response.destroyed) return;
        if (response.headersSent) {
            response.destroy(error);
            return;
        }
        response.writeHead(error.code === 'ENOENT' ? 404 : 500).end();
    });
}).listen(Number(port), host, () => {
    if (process.argv.includes('--discover')) startDiscovery();
    console.log(`Catálogo (${episodes.length} episódios): ${origin}${accessPath}/catalog`);
    console.log(`Assistir na TV: ${origin}${accessPath}/watch`);
    console.log(`Controle no PC: ${origin}${accessPath}/remote`);
});
