// Genera las imágenes de los instaladores y el ícono de la app (emblema + letra Jost).
// Uso: node installer/art/render.mjs [inhale|exhale|hum]   (necesita Playwright con Chromium; después corre
//      to_bmp.py con el mismo producto). Sin producto (o con PRODUCT=...) hace el de INHALE.
import { createRequire } from 'node:module';
const { chromium } = createRequire(import.meta.url)('playwright');
import { fileURLToPath } from 'node:url';
import path from 'node:path';
import fs from 'node:fs';

// Cada plugin con su panel: INHALE gris azulado, EXHALE gris medio (0xff4d4f51, como su interfaz),
// HUM granate (0xff553a3c, como su interfaz)
const PRODUCTS = {
  inhale: { name: 'INHALE', tagline: 'SWELL GENERATOR', panel: '#424f59', sub: ['#5d6a74', '#8d969d'],
            side: ['#4a5862', '#3b4750'], icon: ['#4d5b66', '#36424b'], out: '' },
  exhale: { name: 'EXHALE', tagline: 'THROW GENERATOR', panel: '#4d4f51', sub: ['#686a6c', '#939597'],
            side: ['#55585a', '#464748'], icon: ['#585b5e', '#414243'], out: 'exhale' },
  // el lema de HUM es más largo: menos espacio entre letras para que no toque los bordes (tagSpacing, 2.4 si no se indica)
  hum:    { name: 'HUM', tagline: 'FROM VOICE TO CHORDS', tagSpacing: 1.6, panel: '#553a3c', sub: ['#705557', '#9b8082'],
            side: ['#5d4345', '#4e3233'], icon: ['#604649', '#492d2e'], out: 'hum' },
};
const product = process.argv[2] || process.env.PRODUCT || 'inhale';
const P = PRODUCTS[product];
if (!P) throw new Error(`Producto desconocido: ${product} (usa inhale, exhale o hum)`);

const here = path.dirname(fileURLToPath(import.meta.url));
const root = path.resolve(here, '..', '..');
const font = (f) => 'data:font/ttf;base64,' + fs.readFileSync(path.join(root, 'Resources', 'fonts', f)).toString('base64');
const out = path.join(here, 'out', P.out);
fs.mkdirSync(out, { recursive: true });

const PANEL = P.panel, INK = '#d4cebb', NAME = P.name;

// Emblema: rombo con un crescendo (<) y la barra de la palabra
function emblem(cx, cy, s, color, sw) {
  const p = (x, y) => `${(cx + x * s).toFixed(2)},${(cy + y * s).toFixed(2)}`;
  return `<g fill="none" stroke="${color}" stroke-width="${sw}" stroke-linejoin="round">
    <polygon points="${p(0, -1)} ${p(1.7, 0)} ${p(0, 1)} ${p(-1.7, 0)}"/>
    <polyline points="${p(0.45, -0.42)} ${p(-0.75, 0)} ${p(0.45, 0.42)}" stroke-linejoin="miter"/>
    <line x1="${(cx + 0.8 * s).toFixed(2)}" y1="${(cy - 0.48 * s).toFixed(2)}" x2="${(cx + 0.8 * s).toFixed(2)}" y2="${(cy + 0.48 * s).toFixed(2)}"/>
  </g>`;
}

const css = `
@font-face { font-family: Jost; font-weight: 400; src: url('${font('Jost-Regular.ttf')}'); }
@font-face { font-family: Jost; font-weight: 500; src: url('${font('Jost-Medium.ttf')}'); }
html, body { margin: 0; padding: 0; background: transparent; }
text { font-family: Jost; font-weight: 500; }`;

// textura suave del panel (ruido determinista)
const grain = `<filter id="grain"><feTurbulence type="fractalNoise" baseFrequency="0.9" numOctaves="2" seed="7"/>
  <feColorMatrix values="0 0 0 0 0.5  0 0 0 0 0.5  0 0 0 0 0.5  0 0 0 0.10 0"/></filter>`;

const jobs = [];

// --- macOS Installer: fondo transparente, marca abajo a la izquierda (620 x 418) -------------
for (const [name, ink, sub] of [['background', PANEL, P.sub[0]], ['background-dark', INK, P.sub[1]]]) {
  const svg = `<svg xmlns="http://www.w3.org/2000/svg" width="620" height="418" viewBox="0 0 620 418">
    ${emblem(92, 300, 26, ink, 4.2)}
    <text x="92" y="370" text-anchor="middle" font-size="27" letter-spacing="5" fill="${ink}">${NAME}</text>
    <text x="92" y="395" text-anchor="middle" font-size="10.5" letter-spacing="3.2" fill="${sub}">ECO AUDIO</text>
  </svg>`;
  jobs.push({ file: `${name}.png`, w: 620, h: 418, scale: 1, svg, transparent: true });
  jobs.push({ file: `${name}@2x.png`, w: 620, h: 418, scale: 2, svg, transparent: true });
}

