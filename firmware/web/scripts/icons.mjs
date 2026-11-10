import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { dirname, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

export default function iconAssets() {
  const webRoot = resolve(dirname(fileURLToPath(import.meta.url)), '..');
  const output = resolve(webRoot, process.env.ENENRA_WEB_DIST ?? 'dist', '../build-icons');
  return {
    name: 'enenra-icons',
    config() {
      execFileSync('python3', [resolve(webRoot, '../../tools/generate-icons.py'), '--output', output]);
      return { resolve: { alias: { 'enenra-icons': resolve(output, 'icons.ts') } } };
    },
    generateBundle() {
      this.emitFile({ type: 'asset', fileName: 'assets/icons.svg', source: readFileSync(resolve(output, 'icons.svg')) });
    },
  };
}
