// Stage the public editor and an optional verified GitHub Release firmware.
// This creates local files only; it never publishes or accesses a pedal.
import { readFile, writeFile, cp, mkdir, access, readdir } from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { webcrypto, createHash } from 'node:crypto';
import { identifyVerified } from '../web/firmware.js';
globalThis.crypto ??= webcrypto;
const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');

const digest = bytes => createHash('sha256').update(bytes).digest('hex');
const isShell = name => !name.startsWith('firmware/') &&
  !['pwa-worker.js', 'sw.js', 'package.json', 'version.json', 'tone3000_callback.js'].includes(name) &&
  (['index.html', 'native.html', 'stats.html'].includes(name) || /\.(?:js|css|json|svg|png|webp|webmanifest)$/.test(name));

async function shellFiles(dir, relative = '') {
  const files = [];
  for (const entry of await readdir(dir, { withFileTypes: true })) {
    const name = relative + entry.name;
    if (entry.isDirectory() && name !== 'firmware') files.push(...await shellFiles(path.join(dir, entry.name), name + '/'));
    else if (entry.isFile() && isShell(name)) files.push(name);
  }
  return files.sort();
}

// Retain the source version convention, but fingerprint each published editor
// even when the maintainer has not bumped VERSION. All generated URLs and the
// service worker agree on the content-derived build, independent of firmware.
export async function stagePwa(target) {
  const files = await shellFiles(target);
  const template = await readFile(path.join(target, 'pwa-worker.js'), 'utf8');
  const app = await readFile(path.join(target, 'app.js'), 'utf8');
  const version = app.match(/export const VERSION = '([^']+)'/)?.[1];
  if (!version) throw new Error('Missing web VERSION');
  const original = await Promise.all(files.map(async name => [name, digest(await readFile(path.join(target, name)))]));
  const build = digest(JSON.stringify([original, digest(template), digest(await readFile(fileURLToPath(import.meta.url)))])).slice(0, 24);
  const token = version + '-' + build;
  // Version the auxiliary entries with the main shell. The authentication
  // callback remains online-only and is never cached.
  for (const name of [...files, 'tone3000_callback.html', 'tone3000_callback.js']) {
    if (!/\.(?:html|js|css)$/.test(name)) continue;
    const file = path.join(target, name);
    const source = await readFile(file, 'utf8');
    let output = source.replaceAll('?v=' + version, '?v=' + token);
    if (name === 'index.html') output = output.replace('name="frost-build" content=""', 'name="frost-build" content="' + build + '"');
    await writeFile(file, output);
  }
  const assets = await Promise.all(files.map(async name => [name, digest(await readFile(path.join(target, name)))]));
  await writeFile(path.join(target, 'sw.js'), 'const BUILD = ' + JSON.stringify(build) +
    ';\nconst WEB_VERSION = ' + JSON.stringify(token) + ';\nconst ASSETS = ' + JSON.stringify(assets) + ';\n' + template);
  await writeFile(path.join(target, 'version.json'), JSON.stringify({ version, build }, null, 2) + '\n');
  return { version, build };
}

export async function preparePages({ out, firmware, checksums, version, tone3000ClientId = process.env.TONE3000_CLIENT_ID || '' }) {
  // This is a public OAuth application identifier, not an API secret.
  // A repository variable lets every deployment use its owner's application.
  if (tone3000ClientId && !/^t3k_pub_[A-Za-z0-9_-]{8,160}$/.test(tone3000ClientId))
    throw new Error('TONE3000_CLIENT_ID must be a publishable t3k_pub_ key, never a secret.');
  if (!out) throw new Error('--out is required');
  const target = path.resolve(out), relative = path.relative(root, target);
  if (!relative || (!relative.startsWith('..' + path.sep) && relative !== '..' && !path.isAbsolute(relative)) ||
      !path.relative(target, root).startsWith('..' + path.sep))
    throw new Error('Choose an output outside the source repository and its parents');
  let exists = false;
  try { await access(target); exists = true; } catch (e) { if (e.code !== 'ENOENT') throw e; }
  if (exists) throw new Error('Output already exists; choose a fresh directory');
  let verified = null;
  if (firmware || checksums || version) {
    if (!firmware || !checksums || !/^\d+\.\d+\.\d+(?:-beta\.\d+)?$/.test(version || ''))
      throw new Error('--firmware, --checksums and --version must be supplied together');
    const name = `Frost_GP5_${version}.bin`;
    if (path.basename(firmware) !== name) throw new Error('Release filename must match the requested version');
    const bytes = new Uint8Array(await readFile(firmware));
    const { id, sha } = await identifyVerified(bytes);
    if (id.kind !== 'frost' || id.version !== version || id.lines.map(x => x.name).join(',') !== 'dsp,dsp-data,app')
      throw new Error('Release firmware identity, version or sections do not match');
    const rows = (await readFile(checksums, 'utf8')).split(/\r?\n/).filter(Boolean)
      .map(line => /^([a-fA-F0-9]{64})\s+\*?(.+)$/.exec(line));
    const matches = rows.filter(row => row && row[2] === name);
    if (matches.length !== 1 || matches[0][1].toLowerCase() !== sha)
      throw new Error('Release firmware checksum is missing, duplicated or mismatched');
    verified = { name, bytes, sha };
  }
  await mkdir(target, { recursive: true });
  await cp(path.join(root, 'web'), target, { recursive: true });
  if (tone3000ClientId) {
    const file = path.join(target, 'tone3000.js'), source = await readFile(file, 'utf8');
    const placeholder = "export const CLIENT_ID = '';";
    if (!source.includes(placeholder)) throw new Error('Missing TONE3000 public client placeholder.');
    await writeFile(file, source.replace(placeholder, 'export const CLIENT_ID = ' + JSON.stringify(tone3000ClientId) + ';'));
  }
  await writeFile(path.join(target, '.nojekyll'), '');
  for (const name of ['LICENSE', 'THIRD_PARTY_NOTICES.md']) await cp(path.join(root, name), path.join(target, name));
  const manifest = JSON.parse(await readFile(path.join(target, 'firmware/manifest.json'), 'utf8'));
  const entry = manifest.find(row => row.id === 'frost');
  if (!entry) throw new Error('Frost manifest entry missing');
  if (verified) {
    await writeFile(path.join(target, 'firmware', verified.name), verified.bytes);
    Object.assign(entry, { version, file: verified.name, sha256: verified.sha });
  } else Object.assign(entry, { file: '', sha256: '' });
  await writeFile(path.join(target, 'firmware/manifest.json'), JSON.stringify(manifest, null, 2) + '\n');
  const web = await stagePwa(target);
  return { output: target, firmware: verified?.name ?? null, sha256: verified?.sha ?? null, web };
}

if (process.argv[1] && import.meta.url === pathToFileURL(path.resolve(process.argv[1])).href) {
  try {
    const options = {}, names = { '--out': 'out', '--firmware': 'firmware', '--checksums': 'checksums', '--version': 'version' };
    for (let i = 2; i < process.argv.length; i += 2) {
      if (!names[process.argv[i]] || !process.argv[i + 1]) throw new Error('Expected --out DIR [--firmware BIN --checksums FILE --version VERSION]');
      options[names[process.argv[i]]] = process.argv[i + 1];
    }
    console.log(JSON.stringify(await preparePages(options)));
  } catch (error) { console.error(error.message); process.exitCode = 1; }
}
