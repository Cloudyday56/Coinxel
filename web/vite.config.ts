import { defineConfig } from 'vite';

export default defineConfig({
  base: './', // works under a sub-path, such as GitHub Pages
  server: { fs: { allow: ['..'] } }, // the font lives in ../assets
});
