import { chromium } from 'playwright';
import { spawn } from 'node:child_process';
import { writeFile } from 'node:fs/promises';
const server=spawn(process.execPath,['node_modules/vite/bin/vite.js','preview','--host','127.0.0.1','--port','12333','--strictPort'],{stdio:'inherit'});
let browser;
try {
    for(let i=0;i<100;i++) {
        if(server.exitCode!==null) throw Error('preview server exited');
        try { if((await fetch('http://127.0.0.1:12333')).ok) break; } catch {}
        if(i===99) throw Error('preview server unavailable');
        await new Promise(r=>setTimeout(r,100));
    }
    browser=await chromium.launch({headless:process.env.HEADED!=='1'});
    const modes=['vue','direct','binary'];
    const operations=['burst','filter','reverse','select'];
    const samples=[];
    const startup=[];
    for(let round=0;round<3;round++) for(let k=0;k<modes.length;k++) {
        const mode=modes[(round+k)%modes.length];
        const context=await browser.newContext({viewport:{width:1280,height:900}});
        const page=await context.newPage();
        const errors=[];
        page.on('pageerror',error=>errors.push(String(error)));
        await page.goto('http://127.0.0.1:12333/?mode='+mode);
        await page.waitForFunction(()=>!!window.shootout,{},{timeout:60000});
        startup.push({mode,ms:await page.evaluate(()=>window.shootout.startupMs),
            resources:await page.evaluate(()=>performance.getEntriesByType('resource').map(r=>({name:r.name,bytes:r.encodedBodySize})))});
        for(let i=0;i<12;i++) for(let j=0;j<operations.length;j++) {
            const op=(i+j)%operations.length;
            const sample=await page.evaluate(([op,i])=>window.shootout.measure(op,i),[op,i]);
            if(i>=2) samples.push({mode,operation:operations[op],round,...sample});
        }
        if(errors.length) throw Error(errors.join('\n'));
        await context.close();
    }
    const percentile=(a,p)=>[...a].sort((a,b)=>a-b)[Math.ceil(a.length*p)-1];
    const summary=modes.flatMap(mode=>operations.map(operation=>{
        const rows=samples.filter(s=>s.mode===mode && s.operation===operation);
        return {mode,operation,n:rows.length,
            medianCommitMs:percentile(rows.map(s=>s.commitMs),.5),
            p95CommitMs:percentile(rows.map(s=>s.commitMs),.95),
            medianFrameMs:percentile(rows.map(s=>s.frameMs),.5),
            p95FrameMs:percentile(rows.map(s=>s.frameMs),.95),
            medianCrossings:percentile(rows.map(s=>s.crossings),.5),
            medianValueBytes:percentile(rows.map(s=>s.valueBytes),.5)};
    }));
    console.table(summary);
    await writeFile('results.json',JSON.stringify({browser:browser.version(),startup,samples,summary},null,2));
} finally {
    if(browser) await browser.close();
    server.kill();
}
