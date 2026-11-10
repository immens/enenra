import preact from '@preact/preset-vite';
import { defineConfig } from 'vite';
import designTokens from './scripts/design-tokens.mjs';
import iconAssets from './scripts/icons.mjs';
import tailwindcss from '@tailwindcss/vite';

export default defineConfig({
  plugins: [preact(), designTokens(), iconAssets(), tailwindcss()],
  build: {
    target: 'es2022',
    outDir: process.env.ENENRA_WEB_DIST ?? 'dist',
    emptyOutDir: true,
    sourcemap: false,
    cssCodeSplit: false,
    rollupOptions: {
      output: {
        entryFileNames: 'assets/index.js',
        chunkFileNames: 'assets/chunk-[name].js',
        assetFileNames: ({ names }) => names?.some((name) => name.endsWith('.css'))
          ? 'assets/index.css'
          : 'assets/[name][extname]',
      },
    },
  },
});
