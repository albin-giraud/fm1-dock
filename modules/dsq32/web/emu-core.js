/* The DSQ-32 module (compiled to WebAssembly with a fake fm1-dock host, test/fakehost.c) driven
   from JS. Same driver as the DRONEBOX page: an AudioWorklet module, or a classic script for the
   ScriptProcessor fallback. */
function EmuCore(instance) {
  const e = instance.exports;
  let frames = 0, master = 0.8, storeN = 0, lastStore = null;
  const SR = 44100;
  const u8 = (p, n) => new Uint8Array(e.memory.buffer, p, n);
  const tick = () => e.fh_tick(Math.floor(frames * 1000 / SR));
  function boot(store) {
    if (store && store.length) {
      u8(e.fh_store(), 256).set(store.subarray(0, Math.min(256, store.length)));
      new Uint32Array(e.memory.buffer, e.fh_store_n(), 1)[0] = store.length;
    }
    tick();
    const r = e.fh_init();
    e.fh_draw(1);
    storeN = new Uint32Array(e.memory.buffer, e.fh_store_n(), 1)[0];
    if (storeN) lastStore = new Uint8Array(u8(e.fh_store(), storeN));
    return r;
  }
  function ui(ev, arg) { tick(); e.fh_ui(ev >>> 0, arg | 0); }
  function process(L, R, n) {
    let o = 0;
    while (o < n) {
      const k = Math.min(256, n - o);
      tick();
      e.fh_render(k);
      const a = new Int32Array(e.memory.buffer, e.fh_audio(), 2 * k), g = master / 32768;
      for (let i = 0; i < k; i++) { L[o + i] = a[2 * i] * g; if (R) R[o + i] = a[2 * i + 1] * g; }
      frames += k; o += k;
    }
  }
  function frame() {
    tick();
    e.fh_draw(0);
    const fb = new Uint16Array(new Uint16Array(e.memory.buffer, e.fh_fb(), 240 * 240));
    const leds = new Uint8Array(u8(e.fh_leds(), 64));
    const n = new Uint32Array(e.memory.buffer, e.fh_store_n(), 1)[0];
    const cur = u8(e.fh_store(), Math.max(1, n));
    let store = null;
    if (n && (n !== storeN || !lastStore || cur.some((v, i) => v !== lastStore[i]))) {
      store = new Uint8Array(cur);
      lastStore = new Uint8Array(cur);
    }
    storeN = n;
    return { fb, leds, store };
  }
  return { boot, ui, process, frame, setMaster: v => { master = v; }, get frames() { return frames; } };
}

if (typeof registerProcessor === 'function') {
  class EmuProc extends AudioWorkletProcessor {
    constructor() {
      super();
      this.core = null; this.next = 0;
      this.port.onmessage = ev => {
        const m = ev.data;
        if (m.type === 'init') {
          try {
            const inst = new WebAssembly.Instance(m.module, {});
            this.core = EmuCore(inst);
            const r = this.core.boot(m.store);
            this.port.postMessage({ type: 'booted', r });
            this.send();
          } catch (err) { this.port.postMessage({ type: 'error', msg: String(err) }); }
        } else if (this.core) {
          if (m.type === 'ui') this.core.ui(m.ev, m.arg);
          else if (m.type === 'master') this.core.setMaster(m.v);
          else if (m.type === 'frame') this.send();
        }
      };
    }
    send() {
      const f = this.core.frame();
      this.port.postMessage({ type: 'frame', fb: f.fb, leds: f.leds, store: f.store }, [f.fb.buffer]);
    }
    process(inputs, outputs) {
      const o = outputs[0];
      if (!this.core) { return true; }
      this.core.process(o[0], o[1], o[0].length);
      if (this.core.frames >= this.next) { this.next = this.core.frames + 1323; this.send(); }   /* ~33 fps */
      return true;
    }
  }
  registerProcessor('dsq32-emu', EmuProc);
}
