const {chromium}=require('playwright'),http=require('http'),fs=require('fs'),path=require('path');
(async()=>{const root=process.cwd();const s=http.createServer((q,r)=>{const f=path.join(root,decodeURIComponent(q.url.split('?')[0]));fs.readFile(f,(e,d)=>{if(e){r.writeHead(404);r.end();return}r.writeHead(200,{'content-type':f.endsWith('.js')?'text/javascript':f.endsWith('.html')?'text/html':f.endsWith('.png')?'image/png':'application/json'});r.end(d)})}).listen(0);
const port=s.address().port;const b=await chromium.launch({args:['--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader','--ignore-gpu-blocklist']});
const jobs=process.argv.slice(2);for(let i=0;i<jobs.length;i+=2){const S=JSON.parse(fs.readFileSync(jobs[i]));const p=await b.newPage({viewport:{width:S.w,height:S.h},deviceScaleFactor:1});p.on('console',m=>console.log('>',m.text()));p.on('pageerror',e=>console.log('!',e.message));
await p.goto(`http://localhost:${port}/js/view.html`);await p.waitForFunction('window.ready');const n=await p.evaluate(u=>draw(u),'/'+path.relative(root,jobs[i]));
const d=await p.evaluate(()=>document.querySelector('canvas').toDataURL('image/png'));fs.writeFileSync(jobs[i+1],Buffer.from(d.split(',')[1],'base64'));console.log(jobs[i+1],n,'tris');await p.close()}
await b.close();s.close()})()
