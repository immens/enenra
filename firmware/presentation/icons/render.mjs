// UI-039: host-only SVG rasterization; the renderer and WASM never enter firmware/Web assets.
import { readFile, writeFile } from 'node:fs/promises';
import { createRequire } from 'node:module';
import { join } from 'node:path';
import { Resvg, initWasm } from '@resvg/resvg-wasm';

const require = createRequire(import.meta.url);
await initWasm(await readFile(require.resolve('@resvg/resvg-wasm/index_bg.wasm')));
const directory = process.argv[2];
const jobs = JSON.parse(await readFile(join(directory, 'render.json'), 'utf8'));
for (const job of jobs) {
  const renderer = new Resvg(await readFile(join(directory, job.input), 'utf8'), {
    fitTo: { mode: 'width', value: job.size },
    font: { loadSystemFonts: false },
  });
  const image = renderer.render();
  if (image.width !== job.size || image.height !== job.size) {
    throw new Error('Icon renderer returned unexpected dimensions');
  }
  const alpha = Buffer.alloc(job.size * job.size);
  const pixels = image.pixels;
  for (let pixel = 0; pixel < alpha.length; ++pixel) alpha[pixel] = pixels[pixel * 4 + 3];
  await writeFile(join(directory, job.output), alpha);
  image.free();
  renderer.free();
}
