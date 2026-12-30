// SPDX-License-Identifier: MPL-2.0
// node try.mjs: what the page's build costs, world by world, and that nothing is ever not a number
import fs from 'node:fs'; const x = (await WebAssembly.instantiate(fs.readFileSync(new URL('mystic-wolf.wasm', import.meta.url)))).instance.exports; x.web_boot(); let bad = 0;
const run = ms => { let w = 0, s = 0, n = 0, p = 0, late = 0; for (let i = Math.ceil(ms * 44.1 / 128); i--;) { const t = performance.now(); x.web_render(); const e = performance.now() - t; w = Math.max(w, e); s += e; n++; if (e > 2.9) late++; for (const v of new Float32Array(x.memory.buffer, x.web_left(), 128)) { if (!(Math.abs(v) <= 1)) bad++; p = Math.max(p, Math.abs(v)); } } return [s / n / 2.9025 * 100, w, p, late]; };
run(1000); x.web_keys(1); run(60); x.web_keys(0); x.web_buttons(1 << 10); run(60); x.web_buttons(0); run(3000);
for (let p = 0; p < 24; p++) { x.web_keys(0b10010100101); const [c, w, k, l] = run(3000); x.web_keys(0); run(200); console.log(`world ${p + 1}: ${c.toFixed(1)}% of the time there is, slowest step ${w.toFixed(2)} of 2.90 ms, ${l} late, peak ${k.toFixed(2)}`); x.web_enc(2, 1); }
console.log(bad ? 'FAIL ' + bad : '  ok all samples in range'); process.exit(bad ? 1 : 0);
