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

  // --- inicialização: é uma página editável (imagem, texto, rotação, GIF) como as demais
  await page.click('#tabs button:has-text("Inicialização")');
  ok((await page.locator('#screen .w').count()) === 2, 'inicialização lista as 2 imagens padrão como instrumentos editáveis');
  ok((await page.locator('#palette button:has-text("Texto")').count()) === 1 && (await page.locator('#palette button:has-text("Valor")').count()) === 0,
     'a paleta da inicialização oferece só imagem, texto e animação');
  await page.click('#palette button:has-text("Texto")');
  await page.fill('#props textarea', 'RevDash');
  ok((await page.locator('#screen .w').count()) === 3, 'texto adicionado à inicialização');
  // rotação junto de x, y, w, h
  await page.fill('#props input[title^="Rotação"]', '180');
  await page.press('#props input[title^="Rotação"]', 'Tab');
  ok(await page.evaluate(() => S.layout.splash.w[2].rot === 180) && /rotate\(180deg\)/.test(await page.locator('#screen .w').last().evaluate(e => e.style.transform)), 'rotação de 180° aplicada e mostrada na prévia');
  await page.fill('#props input[title^="Rotação"]', '90');
  await page.press('#props input[title^="Rotação"]', 'Tab');
  ok(await page.evaluate(() => S.layout.splash.w[2].rot === 180) && /sair da tela/.test(await page.locator('#msgs').innerText()), 'rotação que tiraria o instrumento da tela é recusada com explicação');
  // imagem do usuário (PNG -> .bin no navegador) no lugar da primeira imagem
  await page.locator('#screen .w').first().click();
  const [fc] = await Promise.all([page.waitForEvent('filechooser'), page.click('#props button:has-text("Enviar imagem")')]);
  await fc.setFiles(OUT + '/teste.png');
  await page.waitForFunction(() => S.files.some(f => f.name.startsWith('img_teste')), null, { timeout: 8000 });
  const files = JSON.parse((await api(page, 'GET', '/api/files')).t);
  ok(files.files.some(f => f.name === 'img_teste.bin' && f.size > 1000), 'imagem convertida no navegador e armazenada: ' + JSON.stringify(files.files.map(f => f.name + ':' + f.size)));
  // GIF animado -> quadros .bin
  await page.click('#palette button:has-text("Animação GIF")');
  const [fcg] = await Promise.all([page.waitForEvent('filechooser'), page.click('#props button:has-text("Importar GIF")')]);
  await fcg.setFiles(OUT + '/balanco.gif');
  await page.waitForSelector('dialog[open] button.pri');
  ok(/30 quadros/.test(await page.locator('dialog').innerText()), 'diálogo de importação mostra a fonte: 30 quadros do GIF');
  await page.locator('dialog input[type=number]').first().fill('10');
  await page.locator('dialog input[type=number]').first().press('Tab');
  ok(/10 quadros/.test(await page.locator('dialog .note').last().innerText()), 'estimativa atualizada: 10 quadros');
  await page.click('dialog button.pri');
  await page.waitForFunction(() => S.layout.splash.w.some(w => w.t === 'seq' && w.frames === 10), null, { timeout: 30000 });
  const seq = await page.evaluate(() => S.layout.splash.w.find(w => w.t === 'seq'));
  ok(seq.anim.name === 'balanco' && seq.anim.fps === 10 && seq.w > 8 && seq.h > 8, 'animação GIF virou 10 quadros a 10 q/s: ' + JSON.stringify(seq.anim));
  ok((await api(page, 'GET', '/api/files')).t.includes('balanco_09.bin'), 'quadros balanco_00..09.bin gravados no RevDash');
  await page.waitForFunction(() => document.querySelector('#screen .w canvas'), null, { timeout: 5000 });
  ok(true, 'a prévia da inicialização toca a animação');
  await page.screenshot({ path: OUT + '/04_inicializacao.png' });
  await page.click('#bSave');
  await page.waitForFunction(() => /salvo e aplicado/i.test(document.querySelector('#msgs').innerText), null, { timeout: 8000 });
  const lay3 = JSON.parse((await api(page, 'GET', '/api/layout')).t);
  ok(lay3.layout.splash.w.some(w => w.t === 'text' && w.rot === 180) && lay3.layout.splash.w.some(w => w.t === 'seq' && w.anim.n === 10) && lay3.layout.splash.w.some(w => w.src === 'file:img_teste.bin'),
     'o firmware aceitou e gravou a inicialização com imagem própria, texto girado e animação');

  // --- aba Animação RPM: sequência com 3 imagens
  await page.click('#tabs button:has-text("Animação RPM")');
  await page.selectOption('#animBox select >> nth=0', 'files');
  const [fc2] = await Promise.all([page.waitForEvent('filechooser'), page.click('#animBox button:has-text("Importar")')]);
  await fc2.setFiles([OUT + '/f1.png', OUT + '/f2.png', OUT + '/f3.png']);
  await page.waitForSelector('dialog[open] button.pri');
  await page.click('dialog button.pri');
  await page.waitForFunction(() => S.layout.pages.flatMap(p => p.w).find(w => w.t === 'rpmanim').frames === 3 && S.files.filter(f => /^anim_0[0-2]\.bin$/.test(f.name)).length === 3, null, { timeout: 15000 });
  ok(true, 'sequência de 3 quadros enviada');
  ok(/Faixas válidas/.test(await page.locator('#animBox').innerText()), 'faixas de RPM geradas e válidas');
  ok(await page.evaluate(() => { const w = S.layout.pages.flatMap(p => p.w).find(w => w.t === 'rpmanim'); return animFrameAt(w, 0) === 0 && animFrameAt(w, 9000) === 2; }), 'o teste de RPM escolhe o quadro certo (baixo = 1º, alto = último)');
  await page.screenshot({ path: OUT + '/07_animacao_rpm.png' });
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
  const [fcv] = await Promise.all([page.waitForEvent('filechooser'), page.click('#animBox button:has-text("Importar")')]);
  await fcv.setFiles(OUT + '/clipe.webm');
  await page.waitForSelector('dialog[open] button.pri', { timeout: 15000 }).catch(async e => { console.log('MENSAGENS:', await page.locator('#msgs').innerText()); throw e; });
  await page.click('dialog button.pri');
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
  ok(pkg.format === 'revdash-theme' && Object.keys(pkg.files).includes('img_teste.bin') && Object.keys(pkg.files).includes('balanco_09.bin'), 'pacote exportado com layout, imagens e quadros da animação: ' + Object.keys(pkg.files).join(','));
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

  // --- navegador SEM ImageDecoder (Safari/Firefox): o GIF é lido pelo decodificador próprio; arquivo inválido mostra o motivo
  fs.writeFileSync(OUT + '/falso.mp4', 'isto nao e um video');
  const pg2 = await ctx.newPage();
  await pg2.addInitScript(() => { delete window.ImageDecoder; });
  await pg2.goto(BASE);
  await pg2.waitForSelector('#pages .pg');
  ok(await pg2.evaluate(() => typeof ImageDecoder === 'undefined'), 'segunda página simula navegador sem ImageDecoder');
  await pg2.click('#tabs button:has-text("Inicialização")');
  await pg2.click('#palette button:has-text("Animação GIF")');
  const [fcn] = await Promise.all([pg2.waitForEvent('filechooser'), pg2.click('#props button:has-text("Importar GIF")')]);
  await fcn.setFiles(OUT + '/balanco.gif');
  await pg2.waitForSelector('dialog[open] button.pri');
  ok(/30 quadros/.test(await pg2.locator('dialog').innerText()), 'GIF lido sem ImageDecoder (decodificador próprio): 30 quadros');
  await pg2.click('dialog button.pri');
  await pg2.waitForFunction(() => S.layout.splash.w.filter(w => w.t === 'seq' && w.frames > 0).length >= 1 && S.layout.splash.w.some(w => w.t === 'seq' && w.frames > 0 && w.anim.name !== 'balanco'), null, { timeout: 30000 });
  ok(true, 'GIF convertido e enviado sem ImageDecoder');
  // WebP animado sem ImageDecoder (decodificador próprio)
  const [fcw] = await Promise.all([pg2.waitForEvent('filechooser'), pg2.click('#props button:has-text("Importar GIF")')]);
  await fcw.setFiles(OUT + '/balanco.webp');
  await pg2.waitForSelector('dialog[open] button.pri');
  ok(/WebP animado: 20 quadros/.test(await pg2.locator('dialog').innerText()), 'WebP animado lido sem ImageDecoder (decodificador próprio): 20 quadros');
  await pg2.click('dialog button:has-text("Cancelar")');
  const [fcb] = await Promise.all([pg2.waitForEvent('filechooser'), pg2.click('#props button:has-text("Importar GIF")')]);
  await fcb.setFiles(OUT + '/falso.mp4');
  await pg2.waitForFunction(() => document.querySelector('dialog').open && /não foi possível/i.test(document.querySelector('dialog').innerText), null, { timeout: 25000 });
  const errTxt = await pg2.locator('dialog').innerText();
  ok(/codec|formato/i.test(errTxt) && /ffmpeg/.test(errTxt), 'arquivo que o navegador não abre: erro explica o motivo e mostra como converter');
  await pg2.close();

  // --- restaurar padrão
  await page.click('#bDefault');
  await page.waitForFunction(() => S.layout && S.layout.name === 'RevDash padrão' && !S.layout.pages.some(p => p.w.some(w => w.item === 'obd.oil_temp')), null, { timeout: 6000 });
  const lay4 = JSON.parse((await api(page, 'GET', '/api/layout')).t);
  ok(lay4.source === 'default' && lay4.layout.splash.w.length === 2 && lay4.layout.splash.w[0].src === 'builtin:honda', 'restaurar padrão volta ao tema embutido');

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
