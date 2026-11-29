const [catalogArgument, episodeArgument = '1'] = process.argv.slice(2);
const timeout = 30_000;
const MiB = 1024 * 1024;

async function measureRange(mediaUrl, label, start, end, fileSize) {
    const started = performance.now();
    const response = await fetch(mediaUrl, {
        headers: { Range: `bytes=${start}-${end}` },
        redirect: 'error',
        signal: AbortSignal.timeout(timeout),
    });
    if (response.status !== 206 ||
        response.headers.get('content-range') !== `bytes ${start}-${end}/${fileSize}`) {
        await response.body?.cancel();
        throw new Error(`${label}: resposta fora do intervalo solicitado (HTTP ${response.status}).`);
    }

    let firstByte;
    let bytes = 0;
    for await (const chunk of response.body) {
        firstByte ??= performance.now();
        bytes += chunk.length;
    }
    const elapsed = performance.now() - started;
    if (bytes !== end - start + 1 || firstByte === undefined) {
        throw new Error(`${label}: leitura incompleta.`);
    }
    return {
        teste: label,
        'MiB': Number((bytes / MiB).toFixed(2)),
        'primeiro byte (ms)': Number((firstByte - started).toFixed(1)),
        'tempo total (ms)': Number(elapsed.toFixed(1)),
        'Mbps': Number((bytes * 0.008 / elapsed).toFixed(1)),
    };
}

async function run() {
    if (!catalogArgument || !/^[1-9]\d*$/.test(episodeArgument)) {
        throw new Error('Uso: node tools/ps5/lan-benchmark.mjs <URL do catálogo> [número do episódio]');
    }
    const catalogUrl = new URL(catalogArgument);
    const match = /^\/([0-9a-f]{48})\/catalog$/.exec(catalogUrl.pathname);
    if (catalogUrl.protocol !== 'http:' || !match) {
        throw new Error('Informe a URL HTTP do catálogo impressa pelo servidor do AniT.');
    }
    const catalogStarted = performance.now();
    const response = await fetch(catalogUrl, { redirect: 'error', signal: AbortSignal.timeout(timeout) });
    if (!response.ok) {
        await response.body?.cancel();
        throw new Error(`Catálogo indisponível (HTTP ${response.status}).`);
    }
    const { episodes } = await response.json();
    const catalogElapsed = performance.now() - catalogStarted;
    const episode = episodes?.[Number(episodeArgument) - 1];
    const mediaPrefix = `/${match[1]}/media/`;
    if (typeof episode?.url !== 'string' || !episode.url.startsWith(mediaPrefix) ||
        !/^\d+$/.test(episode.url.slice(mediaPrefix.length))) {
        throw new Error('O número indicado não aponta para um episódio válido.');
    }
    const mediaUrl = new URL(episode.url, catalogUrl);
    const metadata = await fetch(mediaUrl, {
        method: 'HEAD', redirect: 'error', signal: AbortSignal.timeout(timeout),
    });
    const size = Number(metadata.headers.get('content-length'));
    if (!metadata.ok || !Number.isSafeInteger(size) || size <= 0) {
        throw new Error('Não foi possível obter o tamanho do episódio.');
    }

    const middle = Math.floor(size / 2);
    console.log(`${episode.name} · catálogo em ${catalogElapsed.toFixed(1)} ms · ${(size / MiB).toFixed(2)} MiB`);
    console.table([
        await measureRange(mediaUrl, 'Início', 0, Math.min(size, 256 * 1024) - 1, size),
        await measureRange(mediaUrl, 'Avanço até o meio', middle, Math.min(size, middle + 256 * 1024) - 1, size),
        await measureRange(mediaUrl, 'Transferência', 0, Math.min(size, 32 * MiB) - 1, size),
    ]);
}

run().catch((error) => {
    console.error(error.message);
    process.exitCode = 1;
});
