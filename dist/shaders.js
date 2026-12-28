const TAG = 0x102A1100;
const MAGIC = 'NFSSPV\0\0';
const DISC_SHADERS = 504;
const MAX_CONTAINER = 65536;
// The game never loads these six. Builds up to 1.2.1 identify some shaders by their position in the library, so they
// must stay out. Shaders are compared by their program: its metadata is different on every disc edition.
const UNUSED = new Set([
  '4aad139098ee24e8', 'e1a8e1406981a0f1', '116dd203db8de9e6',
  '0485a29387a865cc', '772d6fd39e47b48f', '50b1a516ed7a0152',
]);
const CHUNK = 16 << 20;

// The console's own full-screen quad is not on the disc. The game has a vertex shader with the same program, so the
// installer takes that one and points its two vertex fetches at the quad's position and texture coordinates.
const QUAD_CODE_BYTES = 96;
const QUAD_FETCH = [[9, 0x25F81000], [10, 0x00393A88], [11, 0x00000005], [13, 0x40253B08], [14, 0x00000305]];
const QUAD_HEADER = [
  [0, TAG | 1], [1, 256], [2, QUAD_CODE_BYTES], [4, 36], [6, 128], [9, 84], [10, 28], [13, 1], [14, 28], [17, 64],
  [18, 0x00020000], [19, 0x01000000], [20, 48], [22, 0x00010003], [23, 0x00010004], [24, 0x01000000],
  [26, 0x636F6E73], [27, 0x74616E74], [28, 0x73000000], [33, QUAD_CODE_BYTES], [37, 32], [39, 2], [41, 3],
  [42, 0x5004], [43, 80],
];

const hex = (hash) => Array.from(hash, (byte) => byte.toString(16).padStart(2, '0')).reverse().join('');

export async function findShaders(file, signal) {
  const found = new Map();
  for (let start = 0; start < file.size; start += CHUNK) {
    signal?.throwIfAborted();
    const bytes = new Uint8Array(await file.slice(start, start + CHUNK + 2 * MAX_CONTAINER).arrayBuffer());
    const view = new DataView(bytes.buffer);
    const end = Math.min(CHUNK, bytes.length - 12);
    for (let at = bytes.indexOf(0x10); at >= 0 && at < end; at = bytes.indexOf(0x10, at + 1)) {
      if (((view.getUint32(at) & ~0x21) >>> 0) !== TAG) continue;
      const metadata = view.getUint32(at + 4);
      const code = view.getUint32(at + 8);
      const size = metadata + code;
      if (metadata < 36 || code < 12 || size > MAX_CONTAINER || at + size > bytes.length) continue;
      const container = bytes.slice(at, at + size);
      const digest = new Uint8Array(await crypto.subtle.digest('SHA-256', container.subarray(metadata)));
      const key = Array.from(digest.subarray(0, 8), (byte) => byte.toString(16).padStart(2, '0')).join('');
      if (!UNUSED.has(key)) found.set(key, container);
    }
  }
  return [...found.values()];
}

export function quadShader(containers) {
  for (const container of containers) {
    const source = new DataView(container.buffer, container.byteOffset, container.length);
    if (!(source.getUint32(0) & 1) || source.getUint32(8) !== QUAD_CODE_BYTES) continue;
    const result = new Uint8Array(256 + QUAD_CODE_BYTES);
    const view = new DataView(result.buffer);
    for (const [word, value] of QUAD_HEADER) view.setUint32(word * 4, value);
    result.set(container.subarray(source.getUint32(4)), 256);
    for (const [word, value] of QUAD_FETCH) view.setUint32(256 + word * 4, value);
    if (view.getUint32(256 + 21 * 4) === 0x4E4A0009 && view.getUint32(256 + 23 * 4) === 0x45934562) return result;
  }
  throw new Error('NFS/00GLOBAL.BIN does not contain the shaders this port needs.');
}

function packLibrary(shaders) {
  shaders.sort((a, b) => (a.key < b.key ? -1 : a.key > b.key ? 1 : a.container.length - b.container.length));
  const size = shaders.reduce((sum, item) => sum + 16 + item.container.length + item.spirv.length, 24);
  const bytes = new Uint8Array(size);
  const view = new DataView(bytes.buffer);
  for (let i = 0; i < MAGIC.length; i++) bytes[i] = MAGIC.charCodeAt(i);
  view.setUint32(8, 1, true);
  view.setUint32(12, shaders.length, true);
  let at = 24;
  for (const { hash, container, spirv } of shaders) {
    view.setUint32(at, container.length, true);
    view.setUint32(at + 4, spirv.length / 4, true);
    bytes.set(hash, at + 8);
    bytes.set(container, at + 16);
    bytes.set(spirv, at + 16 + container.length);
    at += 16 + container.length + spirv.length;
  }
  return bytes;
}

export async function buildShaders(file, signal, onProgress = () => {}) {
  const found = await findShaders(file, signal);
  if (found.length < DISC_SHADERS) {
    throw new Error('NFS/00GLOBAL.BIN is incomplete: it has ' + found.length + ' of ' + DISC_SHADERS + ' shaders.');
  }
  const containers = [...found, quadShader(found)].sort((a, b) => b.length - a.length);
  const total = containers.length;
  onProgress(0, total);

  const response = await fetch(new URL('./shader-compiler.wasm', import.meta.url), { signal });
  if (!response.ok) throw new Error('The shader compiler could not be downloaded.');
  const module = await WebAssembly.compile(await response.arrayBuffer());
  signal?.throwIfAborted();

  const workers = [];
  let abort;
  try {
    const shaders = [];
    let next = 0;
    const count = Math.max(1, Math.min(6, (navigator.hardwareConcurrency || 2) - 1));
    const jobs = Array.from({ length: count }, () => new Promise((resolve, reject) => {
      const worker = new Worker(new URL('./shader-worker.js', import.meta.url), { type: 'module' });
      workers.push(worker);
      const step = () => {
        if (next === total) resolve(worker);
        else worker.postMessage({ type: 'compile', container: containers[next++] });
      };
      worker.onerror = () => reject(new Error('The shader compiler could not start. Try desktop Chrome, Edge or Firefox.'));
      worker.onmessage = ({ data }) => {
        if (data.error) {
          reject(new Error('A game shader could not be built: ' + data.error));
          return;
        }
        if (data.spirv) {
          shaders.push({ ...data, key: hex(data.hash) });
          onProgress(shaders.length, total);
        }
        step();
      };
      worker.postMessage({ type: 'start', module });
    }));
    const cancelled = new Promise((_, reject) => {
      abort = () => reject(signal.reason);
      signal?.addEventListener('abort', abort, { once: true });
    });
    const [worker] = await Promise.race([Promise.all(jobs), cancelled]);
    const library = packLibrary(shaders);
    const hash = await Promise.race([cancelled, new Promise((resolve, reject) => {
      worker.onmessage = ({ data }) => (data.error ? reject(new Error(data.error)) : resolve(data.hash));
      worker.postMessage({ type: 'hash', bytes: library.slice(24) });
    })]);
    library.set(hash, 16);
    return library;
  } finally {
    signal?.removeEventListener('abort', abort);
    for (const worker of workers) worker.terminate();
  }
}
