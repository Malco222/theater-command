// Pictures from the JSON that scene.py writes, by js/view.html in a browser without a window:
//   node render.cjs IN.json OUT.png [IN.json OUT.png ...]    in a folder that holds js/ and the pictures the JSON names
const { chromium } = require('playwright');
const fs = require('fs');
const http = require('http');
const path = require('path');

const KINDS = { '.js': 'text/javascript', '.html': 'text/html', '.png': 'image/png' };
const root = process.cwd();

const server = http.createServer((asked, answer) => {
  const file = path.join(root, decodeURIComponent(asked.url.split('?')[0]));
  fs.readFile(file, (wrong, data) => {
    if (wrong) {
      answer.writeHead(404);
      answer.end();
      return;
    }
    answer.writeHead(200, { 'content-type': KINDS[path.extname(file)] || 'application/json' });
    answer.end(data);
  });
});

(async () => {
  await new Promise((ready) => server.listen(0, '127.0.0.1', ready));
  const browser = await chromium.launch({
    args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist'],
  });
  const jobs = process.argv.slice(2);
  for (let i = 0; i < jobs.length; i += 2) {
    const { w, h } = JSON.parse(fs.readFileSync(jobs[i]));
    const page = await browser.newPage({ viewport: { width: w, height: h }, deviceScaleFactor: 1 });
    page.on('console', (m) => console.log('>', m.text()));
    page.on('pageerror', (e) => console.log('!', e.message));
    await page.goto(`http://127.0.0.1:${server.address().port}/js/view.html`);
    await page.waitForFunction('window.ready');
    const triangles = await page.evaluate((url) => draw(url), '/' + path.relative(root, jobs[i]));
    const picture = await page.evaluate(() => document.querySelector('canvas').toDataURL('image/png'));
    fs.writeFileSync(jobs[i + 1], Buffer.from(picture.split(',')[1], 'base64'));
    console.log(jobs[i + 1], triangles, 'triangles');
    await page.close();
  }
  await browser.close();
  server.close();
})();
