import { gzipSync } from 'node:zlib';
import { mkdir, readFile, writeFile } from 'node:fs/promises';
import { dirname, join } from 'node:path';

const distribution = process.env.ENENRA_WEB_DIST ?? 'dist';
const output = process.env.ENENRA_WEB_EMBED_CPP;
if (!output) {
  throw new Error('ENENRA_WEB_EMBED_CPP is required');
}

const inputs = [
  { file: 'index.html', route: '/', type: 'text/html; charset=utf-8' },
  { file: 'assets/index.css', route: '/assets/index.css', type: 'text/css; charset=utf-8' },
  { file: 'assets/index.js', route: '/assets/index.js', type: 'text/javascript; charset=utf-8' },
  { file: 'assets/icons.svg', route: '/assets/icons.svg', type: 'image/svg+xml' },
];

const encoded = [];
for (const input of inputs) {
  const source = await readFile(join(distribution, input.file));
  const compressed = gzipSync(source, { level: 9, mtime: 0 });
  encoded.push({ ...input, compressed });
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
  `    EmbeddedWebAsset{"${asset.route}", "${asset.type}", "gzip", kAsset${index}},`).join('\n');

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

std::span<const EmbeddedWebAsset> embedded_web_assets() noexcept { return kAssets; }

}  // namespace enenra::web
`;

await mkdir(dirname(output), { recursive: true });
await writeFile(output, generated, 'utf8');
