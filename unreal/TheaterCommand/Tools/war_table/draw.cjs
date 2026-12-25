// Pictures of the war table's screens from look's lists of draws, and the widths of the letters it measures with.
// node draw.cjs advances <fonts folder> <out.txt>
// node draw.cjs draw <fonts folder> <map picture or -> <scale> <list.json> <out.jpg> [<list.json> <out.jpg> ...]
const { chromium } = require('playwright');
const { readFileSync, writeFileSync } = require('fs');
const FACES = ['PTSerif-Regular', 'PTSerif-Bold', 'PTSerif-Italic', 'CourierPrime-Regular', 'CourierPrime-Bold'];
const fonts = async (page, dir) => { for (let i = 0; i < 5; i++) await page.evaluate(async ([n, b]) => { const f = new FontFace(n, `url(data:font/ttf;base64,${b})`); await f.load(); document.fonts.add(f); }, ['F' + i, readFileSync(`${dir}/${FACES[i]}.ttf`).toString('base64')]); };
function paint([list, map, scale, flags]) {
  const c = document.createElement('canvas'), W = Math.round(list.w * list.per * scale), H = Math.round(list.h * list.per * scale); c.width = W; c.height = H;
  const x = c.getContext('2d'), s = list.per * scale; const ink = ([rgb, a]) => `rgba(${rgb >> 16},${(rgb >> 8) & 255},${rgb & 255},${a})`;
  const run = async () => {
    if (map) { const i = new Image(); i.src = map; await i.decode(); const k = Math.max(W / i.width, H / i.height); x.drawImage(i, (W - i.width * k) / 2, (H - i.height * k) / 2, i.width * k, i.height * k); } else { x.fillStyle = '#5b6250'; x.fillRect(0, 0, W, H); }
    x.scale(s, s);
    const pics = {};
    for (const d of [...list.under, ...list.marks, ...list.draws, ...list.over]) {
      x.save(); if (d.turn) { x.translate(d.mx, d.my); x.rotate(d.turn * Math.PI / 180); x.translate(-d.mx, -d.my); }
      const box = (g) => { x.beginPath(); x.roundRect(d.x + g, d.y + g, Math.max(0, d.w - 2 * g), Math.max(0, d.h - 2 * g), Math.max(0, Math.min(d.r - g, d.h / 2 - g, d.w / 2 - g))); };
      if (d.k === 0) { if (d.f[1] > 0) { box(0); x.fillStyle = ink(d.f); x.fill(); } if (d.ew > 0 && d.e[1] > 0) { box(d.ew / 2); x.strokeStyle = ink(d.e); x.lineWidth = d.ew; x.stroke(); } }
      else if (d.k === 1) { const g = d.across ? x.createLinearGradient(d.x, 0, d.x + d.w, 0) : x.createLinearGradient(0, d.y, 0, d.y + d.h); g.addColorStop(0, ink(d.f)); g.addColorStop(1, ink(d.e)); box(0); x.fillStyle = g; x.fill(); }
      else if (d.k === 2) { x.translate(d.x + d.w / 2, d.y + d.h * 0.46); x.scale(d.w * 0.62, d.h * 0.68); const g = x.createRadialGradient(0, 0, 0, 0, 0, 1); g.addColorStop(0, ink(d.f)); g.addColorStop(0.42, ink(d.f)); g.addColorStop(1, ink(d.e)); x.fillStyle = g; x.fillRect(-2, -2, 4, 4); }
      else if (d.k === 3) { x.font = `${d.size}px F${d.face}`; x.letterSpacing = `${d.size * d.gap / 1000}px`; x.fillStyle = ink(d.f); const m = x.measureText('Hg'); const tall = m.fontBoundingBoxAscent + m.fontBoundingBoxDescent; x.fillText(d.t, d.x, d.y + (d.h - tall) / 2 + m.fontBoundingBoxAscent); }
      else if (d.k === 4) { x.globalAlpha = d.f[1]; const key = d.key; if (!pics[key]) { const i = new Image(); i.src = 'data:image/svg+xml;base64,' + btoa(unescape(encodeURIComponent((flags[key] || flags['?']).replace('<svg ', '<svg xmlns="http://www.w3.org/2000/svg" ').replace('class="flag"', '').replace('width="60"', 'width="600"').replace('height="36"', 'height="360"')))); await i.decode(); pics[key] = i; } const i = pics[key]; if (d.r > 0) { const want = d.h / d.w, h = Math.min(1, want / 0.6); x.drawImage(i, 0, i.height * Math.min(d.r, 1 - h), i.width, i.height * h, d.x, d.y, d.w, d.h); } else x.drawImage(i, d.x, d.y, d.w, d.h); }
      else { if (d.tris && d.f[1] > 0) { x.fillStyle = ink(d.f); x.beginPath(); for (let i = 0; i < d.tris.length; i += 6) { const t = d.tris, turn = (t[i + 2] - t[i]) * (t[i + 5] - t[i + 1]) - (t[i + 3] - t[i + 1]) * (t[i + 4] - t[i]) < 0; x.moveTo(t[i], t[i + 1]); if (turn) { x.lineTo(t[i + 4], t[i + 5]); x.lineTo(t[i + 2], t[i + 3]); } else { x.lineTo(t[i + 2], t[i + 3]); x.lineTo(t[i + 4], t[i + 5]); } x.closePath(); } x.fill('nonzero'); } if (d.pts && d.ew > 0) { x.beginPath(); for (let i = 0; i < d.pts.length; i += 2) x[i ? 'lineTo' : 'moveTo'](d.pts[i], d.pts[i + 1]); x.strokeStyle = ink(d.e); x.lineWidth = d.ew; x.lineJoin = 'round'; if (d.d) x.setLineDash([d.d, d.d * 0.75]); x.stroke(); } }
      x.restore();
    }
    return c.toDataURL('image/jpeg', 0.92);
  };
  return run();
}
(async () => {
  const [what, dir, ...rest] = process.argv.slice(2); const b = await chromium.launch(), p = await b.newPage(); await p.setContent('<body></body>'); await fonts(p, dir);
  if (what === 'advances') {
    const rows = await p.evaluate(() => { const x = document.createElement('canvas').getContext('2d'), out = []; const codes = []; for (let c = 32; c < 384; c++) if (c < 127 || c > 159) codes.push(c); codes.push(0x2018, 0x2019, 0x201c, 0x201d, 0x2026, 0x2013, 0x2014); for (let f = 0; f < 5; f++) { x.font = `1000px F${f}`; for (const c of codes) out.push(`${f} ${c} ${x.measureText(String.fromCharCode(c)).width / 1000}`); } return out; });
    writeFileSync(rest[0], rows.join('\n') + '\n');
  } else {
    const [map, scale, ...pairs] = rest; const pic = map === '-' ? '' : `data:image/jpeg;base64,${readFileSync(map).toString('base64')}`; const flags = JSON.parse(readFileSync(`${__dirname}/flags.json`, 'utf8'));
    for (let i = 0; i < pairs.length; i += 2) { const url = await p.evaluate(paint, [JSON.parse(readFileSync(pairs[i], 'utf8')), pic, Number(scale), flags]); writeFileSync(pairs[i + 1], Buffer.from(url.split(',')[1], 'base64')); }
  }
  await b.close();
})();
