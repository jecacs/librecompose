// Offline MCP experiment. Requires @modelcontextprotocol/sdk 1.30.0 and zod 4.4.3.
// Copy this file beside a temporary node_modules and run `node mcp_probe.mjs`.
// Only mock memory and a synthetic WAV are used. No DAW, model or device is called.
import assert from 'node:assert/strict'
import { readFileSync } from 'node:fs'
import { fileURLToPath } from 'node:url'
import { McpServer } from '@modelcontextprotocol/sdk/server/mcp.js'
import { StdioServerTransport } from '@modelcontextprotocol/sdk/server/stdio.js'
import { Client } from '@modelcontextprotocol/sdk/client/index.js'
import { StdioClientTransport } from '@modelcontextprotocol/sdk/client/stdio.js'
import { LATEST_PROTOCOL_VERSION } from '@modelcontextprotocol/sdk/types.js'
import { z } from 'zod'

const sdkVersion = JSON.parse(readFileSync(new URL(
  '../../../package.json', import.meta.resolve('@modelcontextprotocol/sdk/server/mcp.js')))).version
assert.equal(sdkVersion, '1.30.0')
const pcm = [0, 8192, -8192, 16384, -16384, 0, 4096, -4096]
function wav() {
  const buffer = Buffer.alloc(44 + pcm.length * 2)
  buffer.write('RIFF', 0); buffer.writeUInt32LE(buffer.length - 8, 4)
  buffer.write('WAVEfmt ', 8); buffer.writeUInt32LE(16, 16)
  buffer.writeUInt16LE(1, 20); buffer.writeUInt16LE(1, 22)
  buffer.writeUInt32LE(8000, 24); buffer.writeUInt32LE(16000, 28)
  buffer.writeUInt16LE(2, 32); buffer.writeUInt16LE(16, 34)
  buffer.write('data', 36); buffer.writeUInt32LE(pcm.length * 2, 40)
  pcm.forEach((value, index) => buffer.writeInt16LE(value, 44 + 2 * index))
  return buffer
}
const result = (value, isError = false, extra = []) => ({
  content: [{ type: 'text', text: JSON.stringify(value) }, ...extra],
  structuredContent: value, ...(isError ? { isError } : {}),
})

async function serve() {
  const server = new McpServer({ name: 'librecompose-mock', version: '0.0.0' })
  let revision = 1
  let note = { id: 'n1', bar: 0, onset: [0, 1], duration: [1, 1], string: 1, fret: 0, midi: 64 }
  const proposals = new Map()
  const snapshot = () => ({ revision, measures: 1, meter: [4, 4], notes: [note],
    notation: [{ noteId: note.id, midi: note.midi }],
    tablature: [{ noteId: note.id, string: note.string, fret: note.fret }] })
  server.registerTool('read_score', { inputSchema: {} }, async () => result(snapshot()))
  server.registerTool('propose_fret', {
    inputSchema: { expectedRevision: z.number().int().positive(), fret: z.number().int().min(0).max(24) },
  }, async ({ expectedRevision, fret }) => {
    if (expectedRevision !== revision) return result({ status: 'stale', revision }, true)
    const id = `p${proposals.size + 1}`
    proposals.set(id, { revision, note: { ...note, fret, midi: 64 + fret } })
    return result({ status: 'proposed', id, baseRevision: revision, fret, midi: 64 + fret })
  })
  server.registerTool('apply_proposal', { inputSchema: { id: z.string() } }, async ({ id }) => {
    const proposal = proposals.get(id)
    if (!proposal || proposal.revision !== revision)
      return result({ status: 'stale', revision }, true)
    note = proposal.note
    revision += 1
    return result({ status: 'applied', ...snapshot() })
  })
  server.registerTool('inspect_audio', { inputSchema: {} }, async () => result({
    source: 'synthetic', frames: pcm.length, channels: 1, sampleRate: 8000,
    peak: Math.max(...pcm.map(Math.abs)) / 32768,
    rms: Math.sqrt(pcm.reduce((sum, value) => sum + (value / 32768) ** 2, 0) / pcm.length),
  }, false, [{ type: 'audio', mimeType: 'audio/wav', data: wav().toString('base64') }]))
  await server.connect(new StdioServerTransport())
}

