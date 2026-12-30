// SPDX-License-Identifier: MPL-2.0
// The firmware and what stands around it, 128 frames at a time: next to the sound (worklet.js), or in the page where a browser has no such place
class Machine {
  constructor({ wasm, kept }, tell) { this.q = []; this.n = 0; this.li = ''; this.tell = tell; const x = this.x = new WebAssembly.Instance(new WebAssembly.Module(wasm)).exports; for (const [k, b] of Object.entries(kept)) { this.u8().set(b, x.web_io()); x.web_put(+k, b.length); } x.web_boot(); }
  u8() { return new Uint8Array(this.x.memory.buffer); }
  run(L, R) {
    const x = this.x; let hold = 0; while (this.q.length && !hold) { const [f, a, b] = this.q.shift(); x[f](a, b); hold = f === 'web_keys' || f === 'web_buttons'; }      // one press a step: a quick tap is never missed
    x.web_render(); L.set(new Float32Array(x.memory.buffer, x.web_left(), 128)); R.set(new Float32Array(x.memory.buffer, x.web_right(), 128));
    if (++this.n % 12 === 0) { const m = x.web_dirty(); if (m) { const p = []; for (let i = 0; i < 6; i++) if (m >> i & 1) p.push([i, new Uint16Array(x.memory.buffer, x.web_screen() + i * 19200, 9600).slice()]); this.tell({ p }); }
      const l = [...new Uint32Array(x.memory.buffer, x.web_lights(), 4)], s = l.join(); if (s !== this.li) { this.li = s; this.tell({ l }); } }
    const o = x.web_new(); if (o >= 0) { const n = x.web_get(o); this.tell({ o, b: this.u8().slice(x.web_io(), x.web_io() + n) }); }
  }
}
