import { execFileSync } from 'node:child_process';
import { dirname, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

export default function iconAssets() {
  const webRoot = resolve(dirname(fileURLToPath(import.meta.url)), '..');
  const output = resolve(webRoot, process.env.ENENRA_WEB_DIST ?? 'dist', '../build-icons');
  return {
    name: 'enenra-icons',
    config() {
      execFileSync('python3', [resolve(webRoot, '../../tools/generate-icons.py'), '--output', output]);
      return { resolve: { alias: {
        'enenra-icons': resolve(output, 'icons.ts'),
        'enenra-sprite.svg': resolve(output, 'icons.svg'),
      } } };
    },
  };
}
