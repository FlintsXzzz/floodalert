/// <reference types="vitest/config" />
import { defineConfig } from 'vite';
import react from '@vitejs/plugin-react';
import tailwindcss from '@tailwindcss/vite';
import { viteSingleFile } from 'vite-plugin-singlefile';

// `npm run build:single` inlines everything into one HTML file (used for the
// hosted preview). The normal build emits hashed assets for any static host.
export default defineConfig(({ mode }) => ({
  plugins: [react(), tailwindcss(), ...(mode === 'single' ? [viteSingleFile()] : [])],
  // Dev-only proxy: firmware tidak mengirim header CORS, jadi /api harus
  // same-origin. Produksi mengasumsikan dashboard disajikan dari origin
  // perangkat (atau reverse-proxy yang setara). Atur target dengan
  // FLOODALERT_DEVICE_URL bila perangkat bukan floodalert.local.
  server: {
    proxy: {
      '/api': process.env.FLOODALERT_DEVICE_URL ?? 'http://floodalert.local',
    },
  },
  build: { outDir: mode === 'single' ? 'dist-single' : 'dist', target: 'es2020' },
  test: { environment: 'node', include: ['tests/**/*.test.ts'] },
}));
