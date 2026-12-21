import { defineConfig } from 'vite';
import designTokens from './scripts/design-tokens.mjs';
import iconAssets from './scripts/icons.mjs';
import tailwindcss from '@tailwindcss/vite';

export default defineConfig({
  plugins: [designTokens(), iconAssets(), tailwindcss()],
  build: {
    target: 'es2022',
    outDir: process.env.ENENRA_WEB_DIST ?? 'dist',
    emptyOutDir: true,
    sourcemap: false,
    cssCodeSplit: false,
    assetsInlineLimit: 0,
  },
});
