import { chromium } from 'playwright';

const browser = await chromium.launch({ headless: true, args: ['--no-sandbox'] });
try {
  const page = await browser.newPage();
  page.on('console', msg => { if (msg.type() === 'error') console.error(msg.text()); });
  await page.goto('http://127.0.0.1:12333/', { waitUntil: 'load' });
  await page.waitForFunction(() => window.benchReady === true || window.benchResults?.ok === false, { timeout: 30000 });
  const outcome = await page.evaluate(() => window.runMarlinspikeBench?.());
  console.log(JSON.stringify(outcome, null, 2));
  if (!outcome?.ok || outcome.samples.length !== 6) {
    throw new Error('Wasm/browser DOM benchmark failed');
  }
  for (const sample of outcome.samples) {
    if (sample.mode === 'batched' && sample.domWrites !== 1) throw new Error('DOM batching regression');
  }
} finally {
  await browser.close();
}
