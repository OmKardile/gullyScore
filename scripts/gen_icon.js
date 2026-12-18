// Generate GullyScore app icon assets via headless Chromium SVG rendering.
// Variants: icon (1024), adaptive fg/bg/mono (1024), splash (1024), favicon (64/196)
const { chromium } = require("/home/z/node_modules/playwright");

const NAVY = "#0E1B2E";
const NAVY_HI = "#1B2E47";
const CRIMSON = "#B4232A";
const CRIMSON_HI = "#D92E35";
const CRIMSON_LO = "#7E151B";
const PAPER = "#F6F3EC";

// Ball with seam, centered at (cx, cy), radius r
function ball(cx, cy, r, opts = {}) {
  const fill = opts.mono ? "none" : `url(#ballGrad)`;
  const stroke = opts.mono ? PAPER : "none";
  const sw = opts.mono ? Math.max(4, r * 0.035) : 0;
  const seamColor = opts.mono ? PAPER : PAPER;
  const seamW = Math.max(3, r * 0.03);
  const dash = `${r * 0.012} ${r * 0.075}`;
  const off = r * 0.085;
  const tilt = 0.10; // gentle tilt of the seam
  const y = (x, lift) => cy + (Math.cos((x - cx) / r) * -r) * lift;
  const seamPath = (lift) =>
    `M ${cx - r * 0.985} ${cy + r * tilt * 0.4 - lift} Q ${cx} ${cy + r * 0.12 - lift + r * 0.02} ${cx + r * 0.985} ${cy - r * tilt * 0.4 - lift}`;
  return `
    <circle cx="${cx}" cy="${cy}" r="${r}" fill="${fill}" stroke="${stroke}" stroke-width="${sw}"/>
    ${
      opts.mono
        ? ""
        : `<ellipse cx="${cx - r * 0.42}" cy="${cy - r * 0.45}" rx="${r * 0.32}" ry="${r * 0.2}" fill="white" opacity="0.16" filter="url(#soft)"/>`
    }
    <path d="${seamPath(off * 1.6)}" fill="none" stroke="${seamColor}" stroke-width="${seamW * 0.9}" stroke-linecap="round" stroke-dasharray="${dash}" opacity="0.95"/>
    <path d="${seamPath(0)}" fill="none" stroke="${seamColor}" stroke-width="${seamW * 0.55}" stroke-linecap="round" opacity="${opts.mono ? 0.9 : 0.85}"/>
    <path d="${seamPath(-off * 1.6)}" fill="none" stroke="${seamColor}" stroke-width="${seamW * 0.9}" stroke-linecap="round" stroke-dasharray="${dash}" opacity="0.95"/>
  `;
}

function svgFor(variant, size) {
  const defs = `
    <defs>
      <radialGradient id="ballGrad" cx="36%" cy="30%" r="80%">
        <stop offset="0%" stop-color="${CRIMSON_HI}"/>
        <stop offset="55%" stop-color="${CRIMSON}"/>
        <stop offset="100%" stop-color="${CRIMSON_LO}"/>
      </radialGradient>
      <radialGradient id="bgGrad" cx="30%" cy="20%" r="95%">
        <stop offset="0%" stop-color="${NAVY_HI}"/>
        <stop offset="100%" stop-color="${NAVY}"/>
      </radialGradient>
      <filter id="soft" x="-40%" y="-40%" width="180%" height="180%">
        <feGaussianBlur stdDeviation="${size * 0.012}"/>
      </filter>
    </defs>`;

  let body = "";
  switch (variant) {
    case "icon": // full app icon: navy bg + ball + wordmark dot
      body = `
        <rect width="${size}" height="${size}" fill="url(#bgGrad)"/>
        ${ball(size / 2, size * 0.47, size * 0.27)}`;
      break;
    case "foreground": // adaptive foreground: ball only, safe-zone sized
      body = ball(size / 2, size / 2, size * 0.235);
      break;
    case "background":
      body = `<rect width="${size}" height="${size}" fill="url(#bgGrad)"/>`;
      break;
    case "monochrome":
      body = ball(size / 2, size / 2, size * 0.235, { mono: true });
      break;
    case "splash":
      body = `
        <rect width="${size}" height="${size}" fill="none"/>
        ${ball(size / 2, size * 0.44, size * 0.2)}`;
      break;
    case "favicon":
      body = `
        <rect width="${size}" height="${size}" rx="${size * 0.08}" fill="${NAVY}"/>
        ${ball(size / 2, size / 2, size * 0.34)}`;
      break;
  }

  return `<svg xmlns="http://www.w3.org/2000/svg" width="${size}" height="${size}" viewBox="0 0 ${size} ${size}">${defs}${body}</svg>`;
}

(async () => {
  const browser = await chromium.launch({ args: ["--no-sandbox"] });
  const page = await browser.newPage({ viewport: { width: 1024, height: 1024 }, deviceScaleFactor: 1 });

  const jobs = [
    ["icon", 1024, "/home/z/my-project/GullyScoreRN/assets/icon.png"],
    ["foreground", 1024, "/home/z/my-project/GullyScoreRN/assets/android-icon-foreground.png"],
    ["background", 1024, "/home/z/my-project/GullyScoreRN/assets/android-icon-background.png"],
    ["monochrome", 1024, "/home/z/my-project/GullyScoreRN/assets/android-icon-monochrome.png"],
    ["splash", 1024, "/home/z/my-project/GullyScoreRN/assets/splash-icon.png"],
    ["favicon", 196, "/home/z/my-project/GullyScoreRN/assets/favicon.png"],
  ];

  for (const [variant, size, out] of jobs) {
    const svg = svgFor(variant, size);
    await page.setContent(
      `<!doctype html><html><body style="margin:0;background:transparent">${svg}</body></html>`
    );
    await page.screenshot({ path: out, clip: { x: 0, y: 0, width: size, height: size }, omitBackground: true });
    console.log("wrote", out, size + "x" + size);
  }
  await browser.close();
})();
