// Pulls the data blocks out of the web build into one JSON file, so the Python
// converter doesn't have to parse JavaScript. Usage: node extract_game_data.js <web_build_dir> <out.json>
const fs = require('fs'), path = require('path'), vm = require('vm');
const src = process.argv[2], out = process.argv[3];
const run = (code) => { const ctx = { window: {} }; vm.runInNewContext(code, ctx); return ctx.window; };
const result = { scenes: {}, encounters: {}, codex: {} };
for (const f of fs.readdirSync(src).filter(f => f.endsWith('.html')).sort()) {
  const html = fs.readFileSync(path.join(src, f), 'utf8');
  const id = f.replace(/\.html$/, '');
  let m = html.match(/window\.FC_CONFIG\s*=\s*(\{[\s\S]*?\n\};?)\s*<\/script>/);
  if (m) { try { result.scenes[id] = run('window.FC_CONFIG=' + m[1].replace(/;\s*$/, '')).FC_CONFIG; } catch (e) { console.error('scene parse fail', f, e.message); } }
  m = html.match(/window\.ENCOUNTER\s*=\s*(\{[\s\S]*?\n\};?)/);
  if (m) { try { result.encounters[id] = run('window.ENCOUNTER=' + m[1].replace(/;\s*$/, '')).ENCOUNTER; } catch (e) { console.error('encounter parse fail', f, e.message); } }
}
const eng = fs.readFileSync(path.join(src, 'js', 'engine.js'), 'utf8');
const cm = eng.match(/const CHARACTER_DB\s*=\s*(\{[\s\S]*?\n\};)/);
if (cm) result.codex = run('window.X=' + cm[1].replace(/;\s*$/, '')).X;
fs.writeFileSync(out, JSON.stringify(result));
console.log(`scenes=${Object.keys(result.scenes).length} encounters=${Object.keys(result.encounters).length} codex=${Object.keys(result.codex).length}`);
