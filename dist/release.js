import { readBuild } from './installer-core.js';

// Every release has these. Builds for the other disc editions have names of their own.
const filenames = ['nfsps.nro', 'nfsps.toml'];

export async function loadRelease() {
  let response;
  try {
    response = await fetch('payload.json', { cache: 'no-cache', signal: AbortSignal.timeout(15000) });
  } catch {
    throw new Error('Could not check for a ProStreet NX build. Reload the page to retry.');
  }
  if (response.status === 404) throw new Error('A ProStreet NX build is not yet available.');
  if (!response.ok) throw new Error('Could not check for a ProStreet NX build (HTTP ' + response.status + ').');
  const release = await response.json().catch(() => null);
  if (typeof release?.version !== 'string' || !release.version || !/^[a-f0-9]{20}$/.test(release.id) ||
      !filenames.every((name) => Number.isSafeInteger(release.sizes?.[name]) && release.sizes[name] > 0)) {
    throw new Error('The ProStreet NX build listing is invalid.');
  }
  return release;
}

export const hasBuild = (release, edition) => Number.isSafeInteger(release.sizes[edition.nro]) && release.sizes[edition.nro] > 0;

export async function downloadBuild(release, edition, signal) {
  if (!hasBuild(release, edition)) throw new Error(release.version + ' has no build for the ' + edition.name + ' disc.');
  const files = await Promise.all([[edition.nro, 'nfsps.nro'], ['nfsps.toml', 'nfsps.toml']].map(async ([name, target]) => {
    const response = await fetch('payload/' + release.id + '/' + name, { signal });
    if (!response.ok) throw new Error('Could not download ' + name + ' (HTTP ' + response.status + ').');
    const bytes = await response.blob();
    if (bytes.size !== release.sizes[name]) throw new Error(name + ' download is incomplete.');
    return new File([bytes], target);
  }));
  return readBuild(files);
}