// --- Windows (Inno Setup): imagen lateral 164 x 314 y cuadrito 55 x 55 ----------------------
const side = `<svg xmlns="http://www.w3.org/2000/svg" width="164" height="314" viewBox="0 0 164 314">
  <defs>${grain}<linearGradient id="g" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="${P.side[0]}"/><stop offset="1" stop-color="${P.side[1]}"/></linearGradient></defs>
  <rect width="164" height="314" fill="url(#g)"/>
  <rect width="164" height="314" filter="url(#grain)"/>
  <rect x="0" y="0" width="164" height="1" fill="#fff" opacity="0.10"/>
  ${[[16, 16], [148, 16], [16, 298], [148, 298]].map(([x, y]) => `<circle cx="${x}" cy="${y}" r="5" fill="#9aa1a6" stroke="#2a2d30" stroke-width="0.8"/><rect x="${x - 4}" y="${y - 0.7}" width="8" height="1.4" fill="#232527" transform="rotate(${(x * 7 + y * 3) % 30 - 12} ${x} ${y})"/>`).join('')}
  ${emblem(82, 122, 22, INK, 3.6)}
  <text x="82" y="186" text-anchor="middle" font-size="25" letter-spacing="4.5" fill="${INK}">${NAME}</text>
  <text x="82" y="207" text-anchor="middle" font-size="8.6" letter-spacing="${P.tagSpacing ?? 2.4}" fill="#aab0a6">${P.tagline}</text>
  <text x="82" y="276" text-anchor="middle" font-size="9" letter-spacing="2.8" fill="#9aa39f">ECO AUDIO</text>
</svg>`;
for (const [k, s] of [['100', 1], ['150', 1.5], ['200', 2]])
  jobs.push({ file: `wizard-${k}.png`, w: 164, h: 314, scale: s, svg: side });

const small = `<svg xmlns="http://www.w3.org/2000/svg" width="55" height="55" viewBox="0 0 55 55">
  <rect width="55" height="55" rx="6" fill="${PANEL}"/>
  ${emblem(27.5, 27.5, 10.5, INK, 2.2)}
</svg>`;
for (const [k, s] of [['100', 1], ['150', 1.5], ['200', 2]])
  jobs.push({ file: `small-${k}.png`, w: 55, h: 55, scale: s, svg: small });

// --- Ícono de la app (1024; cuerpo de 824 como los íconos de macOS) -------------------------
const icon = `<svg xmlns="http://www.w3.org/2000/svg" width="1024" height="1024" viewBox="0 0 1024 1024">
  <defs>${grain}
    <linearGradient id="ig" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="${P.icon[0]}"/><stop offset="1" stop-color="${P.icon[1]}"/></linearGradient>
    <filter id="sh" x="-20%" y="-20%" width="140%" height="140%"><feDropShadow dx="0" dy="10" stdDeviation="14" flood-opacity="0.35"/></filter>
    <clipPath id="c"><rect x="100" y="100" width="824" height="824" rx="185"/></clipPath>
  </defs>
  <rect x="100" y="100" width="824" height="824" rx="185" fill="url(#ig)" filter="url(#sh)"/>
  <g clip-path="url(#c)"><rect x="100" y="100" width="824" height="824" filter="url(#grain)"/></g>
  <rect x="100.5" y="100.5" width="823" height="823" rx="185" fill="none" stroke="#fff" stroke-opacity="0.10" stroke-width="2"/>
  ${emblem(512, 470, 150, INK, 26)}
  <text x="512" y="790" text-anchor="middle" font-size="118" letter-spacing="18" fill="${INK}">${NAME}</text>
</svg>`;
jobs.push({ file: 'icon.png', w: 1024, h: 1024, scale: 1, svg: icon, transparent: true });

const browser = await chromium.launch();
for (const j of jobs) {
  const page = await browser.newPage({ viewport: { width: j.w, height: j.h }, deviceScaleFactor: j.scale });
  await page.setContent(`<!DOCTYPE html><html><head><style>${css}</style></head><body>${j.svg}</body></html>`);
  await page.evaluate(() => document.fonts.ready);
  await page.waitForTimeout(80);
  await page.screenshot({ path: path.join(out, j.file), omitBackground: !!j.transparent, clip: { x: 0, y: 0, width: j.w, height: j.h } });
  await page.close();
  console.log('ok', j.file);
}
await browser.close();
