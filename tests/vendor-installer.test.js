import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync,existsSync} from 'node:fs';
import {createHash} from 'node:crypto';

// esp-web-tools-10.4.0 is the upstream copy; esp-web-tools-10.4.0-hwcheck is the
// release flasher's copy, whose install dialog runs the manifest's beforeFlash hook.
for(const directory of ['esp-web-tools-10.4.0','esp-web-tools-10.4.0-hwcheck'])
test(`vendored installer ${directory} matches its recorded hashes and every bundled import stays local`,()=>{
  const base=new URL(`../web/vendor/${directory}/`,import.meta.url);
  const provenance=JSON.parse(readFileSync(new URL('UPSTREAM.json',base)));
  assert.equal(provenance.version,'10.4.0');assert.ok(provenance.files_sha256.LICENSE);
  const modified=provenance.modified_files_sha256??{};
  assert.deepEqual(Object.keys(modified),directory.endsWith('-hwcheck')?['install-dialog-im156JnI.js']:[]);
  let imports=0;
  for(const [file,upstream] of Object.entries(provenance.files_sha256)){
    const data=readFileSync(new URL(file,base)),hash=modified[file]??upstream;
    assert.equal(createHash('sha256').update(data).digest('hex'),hash,file);
    if(!file.endsWith('.js'))continue;
    for(const match of data.toString().matchAll(/(?:from\s*|import\s*\(\s*)["']([^"']+)["']/g)){
      imports++;assert.ok(match[1].startsWith('./'),`${file}: ${match[1]}`);
      assert.ok(existsSync(new URL(match[1],base)),match[1]);
    }
  }
  assert.ok(imports>20);
});
