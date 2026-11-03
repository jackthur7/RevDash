// Captura a PRÉVIA WEB do tema padrão para compará-la com a renderização LVGL do simulador (tools/compare.py).
const { chromium } = require('playwright');
(async () => {
  const b = await chromium.launch();
  const p = await (await b.newContext({ viewport: { width: 760, height: 900 } })).newPage();
  await p.goto(process.env.EDITOR_URL || 'http://127.0.0.1:8765');
  await p.waitForSelector('#pages .pg');
  await p.click('#tabs button:has-text("Páginas")');
  await p.evaluate(() => { S.sel = -1; renderPreview(); });
  await p.locator('#wrap').screenshot({ path: (process.env.E2E_OUT || '/tmp/e2e') + '/preview_painel.png' });
  await p.click('#pages .pg >> nth=1 >> span');
  await p.locator('#wrap').screenshot({ path: (process.env.E2E_OUT || '/tmp/e2e') + '/preview_animacao.png' });
  await b.close();
})();
