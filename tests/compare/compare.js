// Checks core/ against KurzFiler: both run the same script, and each result must be the same.
// node compare.js <KurzFiler folder> <compare tool> [seed] [rounds]
'use strict';
const fs = require('fs'), os = require('os'), path = require('path'), { execFileSync } = require('child_process');
const [, , KF, TOOL, SEED = '1', ROUNDS = '60'] = process.argv, app = n => require(path.join(path.resolve(KF), 'app', n));
const K = app('krz-core.js'), O = app('k2-objects.js'), P = app('k2-program.js'), M = app('k2-keymap.js'), U = app('k2-setup.js'), S = app('k2-sample.js'), X = app('k2-sysex.js');
const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'k2vast-')); let seed = +SEED;
const rnd = n => { seed = (Math.imul(seed, 1103515245) + 12345) >>> 0; return Math.floor((seed >>> 8) / 16777216 * n); }, pick = a => a[rnd(a.length)], between = (a, b) => a + rnd(b - a + 1);
const hex = b => { let h = 2166136261; for (const x of b) h = Math.imul(h ^ x, 16777619) >>> 0; return b.length + ':' + h.toString(16).padStart(8, '0'); };

const fields = [];
{
  const { common, effect, effectMods } = P.PROGRAM_FIELDS, L = P.LAYER_FIELDS, head = [];
  head.push(...common, ...effect, ...effectMods.flat()); for (const m of P.modulators(true)) head.push(...m.fields); fields.push(...head); fields.global = head.length;
  for (const g of ['range', 'playing', 'enable', 'pedals', 'vtrig', 'keymap', 'pitch', 'crossfade']) fields.push(...L[g]);
  fields.push(P.ALGORITHM, P.ENV_MODE); for (const g of P.ENVCTL_FIELDS) fields.push(...g.fields);
  for (const t of [33, 34, 35]) { const e = P.envelopeFields(t); for (const p of e.points) { if (p.level) fields.push(p.level); fields.push(p.time); } fields.push(e.loop, e.count); }
  for (const m of P.modulators(false)) fields.push(...m.fields); fields.own = fields.length;
  for (const p of ['AMP', 'FRQ', 'AMT', 'DRV', 'EVN', 'ODD', 'DEP', 'WRP', 'PWM', 'RES', 'WID', 'PCH', 'LF', 'POS', 'XFD', 'SEP']) for (let b = 1; b <= 4; b++) fields.push(...P.inputFields(b, p));
  fields.push(...P.outputFields(3), ...P.outputFields(4));
}
const uf = ['program', 'channel', 'mode', 'programChange', 'pitchBend', 'low', 'high', 'transpose', 'volume', 'press', 'modWheel', 'pedal', 'slider', 'switch1', 'switch2', 'effect', 'mix'];

