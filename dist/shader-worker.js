import createCompiler from './shader-compiler.js';

let compiler;

function withBytes(bytes, use) {
  const at = compiler._malloc(bytes.length);
  try {
    compiler.HEAPU8.set(bytes, at);
    return use(at);
  } finally {
    compiler._free(at);
  }
}

const hashBytes = (bytes) => withBytes(bytes, (at) => {
  const out = compiler._malloc(8);
  compiler._HashBytes(at, bytes.length, out);
  const hash = compiler.HEAPU8.slice(out, out + 8);
  compiler._free(out);
  return hash;
});

const compile = (container) => withBytes(container, (at) => {
  const size = compiler._CompileShader(at, container.length);
  if (!size) throw new Error(compiler.UTF8ToString(compiler._ErrorText()));
  const start = compiler._OutputData();
  return compiler.HEAPU8.slice(start, start + size);
});

self.onmessage = async ({ data }) => {
  try {
    if (data.type === 'start') {
      compiler = await createCompiler({
        instantiateWasm(imports, done) {
          WebAssembly.instantiate(data.module, imports).then((instance) => done(instance, data.module));
          return {};
        },
      });
      self.postMessage({ ready: true });
    } else if (data.type === 'compile') {
      const { container } = data;
      self.postMessage({ container, hash: hashBytes(container), spirv: compile(container) });
    } else {
      self.postMessage({ hash: hashBytes(data.bytes) });
    }
  } catch (error) {
    self.postMessage({ error: error.message || String(error) });
  }
};