async function probe() {
  const client = new Client({ name: 'librecompose-probe', version: '0.0.0' })
  // POSIX pipe relays avoid premature Node 26 child-stdin EOF in this sandbox.
  const transport = new StdioClientTransport({ command: '/bin/sh',
    args: ['-c', 'cat | "$1" "$2" --server | cat', 'mcp-probe',
      process.execPath, fileURLToPath(import.meta.url)], stderr: 'inherit' })
  try {
    await client.connect(transport)
    const tools = await client.listTools()
    assert.deepEqual(tools.tools.map(tool => tool.name).sort(),
      ['apply_proposal', 'inspect_audio', 'propose_fret', 'read_score'])
    const call = (name, args = {}) => client.callTool({ name, arguments: args })
    const initial = (await call('read_score')).structuredContent
    assert.equal((await call('propose_fret', { expectedRevision: 1, fret: 25 })).isError, true)
    assert.deepEqual((await call('read_score')).structuredContent, initial)
    const first = (await call('propose_fret', { expectedRevision: 1, fret: 2 })).structuredContent
    const second = (await call('propose_fret', { expectedRevision: 1, fret: 3 })).structuredContent
    assert.deepEqual((await call('read_score')).structuredContent, initial)
    const applied = (await call('apply_proposal', { id: first.id })).structuredContent
    assert.equal(applied.revision, 2)
    assert.equal(applied.notes.length, 1)
    assert.equal(applied.notes[0].midi, 66)
    assert.equal(applied.notation[0].noteId, applied.tablature[0].noteId)
    assert.equal(applied.tablature[0].fret, 2)
    const stale = await call('apply_proposal', { id: second.id })
    assert.equal(stale.isError, true)
    assert.equal(stale.structuredContent.status, 'stale')
    const { status, ...expectedSnapshot } = applied
    assert.equal(status, 'applied')
    assert.deepEqual((await call('read_score')).structuredContent, expectedSnapshot)
    const audio = await call('inspect_audio')
    const content = audio.content.find(item => item.type === 'audio')
    assert.equal(content.mimeType, 'audio/wav')
    const bytes = Buffer.from(content.data, 'base64')
    assert.equal(bytes.toString('ascii', 0, 4), 'RIFF')
    assert.equal(bytes.toString('ascii', 8, 12), 'WAVE')
    assert.equal(bytes.length, 60)
    assert.equal(bytes.readUInt32LE(24), 8000)
    assert.equal(bytes.readUInt16LE(22), 1)
    assert.equal(bytes.readUInt16LE(34), 16)
    assert.deepEqual(pcm.map((_, index) => bytes.readInt16LE(44 + index * 2)), pcm)
    assert.equal(audio.structuredContent.peak, 0.5)
    const expectedRms = Math.sqrt(pcm.reduce((sum, value) => sum + (value / 32768) ** 2, 0) / pcm.length)
    assert.equal(audio.structuredContent.rms, expectedRms)
    console.log(JSON.stringify({ sdkVersion, sdkLatestProtocol: LATEST_PROTOCOL_VERSION,
      tools: tools.tools.length, invalidInputRejected: true, proposalDidNotMutate: true, staleRejected: true,
      canonicalNotes: applied.notes.length, linkedViews: true,
      audio: { ...audio.structuredContent, decodedSamplesExact: true } }))
    console.log('PASS mock MCP stdio roundtrip; no model hearing or DAW integration tested')
  } finally {
    await client.close()
    await transport.close()
  }
}

if (process.argv[2] === '--server') await serve()
else await probe()