// ---------------------------------------------------------------- files with random objects
function randomFile(n) {
  const list = [], ids = { s: [], k: [], p: [] };
  for (let i = between(1, 4); i; i--) {
    const stereo = rnd(2), len = between(2, 3000), ch = Array.from({ length: stereo ? 2 : 1 }, () => { const a = new Int16Array(len), f = Math.random() / 20; let v = 0; for (let j = 0; j < len; j++) { v = Math.max(-32768, Math.min(32767, v + between(-900, 900))); a[j] = v; } return a; });
    const a = between(0, len - 1), s = K.buildSample ? null : null; const o = make(ch, rnd(2) ? 44100 : between(4000, 50000), { rootKey: between(20, 110), loop: rnd(2) ? { start: a, end: between(a, len - 1) } : undefined });
    if (rnd(3) === 0) { const e = o.headers.slice(0, stereo ? 2 : 1).map(h => h.clone()); o.headers.push(...e); }
    if (rnd(4) === 0) o.headers.forEach(h => { h.flags |= 0x80; }); o.hash = K.makeHash(200 + list.length * 3, K.T_SAMPLE); o.name = 'Smp ' + i + 'x'.repeat(rnd(14)); list.push(o); ids.s.push(o.id);
  }
  for (let i = between(1, 3); i; i--) {
    const k = new K.KKeymap(K.makeHash(200 + list.length, K.T_KEYMAP), 'Key ' + 'y'.repeat(rnd(8)) + i); k.method = pick([0, 1, 3, 7, 8, 9, 11, 15, 16, 19, 23, 0x1b, 0x1f]); k.sampleId = pick(ids.s); k.entriesPerVel = pick([127, 127, 63, 12]); k.centsPerEntry = pick([100, 100, 200, 50]); k.basePitch = pick([0, 0, 300]);
    const maps = between(1, 4); k.maps = Array.from({ length: K2size(k.method) ? maps : 1 }, () => Array.from({ length: k.entriesPerVel + 1 }, () => ({ tuning: k.method & 16 ? between(-5000, 5000) : between(-128, 127), vol: between(-20, 20), sid: rnd(9) ? pick(ids.s) : pick([0, 168]), ss: between(0, 3) }))); k.velo = Array.from({ length: 8 }, (_, j) => Math.min(k.maps.length - 1, Math.floor(j * k.maps.length / 8))); k.entrySizeField = K2size(k.method); list.push(k); ids.k.push(k.id);
  }
  for (let i = between(1, 3); i; i--) {
    let p = P.newProgram(200 + list.length, 'Prg ' + 'z'.repeat(rnd(20))); for (let j = rnd(3); j; j--) p = P.addLayer(p);
    for (let j = 0; j < 12; j++) { const f = pick(fields.slice(fields.global)); p = P.set(p, rnd(p.numLayers()), f, between(f.min, f.max)); }
    p = P.set(p, 0, P.LAYER_FIELDS.keymap[0], pick(ids.k)); if (!rnd(5)) { p = p.withSegs(p.segs.map(s => s.tag === 8 ? { tag: 8, data: Object.assign(s.data.slice(), { 0: 4 }) } : s).concat({ tag: 104, data: new Uint8Array(7).fill(3) })); } list.push(p); ids.p.push(p.id);
  }
  let u = U.newSetup(200, 'Set', ids.p); if (rnd(2)) u = U.set(u, 1, 'mode', 1); list.push(u);
  list.push(new K.KDefault((K.T_EFFECT << 8) + between(48, 110), 'Fx', Uint8Array.from({ length: between(1, 40) }, () => rnd(256))), new K.KDefault((112 << 8) + between(16, 90), 'Song', new Uint8Array(9).fill(7)), new K.KDefault((111 << 8) + 20, 'QA', new Uint8Array(10)));
  const f = path.join(dir, n + '.krz'), data = K.writeKRZ(new Map(list.map(o => [o.hash, o])), 'raw'); if (!rnd(6)) data.fill(0, data.length); fs.writeFileSync(f, rnd(6) ? data : data.slice(0, data.length - between(1, 400))); return [f, list];
}
const K2size = m => (m & 16 ? 2 : m & 8 ? 1 : 0) + (m & 4 ? 1 : 0) + (m & 2 ? 2 : 0) + (m & 1);
/** a sample through a WAV file, because buildSample is not public */
function make(ch, rate, info) { return K.parseWAV(wav(ch, rate, 16, 1, info), 'x'); }
function wav(ch, rate, bits, tag, info = {}) {
  const n = ch[0].length, bps = bits / 8, b = Buffer.alloc(44 + n * ch.length * bps + 8 + 60); b.write('RIFF', 0); b.writeUInt32LE(b.length - 8, 4); b.write('WAVEfmt ', 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(tag, 20); b.writeUInt16LE(ch.length, 22); b.writeUInt32LE(rate, 24); b.writeUInt32LE(rate * bps * ch.length, 28); b.writeUInt16LE(bps * ch.length, 32); b.writeUInt16LE(bits, 34); b.write('data', 36); b.writeUInt32LE(n * bps * ch.length, 40);
  let p = 44; for (let i = 0; i < n; i++) for (const c of ch) { if (tag === 3) bps === 4 ? b.writeFloatLE(c[i] / 30000, p) : b.writeDoubleLE(c[i] / 30000, p); else if (bps === 1) b[p] = (c[i] >> 8) + 128; else if (bps === 2) b.writeInt16LE(c[i], p); else if (bps === 3) b.writeIntLE(c[i] * 256 + 17, p, 3); else b.writeInt32LE(c[i] * 65536 + 99, p); p += bps; }
  b.write('smpl', p); b.writeUInt32LE(60, p + 4); b.writeUInt32LE(info.rootKey ?? 60, p + 20); if (info.loop) { b.writeUInt32LE(1, p + 36); b.writeUInt32LE(info.loop.start, p + 52); b.writeUInt32LE(info.loop.end, p + 56); } return new Uint8Array(b);
}
function aiff(ch, comp) {
  const n = ch[0].length, comm = comp ? 24 : 18, bps = comp === 'fl32' ? 4 : 2, parts = [], chunk = (id, d) => { const h = Buffer.alloc(8); h.write(id); h.writeUInt32BE(d.length, 4); parts.push(h, d); if (d.length & 1) parts.push(Buffer.alloc(1)); };
  const c = Buffer.alloc(comm); c.writeUInt16BE(ch.length, 0); c.writeUInt32BE(n, 2); c.writeUInt16BE(bps * 8, 6); c.writeUInt16BE(16383 + 15, 8); c.writeUInt32BE(44100 * 65536, 10); if (comp) c.write(comp, 18); chunk('COMM', c);
  const m = Buffer.alloc(2 + 2 * 10); m.writeUInt16BE(2, 0); m.writeUInt16BE(1, 2); m.writeUInt32BE(5, 4); m[8] = 2; m.writeUInt16BE(2, 12); m.writeUInt32BE(n - 3, 14); m[18] = 2; chunk('MARK', m);
  const i = Buffer.alloc(20); i[0] = 64; i.writeUInt16BE(1, 8); i.writeUInt16BE(1, 10); i.writeUInt16BE(2, 12); chunk('INST', i);
  const d = Buffer.alloc(8 + n * ch.length * bps); let p = 8; for (let j = 0; j < n; j++) for (const x of ch) { if (bps === 4) d.writeFloatBE(x[j] / 32000, p); else if (comp === 'sowt') d.writeInt16LE(x[j], p); else d.writeInt16BE(x[j], p); p += bps; } chunk('SSND', d);
  const body = Buffer.concat(parts), h = Buffer.alloc(12); h.write('FORM'); h.writeUInt32BE(body.length + 4, 4); h.write(comp ? 'AIFC' : 'AIFF', 8); return Buffer.concat([h, body]);
}

// ---------------------------------------------------------------- the script, and KurzFiler's results
const script = [], want = [];
let p, one, k, u, s, objects;
const run = (line, fn) => { let r; try { r = fn(); } catch (e) { r = 'error'; } script.push(line); want.push(r === undefined ? '' : String(r)); return r !== 'error'; };
const describe = l => [...l.values()].sort((a, b) => a.hash - b.hash).map(o => o.hash + '=' + o.id + '=' + o.name + '=' + o.description() + '=' + hex(o.body()) + '<' + o.dependants().map(d => d + ',').join('') + '> ').join('');
const show = (f, v) => { const t = P.text(f, v), b = P.parse(f, t); return t + '>' + (b === null ? 'null' : b); };

run('count', () => fields.length);
fields.forEach((f, i) => run('field ' + i, () => { let o = [f.id, f.label, f.tag, f.byte, f.min, f.max].join('|'); for (let v = f.min - 2; v <= f.max + 2; v++) { if (f.kind !== 'num' && v < 0 && f.min >= 0) continue; o += '|' + show(f, v); } return o; }));
const TEXTS = ['1', '-3', '0.5', '1,25 k', '3k', '250 ms', '2.5 key', 'C4', 'f#3', 'Bb2', 'C4 both', 'left 3', 'r7', 'c', '440', '1.2kHz', '99999', '-99999', '', 'x', '.5', '12dB'];
fields.forEach((f, i) => { for (let j = 0; j < 4; j++) { const t = pick(TEXTS); run('parse ' + i + ' ' + t, () => { const b = P.parse(f, t); return b === null ? 'null' : b; }); } });
for (const t of ['C4', 'c-1', 'G9', 'G#9', 'Bb2', 'B', 'b3', '60', '128', '-1', 'H3', 'C#', 'E 4', '+5']) run('note ' + t, () => { try { const n = K.parseNote(t); return n + K.noteName(n); } catch (e) { return 'null'; } });
for (const t of ['Plain name', 'Señor Müller', 'Ça va', 'a — b']) run('clean ' + t, () => K.cleanName(t));

for (let r = 0; r < +ROUNDS; r++) {
  const [file] = randomFile('f' + r);
  if (!run('krz ' + file, () => {
    const f = K.parseKRZ(new Uint8Array(fs.readFileSync(file))); // not a Buffer: its slice() is not a copy
    objects = f.objects; let o = describe(objects) + f.warnings.length + ' ' + hex(K.writeKRZ(objects, 'raw')) + ' ' + hex(K.writeKRZ(objects, 'krz'));
    const two = new Map(objects); K.importObjects(two, objects); K.importObjects(two, objects, 'append'); o += ' ' + hex(K.writeKRZ(two, 'raw'));
    for (const h of [...objects.keys()].sort((a, b) => a - b)) o += ' ' + K.dependantsRecursive(objects, h).map(d => d + ',').join('') + K.users(objects, h).map(d => 'u' + d).join('');
    return o;
  })) continue;
  const all = [...objects.values()].sort((a, b) => a.hash - b.hash), of = t => all.filter(o => o instanceof t);
  for (const o of all) if (o.type < 40 || o.type === 113) { const at = rnd(100000); run('write ' + o.hash + ' ' + at, () => {
    const t = o.type < 64 ? o.type + 96 : o.type, b = o instanceof K.KProgram ? X.programBytes(o) : o instanceof K.KSample ? O.sampleBody(o, 0x2000000 + at) : o.body(), m = X.write(0, t, o.id, o.name, b), q = X.parse(m);
    return hex(m) + ' ' + (q.ok ? 1 : 0) + q.name + q.id + ' ' + q.type + ' ' + hex(q.data) + hex(X.dir(0, t, o.id)) + hex(X.readObject(0, t, o.id));
  }); }
  // programs
  if (r % 2) run('newprog', () => { p = P.newProgram(200, 'Test'); return hex(p.body()); });
  else { const o = pick(of(K.KProgram)); run('takeprog ' + o.hash, () => { p = o; return (P.whyNotEditable(o) || '').slice(0, 20); }); if (P.whyNotEditable(p)) p = null; }
  if (p) for (let j = 0; j < 60; j++) {
    const l = rnd(p.numLayers()), w = rnd(20);
    if (w < 11) { const g = rnd(4) === 0, i = g ? rnd(fields.global) : between(fields.global, fields.length - 1), f = fields[i], v = between(f.min - 3, f.max + 3), y = g ? -1 : l; run(`set ${y} ${i} ${v}`, () => { p = P.set(p, y, f, v); return P.get(p, y, f) + ' ' + P.limits(p, y, f).join(' ') + ' ' + hex(p.body()); }); }
    else if (w < 14) { const a = between(1, 31); run(`alg ${l} ${a}`, () => { p = P.setAlgorithm(p, l, a); return hex(p.body()) + P.blocks(p, l).map(b => ` ${b.block}/${b.width}/${b.code}/${P.functionName(b.code)}` + b.pages.map(g => ',' + g.block + g.page).join('')).join(''); }); }
    else if (w < 17) { const a = rnd(9), b = rnd(20); run(`fn ${l} ${a} ${b}`, () => { const bl = P.blocks(p, l), x = bl[a % bl.length]; p = P.setFunction(p, l, x.block, x.choices[b % x.choices.length]); return hex(p.body()); }); }
    else if (w === 17) run('add', () => { p = P.addLayer(p); return hex(p.body()); });
    else if (w === 18) pick([() => run('dup ' + l, () => { p = P.duplicateLayer(p, l); return hex(p.body()); }), () => run('del ' + l, () => { p = P.deleteLayer(p, l); return hex(p.body()); }), () => { const t = rnd(p.numLayers()); run(`mv ${l} ${t}`, () => { p = P.moveLayer(p, l, t); return hex(p.body()); }); }])();
    else { run('take ' + l, () => { one = P.takeLayer(p, l); return hex(one.body()); }); run('put', () => { p = P.putLayer(p, one); return hex(p.body()); }); }
    if (!rnd(5)) run('bytes', () => { const b = X.programBytes(p), g = X.fileSegments(b); return hex(b) + (g ? ' ' + hex(p.withSegs(g).body()) : ''); });
  }
  // keymaps
  const kk = (line, fn) => run(line, () => { const x = fn(); return (x === undefined ? '' : x) + ' ' + hex(k.body()); });
  if (r % 2) kk('newkm', () => { k = M.newKeymap(200, 'Km'); }); else { const o = pick(of(K.KKeymap)); run('takekm ' + o.hash, () => { k = o; return M.ranges(o).length; }); }
  for (let j = 0; j < 30; j++) {
    const g = rnd(M.ranges(k).length), lo = rnd(128), hi = between(lo, 127), w = rnd(11);
    if (w === 0) kk(`kassign ${g} ${lo} ${hi} 20 3`, () => { k = M.assign(k, g, lo, hi, 20, 3); }); else if (w === 1) { const v = between(-13000, 7000); kk(`ktune ${g} ${lo} ${hi} ${v}`, () => { k = M.shift(k, g, lo, hi, 'tuning', v); }); }
    else if (w === 2) { const v = between(-130, 130); kk(`kvol ${g} ${lo} ${hi} ${v}`, () => { k = M.shift(k, g, lo, hi, 'vol', v); }); } else if (w === 3) kk('krem 20', () => { k = M.removeSample(k, 20); });
    else if (w === 4) { const [id] = pick(M.romSamples), x = M.sample(new Map, id); kk(`kspread ${g} ${lo} ${hi} ${id}`, () => { k = M.spread(k, g, lo, hi, id, x.roots); return x.name + x.roots.map(q => q.name + q.root + ',').join(''); }); }
    else if (w === 5) kk(`korig ${g} ${lo} ${hi} 60`, () => { k = M.originalPitch(k, g, lo, hi, 60); }); else if (w === 6) { const a = between(-3, 130), b = between(-3, 130); kk(`kresize ${g} ${lo} ${a} ${b}`, () => { const z = M.zoneAt(M.ranges(k)[g].keys, lo); k = M.resize(k, g, z.lo, z.hi, a, b); }); }
    else if (w === 7) kk('kaddv ' + g, () => { k = M.addVelocity(k, g); }); else if (w === 8) kk('kdelv ' + g, () => { k = M.deleteVelocity(k, g); }); else if (w === 9) { const v = rnd(9); kk(`kcross ${g} ${v}`, () => { k = M.setCrossover(k, g, v); }); }
    else { const v = between(-12049, 6050); kk('kparts ' + v, () => (M.coarse(v) || 0) + ' ' + (M.fine(v) || 0)); }
  }
  // setups
  const ps = Array.from({ length: rnd(4) }, () => between(1, 999)), uu = (line, fn) => run(line, () => { const x = fn(); return (x === undefined ? '' : x) + ' ' + hex(u.body()); });
  run('newsetup ' + ps.join(' '), () => { u = U.newSetup(200, 'Setup', ps); return ''; });
  for (let j = 0; j < 30; j++) { const z = rnd(3), i = rnd(uf.length), f = U.FIELDS[uf[i]], v = between(f.min - 2, f.max + 2); uu(`uset ${z} ${i} ${v}`, () => {
    u = U.set(u, z, f.id, v); const g = U.get(u, z, f.id); let o = g + U.text(f.id, g) + ' ' + f.label; if (f.kind === 'number' || f.kind === 'note') { const q = U.parse(f.id, U.text(f.id, g)); o += q === null ? 'null' : q; }
    return o + U.conflicts(u).map(c => 'c' + c.join('')).join('') + ' ' + U.freeChannel(u, z) + u.description() + u.dependants().map(d => ',' + d).join(''); }); }
  // samples
  const o = pick(of(K.KSample)); if (o) { run('takesmp ' + o.hash, () => { s = o; return (S.whyNotEditable(o) || '').slice(0, 10); });
    if (!S.whyNotEditable(o)) for (let j = 0; j < 12; j++) { const g = rnd(o.soundIndexes().length), i = rnd(4), v0 = S.view(s, g), to = between(-5, v0.frames + 5), hx = () => hex(K.writeKRZ([s], 'raw'));
      if (rnd(6)) run(`smove ${g} ${i} ${to}`, () => { s = S.move(s, g, S.POINTS[i], to); const v = S.view(s, g), z = S.nextZero(v.channels[0], S.POINTS[i], Math.max(0, Math.min(v.frames - 1, to)), to & 1 ? 1 : -1); return [v.start, v.alt, v.loop, v.end, v.frames, S.snap(v.channels[0], S.POINTS[i], to), z === null ? 'null' : z].join(' ') + ' ' + hx(); });
      else { const on = rnd(2); run(`sloop ${g} ${on}`, () => { s = S.setLooped(s, g, !!on); return ' ' + hx(); }); } } }
  // audio
  const ch = Array.from({ length: between(1, 2) }, () => Int16Array.from({ length: 300 }, () => between(-32768, 32767))); const c = rnd(9), [bits, tag] = [[8, 1], [16, 1], [24, 1], [32, 1], [32, 3], [64, 3]][c] || [];
  const af = path.join(dir, r + '.audio'); fs.writeFileSync(af, c < 6 ? wav(ch, pick([44100, 44101, 48000, 22050, 8000]), bits, tag, { rootKey: rnd(128), loop: rnd(2) ? { start: 10, end: pick([200, 999]) } : null }) : aiff(ch, [null, 'sowt', 'fl32'][c - 6]));
  run('audio ' + af, () => { const x = K.parseAudio(new Uint8Array(fs.readFileSync(af)), 'Some Name.wav'); return x.name + ' ' + hex(x.body()) + ' ' + x.description() + x.headers.map(h => ' ' + hex(h.data)).join('') + K.exportWAVs([x], '').map(w => ' ' + w.name + ' ' + hex(w.data)).join(''); });
}
const file = path.join(dir, 'script.txt'); fs.writeFileSync(file, script.join('\n') + '\n');
const got = execFileSync(TOOL, [file], { maxBuffer: 1 << 30 }).toString().split('\n'); let bad = 0, errors = 0;
script.forEach((l, i) => { if (want[i] === 'error') errors++; if (got[i].trimEnd() !== want[i].trimEnd() && bad++ < 12) { let j = 0; while (got[i][j] === want[i][j]) j++; console.log(`${i} ${l}\n   K2VAST:    …${got[i].slice(Math.max(0, j - 60), j + 80)}\n   KurzFiler: …${want[i].slice(Math.max(0, j - 60), j + 80)}`); } });
console.log(bad ? `${bad} of ${script.length} results are different` : `${script.length} results are the same as in KurzFiler (${errors} of them are errors in both)`);
if (!process.env.KEEP) fs.rmSync(dir, { recursive: true }); else console.log(dir); process.exit(bad ? 1 : 0);
