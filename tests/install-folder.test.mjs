import assert from 'node:assert/strict';
import test from 'node:test';
import { checkInstallFolder } from '../dist/installer-core.js';

function card(...files) {
  const folder = {
    async getFileHandle(name, options) {
      assert.ok(!options?.create);
      if (!files.includes(name)) throw new DOMException('Missing', 'NotFoundError');
      return {};
    },
  };
  const parent = {
    async getDirectoryHandle(name) {
      assert.equal(name, 'prostreet-nx');
      return folder;
    },
  };
  const root = {
    async getDirectoryHandle(name) {
      assert.equal(name, 'switch');
      return parent;
    },
  };
  return { root, folder };
}

for (const files of [['nfsps.toml'], ['nfsps.nro'], ['nfsps.toml', 'nfsps.nro']]) {
  test(files.join(' and ') + ' identifies the same install in both modes', async () => {
    const { root, folder } = card(...files);
    assert.equal(await checkInstallFolder(root, true), folder);
    await assert.rejects(checkInstallFolder(root, false), /Select Update/);
  });
}

test('empty destination or missing switch folder only allows a new install', async () => {
  const missing = { async getDirectoryHandle() { throw new DOMException('Missing', 'NotFoundError'); } };
  for (const root of [card().root, missing]) {
    assert.equal(await checkInstallFolder(root, false), undefined);
    await assert.rejects(checkInstallFolder(root, true), /existing ProStreet NX install/);
  }
});

test('permission errors stop the install', async () => {
  const { root, folder } = card();
  const error = new DOMException('Denied', 'NotAllowedError');
  folder.getFileHandle = async () => { throw error; };
  await assert.rejects(checkInstallFolder(root, false), error);
});
