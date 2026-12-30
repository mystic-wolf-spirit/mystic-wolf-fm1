class MysticWolf extends AudioWorkletProcessor {
  constructor(o) { super(); const tell = m => this.port.postMessage(m); try { this.m = new Machine(o.processorOptions, tell); } catch (e) { tell({ err: String(e && e.message || e) }); } this.port.onmessage = e => this.m && this.m.q.push(e.data); }
  process(_, out) { const [L, R] = out[0]; if (this.m) this.m.run(L, R || L); return true; }
}
registerProcessor('mystic-wolf-fm1', MysticWolf);
