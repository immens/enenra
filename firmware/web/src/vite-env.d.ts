/// <reference types="vite/client" />

declare module '*.css';

declare const process: {
  env: Record<string, string | undefined>;
};
