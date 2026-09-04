import { execFileSync } from 'node:child_process';
import { dirname, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

// WEB-004: host-only bridge; Python owns the common format, Vite owns CSS bundling.
export default function designTokens() {
  const webRoot = resolve(dirname(fileURLToPath(import.meta.url)), '..');
  const output = resolve(webRoot, process.env.ENENRA_WEB_DIST ?? 'dist', '../build-design-tokens');
  return {
    name: 'enenra-design-tokens',
    config() {
      execFileSync('python3', [resolve(webRoot, '../../tools/generate-design-tokens.py'), '--output', output]);
      return { resolve: { alias: {
        'enenra-design-tokens': resolve(output, 'tokens.css'),
        'enenra-daisy-theme': resolve(output, 'daisy-theme.css'),
      } } };
    },
  };
}
