import { createHash } from 'node:crypto';
import { gzipSync } from 'node:zlib';
import { mkdir, readFile, readdir, writeFile } from 'node:fs/promises';
import { dirname, extname, join } from 'node:path';

const distribution = process.env.ENENRA_WEB_DIST ?? 'dist';
const output = process.env.ENENRA_WEB_EMBED_CPP;
if (!output) {
  throw new Error('ENENRA_WEB_EMBED_CPP is required');
}

const types = { '.css': 'text/css; charset=utf-8', '.js': 'text/javascript; charset=utf-8', '.svg': 'image/svg+xml' };
const inputs = [{ file: 'index.html', route: '/', type: 'text/html; charset=utf-8' }];
for (const name of (await readdir(join(distribution, 'assets'))).sort()) {
  const type = types[extname(name)];
  if (!type || !/^[\w-]+-[\w-]{8}\.\w+$/.test(name)) {
    throw new Error(`Expected a fingerprinted Web asset: ${name}`);
  }
  inputs.push({ file: `assets/${name}`, route: `/assets/${name}`, type });
}

const encoded = [];
for (const input of inputs) {
  const source = await readFile(join(distribution, input.file));
  const compressed = gzipSync(source, { level: 9, mtime: 0 });
  const etag = input.route === '/' ? `"${createHash('sha256').update(compressed).digest('hex')}"` : null;
  encoded.push({ ...input, compressed, etag });
}

const bytes = (buffer) => {
  const rows = [];
  for (let offset = 0; offset < buffer.length; offset += 16) {
    rows.push(`    ${[...buffer.subarray(offset, offset + 16)]
      .map((value) => `0x${value.toString(16).padStart(2, '0')}`)
      .join(', ')}`);
  }
  return rows.join(',\n');
};

const arrays = encoded.map((asset, index) => `
alignas(4) constexpr std::array<std::uint8_t, ${asset.compressed.length}> kAsset${index}{
${bytes(asset.compressed)}
};`).join('\n');

const descriptors = encoded.map((asset, index) =>
  `    EmbeddedWebAsset{"${asset.route}", "${asset.type}", ${asset.etag ? JSON.stringify(asset.etag) : 'nullptr'}, kAsset${index}},`).join('\n');

const generated = `// Generated from firmware/web sources. Do not edit or commit.
#include "enenra/web/web_assets.h"

#include <array>

namespace enenra::web {
namespace {
${arrays}

constexpr std::array<EmbeddedWebAsset, ${encoded.length}> kAssets{{
${descriptors}
}};

}  // namespace

std::span<const EmbeddedWebAsset, kWebAssetCount> embedded_web_assets() noexcept { return kAssets; }

}  // namespace enenra::web
`;

await mkdir(dirname(output), { recursive: true });
await writeFile(output, generated, 'utf8');
