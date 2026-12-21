import assert from 'node:assert/strict';
import { readFileSync, readdirSync } from 'node:fs';
import { join } from 'node:path';

const dist = process.argv[2];
const html = readFileSync(join(dist, 'index.html'), 'utf8');
const files = readdirSync(join(dist, 'assets'));
assert.equal(files.length, 4);
function asset(prefix) {
  const file = files.find(name => name.startsWith(prefix + '-'));
  assert.ok(file, `Missing ${prefix} asset`);
  return '/assets/' + file;
}

const icon = asset('favicon');
for (const rel of ['icon', 'apple-touch-icon']) {
  const link = html.split('<link ').find(tag => tag.startsWith(`rel="${rel}"`));
  assert.ok(link?.split('>')[0].includes(`href="${icon}"`));
}
assert.equal(readFileSync(join(dist, icon), 'utf8'), readFileSync('../../brand/favicon.svg', 'utf8'));
const script = asset('index');
assert.ok(html.includes(script) && html.includes(asset('style')));
assert.ok(readFileSync(join(dist, script), 'utf8').includes(asset('icons')));
