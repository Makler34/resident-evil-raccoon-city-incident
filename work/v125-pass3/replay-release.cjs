// Проверка опубликованной модели 1.24, без DOM и пользовательских сохранений.
const { readFileSync } = require('node:fs');
const { join } = require('node:path');
const { createHash } = require('node:crypto');
const vm = require('node:vm');
const root = join(__dirname, '..');
const html = readFileSync(join(__dirname, 'Raccoon-City-1.25.html'), 'utf8');
if (createHash('sha256').update(html).digest('hex') !== '72a936033cf72f18688fb480fd505590e90ecae8d72202c8a6866542334727f2') {
  throw Error('Нужен исходный атлас 1.24. Проверьте MANIFEST.json.');
}
const source = html.split('<script>')[1].split('\nwireHealth17();')[0];
const element = {
  addEventListener() {}, querySelectorAll: () => [], querySelector: () => element,
  classList: { add() {}, remove() {}, toggle() {} }, style: {}, dataset: {}
};
const context = vm.createContext({
  window: element, document: { ...element, getElementById: () => element, createElement: () => element, body: element },
  localStorage: { getItem: () => null, setItem() {} }, console, structuredClone, atob, performance, URL, URLSearchParams
});
vm.runInContext(source, context, {filename: 'atlas-1.24.js', displayErrors: false});
const run = code => vm.runInContext(code, context);
function simulate(full) {
  const cases = {};
  let count = 0;
  const differences = [];
  for (const branch of [0, 1]) {
    for (const canister of full ? [false, true] : [false]) {
      for (const pack of full ? ['', ...sets[branch].slice(0, 3)] : ['']) {
        S = defaults();
        S.b = branch;
        line().canister = canister;
        const trace = packTrace117(branch, pack, packLoops117);
        for (let mask = 0; mask < (full ? 32 : 1); mask++) {
          const path = packPath117(trace, mask, 2);
          for (const mode of keys123) {
            for (const relay of ['line', 'keep']) {
              const tests = chaseCompare124(path, mode, relay === 'keep', {}, false);
              for (const [response, result] of Object.entries(tests)) {
                const name = [mode, relay, response].join(' ');
                const row = cases[name] ??= {n:0, finish:0, quota:0, short:0, ammo:0, slots:0, health:0};
                const status = chaseStatus124(result);
                if (status === 'ok' || status === 'short') row.finish++;
                if (status === 'ok') row.quota++;
                else if (['ammo', 'slots', 'health', 'short'].includes(status)) row[status]++;
                else throw Error('Неожиданный статус ' + status);
                row.n++;
                count++;
              }
            }
          }
        }
        if (full) console.error('RE2 pair', branch + 1, 'canister', canister, 'pack', pack || '-', 'completed', count);
      }
    }
  }
  if (full) {
    for (const [name, expected] of Object.entries(audits124.runs)) {
      for (const [field, actual] of Object.entries(cases[name])) {
        if (actual !== expected[field]) differences.push({name, field, actual, expected:expected[field]});
      }
    }
  }
  if (Object.keys(cases).length !== 24 || count !== (full ? 12288 : 48)) throw Error('Неполная матрица');
  return {count, cases, differences};
}

const full = process.argv.includes('--full');
const result = run('(' + simulate.toString() + ')(' + full + ')');
console.log(JSON.stringify({version:'1.24', full, ...result}, null, 2));
if (result.differences.length) process.exitCode = 1;
