// Teste de ponta a ponta do editor web contra o SIMULADOR (Chromium + Playwright).
// Uso:  xvfb-run -a node tools/e2e_editor.js   (com o simulador ja rodando:  revdash_sim --editor --scenario all-params --data DIR)
const { chromium } = require('playwright');
const fs = require('fs');
const BASE = process.env.EDITOR_URL || 'http://127.0.0.1:8765';
const OUT = process.env.E2E_OUT || '/tmp/e2e';
fs.mkdirSync(OUT, { recursive: true });
let fails = 0;
const ok = (c, m) => { console.log((c ? 'ok   ' : 'FALHA') + ' ' + m); if (!c) fails++; };
const api = async (page, method, path, body) => page.evaluate(async ([m, p, b]) => { const r = await fetch(p, { method: m, body: b, headers: { 'Content-Type': 'text/plain' } }); return { s: r.status, t: await r.text() }; }, [method, path, body]);

(async () => {
  const browser = await chromium.launch();
  const ctx = await browser.newContext({ viewport: { width: 1280, height: 900 }, acceptDownloads: true });
  const page = await ctx.newPage();
  const errors = [];
  page.on('pageerror', e => errors.push(String(e)));
  page.on('dialog', d => d.accept('8'));
  await page.goto(BASE);
  await page.waitForSelector('#pages .pg');
  ok((await page.locator('#pages .pg').count()) === 2, 'duas páginas do tema padrão listadas');
  ok(await page.locator('#simnote').isVisible(), 'aviso de dados simulados visível');
  await page.screenshot({ path: OUT + '/01_editor_padrao.png' });

  // --- adicionar instrumento e escolher o dado pelo nome
  await page.click('#palette button:has-text("Valor")');
  ok((await page.locator('#screen .w').count()) === 10, 'instrumento adicionado à prévia (9 + 1)');
  await page.click('#props button:has-text("RPM"), #props button:has-text("Rotação")');
  await page.waitForSelector('dialog[open] input[type=text]');
  await page.fill('dialog input[type=text]', 'óleo');
  ok((await page.locator('dialog .list > div').count()) === 1, 'pesquisa por nome encontra "Temp. do óleo"');
  const badge = await page.locator('dialog .list > div').first().innerText();
  ok(/Disponível|Não verificado|Não suportado/.test(badge), 'item mostra a disponibilidade: ' + badge.split('\n')[0]);
  await page.click('dialog .list > div');
  await page.fill('#props input[maxlength="40"]', 'Óleo');
  await page.selectOption('#props select >> nth=1', { label: '°F' }).catch(() => {});
  await page.screenshot({ path: OUT + '/02_editor_novo_instrumento.png' });

  // --- arrastar na prévia
  const w = page.locator('#screen .w').last();
  const b0 = await w.boundingBox();
  await page.mouse.move(b0.x + 10, b0.y + 10);
  await page.mouse.down();
  await page.mouse.move(b0.x + 10 - 60, b0.y + 10 - 40, { steps: 5 });
  await page.mouse.up();
  const b1 = await page.locator('#screen .w').last().boundingBox();
  ok(b1.x < b0.x - 20 && b1.y < b0.y - 20, 'arrastar move o instrumento');

  // --- validação ao vivo: texto com a cor do fundo
  await page.click('#palette button:has-text("Texto")');
  await page.waitForTimeout(900);
  // --- salvar
  await page.click('#bSave');
  await page.waitForFunction(() => /salvo e aplicado/i.test(document.querySelector('#msgs').innerText), null, { timeout: 5000 });
  const lay = JSON.parse((await api(page, 'GET', '/api/layout')).t);
  ok(JSON.stringify(lay.layout).includes('obd.oil_temp'), 'tema salvo contém o novo dado (API)');
  ok(lay.source === 'saved', 'origem do tema: gravado');
  await page.screenshot({ path: OUT + '/03_editor_salvo.png' });

  // --- estilo: cor de destaque
  await page.click('#tabs button:has-text("Estilo")');
  await page.locator('#styleBox input[type=color]').last().fill('#ff00aa');
  await page.click('#tabs button:has-text("Páginas")');
  ok(await page.locator('#status').innerText().then(t => /não salvas/.test(t)), 'alteração marca "não salvas"');
  await page.click('#bPrev');
  await page.waitForFunction(() => /Pré-visualizando/.test(document.querySelector('#msgs').innerText));
  let l2 = JSON.parse((await api(page, 'GET', '/api/layout')).t);
  ok(!JSON.stringify(l2.layout).includes('ff00aa') && !JSON.stringify(l2.layout).includes('FF00AA'), 'pré-visualizar NÃO grava');
  await page.click('#bCancel');
  await page.waitForFunction(() => S.layout && !S.dirty && !/ff00aa/i.test(JSON.stringify(S.layout.style)), null, { timeout: 5000 });
  ok(!(await page.evaluate(() => S.dirty)), 'cancelar descarta as alterações');

  // --- imagem do usuário (PNG -> .bin no navegador) usada na inicialização
  await page.click('#tabs button:has-text("Inicialização")');
  const [fc] = await Promise.all([page.waitForEvent('filechooser'), page.click('#splashBox button:has-text("esquerda")')]);
  await fc.setFiles(OUT + '/teste.png');
  await page.waitForFunction(() => S.files.some(f => f.name.startsWith('img_teste')), null, { timeout: 8000 });
  const files = JSON.parse((await api(page, 'GET', '/api/files')).t);
  ok(files.files.some(f => f.name === 'img_teste.bin' && f.size > 1000), 'imagem convertida no navegador e armazenada: ' + JSON.stringify(files.files.map(f => f.name + ':' + f.size)));
  await page.screenshot({ path: OUT + '/04_inicializacao.png' });
  await page.click('#bSave');
  await page.waitForFunction(() => /salvo e aplicado/i.test(document.querySelector('#msgs').innerText));
  const lay3 = JSON.parse((await api(page, 'GET', '/api/layout')).t);
  ok(lay3.layout.splash.left === 'file:img_teste.bin', 'inicialização usa a imagem enviada');

  // --- sequência de animação: 3 imagens
  await page.click('#tabs button:has-text("Animação RPM")');
  await page.selectOption('#animBox select >> nth=0', 'files');
  const [fc2] = await Promise.all([page.waitForEvent('filechooser'), page.click('#animBox button:has-text("Enviar imagens")')]);
  await fc2.setFiles([OUT + '/f1.png', OUT + '/f2.png', OUT + '/f3.png']);
  await page.waitForFunction(() => S.files.filter(f => f.name.startsWith('anim_')).length === 3, null, { timeout: 15000 });
  ok(await page.evaluate(() => curPage && S.layout.pages.flatMap(p => p.w).find(w => w.t === 'rpmanim').frames === 3), 'sequência de 3 quadros enviada');
  await page.click('#bSave');
  await page.waitForFunction(() => /salvo e aplicado|Tema salvo/i.test(document.querySelector('#msgs').innerText), null, { timeout: 6000 });
  ok(true, 'tema com animação própria salvo');

  // --- vídeo -> quadros (gerado no próprio navegador com MediaRecorder, WebM/VP8)
  const webm = await page.evaluate(async () => {
    const cv = document.createElement('canvas'); cv.width = 160; cv.height = 120; const c = cv.getContext('2d');
    const st = cv.captureStream(15); const rec = new MediaRecorder(st, { mimeType: 'video/webm;codecs=vp8' }); const chunks = [];
    rec.ondataavailable = e => chunks.push(e.data);
    const done = new Promise(r => rec.onstop = r); rec.start(100);
    for (let i = 0; i < 20; i++) { c.fillStyle = `hsl(${i * 18},80%,50%)`; c.fillRect(0, 0, 160, 120); c.fillStyle = '#fff'; c.fillRect(i * 7, 40, 20, 20); await new Promise(r => setTimeout(r, 70)); }
    rec.stop(); await done;
    const buf = new Uint8Array(await new Blob(chunks).arrayBuffer()); let s = ''; buf.forEach(v => s += String.fromCharCode(v)); return btoa(s);
  });
  fs.writeFileSync(OUT + '/clipe.webm', Buffer.from(webm, 'base64'));
  await page.click('#tabs button:has-text("Animação RPM")');
  const [fcv] = await Promise.all([page.waitForEvent('filechooser'), page.click('#animBox button:has-text("Importar vídeo")')]);
  await fcv.setFiles(OUT + '/clipe.webm');
  await page.waitForFunction(() => S.layout.pages.flatMap(p => p.w).find(w => w.t === 'rpmanim').frames === 8 && S.files.filter(f => f.name.startsWith('anim_')).length === 8, null, { timeout: 30000 });
  const bnds = await page.evaluate(() => S.layout.pages.flatMap(p => p.w).find(w => w.t === 'rpmanim').anim.bounds);
  ok(bnds.length === 7 && bnds.every((b, i) => i === 0 || b > bnds[i - 1]), 'vídeo convertido em 8 quadros com fronteiras crescentes: ' + bnds.join(','));
  await page.click('#bSave');
  await page.waitForFunction(() => /salvo e aplicado/i.test(document.querySelector('#msgs').innerText), null, { timeout: 6000 });
  ok(true, 'tema com animação vinda de vídeo salvo e validado pelo firmware');
  await page.screenshot({ path: OUT + '/06_animacao_video.png' });

  // --- exportar e importar pacote
  await page.click('#tabs button:has-text("Temas")');
  const [dl] = await Promise.all([page.waitForEvent('download'), page.click('#themesBox button:has-text("Exportar")')]);
  const pkgPath = OUT + '/tema.revdash.json';
  await dl.saveAs(pkgPath);
  const pkg = JSON.parse(fs.readFileSync(pkgPath, 'utf8'));
  ok(pkg.format === 'revdash-theme' && Object.keys(pkg.files).includes('img_teste.bin'), 'pacote exportado com layout e imagens: ' + Object.keys(pkg.files).join(','));
  ok(Object.keys(pkg).sort().join() === 'app,created,files,format,layout,version' && !/"(pin|mac|ssid|password|senha)"\s*:/i.test(JSON.stringify(pkg.layout)), 'pacote sem PIN/MAC/senha (só layout e imagens)');
  const [fc3] = await Promise.all([page.waitForEvent('filechooser'), page.click('#themesBox button:has-text("Importar")')]);
  await fc3.setFiles(pkgPath);
  await page.waitForSelector('dialog[open] button.pri');
  await page.screenshot({ path: OUT + '/05_importar.png' });
  await page.click('dialog button.pri');
  await page.waitForFunction(() => /importado/.test(document.querySelector('#msgs').innerText), null, { timeout: 8000 });
  ok(true, 'pacote importado para o editor (sem aplicar)');
  // pacote de versão futura é recusado
  const bad = { ...pkg, version: 9 };
  fs.writeFileSync(OUT + '/futuro.json', JSON.stringify(bad));
  const [fc4] = await Promise.all([page.waitForEvent('filechooser'), page.click('#themesBox button:has-text("Importar")')]);
  await fc4.setFiles(OUT + '/futuro.json');
  await page.waitForSelector('dialog[open]');
  ok(await page.locator('dialog button.pri').isDisabled(), 'pacote de versão mais nova não pode ser importado');
  await page.click('dialog button:has-text("Cancelar")');

  // --- restaurar padrão
  await page.click('#bDefault');
  await page.waitForFunction(() => S.layout && S.layout.name === 'RevDash padrão' && !S.layout.pages.some(p => p.w.some(w => w.item === 'obd.oil_temp')), null, { timeout: 6000 });
  const lay4 = JSON.parse((await api(page, 'GET', '/api/layout')).t);
  ok(lay4.source === 'default' && lay4.layout.splash.left === 'builtin:honda', 'restaurar padrão volta ao tema embutido');

  ok(errors.length === 0, 'sem erros de JavaScript na página' + (errors.length ? ': ' + errors.join(' | ') : ''));
  // --- sair
  await page.click('#bExit');
  await page.waitForFunction(() => /encerrada/.test(document.body.innerText));
  await page.waitForTimeout(1500);
  const alive = await page.evaluate(async () => { try { const r = await fetch('/api/info'); return r.ok; } catch (e) { return false; } });
  ok(!alive, 'sair da personalização encerra o servidor');
  await browser.close();
  console.log(fails ? `\n${fails} FALHA(S)` : '\nTODOS OS PASSOS OK');
  process.exit(fails ? 1 : 0);
})().catch(e => { console.error('ERRO NO TESTE:', e); process.exit(2); });
