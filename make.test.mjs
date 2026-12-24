import test from 'node:test'
import assert from 'node:assert/strict'
import { spawnSync } from 'node:child_process'
import { mkdtempSync, readFileSync, rmSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { join } from 'node:path'
import { fileURLToPath } from 'node:url'
import { inflateSync } from 'node:zlib'

const cli = fileURLToPath(new URL('./make.mjs', import.meta.url))

test('batch output has distinct reproducible images and valid RGB rows', t => {
  const cwd = mkdtempSync(join(tmpdir(), 'filament-test-'))
  t.after(() => rmSync(cwd, { recursive: true, force: true }))
  function run(count) {
    const result = spawnSync(process.execPath, [cli, 'veil', '12', count, '800'], { cwd })
    assert.equal(result.status, 0, result.stderr.toString())
    return readFileSync(join(cwd, 'out/veil-12-800-4.png'))
  }
  const first = run('2')
  const second = readFileSync(join(cwd, 'out/veil-13-800-4.png'))
  assert.ok(!first.equals(second))
  assert.ok(run('1').equals(first))
  assert.equal(first.readUInt32BE(16), 800)
  assert.equal(first.readUInt32BE(20), 450)
  const data = inflateSync(first.subarray(41, 41 + first.readUInt32BE(33)))
  assert.equal(data.length, 450 * (800 * 3 + 1))
  assert.ok(data.some(value => value > 200))
})

test('reject invalid arguments before rendering', () => {
  for (const args of [['other'], ['veil', '-1'], ['lace', '1', '0'], ['wave','1','1','801']]) {
    const result = spawnSync(process.execPath, [cli, ...args])
    assert.equal(result.status, 1)
    assert.match(result.stderr.toString(), /node make.mjs/)
  }
})
